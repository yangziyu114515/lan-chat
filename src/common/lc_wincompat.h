// lc_wincompat.h —— v9.0.6 Win7 兼容探测（header-only，仅 Win32，不依赖 winhttp.h）
//
// 用途：
//   * 判定当前系统是否为 Windows 7 / Server 2008 R2 或更老；
//   * 探测 WinHTTP 是否能启用 TLS 1.2（Win7 缺 KB3140245 时失败）；
//   * 提供统一的中文引导文案（窄字符串，源码经构建转 GBK，供 A 版界面使用）。
//
// 注意：本头被 lc_update.h / client.cpp / server.cpp 包含；测试工程也会编译到，
// 因此只使用 windows.h 与动态 GetProcAddress，不链接额外库。
#ifndef LC_WINCOMPAT_H
#define LC_WINCOMPAT_H

#include <windows.h>

// 真实系统版本：RtlGetVersion 不受 manifest supportedOS / GetVersionEx 兼容谎言影响。
inline bool lc_is_win7_or_older() {
    typedef LONG (WINAPI *RtlGetVersionFn)(OSVERSIONINFOEXW*);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) ntdll = LoadLibraryW(L"ntdll.dll");
    if (ntdll) {
        RtlGetVersionFn p = (RtlGetVersionFn)GetProcAddress(ntdll, "RtlGetVersion");
        if (p) {
            OSVERSIONINFOEXW vi;
            ZeroMemory(&vi, sizeof(vi));
            vi.dwOSVersionInfoSize = sizeof(vi);
            if (p(&vi) == 0) {
                return vi.dwMajorVersion < 6 ||
                       (vi.dwMajorVersion == 6 && vi.dwMinorVersion <= 1);
            }
        }
    }
    OSVERSIONINFOA vi;
    ZeroMemory(&vi, sizeof(vi));
    vi.dwOSVersionInfoSize = sizeof(vi);
    if (GetVersionExA(&vi)) {
        return vi.dwMajorVersion < 6 ||
               (vi.dwMajorVersion == 6 && vi.dwMinorVersion <= 1);
    }
    return false;
}

// 探测当前 WinHTTP 能否设置 TLS1.2 协议位。
// Win7 SP1 未安装 KB3140245（或未启用 DefaultSecureProtocols）时返回 false。
inline bool lc_winhttp_tls12_available() {
    HMODULE h = LoadLibraryA("winhttp.dll");
    if (!h) return false;
    typedef LPVOID (WINAPI *WhOpenFn)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
    typedef BOOL   (WINAPI *WhSetOptFn)(LPVOID, DWORD, LPVOID, DWORD);
    typedef BOOL   (WINAPI *WhCloseFn)(LPVOID);
    WhOpenFn  pOpen  = (WhOpenFn)GetProcAddress(h, "WinHttpOpen");
    WhSetOptFn pSet  = (WhSetOptFn)GetProcAddress(h, "WinHttpSetOption");
    WhCloseFn pClose = (WhCloseFn)GetProcAddress(h, "WinHttpCloseHandle");
    if (!pOpen || !pSet) return false;

    // WINHTTP_ACCESS_TYPE_NO_PROXY = 1；这里只做选项探测，不发请求。
    LPVOID hs = pOpen(L"LanChat-CompatCheck/1.0", 1, NULL, NULL, 0);
    if (!hs) return false;

    DWORD protoTls12 = 0x00000800; // WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2
    BOOL ok = pSet(hs, 84 /*WINHTTP_OPTION_SECURE_PROTOCOLS*/,
                   &protoTls12, sizeof(protoTls12));
    if (pClose) pClose(hs);
    return ok != FALSE;
}

// Win7 且 TLS1.2 不可用：更新 / AI / 账号等 HTTPS 能力会失败（局域网直连不受影响）。
inline bool lc_win7_tls12_missing() {
    return lc_is_win7_or_older() && !lc_winhttp_tls12_available();
}

// 统一引导文案（运行时窄字符串为 GBK，配合 MessageBoxA / 日志框使用）。
inline const char* lc_tls_guidance_text() {
    return "当前系统为 Windows 7，且 WinHTTP 暂不支持 TLS 1.2。\r\n\r\n"
           "这会导致检查更新、AI 助手、账号同步等联网功能失败（局域网聊天不受影响）。\r\n"
           "请按以下步骤处理后重启电脑：\r\n"
           "1. 安装微软补丁 KB3140245（在微软更新目录搜索 KB3140245，选择对应系统版本）；\r\n"
           "2. 按微软文档为 WinHTTP 启用 TLS 1.2（DefaultSecureProtocols 注册表项）；\r\n"
           "3. 重启电脑后重新打开本程序。\r\n\r\n"
           "详细图文步骤见安装目录“帮助\\Win7使用说明.txt”。";
}

#endif // LC_WINCOMPAT_H
