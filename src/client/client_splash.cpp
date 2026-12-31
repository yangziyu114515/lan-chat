// 启动闪屏与前台置顶（v9.0.4 M4 从 client.cpp 拆出）
#include "client_internal.h"
#include <windows.h>
#include <gdiplus.h>
#include <string>
#include <cstdlib>
#include <cstring>
namespace GP = Gdiplus;

// ===== v9.0.1 客户端启动入场闪屏：品牌渐变 + Logo 弹入 + 光环 + 进度条 + 淡入淡出 =====
#define LCS_SPLASH_TIMER 9101
static HWND g_lcs_splash = NULL;
static bool g_lcs_splash_done = false;
static DWORD g_lcs_splash_t0 = 0;
static HICON g_lcs_splash_icon = NULL;
static GP::Bitmap* g_lcs_bmp = NULL;   // 256 高清源图，供高质量缩放
static ULONG_PTR g_lcs_gdi_token = 0;
static float lcs_ease_out_cubic(float x) { return 1.0f - (1.0f - x) * (1.0f - x) * (1.0f - x); }
static float lcs_ease_out_back(float x) { float c1 = 1.70158f, c3 = c1 + 1.0f, u = x - 1.0f; return 1.0f + c3 * u * u * u + c1 * u * u; }
static float lcs_ease_in_out(float x) { return x < 0.5f ? 2.0f * x * x : 1.0f - ((-2.0f * x + 2.0f) * (-2.0f * x + 2.0f)) / 2.0f; }

static HFONT lcs_splash_font(int px, int weight) {
    return CreateFontA(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
}
static LRESULT CALLBACK LcsSplashProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_TIMER && wp == LCS_SPLASH_TIMER) {
        DWORD el = GetTickCount() - g_lcs_splash_t0;
        int alpha = 255;
        if (el < 280) alpha = (int)(255 * lcs_ease_out_cubic(el / 280.0f));
        else if (el > 1750) { float k = (el - 1750) / 350.0f; if (k > 1) k = 1; alpha = (int)(255 * (1.0f - lcs_ease_out_cubic(k))); }
        SetLayeredWindowAttributes(h, 0, (BYTE)alpha, LWA_ALPHA);
        InvalidateRect(h, NULL, FALSE);
        if (el >= 2150) { g_lcs_splash_done = true; DestroyWindow(h); }
        return 0;
    }
    if (msg == WM_LBUTTONDOWN) { g_lcs_splash_done = true; DestroyWindow(h); return 0; }
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc); int W = rc.right, H = rc.bottom;
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, W, H);
        HBITMAP ob = (HBITMAP)SelectObject(mem, bmp);
        for (int y = 0; y < H; y++) {
            float k = (float)y / (H > 1 ? H - 1 : 1);
            int r = (int)(22 + (34 - 22) * k), g = (int)(32 + (96 - 32) * k), b = (int)(66 + (214 - 66) * k);
            HBRUSH br = CreateSolidBrush(RGB(r, g, b)); RECT ln = { 0, y, W, y + 1 }; FillRect(mem, &ln, br); DeleteObject(br);
        }
        // 角落装饰光晕
        HBRUSH glow1 = CreateSolidBrush(RGB(40, 84, 190)); HPEN np = (HPEN)GetStockObject(NULL_PEN);
        HBRUSH og1 = (HBRUSH)SelectObject(mem, glow1); HPEN op1 = (HPEN)SelectObject(mem, np);
        Ellipse(mem, -SC(90), -SC(110), SC(150), SC(130));
        Ellipse(mem, W - SC(120), H - SC(120), W + SC(120), H + SC(120));
        SelectObject(mem, og1); SelectObject(mem, op1); DeleteObject(glow1);
        DWORD el = GetTickCount() - g_lcs_splash_t0;
        float logoP = lcs_ease_out_back(el / 620.0f); if (logoP < 0) logoP = 0; if (logoP > 1.15f) logoP = 1.15f;
        float ringP = lcs_ease_out_cubic(el / 900.0f); if (ringP > 1) ringP = 1;
        int ccx = W / 2, ccy = SC(106);
        for (int ri = 0; ri < 2; ri++) {
            int rr = (int)(SC(72) * ringP) - ri * SC(14);
            if (rr > SC(4)) {
                HPEN pen = CreatePen(PS_SOLID, SC(3), RGB(120, 172, 255));
                HPEN oldPen = (HPEN)SelectObject(mem, pen);
                HBRUSH oldBr = (HBRUSH)SelectObject(mem, GetStockObject(NULL_BRUSH));
                Ellipse(mem, ccx - rr, ccy - rr, ccx + rr, ccy + rr);
                SelectObject(mem, oldPen); SelectObject(mem, oldBr); DeleteObject(pen);
            }
        }
        int ls = (int)(SC(72) * (0.6f + 0.4f * logoP));
        if (ls > 4) {
            HBRUSH wb = CreateSolidBrush(RGB(255, 255, 255));
            HBRUSH ow = (HBRUSH)SelectObject(mem, wb); HPEN op = (HPEN)SelectObject(mem, np);
            Ellipse(mem, ccx - ls / 2 - SC(9), ccy - ls / 2 - SC(9), ccx + ls / 2 + SC(9), ccy + ls / 2 + SC(9));
            SelectObject(mem, ow); SelectObject(mem, op); DeleteObject(wb);
            if (g_lcs_bmp) {
                GP::Graphics gg(mem);
                gg.SetPageUnit(GP::UnitPixel);   // 锁定设备像素，避免内存 DC 的 DPI 换算让目标矩形被二次缩放
                gg.SetInterpolationMode(GP::InterpolationModeHighQualityBicubic);
                gg.SetSmoothingMode(GP::SmoothingModeHighQuality);
                gg.SetPixelOffsetMode(GP::PixelOffsetModeHighQuality);
                gg.DrawImage(g_lcs_bmp, GP::Rect((INT)(ccx - ls / 2), (INT)(ccy - ls / 2), ls, ls),
                             0, 0, g_lcs_bmp->GetWidth(), g_lcs_bmp->GetHeight(), GP::UnitPixel);
            } else if (g_lcs_splash_icon) {
                DrawIconEx(mem, ccx - ls / 2, ccy - ls / 2, g_lcs_splash_icon, ls, ls, 0, NULL, DI_NORMAL);
            }
        }
        SetBkMode(mem, TRANSPARENT);
        HFONT fTitle = lcs_splash_font(SC(23), FW_BOLD); HFONT fSub = lcs_splash_font(SC(11), FW_NORMAL);
        HFONT fTip = lcs_splash_font(SC(10), FW_NORMAL); HFONT fCopy = lcs_splash_font(SC(9), FW_NORMAL);
        HFONT oldF = (HFONT)SelectObject(mem, fTitle); SetTextColor(mem, RGB(255, 255, 255));
        RECT tr = { 0, SC(166), W, SC(198) }; DrawTextA(mem, "局域网聊天", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(mem, fSub); SetTextColor(mem, RGB(196, 214, 255));
        RECT sr = { 0, SC(200), W, SC(220) }; DrawTextA(mem, "LAN CHAT  ·  v" MY_VERSION, -1, &sr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(mem, fTip); SetTextColor(mem, RGB(206, 220, 248));
        float prog = lcs_ease_in_out(el / 1500.0f); if (prog > 1) prog = 1;
        int bw = SC(240), bh = SC(6), bx = (W - bw) / 2, by = H - SC(66);
        HBRUSH track = CreateSolidBrush(RGB(72, 94, 150)); HPEN np2 = (HPEN)GetStockObject(NULL_PEN);
        HBRUSH ot = (HBRUSH)SelectObject(mem, track); HPEN op2 = (HPEN)SelectObject(mem, np2);
        RoundRect(mem, bx, by, bx + bw, by + bh, bh / 2, bh / 2);
        SelectObject(mem, ot); SelectObject(mem, op2); DeleteObject(track);
        int fillw = (int)(bw * prog); if (fillw < bh) fillw = bh;
        HBRUSH fill = CreateSolidBrush(RGB(132, 192, 255));
        HBRUSH of = (HBRUSH)SelectObject(mem, fill); HPEN op3 = (HPEN)SelectObject(mem, np2);
        RoundRect(mem, bx, by, bx + fillw, by + bh, bh / 2, bh / 2);
        SelectObject(mem, of); SelectObject(mem, op3); DeleteObject(fill);
        RECT tipr = { 0, H - SC(52), W, H - SC(36) }; DrawTextA(mem, "正在启动，请稍候…", -1, &tipr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(mem, fCopy); SetTextColor(mem, RGB(150, 170, 210));
        RECT cr = { 0, H - SC(28), W, H - SC(12) }; DrawTextA(mem, "2026 杨子 出品", -1, &cr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(mem, oldF);
        DeleteObject(fTitle); DeleteObject(fSub); DeleteObject(fTip); DeleteObject(fCopy);
        BitBlt(hdc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob);
        DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps); return 0;
    }
    if (msg == WM_DESTROY) { g_lcs_splash = NULL; return 0; }
    return DefWindowProcA(h, msg, wp, lp);
}
void ShowStartupSplash(HINSTANCE hi) {
    // 闪屏是进程第一个窗口。默认清单未声明 dpiAware，进程级 SetProcessDpiAwarenessContext
    // 可能因清单/父进程上下文而失败，导致整个闪屏被 DWM 按位图拉伸（200% 缩放下明显发虚）。
    // 这里在创建窗口前，仅把“当前线程”临时抬到 PerMonitorV2，并按真实 DPI 校准 SC 缩放；
    // 闪屏结束后还原线程上下文与全局缩放，不影响主窗口既有行为。
    HANDLE lcs_old_ctx = NULL;
    int lcs_saved_scale = g_scale100;
    {
        HMODULE u32 = GetModuleHandleA("user32.dll");
        typedef HANDLE (WINAPI *SetThreadCtxFn)(HANDLE);
        SetThreadCtxFn pSetT = u32 ? (SetThreadCtxFn)GetProcAddress(u32, "SetThreadDpiAwarenessContext") : NULL;
        if (pSetT) lcs_old_ctx = pSetT((HANDLE)-4);   // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        HDC dc0 = GetDC(NULL);
        int dpi0 = dc0 ? GetDeviceCaps(dc0, LOGPIXELSY) : 96;
        if (dc0) ReleaseDC(NULL, dc0);
        if (dpi0 < 96) dpi0 = 96;
        g_scale100 = dpi0 * 100 / 96;
    }
    WNDCLASSA wc = {}; wc.lpfnWndProc = LcsSplashProc; wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "LcStartupSplashV901"; wc.hbrBackground = NULL;
    RegisterClassA(&wc);
    int sw = SC(460), sh = SC(300);
    int sx = (GetSystemMetrics(SM_CXSCREEN) - sw) / 2, sy = (GetSystemMetrics(SM_CYSCREEN) - sh) / 2;
    g_lcs_splash_done = false; g_lcs_splash_t0 = GetTickCount();
    { GP::GdiplusStartupInput in; GP::GdiplusStartup(&g_lcs_gdi_token, &in, NULL); }
    // 关键：固定请求 ico 内最大的原生 256 帧，绝不能用 SC(256)——高 DPI（如 200%）下
    // SC(256)=512 会超过 ico 最大帧，GDI 先把 256 放大到 512 造成源头模糊，再缩回也救不回。
    // 实际物理目标尺寸（SC(72)，200% 下约 144）小于 256，交给 GDI+ 高质量下采样即可。
    g_lcs_splash_icon = (HICON)LoadImageA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(1), IMAGE_ICON, 256, 256, LR_DEFAULTCOLOR);
    g_lcs_bmp = g_lcs_splash_icon ? new GP::Bitmap(g_lcs_splash_icon) : NULL;
    if (g_lcs_bmp && g_lcs_bmp->GetLastStatus() != GP::Ok) { delete g_lcs_bmp; g_lcs_bmp = NULL; }
    HWND hw = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, "LcStartupSplashV901", "", WS_POPUP, sx, sy, sw, sh, NULL, NULL, hi, NULL);
    g_lcs_splash = hw;
    HRGN rgn = CreateRoundRectRgn(0, 0, sw + 1, sh + 1, SC(18), SC(18)); SetWindowRgn(hw, rgn, TRUE);
    SetLayeredWindowAttributes(hw, 0, 0, LWA_ALPHA);
    ShowWindow(hw, SW_SHOW); UpdateWindow(hw);
    SetTimer(hw, LCS_SPLASH_TIMER, 16, NULL);
    MSG m;
    while (!g_lcs_splash_done) { if (GetMessage(&m, NULL, 0, 0) <= 0) break; TranslateMessage(&m); DispatchMessage(&m); }
    KillTimer(hw, LCS_SPLASH_TIMER);
    if (hw && IsWindow(hw)) DestroyWindow(hw);
    if (g_lcs_bmp) { delete g_lcs_bmp; g_lcs_bmp = NULL; }
    if (g_lcs_splash_icon) { DestroyIcon(g_lcs_splash_icon); g_lcs_splash_icon = NULL; }
    if (g_lcs_gdi_token) { GP::GdiplusShutdown(g_lcs_gdi_token); g_lcs_gdi_token = 0; }
    // 还原线程 DPI 上下文与全局缩放，主窗口继续沿用进程原有感知状态
    g_scale100 = lcs_saved_scale;
    if (lcs_old_ctx) {
        HMODULE u32 = GetModuleHandleA("user32.dll");
        typedef HANDLE (WINAPI *SetThreadCtxFn)(HANDLE);
        SetThreadCtxFn pSetT = u32 ? (SetThreadCtxFn)GetProcAddress(u32, "SetThreadDpiAwarenessContext") : NULL;
        if (pSetT) pSetT(lcs_old_ctx);
    }
}
// v9.0.2 #124: 启动后强制主窗到前台，避免被已打开的其他窗口压在底层；Windows 前台锁定时用 AttachThreadInput 绕过
void force_main_foreground(HWND h) {
    if (!h || !IsWindow(h)) return;
    if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
    DWORD fgTid = GetWindowThreadProcessId(GetForegroundWindow(), NULL);
    DWORD curTid = GetCurrentThreadId();
    bool attached = (fgTid != 0 && fgTid != curTid);
    if (attached) AttachThreadInput(curTid, fgTid, TRUE);
    BringWindowToTop(h);
    SetForegroundWindow(h);
    SetActiveWindow(h);
    if (attached) AttachThreadInput(curTid, fgTid, FALSE);
}
