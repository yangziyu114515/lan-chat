// Supabase 桥接（v9.0.4 M3 从 server.cpp 拆出）：登录/绑定/历史/离线补发/心跳。
#include "server_internal.h"
#include "protocol.h"
#include <windows.h>
#include <thread>
#include <fstream>
#include <sstream>
#include <ctime>
#include <cctype>
#include <cstdlib>
#include <memory>

// ==================== Supabase bridge (v8.9.1, single-file) ====================
// Everything lives in this .cpp on purpose: no extra translation unit.
// Reuses the dynamic WinHTTP pointers loaded by load_winhttp_srv().
// Config file: server_config.ini next to the exe.
//   supabase_url_1 = https://novel-site-lo5.pages.dev/api/supabase/chat
//   supabase_url_2 = https://your-project.supabase.co
//   supabase_apikey = sb_publishable_...
//   supabase_client_token = <x-client token>
// Remember: the client machine cannot reach *.supabase.co, so url_1 (proxy) matters.

struct SbEndpoint { wstring host; wstring prefix; int port; bool secure; };
struct SbAccount  { string uid, token, nick; };

static bool                    g_sb_enabled = false;
static vector<SbEndpoint>      g_sb_eps;
static string                  g_sb_apikey, g_sb_token;
static mutex                   g_sb_http_mu;
static HINTERNET               g_sb_session = NULL;
static map<wstring, HINTERNET> g_sb_conns;

static map<string, SbAccount>  g_sb_accounts;        // key = nickname (unique while online)
static mutex                   g_sb_acc_mu;

static map<string, vector<string> > g_sb_pending;    // uid -> queued JSON objects
static mutex                   g_sb_pending_mu;
static volatile bool           g_sb_run = true;
static volatile bool           g_sb_threads = false;
static long long               g_sb_seq_counter = 0;

// v9.0.1: Supabase 凭据像 AI key 一样 XOR 内嵌（0x5A），exe 开箱即用；
// server_config.ini 的 supabase_* 优先，缺失时回退内嵌值（见文件顶部 secrets_local.h 的说明）。
// v9.0.4 M1：SB_KEY_ENC / SB_KEY_LEN / SB_CT_ENC / SB_CT_LEN 已移到 secrets_local.h（或文件顶部的“未配置”回退值）。
static const unsigned char SB_XOR = 0x5A;
static string sb_decrypt_enc(const unsigned char* enc, int len) {
    string out;
    for (int i = 0; i < len; i++) out += (char)(enc[i] ^ SB_XOR);
    return out;
}
// 非密端点常量：国内走 Cloudflare 反代（url_1），直连兜底（url_2）
static const char* SB_URL_1 = "https://novel-site-lo5.pages.dev/api/supabase/chat";
// v9.0.4 M1：Supabase 直连地址 SB_URL_2 已移到 secrets_local.h（或文件顶部的“未配置”回退值）。

static string sb_trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n\"");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n\"");
    return s.substr(a, b - a + 1);
}

static bool sb_to_wide(const string& in, wstring* out) {
    out->clear();
    if (in.empty()) return true;
    int n = MultiByteToWideChar(CP_UTF8, 0, in.c_str(), (int)in.size(), NULL, 0);
    if (n <= 0) return false;
    out->assign((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, in.c_str(), (int)in.size(), (LPWSTR)out->data(), n);
    return true;
}

static bool sb_parse_url(const string& raw, SbEndpoint* out) {
    string u = sb_trim(raw);
    if (u.empty()) return false;
    string scheme = "https";
    size_t sp = u.find("://");
    if (sp != string::npos) { scheme = u.substr(0, sp); u = u.substr(sp + 3); }
    bool secure = (scheme != "http");
    int port = secure ? 443 : 80;
    size_t slash = u.find('/');
    string hostport = (slash == string::npos) ? u : u.substr(0, slash);
    string prefix = (slash == string::npos) ? "" : u.substr(slash);
    string host = hostport;
    size_t colon = hostport.rfind(':');
    if (colon != string::npos) { host = hostport.substr(0, colon); port = atoi(hostport.substr(colon + 1).c_str()); }
    if (host.empty()) return false;
    while (!prefix.empty() && prefix[prefix.size() - 1] == '/') prefix.erase(prefix.size() - 1);
    if (!sb_to_wide(host, &out->host)) return false;
    if (!sb_to_wide(prefix, &out->prefix)) return false;
    out->port = port; out->secure = secure;
    return true;
}

static void sb_load_config() {
    g_sb_enabled = false; g_sb_eps.clear(); g_sb_apikey.clear(); g_sb_token.clear();
    string urls[4];
    ifstream ifs("server_config.ini");
    string line;
    // ini 不存在时不 return：继续走下面的内嵌回退，保证单 exe 拷到空目录也能开箱即用。
    if (ifs.is_open()) {
        while (getline(ifs, line)) {
            string s = sb_trim(line);
            if (s.empty() || s[0] == ';' || s[0] == '#' || s[0] == '[') continue;
            size_t eq = s.find('=');
            if (eq == string::npos) continue;
            string k = sb_trim(s.substr(0, eq));
            string v = sb_trim(s.substr(eq + 1));
            if      (k == "supabase_url_1") urls[1] = v;
            else if (k == "supabase_url_2") urls[2] = v;
            else if (k == "supabase_url_3") urls[3] = v;
            else if (k == "supabase_apikey") g_sb_apikey = v;
            else if (k == "supabase_client_token") g_sb_token = v;
        }
    }
    // ini 未配置时回退内嵌值（像 AI key 一样开箱即用）；ini 显式配置优先，便于轮换不改源码。
    bool used_embedded = false;
    if (urls[1].empty()) urls[1] = SB_URL_1;
    if (urls[2].empty()) urls[2] = SB_URL_2;
    if (g_sb_apikey.empty() && SB_KEY_LEN > 0) { g_sb_apikey = sb_decrypt_enc(SB_KEY_ENC, SB_KEY_LEN); used_embedded = true; }
    if (g_sb_token.empty() && SB_CT_LEN > 0) g_sb_token = sb_decrypt_enc(SB_CT_ENC, SB_CT_LEN);
    for (int i = 1; i <= 3; ++i) {
        SbEndpoint ep;
        if (sb_parse_url(urls[i], &ep)) g_sb_eps.push_back(ep);
    }
    g_sb_enabled = !g_sb_eps.empty() && !g_sb_apikey.empty();
    if (g_sb_enabled)
        add_log(string("[Supabase] enabled, lines=") + to_string((int)g_sb_eps.size()) +
                (used_embedded ? " (内嵌密钥)" : " (server_config.ini)"), RGB(0, 140, 0));
    else
        add_log("[Supabase] disabled (server_config.ini missing supabase_* and no embedded key)", RGB(160, 60, 60));
}

// One HTTP call on one endpoint. Returns false only on transport failure.
static bool sb_http_one(int idx, const string& method, const string& path, const string& body,
                        const string& bearer, const string& prefer, int* status, string* out) {
    *status = 0; out->clear();
    if (!g_sb_session || idx < 0 || idx >= (int)g_sb_eps.size()) return false;
    SbEndpoint ep = g_sb_eps[(size_t)idx];

    HINTERNET conn = NULL;
    { lock_guard<mutex> g(g_sb_http_mu);
      auto it = g_sb_conns.find(ep.host); if (it != g_sb_conns.end()) conn = it->second; }
    if (!conn) {
        conn = _WinHttpConnect(g_sb_session, ep.host.c_str(), (INTERNET_PORT)ep.port, 0);
        if (!conn) return false;
        lock_guard<mutex> g(g_sb_http_mu);
        auto it2 = g_sb_conns.find(ep.host);
        if (it2 == g_sb_conns.end()) g_sb_conns[ep.host] = conn; else conn = it2->second;
    }

    wstring wpath, wmethod;
    if (!sb_to_wide(path, &wpath) || !sb_to_wide(method, &wmethod)) return false;
    wstring fullPath = ep.prefix;
    if (wpath.empty() || wpath[0] != L'/') fullPath += L"/";
    fullPath += wpath;

    HINTERNET req = _WinHttpOpenRequest(conn, wmethod.c_str(), fullPath.c_str(), NULL,
                                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                        ep.secure ? WINHTTP_FLAG_SECURE : 0);
    if (!req) return false;
    _WinHttpSetTimeouts(req, 5000, 5000, 10000, 10000);


    wstring headers = L"Content-Type: application/json\r\n";
    wstring wapikey; sb_to_wide(g_sb_apikey, &wapikey);
    headers += L"apikey: " + wapikey + L"\r\n";
    if (!g_sb_token.empty()) { wstring ct; sb_to_wide(g_sb_token, &ct); headers += L"x-client: " + ct + L"\r\n"; }
    if (!bearer.empty())     { wstring ab; sb_to_wide(bearer, &ab);    headers += L"Authorization: Bearer " + ab + L"\r\n"; }
    bool hasBody = (method == "POST" || method == "PATCH" || method == "PUT");
    if (hasBody) {
        wstring pref; sb_to_wide(prefer.empty() ? "return=minimal" : prefer, &pref);
        headers += L"Prefer: " + pref + L"\r\n";
    }

    BOOL sent = _WinHttpSendRequest(req, headers.c_str(), (DWORD)-1L,
                                   hasBody ? (LPVOID)const_cast<char*>(body.c_str()) : NULL,
                                   hasBody ? (DWORD)body.size() : 0,
                                   hasBody ? (DWORD)body.size() : 0,   // dwTotalLength
                                   (DWORD_PTR)0);
    if (!sent) { _WinHttpCloseHandle(req); return false; }

    if (!_WinHttpReceiveResponse(req, NULL)) { _WinHttpCloseHandle(req); return false; }

    WCHAR stbuf[16] = {0}; DWORD slen = sizeof(stbuf);
    int st = 0;
    if (_WinHttpQueryHeaders(req, 19, (LPCWSTR)NULL, stbuf, &slen, (LPVOID)NULL)) {
        const wchar_t* q = stbuf; while (*q >= L'0' && *q <= L'9') { st = st * 10 + (int)(*q - L'0'); ++q; }
    }
    DWORD avail = 0;
    while (_WinHttpQueryDataAvailable(req, &avail) && avail > 0) {
        string chunk((size_t)avail, '\0');
        DWORD got = 0;
        if (!_WinHttpReadData(req, (LPVOID)chunk.data(), avail, &got)) break;
        chunk.resize((size_t)got);
        *out += chunk;
        if (out->size() > 4u * 1024u * 1024u) break;
    }
    _WinHttpCloseHandle(req);
    *status = st;
    return true;
}

// Fire every configured line at once; first 2xx/4xx wins. Never retries serially.
static bool sb_request(const string& method, const string& path, const string& body,
                       const string& bearer, const string& prefer, int* status, string* out) {
    *status = 0; out->clear();
    if (!g_sb_enabled) return false;
    int n = (int)g_sb_eps.size(); if (n > 3) n = 3;

    struct RS { mutex mu; int st[3]; string bd[3]; bool dn[3]; int win; int fin; };
    shared_ptr<RS> rs = make_shared<RS>();
    for (int i = 0; i < 3; ++i) { rs->st[i] = 0; rs->dn[i] = false; rs->win = -1; rs->fin = 0; }

    for (int i = 0; i < n; ++i) {
        int idx = i;
        thread([=]() {
            int st = 0; string bd;
            bool ok = sb_http_one(idx, method, path, body, bearer, prefer, &st, &bd);
            lock_guard<mutex> g(rs->mu);
            rs->st[idx] = st; rs->bd[idx] = bd; rs->dn[idx] = true; ++rs->fin;
            if (ok && st >= 200 && st < 500 && rs->win < 0) rs->win = idx;
        }).detach();
    }

    for (int t = 0; t < 1200; ++t) {
        { lock_guard<mutex> g(rs->mu); if (rs->win >= 0 || rs->fin >= n) break; }
        Sleep(10);
    }
    lock_guard<mutex> g(rs->mu);
    if (rs->win >= 0) { *status = rs->st[rs->win]; *out = rs->bd[rs->win]; return true; }
    for (int i = 0; i < n; ++i) if (rs->dn[i] && rs->st[i] > 0) { *status = rs->st[i]; *out = rs->bd[i]; return true; }
    return false;
}

// login / signup. Returns true when an access_token was obtained.
bool sb_auth(const string& mode, const string& email, const string& pwd,
                    const string& wantNick, string* out_nick, string* out_token,
                    string* out_uid, string* out_err) {
    out_token->clear(); out_uid->clear(); out_nick->clear(); out_err->clear();
    if (!g_sb_enabled) { *out_err = "server has no supabase config"; return false; }

    string path, body;
    if (mode == "signup") {
        path = "auth/v1/signup";
        body = "{\"email\":\"" + json_escape(email) + "\",\"password\":\"" + json_escape(pwd) + "\"";
        if (!wantNick.empty()) body += ",\"data\":{\"display_name\":\"" + json_escape(gbk_to_utf8(wantNick)) + "\"}";
        body += "}";
    } else {
        path = "auth/v1/token?grant_type=password";
        body = "{\"email\":\"" + json_escape(email) + "\",\"password\":\"" + json_escape(pwd) + "\"";
        if (!wantNick.empty()) body += ",\"data\":{\"display_name\":\"" + json_escape(gbk_to_utf8(wantNick)) + "\"}";
        body += "}";
    }

    int st = 0; string resp;
    if (!sb_request("POST", path, body, "", "", &st, &resp)) { *out_err = "network unreachable"; return false; }
    if (st != 200) {
        string m = json_get_string(resp, "msg");
        if (m.empty()) m = json_get_string(resp, "message");
        if (m.empty()) m = json_get_string(resp, "error_description");
        if (m.empty()) m = "HTTP " + to_string(st);
        *out_err = m;
        return false;
    }
    string tok = json_get_string(resp, "access_token");
    if (tok.empty()) { *out_err = "no access_token (check Auth settings)"; return false; }

    size_t up = resp.find("\"user\"");
    string uid = (up == string::npos) ? "" : json_get_string(resp, "id", up);
    if (uid.empty()) { *out_err = "no user id in response"; return false; }

    string nick = wantNick;
    string dn = json_get_string(resp, "display_name");
    if (!dn.empty()) nick = utf8_to_gbk(dn);
    if (nick.empty()) { size_t at = email.find('@'); nick = (at == string::npos) ? email : email.substr(0, at); }

    *out_nick = nick; *out_token = tok; *out_uid = uid;
    return true;
}

void sb_bind_account(const string& nick, const string& uid, const string& token) {
    lock_guard<mutex> g(g_sb_acc_mu);
    SbAccount a; a.uid = uid; a.token = token; a.nick = nick;
    g_sb_accounts[nick] = a;
    add_log("[Supabase] account bound: " + nick + " (" + uid + ")", RGB(0, 120, 200));
}

void sb_unbind_account(const string& nick) {
    lock_guard<mutex> g(g_sb_acc_mu);
    g_sb_accounts.erase(nick);
}

string sb_token_of(const string& nick) {
    lock_guard<mutex> g(g_sb_acc_mu);
    auto it = g_sb_accounts.find(nick);
    return (it == g_sb_accounts.end()) ? "" : it->second.token;
}

static string sb_json_message(const string& room, const string& clientId, long long seq,
                             const string& uid, const string& nick, const string& text) {
    return string("{\"room_id\":\"") + json_escape(room) + "\",\"client_id\":\"" + json_escape(clientId) +
           "\",\"seq\":" + to_string(seq) + ",\"sender_id\":\"" + uid + "\",\"nickname\":\"" +
           json_escape(nick) + "\",\"body\":\"" + json_escape(text) + "\",\"kind\":\"text\"}";
}

// Queue one chat message for the background writer. Silent no-op for local-only users.
void sb_enqueue_message(const string& nick, const string& room, const string& text) {
    if (!g_sb_enabled) return;
    SbAccount acc; bool has = false;
    { lock_guard<mutex> g(g_sb_acc_mu);
      auto it = g_sb_accounts.find(nick); if (it != g_sb_accounts.end()) { acc = it->second; has = true; } }
    if (!has) return;
    long long seq = (long long)time(0) * 1000 + ((++g_sb_seq_counter) % 1000);
    string j = sb_json_message(gbk_to_utf8(room), acc.uid, seq, acc.uid, gbk_to_utf8(nick), gbk_to_utf8(text));
    { lock_guard<mutex> g(g_sb_pending_mu); g_sb_pending[acc.uid].push_back(j); }

}

static void sb_persist_pending() {
    ofstream ofs("pending_msgs.dat", ios::trunc);
    if (!ofs.is_open()) return;
    lock_guard<mutex> g(g_sb_pending_mu);
    for (auto& kv : g_sb_pending)
        for (size_t i = 0; i < kv.second.size(); ++i)
            ofs << kv.first << "\t" << kv.second[i] << "\n";
}

static void sb_load_pending() {
    ifstream ifs("pending_msgs.dat");
    if (!ifs.is_open()) return;
    string line;
    lock_guard<mutex> g(g_sb_pending_mu);
    while (getline(ifs, line)) {
        if (line.size() < 3) continue;
        size_t tab = line.find('\t');
        if (tab == string::npos) continue;
        string uid = line.substr(0, tab);
        string j = line.substr(tab + 1);
        if (uid.empty() || j.empty()) continue;
        g_sb_pending[uid].push_back(j);
    }
}

static void sb_flush_once() {
    if (!g_sb_enabled) return;
    string uid, bearer; vector<string> batch;
    {
        lock_guard<mutex> g(g_sb_pending_mu);
        for (auto& kv : g_sb_pending) {
            if (kv.second.empty()) continue;
            uid = kv.first;
            int n = (int)kv.second.size(); if (n > 50) n = 50;
            batch.assign(kv.second.begin(), kv.second.begin() + n);
            break;
        }
    }
    if (batch.empty()) return;
    { lock_guard<mutex> g(g_sb_acc_mu);
      for (auto& kv : g_sb_accounts) if (kv.second.uid == uid) { bearer = kv.second.token; break; } }
    if (bearer.empty()) { return; }   // account gone; keep the queue

    string arr = "[";
    for (size_t i = 0; i < batch.size(); ++i) { if (i) arr += ","; arr += batch[i]; }
    arr += "]";

    int st = 0; string resp;
    bool ok = sb_request("POST", "rest/v1/messages?on_conflict=client_id,seq", arr, bearer,
                         "resolution=ignore-duplicates,return=minimal", &st, &resp);
    if (!(ok && st >= 200 && st < 300)) {
        string r = resp; if (r.size() > 160) r = r.substr(0, 160);
        add_log("[Supabase] flush failed st=" + to_string(st) + " ok=" + (ok ? "1" : "0") + " resp=" + r, RGB(200, 120, 0));
    }
    if (ok && st >= 200 && st < 300) {
        lock_guard<mutex> g(g_sb_pending_mu);
        auto it = g_sb_pending.find(uid);
        if (it != g_sb_pending.end()) {
            it->second.erase(it->second.begin(), it->second.begin() + (int)batch.size());
            if (it->second.empty()) g_sb_pending.erase(it);
        }
    } else {
        static DWORD last_dump = 0; DWORD now = GetTickCount();
        if (now - last_dump > 5000) { last_dump = now; sb_persist_pending(); }
    }
}

static void sb_flush_loop() {
    while (g_sb_run) { Sleep(200); sb_flush_once(); }
}

static void sb_keepalive_loop() {
    int last_state = -1;   // -1 还未知 / 0 异常 / 1 正常
    while (g_sb_run) {
        if (!g_sb_enabled) { Sleep(300000); continue; }
        DWORD t0 = GetTickCount();
        int st = 0; string bd;
        bool ok = sb_request("GET", "rest/v1/messages?select=id&limit=1", "", "", "", &st, &bd);
        int ms = (int)(GetTickCount() - t0);
        int state = (ok && st >= 200 && st < 300) ? 1 : 0;
        // v8.9.6: 云端健康只在“状态变化”时记一行，不每 5 分钟刷屏
        if (state != last_state) {
            last_state = state;
            if (state == 1) add_log("[云端] 正常 · HTTP 200 / " + to_string(ms) + "ms", RGB(0, 140, 0));
            else add_log("[云端] 异常 · " + (ok ? ("HTTP " + to_string(st) + "，检查 apikey 或表权限")
                                               : string("连不上，检查网络，或在 Supabase 控制台看项目是否被暂停")),
                         RGB(220, 120, 0));
        }
        Sleep(300000);   // 5 min
    }
}

void sb_init() {
    sb_load_config();
    if (!g_sb_enabled) return;
    g_sb_session = _WinHttpOpen(L"lanchat-server/9.0.2", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!g_sb_session) { add_log("[Supabase] WinHttpOpen failed", RGB(180, 0, 0)); g_sb_enabled = false; return; }
    DWORD dwProtocols = 0x00000800 | 0x00000200 | 0x00000080;
    _WinHttpSetOption(g_sb_session, WINHTTP_OPTION_SECURE_PROTOCOLS, &dwProtocols, sizeof(dwProtocols));
    _WinHttpSetTimeouts(g_sb_session, 2000, 2000, 10000, 10000);
    sb_load_pending();
    if (!g_sb_threads) {
        g_sb_threads = true;
        thread(sb_flush_loop).detach();
        thread(sb_keepalive_loop).detach();
    }
}

// Last N messages of a room, as PostgREST JSON (caller converts to GBK).
string sb_history(const string& room, const string& beforeId, const string& bearer) {
    if (!g_sb_enabled || bearer.empty()) return "[]";
    string path = "rest/v1/messages?room_id=eq." + url_encode(gbk_to_utf8(room)) +
                  "&select=id,client_id,seq,nickname,body,kind,created_at&order=id.desc&limit=50";
    if (!beforeId.empty()) path += "&id=lt." + beforeId;
    int st = 0; string bd;
    if (!sb_request("GET", path, "", bearer, "", &st, &bd)) return "[]";
    if (st < 200 || st >= 300) return "[]";
    return bd;
}
string sb_hist_lines(const string& js) {
    string out; size_t pos = 0;
    while (true) {
        size_t np = js.find("\"nickname\"", pos);
        if (np == string::npos) break;
        string nick = json_get_string(js, "nickname", np);
        string body = json_get_string(js, "body", np);
        string id;
        size_t idp = js.rfind("\"id\"", np);
        if (idp != string::npos) {
            size_t c = js.find(':', idp);
            if (c != string::npos) {
                size_t d = c + 1;
                while (d < js.size() && (js[d] < '0' || js[d] > '9')) ++d;
                size_t e = d;
                while (e < js.size() && js[e] >= '0' && js[e] <= '9') ++e;
                id = js.substr(d, e - d);
            }
        }
        out += id; out += '\x1F'; out += nick; out += '\x1F'; out += body; out += '\x1E';
        pos = np + 10;
    }
    return out;
}
// ==================== end Supabase bridge ====================
