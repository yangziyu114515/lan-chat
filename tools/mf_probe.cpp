// v9.0.1 Media Foundation 内核探针：不碰业务 GUI、不链接 MF 导入库（纯动态加载）。
// 用法：mf_probe.exe <媒体文件> [试播秒数] [选项...]
//   -v    打印每个事件类型与位置/时长调试信息
//   -hwnd 创建播放器时传入真实窗口（实测会崩，用于确认崩溃模块）
//   -ci   不把 URL 交给 MFPCreateMediaPlayer，改用 CreateMediaItemFromURL + SetMediaItem
//   -vw   hwnd=NULL 创建，播放后用 GetVideoWindow() 取视频窗口并自行 SetParent 嵌入宿主（推荐路线）
// 验证：动态加载 / 创建播放器 / 媒体项 / 时长 / 静音起播并推进 / seek / 倍速 / 停止 / 关闭 / 视频窗口嵌入。
// 注意：MFPlay 回调投递到创建线程的消息队列，必须泵消息循环，否则事件不来。
#include <windows.h>
#include <mfapi.h>
#include <mfplay.h>
#include <dbghelp.h>
#include <cstdio>
#include <string>

typedef HRESULT (WINAPI *PFN_MFStartup)(ULONG, DWORD);
typedef HRESULT (WINAPI *PFN_MFPCreateMediaPlayer)(LPCWSTR, BOOL, MFP_CREATION_OPTIONS,
                                                   IMFPMediaPlayerCallback*, HWND, IMFPMediaPlayer**);

static int  g_fail = 0;
static bool g_dbg  = false;
static bool g_ci   = false;
static bool g_vw   = false;
static bool g_hwnd = false;
static bool g_vis  = false;
static bool g_noole = false;
static bool g_full  = false;   // MFSTARTUP_FULL（默认 LITE，视频渲染组件可能未完整初始化）
static bool g_clip  = false;   // 宿主窗口加 WS_CLIPCHILDREN
static bool g_child = false;   // 宿主改为可见父窗口下的子窗口（模拟播放窗里的视频区）
static bool g_dpi   = false;   // 进程先声明 DPI 感知（EVR/D3D9 呈现器对 DPI 未知进程可能异常）

static void step(const char* what, bool ok, const char* detail = "") {
    printf("[%s] %s%s%s\n", ok ? "OK  " : "FAIL", what, (detail && detail[0]) ? "  -> " : "", detail);
    fflush(stdout);
    if (!ok) g_fail++;
}

// 崩溃线程调用栈：看清是 mfplay / evr / 我们自己的代码调进了 D3D9
static bool g_sym_inited = false;
static void print_stack() {
    void* frames[40];
    USHORT n = CaptureStackBackTrace(0, 40, frames, NULL);
    HANDLE hp = GetCurrentProcess();
    if (!g_sym_inited) {
        SymSetOptions(SYMOPT_UNDNAME | SYMOPT_LOAD_LINES | SYMOPT_DEFERRED_LOADS);
        SymInitialize(hp, NULL, TRUE);
        g_sym_inited = true;
    }
    printf("  ---- 调用栈 (%u 帧) ----\n", (unsigned)n);
    for (USHORT i = 0; i < n; i++) {
        HMODULE hm = NULL;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)frames[i], &hm);
        char mod[MAX_PATH] = {0};
        if (hm) GetModuleFileNameA(hm, mod, MAX_PATH);
        const char* base = mod[0] ? strrchr(mod, '\\') : NULL;
        base = base ? base + 1 : (mod[0] ? mod : "?");
        char buf[sizeof(SYMBOL_INFO) + 512];
        SYMBOL_INFO* si = (SYMBOL_INFO*)buf;
        memset(buf, 0, sizeof(buf));
        si->SizeOfStruct = sizeof(SYMBOL_INFO);
        si->MaxNameLen = 480;
        DWORD64 disp = 0;
        unsigned long long moff = hm ? (unsigned long long)((char*)frames[i] - (char*)hm) : 0;
        if (SymFromAddr(hp, (DWORD64)frames[i], &disp, si))
            printf("  #%02u %s!%s+0x%llX (模块内 0x%llX)\n", (unsigned)i, base, si->Name,
                   (unsigned long long)disp, moff);
        else
            printf("  #%02u %s+0x%llX\n", (unsigned)i, base, moff);
    }
    fflush(stdout);
}

// 一等异常处理器：崩溃时先于系统弹窗拿到模块与偏移（未处理异常过滤器在 MF 内部线程上可能不触发）
static LONG WINAPI veh(PEXCEPTION_POINTERS p) {
    if (!p || !p->ExceptionRecord) return EXCEPTION_CONTINUE_SEARCH;
    DWORD code = p->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION &&
        code != EXCEPTION_IN_PAGE_ERROR && code != EXCEPTION_STACK_OVERFLOW) return EXCEPTION_CONTINUE_SEARCH;
    HMODULE hm = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)p->ExceptionRecord->ExceptionAddress, &hm);
    char path[MAX_PATH] = {0};
    if (hm) GetModuleFileNameA(hm, path, MAX_PATH);
    unsigned long long off = hm ? (unsigned long long)((char*)p->ExceptionRecord->ExceptionAddress - (char*)hm) : 0;
    printf("\n[VEH] tid=%lu code=0x%08X addr=%p module=%s offset=0x%llX%s\n",
           GetCurrentThreadId(), (unsigned)code, p->ExceptionRecord->ExceptionAddress,
           path[0] ? path : "(unknown)", off,
           (code == EXCEPTION_ACCESS_VIOLATION && p->ExceptionRecord->NumberParameters >= 2)
               ? (p->ExceptionRecord->ExceptionInformation[0] == 1 ? " (写入)" : " (读取)") : "");
    if (code == EXCEPTION_ACCESS_VIOLATION && p->ExceptionRecord->NumberParameters >= 2)
        printf("  访问地址=%p\n", (void*)p->ExceptionRecord->ExceptionInformation[1]);
    print_stack();
    fflush(stdout);
    return EXCEPTION_CONTINUE_SEARCH;
}

// 崩溃定位：打印异常码、地址、所在模块与偏移（探针跑挂时用来判断是 MF 还是我们的代码）
static LONG WINAPI crash_filter(PEXCEPTION_POINTERS p) {
    if (!p || !p->ExceptionRecord) return EXCEPTION_EXECUTE_HANDLER;
    HMODULE hm = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)p->ExceptionRecord->ExceptionAddress, &hm);
    char path[MAX_PATH] = {0};
    if (hm) GetModuleFileNameA(hm, path, MAX_PATH);
    unsigned long long off = hm ? (unsigned long long)((char*)p->ExceptionRecord->ExceptionAddress - (char*)hm) : 0;
    printf("\n[CRASH] code=0x%08X addr=%p module=%s offset=0x%llX\n",
           (unsigned)p->ExceptionRecord->ExceptionCode, p->ExceptionRecord->ExceptionAddress,
           path[0] ? path : "(unknown)", off);
    fflush(stdout);
    return EXCEPTION_EXECUTE_HANDLER;
}

// 极简回调：只记事件，不在回调里碰任何 UI / 释放逻辑（client 里的实现同一原则）
struct ProbeCallback : public IMFPMediaPlayerCallback {
    long m_ref;
    int  m_item_created, m_item_set, m_error, m_ended, m_other;
    HRESULT m_last_hr;
    ProbeCallback() : m_ref(1), m_item_created(0), m_item_set(0), m_error(0), m_ended(0), m_other(0), m_last_hr(S_OK) {}
    // 严格 QI：只认 IUnknown / IMFPMediaPlayerCallback，其余一律 E_NOINTERFACE。
    // 早期版本对任意 IID 都返回自身，视频路径 QI 别的接口时 vtable 不匹配会访问违例。
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, __uuidof(IUnknown)) || IsEqualIID(riid, __uuidof(IMFPMediaPlayerCallback))) {
            *ppv = static_cast<IMFPMediaPlayerCallback*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = NULL;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef()  { return ++m_ref; }
    STDMETHODIMP_(ULONG) Release() { return --m_ref; }
    STDMETHODIMP_(void) OnMediaPlayerEvent(MFP_EVENT_HEADER* h) {
        if (!h) return;
        if (g_dbg) printf("     [dbg] event type=%d hr=0x%08X state=%d\n",
                          (int)h->eEventType, (unsigned)h->hrEvent, (int)h->eState);
        switch (h->eEventType) {
        case MFP_EVENT_TYPE_MEDIAITEM_CREATED: m_item_created++; m_last_hr = h->hrEvent; break;
        case MFP_EVENT_TYPE_MEDIAITEM_SET:     m_item_set++;     m_last_hr = h->hrEvent; break;
        case MFP_EVENT_TYPE_ERROR:             m_error++;        m_last_hr = h->hrEvent; break;
        case MFP_EVENT_TYPE_PLAYBACK_ENDED:    m_ended++; break;
        default: m_other++; break;
        }
    }
};

static std::wstring widen(const char* s) {
    if (!s) return L"";
    int n = MultiByteToWideChar(CP_ACP, 0, s, -1, NULL, 0);
    std::wstring w; if (n <= 1) return w;
    w.resize(n - 1); MultiByteToWideChar(CP_ACP, 0, s, -1, &w[0], n);
    return w;
}

// 读取位置/时长：MFPlay 用 PROPVARIANT 返回，GUID 为 MFP_POSITIONTYPE_100NS。
// 实测：GetPosition 返回 VT_I8(20)，GetDuration 返回 VT_UI8(21)——两种都要认，否则时长永远取不到。
static long long pv_to_ms(const PROPVARIANT& pv) {
    switch (pv.vt) {
    case VT_I8:  return (long long)(pv.hVal.QuadPart / 10000);
    case VT_UI8: return (long long)(((ULONGLONG)pv.uhVal.QuadPart) / 10000);
    case VT_I4:  return (long long)pv.lVal / 10000;
    case VT_UI4: return (long long)((ULONG)pv.ulVal) / 10000;
    default:     return -1;
    }
}
static long long mf_get_pos(IMFPMediaPlayer* p, bool duration) {
    PROPVARIANT pv; PropVariantInit(&pv);
    long long ms = -1;
    HRESULT hr = duration ? p->GetDuration(MFP_POSITIONTYPE_100NS, &pv)
                          : p->GetPosition(MFP_POSITIONTYPE_100NS, &pv);
    if (SUCCEEDED(hr)) ms = pv_to_ms(pv);
    if (g_dbg) printf("     [dbg] %s hr=0x%08X vt=%d -> %lld ms\n",
                      duration ? "GetDuration" : "GetPosition", (unsigned)hr, (int)pv.vt, ms);
    PropVariantClear(&pv);
    return ms;
}
static HRESULT mf_set_pos(IMFPMediaPlayer* p, long long ms) {
    PROPVARIANT pv; PropVariantInit(&pv);
    pv.vt = VT_I8; pv.hVal.QuadPart = (LONGLONG)(ms * 10000);
    HRESULT hr = p->SetPosition(MFP_POSITIONTYPE_100NS, &pv);
    PropVariantClear(&pv);
    return hr;
}

static void pump(int ms) {
    DWORD end = GetTickCount() + ms;
    MSG msg;
    while (GetTickCount() < end) {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
        Sleep(10);
    }
}

static const char* state_name(MFP_MEDIAPLAYER_STATE s) {
    switch (s) {
    case MFP_MEDIAPLAYER_STATE_EMPTY:    return "EMPTY";
    case MFP_MEDIAPLAYER_STATE_STOPPED:  return "STOPPED";
    case MFP_MEDIAPLAYER_STATE_PLAYING:  return "PLAYING";
    case MFP_MEDIAPLAYER_STATE_PAUSED:   return "PAUSED";
    case MFP_MEDIAPLAYER_STATE_SHUTDOWN: return "SHUTDOWN";
    default: return "?";
    }
}

int main(int argc, char** argv) {
    setvbuf(stdout, NULL, _IONBF, 0);   // 崩溃时也要保住输出
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    SetUnhandledExceptionFilter(crash_filter);
    AddVectoredExceptionHandler(1, veh);
    if (argc < 2) { printf("usage: mf_probe.exe <media_file> [play_seconds] [-v] [-hwnd|-ci|-vw] [-vis] [-noole]\n"); return 2; }
    for (int i = 3; i < argc; i++) {
        std::string a = argv[i];
        if (a == "-v") g_dbg = true; else if (a == "-ci") g_ci = true;
        else if (a == "-vw") g_vw = true; else if (a == "-hwnd") g_hwnd = true;
        else if (a == "-vis") g_vis = true; else if (a == "-noole") g_noole = true;
        else if (a == "-full") g_full = true; else if (a == "-clip") g_clip = true;
        else if (a == "-child") g_child = true; else if (a == "-dpi") g_dpi = true;
    }
    std::wstring url = widen(argv[1]);
    int play_secs = (argc >= 3 && argv[2][0] != '-') ? atoi(argv[2]) : 2;
    printf("==== 模式: %s%s%s%s%s ====\n", g_hwnd ? "-hwnd " : "", g_ci ? "-ci " : "", g_vw ? "-vw " : "",
           g_vis ? "-vis " : "", (!g_hwnd && !g_ci && !g_vw) ? "默认(URL 直建, hwnd=NULL)" : "");

    char b[256];
    if (g_dpi) {
        // 进程级 DPI 感知：优先 Per-Monitor V2，失败退回系统级
        typedef BOOL (WINAPI *PFN_SetProcessDpiAwarenessContext)(void*);
        HMODULE hUser = GetModuleHandleA("user32.dll");
        PFN_SetProcessDpiAwarenessContext fCtx = hUser ? (PFN_SetProcessDpiAwarenessContext)GetProcAddress(hUser, "SetProcessDpiAwarenessContext") : NULL;
        BOOL ok = FALSE;
        if (fCtx) ok = fCtx((void*)-4);   // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        if (!ok) ok = SetProcessDPIAware();
        sprintf(b, "SetProcessDpiAwarenessContext=%s", ok ? "成功" : "失败");
        step("声明 DPI 感知", ok, b);
    }
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    step("CoInitializeEx(STA)", SUCCEEDED(hr));
    // MFPlay 托管视频窗口走 OLE 容器路径：STA 线程只做 CoInitializeEx 不够，
    // 缺 OleInitialize 时创建播放器正常、一旦起播视频就会访问违例（-hwnd 崩溃的头号嫌疑）。
    if (!g_noole) {
        HRESULT hOle = OleInitialize(NULL);
        sprintf(b, "hr=0x%08X", (unsigned)hOle);
        step("OleInitialize", SUCCEEDED(hOle) || hOle == RPC_E_CHANGED_MODE, b);
    }

    HMODULE hPlat = LoadLibraryA("mfplat.dll");
    HMODULE hPlay = LoadLibraryA("mfplay.dll");
    step("LoadLibrary mfplat.dll", hPlat != NULL);
    step("LoadLibrary mfplay.dll", hPlay != NULL);
    if (!hPlat || !hPlay) return 1;

    PFN_MFStartup fStartup = (PFN_MFStartup)GetProcAddress(hPlat, "MFStartup");
    PFN_MFPCreateMediaPlayer fCreate = (PFN_MFPCreateMediaPlayer)GetProcAddress(hPlay, "MFPCreateMediaPlayer");
    step("取 MFStartup / MFPCreateMediaPlayer", fStartup && fCreate);
    if (!fStartup || !fCreate) return 1;

    hr = fStartup(MF_VERSION, g_full ? MFSTARTUP_FULL : MFSTARTUP_LITE);
    sprintf(b, "hr=0x%08X mode=%s", (unsigned)hr, g_full ? "FULL" : "LITE");
    step("MFStartup", SUCCEEDED(hr), b);

    // 宿主窗口：-hwnd / -vw 时创建（-vw 用它接收 SetParent 的视频窗口）
    HWND host = NULL;
    if (g_hwnd || g_vw) {
        WNDCLASSA wc = {}; wc.lpfnWndProc = DefWindowProcA; wc.hInstance = GetModuleHandleA(NULL);
        wc.lpszClassName = "MFProbeHost";
        RegisterClassA(&wc);
        DWORD style = (g_vw || g_vis) ? (WS_OVERLAPPEDWINDOW | WS_VISIBLE) : WS_POPUP;
        if (g_clip) style |= WS_CLIPCHILDREN;
        if (g_child) {
            // 可见父窗口 + 子窗口宿主：最接近播放窗里「视频区嵌一个子窗口」的真实形态
            HWND parent = CreateWindowExA(0, "MFProbeHost", "MFProbe parent", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                          120, 120, 700, 560, NULL, NULL, GetModuleHandleA(NULL), NULL);
            host = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | (g_clip ? WS_CLIPCHILDREN : 0),
                                   10, 10, 640, 480, parent, NULL, GetModuleHandleA(NULL), NULL);
        } else {
            host = CreateWindowExA(0, "MFProbeHost", "MFProbe host", style,
                                   100, 100, 640, 480, NULL, NULL, GetModuleHandleA(NULL), NULL);
        }
    }

    ProbeCallback cb;
    IMFPMediaPlayer* player = NULL;
    hr = fCreate(g_ci ? NULL : url.c_str(), FALSE, MFP_OPTION_NONE, &cb, g_hwnd ? host : NULL, &player);
    sprintf(b, "hr=0x%08X, 传入 hwnd=%p", (unsigned)hr, g_hwnd ? (void*)host : (void*)NULL);
    step("MFPCreateMediaPlayer", SUCCEEDED(hr) && player, b);
    if (!player) return 1;

    // -ci：显式创建媒体项，等 MEDIAITEM_CREATED 后再 SetMediaItem
    if (g_ci) {
        IMFPMediaItem* item = NULL;
        hr = player->CreateMediaItemFromURL(url.c_str(), FALSE, 0, &item);
        sprintf(b, "CreateMediaItemFromURL hr=0x%08X, item=%p", (unsigned)hr, (void*)item);
        step("CreateMediaItemFromURL", SUCCEEDED(hr) && item, b);
        for (int i = 0; i < 40 && !cb.m_item_created; i++) pump(100);
        sprintf(b, "item_created=%d error=%d", cb.m_item_created, cb.m_error);
        step("收到 MEDIAITEM_CREATED 事件", cb.m_item_created > 0 && cb.m_error == 0, b);
        if (item) {
            hr = player->SetMediaItem(item);
            sprintf(b, "hr=0x%08X", (unsigned)hr);
            step("SetMediaItem", SUCCEEDED(hr), b);
            item->Release();
        }
    } else {
        // URL 直建：内部已建项并 SetMediaItem，此处只观察事件
        for (int i = 0; i < 10; i++) pump(100);
        sprintf(b, "item_created=%d item_set=%d other=%d error=%d", cb.m_item_created, cb.m_item_set, cb.m_other, cb.m_error);
        step("事件送达(不要求 ITEM_CREATED)", cb.m_error == 0 && (cb.m_item_created + cb.m_item_set + cb.m_other) > 0, b);
    }

    pump(400);
    MFP_MEDIAPLAYER_STATE st = MFP_MEDIAPLAYER_STATE_EMPTY;
    HRESULT hst = player->GetState(&st);
    sprintf(b, "hr=0x%08X state=%s", (unsigned)hst, state_name(st));
    step("GetState 接口可用", SUCCEEDED(hst), b);

    player->SetMute(TRUE);      // 静音，不出声
    player->SetVolume(0.0f);
    step("SetMute/SetVolume 静音", true);

    hr = player->Play();
    sprintf(b, "hr=0x%08X", (unsigned)hr);
    step("Play", SUCCEEDED(hr), b);

    // 轮询位置，同时泵消息让回调事件送达
    long long last = -1; bool advanced = false; bool playing = false;
    HWND vw = NULL; bool vw_embedded = false;
    for (int i = 0; i < play_secs * 4; i++) {
        pump(250);
        MFP_MEDIAPLAYER_STATE s2 = MFP_MEDIAPLAYER_STATE_EMPTY;
        player->GetState(&s2);
        if (s2 == MFP_MEDIAPLAYER_STATE_PLAYING) playing = true;
        long long ms = mf_get_pos(player, false);
        if (ms > last) { advanced = true; last = ms; }
        // -vw：播放推进后取视频窗口并嵌入宿主（只做一次）
        if (g_vw && host && advanced && !vw) {
            hr = player->GetVideoWindow(&vw);
            if (SUCCEEDED(hr) && vw) {
                char cls[64] = {0}; GetClassNameA(vw, cls, sizeof(cls));
                RECT rc; GetWindowRect(vw, &rc);
                sprintf(b, "hr=0x%08X hwndVideo=%p class=%s rect=(%ld,%ld,%ld,%ld) style=0x%08X",
                        (unsigned)hr, (void*)vw, cls, rc.left, rc.top, rc.right, rc.bottom,
                        (unsigned)GetWindowLongA(vw, GWL_STYLE));
                step("GetVideoWindow 取得视频窗口", true, b);
                HWND old = SetParent(vw, host);
                LONG stl = GetWindowLongA(vw, GWL_STYLE);
                stl = (stl & ~(WS_POPUP | WS_CAPTION | WS_THICKFRAME)) | WS_CHILD | WS_VISIBLE;
                SetWindowLongA(vw, GWL_STYLE, stl);
                SetWindowPos(vw, NULL, 0, 0, 640, 480, SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
                ShowWindow(vw, SW_SHOW);
                vw_embedded = (GetParent(vw) == host);
                sprintf(b, "原父窗口=%p, SetParent 后 GetParent=%p, 宿主=%p", (void*)old, (void*)GetParent(vw), (void*)host);
                step("视频窗口嵌入宿主(SetParent)", vw_embedded, b);
            } else {
                sprintf(b, "hr=0x%08X hwndVideo=%p", (unsigned)hr, (void*)vw);
                step("GetVideoWindow 取得视频窗口", false, b);
            }
        }
    }
    long long dur_ms = mf_get_pos(player, true);
    sprintf(b, "pos=%lld ms, duration=%lld ms, playing=%d, ended=%d, error=%d",
            last, dur_ms, (int)playing, cb.m_ended, cb.m_error);
    step("播放推进", advanced, b);
    step("取到总时长", dur_ms > 0, b);

    // seek 测试：跳到 1 秒处
    hr = mf_set_pos(player, 1000);
    pump(400);
    long long after_seek = mf_get_pos(player, false);
    sprintf(b, "SetPosition(1000ms) hr=0x%08X, 之后 pos=%lld ms", (unsigned)hr, after_seek);
    step("seek 接口", SUCCEEDED(hr), b);

    float rate = 1.0f;
    hr = player->SetRate(1.5f);
    for (int i = 0; i < 8; i++) { pump(125); player->GetRate(&rate); if (rate > 1.01f) break; }
    sprintf(b, "SetRate(1.5) hr=0x%08X, 轮询后 rate=%.2f", (unsigned)hr, rate);
    step("倍速接口(生效与否只记录)", true, b);

    if (g_vw) { pump(500); step("嵌入后持续播放未崩溃", true, "宿主可见时视频窗口应已显示"); }

    hr = player->Stop();
    pump(300);
    sprintf(b, "hr=0x%08X", (unsigned)hr);
    step("Stop", SUCCEEDED(hr), b);

    hr = player->Shutdown();
    sprintf(b, "hr=0x%08X", (unsigned)hr);
    step("Shutdown", SUCCEEDED(hr), b);
    player->Release();

    if (host) DestroyWindow(host);
    CoUninitialize();
    step("CoUninitialize", true);

    printf("\n==== 结果: %s (失败项 %d) ====\n", g_fail == 0 ? "全部通过" : "存在失败", g_fail);
    return g_fail == 0 ? 0 : 1;
}
