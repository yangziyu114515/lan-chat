// lc_update.h —— LanChat 清单驱动增量自动更新（v9.0.6）
//
// 设计目标（Steam 式）：
//   * 每次启动进主界面前自动检测，无确认弹窗；网络/校验失败一律放行进入旧版（fail-open）。
//   * 拉取 latest.json 清单（相对路径 / 大小 / SHA256 / 下载地址 / 适用端），
//     只下载本地缺失或哈希不一致的文件，覆盖 client、server、rt、vlc、帮助等全部载荷。
//   * 全部下载并校验通过后，写一个隐藏的 PowerShell 助手：等当前进程退出 ->
//     覆盖暂存文件（占用则改名重试）-> 启动新版本 exe -> 自清理。
//   * 客户端 scope=client（含同机 server 与全部素材）；服务端 scope=server（独立部署自更新）。
//
// 本头文件为 header-only，client.cpp / server.cpp 各自包含一份；WinHTTP 动态加载，
// 不依赖 winhttp.lib 与 winhttp.h（避免和两端已有的手写类型冲突）。
#ifndef LC_UPDATE_H
#define LC_UPDATE_H

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <wincrypt.h>
#include <shellapi.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cstdint>
#include <functional>
#include <thread>
#include <atomic>
#include <mutex>
#include <memory>
#include "lc_util.h"
#include "lc_wincompat.h"

namespace lcu {

// ---------------- 编码转换（清单是 UTF-8，文件 API 用 ANSI/GBK） ----------------
inline std::string wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
    std::string s(n, 0);
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, NULL, NULL);
    return s;
}
inline std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    std::wstring w(n, 0);
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}
inline std::string utf8_to_acp(const std::string& s) {
    if (s.empty()) return "";
    std::wstring w = utf8_to_wide(s);
    if (w.empty()) return s;
    int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
    std::string a(n, 0);
    if (n > 0) WideCharToMultiByte(CP_ACP, 0, w.c_str(), (int)w.size(), &a[0], n, NULL, NULL);
    return a;
}
inline std::string acp_to_utf8(const std::string& s) {
    if (s.empty()) return "";
    int wn = MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), NULL, 0);
    if (wn <= 0) return s;
    std::wstring w(wn, 0);
    MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), &w[0], wn);
    return wide_to_utf8(w);
}

// ---------------- 最小 JSON 取值（只解析本项目自己的清单 / Release API） ----------------
inline std::string json_unescape(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c != '\\' || i + 1 >= s.size()) { out += c; continue; }
        char e = s[++i];
        switch (e) {
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'u': {
                unsigned int cp = 0; bool ok = (i + 4 < s.size());
                for (int k = 1; ok && k <= 4; ++k) {
                    char h = s[i + k]; int v;
                    if (h >= '0' && h <= '9') v = h - '0';
                    else if (h >= 'a' && h <= 'f') v = h - 'a' + 10;
                    else if (h >= 'A' && h <= 'F') v = h - 'A' + 10;
                    else { ok = false; break; }
                    cp = (cp << 4) | (unsigned int)v;
                }
                if (ok) {
                    i += 4;
                    if (cp < 0x80) out += (char)cp;
                    else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
                    else if (cp < 0x10000) {
                        out += (char)(0xE0 | (cp >> 12));
                        out += (char)(0x80 | ((cp >> 6) & 0x3F));
                        out += (char)(0x80 | (cp & 0x3F));
                    } else {
                        out += (char)(0xF0 | (cp >> 18));
                        out += (char)(0x80 | ((cp >> 12) & 0x3F));
                        out += (char)(0x80 | ((cp >> 6) & 0x3F));
                        out += (char)(0x80 | (cp & 0x3F));
                    }
                } else out += 'u';
                break;
            }
            default: out += e;
        }
    }
    return out;
}

// 在一个 JSON 对象片段里取字符串字段（字段不存在返回空）
inline std::string jstr(const std::string& obj, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    size_t p = obj.find(needle);
    if (p == std::string::npos) return "";
    p += needle.size();
    while (p < obj.size() && (obj[p] == ' ' || obj[p] == '\t' || obj[p] == ':' || obj[p] == '\r' || obj[p] == '\n')) ++p;
    if (p >= obj.size() || obj[p] != '"') return "";
    ++p;
    std::string raw;
    while (p < obj.size()) {
        char c = obj[p];
        if (c == '"') break;
        raw += c;
        ++p;
    }
    return json_unescape(raw);
}
inline long long jint(const std::string& obj, const std::string& key, long long def = 0) {
    std::string needle = "\"" + key + "\"";
    size_t p = obj.find(needle);
    if (p == std::string::npos) return def;
    p += needle.size();
    while (p < obj.size() && (obj[p] == ' ' || obj[p] == '\t' || obj[p] == ':' || obj[p] == '\r' || obj[p] == '\n')) ++p;
    size_t st = p;
    while (p < obj.size() && (isdigit((unsigned char)obj[p]) || obj[p] == '-')) ++p;
    if (p == st) return def;
    return _strtoi64(obj.substr(st, p - st).c_str(), NULL, 10);
}

// 提取某个数组字段里的所有 {...} 对象片段（字符串感知，避免把字符串里的括号算进去）
inline std::vector<std::string> jobjects(const std::string& json, const std::string& arrayKey) {
    std::vector<std::string> out;
    std::string needle = "\"" + arrayKey + "\"";
    size_t k = json.find(needle);
    if (k == std::string::npos) return out;
    size_t lb = json.find('[', k + needle.size());
    if (lb == std::string::npos) return out;
    int depth = 0; bool inStr = false; bool esc = false; size_t start = std::string::npos;
    for (size_t i = lb + 1; i < json.size(); ++i) {
        char c = json[i];
        if (inStr) {
            if (esc) esc = false;
            else if (c == '\\') esc = true;
            else if (c == '"') inStr = false;
            continue;
        }
        if (c == '"') { inStr = true; continue; }
        if (c == '{') { if (depth == 0) start = i; ++depth; }
        else if (c == '}') {
            --depth;
            if (depth == 0 && start != std::string::npos) { out.push_back(json.substr(start, i - start + 1)); start = std::string::npos; }
        } else if (c == ']' && depth == 0) break;
    }
    return out;
}

// ---------------- 清单结构 ----------------
struct FileEntry {
    std::string path;      // 相对路径，统一用 '/'，UTF-8
    long long size = 0;
    std::string sha256;    // 小写 hex
    std::string targets;   // client / server / both，空=client
    std::string url;       // 直链（ASCII）
};
struct Manifest {
    bool ok = false;
    bool up_to_date = false;
    std::string version, tag, note, source, error;
    std::vector<FileEntry> files;
};

// 防目录穿越：只接受普通相对路径，拒绝盘符、绝对路径、.. 段
inline bool safe_rel_path(const std::string& relIn, std::string& relOut) {
    std::string r = relIn;
    std::replace(r.begin(), r.end(), '\\', '/');
    // 拒绝绝对路径（/ 开头）、当前目录前缀（./）、盘符/NTFS 交替数据流（含冒号）
    if (r.empty() || r[0] == '/' || r[0] == '.' || r.find(':') != std::string::npos) return false;
    std::string seg;
    std::stringstream ss(r);
    while (std::getline(ss, seg, '/')) {
        if (seg.empty() || seg == "." || seg == "..") return false;
    }
    relOut = r;
    return true;
}

inline bool targets_match(const std::string& targets, const std::string& scope) {
    std::string t = targets;
    if (t.empty()) t = "client";
    std::transform(t.begin(), t.end(), t.begin(), ::tolower);
    if (t == "both" || t == scope) return true;
    // 支持逗号分隔
    size_t p = 0;
    while (p < t.size()) {
        size_t c = t.find(',', p);
        std::string one = t.substr(p, c == std::string::npos ? std::string::npos : c - p);
        while (!one.empty() && (one[0] == ' ')) one.erase(one.begin());
        while (!one.empty() && (one[one.size()-1] == ' ')) one.erase(one.size()-1);
        if (one == scope || one == "both") return true;
        if (c == std::string::npos) break;
        p = c + 1;
    }
    return false;
}

inline Manifest parse_manifest(const std::string& json) {
    Manifest m;
    m.version = jstr(json, "version");
    m.tag = jstr(json, "tag");
    m.note = jstr(json, "note");
    if (m.version.empty()) { m.error = "清单缺少 version"; return m; }
    std::vector<std::string> objs = jobjects(json, "files");
    for (size_t i = 0; i < objs.size(); ++i) {
        FileEntry f;
        f.path = jstr(objs[i], "path");
        f.size = jint(objs[i], "size", 0);
        f.sha256 = jstr(objs[i], "sha256");
        f.targets = jstr(objs[i], "targets");
        f.url = jstr(objs[i], "url");
        std::string safe;
        if (f.path.empty() || !safe_rel_path(f.path, safe)) continue;
        f.path = safe;
        m.files.push_back(f);
    }
    m.ok = true;
    return m;
}

// ---------------- SHA256（CryptoAPI，Win7+ 支持 CALG_SHA_256） ----------------
inline std::string to_hex(const unsigned char* d, DWORD n) {
    static const char* hx = "0123456789abcdef";
    std::string s; s.reserve(n * 2);
    for (DWORD i = 0; i < n; ++i) { s += hx[d[i] >> 4]; s += hx[d[i] & 15]; }
    return s;
}
inline bool sha256_file(const std::string& acpPath, std::string& hex) {
    HCRYPTPROV prov = 0; HCRYPTHASH hash = 0;
    bool ok = false;
    if (!CryptAcquireContextA(&prov, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return false;
    if (CryptCreateHash(prov, CALG_SHA_256, 0, 0, &hash)) {
        std::ifstream f(acpPath.c_str(), std::ios::binary);
        if (f) {
            char buf[65536];
            while (f) {
                f.read(buf, sizeof(buf));
                std::streamsize n = f.gcount();
                if (n > 0 && !CryptHashData(hash, (BYTE*)buf, (DWORD)n, 0)) break;
            }
            BYTE dig[32]; DWORD len = sizeof(dig);
            if (CryptGetHashParam(hash, HP_HASHVAL, dig, &len, 0) && len == 32) {
                hex = to_hex(dig, len); ok = true;
            }
        }
        CryptDestroyHash(hash);
    }
    CryptReleaseContext(prov, 0);
    return ok;
}

// ---------------- WinHTTP 动态加载（独立命名空间，避免与两端手写声明冲突） ----------------
typedef LPVOID LcuHnet;
typedef unsigned short LcuPort;
typedef LcuHnet (WINAPI *PFN_WH_OPEN)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
typedef LcuHnet (WINAPI *PFN_WH_CONNECT)(LcuHnet, LPCWSTR, LcuPort, DWORD);
typedef LcuHnet (WINAPI *PFN_WH_OPENREQ)(LcuHnet, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR*, DWORD);
typedef BOOL (WINAPI *PFN_WH_SETOPT)(LcuHnet, DWORD, LPVOID, DWORD);
typedef BOOL (WINAPI *PFN_WH_TIMEOUTS)(LcuHnet, int, int, int, int);
typedef BOOL (WINAPI *PFN_WH_SEND)(LcuHnet, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *PFN_WH_RECV)(LcuHnet, LPVOID);
typedef BOOL (WINAPI *PFN_WH_QAVAIL)(LcuHnet, LPDWORD);
typedef BOOL (WINAPI *PFN_WH_READ)(LcuHnet, LPVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI *PFN_WH_CLOSE)(LcuHnet);
typedef BOOL (WINAPI *PFN_WH_ADDHEADERS)(LcuHnet, LPCWSTR, DWORD, DWORD);
typedef BOOL (WINAPI *PFN_WH_QUERYHEADERS)(LcuHnet, DWORD, LPVOID, LPDWORD, LPDWORD);

struct WhApi {
    HMODULE mod;
    PFN_WH_OPEN Open; PFN_WH_CONNECT Connect; PFN_WH_OPENREQ OpenRequest;
    PFN_WH_SETOPT SetOption; PFN_WH_TIMEOUTS SetTimeouts; PFN_WH_SEND SendRequest;
    PFN_WH_RECV ReceiveResponse; PFN_WH_QAVAIL QueryDataAvailable; PFN_WH_READ ReadData;
    PFN_WH_CLOSE CloseHandle; PFN_WH_ADDHEADERS AddRequestHeaders; PFN_WH_QUERYHEADERS QueryHeaders;
    bool ok;
    WhApi() : mod(NULL), Open(NULL), Connect(NULL), OpenRequest(NULL), SetOption(NULL),
              SetTimeouts(NULL), SendRequest(NULL), ReceiveResponse(NULL), QueryDataAvailable(NULL),
              ReadData(NULL), CloseHandle(NULL), AddRequestHeaders(NULL), QueryHeaders(NULL), ok(false) {
        mod = LoadLibraryA("winhttp.dll");
        if (!mod) return;
        Open = (PFN_WH_OPEN)GetProcAddress(mod, "WinHttpOpen");
        Connect = (PFN_WH_CONNECT)GetProcAddress(mod, "WinHttpConnect");
        OpenRequest = (PFN_WH_OPENREQ)GetProcAddress(mod, "WinHttpOpenRequest");
        SetOption = (PFN_WH_SETOPT)GetProcAddress(mod, "WinHttpSetOption");
        SetTimeouts = (PFN_WH_TIMEOUTS)GetProcAddress(mod, "WinHttpSetTimeouts");
        SendRequest = (PFN_WH_SEND)GetProcAddress(mod, "WinHttpSendRequest");
        ReceiveResponse = (PFN_WH_RECV)GetProcAddress(mod, "WinHttpReceiveResponse");
        QueryDataAvailable = (PFN_WH_QAVAIL)GetProcAddress(mod, "WinHttpQueryDataAvailable");
        ReadData = (PFN_WH_READ)GetProcAddress(mod, "WinHttpReadData");
        CloseHandle = (PFN_WH_CLOSE)GetProcAddress(mod, "WinHttpCloseHandle");
        AddRequestHeaders = (PFN_WH_ADDHEADERS)GetProcAddress(mod, "WinHttpAddRequestHeaders");
        QueryHeaders = (PFN_WH_QUERYHEADERS)GetProcAddress(mod, "WinHttpQueryHeaders");
        ok = Open && Connect && OpenRequest && SetOption && SetTimeouts && SendRequest &&
             ReceiveResponse && QueryDataAvailable && ReadData && CloseHandle;
    }
};
inline WhApi& wh() { static WhApi a; return a; }

struct Url { bool https; std::string host, path; LcuPort port; };
inline bool parse_url(const std::string& u, Url& o) {
    std::string s = u;
    if (s.compare(0, 8, "https://") == 0) { o.https = true; s = s.substr(8); }
    else if (s.compare(0, 7, "http://") == 0) { o.https = false; s = s.substr(7); }
    else return false;
    size_t slash = s.find('/');
    std::string hp = (slash == std::string::npos) ? "/" : s.substr(slash);
    std::string hostport = (slash == std::string::npos) ? s : s.substr(0, slash);
    o.host = hostport; o.port = o.https ? 443 : 80;
    size_t colon = hostport.find(':');
    if (colon != std::string::npos) {
        o.host = hostport.substr(0, colon);
        o.port = (LcuPort)atoi(hostport.substr(colon + 1).c_str());
    }
    o.path = hp.empty() ? "/" : hp;
    return !o.host.empty();
}

typedef std::function<void(long long got, long long total)> ProgressFn;

// 发起一次 GET；textOut 非空时收文本，fileOut 非空时写二进制文件。返回 HTTP 200 且完整读完。
inline bool http_get(const std::string& url, std::string* textOut, const std::string& fileOut,
                     long long* gotBytes, const ProgressFn& prog, std::string& err, int timeoutMs = 12000) {
    WhApi& w = wh();
    if (!w.ok) { err = "WinHTTP 不可用"; return false; }
    Url u;
    if (!parse_url(url, u)) { err = "URL 无效"; return false; }
    bool local = (u.host == "localhost" || u.host == "127.0.0.1" || u.host == "::1");
    DWORD access = local ? 1u /*NO_PROXY*/ : 0u /*DEFAULT_PROXY*/;
    std::wstring wua = utf8_to_wide("LanChat-Updater/1.0");
    LcuHnet hS = w.Open(wua.c_str(), access, NULL, NULL, 0);
    if (!hS) { err = "WinHttpOpen 失败"; return false; }
    DWORD proto = 0x00000800 | 0x00000200 | 0x00000080; // TLS1.2/1.1/1.0
    // Win7 缺 KB3140245 时该选项会失败：直接给出可操作引导，而不是笼统的网络错误。
    if (!w.SetOption(hS, 84 /*SECURE_PROTOCOLS*/, &proto, sizeof(proto)) && lc_is_win7_or_older()) {
        w.CloseHandle(hS);
        err = lc_tls_guidance_text();
        return false;
    }
    DWORD redir = 1 /*ALWAYS*/;
    w.SetOption(hS, 88 /*REDIRECT_POLICY*/, &redir, sizeof(redir));
    w.SetTimeouts(hS, timeoutMs, timeoutMs, timeoutMs * 2, timeoutMs * 2);

    std::wstring whost = utf8_to_wide(u.host);
    std::wstring wpath = utf8_to_wide(u.path);
    LcuHnet hC = w.Connect(hS, whost.c_str(), u.port, 0);
    if (!hC) { w.CloseHandle(hS); err = "连接服务器失败"; return false; }
    DWORD flags = u.https ? 0x00800000u /*FLAG_SECURE*/ : 0;
    LcuHnet hR = w.OpenRequest(hC, L"GET", wpath.c_str(), NULL, NULL, NULL, flags);
    if (!hR) { w.CloseHandle(hC); w.CloseHandle(hS); err = "创建请求失败"; return false; }
    if (u.https) {
        DWORD sec = 0x00001000 | 0x00002000 | 0x00000100 | 0x00000200; // 忽略证书问题
        w.SetOption(hR, 31 /*SECURITY_FLAGS*/, &sec, sizeof(sec));
    }
    w.AddRequestHeaders(hR, L"User-Agent: LanChat-Updater/1.0\r\nAccept: */*\r\n", (DWORD)-1, 0);

    bool ok = false;
    std::ofstream of;
    if (!fileOut.empty()) {
        of.open(fileOut.c_str(), std::ios::binary | std::ios::trunc);
        if (!of) { err = "无法写入临时文件"; goto done; }
    }
    if (!w.SendRequest(hR, NULL, 0, NULL, 0, 0, 0) ||
        !w.ReceiveResponse(hR, NULL)) { err = "请求发送失败"; goto done; }

    {
        DWORD code = 0, sz = sizeof(code);
        if (w.QueryHeaders(hR, 19 /*STATUS_CODE*/ | 0x20000000 /*FLAG_NUMBER*/, &code, &sz, NULL)) {
            if (code != 200) { char b[32]; snprintf(b, sizeof(b), "HTTP %lu", code); err = b; goto done; }
        }
    }
    if (gotBytes) *gotBytes = 0;
    {
        DWORD avail = 0;
        do {
            avail = 0;
            if (!w.QueryDataAvailable(hR, &avail)) break;
            if (avail == 0) break;
            std::vector<char> buf(avail);
            DWORD read = 0;
            if (!w.ReadData(hR, &buf[0], avail, &read) || read == 0) break;
            if (textOut) textOut->append(&buf[0], read);
            if (of.is_open()) of.write(&buf[0], read);
            if (gotBytes) *gotBytes += read;
            if (prog) prog(gotBytes ? *gotBytes : (long long)0, 0);
        } while (avail > 0);
    }
    ok = true;
done:
    if (of.is_open()) of.close();
    w.CloseHandle(hR); w.CloseHandle(hC); w.CloseHandle(hS);
    return ok;
}

inline bool http_get_text(const std::string& url, std::string& out, std::string& err, int timeoutMs = 10000) {
    long long got = 0;
    return http_get(url, &out, "", &got, ProgressFn(), err, timeoutMs);
}
inline bool http_download(const std::string& url, const std::string& dest, long long& got,
                         const ProgressFn& prog, std::string& err, int timeoutMs = 30000) {
    for (int attempt = 0; attempt < 2; ++attempt) {
        got = 0;
        if (http_get(url, NULL, dest, &got, prog, err, timeoutMs) && got > 0) return true;
        Sleep(600);
    }
    return false;
}

// ---------------- Release 发现 + 清单拉取 ----------------
struct ReleaseInfo { std::string tag, manifestUrl; bool found = false; };

inline bool fetch_release_info(const std::string& source, const std::string& owner,
                               const std::string& repo, ReleaseInfo& ri, std::string& err) {
    std::string host, path;
    if (source == "github") {
        host = "api.github.com";
        path = "/repos/" + owner + "/" + repo + "/releases/latest";
    } else {
        host = "gitee.com";
        path = "/api/v5/repos/" + owner + "/" + repo + "/releases/latest";
    }
    std::string resp;
    if (!http_get_text("https://" + host + path, resp, err, 4500) || resp.empty()) return false;
    ri.tag = jstr(resp, "tag_name");
    std::vector<std::string> assets = jobjects(resp, "assets");
    for (size_t i = 0; i < assets.size(); ++i) {
        if (jstr(assets[i], "name") == "latest.json") {
            ri.manifestUrl = jstr(assets[i], "browser_download_url");
            break;
        }
    }
    // 只认 release 资产里真实存在的 latest.json；没有资产即“未发布增量清单”，
    // 不能臆造下载地址去请求（必然 404，会被误报成“检查失败”）。
    ri.found = !ri.tag.empty() || !ri.manifestUrl.empty();
    return ri.found;
}

// 并行竞速 Gitee / GitHub：任一源先拿到合法清单即采用；整体最多等 8 秒，超时 fail-open。
// 返回：0=拿到清单（out 有效）；1=release 可达但没有 latest.json（无增量更新）；2=网络/解析失败。
enum ManifestCheck { MC_OK = 0, MC_NO_MANIFEST = 1, MC_NET_FAIL = 2 };
inline int fetch_manifest(const std::string& owner, const std::string& repo,
                           const std::string& currentVer, Manifest& out, std::string& usedSource) {
    struct RaceResult {
        bool ok = false, noManifest = false;
        Manifest m; std::string src, err;
    };
    // 参数按值传入线程，避免分离后引用悬空
    auto runOne = [](std::string owner, std::string repo, std::string src,
                     std::shared_ptr<RaceResult> r,
                     std::shared_ptr<std::atomic<int>> done) {
        ReleaseInfo ri; std::string err;
        if (!fetch_release_info(src, owner, repo, ri, err)) { r->err = err; done->fetch_add(1); return; }
        if (ri.manifestUrl.empty()) { r->noManifest = true; done->fetch_add(1); return; }
        std::string json;
        if (!http_get_text(ri.manifestUrl, json, err, 6000) || json.empty()) {
            if (err.rfind("HTTP 404", 0) == 0) r->noManifest = true;
            else r->err = err;
            done->fetch_add(1); return;
        }
        Manifest m = parse_manifest(json);
        if (!m.ok) { r->err = m.error; done->fetch_add(1); return; }
        m.source = src;
        if (!m.tag.empty()) m.tag = ri.tag;
        r->m = m; r->src = src; r->ok = true;
        done->fetch_add(1);
    };
    auto rg = std::make_shared<RaceResult>();
    auto rh = std::make_shared<RaceResult>();
    auto done = std::make_shared<std::atomic<int>>(0);
    std::thread tg(runOne, owner, repo, "gitee", rg, done);
    std::thread th(runOne, owner, repo, "github", rh, done);

    bool got = false;
    DWORD deadline = GetTickCount() + 8000;
    while (GetTickCount() < deadline) {
        if (rg->ok) { out = rg->m; usedSource = rg->src; got = true; break; }
        if (rh->ok) { out = rh->m; usedSource = rh->src; got = true; break; }
        if (done->load() >= 2) break;  // 两源都已结束，不必等超时
        Sleep(60);
    }
    // 未完成的线程分离：不阻塞进入主程序，WinHTTP 会在后台自行结束
    if (tg.joinable()) tg.detach();
    if (th.joinable()) th.detach();
    if (got) {
        if (compare_version(out.version, currentVer) <= 0) out.up_to_date = true;
        return MC_OK;
    }
    if (rg->noManifest || rh->noManifest) return MC_NO_MANIFEST;
    out.error = "检查更新超时或网络不可用";
    return MC_NET_FAIL;
}

// ---------------- 本地文件 / 目录工具（ANSI 路径） ----------------
inline bool file_exists(const std::string& p) {
    return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}
// 安装目录下是否已存在指定前缀的版本化 exe（如 server_v*.exe），用于判断该组件是否已安装
inline bool has_versioned_exe(const std::string& root, const std::string& prefix) {
    std::string pattern = root + prefix + "_v*.exe";
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool found = false;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { found = true; break; }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return found;
}
inline std::string dir_name(const std::string& p) {
    size_t s = p.find_last_of("\\/");
    return s == std::string::npos ? "" : p.substr(0, s);
}
inline std::string base_name(const std::string& p) {
    size_t s = p.find_last_of("\\/");
    return s == std::string::npos ? p : p.substr(s + 1);
}
inline bool ensure_parent_dirs(const std::string& filePath) {
    std::string dir = dir_name(filePath);
    if (dir.empty() || file_exists(dir)) return true;
    std::string cur;
    size_t start = 0;
    if (dir.size() >= 3 && dir[1] == ':') { cur = dir.substr(0, 3); start = 3; }
    while (start < dir.size()) {
        size_t p = dir.find('\\', start);
        std::string seg = dir.substr(start, p == std::string::npos ? std::string::npos : p - start);
        if (!seg.empty()) {
            if (!cur.empty() && cur[cur.size()-1] != '\\') cur += "\\";
            cur += seg;
            CreateDirectoryA(cur.c_str(), NULL);
        }
        if (p == std::string::npos) break;
        start = p + 1;
    }
    return file_exists(dir);
}
inline bool remove_dir_tree(const std::string& dir) {
    if (!file_exists(dir)) return true;
    std::string d = dir;
    if (d[d.size()-1] != '\\') d += "\\";
    d += '\0';
    SHFILEOPSTRUCTA op; ZeroMemory(&op, sizeof(op));
    op.wFunc = FO_DELETE;
    op.pFrom = d.c_str();
    op.fFlags = FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI;
    return SHFileOperationA(&op) == 0;
}
inline std::string exe_dir() {
    char buf[MAX_PATH] = {0};
    GetModuleFileNameA(NULL, buf, MAX_PATH);
    std::string p = buf;
    size_t s = p.find_last_of("\\/");
    return s == std::string::npos ? "" : p.substr(0, s + 1);
}

// ---------------- 更新计划 ----------------
struct PendingFile {
    FileEntry e;
    std::string localAcp;
    std::string stageAcp;
};
struct Plan {
    std::string root;
    std::vector<PendingFile> pending;
    std::vector<std::string> missingUrl;
    std::string restartPath;   // 安装后要启动的新 exe（绝对路径）
    bool hasMainExe = false;
};

inline std::string rel_to_acp_path(const std::string& root, const std::string& relUtf8) {
    std::string rel = utf8_to_acp(relUtf8);
    std::replace(rel.begin(), rel.end(), '/', '\\');
    if (root.empty()) return rel;
    if (root[root.size()-1] != '\\') return root + "\\" + rel;
    return root + rel;
}

inline std::string exe_version_from_name(const std::string& name) {
    // client_v9.0.6.exe -> 9.0.6
    size_t v = name.find("_v");
    if (v == std::string::npos) return "";
    size_t st = v + 2;
    size_t en = name.find(".exe", st);
    if (en == std::string::npos) en = name.size();
    return name.substr(st, en - st);
}

inline Plan build_plan(const std::string& rootAcp, const Manifest& m, const std::string& scope) {
    Plan pl;
    pl.root = rootAcp;
    if (!pl.root.empty() && pl.root[pl.root.size()-1] != '\\') pl.root += "\\";
    std::string mainPrefix = (scope == "server") ? "server_v" : "client_v";
    // 客户端更新时，若本机只装了客户端（没有 server_v*.exe），则跳过服务端文件，不凭空安装 server
    bool serverInstalled = (scope == "client") && has_versioned_exe(pl.root, "server");
    std::string bestVer;
    for (size_t i = 0; i < m.files.size(); ++i) {
        const FileEntry& f = m.files[i];
        if (!targets_match(f.targets, scope)) continue;
        std::string entryBase = base_name(f.path);
        if (scope == "client" && !serverInstalled &&
            entryBase.rfind("server_v", 0) == 0 &&
            entryBase.size() > 4 && entryBase.substr(entryBase.size()-4) == ".exe") {
            continue;
        }
        std::string local = rel_to_acp_path(pl.root, f.path);
        bool need = true;
        if (file_exists(local)) {
            std::string hex;
            if (sha256_file(local, hex) && hex == f.sha256) need = false;
        }
        if (need) {
            PendingFile pf; pf.e = f; pf.localAcp = local;
            pf.stageAcp = pl.root + "updates\\stage\\" + utf8_to_acp(f.path);
            std::replace(pf.stageAcp.begin(), pf.stageAcp.end(), '/', '\\');
            pl.pending.push_back(pf);
            if (f.url.empty()) pl.missingUrl.push_back(f.path);
        }
        std::string bn = base_name(local);
        if (bn.compare(0, mainPrefix.size(), mainPrefix) == 0 &&
            bn.size() > 4 && bn.substr(bn.size()-4) == ".exe") {
            std::string ver = exe_version_from_name(bn);
            if (bestVer.empty() || compare_version(ver, bestVer) > 0) {
                bestVer = ver; pl.restartPath = local; pl.hasMainExe = true;
            }
        }
    }
    return pl;
}

// 下载并校验全部待更新文件到 updates\stage；任一失败整体中止（不碰现有文件）
// onFile(idx, gotBytes, totalBytes) 用于界面进度；可为空。
typedef std::function<void(int idx, long long got, long long total)> FileProgressFn;
inline bool stage_downloads(Plan& pl, const FileProgressFn& onFile, std::string& err) {
    std::string stageRoot = pl.root + "updates\\stage";
    remove_dir_tree(stageRoot);
    CreateDirectoryA((pl.root + "updates").c_str(), NULL);
    CreateDirectoryA(stageRoot.c_str(), NULL);
    for (size_t i = 0; i < pl.pending.size(); ++i) {
        PendingFile& pf = pl.pending[i];
        ensure_parent_dirs(pf.stageAcp);
        long long got = 0;
        ProgressFn wrap = [&](long long g, long long) {
            if (onFile) onFile((int)i, g, pf.e.size);
        };
        if (!http_download(pf.e.url, pf.stageAcp, got, wrap, err, 60000)) {
            err = "下载失败：" + pf.e.path + "（" + err + "）";
            return false;
        }
        if (pf.e.size > 0 && got != pf.e.size) { err = "大小不符：" + pf.e.path; return false; }
        std::string hex;
        if (!sha256_file(pf.stageAcp, hex) || hex != pf.e.sha256) {
            err = "校验失败（SHA256 不一致）：" + pf.e.path;
            return false;
        }
    }
    return true;
}

// ---------------- PowerShell 助手：等退出 -> 覆盖 -> 重启 -> 自删 ----------------
inline bool write_helper_and_launch(const Plan& pl, DWORD waitPid, std::string& err) {
    std::string updDir = pl.root + "updates";
    CreateDirectoryA(updDir.c_str(), NULL);
    std::string ps1 = updDir + "\\apply_update.ps1";
    std::string log = updDir + "\\update.log";
    std::string stage = pl.root + "updates\\stage";

    // 脚本内容保持纯 ASCII，避免 cmd/PowerShell 代码页问题；中文只出现在 C++ 界面里。
    std::string s;
    s += "param([int]$WaitPid=0,[string]$Stage='',[string]$Root='',[string]$Restart='',[string]$Log='')\r\n";
    s += "$ErrorActionPreference='Continue'\r\n";
    s += "function Log($m){ try{ Add-Content -LiteralPath $Log -Value ((Get-Date -Format 'HH:mm:ss')+' '+$m) -Encoding UTF8 }catch{} }\r\n";
    s += "Log \"helper start pid=$WaitPid\"\r\n";
    s += "if($WaitPid -gt 0){ try{ Wait-Process -Id $WaitPid -Timeout 60 }catch{ Log 'wait timeout' } }\r\n";
    s += "Start-Sleep -Milliseconds 700\r\n";
    s += "if(Test-Path -LiteralPath $Stage){\r\n";
    s += "  $files = @(Get-ChildItem -LiteralPath $Stage -Recurse -Force | Where-Object { -not $_.PSIsContainer })\r\n";
    s += "  foreach($f in $files){\r\n";
    s += "    $rel = $f.FullName.Substring($Stage.TrimEnd('\\').Length+1)\r\n";
    s += "    $dst = Join-Path $Root $rel\r\n";
    s += "    $dir = Split-Path $dst -Parent\r\n";
    s += "    if(-not (Test-Path -LiteralPath $dir)){ New-Item -ItemType Directory -Path $dir -Force | Out-Null }\r\n";
    s += "    $ok=$false\r\n";
    s += "    for($i=0;$i -lt 15 -and -not $ok;$i++){\r\n";
    s += "      try { Copy-Item -LiteralPath $f.FullName -Destination $dst -Force -ErrorAction Stop; $ok=$true }\r\n";
    s += "      catch {\r\n";
    s += "        try { if(Test-Path -LiteralPath $dst){ Rename-Item -LiteralPath $dst -NewName ([IO.Path]::GetFileName($dst)+'.old_'+[guid]::NewGuid().ToString('N').Substring(0,8)) -Force -ErrorAction Stop } } catch {}\r\n";
    s += "        Start-Sleep -Milliseconds 800\r\n";
    s += "      }\r\n";
    s += "    }\r\n";
    s += "    if($ok){ Log \"copied $rel\" } else { Log \"FAILED $rel\" }\r\n";
    s += "  }\r\n";
    s += "  try { Remove-Item -LiteralPath $Stage -Recurse -Force -ErrorAction SilentlyContinue } catch {}\r\n";
    s += "}\r\n";
    s += "if($Restart -and (Test-Path -LiteralPath $Restart)){ Log \"restart $Restart\"; Start-Process -FilePath $Restart -WorkingDirectory $Root }\r\n";
    s += "else { Log \"restart missing: $Restart\" }\r\n";
    // 把桌面/开始菜单里指向旧版本号 exe 的快捷方式改指到根目录下最新的 client/server exe（重启后再做，避免拖慢启动）。
    s += "try {\r\n";
    s += "  $rootNorm = $Root.TrimEnd('\\')\r\n";
    s += "  function Newest-Exe([string]$prefix){\r\n";
    s += "    $cand = @(Get-ChildItem -LiteralPath $Root -Filter ($prefix + '_v*.exe') -Force -ErrorAction SilentlyContinue | Where-Object { -not $_.PSIsContainer })\r\n";
    s += "    if($cand.Count -eq 0){ return $null }\r\n";
    s += "    $best=$null; $bestV=$null\r\n";
    s += "    foreach($c in $cand){\r\n";
    s += "      $leaf=$c.Name\r\n";
    s += "      if($leaf.StartsWith($prefix+'_v') -and $leaf.EndsWith('.exe')){\r\n";
    s += "        $vt=$leaf.Substring($prefix.Length+2); $vt=$vt.Substring(0,$vt.Length-4)\r\n";
    s += "        $parts=@($vt.Split('.')); while($parts.Count -lt 4){ $parts += '0' }\r\n";
    s += "        try { $v=[version](($parts -join '.')) } catch { $v=$null }\r\n";
    s += "        if($v -and (-not $bestV -or $v -gt $bestV)){ $bestV=$v; $best=$c.FullName }\r\n";
    s += "      }\r\n";
    s += "    }\r\n";
    s += "    if(-not $best){ $best = ($cand | Sort-Object Name -Descending | Select-Object -First 1).FullName }\r\n";
    s += "    return $best\r\n";
    s += "  }\r\n";
    s += "  $newClient = Newest-Exe 'client'\r\n";
    s += "  $newServer = Newest-Exe 'server'\r\n";
    s += "  $lnkDirs = @([Environment]::GetFolderPath('Desktop'), [Environment]::GetFolderPath('CommonDesktopDirectory'), (Join-Path $env:APPDATA 'Microsoft\\Windows\\Start Menu\\Programs\\LAN CHAT'), (Join-Path $env:ProgramData 'Microsoft\\Windows\\Start Menu\\Programs\\LAN CHAT')) | Where-Object { $_ } | Select-Object -Unique\r\n";
    s += "  $sh = New-Object -ComObject WScript.Shell\r\n";
    s += "  foreach($d in $lnkDirs){\r\n";
    s += "    if(-not (Test-Path -LiteralPath $d)){ continue }\r\n";
    s += "    $lnks = @(Get-ChildItem -LiteralPath $d -Filter *.lnk -Force -ErrorAction SilentlyContinue | Where-Object { -not $_.PSIsContainer })\r\n";
    s += "    foreach($lnkFile in $lnks){\r\n";
    s += "      try {\r\n";
    s += "        $sc = $sh.CreateShortcut($lnkFile.FullName)\r\n";
    s += "        $tp = $sc.TargetPath\r\n";
    s += "        if(-not $tp){ continue }\r\n";
    s += "        $leaf = Split-Path $tp -Leaf\r\n";
    s += "        $isCli = ($leaf -like 'client_v*.exe'); $isSrv = ($leaf -like 'server_v*.exe')\r\n";
    s += "        if(($isCli -or $isSrv) -and $tp.StartsWith($rootNorm, [System.StringComparison]::OrdinalIgnoreCase)){\r\n";
    s += "          if($isCli){ $want=$newClient } else { $want=$newServer }\r\n";
    s += "          if($want -and (Test-Path -LiteralPath $want) -and ($tp -ne $want)){\r\n";
    s += "            $sc.TargetPath = $want; $sc.WorkingDirectory = $Root; $sc.Save()\r\n";
    s += "            Log \"shortcut updated $($lnkFile.Name) -> $(Split-Path $want -Leaf)\"\r\n";
    s += "          }\r\n";
    s += "        }\r\n";
    s += "      } catch {}\r\n";
    s += "    }\r\n";
    s += "  }\r\n";
    s += "} catch { Log \"shortcut refresh failed: $($_.Exception.Message)\" }\r\n";
    s += "try { Remove-Item -LiteralPath $MyInvocation.MyCommand.Path -Force -ErrorAction SilentlyContinue } catch {}\r\n";

    {
        std::ofstream o(ps1.c_str(), std::ios::binary | std::ios::trunc);
        if (!o) { err = "无法写助手脚本"; return false; }
        static const unsigned char bom[3] = { 0xEF, 0xBB, 0xBF };
        o.write((const char*)bom, 3);
        o.write(s.data(), (std::streamsize)s.size());
    }

    // 组装参数（路径可能含空格/中文，全部加引号；ShellExecuteA 走 ANSI/GBK）。
    // 关键：去掉路径尾部反斜杠，否则 "C:\dir\" 中的 \" 会被命令行当成转义引号，吞掉后续参数。
    auto q = [](const std::string& x) {
        std::string y = x;
        while (y.size() > 3 && (y[y.size()-1] == '\\' || y[y.size()-1] == '/')) y.erase(y.size()-1);
        return "\"" + y + "\"";
    };
    std::string params = "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File " + q(ps1) +
        " -WaitPid " + std::to_string(waitPid) +
        " -Stage " + q(stage) + " -Root " + q(pl.root) +
        " -Restart " + q(pl.restartPath) + " -Log " + q(log);

    HINSTANCE hr = ShellExecuteA(NULL, "open", "powershell.exe", params.c_str(), NULL, SW_HIDE);
    if ((INT_PTR)hr <= 32) { err = "无法启动更新助手（powershell 不可用）"; return false; }
    return true;
}

// ---------------- 环境开关 ----------------
inline bool env_enabled() {
    char b[8] = {0};
    DWORD n = GetEnvironmentVariableA("LCU_NO_UPDATE", b, sizeof(b));
    return !(n > 0 && b[0] == '1');
}

// ================= 启动进度窗（双端共用，无确认按钮） =================
enum LcuResult { LCU_CONTINUE = 0, LCU_RESTART = 1 };

struct UiState {
    HWND hwnd = NULL;
    HFONT fTitle = NULL, fBody = NULL, fSmall = NULL;
    double dpiScale = 1.0;
    RECT closeRc = {0,0,0,0};
    RECT retryR = {0,0,0,0}, continueR = {0,0,0,0};
    bool hoverClose = false, hoverRetry = false, hoverContinue = false;
    std::mutex mtx;
    int phase = 0;            // 0 检查 1 下载 2 安装重启 3 结束
    int fileIndex = 0, fileCount = 0;
    long long fileGot = 0, fileTotal = 0;
    // v9.0.6：下载速度滑动采样（EMA），供界面显示速度与剩余时间
    long long speedBps = 0;
    DWORD speedTick = 0;
    long long speedLastGot = 0;
    int speedLastIdx = -1;
    std::string status;
    bool restart = false;
    bool finished = false;
    bool failMode = false;    // 失败态：不自动关窗，显示重试/继续按钮
    DWORD finishTick = 0;
    int finishHoldMs = 1500;
    LcuResult result = LCU_CONTINUE;
    std::atomic<bool> retry{false};
    std::atomic<bool> quit{false};
};

static const wchar_t* kWndClass = L"LcuUpdateWndV2";

inline std::wstring lcu_acp_to_wide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), NULL, 0);
    std::wstring w(n, L'\0');
    if (n > 0) MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

inline void lcu_fill_round(HDC hdc, const RECT& r, int rad, COLORREF fill) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pn = CreatePen(PS_SOLID, 1, fill);
    HBRUSH ob = (HBRUSH)SelectObject(hdc, br);
    HPEN op = (HPEN)SelectObject(hdc, pn);
    RoundRect(hdc, r.left, r.top, r.right, r.bottom, rad, rad);
    SelectObject(hdc, ob); SelectObject(hdc, op);
    DeleteObject(br); DeleteObject(pn);
}

inline void lcu_draw_text(HDC hdc, const std::wstring& s, const RECT& rc, HFONT f,
                         COLORREF color, UINT fmt) {
    HFONT of = (HFONT)SelectObject(hdc, f);
    SetTextColor(hdc, color);
    SetBkMode(hdc, TRANSPARENT);
    RECT r = rc;
    DrawTextW(hdc, s.c_str(), -1, &r, fmt);
    SelectObject(hdc, of);
}

inline LRESULT CALLBACK update_wnd_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    UiState* ui = (UiState*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (msg == WM_CREATE) {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lp;
        ui = (UiState*)cs->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)ui);
        int dpi = 96;
        HDC dc = GetDC(NULL);
        if (dc) { dpi = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(NULL, dc); }
        if (dpi < 96) dpi = 96;
        ui->dpiScale = dpi / 96.0;
        auto px = [&](int v) { return MulDiv(v, dpi, 96); };
        ui->fTitle = CreateFontW(-px(13), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        ui->fBody = CreateFontW(-px(10), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        ui->fSmall = CreateFontW(-px(9), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        return 0;
    }
    if (msg == WM_TIMER && ui) {
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    if (msg == WM_MOUSEMOVE && ui) {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        bool hover = PtInRect(&ui->closeRc, pt) != FALSE;
        bool hr = ui->failMode && PtInRect(&ui->retryR, pt) != FALSE;
        bool hc = ui->failMode && PtInRect(&ui->continueR, pt) != FALSE;
        if (hover != ui->hoverClose || hr != ui->hoverRetry || hc != ui->hoverContinue) {
            ui->hoverClose = hover; ui->hoverRetry = hr; ui->hoverContinue = hc;
            InvalidateRect(h, NULL, FALSE);
        }
        TRACKMOUSEEVENT tme; tme.cbSize = sizeof(tme); tme.dwFlags = TME_LEAVE; tme.hwndTrack = h;
        TrackMouseEvent(&tme);
        return 0;
    }
    if (msg == WM_MOUSELEAVE && ui) {
        ui->hoverClose = false; ui->hoverRetry = false; ui->hoverContinue = false;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    if (msg == WM_NCHITTEST && ui) {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ScreenToClient(h, &pt);
        if (PtInRect(&ui->closeRc, pt)) return HTCLIENT;
        return HTCAPTION;  // 整个窗口可拖动
    }
    if (msg == WM_LBUTTONUP && ui) {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        if (ui->failMode) {
            if (PtInRect(&ui->retryR, pt)) {
                ui->retry = true;
                ui->hoverRetry = false;
                InvalidateRect(h, NULL, FALSE);
                return 0;
            }
            if (PtInRect(&ui->continueR, pt)) {
                ui->quit = true;
                DestroyWindow(h);
                return 0;
            }
        }
        if (PtInRect(&ui->closeRc, pt) && (ui->finished || ui->failMode)) {
            ui->quit = true;
            DestroyWindow(h);
        }
        return 0;
    }
    if (msg == WM_PAINT && ui) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        int W = rc.right, H = rc.bottom;
        double s = ui->dpiScale;
        auto px = [&](int v) { return (int)(v * s + 0.5); };

        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, W, H);
        HBITMAP ob = (HBITMAP)SelectObject(mem, bmp);

        // 背景
        HBRUSH bg = CreateSolidBrush(RGB(255, 255, 255));
        FillRect(mem, &rc, bg); DeleteObject(bg);

        // 顶部品牌色块 + L 字
        RECT logo = { px(22), px(20), px(56), px(54) };
        lcu_fill_round(mem, logo, px(9), RGB(37, 99, 235));
        RECT logoT = logo;
        lcu_draw_text(mem, L"L", logoT, ui->fTitle, RGB(255,255,255),
                       DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // 标题与状态
        RECT titleR = { px(66), px(19), W - px(50), px(40) };
        lcu_draw_text(mem, L"LAN CHAT 自动更新", titleR, ui->fTitle, RGB(17,24,39),
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        std::string status; int phase, fi, fc; long long fg, ft, spd; bool fin, fail;
        {
            std::lock_guard<std::mutex> lk(ui->mtx);
            status = ui->status; phase = ui->phase; fi = ui->fileIndex; fc = ui->fileCount;
            fg = ui->fileGot; ft = ui->fileTotal; spd = ui->speedBps;
            fin = ui->finished; fail = ui->failMode;
        }
        RECT subR = { px(66), px(41), W - px(50), px(60) };
        lcu_draw_text(mem, lcu_acp_to_wide(status), subR, ui->fBody, RGB(107,114,128),
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        // 关闭按钮
        bool closable = fin || fail;
        ui->closeRc = { W - px(38), px(14), W - px(12), px(40) };
        if (ui->hoverClose && closable)
            lcu_fill_round(mem, ui->closeRc, px(7), RGB(241,243,248));
        COLORREF xc = closable ? RGB(107,114,128) : RGB(203,209,220);
        int cx = (ui->closeRc.left + ui->closeRc.right) / 2;
        int cy = (ui->closeRc.top + ui->closeRc.bottom) / 2;
        int d = px(5);
        HPEN xp = CreatePen(PS_SOLID, px(2), xc);
        HPEN oxp = (HPEN)SelectObject(mem, xp);
        MoveToEx(mem, cx - d, cy - d, NULL); LineTo(mem, cx + d, cy + d);
        MoveToEx(mem, cx + d, cy - d, NULL); LineTo(mem, cx - d, cy + d);
        SelectObject(mem, oxp); DeleteObject(xp);

        // 分隔线
        HPEN ln = CreatePen(PS_SOLID, 1, RGB(238,241,245));
        HPEN oln = (HPEN)SelectObject(mem, ln);
        MoveToEx(mem, px(22), px(74), NULL); LineTo(mem, W - px(22), px(74));
        SelectObject(mem, oln); DeleteObject(ln);

        // 百分比
        int pct = -1;
        if (phase == 1 && fc > 0) {
            double inFile = (ft > 0) ? (double)fg / (double)ft : 0.0;
            if (inFile < 0) inFile = 0; if (inFile > 1) inFile = 1;
            double frac = (fi + inFile) / fc;
            pct = (int)(frac * 100 + 0.5);
            if (pct > 100) pct = 100;
        } else if (phase == 3) {
            pct = 100;
        }
        if (pct >= 0) {
            wchar_t pctBuf[16]; wsprintfW(pctBuf, L"%d%%", pct);
            RECT pctR = { W - px(90), px(84), W - px(22), px(102) };
            lcu_draw_text(mem, pctBuf, pctR, ui->fSmall, RGB(37,99,235),
                          DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }

        // 进度条轨道
        RECT track = { px(22), px(108), W - px(22), px(114) };
        lcu_fill_round(mem, track, px(3), RGB(237,240,245));
        int trackW = track.right - track.left;
        if (pct >= 0) {
            int fillW = (int)((long long)trackW * pct / 100);
            if (fillW > 0) {
                RECT fill = { track.left, track.top, track.left + fillW, track.bottom };
                lcu_fill_round(mem, fill, px(3), RGB(37,99,235));
            }
        } else {
            //  indeterminate 滑动段
            int segW = px(96);
            int span = trackW + segW;
            int off = (int)((GetTickCount() / 6) % (DWORD)span);
            int segLeft = track.left - segW + off;
            HRGN clip = CreateRectRgn(track.left, track.top, track.right, track.bottom);
            SelectClipRgn(mem, clip);
            RECT seg = { segLeft, track.top, segLeft + segW, track.bottom };
            lcu_fill_round(mem, seg, px(3), RGB(37,99,235));
            SelectClipRgn(mem, NULL);
            DeleteObject(clip);
        }

        // 下载统计：文件序号 / 已下大小 / 速度 / 剩余时间（仅下载阶段）
        if (phase == 1 && fc > 0) {
            std::string stat;
            char numBuf[32];
            snprintf(numBuf, sizeof(numBuf), "文件 %d/%d", fi + 1, fc);
            stat = numBuf;
            if (ft > 0) {
                stat += " · " + format_file_size(fg) + " / " + format_file_size(ft);
                if (spd > 0) {
                    stat += " · " + format_file_size(spd) + "/s";
                    long long remain = ft - fg; if (remain < 0) remain = 0;
                    long long etaSec = remain / spd;
                    if (etaSec > 0) {
                        char etaBuf[24];
                        if (etaSec >= 60) snprintf(etaBuf, sizeof(etaBuf), " · 剩余 %lld分%02lld秒", etaSec / 60, etaSec % 60);
                        else snprintf(etaBuf, sizeof(etaBuf), " · 剩余 %lld秒", etaSec);
                        stat += etaBuf;
                    }
                }
            }
            RECT statR = { px(22), px(118), W - px(22), px(134) };
            lcu_draw_text(mem, lcu_acp_to_wide(stat), statR, ui->fSmall, RGB(107,114,128),
                          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }

        // 底部提示 / 失败详情
        if (fail) {
            RECT detailR = { px(22), px(136), W - px(22), H - px(52) };
            lcu_draw_text(mem, lcu_acp_to_wide(status), detailR, ui->fSmall, RGB(185, 64, 52),
                          DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
            // 重试 / 继续启动 按钮
            int bw = px(96), bh = px(30), by0 = H - px(44), by1 = H - px(16);
            ui->retryR = { W - px(22) - bw, by0, W - px(22), by1 };
            ui->continueR = { ui->retryR.left - bw - px(10), by0, ui->retryR.left - px(10), by1 };
            lcu_fill_round(mem, ui->continueR, px(7),
                           ui->hoverContinue ? RGB(238,241,246) : RGB(245,247,250));
            lcu_draw_text(mem, L"继续启动", ui->continueR, ui->fBody, RGB(75,85,99),
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            lcu_fill_round(mem, ui->retryR, px(7),
                           ui->hoverRetry ? RGB(29,78,216) : RGB(37,99,235));
            lcu_draw_text(mem, L"重试", ui->retryR, ui->fBody, RGB(255,255,255),
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else {
            ui->retryR = {0,0,0,0}; ui->continueR = {0,0,0,0};
            RECT tipR = { px(22), px(138), W - px(22), H - px(14) };
            lcu_draw_text(mem, L"更新期间无需操作，完成后将自动重启；网络异常会直接进入当前版本。",
                          tipR, ui->fSmall, RGB(152,160,176), DT_LEFT | DT_WORDBREAK);
        }

        BitBlt(hdc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob);
        DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps);

        if (fin && !fail) {
            if (ui->finishTick == 0) ui->finishTick = GetTickCount();
            int hold = ui->restart ? 900 : ui->finishHoldMs;
            if (GetTickCount() - ui->finishTick > (DWORD)hold) DestroyWindow(h);
        }
        return 0;
    }
    if (msg == WM_CLOSE) {
        if (ui && (ui->finished || ui->failMode)) { ui->quit = true; DestroyWindow(h); }
        return 0;
    }
    if (msg == WM_DESTROY) {
        if (ui) {
            ui->quit = true;
            if (ui->fTitle) DeleteObject(ui->fTitle);
            if (ui->fBody) DeleteObject(ui->fBody);
            if (ui->fSmall) DeleteObject(ui->fSmall);
        }
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

struct WorkerArg {
    UiState* ui;
    std::string scope, currentVer, owner, repo;
    bool enabled;
};

inline void set_status(UiState* ui, int phase, const std::string& s) {
    std::lock_guard<std::mutex> lk(ui->mtx);
    ui->phase = phase; ui->status = s;
}

inline void update_worker(WorkerArg a) {
    UiState* ui = a.ui;
    auto finish = [&](LcuResult r, const std::string& msg, bool restart, int holdMs = 1500, bool error = false) {
        std::lock_guard<std::mutex> lk(ui->mtx);
        ui->result = r; ui->restart = restart; ui->finished = true; ui->phase = 3;
        ui->status = msg; ui->finishHoldMs = holdMs; ui->failMode = error;
        ui->finishTick = 0;
    };
    if (!a.enabled || !env_enabled()) { finish(LCU_CONTINUE, "", false, 0); return; }

    set_status(ui, 0, "正在检查最新版本…");
    Manifest m; std::string src;
    int mc = fetch_manifest(a.owner, a.repo, a.currentVer, m, src);
    if (mc == MC_NET_FAIL) {
        finish(LCU_CONTINUE,
               "检查更新失败：网络异常，或 Windows 7 缺少 TLS1.2 补丁（KB3140245）。\r\n可点「重试」再次检查，或「继续启动」进入当前版本。",
               false, 0, true);
        return;
    }
    if (mc == MC_NO_MANIFEST || m.up_to_date) {
        finish(LCU_CONTINUE, "当前已是最新版本", false, 700);
        return;
    }

    std::string root = exe_dir();
    Plan pl = build_plan(root, m, a.scope);
    if (pl.pending.empty()) {
        // 清单更新但本地文件都齐：若新主程序已在，直接重启；否则正常进入
        if (pl.hasMainExe && file_exists(pl.restartPath) &&
            compare_version(exe_version_from_name(base_name(pl.restartPath)), a.currentVer) > 0) {
            std::string err;
            if (write_helper_and_launch(pl, GetCurrentProcessId(), err)) {
                finish(LCU_RESTART, "正在重启到新版本…", true); return;
            }
        }
        finish(LCU_CONTINUE, "已是最新", false); return;
    }

    {
        std::lock_guard<std::mutex> lk(ui->mtx);
        ui->fileCount = (int)pl.pending.size(); ui->fileIndex = 0; ui->fileGot = 0; ui->fileTotal = 0;
    }
    set_status(ui, 1, "正在下载更新文件…");
    std::string err;
    FileProgressFn prog = [&](int idx, long long got, long long total) {
        std::lock_guard<std::mutex> lk(ui->mtx);
        // 速度 EMA：每 250ms 采样一次；切换文件时重置基线，避免跨文件误算。
        DWORD now = GetTickCount();
        if (ui->speedLastIdx != idx) {
            ui->speedLastIdx = idx; ui->speedTick = now; ui->speedLastGot = got; ui->speedBps = 0;
        } else if (ui->speedTick != 0 && now - ui->speedTick >= 250) {
            long long dt = (long long)(now - ui->speedTick);
            if (dt > 0 && got >= ui->speedLastGot) {
                long long inst = (got - ui->speedLastGot) * 1000 / dt;
                if (ui->speedBps <= 0) ui->speedBps = inst;
                else ui->speedBps = (ui->speedBps * 3 + inst) / 4;
            }
            ui->speedTick = now; ui->speedLastGot = got;
        }
        ui->fileIndex = idx; ui->fileGot = got; ui->fileTotal = total;
    };
    if (!stage_downloads(pl, prog, err)) {
        finish(LCU_CONTINUE, "更新下载失败：" + err + "\r\n可点「重试」重新下载，或「继续启动」进入当前版本。",
               false, 0, true);
        return;
    }

    // 估算总字节（用于进度），并补一次最终校验由 stage 完成
    set_status(ui, 2, "正在安装并重启…");
    if (pl.restartPath.empty() || !file_exists(pl.restartPath)) {
        // 清单里没有主 exe 路径时，尝试在 stage 中找
        for (size_t i = 0; i < pl.pending.size(); ++i) {
            std::string bn = base_name(pl.pending[i].e.path);
            std::string pre = (a.scope == "server") ? "server_v" : "client_v";
            if (bn.compare(0, pre.size(), pre) == 0 && bn.size() > 4 && bn.substr(bn.size()-4) == ".exe") {
                pl.restartPath = rel_to_acp_path(pl.root, pl.pending[i].e.path);
                break;
            }
        }
    }
    if (pl.restartPath.empty() || !file_exists(pl.restartPath)) {
        finish(LCU_CONTINUE, "更新文件已下载，但未找到新版本程序，已跳过安装。\r\n可点「重试」重新检查，或「继续启动」。",
               false, 0, true);
        return;
    }
    if (!write_helper_and_launch(pl, GetCurrentProcessId(), err)) {
        finish(LCU_CONTINUE, "更新助手启动失败：" + err + "\r\n可点「重试」，或「继续启动」进入当前版本。",
               false, 0, true);
        return;
    }
    finish(LCU_RESTART, "更新完成，正在重启…", true);
}

// 启动前置更新（在主窗口创建前调用）。返回 LCU_RESTART 时调用方应立即 ExitProcess。
inline LcuResult run_startup_update(HINSTANCE hi, const std::string& scope,
                                    const std::string& currentVer, bool enabled,
                                    const std::string& owner, const std::string& repo) {
    if (!enabled || !env_enabled()) return LCU_CONTINUE;

    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc; ZeroMemory(&wc, sizeof(wc));
        wc.lpfnWndProc = update_wnd_proc;
        wc.hInstance = hi;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
        wc.style = CS_DROPSHADOW;
        wc.lpszClassName = kWndClass;
        RegisterClassW(&wc);
        registered = true;
    }

    int dpi = 96;
    HDC dc = GetDC(NULL);
    if (dc) { dpi = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(NULL, dc); }
    if (dpi < 96) dpi = 96;
    int W = MulDiv(430, dpi, 96), H = MulDiv(240, dpi, 96);
    int x = (GetSystemMetrics(SM_CXSCREEN) - W) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - H) / 2;

    UiState ui;
    // 不使用 WS_EX_TOPMOST，避免更新窗一直压在其他窗口之上
    HWND h = CreateWindowExW(WS_EX_APPWINDOW, kWndClass,
                             L"LAN CHAT 自动更新", WS_POPUP,
                             x, y, W, H, NULL, NULL, hi, &ui);
    if (!h) return LCU_CONTINUE;
    ui.hwnd = h;
    HRGN rgn = CreateRoundRectRgn(0, 0, W + 1, H + 1,
                                  MulDiv(14, dpi, 96), MulDiv(14, dpi, 96));
    SetWindowRgn(h, rgn, TRUE);

    ShowWindow(h, SW_SHOW);
    // 仅启动时一次性提到 Z 序顶部并抢前台，不使用 WS_EX_TOPMOST（不会一直压住其他窗口）
    HWND fg = GetForegroundWindow();
    DWORD fgTid = fg ? GetWindowThreadProcessId(fg, NULL) : 0;
    DWORD curTid = GetCurrentThreadId();
    if (fgTid && fgTid != curTid) AttachThreadInput(curTid, fgTid, TRUE);
    SetWindowPos(h, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    BringWindowToTop(h);
    SetForegroundWindow(h);
    if (fgTid && fgTid != curTid) AttachThreadInput(curTid, fgTid, FALSE);
    UpdateWindow(h);
    SetTimer(h, 1, 30, NULL);

    WorkerArg arg; arg.ui = &ui; arg.scope = scope; arg.currentVer = currentVer;
    arg.owner = owner; arg.repo = repo; arg.enabled = enabled;
    // 监督线程：失败态下等待用户「重试 / 继续启动」；重试则在同一线程内重跑 worker。
    std::thread th([&]() {
        for (;;) {
            update_worker(arg);
            while (!ui.quit.load() && !ui.retry.load()) Sleep(120);
            if (ui.quit.load()) break;
            ui.retry = false;
            {
                std::lock_guard<std::mutex> lk(ui.mtx);
                ui.finished = false; ui.failMode = false; ui.status = ""; ui.phase = 0;
                ui.fileIndex = 0; ui.fileCount = 0; ui.fileGot = 0; ui.fileTotal = 0;
                ui.speedBps = 0; ui.speedTick = 0; ui.speedLastGot = 0; ui.speedLastIdx = -1;
                ui.finishTick = 0;
            }
        }
    });

    MSG msg;
    // 注意：不能在 Dispatch 后因 !IsWindow 直接 break——WM_DESTROY 里 PostQuitMessage
    // 产生的 WM_QUIT 还留在队列中，提前跳出会让它泄漏到主窗口消息循环，导致客户端闪退。
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    if (th.joinable()) th.join();
    // 兜底：清掉任何残留 WM_QUIT，避免主程序循环立刻退出
    MSG qmsg;
    while (PeekMessageW(&qmsg, NULL, WM_QUIT, WM_QUIT, PM_REMOVE)) {}
    return ui.result;
}

// ================= 命令行自测：--lcu-test <manifestUrl> <root> <scope> [--apply] =================
inline int cli_run(const std::string& url, const std::string& rootIn, const std::string& scope,
                   bool apply, const std::string& outFile) {
    std::string report;
    auto log = [&](const std::string& s) { report += s; report += "\r\n"; };
    log("LCU CLI test");
    log("url=" + url);
    log("root=" + rootIn + " scope=" + scope + " apply=" + (apply ? "1" : "0"));

    std::string json, err;
    if (!http_get_text(url, json, err, 15000)) { log("FETCH FAIL: " + err); }
    else {
        Manifest m = parse_manifest(json);
        if (!m.ok) { log("PARSE FAIL: " + m.error); }
        else {
            log("manifest version=" + m.version + " files=" + std::to_string(m.files.size()));
            std::string root = rootIn;
            if (!root.empty() && root[root.size()-1] != '\\') root += "\\";
            Plan pl = build_plan(root, m, scope);
            log("pending=" + std::to_string(pl.pending.size()) +
                " missingUrl=" + std::to_string(pl.missingUrl.size()) +
                " restart=" + pl.restartPath);
            std::string derr;
            if (!pl.missingUrl.empty()) {
                log("MISSING URL: " + pl.missingUrl[0]);
            } else if (stage_downloads(pl, FileProgressFn(), derr)) {
                log("STAGE OK");
                for (size_t i = 0; i < pl.pending.size(); ++i)
                    log("  staged: " + pl.pending[i].e.path);
                if (apply && !pl.restartPath.empty()) {
                    std::string herr;
                    if (write_helper_and_launch(pl, GetCurrentProcessId(), herr)) log("HELPER LAUNCHED");
                    else log("HELPER FAIL: " + herr);
                }
            } else {
                log("STAGE FAIL: " + derr);
            }
        }
    }
    if (!outFile.empty()) {
        // 编译期中文字面量是 GBK，报告统一转成 UTF-8 便于脚本/编辑器读取
        std::string utf8 = acp_to_utf8(report);
        std::ofstream o(outFile.c_str(), std::ios::binary | std::ios::trunc);
        o.write(utf8.data(), (std::streamsize)utf8.size());
    }
    // 同时尝试挂到父控制台，方便手工运行查看
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE* fp = NULL; freopen_s(&fp, "CONOUT$", "w", stdout);
        printf("%s\n", report.c_str());
        FreeConsole();
    }
    return report.find("STAGE OK") != std::string::npos || report.find("HELPER LAUNCHED") != std::string::npos ? 0 : 1;
}

// 在 WinMain 最前面调用；返回 -1 表示没有该参数，否则为应退出的进程码。
inline int maybe_cli_test(int argc, wchar_t** argv) {
    int idx = -1;
    for (int i = 1; i < argc; ++i) {
        if (wcscmp(argv[i], L"--lcu-test") == 0) { idx = i; break; }
    }
    if (idx < 0 || idx + 3 >= argc) return -1;
    std::string url = wide_to_utf8(argv[idx + 1]);
    std::string root = wide_to_utf8(argv[idx + 2]);
    std::string scope = wide_to_utf8(argv[idx + 3]);
    bool apply = false; std::string outFile;
    for (int i = idx + 4; i < argc; ++i) {
        if (wcscmp(argv[i], L"--apply") == 0) apply = true;
        else if (wcscmp(argv[i], L"--out") == 0 && i + 1 < argc) outFile = wide_to_utf8(argv[++i]);
    }
    if (scope != "server") scope = "client";
    return cli_run(url, root, scope, apply, outFile);
}

} // namespace lcu

#endif // LC_UPDATE_H
