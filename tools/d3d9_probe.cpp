// v9.0.1 D3D9 可用性探针：判断 MFPlay 视频崩溃（实测崩在 D3D9.DLL+0x5FFA3）是环境问题还是 MF 问题。
// 同时打印会话信息：进程会话 ID、控制台会话 ID、屏幕尺寸、监视器数量。
// 用法：d3d9_probe.exe
#include <windows.h>
#include <d3d9.h>
#include <cstdio>

static LONG WINAPI veh(PEXCEPTION_POINTERS p) {
    if (!p || !p->ExceptionRecord) return EXCEPTION_CONTINUE_SEARCH;
    DWORD code = p->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    HMODULE hm = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)p->ExceptionRecord->ExceptionAddress, &hm);
    char path[MAX_PATH] = {0};
    if (hm) GetModuleFileNameA(hm, path, MAX_PATH);
    unsigned long long off = hm ? (unsigned long long)((char*)p->ExceptionRecord->ExceptionAddress - (char*)hm) : 0;
    printf("\n[VEH] tid=%lu code=0x%08X addr=%p module=%s offset=0x%llX\n",
           GetCurrentThreadId(), (unsigned)code, p->ExceptionRecord->ExceptionAddress,
           path[0] ? path : "(unknown)", off);
    fflush(stdout);
    return EXCEPTION_CONTINUE_SEARCH;
}

typedef IDirect3D9* (WINAPI *PFN_Direct3DCreate9)(UINT);

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    AddVectoredExceptionHandler(1, veh);

    // 1) 会话与桌面信息
    DWORD pid = GetCurrentProcessId(), sid = 0;
    ProcessIdToSessionId(pid, &sid);
    DWORD consoleSid = 0xFFFFFFFF;
    typedef DWORD (WINAPI *PFN_WTSGetActiveConsoleSessionId)(void);
    HMODULE hKernel = GetModuleHandleA("kernel32.dll");
    PFN_WTSGetActiveConsoleSessionId fWts = (PFN_WTSGetActiveConsoleSessionId)GetProcAddress(hKernel, "WTSGetActiveConsoleSessionId");
    if (fWts) consoleSid = fWts();
    printf("进程会话=%lu  控制台会话=%lu  一致=%d\n", sid, consoleSid, (int)(sid == consoleSid));
    printf("屏幕=%dx%d  监视器数=%d\n", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
           GetSystemMetrics(SM_CMONITORS));
    printf("GetDesktopWindow=%p  前台窗口=%p\n", (void*)GetDesktopWindow(), (void*)GetForegroundWindow());

    // 2) 适配器枚举（不建设备，先看驱动是否可见）
    HMODULE hD3d = LoadLibraryA("d3d9.dll");
    printf("LoadLibrary d3d9.dll -> %p\n", (void*)hD3d);
    if (!hD3d) { printf("结论: 系统无 d3d9.dll，MF 视频路径必然失败\n"); return 1; }
    PFN_Direct3DCreate9 fCreate = (PFN_Direct3DCreate9)GetProcAddress(hD3d, "Direct3DCreate9");
    printf("Direct3DCreate9 -> %p\n", (void*)fCreate);
    if (!fCreate) { printf("结论: 导出缺失\n"); return 1; }

    printf(">>> 调 Direct3DCreate9(SDEVTYPE_HAL)...\n");
    IDirect3D9* d3d = fCreate(D3D_SDK_VERSION);
    printf("<<< Direct3DCreate9 返回 %p\n", (void*)d3d);
    if (!d3d) { printf("结论: D3D9 对象创建失败（环境无 D3D9 支持）\n"); return 1; }

    UINT n = d3d->GetAdapterCount();
    printf("适配器数=%u\n", n);
    for (UINT i = 0; i < n && i < 4; i++) {
        D3DADAPTER_IDENTIFIER9 id; ZeroMemory(&id, sizeof(id));
        HRESULT hr = d3d->GetAdapterIdentifier(i, 0, &id);
        printf("  适配器%u: hr=0x%08X desc=\"%s\" vendor=0x%04X device=0x%04X\n",
               i, (unsigned)hr, id.Description, id.VendorId, id.DeviceId);
    }

    // 3) 建 HAL 设备（MFPlay 视频路径实际要做的事）
    HWND hwnd = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 320, 240, NULL, NULL, GetModuleHandleA(NULL), NULL);
    D3DPRESENT_PARAMETERS pp; ZeroMemory(&pp, sizeof(pp));
    pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.BackBufferFormat = D3DFMT_UNKNOWN;
    pp.BackBufferCount = 1; pp.hDeviceWindow = hwnd;
    IDirect3DDevice9* dev = NULL;
    printf(">>> CreateDevice(HAL)...\n");
    HRESULT hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
                                   D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev);
    printf("<<< CreateDevice(HAL) hr=0x%08X dev=%p\n", (unsigned)hr, (void*)dev);
    if (FAILED(hr)) {
        printf(">>> CreateDevice(REF 软件渲染)...\n");
        hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_REF, hwnd,
                               D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev);
        printf("<<< CreateDevice(REF) hr=0x%08X dev=%p\n", (unsigned)hr, (void*)dev);
    }
    if (dev) { printf("设备可用，测试 Clear+Present...\n"); dev->Clear(0, NULL, D3DCLEAR_TARGET, 0xFF202020, 1.0f, 0); dev->Present(NULL, NULL, NULL, NULL); printf("Clear/Present 完成\n"); dev->Release(); }
    d3d->Release();
    if (hwnd) DestroyWindow(hwnd);

    printf("\n结论: %s\n", SUCCEEDED(hr) ? "D3D9 在本环境可用 → MF 崩溃另有原因" : "D3D9 在本环境不可用 → MF 视频崩溃属环境限制");
    return SUCCEEDED(hr) ? 0 : 1;
}
