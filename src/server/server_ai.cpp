// AI 调用段（v9.0.4 M3 从 server.cpp 拆出）：大模型对话、联网检索、工具调用。
#include "server_internal.h"
#include "protocol.h"
#include <windows.h>
#include <functional>
#include <map>
#include <vector>
#include <ctime>
#include <cstdlib>
#include <cstring>
#include <mutex>

string http_post(const string& host, const string& path, const string& body, const string& content_type, const string& auth_header) {
    string result;
    wstring whost(host.begin(), host.end());
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, NULL, 0);
    wchar_t* wpath_buf = new wchar_t[wlen];
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath_buf, wlen);
    wstring wpath(wpath_buf); delete[] wpath_buf;
    int ctlen = MultiByteToWideChar(CP_UTF8, 0, content_type.c_str(), -1, NULL, 0);
    wchar_t* wct_buf = new wchar_t[ctlen];
    MultiByteToWideChar(CP_UTF8, 0, content_type.c_str(), -1, wct_buf, ctlen);
    wstring wct(wct_buf); delete[] wct_buf;
    
    HINTERNET hSession = _WinHttpOpen(L"chat-server/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    DWORD dwProtocols = 0x00000800 | 0x00000200 | 0x00000080;
    _WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &dwProtocols, sizeof(dwProtocols));
    DWORD dwRedirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    _WinHttpSetOption(hSession, WINHTTP_OPTION_REDIRECT_POLICY, &dwRedirect, sizeof(dwRedirect));
    _WinHttpSetTimeouts(hSession, 30000, 30000, 60000, 60000);
    
    HINTERNET hConnect = _WinHttpConnect(hSession, whost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET hRequest = _WinHttpOpenRequest(hConnect, L"POST", wpath.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    DWORD dwSecFlags = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
    _WinHttpSetOption(hRequest, WINHTTP_OPTION_SECURITY_FLAGS, &dwSecFlags, sizeof(dwSecFlags));
    
    wstring headers = L"Content-Type: " + wct + L"\r\n";
    if (!auth_header.empty()) headers += L"Authorization: " + wstring(auth_header.begin(), auth_header.end()) + L"\r\n";
    _WinHttpAddRequestHeaders(hRequest, headers.c_str(), -1, WINHTTP_ADDREQ_FLAG_ADD);
    
    if (_WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, (LPVOID)body.c_str(), (DWORD)body.length(), (DWORD)body.length(), 0)) {
        if (_WinHttpReceiveResponse(hRequest, NULL)) {
            DWORD dwSize = 0;
            do {
                dwSize = 0; _WinHttpQueryDataAvailable(hRequest, &dwSize);
                if (dwSize == 0) break;
                char* buf = new char[dwSize + 1];
                DWORD dwRead = 0;
                if (_WinHttpReadData(hRequest, buf, dwSize, &dwRead)) { buf[dwRead] = 0; result.append(buf, dwRead); }
                delete[] buf;
            } while (dwSize > 0);
        }
    }
    _WinHttpCloseHandle(hRequest); _WinHttpCloseHandle(hConnect); _WinHttpCloseHandle(hSession);
    return result;
}

typedef function<void(const string& utf8_chunk)> StreamCallback;
string http_post_stream(const string& host, const string& path, const string& body, const string& content_type, const string& auth_header, const string& nick, StreamCallback on_chunk) {
    string full_result;
    wstring whost(host.begin(), host.end());
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, NULL, 0);
    wchar_t* wpath_buf = new wchar_t[wlen];
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath_buf, wlen);
    wstring wpath(wpath_buf); delete[] wpath_buf;
    int ctlen = MultiByteToWideChar(CP_UTF8, 0, content_type.c_str(), -1, NULL, 0);
    wchar_t* wct_buf = new wchar_t[ctlen];
    MultiByteToWideChar(CP_UTF8, 0, content_type.c_str(), -1, wct_buf, ctlen);
    wstring wct(wct_buf); delete[] wct_buf;
    
    HINTERNET hSession = _WinHttpOpen(L"chat-server/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    DWORD dwProtocols = 0x00000800 | 0x00000200 | 0x00000080;
    _WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &dwProtocols, sizeof(dwProtocols));
    DWORD dwRedirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    _WinHttpSetOption(hSession, WINHTTP_OPTION_REDIRECT_POLICY, &dwRedirect, sizeof(dwRedirect));
    _WinHttpSetTimeouts(hSession, 30000, 30000, 60000, 60000);
    
    HINTERNET hConnect = _WinHttpConnect(hSession, whost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET hRequest = _WinHttpOpenRequest(hConnect, L"POST", wpath.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    DWORD dwSecFlags = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
    _WinHttpSetOption(hRequest, WINHTTP_OPTION_SECURITY_FLAGS, &dwSecFlags, sizeof(dwSecFlags));
    
    wstring headers = L"Content-Type: " + wct + L"\r\n";
    if (!auth_header.empty()) headers += L"Authorization: " + wstring(auth_header.begin(), auth_header.end()) + L"\r\n";
    _WinHttpAddRequestHeaders(hRequest, headers.c_str(), -1, WINHTTP_ADDREQ_FLAG_ADD);
    
    if (_WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, (LPVOID)body.c_str(), (DWORD)body.length(), (DWORD)body.length(), 0)) {
        if (_WinHttpReceiveResponse(hRequest, NULL)) {
            string buffer;
            DWORD dwSize = 0;
            do {
                dwSize = 0; _WinHttpQueryDataAvailable(hRequest, &dwSize);
                if (dwSize == 0) break;
                char* buf = new char[dwSize + 1];
                DWORD dwRead = 0;
                if (_WinHttpReadData(hRequest, buf, dwSize, &dwRead)) { buf[dwRead] = 0; buffer.append(buf, dwRead); }
                delete[] buf;
                
                size_t pos;
                while ((pos = buffer.find('\n')) != string::npos) {
                    string line = buffer.substr(0, pos);
                    buffer.erase(0, pos + 1);
                    if (!line.empty() && line.back() == '\r') line.pop_back();
                    if (line.find("data: ") == 0) {
                        string data = line.substr(6);
                        if (data == LC_TAG_DONE) break;
                        
                        bool stop = false;
                        { lock_guard<mutex> lock(g_ai_stop_mutex); if (g_ai_stop[nick]) stop = true; }
                        if (stop) break;
                        
                        size_t dp = data.find("\"delta\"");
                        if (dp != string::npos) {
                            string chunk = json_get_string(data, "content", dp);
                            if (!chunk.empty()) { on_chunk(chunk); full_result += chunk; }
                        }
                    }
                }
            } while (dwSize > 0);
        }
    }
    _WinHttpCloseHandle(hRequest); _WinHttpCloseHandle(hConnect); _WinHttpCloseHandle(hSession);
    return full_result;
}

// ============ 联网检索：真实抓取 + DeepSeek 归纳 ============
string strip_tags(const string& s) {
    string r; bool inside = false;
    for (char c : s) {
        if (c == '<') { inside = true; continue; }
        if (c == '>') { inside = false; continue; }
        if (!inside) r += c;
    }
    return r;
}

string html_decode(const string& s) {
    string t = s;
    struct { const char* k; const char* v; } ent[] = {
        {"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""},
        {"&#39;", "'"}, {"&apos;", "'"}, {"&nbsp;", " "},
        {"&mdash;", "-"}, {"&ndash;", "-"}, {"&hellip;", "..."}
    };
    for (size_t i = 0; i < sizeof(ent) / sizeof(ent[0]); i++) {
        size_t p;
        while ((p = t.find(ent[i].k)) != string::npos) t.replace(p, strlen(ent[i].k), ent[i].v);
    }
    return t;
}

string trim_str(const string& s) {
    size_t b = s.find_first_not_of(" \t\r\n");
    if (b == string::npos) return "";
    size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

string extract_tag(const string& xml, const string& tag) {
    string open_tag = "<" + tag + ">", close_tag = "</" + tag + ">";
    size_t p = xml.find(open_tag);
    if (p == string::npos) return "";
    p += open_tag.length();
    size_t e = xml.find(close_tag, p);
    if (e == string::npos) return "";
    return xml.substr(p, e - p);
}

// HTTPS GET（真实联网请求，最多 30 秒超时）
string http_get_https(const string& host, const string& path) {
    string result;
    if (!_WinHttpOpen) return "";
    wstring whost(host.begin(), host.end());
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, NULL, 0);
    if (wlen <= 0) return "";
    wchar_t* wpath_buf = new wchar_t[wlen];
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath_buf, wlen);
    wstring wpath(wpath_buf); delete[] wpath_buf;

    HINTERNET hSession = _WinHttpOpen(L"chat-server/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return "";
    DWORD dwProtocols = 0x00000800 | 0x00000200 | 0x00000080;
    _WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &dwProtocols, sizeof(dwProtocols));
    DWORD dwRedirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    _WinHttpSetOption(hSession, WINHTTP_OPTION_REDIRECT_POLICY, &dwRedirect, sizeof(dwRedirect));
    _WinHttpSetTimeouts(hSession, 15000, 15000, 30000, 30000);

    HINTERNET hConnect = _WinHttpConnect(hSession, whost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET hRequest = _WinHttpOpenRequest(hConnect, L"GET", wpath.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    DWORD dwSecFlags = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
    _WinHttpSetOption(hRequest, WINHTTP_OPTION_SECURITY_FLAGS, &dwSecFlags, sizeof(dwSecFlags));
    _WinHttpAddRequestHeaders(hRequest, L"User-Agent: Mozilla/5.0 (Windows NT 10.0; Win64; x64)\r\nAccept: */*\r\nAccept-Language: zh-CN,zh;q=0.9\r\n", -1, WINHTTP_ADDREQ_FLAG_ADD);

    if (_WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        if (_WinHttpReceiveResponse(hRequest, NULL)) {
            DWORD dwSize = 0;
            do {
                dwSize = 0; _WinHttpQueryDataAvailable(hRequest, &dwSize);
                if (dwSize == 0) break;
                char* buf = new char[dwSize + 1];
                DWORD dwRead = 0;
                if (_WinHttpReadData(hRequest, buf, dwSize, &dwRead)) { buf[dwRead] = 0; result.append(buf, dwRead); }
                delete[] buf;
            } while (dwSize > 0);
        }
    }
    _WinHttpCloseHandle(hRequest); _WinHttpCloseHandle(hConnect); _WinHttpCloseHandle(hSession);
    return result;
}

// DeepSeek 网页搜索（主搜索源，复用 DeepSeek API Key）
string fetch_deepseek_snippets(const string& query_utf8, int& out_count) {
    out_count = 0;
    if (g_ai_api_key.empty() || query_utf8.empty()) return "";
    string body = "{\"query\":\"" + json_escape(query_utf8) + "\",\"count\":8,\"need_content\":false}";
    string resp = http_post("api.deepseek.com", "/v1/tools/search", body, "application/json", "Bearer " + g_ai_api_key);
    if (resp.empty()) return "";
    size_t p = resp.find("\"results\"");
    if (p == string::npos) return "";

    string out; int idx = 0;
    while (idx < 8) {
        size_t np = resp.find("\"title\"", p);
        if (np == string::npos) break;
        size_t next = resp.find("\"title\"", np + 1);
        if (next == string::npos) next = resp.length();
        string title = trim_str(json_get_string(resp, "title", np));
        string url;
        size_t up = resp.find("\"url\"", np);
        if (up != string::npos && up < next) url = trim_str(json_get_string(resp, "url", up));
        string snip;
        size_t sp = resp.find("\"snippet\"", np);
        if (sp != string::npos && sp < next) snip = trim_str(json_get_string(resp, "snippet", sp));
        if (snip.length() > 300) snip = snip.substr(0, 300) + "...";
        if (!title.empty() || !snip.empty()) {
            idx++;
            out += to_string(idx) + ". " + title + " | " + snip + "\n";
            if (!url.empty()) out += "   来源: " + url + "\n";
        }
        p = next;
    }
    out_count = idx;
    return out;
}
// 抓取 Bing 的 RSS 搜索结果，返回 UTF-8 片段文本
string fetch_search_snippets(const string& query_utf8, int& out_count) {
    out_count = 0;
    if (query_utf8.empty()) return "";
    string q = url_encode(query_utf8);
    string path = "/search?q=" + q + "&format=rss&count=10&setlang=zh-Hans";
    string xml = http_get_https("cn.bing.com", path);
    if (xml.find("<item>") == string::npos) xml = http_get_https("www.bing.com", path);
    if (xml.empty()) return "";

    string out; int idx = 0;
    size_t pos = 0;
    while ((pos = xml.find("<item>", pos)) != string::npos && idx < 8) {
        size_t end = xml.find("</item>", pos);
        if (end == string::npos) break;
        string item = xml.substr(pos, end - pos);
        string title = trim_str(html_decode(strip_tags(extract_tag(item, "title"))));
        string desc = trim_str(html_decode(strip_tags(extract_tag(item, "description"))));
        string link = trim_str(extract_tag(item, "link"));
        if (desc.length() > 300) desc = desc.substr(0, 300) + "...";
        if (title.empty() && desc.empty()) { pos = end + 7; continue; }
        idx++;
        out += to_string(idx) + ". " + title + " | " + desc + "\n";
        if (!link.empty()) out += "   来源: " + link + "\n";
        pos = end + 7;
    }
    out_count = idx;
    return out;
}

// 用 DeepSeek 归纳真实网页片段
string ai_summarize_search(const string& query_utf8, const string& snippets_utf8) {
    string sys = "你是联网搜索归纳助手。根据给出的网页检索片段回答用户问题：先给直接结论，再列 2-4 条关键事实。"
                 "只使用片段中真实存在的信息，绝对不要编造；片段不足时直接说明信息不足。"
                 "使用纯文本，不要 markdown、不要表情符号，200 字以内。";
    string body = "{";
    body += "\"model\":\"" + g_ai_model + "\",";
    body += "\"messages\":[{\"role\":\"system\",\"content\":\"" + json_escape(sys) + "\"},";
    body += "{\"role\":\"user\",\"content\":\"" + json_escape("用户问题：" + query_utf8 + "\n\n网页检索片段：\n" + snippets_utf8) + "\"}],";
    body += "\"max_tokens\":600,\"temperature\":0.2}";
    string resp = http_post("api.deepseek.com", "/chat/completions", body, "application/json", "Bearer " + g_ai_api_key);
    return trim_str(json_get_string(resp, "content"));
}
// ============ 工具实现 ============
string tool_get_time() {
    time_t n = time(0); char b[64];
    strftime(b, sizeof(b), "%Y-%m-%d %H:%M:%S", localtime(&n));
    return string(b);
}

string tool_get_online_users() {
    string list; int cnt = 0;
    lock_guard<mutex> lock(clients_mutex);
    for (auto& pair : users) {
        if (!pair.second.nickname.empty()) {
            if (cnt > 0) list += ", ";
            list += pair.second.nickname + "(" + pair.second.room + ")";
            cnt++;
        }
    }
    if (cnt == 0) return "No users online";
    return to_string(cnt) + " users online: " + list;
}

string tool_get_room_list() {
    string list; int cnt = 0;
    for (auto& r : rooms_map) {
        if (cnt > 0) list += ", ";
        list += r.first;
        if (r.second.is_private) list += "(private)";
        cnt++;
    }
    return to_string(cnt) + " rooms: " + list;
}

string tool_calculate(const string& expr) {
    const char* p = expr.c_str(); char* end;
    double v = strtod(p, &end);
    if (end == p) return "Invalid expression";
    double acc = v; const char* q = end;
    while (*q) {
        while (*q == ' ') q++;
        char op = *q++;
        if (op != '+' && op != '-' && op != '*' && op != '/') break;
        while (*q == ' ') q++;
        double r = strtod(q, &end); q = end;
        switch (op) {
            case '+': acc += r; break; case '-': acc -= r; break;
            case '*': acc *= r; break; case '/': if (r != 0) acc /= r; break;
        }
    }
    char buf[64]; sprintf(buf, "%.10g", acc);
    return string(buf);
}

string tool_web_search(const string& query) {
    if (query.empty()) return "搜索关键词为空";
    int cnt = 0;
    string snippets = fetch_deepseek_snippets(query, cnt);
    string source = "DeepSeek";
    if (cnt == 0) {
        snippets = fetch_search_snippets(query, cnt);
        source = "必应";
    }
    if (cnt == 0) {
        return utf8_to_gbk("实时检索失败：没有取到任何网页结果（可能网络受限或搜索源不可达）。"
                           "请在回答里明确说明“未能联网核实，以下为模型已有知识”，不要编造最新数据。");
    }
    string ans = ai_summarize_search(query, snippets);
    if (ans.empty()) {
        return utf8_to_gbk("已联网抓取到 " + to_string(cnt) + " 条网页结果，但摘要生成失败，以下是原始片段：\n" + snippets);
    }
    return utf8_to_gbk("【联网检索：" + source + " 真实抓取 " + to_string(cnt) + " 条网页结果】\n" + ans);
}

struct ToolDef { string name, description, params_schema; };
vector<ToolDef> g_tools = {
    {"get_current_time", "Get current time", R"({"type":"object","properties":{}})"},
    {"get_online_users", "Get list of online users", R"({"type":"object","properties":{}})"},
    {"get_room_list", "Get list of chat rooms", R"({"type":"object","properties":{}})"},
    {"calculate", "Calculate a simple math expression", R"({"type":"object","properties":{"expression":{"type":"string"}},"required":["expression"]})"},
    {"web_search", "MUST USE for news, current events, real-time information", R"({"type":"object","properties":{"query":{"type":"string"}},"required":["query"]})"}
};

string build_tools_json() {
    string s = "[";
    for (size_t i = 0; i < g_tools.size(); i++) {
        if (i > 0) s += ",";
        s += "{\"type\":\"function\",\"function\":{";
        s += "\"name\":\"" + g_tools[i].name + "\",";
        s += "\"description\":\"" + json_escape(g_tools[i].description) + "\",";
        s += "\"parameters\":" + g_tools[i].params_schema + "}}";
    }
    return s + "]";
}

string execute_tool(const string& name, const string& args_json, SOCKET requester, const string& requester_nick) {
    send_msg(requester, LC_TAG_AI_TOOL_START + name + "|" + utf8_to_gbk(args_json));
    string result = "";
    if (name == "get_current_time") result = tool_get_time();
    else if (name == "get_online_users") result = tool_get_online_users();
    else if (name == "get_room_list") result = tool_get_room_list();
    else if (name == "calculate") result = tool_calculate(json_get_string(args_json, "expression"));
    else if (name == "web_search") result = tool_web_search(json_get_string(args_json, "query"));
    else result = "Unknown tool";
    send_msg(requester, LC_TAG_AI_TOOL_END + name + "|完成 · 返回 " + to_string(result.length()) + " 字节");
    return result;
}

string ask_ai_with_context(const string& question, const string& nick, SOCKET requester) {
    if (g_ai_api_key.empty()) return "AI not configured";
    string q_utf8 = gbk_to_utf8(question);
    
    { lock_guard<mutex> lock(g_ai_stop_mutex); g_ai_stop[nick] = false; }

    vector<pair<string, string>> hist;
    {
        lock_guard<mutex> lock(g_ai_ctx_mutex);
        auto& ctx = g_ai_contexts[nick];
        if (time(0) - ctx.last_active > 1800) ctx.history.clear();
        hist = ctx.history;
        if (hist.size() > 5) hist.erase(hist.begin(), hist.end() - 5);
    }
    
    string messages = "[";
    messages += "{\"role\":\"system\",\"content\":\"" + json_escape(g_ai_system) + "\"}";
    for (auto& p : hist) {
        messages += ",{\"role\":\"user\",\"content\":\"" + json_escape(p.first) + "\"}";
        messages += ",{\"role\":\"assistant\",\"content\":\"" + json_escape(p.second) + "\"}";
    }
    messages += ",{\"role\":\"user\",\"content\":\"" + json_escape(q_utf8) + "\"}";
    messages += "]";
    
    for (int round = 0; round < 3; round++) {
        string body = "{";
        body += "\"model\":\"" + g_ai_model + "\",";
        body += "\"messages\":" + messages + ",";
        if (round == 0) {
            body += "\"tools\":" + build_tools_json() + ",";
            body += "\"tool_choice\":\"auto\",";
        }
        body += "\"max_tokens\":800,\"temperature\":0.7}";
        
        string resp = http_post("api.deepseek.com", "/chat/completions", body, "application/json", "Bearer " + g_ai_api_key);
        if (resp.empty()) return "AI request failed";
        
        if (resp.find("\"error\"") != string::npos) return "[AI Error]";
        size_t msg_pos = resp.find("\"message\"");
        if (msg_pos == string::npos) return "[Parse failed]";
        size_t tc_pos = resp.find("\"tool_calls\"", msg_pos);
        
        if (tc_pos != string::npos) {
            size_t fc_pos = resp.find("\"function\"", tc_pos);
            if (fc_pos != string::npos) {
                string func_name = json_get_string(resp, "name", fc_pos);
                string func_args = json_get_string(resp, "arguments", fc_pos);
                string tool_result = execute_tool(func_name, func_args, requester, nick);
                string tool_result_utf8 = gbk_to_utf8(tool_result);
                
                messages = "[";
                messages += "{\"role\":\"system\",\"content\":\"" + json_escape(g_ai_system) + "\"}";
                for (auto& p : hist) {
                    messages += ",{\"role\":\"user\",\"content\":\"" + json_escape(p.first) + "\"}";
                    messages += ",{\"role\":\"assistant\",\"content\":\"" + json_escape(p.second) + "\"}";
                }
                messages += ",{\"role\":\"user\",\"content\":\"" + json_escape(q_utf8) + "\"}";
                messages += ",{\"role\":\"assistant\",\"content\":\"I called a tool.\"}";
                messages += ",{\"role\":\"user\",\"content\":\"Function " + func_name + " returned: " + json_escape(tool_result_utf8) + " Now answer the user's question in plain text; if you show code, wrap it in a fenced code block with the language tag.\"}";
                messages += "]";
                continue;
            }
        }
        break;
    }
    
    string body = "{";
    body += "\"model\":\"" + g_ai_model + "\",";
    body += "\"messages\":" + messages + ",";
    body += "\"max_tokens\":800,\"temperature\":0.7,\"stream\":true}";
    
    send_msg(requester, LC_TAG_AI_STREAM_START);
    string full = http_post_stream("api.deepseek.com", "/chat/completions", body, "application/json", "Bearer " + g_ai_api_key, nick,
        [&](const string& utf8_chunk) {
            string chunk_gbk = utf8_to_gbk(utf8_chunk);
            send_msg(requester, LC_TAG_AI_STREAM_CHUNK + chunk_gbk);
        });
    send_msg(requester, LC_TAG_AI_STREAM_END);
    
    {
        lock_guard<mutex> lock(g_ai_ctx_mutex);
        auto& ctx = g_ai_contexts[nick];
        ctx.history.push_back({q_utf8, full});
        ctx.last_active = time(0);
        if (ctx.history.size() > 10) ctx.history.erase(ctx.history.begin());
    }
    return utf8_to_gbk(full);
}
