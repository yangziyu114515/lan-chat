// LanChat 原生在线安装器（C++/Win32，无 NSIS / PowerShell / 第三方运行库）
// 功能：检测 Gitee/GitHub latest.json，按清单下载、校验、安装、创建快捷方式并注册卸载。
#include <windows.h>
#include <winhttp.h>
#include <wincrypt.h>
#include <shlobj.h>
#include <commctrl.h>
#include <objbase.h>

#include <string>
#include <vector>
#include <functional>
#include <algorithm>
#include <cstdio>
#include <cstdarg>

#ifndef CALG_SHA_256
#define CALG_SHA_256 0x0000800c
#endif

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "comctl32.lib")

static const wchar_t* APP_NAME = L"LAN CHAT";
static const wchar_t* APP_REG = L"Software\\LanChat";
static const wchar_t* UNINST_REG = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\LanChat";
static const wchar_t* OWNER = L"yangziyu114515";
static const wchar_t* REPO = L"lan-chat";

static const UINT WM_APP_LOG = WM_APP + 1;
static const UINT WM_APP_PROGRESS = WM_APP + 2;
static const UINT WM_APP_DONE = WM_APP + 3;

struct FileEntry {
    std::wstring path;
    std::wstring url;
    std::wstring sha256;
    std::wstring targets;
    unsigned long long size = 0;
};

struct Manifest {
    std::wstring version;
    std::wstring tag;
    std::vector<FileEntry> files;
};

struct InstallOptions {
    std::wstring dir;
    bool server = false;
    bool vlc = true;
    bool clientShortcut = true;
    bool serverShortcut = true;
    bool silent = false;
};

struct InstallResult {
    bool ok = false;
    std::wstring message;
    std::wstring clientExe;
    std::wstring serverExe;
};

struct ProgressMsg {
    int percent;
    std::wstring status;
};

typedef std::function<void(const std::wstring&)> LogFn;
typedef std::function<void(int, const std::wstring&)> ProgressFn;

// ---------------- 基础工具 ----------------

static std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

static std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

static std::wstring FormatW(const wchar_t* fmt, ...) {
    wchar_t buf[2048];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf_s(buf, _countof(buf), _TRUNCATE, fmt, args);
    va_end(args);
    return std::wstring(buf);
}

static bool FileExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static bool DirExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static std::wstring Env(const wchar_t* name, const std::wstring& fallback = L"") {
    wchar_t buf[MAX_PATH * 2] = {0};
    DWORD n = GetEnvironmentVariableW(name, buf, _countof(buf));
    if (n > 0 && n < _countof(buf)) return std::wstring(buf);
    return fallback;
}

static std::wstring LocalAppDataDir() {
    wchar_t buf[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, buf))) return buf;
    return Env(L"LOCALAPPDATA", Env(L"USERPROFILE", L"C:\\"));
}

static std::wstring DesktopDir() {
    wchar_t buf[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, buf))) return buf;
    return Env(L"USERPROFILE") + L"\\Desktop";
}

static std::wstring StartMenuProgramsDir() {
    wchar_t buf[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAMS, nullptr, 0, buf))) return buf;
    return Env(L"APPDATA") + L"\\Microsoft\\Windows\\Start Menu\\Programs";
}

static bool EnsureDirectory(const std::wstring& dir) {
    if (dir.empty()) return false;
    if (DirExists(dir)) return true;
    size_t pos = dir.find_last_of(L"\\/");
    if (pos != std::wstring::npos && pos > 0) {
        if (!EnsureDirectory(dir.substr(0, pos))) return false;
    }
    return CreateDirectoryW(dir.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}

static bool EnsureParentDirectory(const std::wstring& file) {
    size_t pos = file.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return true;
    return EnsureDirectory(file.substr(0, pos));
}

static std::wstring NormalizeRelativePath(std::wstring p) {
    std::replace(p.begin(), p.end(), L'/', L'\\');
    while (!p.empty() && (p.front() == L'\\' || p.front() == L'/')) p.erase(p.begin());
    if (p.find(L"..") != std::wstring::npos) return L"";
    return p;
}

static bool SetRegString(HKEY root, const std::wstring& subkey, const std::wstring& name, const std::wstring& value) {
    HKEY hk = nullptr;
    DWORD disp = 0;
    LONG rc = RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &hk, &disp);
    if (rc != ERROR_SUCCESS) return false;
    rc = RegSetValueExW(hk, name.c_str(), 0, REG_SZ, (const BYTE*)value.c_str(),
                        (DWORD)((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(hk);
    return rc == ERROR_SUCCESS;
}

static bool SetRegDword(HKEY root, const std::wstring& subkey, const std::wstring& name, DWORD value) {
    HKEY hk = nullptr;
    DWORD disp = 0;
    LONG rc = RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &hk, &disp);
    if (rc != ERROR_SUCCESS) return false;
    rc = RegSetValueExW(hk, name.c_str(), 0, REG_DWORD, (const BYTE*)&value, sizeof(value));
    RegCloseKey(hk);
    return rc == ERROR_SUCCESS;
}

static std::wstring ReadRegString(HKEY root, const std::wstring& subkey, const std::wstring& name) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subkey.c_str(), 0, KEY_READ, &hk) != ERROR_SUCCESS) return L"";
    wchar_t buf[MAX_PATH * 2] = {0};
    DWORD size = sizeof(buf), type = 0;
    LONG rc = RegQueryValueExW(hk, name.c_str(), nullptr, &type, (BYTE*)buf, &size);
    RegCloseKey(hk);
    if (rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ)) return buf;
    return L"";
}

// ---------------- HTTP / WinHTTP ----------------

static bool CrackUrl(const std::wstring& url, URL_COMPONENTS& uc, wchar_t* host, size_t hostCount,
                     wchar_t* path, size_t pathCount) {
    ZeroMemory(&uc, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = (DWORD)hostCount;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = (DWORD)pathCount;
    return WinHttpCrackUrl(url.c_str(), (DWORD)url.size(), 0, &uc) != FALSE;
}

static HINTERNET OpenSession() {
    HINTERNET h = WinHttpOpen(L"LanChatNativeSetup/9.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!h) return nullptr;
    WinHttpSetTimeouts(h, 15000, 15000, 30000, 90000);
    DWORD protocols = 0x00000800 | 0x00000200; // TLS1.2 | TLS1.1，旧系统忽略不支持项
    WinHttpSetOption(h, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));
    return h;
}

static HINTERNET OpenRequest(HINTERNET session, const std::wstring& url, const wchar_t* method) {
    wchar_t host[256] = {0}, path[4096] = {0};
    URL_COMPONENTS uc;
    if (!CrackUrl(url, uc, host, _countof(host), path, _countof(path))) return nullptr;

    HINTERNET connect = WinHttpConnect(session, host, uc.nPort, 0);
    if (!connect) return nullptr;

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET request = WinHttpOpenRequest(connect, method, path, nullptr, WINHTTP_NO_REFERER,
                                           WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!request) {
        WinHttpCloseHandle(connect);
        return nullptr;
    }
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect));
    WinHttpAddRequestHeaders(request, L"User-Agent: LanChatNativeSetup/9.0\r\nAccept: */*\r\n",
                            (DWORD)-1L, WINHTTP_ADDREQ_FLAG_ADD);
    return request;
}

static bool QueryStatusCode(HINTERNET request, DWORD& code) {
    DWORD size = sizeof(code);
    return WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                              WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX) != FALSE;
}

static bool HttpGetString(const std::wstring& url, std::string& body, std::wstring& err) {
    HINTERNET session = OpenSession();
    if (!session) { err = L"WinHTTP 初始化失败"; return false; }
    HINTERNET request = OpenRequest(session, url, L"GET");
    if (!request) {
        err = L"无法创建 HTTP 请求：" + url;
        WinHttpCloseHandle(session);
        return false;
    }

    bool ok = false;
    if (WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(request, nullptr)) {
        DWORD code = 0;
        if (QueryStatusCode(request, code) && code >= 200 && code < 300) {
            char buf[65536];
            DWORD read = 0;
            while (WinHttpReadData(request, buf, sizeof(buf), &read) && read > 0) {
                body.append(buf, read);
            }
            ok = true;
        } else {
            err = FormatW(L"HTTP %lu", code);
        }
    } else {
        err = FormatW(L"网络请求失败（%lu）", GetLastError());
    }

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(session);
    return ok;
}

static bool HttpDownloadFile(const std::wstring& url, const std::wstring& outPath,
                             const ProgressFn& progress, std::wstring& err) {
    HINTERNET session = OpenSession();
    if (!session) { err = L"WinHTTP 初始化失败"; return false; }
    HINTERNET request = OpenRequest(session, url, L"GET");
    if (!request) {
        err = L"无法创建下载请求";
        WinHttpCloseHandle(session);
        return false;
    }

    bool ok = false;
    HANDLE file = INVALID_HANDLE_VALUE;
    if (WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(request, nullptr)) {
        DWORD code = 0;
        if (QueryStatusCode(request, code) && code >= 200 && code < 300) {
            DWORD total = 0, size = sizeof(total);
            WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &total, &size, WINHTTP_NO_HEADER_INDEX);

            file = CreateFileW(outPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file != INVALID_HANDLE_VALUE) {
                char buf[65536];
                DWORD read = 0;
                unsigned long long done = 0;
                bool readOk = true;
                while (WinHttpReadData(request, buf, sizeof(buf), &read) && read > 0) {
                    DWORD written = 0;
                    if (!WriteFile(file, buf, read, &written, nullptr) || written != read) {
                        readOk = false;
                        break;
                    }
                    done += read;
                    if (progress) progress((int)(total ? done * 100ULL / total : 0),
                                           FormatW(L"已下载 %llu / %lu KB", done / 1024, total / 1024));
                }
                if (readOk) ok = true;
            } else {
                err = L"无法创建临时文件：" + outPath;
            }
        } else {
            err = FormatW(L"下载失败 HTTP %lu", code);
        }
    } else {
        err = FormatW(L"下载请求失败（%lu）", GetLastError());
    }

    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    if (!ok) DeleteFileW(outPath.c_str());
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(session);
    return ok;
}

// ---------------- 极简 JSON 解析（仅解析 Release 清单的扁平 files 对象） ----------------

static std::string JsonUnescape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 >= s.size()) { out.push_back(s[i]); continue; }
        char c = s[++i];
        switch (c) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': {
                if (i + 4 < s.size()) {
                    unsigned code = 0;
                    sscanf_s(s.c_str() + i + 1, "%4x", &code);
                    if (code < 0x80) out.push_back((char)code);
                    else if (code < 0x800) {
                        out.push_back((char)(0xC0 | (code >> 6)));
                        out.push_back((char)(0x80 | (code & 0x3F)));
                    } else {
                        out.push_back((char)(0xE0 | (code >> 12)));
                        out.push_back((char)(0x80 | ((code >> 6) & 0x3F)));
                        out.push_back((char)(0x80 | (code & 0x3F)));
                    }
                    i += 4;
                }
                break;
            }
            default: out.push_back(c); break;
        }
    }
    return out;
}

static std::string JsonExtractString(const std::string& obj, const char* key) {
    std::string needle = std::string("\"") + key + "\"";
    size_t k = obj.find(needle);
    if (k == std::string::npos) return "";
    size_t colon = obj.find(':', k + needle.size());
    if (colon == std::string::npos) return "";
    size_t q1 = obj.find('"', colon + 1);
    if (q1 == std::string::npos) return "";
    std::string raw;
    for (size_t i = q1 + 1; i < obj.size(); ++i) {
        if (obj[i] == '\\' && i + 1 < obj.size()) { raw.push_back(obj[i]); raw.push_back(obj[i + 1]); ++i; }
        else if (obj[i] == '"') break;
        else raw.push_back(obj[i]);
    }
    return JsonUnescape(raw);
}

static unsigned long long JsonExtractNumber(const std::string& obj, const char* key) {
    std::string needle = std::string("\"") + key + "\"";
    size_t k = obj.find(needle);
    if (k == std::string::npos) return 0;
    size_t colon = obj.find(':', k + needle.size());
    if (colon == std::string::npos) return 0;
    size_t i = colon + 1;
    while (i < obj.size() && (obj[i] == ' ' || obj[i] == '\t' || obj[i] == '\r' || obj[i] == '\n')) ++i;
    return _strtoui64(obj.c_str() + i, nullptr, 10);
}

static std::string ExtractFilesArray(const std::string& json) {
    size_t key = json.find("\"files\"");
    if (key == std::string::npos) return "";
    size_t colon = json.find(':', key + 7);
    if (colon == std::string::npos) return "";
    size_t open = json.find('[', colon + 1);
    if (open == std::string::npos) return "";

    int depth = 0;
    bool inString = false;
    bool escaped = false;
    for (size_t i = open; i < json.size(); ++i) {
        char c = json[i];
        if (inString) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') inString = false;
            continue;
        }
        if (c == '"') inString = true;
        else if (c == '[') ++depth;
        else if (c == ']') {
            --depth;
            if (depth == 0) return json.substr(open + 1, i - open - 1);
        }
    }
    return "";
}

static bool ParseManifest(const std::string& json, Manifest& manifest) {
    manifest.version = Utf8ToWide(JsonExtractString(json, "version"));
    manifest.tag = Utf8ToWide(JsonExtractString(json, "tag"));
    std::string array = ExtractFilesArray(json);
    if (array.empty()) return false;

    size_t pos = 0;
    while (true) {
        size_t a = array.find('{', pos);
        if (a == std::string::npos) break;
        size_t b = array.find('}', a);
        if (b == std::string::npos) break;
        std::string obj = array.substr(a, b - a + 1);
        FileEntry f;
        f.path = Utf8ToWide(JsonExtractString(obj, "path"));
        f.url = Utf8ToWide(JsonExtractString(obj, "url"));
        f.sha256 = Utf8ToWide(JsonExtractString(obj, "sha256"));
        f.targets = Utf8ToWide(JsonExtractString(obj, "targets"));
        f.size = JsonExtractNumber(obj, "size");
        if (!f.path.empty()) manifest.files.push_back(f);
        pos = b + 1;
    }
    return !manifest.files.empty();
}

static std::vector<std::wstring> DetectManifestUrls(std::wstring& err) {
    std::vector<std::wstring> urls;
    auto add = [&](const std::wstring& u) {
        if (u.empty()) return;
        for (const auto& x : urls) if (_wcsicmp(x.c_str(), u.c_str()) == 0) return;
        urls.push_back(u);
    };

    const wchar_t* apis[] = {
        L"https://gitee.com/api/v5/repos/yangziyu114515/lan-chat/releases/latest",
        L"https://api.github.com/repos/yangziyu114515/lan-chat/releases/latest"
    };

    for (const wchar_t* api : apis) {
        std::string body;
        std::wstring e;
        if (!HttpGetString(api, body, e)) continue;
        size_t pos = 0;
        while (true) {
            size_t k = body.find("\"browser_download_url\"", pos);
            if (k == std::string::npos) break;
            size_t q1 = body.find('"', k + 23);
            size_t q2 = body.find('"', q1 + 1);
            if (q1 == std::string::npos || q2 == std::string::npos) break;
            std::string raw = JsonUnescape(body.substr(q1 + 1, q2 - q1 - 1));
            std::wstring url = Utf8ToWide(raw);
            if (url.size() >= 11 && _wcsicmp(url.c_str() + url.size() - 11, L"latest.json") == 0) add(url);
            pos = q2 + 1;
        }
    }

    add(L"https://github.com/yangziyu114515/lan-chat/releases/latest/download/latest.json");
    add(L"https://gitee.com/yangziyu114515/lan-chat/releases/latest/download/latest.json");
    if (urls.empty()) err = L"无法获取最新 Release 信息";
    return urls;
}

static bool LoadManifest(Manifest& manifest, LogFn log, std::wstring& err) {
    std::wstring detectErr;
    std::vector<std::wstring> urls = DetectManifestUrls(detectErr);
    for (const auto& url : urls) {
        if (log) log(L"检测清单：" + url);
        std::string body;
        std::wstring e;
        if (HttpGetString(url, body, e) && ParseManifest(body, manifest)) {
            if (log) log(L"清单加载成功，文件数：" + std::to_wstring(manifest.files.size()));
            return true;
        }
        if (log) log(L"该清单源不可用，尝试下一源…");
    }
    err = L"无法下载或解析 latest.json，请检查网络后重试。";
    DWORD ver = GetVersion();
    DWORD major = LOBYTE(LOWORD(ver));
    DWORD minor = HIBYTE(LOWORD(ver));
    if (major == 6 && minor <= 1) {
        err += L"\nWindows 7 请先确认已安装 SP1、KB3140245，并启用 TLS 1.2 后再试。";
    }
    return false;
}

// ---------------- SHA256 ----------------

static bool Sha256File(const std::wstring& path, std::wstring& hex) {
    HCRYPTPROV prov = 0;
    HCRYPTHASH hash = 0;
    HANDLE file = INVALID_HANDLE_VALUE;
    bool ok = false;

    if (!CryptAcquireContextW(&prov, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return false;
    if (!CryptCreateHash(prov, CALG_SHA_256, 0, 0, &hash)) goto cleanup;

    file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) goto cleanup;

    {
        BYTE buf[65536];
        DWORD read = 0;
        while (ReadFile(file, buf, sizeof(buf), &read, nullptr) && read > 0) {
            if (!CryptHashData(hash, buf, read, 0)) goto cleanup;
        }
    }

    {
        BYTE digest[64] = {0};
        DWORD len = sizeof(digest);
        if (!CryptGetHashParam(hash, HP_HASHVAL, digest, &len, 0)) goto cleanup;
        wchar_t out[129] = {0};
        for (DWORD i = 0; i < len; ++i) _snwprintf_s(out + i * 2, 3, _TRUNCATE, L"%02x", digest[i]);
        hex = out;
        ok = true;
    }

cleanup:
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    if (hash) CryptDestroyHash(hash);
    if (prov) CryptReleaseContext(prov, 0);
    return ok;
}

// ---------------- 快捷方式 / 注册表 / 安装 ----------------

static bool CreateShortcut(const std::wstring& lnkPath, const std::wstring& target,
                           const std::wstring& workDir, const std::wstring& description) {
    EnsureParentDirectory(lnkPath);
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool comReady = SUCCEEDED(com) || com == RPC_E_CHANGED_MODE;
    bool needUninit = (com == S_OK);
    if (!comReady) return false;

    IShellLinkW* link = nullptr;
    IPersistFile* persist = nullptr;
    bool ok = false;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_IShellLinkW, (void**)&link))) {
        link->SetPath(target.c_str());
        link->SetWorkingDirectory(workDir.c_str());
        link->SetDescription(description.c_str());
        link->SetIconLocation(target.c_str(), 0);
        if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, (void**)&persist))) {
            ok = SUCCEEDED(persist->Save(lnkPath.c_str(), TRUE));
            persist->Release();
        }
        link->Release();
    }
    if (needUninit) CoUninitialize();
    return ok;
}

static bool IsServerFile(const std::wstring& p) {
    std::wstring n = p;
    std::replace(n.begin(), n.end(), L'/', L'\\');
    size_t slash = n.find_last_of(L'\\');
    if (slash != std::wstring::npos) n = n.substr(slash + 1);
    return n.rfind(L"server_v", 0) == 0;
}

static bool IsVlcFile(const std::wstring& p) {
    std::wstring n = p;
    std::replace(n.begin(), n.end(), L'/', L'\\');
    return n.rfind(L"vlc\\", 0) == 0 || n == L"vlc";
}

static std::wstring FindExe(const Manifest& m, bool server) {
    for (const auto& f : m.files) {
        if (IsServerFile(f.path) == server) {
            std::wstring n = f.path;
            std::replace(n.begin(), n.end(), L'/', L'\\');
            size_t slash = n.find_last_of(L'\\');
            if (slash != std::wstring::npos) n = n.substr(slash + 1);
            if (n.size() > 4 && _wcsicmp(n.c_str() + n.size() - 4, L".exe") == 0) return n;
        }
    }
    return server ? L"server.exe" : L"client.exe";
}

static void WriteUninstallRegistry(const InstallOptions& opt, const Manifest& manifest,
                                   const std::wstring& clientExe) {
    std::wstring version = manifest.version.empty() ? L"9.0.7" : manifest.version;
    std::wstring clientPath = opt.dir + L"\\" + clientExe;
    SetRegString(HKEY_CURRENT_USER, APP_REG, L"InstallDir", opt.dir);

    SetRegString(HKEY_CURRENT_USER, UNINST_REG, L"DisplayName", L"LAN CHAT " + version);
    SetRegString(HKEY_CURRENT_USER, UNINST_REG, L"DisplayVersion", version);
    SetRegString(HKEY_CURRENT_USER, UNINST_REG, L"Publisher", L"杨子");
    SetRegString(HKEY_CURRENT_USER, UNINST_REG, L"URLInfoAbout", L"https://github.com/yangziyu114515/lan-chat");
    SetRegString(HKEY_CURRENT_USER, UNINST_REG, L"DisplayIcon", clientPath);
    SetRegString(HKEY_CURRENT_USER, UNINST_REG, L"InstallLocation", opt.dir);
    SetRegString(HKEY_CURRENT_USER, UNINST_REG, L"UninstallString",
                 L"\"" + opt.dir + L"\\uninst.exe\" /uninstall");
    SetRegString(HKEY_CURRENT_USER, UNINST_REG, L"QuietUninstallString",
                 L"\"" + opt.dir + L"\\uninst.exe\" /uninstall /S");
    SetRegDword(HKEY_CURRENT_USER, UNINST_REG, L"NoModify", 1);
    SetRegDword(HKEY_CURRENT_USER, UNINST_REG, L"NoRepair", 1);
}

static bool InstallApp(const InstallOptions& opt, InstallResult& result, LogFn log, ProgressFn progress) {
    if (log) log(L"开始原生安装，目录：" + opt.dir);
    if (!EnsureDirectory(opt.dir)) {
        result.message = L"无法创建安装目录：" + opt.dir;
        return false;
    }

    Manifest manifest;
    std::wstring err;
    if (!LoadManifest(manifest, log, err)) {
        result.message = err;
        return false;
    }

    std::vector<FileEntry> selected;
    bool vlcFound = false;
    for (const auto& f : manifest.files) {
        std::wstring rel = NormalizeRelativePath(f.path);
        if (rel.empty()) continue;
        if (IsVlcFile(rel)) {
            vlcFound = true;
            if (!opt.vlc) continue;
        }
        if (IsServerFile(rel) && !opt.server) continue;
        selected.push_back(f);
    }
    if (opt.vlc && !vlcFound && log) log(L"提示：当前清单未包含 vlc 解码包，将跳过该组件；完整离线包仍包含它。");
    if (selected.empty()) {
        result.message = L"没有可安装的文件，请检查组件选择或发布清单。";
        return false;
    }

    int index = 0;
    for (const auto& f : selected) {
        ++index;
        std::wstring rel = NormalizeRelativePath(f.path);
        std::wstring target = opt.dir + L"\\" + rel;
        if (!EnsureParentDirectory(target)) {
            result.message = L"无法创建目录：" + target;
            return false;
        }

        if (FileExists(target) && !f.sha256.empty()) {
            std::wstring actual;
            if (Sha256File(target, actual) && _wcsicmp(actual.c_str(), f.sha256.c_str()) == 0) {
                if (log) log(L"跳过已存在且校验一致：" + rel);
                if (progress) progress(index * 100 / (int)selected.size(), L"已跳过 " + rel);
                continue;
            }
        }

        std::wstring tmp = target + L".lcdownload";
        if (log) log(L"下载 " + rel + L"（" + std::to_wstring(f.size / 1024) + L" KB）");
        std::wstring downloadErr;
        auto fileProgress = [&](int percent, const std::wstring& status) {
            int base = (index - 1) * 100 / (int)selected.size();
            int span = 100 / (int)selected.size();
            if (progress) progress(base + percent * span / 100, status);
        };
        if (!HttpDownloadFile(f.url, tmp, fileProgress, downloadErr)) {
            result.message = L"下载失败：" + rel + L"；" + downloadErr;
            DeleteFileW(tmp.c_str());
            return false;
        }

        if (!f.sha256.empty()) {
            std::wstring actual;
            if (!Sha256File(tmp, actual) || _wcsicmp(actual.c_str(), f.sha256.c_str()) != 0) {
                result.message = L"SHA256 校验失败：" + rel;
                DeleteFileW(tmp.c_str());
                return false;
            }
        }
        if (!MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            result.message = L"安装文件失败：" + rel;
            DeleteFileW(tmp.c_str());
            return false;
        }
        if (log) log(L"完成 " + rel);
    }

    // 接收文件目录与说明
    std::wstring recvDir = opt.dir + L"\\收到的文件";
    EnsureDirectory(recvDir);
    std::wstring recvNote = recvDir + L"\\接收文件说明.txt";
    if (!FileExists(recvNote)) {
        const char* note = "\xEF\xBB\xBFLAN CHAT \xE6\x94\xB6\xE5\x88\xB0\xE7\x9A\x84\xE6\x96\x87\xE4\xBB\xB6\xE3\x80\x81\xE8\xAF\xAD\xE9\x9F\xB3\xE6\xB6\x88\xE6\x81\xAF\xE4\xBC\x9A\xE8\x87\xAA\xE5\x8A\xA8\xE4\xBF\x9D\xE5\xAD\x98\xE5\x9C\xA8\xE6\x9C\xAC\xE6\x96\x87\xE4\xBB\xB6\xE5\xA4\xB9\xE3\x80\x82\r\n";
        HANDLE h = CreateFileW(recvNote.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(h, note, (DWORD)strlen(note), &written, nullptr);
            CloseHandle(h);
        }
    }

    result.clientExe = FindExe(manifest, false);
    result.serverExe = FindExe(manifest, true);

    // 复制自身作为卸载器
    wchar_t self[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, self, _countof(self));
    std::wstring uninst = opt.dir + L"\\uninst.exe";
    if (_wcsicmp(self, uninst.c_str()) != 0) CopyFileW(self, uninst.c_str(), FALSE);

    WriteUninstallRegistry(opt, manifest, result.clientExe);

    std::wstring programDir = StartMenuProgramsDir() + L"\\LAN CHAT";
    EnsureDirectory(programDir);
    std::wstring clientTarget = opt.dir + L"\\" + result.clientExe;
    if (opt.clientShortcut && FileExists(clientTarget)) {
        CreateShortcut(programDir + L"\\LAN CHAT 客户端.lnk", clientTarget, opt.dir, L"LAN CHAT 客户端");
        CreateShortcut(DesktopDir() + L"\\LAN CHAT 客户端.lnk", clientTarget, opt.dir, L"LAN CHAT 客户端");
    }
    if (opt.server && opt.serverShortcut) {
        std::wstring serverTarget = opt.dir + L"\\" + result.serverExe;
        if (FileExists(serverTarget)) {
            CreateShortcut(programDir + L"\\LAN CHAT 服务端.lnk", serverTarget, opt.dir, L"LAN CHAT 服务端");
            CreateShortcut(DesktopDir() + L"\\LAN CHAT 服务端.lnk", serverTarget, opt.dir, L"LAN CHAT 服务端");
        }
    }
    if (opt.clientShortcut || opt.serverShortcut) {
        CreateShortcut(programDir + L"\\卸载 LAN CHAT.lnk", uninst, opt.dir, L"卸载 LAN CHAT");
    }

    if (progress) progress(100, L"安装完成");
    if (log) log(L"安装完成。");
    result.ok = true;
    result.message = L"LAN CHAT 已安装到：" + opt.dir;
    return true;
}

// ---------------- 卸载 ----------------

static void DeleteDirectoryShell(const std::wstring& path) {
    if (!DirExists(path)) return;
    std::wstring from = path + L'\0' + L'\0';
    SHFILEOPSTRUCTW op = {0};
    op.wFunc = FO_DELETE;
    op.pFrom = from.c_str();
    op.fFlags = FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI;
    SHFileOperationW(&op);
}

static void DeleteWildcard(const std::wstring& dir, const std::wstring& pattern) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\" + pattern).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        DeleteFileW((dir + L"\\" + fd.cFileName).c_str());
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static int RunUninstall(bool silent) {
    std::wstring dir = ReadRegString(HKEY_CURRENT_USER, APP_REG, L"InstallDir");
    if (dir.empty()) dir = LocalAppDataDir() + L"\\LanChat";

    if (!silent) {
        int rc = MessageBoxW(nullptr, L"确定要卸载 LAN CHAT 吗？\n\n用户配置、聊天记录和“收到的文件”会尽量保留。",
                              L"卸载 LAN CHAT", MB_YESNO | MB_ICONQUESTION);
        if (rc != IDYES) return 0;
    }

    DeleteWildcard(dir, L"client_v*.exe");
    DeleteWildcard(dir, L"server_v*.exe");
    DeleteFileW((dir + L"\\README.txt").c_str());
    DeleteFileW((dir + L"\\LICENSE.txt").c_str());
    DeleteFileW((dir + L"\\收到的文件\\接收文件说明.txt").c_str());

    DeleteDirectoryShell(dir + L"\\帮助");
    DeleteDirectoryShell(dir + L"\\rt");
    DeleteDirectoryShell(dir + L"\\vlc");

    std::wstring programDir = StartMenuProgramsDir() + L"\\LAN CHAT";
    DeleteDirectoryShell(programDir);
    DeleteFileW((DesktopDir() + L"\\LAN CHAT 客户端.lnk").c_str());
    DeleteFileW((DesktopDir() + L"\\LAN CHAT 服务端.lnk").c_str());

    RegDeleteKeyW(HKEY_CURRENT_USER, UNINST_REG);
    RegDeleteKeyW(HKEY_CURRENT_USER, APP_REG);

    RemoveDirectoryW((dir + L"\\收到的文件").c_str());
    RemoveDirectoryW(dir.c_str());

    wchar_t self[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, self, _countof(self));
    MoveFileExW(self, nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);

    if (!silent) MessageBoxW(nullptr, L"卸载流程已完成。若 uninst.exe 仍保留，重启电脑后会自动删除。",
                             L"LAN CHAT", MB_OK | MB_ICONINFORMATION);
    return 0;
}

// ---------------- GUI ----------------

#define IDC_DIR 1001
#define IDC_BROWSE 1002
#define IDC_SERVER 1003
#define IDC_VLC 1004
#define IDC_CLIENT_LINK 1005
#define IDC_SERVER_LINK 1006
#define IDC_INSTALL 1007
#define IDC_CANCEL 1008
#define IDC_PROGRESS 1009
#define IDC_STATUS 1010
#define IDC_LOG 1011

struct GuiData {
    HWND hwnd = nullptr;
    HWND dir = nullptr;
    HWND server = nullptr;
    HWND vlc = nullptr;
    HWND clientLink = nullptr;
    HWND serverLink = nullptr;
    HWND install = nullptr;
    HWND cancel = nullptr;
    HWND progress = nullptr;
    HWND status = nullptr;
    HWND log = nullptr;
    HFONT font = nullptr;
    bool running = false;
};

static GuiData g_ui;

static void AppendLog(HWND hwnd, const std::wstring& text) {
    HWND edit = GetDlgItem(hwnd, IDC_LOG);
    int len = GetWindowTextLengthW(edit);
    SendMessageW(edit, EM_SETSEL, len, len);
    SendMessageW(edit, EM_REPLACESEL, FALSE, (LPARAM)(text + L"\r\n").c_str());
    if (len > 20000) {
        SendMessageW(edit, EM_SETSEL, 0, len - 12000);
        SendMessageW(edit, EM_REPLACESEL, FALSE, (LPARAM)L"");
    }
}

static void SetStatus(HWND hwnd, const std::wstring& text) {
    SetWindowTextW(GetDlgItem(hwnd, IDC_STATUS), text.c_str());
}

static void BrowseFolder(HWND hwnd) {
    BROWSEINFOW bi = {0};
    bi.hwndOwner = hwnd;
    bi.lpszTitle = L"选择 LAN CHAT 安装目录";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return;
    wchar_t path[MAX_PATH] = {0};
    if (SHGetPathFromIDListW(pidl, path)) SetWindowTextW(GetDlgItem(hwnd, IDC_DIR), path);
    CoTaskMemFree(pidl);
}

static DWORD WINAPI InstallThread(LPVOID param) {
    InstallOptions* opt = (InstallOptions*)param;
    HWND hwnd = g_ui.hwnd;
    InstallResult* result = new InstallResult();

    LogFn log = [hwnd](const std::wstring& s) {
        PostMessageW(hwnd, WM_APP_LOG, 0, (LPARAM)new std::wstring(s));
    };
    ProgressFn progress = [hwnd](int percent, const std::wstring& status) {
        ProgressMsg* msg = new ProgressMsg{percent, status};
        PostMessageW(hwnd, WM_APP_PROGRESS, 0, (LPARAM)msg);
    };

    InstallApp(*opt, *result, log, progress);
    PostMessageW(hwnd, WM_APP_DONE, (WPARAM)result->ok, (LPARAM)result);
    delete opt;
    return 0;
}

static void StartInstall(HWND hwnd) {
    wchar_t dir[MAX_PATH] = {0};
    GetWindowTextW(g_ui.dir, dir, _countof(dir));
    if (wcslen(dir) < 3) {
        MessageBoxW(hwnd, L"请选择有效的安装目录。", L"LAN CHAT", MB_OK | MB_ICONWARNING);
        return;
    }

    InstallOptions* opt = new InstallOptions();
    opt->dir = dir;
    opt->server = SendMessageW(g_ui.server, BM_GETCHECK, 0, 0) == BST_CHECKED;
    opt->vlc = SendMessageW(g_ui.vlc, BM_GETCHECK, 0, 0) == BST_CHECKED;
    opt->clientShortcut = SendMessageW(g_ui.clientLink, BM_GETCHECK, 0, 0) == BST_CHECKED;
    opt->serverShortcut = SendMessageW(g_ui.serverLink, BM_GETCHECK, 0, 0) == BST_CHECKED;
    opt->silent = false;

    g_ui.running = true;
    EnableWindow(g_ui.install, FALSE);
    EnableWindow(g_ui.cancel, FALSE);
    EnableWindow(g_ui.dir, FALSE);
    EnableWindow(GetDlgItem(hwnd, IDC_BROWSE), FALSE);
    EnableWindow(g_ui.server, FALSE);
    EnableWindow(g_ui.vlc, FALSE);
    EnableWindow(g_ui.clientLink, FALSE);
    EnableWindow(g_ui.serverLink, FALSE);
    SendMessageW(g_ui.progress, PBM_SETPOS, 0, 0);
    SetStatus(hwnd, L"正在准备安装…");

    HANDLE h = CreateThread(nullptr, 0, InstallThread, opt, 0, nullptr);
    if (h) CloseHandle(h);
    else {
        delete opt;
        g_ui.running = false;
        MessageBoxW(hwnd, L"无法启动安装线程。", L"LAN CHAT", MB_OK | MB_ICONERROR);
    }
}

static HWND CreateControl(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style,
                           int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h,
                             parent, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
    if (g_ui.font) SendMessageW(c, WM_SETFONT, (WPARAM)g_ui.font, TRUE);
    return c;
}

static void CreateGui(HWND hwnd) {
    g_ui.font = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");

    CreateControl(hwnd, L"STATIC", L"LAN CHAT 原生在线安装程序", SS_LEFT, 22, 18, 520, 26, 0);
    CreateControl(hwnd, L"STATIC", L"安装目录：", SS_LEFT, 22, 56, 90, 20, 0);
    g_ui.dir = CreateControl(hwnd, L"EDIT", (LocalAppDataDir() + L"\\LanChat").c_str(),
                            WS_BORDER | ES_AUTOHSCROLL, 22, 78, 440, 24, IDC_DIR);
    CreateControl(hwnd, L"BUTTON", L"浏览…", BS_PUSHBUTTON, 474, 76, 92, 26, IDC_BROWSE);

    CreateControl(hwnd, L"BUTTON", L"安装组件", BS_GROUPBOX, 22, 112, 544, 126, 0);
    CreateControl(hwnd, L"BUTTON", L"客户端（必需）", BS_AUTOCHECKBOX | WS_DISABLED, 38, 138, 190, 22, 0);
    g_ui.server = CreateControl(hwnd, L"BUTTON", L"服务端（自建服务器时安装）", BS_AUTOCHECKBOX, 38, 164, 250, 22, IDC_SERVER);
    g_ui.vlc = CreateControl(hwnd, L"BUTTON", L"视频解码包（推荐，约 48 MB）", BS_AUTOCHECKBOX, 38, 190, 280, 22, IDC_VLC);
    SendMessageW(g_ui.vlc, BM_SETCHECK, BST_CHECKED, 0);
    g_ui.clientLink = CreateControl(hwnd, L"BUTTON", L"客户端快捷方式", BS_AUTOCHECKBOX, 310, 138, 220, 22, IDC_CLIENT_LINK);
    SendMessageW(g_ui.clientLink, BM_SETCHECK, BST_CHECKED, 0);
    g_ui.serverLink = CreateControl(hwnd, L"BUTTON", L"服务端快捷方式", BS_AUTOCHECKBOX, 310, 164, 220, 22, IDC_SERVER_LINK);
    SendMessageW(g_ui.serverLink, BM_SETCHECK, BST_CHECKED, 0);
    EnableWindow(g_ui.serverLink, FALSE);

    g_ui.progress = CreateControl(hwnd, PROGRESS_CLASSW, L"", PBS_SMOOTH, 22, 252, 544, 18, IDC_PROGRESS);
    g_ui.status = CreateControl(hwnd, L"STATIC", L"准备就绪", SS_LEFT, 22, 278, 544, 20, IDC_STATUS);
    g_ui.log = CreateControl(hwnd, L"EDIT", L"", WS_BORDER | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                             22, 304, 544, 92, IDC_LOG);

    g_ui.install = CreateControl(hwnd, L"BUTTON", L"立即安装", BS_DEFPUSHBUTTON, 382, 414, 82, 30, IDC_INSTALL);
    g_ui.cancel = CreateControl(hwnd, L"BUTTON", L"取消", BS_PUSHBUTTON, 474, 414, 92, 30, IDC_CANCEL);

    AppendLog(hwnd, L"原生安装器不依赖 NSIS、PowerShell 或第三方运行库。");
    AppendLog(hwnd, L"将直接从 Gitee/GitHub 清单下载程序文件并安装。");
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            g_ui.hwnd = hwnd;
            CreateGui(hwnd);
            return 0;
        case WM_COMMAND: {
            WORD id = LOWORD(wp);
            if (id == IDC_BROWSE) BrowseFolder(hwnd);
            else if (id == IDC_INSTALL) StartInstall(hwnd);
            else if (id == IDC_CANCEL) {
                if (!g_ui.running) DestroyWindow(hwnd);
            } else if (id == IDC_SERVER) {
                BOOL checked = SendMessageW(g_ui.server, BM_GETCHECK, 0, 0) == BST_CHECKED;
                EnableWindow(g_ui.serverLink, checked);
            }
            return 0;
        }
        case WM_APP_LOG: {
            std::wstring* s = (std::wstring*)lp;
            if (s) { AppendLog(hwnd, *s); delete s; }
            return 0;
        }
        case WM_APP_PROGRESS: {
            ProgressMsg* m = (ProgressMsg*)lp;
            if (m) {
                SendMessageW(g_ui.progress, PBM_SETPOS, m->percent, 0);
                if (!m->status.empty()) SetStatus(hwnd, m->status);
                delete m;
            }
            return 0;
        }
        case WM_APP_DONE: {
            InstallResult* r = (InstallResult*)lp;
            g_ui.running = false;
            EnableWindow(g_ui.install, TRUE);
            EnableWindow(g_ui.cancel, TRUE);
            EnableWindow(g_ui.dir, TRUE);
            EnableWindow(GetDlgItem(hwnd, IDC_BROWSE), TRUE);
            EnableWindow(g_ui.server, TRUE);
            EnableWindow(g_ui.vlc, TRUE);
            EnableWindow(g_ui.clientLink, TRUE);
            EnableWindow(g_ui.serverLink, SendMessageW(g_ui.server, BM_GETCHECK, 0, 0) == BST_CHECKED);
            if (r) {
                AppendLog(hwnd, r->message);
                MessageBoxW(hwnd, r->message.c_str(), L"LAN CHAT",
                            MB_OK | (r->ok ? MB_ICONINFORMATION : MB_ICONERROR));
                if (r->ok && r->clientExe.size() &&
                    MessageBoxW(hwnd, L"安装完成，是否立即启动 LAN CHAT 客户端？", L"LAN CHAT",
                                MB_YESNO | MB_ICONQUESTION) == IDYES) {
                    wchar_t dirBuf[MAX_PATH] = {0};
                    GetWindowTextW(g_ui.dir, dirBuf, _countof(dirBuf));
                    std::wstring exe = std::wstring(dirBuf) + L"\\" + r->clientExe;
                    ShellExecuteW(hwnd, L"open", exe.c_str(), nullptr, dirBuf, SW_SHOWNORMAL);
                }
                delete r;
            }
            return 0;
        }
        case WM_CLOSE:
            if (!g_ui.running) DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------- 命令行静默模式 ----------------

static bool HasArg(const std::wstring& cmd, const wchar_t* name) {
    return cmd.find(name) != std::wstring::npos;
}

static std::wstring GetArgValue(const std::wstring& cmd, const wchar_t* name) {
    std::wstring needle = std::wstring(name) + L":";
    size_t p = cmd.find(needle);
    if (p == std::wstring::npos) return L"";
    p += needle.size();
    if (p < cmd.size() && cmd[p] == L'"') {
        size_t e = cmd.find(L'"', p + 1);
        if (e != std::wstring::npos) return cmd.substr(p + 1, e - p - 1);
    }
    size_t e = cmd.find(L' ', p);
    return cmd.substr(p, e == std::wstring::npos ? std::wstring::npos : e - p);
}

static int RunSilentInstall(const InstallOptions& opt) {
    std::wstring logPath = Env(L"TEMP") + L"\\lanchat_native_install.log";
    FILE* fp = nullptr;
    _wfopen_s(&fp, logPath.c_str(), L"wb");
    if (fp) {
        const unsigned char bom[] = {0xEF, 0xBB, 0xBF};
        fwrite(bom, 1, sizeof(bom), fp);
    }
    auto log = [&](const std::wstring& s) {
        if (fp) {
            std::string utf8 = WideToUtf8(s) + "\r\n";
            fwrite(utf8.data(), 1, utf8.size(), fp);
            fflush(fp);
        }
    };
    log(L"LAN CHAT native silent install");
    InstallResult result;
    bool ok = InstallApp(opt, result, log, [&](int p, const std::wstring& s) {
        if (fp) {
            std::string utf8 = WideToUtf8(FormatW(L"[%d%%] %s", p, s.c_str())) + "\r\n";
            fwrite(utf8.data(), 1, utf8.size(), fp);
            fflush(fp);
        }
    });
    log(result.message);
    if (fp) fclose(fp);
    return ok ? 0 : 1;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nShow) {
    SetProcessDPIAware();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring cmd = GetCommandLineW();

    wchar_t selfPath[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, selfPath, _countof(selfPath));
    std::wstring selfName = selfPath;
    std::transform(selfName.begin(), selfName.end(), selfName.begin(), towlower);
    bool runningAsUninst = selfName.size() >= 11 &&
        selfName.compare(selfName.size() - 11, 11, L"\\uninst.exe") == 0;
    bool uninstallRequested = HasArg(cmd, L"/uninstall") || runningAsUninst ||
        ((HasArg(cmd, L"/S") || HasArg(cmd, L"/silent")) && !HasArg(cmd, L"/install"));

    if (uninstallRequested) {
        bool silent = HasArg(cmd, L"/S") || HasArg(cmd, L"/silent");
        int rc = RunUninstall(silent);
        if (argv) LocalFree(argv);
        CoUninitialize();
        return rc;
    }

    if (HasArg(cmd, L"/install")) {
        InstallOptions opt;
        opt.silent = true;
        opt.dir = GetArgValue(cmd, L"/dir");
        if (opt.dir.empty()) opt.dir = LocalAppDataDir() + L"\\LanChat";
        if (HasArg(cmd, L"/server")) opt.server = true;
        if (HasArg(cmd, L"/noserver")) opt.server = false;
        if (HasArg(cmd, L"/novlc")) opt.vlc = false;
        if (HasArg(cmd, L"/noshortcuts")) opt.clientShortcut = opt.serverShortcut = false;
        int rc = RunSilentInstall(opt);
        if (argv) LocalFree(argv);
        CoUninitialize();
        return rc;
    }

    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    WNDCLASSW wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(1));
    wc.lpszClassName = L"LanChatNativeSetupWindow";
    RegisterClassW(&wc);

    int width = 600, height = 480;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"LAN CHAT 安装程序",
                                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                sx, sy, width, height, nullptr, nullptr, hInstance, nullptr);
    ShowWindow(hwnd, nShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (g_ui.font) DeleteObject(g_ui.font);
    if (argv) LocalFree(argv);
    CoUninitialize();
    return 0;
}
