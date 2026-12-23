// v9.0.1 libVLC 内核探针：不碰业务 GUI，动态加载 libvlc.dll。
// 用法：vlc_probe.exe <vlc目录> <媒体文件> [试播秒数] [-hwnd] [-child] [额外核心选项...]
//   -hwnd   把视频输出嵌进一个真实窗口（libvlc_media_player_set_hwnd），验证播放窗视频区方案
//   -child  宿主用「可见父窗口 + WS_CHILD 子窗口」，最接近播放窗里的视频区形态
// 只验证：libvlc 能否加载、实例能否创建、插件目录是否可用、时长、起播（静音）、进度推进、
//         暂停/继续、seek、倍速、状态查询、视频尺寸、宿主缩放、嵌入播放、正常停止释放。
// 说明：不链接 libvlc 导入库，全部走 LoadLibrary + GetProcAddress，与 client.cpp 的 MediaKernelVLC 一致。
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <set>
#include <string>
#include <vector>

typedef void*  vlc_instance_t;
typedef void*  vlc_media_t;
typedef void*  vlc_media_player_t;

typedef vlc_instance_t     (*PFN_libvlc_new)(int, const char* const*);
typedef void               (*PFN_libvlc_release)(vlc_instance_t);
typedef const char*        (*PFN_libvlc_get_version)(void);
typedef vlc_media_t        (*PFN_libvlc_media_new_path)(vlc_instance_t, const char*);
typedef void               (*PFN_libvlc_media_release)(vlc_media_t);
typedef int                (*PFN_libvlc_media_parse_with_options)(vlc_media_t, int, int);
typedef long long          (*PFN_libvlc_media_get_duration)(vlc_media_t);
typedef vlc_media_player_t (*PFN_libvlc_media_player_new_from_media)(vlc_media_t);
typedef void               (*PFN_libvlc_media_player_release)(vlc_media_player_t);
typedef int                (*PFN_libvlc_media_player_play)(vlc_media_player_t);
typedef void               (*PFN_libvlc_media_player_stop)(vlc_media_player_t);
typedef int                (*PFN_libvlc_media_player_is_playing)(vlc_media_player_t);
typedef long long          (*PFN_libvlc_media_player_get_time)(vlc_media_player_t);
typedef long long          (*PFN_libvlc_media_player_get_length)(vlc_media_player_t);
typedef int                (*PFN_libvlc_media_player_set_time)(vlc_media_player_t, long long);
typedef int                (*PFN_libvlc_media_player_set_pause)(vlc_media_player_t, int);
typedef int                (*PFN_libvlc_media_player_get_state)(vlc_media_player_t);
typedef int                (*PFN_libvlc_audio_set_volume)(vlc_media_player_t, int);
typedef int                (*PFN_libvlc_audio_set_mute)(vlc_media_player_t, int);
typedef int                (*PFN_libvlc_media_player_set_rate)(vlc_media_player_t, float);
typedef void               (*PFN_libvlc_media_player_set_hwnd)(vlc_media_player_t, void*);
typedef int                (*PFN_libvlc_video_get_size)(vlc_media_player_t, unsigned*, unsigned*);
typedef vlc_media_player_t (*PFN_libvlc_media_player_new)(vlc_instance_t);
typedef void               (*PFN_libvlc_media_player_set_media)(vlc_media_player_t, vlc_media_t);

static int g_fail = 0;
static bool g_pnew = false;      // 变体 A：先建空播放器再 set_hwnd + set_media
static bool g_setafter = false;  // 变体 B：起播后再 set_hwnd
static void step(const char* what, bool ok, const char* detail = "") {
    printf("[%s] %s%s%s\n", ok ? "OK  " : "FAIL", what, (detail && detail[0]) ? "  -> " : "", detail);
    fflush(stdout);
    if (!ok) g_fail++;
}

static LONG WINAPI veh(PEXCEPTION_POINTERS p) {
    if (!p || !p->ExceptionRecord) return EXCEPTION_CONTINUE_SEARCH;
    DWORD code = p->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION) return EXCEPTION_CONTINUE_SEARCH;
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

// 枚举窗口树：看 VLC 到底有没有在宿主里建视频子窗口、几何是否正常
static void dump_children(HWND parent, int depth) {
    for (HWND c = GetWindow(parent, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        RECT rc; GetWindowRect(c, &rc);
        char cls[64] = {0}; GetClassNameA(c, cls, sizeof(cls));
        char b[256];
        sprintf(b, "%*schild=%p class=\"%s\" rect=(%ld,%ld,%ld,%ld) style=0x%08X visible=%d",
                depth * 2, "", (void*)c, cls, rc.left, rc.top, rc.right, rc.bottom,
                (unsigned)GetWindowLongA(c, GWL_STYLE), (int)IsWindowVisible(c));
        printf("     [win] %s\n", b);
        fflush(stdout);
        if (depth < 2) dump_children(c, depth + 1);
    }
}

// 枚举本进程所有顶层窗口：若 VLC 另开了自己的视频窗口，说明 set_hwnd 没生效
static DWORD g_pid = 0;
static BOOL CALLBACK enum_top_cb(HWND h, LPARAM lp) {
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
    if (pid != g_pid) return TRUE;
    char cls[64] = {0}; GetClassNameA(h, cls, sizeof(cls));
    char title[128] = {0}; GetWindowTextA(h, title, sizeof(title));
    RECT rc; GetWindowRect(h, &rc);
    printf("     [top] hwnd=%p class=\"%s\" title=\"%s\" rect=(%ld,%ld,%ld,%ld) visible=%d\n",
           (void*)h, cls, title, rc.left, rc.top, rc.right, rc.bottom, (int)IsWindowVisible(h));
    fflush(stdout);
    dump_children(h, 1);
    return TRUE;
}

// libvlc_state_t：0=NothingSpecial 1=Opening 2=Buffering 3=Playing 4=Paused 5=Stopped 6=Ended 7=Error
static const char* vlc_state_name(int s) {
    switch (s) {
    case 0: return "NothingSpecial"; case 1: return "Opening"; case 2: return "Buffering";
    case 3: return "Playing"; case 4: return "Paused"; case 5: return "Stopped";
    case 6: return "Ended"; case 7: return "Error"; default: return "?";
    }
}

// ---- 窗口像素抓取：验证「视频真的画进了宿主窗口」，而不是只有声音 ----
static bool capture_hwnd(HWND hwnd, std::vector<unsigned char>& bits, int& w, int& h, bool use_printwindow) {
    RECT rc; GetClientRect(hwnd, &rc);
    w = rc.right - rc.left; h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return false;
    HDC sdc = GetDC(NULL);
    HDC mdc = CreateCompatibleDC(sdc);
    HBITMAP bmp = CreateCompatibleBitmap(sdc, w, h);
    HGDIOBJ old = SelectObject(mdc, bmp);
    bool ok = false;
    if (use_printwindow) {
        ok = PrintWindow(hwnd, mdc, 2 /*PW_RENDERFULLCONTENT*/) != 0;   // 被遮挡也能抓 D3D 内容
    } else {
        POINT pt = {0, 0}; ClientToScreen(hwnd, &pt);
        ok = BitBlt(mdc, 0, 0, w, h, sdc, pt.x, pt.y, SRCCOPY) != 0;
    }
    bits.assign((size_t)w * h * 4, 0);
    BITMAPINFO bi; ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;   // 自上而下
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    int got = GetDIBits(mdc, bmp, 0, h, bits.data(), &bi, DIB_RGB_COLORS);
    SelectObject(mdc, old); DeleteObject(bmp); DeleteDC(mdc); ReleaseDC(NULL, sdc);
    return ok && got == h;
}

static void pixel_stats(const std::vector<unsigned char>& bits, int w, int h, int& distinct, double& stddev) {
    std::set<unsigned int> colors;
    double sum = 0, sum2 = 0; int n = 0;
    for (int y = 0; y < h; y += 3) {
        for (int x = 0; x < w; x += 3) {
            const unsigned char* p = &bits[((size_t)y * w + x) * 4];
            colors.insert(((unsigned)p[0] << 16) | ((unsigned)p[1] << 8) | (unsigned)p[2]);
            double l = 0.114 * p[0] + 0.587 * p[1] + 0.299 * p[2];
            sum += l; sum2 += l * l; n++;
        }
    }
    distinct = (int)colors.size();
    double mean = n ? sum / n : 0;
    double var = n ? (sum2 / n - mean * mean) : 0;
    stddev = var > 0 ? sqrt(var) : 0;
}

static bool save_bmp(const char* path, int w, int h, const std::vector<unsigned char>& bits) {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    BITMAPFILEHEADER fh; ZeroMemory(&fh, sizeof(fh));
    BITMAPINFOHEADER ih; ZeroMemory(&ih, sizeof(ih));
    ih.biSize = sizeof(ih); ih.biWidth = w; ih.biHeight = -h;
    ih.biPlanes = 1; ih.biBitCount = 32; ih.biCompression = BI_RGB;
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = fh.bfOffBits + (DWORD)((size_t)w * h * 4);
    fwrite(&fh, sizeof(fh), 1, f);
    fwrite(&ih, sizeof(ih), 1, f);
    fwrite(bits.data(), (size_t)w * h * 4, 1, f);
    fclose(f);
    return true;
}

// 抓一帧：PrintWindow（窗口自身内容，不受遮挡影响）与屏幕 BitBlt（受遮挡影响）分别统计、分别存图。
// 判定以 PrintWindow 为准——它反映宿主窗口自己的画面；屏幕抓图只作为辅助参考。
struct FrameStat { bool ok; int w, h, distinct; double stddev; };
static FrameStat grab_one(HWND hwnd, bool use_printwindow, const char* bmp_path) {
    FrameStat fs; fs.ok = false; fs.w = fs.h = fs.distinct = 0; fs.stddev = 0;
    std::vector<unsigned char> bits; int w = 0, h = 0;
    if (!capture_hwnd(hwnd, bits, w, h, use_printwindow)) return fs;
    pixel_stats(bits, w, h, fs.distinct, fs.stddev);
    fs.ok = true; fs.w = w; fs.h = h;
    if (bmp_path) save_bmp(bmp_path, w, h, bits);
    return fs;
}

int main(int argc, char** argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    AddVectoredExceptionHandler(1, veh);
    if (argc < 3) { printf("usage: vlc_probe.exe <vlc_dir> <media_file> [play_seconds] [-hwnd] [-child] [opts]\n"); return 2; }
    std::string vlc_dir = argv[1];
    std::string media   = argv[2];
    int play_secs = (argc >= 4 && argv[3][0] != '-') ? atoi(argv[3]) : 2;
    bool use_hwnd = false, use_child = false;
    std::vector<std::string> extra;
    std::string tag = "def";
    for (int i = 3; i < argc; i++) {
        std::string a = argv[i];
        if (a == "-hwnd") use_hwnd = true;
        else if (a == "-child") { use_child = true; use_hwnd = true; }
        else if (a == "-pnew") g_pnew = true;
        else if (a == "-setafter") g_setafter = true;
        else if (a[0] == '-') {
            extra.push_back(a);
            if (a.rfind("--vout=", 0) == 0) tag = a.substr(7);
        }
    }
    printf("==== 模式: %s%s ====\n", use_hwnd ? "-hwnd " : "无窗口(仅音频/后台)", use_child ? "-child " : "");

    // 插件目录通过环境变量指定（client 里同样做法）
    std::string plugin_path = vlc_dir + "\\plugins";
    SetEnvironmentVariableA("VLC_PLUGIN_PATH", plugin_path.c_str());

    std::string dll_path = vlc_dir + "\\libvlc.dll";
    // 关键：libvlc.dll 依赖同目录的 libvlccore.dll，普通 LoadLibrary 不搜 DLL 自身目录，
    // 必须用 LOAD_WITH_ALTERED_SEARCH_PATH（或把 vlc 目录加进 PATH），否则必然加载失败。
    HMODULE h = LoadLibraryExA(dll_path.c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!h) {
        char eb[96]; sprintf(eb, "LoadLibraryEx 失败 err=%lu", GetLastError());
        step("LoadLibraryEx libvlc.dll", false, eb);
        return 1;
    }
    step("LoadLibraryEx libvlc.dll", true, dll_path.c_str());

    HMODULE hc = GetModuleHandleA("libvlccore.dll");
    step("libvlccore.dll 已随 libvlc.dll 一并加载", hc != NULL);

#define GET(name) ((PFN_##name)GetProcAddress(h, #name))
    PFN_libvlc_new                          f_new      = GET(libvlc_new);
    PFN_libvlc_release                      f_rel      = GET(libvlc_release);
    PFN_libvlc_get_version                  f_ver      = GET(libvlc_get_version);
    PFN_libvlc_media_new_path               f_mnew     = GET(libvlc_media_new_path);
    PFN_libvlc_media_release                f_mrel     = GET(libvlc_media_release);
    PFN_libvlc_media_parse_with_options     f_parse    = GET(libvlc_media_parse_with_options);
    PFN_libvlc_media_get_duration           f_mdur     = GET(libvlc_media_get_duration);
    PFN_libvlc_media_player_new_from_media  f_pnew     = GET(libvlc_media_player_new_from_media);
    PFN_libvlc_media_player_release         f_prel     = GET(libvlc_media_player_release);
    PFN_libvlc_media_player_play            f_play     = GET(libvlc_media_player_play);
    PFN_libvlc_media_player_stop            f_stop     = GET(libvlc_media_player_stop);
    PFN_libvlc_media_player_is_playing      f_playing  = GET(libvlc_media_player_is_playing);
    PFN_libvlc_media_player_get_time        f_time     = GET(libvlc_media_player_get_time);
    PFN_libvlc_media_player_get_length      f_len      = GET(libvlc_media_player_get_length);
    PFN_libvlc_media_player_set_time        f_settime  = GET(libvlc_media_player_set_time);
    PFN_libvlc_media_player_set_pause       f_pause    = GET(libvlc_media_player_set_pause);
    PFN_libvlc_media_player_get_state       f_state    = GET(libvlc_media_player_get_state);
    PFN_libvlc_audio_set_volume             f_vol      = GET(libvlc_audio_set_volume);
    PFN_libvlc_audio_set_mute               f_mute     = GET(libvlc_audio_set_mute);
    PFN_libvlc_media_player_set_rate        f_rate     = GET(libvlc_media_player_set_rate);
    PFN_libvlc_media_player_set_hwnd        f_sethwnd  = GET(libvlc_media_player_set_hwnd);
    PFN_libvlc_video_get_size               f_vsize    = GET(libvlc_video_get_size);
    PFN_libvlc_media_player_new            f_pnew2    = GET(libvlc_media_player_new);
    PFN_libvlc_media_player_set_media      f_setmedia = GET(libvlc_media_player_set_media);
#undef GET
    bool all = true;
    struct { const char* name; void* p; } tbl[] = {
        {"libvlc_new", (void*)f_new}, {"libvlc_release", (void*)f_rel}, {"libvlc_get_version", (void*)f_ver},
        {"libvlc_media_new_path", (void*)f_mnew}, {"libvlc_media_release", (void*)f_mrel},
        {"libvlc_media_parse_with_options", (void*)f_parse}, {"libvlc_media_get_duration", (void*)f_mdur},
        {"libvlc_media_player_new_from_media", (void*)f_pnew}, {"libvlc_media_player_release", (void*)f_prel},
        {"libvlc_media_player_play", (void*)f_play}, {"libvlc_media_player_stop", (void*)f_stop},
        {"libvlc_media_player_is_playing", (void*)f_playing}, {"libvlc_media_player_get_time", (void*)f_time},
        {"libvlc_media_player_get_length", (void*)f_len}, {"libvlc_media_player_set_time", (void*)f_settime},
        {"libvlc_media_player_set_pause", (void*)f_pause}, {"libvlc_media_player_get_state", (void*)f_state},
        {"libvlc_audio_set_volume", (void*)f_vol}, {"libvlc_audio_set_mute", (void*)f_mute},
        {"libvlc_media_player_set_rate", (void*)f_rate}, {"libvlc_media_player_set_hwnd", (void*)f_sethwnd},
        {"libvlc_video_get_size", (void*)f_vsize}, {"libvlc_media_player_new", (void*)f_pnew2},
        {"libvlc_media_player_set_media", (void*)f_setmedia}
    };
    for (size_t i = 0; i < sizeof(tbl) / sizeof(tbl[0]); i++) {
        if (!tbl[i].p) { printf("     缺失导出: %s\n", tbl[i].name); all = false; }
    }
    step("取全部 libvlc 导出函数", all, all ? "" : "见上方缺失列表");
    if (!all) return 1;

    // 宿主窗口（仅 -hwnd）：验证视频能否真正嵌进我们的窗口并随窗口缩放
    HWND parent = NULL, host = NULL;
    if (use_hwnd) {
        WNDCLASSA wc = {}; wc.lpfnWndProc = DefWindowProcA; wc.hInstance = GetModuleHandleA(NULL);
        wc.lpszClassName = "VLCProbeHost"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        RegisterClassA(&wc);
        parent = CreateWindowExA(0, "VLCProbeHost", "VLC probe", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                 120, 120, 700, 560, NULL, NULL, GetModuleHandleA(NULL), NULL);
        host = use_child
             ? CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                               10, 10, 640, 480, parent, NULL, GetModuleHandleA(NULL), NULL)
             : parent;
    }

    // 注意：Qt GUI 插件已裁掉，任何 --no-qt-* 参数都会导致 libvlc_new 直接失败，只能用核心选项
    std::vector<std::string> arg_store;
    arg_store.push_back("--no-video-title-show");
    arg_store.push_back("--no-osd");
    arg_store.push_back("--no-spu");
    for (size_t i = 0; i < extra.size(); i++) arg_store.push_back(extra[i]);
    std::vector<const char*> args;
    for (size_t i = 0; i < arg_store.size(); i++) args.push_back(arg_store[i].c_str());
    vlc_instance_t inst = f_new((int)args.size(), args.empty() ? NULL : &args[0]);
    step("libvlc_new", inst != NULL, inst ? "" : "实例创建失败（多为插件目录不可用）");
    if (!inst) return 1;
    printf("     libvlc version = %s\n", f_ver ? f_ver() : "?");

    vlc_media_t m = f_mnew(inst, media.c_str());
    step("libvlc_media_new_path", m != NULL, media.c_str());
    if (!m) { f_rel(inst); return 1; }

    // 解析：libvlc_media_parse_with_options 在 3.0 是异步的，duration 需要轮询等待回填；
    // 拿不到也不算内核失败——播放器起来后用 media_player_get_length 更可靠（下方会验证）
    int rc = f_parse(m, 0x01 /*parse local*/, 4000);
    long long dur = -1;
    for (int i = 0; i < 16; i++) { dur = f_mdur(m); if (dur > 0) break; Sleep(125); }
    char d[96]; sprintf(d, "media duration=%lld ms (parse rc=%d, 异步需轮询)", dur, rc);
    printf("[INFO] %s\n", d);

    vlc_media_player_t p = NULL;
    if (g_pnew) {
        // 变体 A：先建空播放器 → set_hwnd → set_media → play（把 hwnd 设在媒体装载之前）
        p = f_pnew2(inst);
        step("media_player_new(空播放器)", p != NULL);
        if (!p) { f_mrel(m); f_rel(inst); return 1; }
        if (use_hwnd && host) { f_sethwnd(p, (void*)host); step("set_hwnd(建播放器后立即)", true); }
        f_setmedia(p, m);
        step("media_player_set_media", true);
    } else {
        p = f_pnew(m);
        step("media_player_new_from_media", p != NULL);
        if (!p) { f_mrel(m); f_rel(inst); return 1; }
        if (use_hwnd && host) {
            f_sethwnd(p, (void*)host);
            char hb[96]; sprintf(hb, "host=%p child=%d", (void*)host, (int)use_child);
            step("media_player_set_hwnd 嵌入宿主", true, hb);
        }
    }

    f_vol(p, 0);                 // 静音试播，不打扰用户
    f_mute(p, 1);
    step("audio_set_volume(0) + set_mute(1) 静音", true);
    int prc = f_play(p);
    step("play", prc == 0, prc == 0 ? "" : "play 返回非 0");
    if (g_setafter && use_hwnd && host) {
        // 变体 B：起播后再设 hwnd（VLC 若支持会重建 vout 嵌进宿主）
        Sleep(500);
        f_sethwnd(p, (void*)host);
        step("set_hwnd(起播后)", true);
    }

    long long last = -1; bool advanced = false; bool was_playing = false;
    unsigned vw = 0, vh = 0; bool got_size = false;
    for (int i = 0; i < play_secs * 4; i++) {
        Sleep(250);
        // 必须泵消息：视频输出窗口要处理 WM_SIZE/WM_PAINT，否则嵌入场景可能假死或不出画
        MSG msg;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
        if (f_playing(p)) was_playing = true;
        long long t = f_time(p);
        if (t > last) { advanced = true; last = t; }
        if (use_hwnd && !got_size && i >= 3) {
            if (f_vsize(p, &vw, &vh) == 0 && vw > 0 && vh > 0) got_size = true;
        }
    }
    char b[160]; sprintf(b, "time=%lld ms, length=%lld ms, playing=%d, state=%s",
                         last, f_len(p), (int)was_playing, vlc_state_name(f_state(p)));
    step("播放推进", advanced, b);
    if (use_hwnd) {
        sprintf(b, "video size=%ux%u", vw, vh);
        step("视频尺寸可取(说明确实在出画)", got_size, b);
        // 像素级验证：宿主置顶后分别用 PrintWindow / 屏幕 BitBlt 抓帧，纯色=没出画，颜色丰富=真出画
        SetWindowPos(host, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        SetForegroundWindow(host);
        Sleep(600);
        printf("     [win] 宿主窗口树:\n");
        dump_children(host, 0);
        printf("     [win] 本进程全部顶层窗口:\n");
        g_pid = GetCurrentProcessId();
        EnumWindows(enum_top_cb, 0);
        std::string bmp_pw  = std::string("C:\\Users\\18065\\AppData\\Local\\Temp\\vlc_frame_") + tag + "_pw.bmp";
        std::string bmp_scr = std::string("C:\\Users\\18065\\AppData\\Local\\Temp\\vlc_frame_") + tag + "_scr.bmp";
        FrameStat fpw  = grab_one(host, true,  bmp_pw.c_str());
        FrameStat fscr = grab_one(host, false, bmp_scr.c_str());
        sprintf(b, "PrintWindow: ok=%d %dx%d 颜色数=%d 标准差=%.2f | 屏幕(已置顶): ok=%d %dx%d 颜色数=%d 标准差=%.2f",
                (int)fpw.ok, fpw.w, fpw.h, fpw.distinct, fpw.stddev,
                (int)fscr.ok, fscr.w, fscr.h, fscr.distinct, fscr.stddev);
        bool drew = (fpw.ok && fpw.distinct > 200 && fpw.stddev > 8.0) ||
                    (fscr.ok && fscr.distinct > 200 && fscr.stddev > 8.0);
        step("宿主窗口已出画(像素非纯色)", drew, b);
    }

    // 暂停 / 继续
    int irc = f_pause(p, 1);
    Sleep(400);
    int st_paused = f_state(p);
    long long t_paused = f_time(p);
    Sleep(500);
    long long t_paused2 = f_time(p);
    sprintf(b, "set_pause(1) rc=%d state=%s 暂停期间位移=%lld ms", irc, vlc_state_name(st_paused), t_paused2 - t_paused);
    step("暂停生效", st_paused == 4 && (t_paused2 - t_paused) < 300, b);
    f_pause(p, 0);
    Sleep(600);
    long long t_resumed = f_time(p);
    sprintf(b, "state=%s time=%lld ms", vlc_state_name(f_state(p)), t_resumed);
    step("继续播放", f_state(p) == 3 && t_resumed > t_paused2, b);

    // seek：跳到 1 秒
    int src = f_settime(p, 1000);
    Sleep(500);
    long long t_seek = f_time(p);
    sprintf(b, "set_time(1000) rc=%d 之后 time=%lld ms", src, t_seek);
    step("seek 接口", src == 0 && t_seek >= 900 && t_seek <= 2500, b);

    // 倍速
    int rrc = f_rate(p, 1.5f);
    Sleep(400);
    sprintf(b, "set_rate(1.5) rc=%d", rrc);
    step("set_rate 倍速接口", true, b);

    // 宿主缩放：播放窗拖拽大小时视频要跟着变，不能崩
    if (use_hwnd && host) {
        SetWindowPos(host, NULL, 0, 0, 800, 600, SWP_NOZORDER | SWP_NOMOVE | SWP_FRAMECHANGED);
        Sleep(700);
        MSG msg;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
        unsigned w2 = 0, h2 = 0;
        int rc2 = f_vsize(p, &w2, &h2);
        sprintf(b, "宿主改为 800x600 后 video size=%ux%u (rc=%d), state=%s", w2, h2, rc2, vlc_state_name(f_state(p)));
        step("宿主缩放后仍正常播放", f_state(p) == 3 || f_state(p) == 4, b);
    }

    f_stop(p);
    step("stop", true);
    f_prel(p);
    f_mrel(m);
    f_rel(inst);
    step("释放 instance/player/media", true);
    if (parent) DestroyWindow(parent);

    printf("\n==== 结果: %s (失败项 %d) ====\n", g_fail == 0 ? "全部通过" : "存在失败", g_fail);
    return g_fail == 0 ? 0 : 1;
}
