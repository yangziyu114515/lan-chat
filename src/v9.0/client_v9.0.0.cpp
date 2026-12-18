#define STRSAFE_NO_DEPRECATE
#define _WINSOCKAPI_
#define _WIN32_WINNT 0x0600
#define WINVER 0x0600
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <cstdlib>
#include <windowsx.h>
#include <richedit.h>
#include <commctrl.h>
#include <shellapi.h>
#include <commdlg.h>
#include <shlobj.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <dshow.h>
#include <wincodec.h>
#include <strsafe.h>
#include <string>
#include <thread>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <chrono>
#include <fstream>
#include <sstream>
#include <queue>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <ctime>
#include <cmath>
#include <functional>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "dwmapi.lib")
using namespace std;
// ============ 消息宏 ============
#define WM_TRAYICON (WM_USER + 300)
#define WM_UPDATE_FOUND (WM_USER + 500)
#define WM_CLIPBOARD_IMAGE (WM_USER + 400)
#define WM_KICKED (WM_USER + 200)
#define WM_SERVER_CLOSED (WM_USER + 201)
#ifndef WM_CLIPBOARDUPDATE
#define WM_CLIPBOARDUPDATE 0x031D
#endif
// ============ 版本配置 ============
#define MY_VERSION "9.0.0"
#define GITEE_OWNER "yangziyu114515"
#define GITEE_REPO  "lan-chat"
// ============ WinHTTP 动态加载 ============
typedef PVOID HINTERNET;
typedef unsigned short INTERNET_PORT;
#define INTERNET_DEFAULT_HTTP_PORT 80
#define INTERNET_DEFAULT_HTTPS_PORT 443
#define WINHTTP_ACCESS_TYPE_DEFAULT_PROXY 0
#define WINHTTP_NO_PROXY_NAME NULL
#define WINHTTP_NO_PROXY_BYPASS NULL
#define WINHTTP_NO_REFERER NULL
#define WINHTTP_DEFAULT_ACCEPT_TYPES NULL
#define WINHTTP_NO_ADDITIONAL_HEADERS NULL
#define WINHTTP_NO_REQUEST_DATA NULL
#define WINHTTP_FLAG_SECURE 0x00800000
#define WINHTTP_ADDREQ_FLAG_ADD 0x20000000
#define WINHTTP_OPTION_SECURE_PROTOCOLS 84
#define WINHTTP_OPTION_REDIRECT_POLICY 110
#define WINHTTP_OPTION_SECURITY_FLAGS 31
#define SECURITY_FLAG_IGNORE_UNKNOWN_CA 0x00000100
#define SECURITY_FLAG_IGNORE_CERT_DATE_INVALID 0x00002000
#define SECURITY_FLAG_IGNORE_CERT_CN_INVALID 0x00001000
#define SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE 0x00000200
#define WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS 0
typedef HINTERNET (WINAPI *pWinHttpOpen)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
typedef HINTERNET (WINAPI *pWinHttpConnect)(HINTERNET, LPCWSTR, INTERNET_PORT, DWORD);
typedef HINTERNET (WINAPI *pWinHttpOpenRequest)(HINTERNET, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR*, DWORD);
typedef BOOL (WINAPI *pWinHttpSetOption)(HINTERNET, DWORD, LPVOID, DWORD);
typedef BOOL (WINAPI *pWinHttpSetTimeouts)(HINTERNET, int, int, int, int);
typedef BOOL (WINAPI *pWinHttpSendRequest)(HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *pWinHttpReceiveResponse)(HINTERNET, LPVOID);
typedef BOOL (WINAPI *pWinHttpQueryDataAvailable)(HINTERNET, LPDWORD);
typedef BOOL (WINAPI *pWinHttpReadData)(HINTERNET, LPVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI *pWinHttpCloseHandle)(HINTERNET);
typedef BOOL (WINAPI *pWinHttpAddRequestHeaders)(HINTERNET, LPCWSTR, DWORD, DWORD);
static pWinHttpOpen              _WinHttpOpen = NULL;
static pWinHttpConnect           _WinHttpConnect = NULL;
static pWinHttpOpenRequest       _WinHttpOpenRequest = NULL;
static pWinHttpSetOption         _WinHttpSetOption = NULL;
static pWinHttpSetTimeouts       _WinHttpSetTimeouts = NULL;
static pWinHttpSendRequest       _WinHttpSendRequest = NULL;
static pWinHttpReceiveResponse   _WinHttpReceiveResponse = NULL;
static pWinHttpQueryDataAvailable _WinHttpQueryDataAvailable = NULL;
static pWinHttpReadData          _WinHttpReadData = NULL;
static pWinHttpCloseHandle       _WinHttpCloseHandle = NULL;
static pWinHttpAddRequestHeaders _WinHttpAddRequestHeaders = NULL;
bool load_winhttp_cli() {
    HMODULE h = LoadLibraryA("winhttp.dll");
    if (!h) return false;
    _WinHttpOpen = (pWinHttpOpen)GetProcAddress(h, "WinHttpOpen");
    _WinHttpConnect = (pWinHttpConnect)GetProcAddress(h, "WinHttpConnect");
    _WinHttpOpenRequest = (pWinHttpOpenRequest)GetProcAddress(h, "WinHttpOpenRequest");
    _WinHttpSetOption = (pWinHttpSetOption)GetProcAddress(h, "WinHttpSetOption");
    _WinHttpSetTimeouts = (pWinHttpSetTimeouts)GetProcAddress(h, "WinHttpSetTimeouts");
    _WinHttpSendRequest = (pWinHttpSendRequest)GetProcAddress(h, "WinHttpSendRequest");
    _WinHttpReceiveResponse = (pWinHttpReceiveResponse)GetProcAddress(h, "WinHttpReceiveResponse");
    _WinHttpQueryDataAvailable = (pWinHttpQueryDataAvailable)GetProcAddress(h, "WinHttpQueryDataAvailable");
    _WinHttpReadData = (pWinHttpReadData)GetProcAddress(h, "WinHttpReadData");
    _WinHttpCloseHandle = (pWinHttpCloseHandle)GetProcAddress(h, "WinHttpCloseHandle");
    _WinHttpAddRequestHeaders = (pWinHttpAddRequestHeaders)GetProcAddress(h, "WinHttpAddRequestHeaders");
    return _WinHttpOpen != NULL;
}
// 剪贴板动态加载
typedef BOOL (WINAPI *pAddClipboardFormatListener)(HWND);
typedef BOOL (WINAPI *pRemoveClipboardFormatListener)(HWND);
static pAddClipboardFormatListener _AddClipboardFormatListener = NULL;
static pRemoveClipboardFormatListener _RemoveClipboardFormatListener = NULL;
bool load_clipboard_api() {
    HMODULE h = LoadLibraryA("user32.dll");
    if (!h) return false;
    _AddClipboardFormatListener = (pAddClipboardFormatListener)GetProcAddress(h, "AddClipboardFormatListener");
    _RemoveClipboardFormatListener = (pRemoveClipboardFormatListener)GetProcAddress(h, "RemoveClipboardFormatListener");
    return _AddClipboardFormatListener != NULL;
}
// ============ 全局变量 ============
HWND g_hwnd = NULL;
HWND g_quit_btn = NULL;
HWND g_search_btn = NULL;
void show_search_dialog();
void emoji_panel_hide();
void emoji_panel_toggle(int w, int h);
// v8.9.5 新功能：@选择器 / 语音消息 / 导出记录
void at_panel_hide();
void at_panel_show();
void voice_toggle();
void voice_on_recv(const string& body);
void export_chat_html();
void draw_search_button(DRAWITEMSTRUCT* d);
void draw_quit_button(DRAWITEMSTRUCT* d);
// v8.9.5: 这三面旗子被 UI 线程和收发线程同时读写，普通 bool 属于 data race，换成原子量
atomic<bool> running(true), connected(false);
SOCKET sock = INVALID_SOCKET;
HWND g_input = NULL, g_send_btn = NULL, g_room_cb = NULL, g_theme_cb = NULL;
HWND g_room_btn = NULL, g_room_menu = NULL;
bool g_room_menu_cls = false;
int g_room_hover = -1, g_room_top = 0;
HWND g_emoji_btn = NULL, g_emoji_panel = NULL;
bool g_emoji_show = false;
// v8.9.5 新功能按钮与状态
HWND g_voice_btn = NULL, g_export_btn = NULL, g_at_panel = NULL;
WNDPROC g_old_voice_btn_proc = NULL;   // v8.9.8 语音按钮子类化旧窗口过程
bool g_at_show = false;
int g_at_pos = -1;                 // 输入框里 '@' 的下标
int g_at_hover = -1;
bool g_at_class_registered = false;
long long g_self_seq = 0;          // 本地待回执消息序号
string g_reply_id, g_reply_sender, g_reply_excerpt;   // 引用回复目标
string g_editing_msg_id;                              // v8.9.9 正在编辑的消息 id（空=非编辑态）
bool g_voice_rec = false;          // 是否正在录音
DWORD g_voice_start = 0;           // 录音开始时刻
int g_voice_seconds = 0;
bool g_voice_cancel_arm = false;   // v8.9.8 上滑取消候选（按住后上滑进入）
int g_voice_down_y = 0;            // 按下时按钮客户区 Y，用于上滑距离判定
int g_voice_rate = 8000;   // v8.9.7 语音采样率：8000=省流量(默认)，16000=标准
HWND g_nick_edit = NULL, g_ip_edit = NULL, g_pwd_edit = NULL, g_conn_btn = NULL, g_status_label = NULL, g_scan_btn = NULL;
// v8.9.1 cloud account
HWND g_account_btn = NULL;
bool g_account_mode = false, g_account_register = false;
bool g_account_bound = false;   // cloud account bound on the live connection
HWND g_hist_btn = NULL;
string g_hist_last_id;
bool g_hist_busy = false;
atomic<bool> g_reconnecting(false);   // v8.9.5: 跨线程
string g_acct_email, g_acct_pwd, g_acct_nick;
HWND g_file_btn = NULL, g_help_btn = NULL, g_user_list = NULL;
HWND g_font_up_btn = NULL, g_font_down_btn = NULL, g_clear_btn = NULL, g_ai_btn = NULL, g_game_btn = NULL;
HWND g_chat_title = NULL, g_room_title = NULL, g_user_title = NULL, g_msg_label = NULL;
HWND g_lbl_nick = NULL, g_lbl_ip = NULL, g_lbl_pwd = NULL, g_lbl_theme = NULL;
HWND g_collapse_btn = NULL, g_clipboard_check = NULL, g_jump_btn = NULL, g_set_btn = NULL;
string my_nickname = "用户", current_room = "大厅";
string g_last_nick, g_last_addr, g_last_pwd, g_last_room = "大厅";
bool g_last_online = false;
bool g_from_hub = false;
SOCKET g_wake_sock = INVALID_SOCKET; int g_wake_port = 0;
vector<string> rooms;
mutex msg_mutex;
queue<string> msg_queue;
// v8.9.8 #56: 断线/重连期间用户聊天消息本地发件箱，重连成功后按序补发（上限保护，FIFO 丢最旧）
vector<string> g_send_outbox;
mutex g_outbox_mu;
const size_t G_OUTBOX_MAX = 100;
string save_folder, config_path;
HFONT g_font = NULL, g_title_font = NULL, g_small_font = NULL, g_tiny_font = NULL;
HBRUSH g_bg = NULL, g_panel_bg = NULL, g_edit_bg = NULL, g_status_bg = NULL, g_light_bg = NULL, g_well_bg = NULL;
int current_theme = 1, current_font_size = 20;
int g_theme_follow = 1;   // v8.9.6: 1 = 主题跟随系统，0 = 手动指定
// v8.9.6: 去掉窗口四周那圈灰边（Win11 给无标题栏窗口画的 1px 系统边框色）
static void kill_gray_frame(HWND h)
{
    typedef HRESULT (WINAPI *FnDwmSet)(HWND, DWORD, LPCVOID, DWORD);
    static FnDwmSet fn = NULL;
    static bool resolved = false;
    if (!resolved) {
        HMODULE d = LoadLibraryA("dwmapi.dll");
        if (d) fn = (FnDwmSet)GetProcAddress(d, "DwmSetWindowAttribute");
        resolved = true;
    }
    if (!fn) return;
    DWORD none_color = 0xFFFFFFFE;   // DWMWA_COLOR_NONE
    fn(h, 34 /*DWMWA_BORDER_COLOR*/, &none_color, sizeof(none_color));
}
static COLORREF input_well_color() {
    if (current_theme == 0) return RGB(26, 30, 37);
    if (current_theme == 2) return RGB(34, 30, 26);
    return RGB(243, 246, 250);
}
static COLORREF input_well_border() {
    if (current_theme == 0) return RGB(58, 64, 78);
    if (current_theme == 2) return RGB(76, 68, 56);
    return RGB(219, 226, 236);
}
int win_w = 1210, win_h = 840, win_x = CW_USEDEFAULT, win_y = CW_USEDEFAULT;
bool g_sidebar_collapsed = false;
bool g_auto_collapsed = false;
// v8.9.1 在线用户（昵称 / IP / 禁言状态）
struct ChatUserRow { string nick, ip; bool muted; };
vector<ChatUserRow> g_user_rows;
const int SIDEBAR_WIDTH = 320;
int g_scale100 = 100;
int g_titlebar_h = 40;
inline int SC(int v) { int r = v * g_scale100 / 100; return r < 1 ? 1 : r; }
// 单行输入框的灰色占位提示（自己画，兼容旧版 comctl32）
static WNDPROC g_edit_oldproc = NULL;
static LRESULT CALLBACK EditCueProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    LRESULT r = CallWindowProcA(g_edit_oldproc, h, m, wp, lp);
    if (m == WM_PAINT) {
        const char* cue = (const char*)GetWindowLongPtrA(h, GWLP_USERDATA);
        char cur[8] = {0}; GetWindowTextA(h, cur, 8);
        if (cue && cue[0] && cur[0] == 0 && GetFocus() != h) {
            HDC dc = GetDC(h); RECT rc; GetClientRect(h, &rc);
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(158, 164, 176));
            HFONT f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0); HFONT of = NULL;
            if (f) of = (HFONT)SelectObject(dc, f);
            RECT tr = { SC(6), 0, rc.right - SC(2), rc.bottom };
            DrawTextA(dc, cue, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (of) SelectObject(dc, of);
            ReleaseDC(h, dc);
        }
    }
    if (m == WM_SETFOCUS || m == WM_KILLFOCUS) InvalidateRect(h, NULL, FALSE);
    return r;
}
static void edit_cue(HWND h, const char* text) {
    if (!h) return;
    if (!g_edit_oldproc) g_edit_oldproc = (WNDPROC)SetWindowLongPtrA(h, GWLP_WNDPROC, (LONG_PTR)EditCueProc);
    else SetWindowLongPtrA(h, GWLP_WNDPROC, (LONG_PTR)EditCueProc);
    SetWindowLongPtrA(h, GWLP_USERDATA, (LONG_PTR)text);
    InvalidateRect(h, NULL, TRUE);
}
// 输入框胶囊底（逻辑坐标），把原生 3D 边框换成圆角浅底
static map<HWND, RECT> g_edit_wells;
static void slim_edit(HWND h) {
    if (!h) return;
    SetWindowLongPtrA(h, GWL_STYLE, GetWindowLongPtrA(h, GWL_STYLE) & ~WS_BORDER);
    SetWindowLongPtrA(h, GWL_EXSTYLE, GetWindowLongPtrA(h, GWL_EXSTYLE) & ~WS_EX_CLIENTEDGE);
    SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
}
map<HWND, bool> g_btn_hover;
int g_unread = 0;
int g_unread_start_index = -1;   // v8.9.7 P2-4 第一条未读消息在 g_group_messages 中的下标
bool g_notify_sound = true;
bool g_auto_scan = true;        // 启动时自动扫描局域网
static string g_sync_nick, g_sync_pwd;   // 已登录账号，供设置同步使用
bool g_tray_blinking = false;
int g_search_hit_index = -1;
vector<string> g_input_history;
int g_history_pos = -1;
WNDPROC g_old_input_proc = NULL;
string g_draft;
NOTIFYICONDATAA g_nid;
bool g_tray_added = false;
bool g_clipboard_enabled = false;
DWORD g_last_clipboard_seq = 0;
HWND g_clipboard_next = NULL;
map<string, string> g_upload_files;
void register_media_path(const string& name, const string& full);
int media_kind(const string& p);
// 断点续传状态：服务器回报的已接收字节数 / 明确无会话
map<string, long long> g_up_ack;
set<string> g_up_nack;
mutex g_up_mutex;
condition_variable g_up_cv;
const long long MAX_FILE_SIZE = 5LL * 1024 * 1024 * 1024;
const int CHUNK_SIZE = 64 * 1024;
// AI 弹窗变量
HWND g_ai_dialog = NULL, g_ai_canvas = NULL, g_ai_input = NULL, g_ai_send_btn = NULL, g_ai_status = NULL;
HWND g_ai_font_up_btn = NULL, g_ai_font_down_btn = NULL, g_ai_stop_btn = NULL;
WNDPROC g_old_ai_input_proc = NULL;
bool g_ai_waiting = false;
int g_ai_font_size = 14;
bool g_ai_streaming = false;
string g_ai_stream_buffer;
bool g_ai_stream_msg_added = false;
int g_ai_stream_msg_index = -1;
struct MdSegment { string text; bool bold, italic, code, link; string link_url; COLORREF color; bool code_block = false; };
struct ChatMessage { string sender, content; vector<MdSegment> segments; time_t timestamp; bool is_user, is_tool; int height, y; bool height_cached; string tool_name, tool_args, tool_result; int bubble_w = 0; };
vector<ChatMessage> g_ai_messages;
int g_ai_scroll_y = 0, g_ai_total_height = 0;
int g_ai_view_height = 0, g_ai_view_width = 0;
const int AI_AVATAR_SIZE = 36, AI_PADDING = 12, AI_MSG_GAP = 10, AI_RADIUS = 12;
int g_ai_selected_msg = -1;
struct GroupMessage {
    string sender, content, msg_id;
    vector<MdSegment> segments;
    time_t timestamp;
    bool is_self, is_system, is_file, is_recalled, edited = false;
    COLORREF sys_color;
    int height, y;
    bool height_cached;
    // v8.9.5 新功能
    string quote_sender, quote_excerpt;   // 引用回复
    string media_file;                    // 语音等非正文媒体的真实文件名
    int send_state;                       // 0 无 / 1 待回执 / 2 已送达 / 3 已读
    int bubble_w;                         // 自适应气泡宽度（0=用默认）
};
HWND g_group_canvas = NULL;
vector<GroupMessage> g_group_messages;
int g_group_scroll_y = 0, g_group_total_height = 0;
int g_group_view_height = 0, g_group_view_width = 0;
const int GRP_AVATAR_SIZE = 32, GRP_PADDING = 10, GRP_MSG_GAP = 8, GRP_RADIUS = 10, GRP_MAX_BUBBLE = 500;
#define COLOR_BG           RGB(240, 242, 246)
#define COLOR_PANEL_BG     RGB(255, 255, 255)
#define COLOR_SECTION_FG   RGB(45, 80, 140)
#define COLOR_EDIT_BG      RGB(252, 252, 254)
#define COLOR_STATUS_BG    RGB(225, 228, 235)
#define COLOR_STATUS_FG    RGB(70, 80, 95)
#define COLOR_BTN_BG       RGB(0, 120, 210)
#define COLOR_BTN_HOVER    RGB(0, 100, 180)
#define COLOR_BTN_PRESS    RGB(0, 80, 160)
#define COLOR_BTN_DISABLED RGB(220, 222, 228)
#define COLOR_BTN_FG       RGB(255, 255, 255)
#define COLOR_BTN_FG_DIS   RGB(150, 150, 155)
struct ThemeFull { string name; COLORREF bg, panel_bg, edit_bg, edit_fg, status_bg, status_fg, section_fg, chat_bg; COLORREF bubble_self, bubble_other, normal_fg; COLORREF titlebar, titlebar_fg; };
ThemeFull g_themes_full[] = {
    {"深色", RGB(22, 25, 32), RGB(32, 36, 44), RGB(38, 42, 52), RGB(220, 220, 220), RGB(28, 32, 40), RGB(180, 185, 195), RGB(120, 170, 255), RGB(22, 25, 32), RGB(0, 120, 210), RGB(55, 58, 65), RGB(210, 210, 210), RGB(28, 32, 40), RGB(220, 220, 220)},
    {"浅色", RGB(245, 245, 248), RGB(255, 255, 255), RGB(252, 252, 254), RGB(30, 30, 30), RGB(225, 228, 235), RGB(70, 80, 95), RGB(45, 80, 140), RGB(248, 249, 251), RGB(0, 140, 255), RGB(230, 232, 235), RGB(50, 50, 50), RGB(45, 80, 140), RGB(255, 255, 255)},
    {"暖色", RGB(40, 35, 30), RGB(52, 46, 40), RGB(58, 52, 46), RGB(230, 220, 210), RGB(45, 40, 34), RGB(200, 190, 180), RGB(220, 160, 90), RGB(40, 35, 30), RGB(180, 100, 30), RGB(65, 58, 48), RGB(225, 215, 205), RGB(60, 50, 40), RGB(240, 230, 220)}
};
struct Theme { string name; COLORREF bg, bubble_self, bubble_other; };
Theme themes[] = { {"深色", RGB(22, 25, 32), RGB(0, 120, 210), RGB(55, 58, 65)}, {"浅色", RGB(245, 245, 248), RGB(0, 140, 255), RGB(230, 232, 235)}, {"暖色", RGB(40, 35, 30), RGB(180, 100, 30), RGB(65, 58, 48)} };
// v8.9.8 深色适配：弹窗 owner-draw 扁平按钮统一配色（primary=主题主色，其余随三套主题）
void theme_flat_button_colors(bool primary, bool pressed, COLORREF& bg, COLORREF& bd, COLORREF& tx) {
    ThemeFull& t = g_themes_full[current_theme];
    if (primary) { bg = pressed ? t.titlebar : t.bubble_self; bd = bg; tx = RGB(255, 255, 255); }
    else if (current_theme == 1) { bg = pressed ? RGB(226, 232, 240) : RGB(243, 244, 246); bd = RGB(222, 228, 236); tx = RGB(55, 65, 81); }
    else { bg = pressed ? t.edit_bg : t.status_bg; bd = t.edit_bg; tx = t.normal_fg; }
}
// 用弹窗面板底色填满 owner-draw 按钮整个矩形，避免圆角外露出系统默认白角
void fill_owner_button_base(HDC hdc, const RECT& r) {
    HBRUSH fb = CreateSolidBrush(g_themes_full[current_theme].panel_bg);
    FillRect(hdc, &r, fb); DeleteObject(fb);
}
int get_system_theme() {
    HKEY hKey; DWORD value = 1, size = sizeof(value);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        RegQueryValueExA(hKey, "AppsUseLightTheme", NULL, NULL, (LPBYTE)&value, &size); RegCloseKey(hKey);
    }
    return (int)value;
}
// ============ 基础功能 ============
bool send_all(const char* data, int len) { int sent = 0; while (sent < len) { int r = send(sock, data + sent, len - sent, 0); if (r <= 0) return false; sent += r; } return true; }
static mutex g_send_mu;   // M1: 心跳 / 上传 / UI / AI 流式共用同一条 socket，必须串行发送
bool send_msg(const string& msg, bool cache_when_offline = false) {
    // v8.9.8 #56: 断线/重连中且允许缓存时，先入本地发件箱，重连后由 flush_send_outbox 按序补发
    if (cache_when_offline && (!connected || sock == INVALID_SOCKET)) {
        lock_guard<mutex> lk(g_outbox_mu);
        if (g_send_outbox.size() >= G_OUTBOX_MAX) g_send_outbox.erase(g_send_outbox.begin());
        g_send_outbox.push_back(msg);
        return true;
    }
    lock_guard<mutex> lk(g_send_mu);
    int len = (int)msg.length();
    if (!send_all((char*)&len, 4)) return false;
    if (!send_all(msg.c_str(), len)) return false;
    return true;
}
static string recv_msg_s(SOCKET s) {
    int len = 0, received = 0;
    while (received < 4) { int r = recv(s, (char*)&len + received, 4 - received, 0); if (r <= 0) return ""; received += r; }
    if (len <= 0 || len > 64 * 1024 * 1024) return "";   // v8.9.5: 200MB -> 64MB，挡住内存炸弹
    string result; result.resize(len);
    int total = 0; while (total < len) { int br = recv(s, &result[total], len - total, 0); if (br <= 0) return ""; total += br; }
    return result;
}
// 兼容旧调用：仍然操作全局 sock
string recv_msg() { return recv_msg_s(sock); }
// ============ 账号注册用的独立连接（不走聊天通道） ============
#define WM_ACCT_RESULT (WM_USER + 120)
static bool tmp_send_all(SOCKET s, const char* d, int len) {
    int sent = 0;
    while (sent < len) { int r = send(s, d + sent, len - sent, 0); if (r <= 0) return false; sent += r; }
    return true;
}
static void tmp_send(SOCKET s, const string& m) {
    int len = (int)m.length();
    if (!tmp_send_all(s, (const char*)&len, 4)) return;
    tmp_send_all(s, m.c_str(), len);
}
static string tmp_recv(SOCKET s) {
    int len = 0, got = 0;
    while (got < 4) { int r = recv(s, (char*)&len + got, 4 - got, 0); if (r <= 0) return ""; got += r; }
    if (len <= 0 || len > 4 * 1024 * 1024) return "";
    string out; out.resize(len);
    int total = 0;
    while (total < len) { int br = recv(s, &out[total], len - total, 0); if (br <= 0) return ""; total += br; }
    return out;
}
void reg_thread_func(string ip, int port, string nick, string pwd) {
    SOCKET ts = socket(AF_INET, SOCK_STREAM, 0);
    string err;
    if (ts == INVALID_SOCKET) err = "无法创建网络连接。";
    else {
        struct sockaddr_in a; a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = inet_addr(ip.c_str());
        if (connect(ts, (struct sockaddr*)&a, sizeof(a)) != 0) err = "连不上服务器，检查地址和端口。";
        else {
            string w = tmp_recv(ts);
            if (w.find("[WELCOME]") != 0) err = "服务器应答异常。";
            else {
                tmp_send(ts, "[ACC_REG]" + nick + "|" + pwd);
                string r = tmp_recv(ts);
                if (r.find("[AUTH_OK]") == 0) {
                    closesocket(ts);
                    PostMessageA(g_hwnd, WM_ACCT_RESULT, 1, (LPARAM)new string("注册成功，现在点「连接」就能用这个昵称登录。"));
                    return;
                }
                if (r.find("[AUTH_FAIL]") == 0) err = "注册失败：" + r.substr(11);
                else err = "注册失败：服务器没有正常回应。";
            }
        }
        closesocket(ts);
    }
    PostMessageA(g_hwnd, WM_ACCT_RESULT, 0, (LPARAM)new string(err));
}
string read_file(const string& p) { ifstream f(p, ios::binary); if (!f) return ""; stringstream ss; ss << f.rdbuf(); return ss.str(); }
void flash_window() { if (!g_hwnd) return; FLASHWINFO fi = {sizeof(fi), g_hwnd, FLASHW_ALL | FLASHW_TIMERNOFG, 3, 0}; FlashWindowEx(&fi); }
// ============ 配置保存与记忆 ============
void load_config() {
    ifstream f(config_path);
    if (f) {
        string line;
        while (getline(f, line)) {
            size_t p = line.find('=');
            if (p != string::npos) {
                string k = line.substr(0, p), v = line.substr(p + 1);
                if (k == "win_x") win_x = atoi(v.c_str());
                else if (k == "win_y") win_y = atoi(v.c_str());
                else if (k == "win_w") win_w = atoi(v.c_str());
                else if (k == "win_h") win_h = atoi(v.c_str());
                else if (k == "theme") current_theme = atoi(v.c_str());
                else if (k == "themefollow") g_theme_follow = (atoi(v.c_str()) != 0);
                else if (k == "font") current_font_size = atoi(v.c_str());
                else if (k == "clip") g_clipboard_enabled = (atoi(v.c_str()) != 0);
                else if (k == "last_nick") g_last_nick = v;
                else if (k == "last_addr") g_last_addr = v;
                else if (k == "last_pwd") g_last_pwd = v;
                else if (k == "last_room") g_last_room = v;
                else if (k == "last_online") g_last_online = (atoi(v.c_str()) != 0);
                else if (k == "sound") g_notify_sound = (atoi(v.c_str()) != 0);
                else if (k == "autoscan") g_auto_scan = (atoi(v.c_str()) != 0);
                else if (k == "voice_rate") g_voice_rate = (atoi(v.c_str()) == 16000) ? 16000 : 8000;
            }
        }
    }
}
void save_config() {
    ofstream f(config_path);
    if (f) {
        RECT rc; GetWindowRect(g_hwnd, &rc);
        f << "theme=" << current_theme << "\nthemefollow=" << (g_theme_follow ? 1 : 0) << "\nfont=" << current_font_size << "\nclip=" << (g_clipboard_enabled ? 1 : 0) << "\nsound=" << (g_notify_sound ? 1 : 0) << "\nautoscan=" << (g_auto_scan ? 1 : 0) << "\nvoice_rate=" << g_voice_rate << "\n";
        f << "last_online=" << (g_last_online ? 1 : 0) << "\nlast_nick=" << g_last_nick << "\nlast_addr=" << g_last_addr << "\nlast_pwd=" << g_last_pwd << "\nlast_room=" << g_last_room << "\n";
        f << "win_x=" << (rc.left * 100 / g_scale100) << "\nwin_y=" << (rc.top * 100 / g_scale100) << "\nwin_w=" << ((rc.right - rc.left) * 100 / g_scale100) << "\nwin_h=" << ((rc.bottom - rc.top) * 100 / g_scale100) << "\n";
    }
}
// 记住这次用的服务器 / 昵称 / 密码 / 房间
void remember_session() {
    char nb[256] = {0}, ab[256] = {0}, pb[256] = {0};
    if (g_nick_edit) GetWindowTextA(g_nick_edit, nb, 256);
    if (g_ip_edit) GetWindowTextA(g_ip_edit, ab, 256);
    if (g_pwd_edit) GetWindowTextA(g_pwd_edit, pb, 256);
    if (nb[0]) g_last_nick = nb;
    if (ab[0]) g_last_addr = ab;
    g_last_pwd = pb;
    g_last_room = current_room;
    save_config();
}
// ============ 字体与绘制 ============
void create_fonts() {
    if (g_font) DeleteObject(g_font);
    if (g_title_font) DeleteObject(g_title_font);
    if (g_small_font) DeleteObject(g_small_font);
    if (g_tiny_font) DeleteObject(g_tiny_font);
    g_font = CreateFontA(SC(current_font_size), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    g_title_font = CreateFontA(SC(current_font_size), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    g_small_font = CreateFontA(SC(current_font_size) - SC(4), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    g_tiny_font = CreateFontA(SC(current_font_size) - SC(6), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
}
BOOL CALLBACK SetFontCallback(HWND hChild, LPARAM lp) {
    HFONT f = (hChild == g_status_label && g_small_font) ? g_small_font : g_font;
    SendMessageA(hChild, WM_SETFONT, (WPARAM)f, TRUE);
    return TRUE;
}
BOOL CALLBACK RepaintCallback(HWND hChild, LPARAM lp) { InvalidateRect(hChild, NULL, TRUE); UpdateWindow(hChild); return TRUE; }
void refresh_all_fonts() { create_fonts(); if (g_hwnd) EnumChildWindows(g_hwnd, SetFontCallback, 0); InvalidateRect(g_hwnd, NULL, TRUE); }
void draw_round_rect(HDC hdc, int x, int y, int w, int h, int r, COLORREF fill_color, COLORREF border_color, bool fill = true) {
    if (r > w / 2) r = w / 2; if (r > h / 2) r = h / 2;
    if (fill) { HRGN rgn = CreateRoundRectRgn(x, y, x + w + 1, y + h + 1, r * 2, r * 2); HBRUSH br = CreateSolidBrush(fill_color); FillRgn(hdc, rgn, br); DeleteObject(br); DeleteObject(rgn); }
    if (border_color != CLR_INVALID) {
        HPEN pen = CreatePen(PS_SOLID, 1, border_color); HPEN old_pen = (HPEN)SelectObject(hdc, pen);
        HBRUSH old_br = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH)); RoundRect(hdc, x, y, x + w, y + h, r * 2, r * 2);
        SelectObject(hdc, old_pen); SelectObject(hdc, old_br); DeleteObject(pen);
    }
}
// ============ v8.9.7 列表自绘细滚动条（去掉原生 WS_VSCROLL 后复用） ============
COLORREF scroll_thumb_color() {
    if (current_theme == 0) return RGB(76, 86, 102);
    if (current_theme == 2) return RGB(122, 106, 90);
    return RGB(198, 207, 220);
}
void draw_list_thumb(HWND h) {
    if (!h) return;
    int count = (int)SendMessageA(h, LB_GETCOUNT, 0, 0);
    if (count <= 0) return;
    RECT rc; GetClientRect(h, &rc);
    int ch = rc.bottom - rc.top;
    int itemH = (int)SendMessageA(h, LB_GETITEMHEIGHT, 0, 0);
    if (itemH <= 0) itemH = SC(24);
    int vis = ch / itemH;
    if (count <= vis || vis <= 0) return;
    int top = (int)SendMessageA(h, LB_GETTOPINDEX, 0, 0);
    int thumbH = max(SC(22), ch * vis / count);
    int range = count - vis;
    int thumbY = range > 0 ? (ch - thumbH) * top / range : 0;
    int tw = SC(4), tx = rc.right - tw - SC(2);
    HDC dc = GetDC(h);
    HBRUSH br = CreateSolidBrush(scroll_thumb_color());
    HPEN pen = (HPEN)GetStockObject(NULL_PEN);
    HBRUSH ob = (HBRUSH)SelectObject(dc, br);
    HPEN op = (HPEN)SelectObject(dc, pen);
    RoundRect(dc, tx, thumbY, tx + tw, thumbY + thumbH, tw, tw);
    SelectObject(dc, ob); SelectObject(dc, op);
    DeleteObject(br);
    ReleaseDC(h, dc);
}
void list_wheel_scroll(HWND h, WPARAM wp) {
    int delta = GET_WHEEL_DELTA_WPARAM(wp);
    int count = (int)SendMessageA(h, LB_GETCOUNT, 0, 0);
    RECT rc; GetClientRect(h, &rc);
    int itemH = (int)SendMessageA(h, LB_GETITEMHEIGHT, 0, 0);
    if (itemH <= 0) itemH = SC(24);
    int vis = rc.bottom / itemH;
    int top = (int)SendMessageA(h, LB_GETTOPINDEX, 0, 0);
    int step = max(1, vis / 4);
    top -= (delta > 0 ? step : -step);
    int mx = max(0, count - vis);
    top = max(0, min(top, mx));
    SendMessageA(h, LB_SETTOPINDEX, top, 0);
    InvalidateRect(h, NULL, FALSE);
}
// ============ v8.9.7 统一提示框 notice（替换系统 MessageBoxA） ============
enum { NOTICE_INFO = 0, NOTICE_WARN = 1, NOTICE_ERROR = 2, NOTICE_CONFIRM = 3 };
struct NoticeState {
    int w, h, kind, confirm;
    int result;
    int* out;
    string stitle, stext;
    const char* title;
    const char* text;
};
static COLORREF notice_kind_color(int kind) {
    if (kind == NOTICE_WARN) return RGB(232, 152, 32);
    if (kind == NOTICE_ERROR) return RGB(214, 64, 64);
    return RGB(45, 104, 235);   // info / confirm 主蓝
}
static LRESULT CALLBACK NoticeDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    NoticeState* st = (NoticeState*)GetWindowLongPtrA(h, GWLP_USERDATA);
    switch (m) {
    case WM_CREATE: {
        CREATESTRUCTA* cs = (CREATESTRUCTA*)lp;
        st = (NoticeState*)cs->lpCreateParams;
        SetWindowLongPtrA(h, GWLP_USERDATA, (LONG_PTR)st);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        if (!st) return 0;
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc); int W = rc.right, H = rc.bottom;
        COLORREF card = g_themes_full[current_theme].panel_bg;
        COLORREF fg = g_themes_full[current_theme].normal_fg;
        COLORREF bd = input_well_border();
        draw_round_rect(hdc, 0, 0, W, H, SC(16), card, bd, true);
        int th = SC(46);
        COLORREF kc = notice_kind_color(st->kind);
        draw_round_rect(hdc, 0, 0, W, th, SC(16), kc, CLR_INVALID, true);
        { HBRUSH hb = CreateSolidBrush(kc); RECT r2 = { 0, th - SC(16), W, th }; FillRect(hdc, &r2, hb); DeleteObject(hb); }
        HFONT oldf = (HFONT)SelectObject(hdc, g_title_font ? g_title_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT);
        RECT tr = { SC(22), 0, W - SC(22), th };
        DrawTextA(hdc, st->title ? st->title : "提示", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(hdc, oldf);
        HFONT bf = (HFONT)SelectObject(hdc, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(hdc, fg); SetBkMode(hdc, TRANSPARENT);
        RECT br = { SC(22), th + SC(14), W - SC(22), H - SC(64) };
        DrawTextA(hdc, st->text ? st->text : "", -1, &br, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
        SelectObject(hdc, bf);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp;
        if (!d || (d->CtlID != IDOK && d->CtlID != IDCANCEL)) return 0;
        bool pressed = (d->itemState & ODS_SELECTED) != 0;
        RECT r = d->rcItem; int bw = r.right - r.left, bh = r.bottom - r.top;
        bool primary = (d->CtlID == IDOK);
        COLORREF bg, bd, tx;
        if (primary) { bg = pressed ? RGB(29, 78, 216) : RGB(45, 104, 235); bd = bg; tx = RGB(255, 255, 255); }
        else { bg = pressed ? input_well_border() : input_well_color(); bd = input_well_border(); tx = g_themes_full[current_theme].normal_fg; }
        draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(10), bg, bd, true);
        HFONT of = (HFONT)SelectObject(d->hDC, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(d->hDC, tx); SetBkMode(d->hDC, TRANSPARENT);
        const char* lab = primary ? "确定" : "取消";
        DrawTextA(d->hDC, lab, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(d->hDC, of);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDOK || id == IDCANCEL) {
            if (st) {
                if (id == IDOK) st->result = st->confirm ? IDYES : IDOK;
                else st->result = IDNO;
            }
            DestroyWindow(h);
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_RETURN) { PostMessageA(h, WM_COMMAND, IDOK, 0); return 0; }
        if (wp == VK_ESCAPE) { PostMessageA(h, WM_COMMAND, IDCANCEL, 0); return 0; }
        return 0;
    case WM_CLOSE:
        if (st) st->result = st->confirm ? IDNO : IDOK;
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        if (st) { if (st->out) *st->out = st->result; delete st; }
        SetWindowLongPtrA(h, GWLP_USERDATA, 0);
        return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}
// ============ v8.9.7 P0-3 弹窗外壳统一 ============
// 统一规格：圆角 rgn SC(32)、标题条 SC(52)、标题 g_title_font、× (w-24-36,9,36,34)、
// 底部按钮右对齐、间距 SC(12)、主按钮 SC(220)、次按钮 SC(150)/SC(140)。
static inline int dlg_title_h()  { return SC(52); }
static inline int dlg_radius()   { return SC(32); }
static inline int dlg_margin()   { return SC(24); }
static inline int dlg_close_w()  { return SC(36); }
static inline int dlg_close_h()  { return SC(34); }
static inline int dlg_close_y()  { return SC(9); }
static inline int dlg_btn_h()    { return SC(44); }
static inline int dlg_btn_gap()  { return SC(12); }
static inline int dlg_main_w()   { return SC(220); }
static inline int dlg_sub1_w()   { return SC(150); }
static inline int dlg_sub2_w()   { return SC(140); }
// 统一标题条：主题色底 + 顶部圆角 + 底边补直角 + 左对齐标题（右侧给 × 留位）
void draw_dlg_titlebar(HDC hdc, int w, const char* title) {
    ThemeFull& t = g_themes_full[current_theme];
    draw_round_rect(hdc, 0, 0, w, dlg_title_h(), SC(16), t.titlebar, CLR_INVALID, true);
    { HBRUSH hb = CreateSolidBrush(t.titlebar); RECT r2 = { 0, SC(28), w, dlg_title_h() }; FillRect(hdc, &r2, hb); DeleteObject(hb); }
    HFONT old = (HFONT)SelectObject(hdc, g_title_font);
    SetTextColor(hdc, t.titlebar_fg); SetBkMode(hdc, TRANSPARENT);
    RECT tr = { dlg_margin() + SC(2), 0, w - dlg_margin() * 2 - dlg_close_w(), dlg_title_h() };
    DrawTextA(hdc, title, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, old);
}
// 统一 × 关闭按钮（owner-draw；点击由各窗 WM_COMMAND 处理，id 由调用方指定）
HWND create_dlg_close_btn(HWND parent, int w, int id) {
    return CreateWindowExA(0, "BUTTON", "×", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        w - dlg_margin() - dlg_close_w(), dlg_close_y(), dlg_close_w(), dlg_close_h(),
        parent, (HMENU)(INT_PTR)id, NULL, NULL);
}
// 统一窗口圆角 rgn
void apply_dlg_rgn(HWND h, int w, int hgt) {
    HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, hgt + 1, dlg_radius(), dlg_radius());
    SetWindowRgn(h, rgn, TRUE);
}
// 底部按钮区右对齐起始 x：widths 从左到右，右边缘距右边距 dlg_margin，按钮间距 dlg_btn_gap
int dlg_bottom_start_x(int w, const int* widths, int n) {
    int total = 0;
    for (int i = 0; i < n; i++) total += widths[i];
    total += dlg_btn_gap() * (n - 1);
    return w - dlg_margin() - total;
}
int notice(HWND owner, const char* title, const char* text, int kind) {
    static bool cls_registered = false;
    if (!cls_registered) {
        WNDCLASSA wc = {};
        wc.lpfnWndProc = NoticeDlgProc;
        wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = "LcNoticeV897";
        RegisterClassA(&wc);
        cls_registered = true;
    }
    if (!title) title = "提示";
    if (!text) text = "";
    bool confirm = (kind == NOTICE_CONFIRM);
    int W = confirm ? SC(460) : SC(440);
    int th = SC(46);
    int px = SC(22);
    int tw = W - px * 2;
    HDC mdc = GetDC(NULL);
    HFONT oldf = (HFONT)SelectObject(mdc, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
    RECT tr = { 0, 0, tw, 0 };
    DrawTextA(mdc, text, -1, &tr, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
    int textH = tr.bottom - tr.top;
    SelectObject(mdc, oldf);
    ReleaseDC(NULL, mdc);
    if (textH < SC(24)) textH = SC(24);
    int btnH = SC(38), btnArea = SC(64);
    int H = th + SC(14) + textH + SC(14) + btnArea;
    int sh = GetSystemMetrics(SM_CYSCREEN);
    if (H > sh - SC(60)) H = sh - SC(60);
    int sx, sy;
    if (owner && IsWindow(owner)) {
        RECT orc; GetWindowRect(owner, &orc);
        sx = orc.left + ((orc.right - orc.left) - W) / 2;
        sy = orc.top + ((orc.bottom - orc.top) - H) / 2;
    } else {
        sx = (GetSystemMetrics(SM_CXSCREEN) - W) / 2;
        sy = (sh - H) / 2;
    }
    if (sx < 0) sx = 0; if (sy < 0) sy = 0;
    int result = confirm ? IDNO : IDOK;
    NoticeState* st = new NoticeState();
    st->w = W; st->h = H; st->kind = kind; st->confirm = confirm ? 1 : 0;
    st->result = result; st->out = &result;
    st->stitle = title ? title : ""; st->stext = text ? text : "";
    st->title = st->stitle.c_str(); st->text = st->stext.c_str();
    HWND h = CreateWindowExA(WS_EX_TOOLWINDOW, "LcNoticeV897", title,
                             WS_POPUP | WS_CLIPCHILDREN, sx, sy, W, H,
                             owner, NULL, GetModuleHandleA(NULL), st);
    if (!h) { delete st; return result; }
    HRGN rgn = CreateRoundRectRgn(0, 0, W + 1, H + 1, SC(16), SC(16));
    SetWindowRgn(h, rgn, TRUE);
    int btnW = SC(118), gap = SC(12), right = SC(22);
    int btnY = H - SC(14) - btnH;
    int okX = W - right - btnW;
    CreateWindowExA(0, "BUTTON", "确定", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                    okX, btnY, btnW, btnH, h, (HMENU)(INT_PTR)IDOK, GetModuleHandleA(NULL), NULL);
    if (confirm) {
        int cancelX = okX - gap - btnW;
        CreateWindowExA(0, "BUTTON", "取消", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                        cancelX, btnY, btnW, btnH, h, (HMENU)(INT_PTR)IDCANCEL, GetModuleHandleA(NULL), NULL);
    }
    bool owner_disabled = false;
    if (owner && IsWindow(owner) && IsWindowEnabled(owner) &&
        GetWindowThreadProcessId(owner, NULL) == GetCurrentThreadId()) {
        EnableWindow(owner, FALSE);
        owner_disabled = true;
    }
    ShowWindow(h, SW_SHOW);
    UpdateWindow(h);
    MSG msg;
    while (IsWindow(h)) {
        BOOL r = GetMessageA(&msg, NULL, 0, 0);
        if (r <= 0) break;
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    if (owner_disabled && owner && IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    return result;
}

// ============ 狼人杀开局角色自选弹窗（房主点开始时弹出） ============
struct WolfRoleState {
    int nplayers;
    int* cfg;
    HWND chk[7];
    HWND err;
    int result;
};
static LRESULT CALLBACK WolfRoleDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    WolfRoleState* st = (WolfRoleState*)GetWindowLongPtrA(h, GWLP_USERDATA);
    switch (m) {
    case WM_CREATE: {
        CREATESTRUCTA* cs = (CREATESTRUCTA*)lp;
        st = (WolfRoleState*)cs->lpCreateParams;
        SetWindowLongPtrA(h, GWLP_USERDATA, (LONG_PTR)st);
        const char* names[7] = { "狼人（基础阵营，必选）", "狼王（出局可开枪）", "预言家（每晚查验一人）",
                                 "女巫（解药/毒药各一瓶）", "猎人（出局可开枪）", "守卫（每晚守护一人）", "白痴（被投翻牌免死）" };
        int W = SC(460), x = SC(24), y = SC(64), cw = W - SC(48), ch = SC(34);
        for (int i = 0; i < 7; i++) {
            DWORD style = WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX;
            if (i == 0) style |= WS_DISABLED;  // 狼人固定
            st->chk[i] = CreateWindowExA(0, "BUTTON", names[i], style, x, y + i * ch, cw, ch,
                                         h, (HMENU)(INT_PTR)(3400 + i), GetModuleHandleA(NULL), NULL);
            if (i == 0) SendMessageA(st->chk[i], BM_SETCHECK, BST_CHECKED, 0);
            else SendMessageA(st->chk[i], BM_SETCHECK, st->cfg[i] ? BST_CHECKED : BST_UNCHECKED, 0);
        }
        st->err = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                  x, y + 7 * ch + SC(2), cw, SC(20), h, (HMENU)3410, GetModuleHandleA(NULL), NULL);
        int btnW = SC(118), btnH = SC(38), gap = SC(12), right = SC(22);
        int btnY = SC(430) - SC(14) - btnH;
        CreateWindowExA(0, "BUTTON", "确定开局", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                        W - right - btnW, btnY, btnW, btnH, h, (HMENU)(INT_PTR)IDOK, GetModuleHandleA(NULL), NULL);
        CreateWindowExA(0, "BUTTON", "取消", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                        W - right - btnW - gap - btnW, btnY, btnW, btnH, h, (HMENU)(INT_PTR)IDCANCEL, GetModuleHandleA(NULL), NULL);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        SetBkMode(hdc, TRANSPARENT);
        if (m == WM_CTLCOLORSTATIC && GetDlgCtrlID((HWND)lp) == 3410) SetTextColor(hdc, RGB(232, 96, 96));
        else SetTextColor(hdc, g_themes_full[current_theme].normal_fg);
        static HBRUSH s_bg = NULL;
        if (!s_bg) s_bg = CreateSolidBrush(g_themes_full[current_theme].panel_bg);
        return (LRESULT)s_bg;
    }
    case WM_PAINT: {
        if (!st) return 0;
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc); int W = rc.right, H = rc.bottom;
        COLORREF card = g_themes_full[current_theme].panel_bg;
        draw_round_rect(hdc, 0, 0, W, H, SC(16), card, input_well_border(), true);
        int th = SC(46);
        draw_round_rect(hdc, 0, 0, W, th, SC(16), RGB(45, 104, 235), CLR_INVALID, true);
        { HBRUSH hb = CreateSolidBrush(RGB(45, 104, 235)); RECT r2 = { 0, th - SC(16), W, th }; FillRect(hdc, &r2, hb); DeleteObject(hb); }
        HFONT of = (HFONT)SelectObject(hdc, g_title_font ? g_title_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT);
        RECT tr = { SC(22), 0, W - SC(22), th };
        DrawTextA(hdc, "选择本局角色（不设平民）", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of);
        HFONT bf = (HFONT)SelectObject(hdc, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(hdc, g_themes_full[current_theme].status_fg);
        RECT hr = { SC(24), th + SC(8), W - SC(48), SC(20) };
        DrawTextA(hdc, "勾选要启用的神职；剩余玩家全部作为狼人，神职不能多于人数-1。", -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, bf);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp;
        if (!d || (d->CtlID != IDOK && d->CtlID != IDCANCEL)) return 0;
        bool pressed = (d->itemState & ODS_SELECTED) != 0;
        RECT r = d->rcItem; int bw = r.right - r.left, bh = r.bottom - r.top;
        bool primary = (d->CtlID == IDOK);
        COLORREF bg, bd, tx;
        if (primary) { bg = pressed ? RGB(29, 78, 216) : RGB(45, 104, 235); bd = bg; tx = RGB(255, 255, 255); }
        else { bg = pressed ? input_well_border() : input_well_color(); bd = input_well_border(); tx = g_themes_full[current_theme].normal_fg; }
        draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(10), bg, bd, true);
        HFONT of = (HFONT)SelectObject(d->hDC, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(d->hDC, tx); SetBkMode(d->hDC, TRANSPARENT);
        const char* lab = primary ? "确定开局" : "取消";
        DrawTextA(d->hDC, lab, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(d->hDC, of);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDOK) {
            int v[7] = { 0 };
            for (int i = 0; i < 7; i++) v[i] = (SendMessageA(st->chk[i], BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
            int gods = v[2] + v[3] + v[4] + v[5] + v[6];
            if (gods >= st->nplayers) {
                SetWindowTextA(st->err, "神职数量不能达到或超过人数，至少留 1 个狼人。");
                return 0;
            }
            for (int i = 0; i < 7; i++) st->cfg[i] = v[i];
            st->result = IDOK;
            DestroyWindow(h);
        } else if (id == IDCANCEL) {
            st->result = IDCANCEL;
            DestroyWindow(h);
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { DestroyWindow(h); return 0; }
        return 0;
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        SetWindowLongPtrA(h, GWLP_USERDATA, 0);
        return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}
// 模态弹出角色选择；返回 IDOK/IDCANCEL，cfg 为 7 个 0/1（狼,狼王,预,女,猎,守,白）
static int wolf_role_dialog(HWND owner, int nplayers, int cfg[7]) {
    static bool cls = false;
    if (!cls) {
        WNDCLASSA wc = {};
        wc.lpfnWndProc = WolfRoleDlgProc; wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = NULL;
        wc.lpszClassName = "LcWolfRoleV900";
        RegisterClassA(&wc); cls = true;
    }
    int W = SC(460), H = SC(430);
    int sx, sy;
    if (owner && IsWindow(owner)) {
        RECT orc; GetWindowRect(owner, &orc);
        sx = orc.left + ((orc.right - orc.left) - W) / 2;
        sy = orc.top + ((orc.bottom - orc.top) - H) / 2;
    } else { sx = (GetSystemMetrics(SM_CXSCREEN) - W) / 2; sy = (GetSystemMetrics(SM_CYSCREEN) - H) / 2; }
    if (sx < 0) sx = 0; if (sy < 0) sy = 0;
    WolfRoleState* st = new WolfRoleState();
    st->nplayers = nplayers; st->cfg = cfg; st->result = IDCANCEL;
    HWND h = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, "LcWolfRoleV900", "选择狼人杀角色",
                             WS_POPUP | WS_CLIPCHILDREN, sx, sy, W, H, owner, NULL, GetModuleHandleA(NULL), st);
    if (!h) { delete st; return IDCANCEL; }
    HRGN rgn = CreateRoundRectRgn(0, 0, W + 1, H + 1, SC(16), SC(16));
    SetWindowRgn(h, rgn, TRUE);
    bool od = false;
    if (owner && IsWindowEnabled(owner) && GetWindowThreadProcessId(owner, NULL) == GetCurrentThreadId()) {
        EnableWindow(owner, FALSE); od = true;
    }
    ShowWindow(h, SW_SHOW); UpdateWindow(h);
    int result = IDCANCEL;
    MSG msg;
    while (IsWindow(h)) {
        BOOL r = GetMessageA(&msg, NULL, 0, 0);
        if (r <= 0) break;
        TranslateMessage(&msg); DispatchMessageA(&msg);
    }
    if (st) { result = st->result; delete st; }
    if (od && owner && IsWindow(owner)) { EnableWindow(owner, TRUE); SetForegroundWindow(owner); }
    return result;
}
// ============ 自动更新与下载重启 ============
struct UpdateInfo { bool has_update; string version, url, changelog; };
string json_get_str(const string& json, const string& key, size_t start = 0) {
    string needle = "\"" + key + "\"";
    size_t p = json.find(needle, start);
    if (p == string::npos) return "";
    p += needle.length();
    while (p < json.length() && (json[p] == ' ' || json[p] == '\t' || json[p] == ':')) p++;
    if (p >= json.length() || json[p] != '"') return "";
    p++;
    string result;
    while (p < json.length()) {
        char c = json[p];
        if (c == '\\') {
            p++; if (p >= json.length()) break; char e = json[p];
            switch (e) { case 'n': result += '\n'; break; case 'r': result += '\r'; break; case 't': result += '\t'; break; case '"': result += '"'; break; case '\\': result += '\\'; break; case '/': result += '/'; break; default: result += e; }
        } else if (c == '"') break; else result += c;
        p++;
    }
    return result;
}
int compare_version(const string& a, const string& b) {
    vector<int> va, vb; stringstream sa(a), sb(b); string t;
    while (getline(sa, t, '.')) va.push_back(atoi(t.c_str()));
    while (getline(sb, t, '.')) vb.push_back(atoi(t.c_str()));
    while (va.size() < vb.size()) va.push_back(0);
    while (vb.size() < va.size()) vb.push_back(0);
    for (size_t i = 0; i < va.size(); i++) { if (va[i] > vb[i]) return 1; if (va[i] < vb[i]) return -1; }
    return 0;
}
string utf8_to_gbk(const string& utf8) {
    if (utf8.empty()) return "";
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, NULL, 0);
    if (wlen <= 0) return utf8;
    wchar_t* wbuf = new wchar_t[wlen];
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, wbuf, wlen);
    int alen = WideCharToMultiByte(CP_ACP, 0, wbuf, -1, NULL, 0, NULL, NULL);
    if (alen <= 0) { delete[] wbuf; return utf8; }
    char* abuf = new char[alen];
    WideCharToMultiByte(CP_ACP, 0, wbuf, -1, abuf, alen, NULL, NULL);
    string result(abuf); delete[] wbuf; delete[] abuf; return result;
}
string http_get_cli(const string& host, const string& path) {
    string result;
    if (!_WinHttpOpen) return "";
    wstring whost(host.begin(), host.end());
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, NULL, 0);
    wchar_t* wpath_buf = new wchar_t[wlen];
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath_buf, wlen);
    wstring wpath(wpath_buf); delete[] wpath_buf;
    HINTERNET hSession = _WinHttpOpen(L"chat-client/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    DWORD dwProtocols = 0x00000800 | 0x00000200 | 0x00000080;
    _WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &dwProtocols, sizeof(dwProtocols));
    DWORD dwRedirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS; _WinHttpSetOption(hSession, WINHTTP_OPTION_REDIRECT_POLICY, &dwRedirect, sizeof(dwRedirect));
    _WinHttpSetTimeouts(hSession, 10000, 10000, 30000, 30000);
    HINTERNET hConnect = _WinHttpConnect(hSession, whost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET hRequest = _WinHttpOpenRequest(hConnect, L"GET", wpath.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    DWORD dwSecFlags = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
    _WinHttpSetOption(hRequest, WINHTTP_OPTION_SECURITY_FLAGS, &dwSecFlags, sizeof(dwSecFlags));
    _WinHttpAddRequestHeaders(hRequest, L"User-Agent: Mozilla/5.0\r\nAccept: */*\r\n", -1, WINHTTP_ADDREQ_FLAG_ADD);
    if (_WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        if (_WinHttpReceiveResponse(hRequest, NULL)) {
            DWORD dwSize = 0;
            do {
                dwSize = 0; _WinHttpQueryDataAvailable(hRequest, &dwSize);
                if (dwSize == 0) break;
                char* buf = new char[dwSize + 1]; DWORD dwRead = 0;
                if (_WinHttpReadData(hRequest, buf, dwSize, &dwRead)) { buf[dwRead] = 0; result.append(buf, dwRead); }
                delete[] buf;
            } while (dwSize > 0);
        }
    }
    _WinHttpCloseHandle(hRequest); _WinHttpCloseHandle(hConnect); _WinHttpCloseHandle(hSession);
    return result;
}
UpdateInfo check_update_gitee() {
    UpdateInfo info = {false, "", "", ""};
    string host = "gitee.com", path = "/api/v5/repos/" + string(GITEE_OWNER) + "/" + string(GITEE_REPO) + "/releases/latest";
    string resp = http_get_cli(host, path);
    if (resp.empty()) return info;
    string tag = json_get_str(resp, "tag_name");
    if (tag.empty()) return info;
    string remote_ver = tag;
    if (!remote_ver.empty() && (remote_ver[0] == 'v' || remote_ver[0] == 'V')) remote_ver = remote_ver.substr(1);
    if (compare_version(remote_ver, MY_VERSION) > 0) {
        info.has_update = true; info.version = remote_ver;
        info.changelog = utf8_to_gbk(json_get_str(resp, "body"));
        // 精确匹配包含 client 的下载链接
        size_t pos = 0;
        while ((pos = resp.find("\"browser_download_url\"", pos)) != string::npos) {
            size_t us = resp.find("\"", pos + 22); size_t ue = resp.find("\"", us + 1);
            string url = resp.substr(us + 1, ue - us - 1);
            size_t np = resp.find("\"name\"", ue);
            if (np != string::npos) {
                size_t ns = resp.find("\"", np + 6); size_t ne = resp.find("\"", ns + 1);
                string name = resp.substr(ns + 1, ne - ns - 1);
                if (name.find("client") != string::npos) { info.url = url; break; }
            }
            pos = ue;
        }
    }
    return info;
}
void download_and_restart(const string& url, const string& ver) {
    if (!_WinHttpOpen) return;
    SetWindowTextA(g_status_label, "  正在下载新版本，请稍候...");
    string path = url;
    if (path.find("https://") == 0) path = path.substr(8);
    else if (path.find("http://") == 0) path = path.substr(7);
    size_t ps = path.find("/");
    string host = path.substr(0, ps); path = path.substr(ps);
    wstring whost(host.begin(), host.end());
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, NULL, 0);
    wchar_t* wpath_buf = new wchar_t[wlen];
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath_buf, wlen);
    wstring wpath(wpath_buf); delete[] wpath_buf;
    char tempPath[MAX_PATH]; GetTempPathA(MAX_PATH, tempPath);
    string new_exe = string(tempPath) + "client_new.exe";
    ofstream of(new_exe, ios::binary);
    bool success = false;
    DWORD total_size = 0;
    // 尝试最多 3 次下载
    for (int retry = 0; retry < 3 && !success; retry++) {
        HINTERNET hSession = _WinHttpOpen(L"chat-client/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        DWORD dwProtocols = 0x00000800 | 0x00000200 | 0x00000080; _WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &dwProtocols, sizeof(dwProtocols));
        DWORD dwRedirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS; _WinHttpSetOption(hSession, WINHTTP_OPTION_REDIRECT_POLICY, &dwRedirect, sizeof(dwRedirect));
        _WinHttpSetTimeouts(hSession, 30000, 30000, 60000, 60000);
        HINTERNET hConnect = _WinHttpConnect(hSession, whost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
        HINTERNET hRequest = _WinHttpOpenRequest(hConnect, L"GET", wpath.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        DWORD dwSecFlags = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
        _WinHttpSetOption(hRequest, WINHTTP_OPTION_SECURITY_FLAGS, &dwSecFlags, sizeof(dwSecFlags));
        if (_WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && _WinHttpReceiveResponse(hRequest, NULL)) {
            DWORD dwSize = 0;
            do {
                dwSize = 0; _WinHttpQueryDataAvailable(hRequest, &dwSize);
                if (dwSize == 0) break;
                char* buf = new char[dwSize + 1]; DWORD dwRead = 0;
                if (_WinHttpReadData(hRequest, buf, dwSize, &dwRead)) {
                    of.write(buf, dwRead);
                    total_size += dwRead;
                }
                delete[] buf;
            } while (dwSize > 0);
            success = true; // 成功读完
        }
        _WinHttpCloseHandle(hRequest); _WinHttpCloseHandle(hConnect); _WinHttpCloseHandle(hSession);
    }
    of.close();
    // 完整性校验：必须是 PE 文件、体积合理、且确实是客户端，避免被错误资产覆盖
    bool ok_binary = false;
    if (success && total_size >= 1024 * 1024) {
        ifstream chk(new_exe, ios::binary);
        if (chk) {
            string all; all.resize((size_t)total_size);
            chk.read(&all[0], (streamsize)total_size);
            chk.close();
            ok_binary = (all.size() > 1 && all[0] == 'M' && all[1] == 'Z');
            if (ok_binary && all.find("局域网聊天客户端") == string::npos) ok_binary = false;
        }
    }
    if (!ok_binary) {
        SetWindowTextA(g_status_label, "  更新包校验失败");
        notice(g_hwnd, "错误", "下载到的更新包校验失败（不是有效的客户端程序），已中止更新。", NOTICE_ERROR);
        DeleteFileA(new_exe.c_str());
        return;
    }
    if (!success || total_size < 1024) {
        SetWindowTextA(g_status_label, "  下载失败");
        notice(g_hwnd, "错误", "下载新版本失败，请检查网络或稍后再试。", NOTICE_ERROR);
        return;
    }
    // 目标文件：与当前程序同目录、带版本号（如 client_v8.9.1.exe）
    char current_exe[MAX_PATH]; GetModuleFileNameA(NULL, current_exe, MAX_PATH);
    string cur_exe = current_exe;
    string cur_dir = cur_exe; size_t cps = cur_dir.find_last_of("\\/");
    if (cps != string::npos) cur_dir = cur_dir.substr(0, cps + 1); else cur_dir = "";
    string old_base = (cps != string::npos) ? cur_exe.substr(cps + 1) : cur_exe;
    string target_exe = cur_dir + "client_v" + ver + ".exe";
    bool same_name = (target_exe == cur_exe);
    bool placed = false;
    if (!same_name) {
        DeleteFileA(target_exe.c_str());
        placed = (CopyFileA(new_exe.c_str(), target_exe.c_str(), FALSE) != 0);
        if (placed) {
            WIN32_FILE_ATTRIBUTE_DATA fa; ZeroMemory(&fa, sizeof(fa));
            if (GetFileAttributesExA(target_exe.c_str(), GetFileExInfoStandard, &fa)) placed = (fa.nFileSizeLow > 1024 * 1024);
            else placed = false;
        }
    }
    if (!placed) {
        string em = "新版本文件写入失败：\n" + target_exe + "\n\n请手动到发布页下载。";
        notice(g_hwnd, "错误", em.c_str(), NOTICE_ERROR);
        DeleteFileA(new_exe.c_str());
        return;
    }
    // v8.9.9：版本化新文件已就位（与当前 exe 不同名，无需覆盖运行中的旧程序）。
    // 选「是」立即启动新版本并退出当前客户端；选「否」打开文件夹手动双击兜底（不写自杀 bat，避免杀软误报）。
    remember_session(); g_last_online = true; save_config();
    string ask = "新版本已下载并通过校验：\n" + target_exe + "\n\n点「是」立即启动新版本并关闭当前客户端（昵称 / 服务器已记住）；\n点「否」则打开所在文件夹，稍后手动双击新版本。";
    if (notice(g_hwnd, "更新完成", ask.c_str(), NOTICE_CONFIRM) == IDYES) {
        ShellExecuteA(NULL, "open", target_exe.c_str(), NULL, NULL, SW_SHOWNORMAL);
        ExitProcess(0);
    }
    {
        string folder = target_exe; size_t fp = folder.find_last_of("\\/");
        if (fp != string::npos) folder = folder.substr(0, fp);
        ShellExecuteA(NULL, "open", folder.c_str(), NULL, NULL, SW_SHOWNORMAL);
    }
}
UpdateInfo check_update_github() {
    UpdateInfo info = {false, "", "", ""};
    string resp = http_get_cli("api.github.com", "/repos/" + string(GITEE_OWNER) + "/" + string(GITEE_REPO) + "/releases/latest");
    if (resp.empty()) return info;
    string tag = json_get_str(resp, "tag_name");
    if (tag.empty()) return info;
    string remote_ver = tag;
    if (!remote_ver.empty() && (remote_ver[0] == 'v' || remote_ver[0] == 'V')) remote_ver = remote_ver.substr(1);
    if (compare_version(remote_ver, MY_VERSION) <= 0) return info;
    info.has_update = true; info.version = remote_ver;
    info.changelog = utf8_to_gbk(json_get_str(resp, "body"));
    size_t pos = 0;
    while ((pos = resp.find("\"name\"", pos)) != string::npos) {
        size_t ns = resp.find("\"", pos + 6); if (ns == string::npos) break;
        size_t ne = resp.find("\"", ns + 1); if (ne == string::npos) break;
        string name = resp.substr(ns + 1, ne - ns - 1);
        size_t up = resp.find("\"browser_download_url\"", ne);
        if (up != string::npos) {
            size_t us = resp.find("\"", up + 22); size_t ue = resp.find("\"", us + 1);
            if (us != string::npos && ue != string::npos && name.find("client") != string::npos) { info.url = resp.substr(us + 1, ue - us - 1); break; }
        }
        pos = ne;
    }
    return info;
}
void check_update_async() {
    thread([]() {
        Sleep(2000);
        UpdateInfo info = check_update_gitee();
        if (!info.has_update) { UpdateInfo gh = check_update_github(); if (gh.has_update) info = gh; }
        if (info.has_update) {
            UpdateInfo* p = new UpdateInfo(info);
            PostMessageA(g_hwnd, WM_UPDATE_FOUND, 0, (LPARAM)p);
        }
    }).detach();
}
// ============ 局域网 UDP 扫描 ============
// ============ 局域网 UDP 扫描（v8.9.4：服务器名 + 是否上锁） ============
struct ScanServer { string ip; int port; string name; bool locked; };
static vector<ScanServer> g_scan_servers;
static mutex g_scan_mutex;
static vector<ScanServer> g_scan_view;   // 打开结果窗那一刻的快照，重扫不会把选择挪到另一台
static HWND g_scan_dlg = NULL, g_scan_list = NULL, g_scan_tip = NULL, g_scan_empty = NULL;
static HBRUSH g_scan_white = NULL;
static bool g_scan_busy = false;
#define WM_SCAN_DONE (WM_USER + 131)
#define SCAN_ROW_H 54
static void fill_addr_edit(const string& a) { if (g_ip_edit) SetWindowTextA(g_ip_edit, a.c_str()); }
void scan_lan_servers(bool show_dialog = false);
// 把一个扫描结果拆成 名称 / 地址 / 是否上锁
static void scan_split(const string& line, string& name, string& addr, bool& locked) {
    name = line; addr = ""; locked = false;
    size_t p1 = line.find('|');
    if (p1 == string::npos) return;
    name = line.substr(0, p1);
    size_t p2 = line.find('|', p1 + 1);
    if (p2 == string::npos) { addr = line.substr(p1 + 1); return; }
    addr = line.substr(p1 + 1, p2 - p1 - 1);
    locked = (line.substr(p2 + 1) == "1");
}
static void scan_refresh_list(int found) {
    if (!g_scan_list) return;
    { lock_guard<mutex> lk(g_scan_mutex); g_scan_view = g_scan_servers; }
    SendMessageA(g_scan_list, LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < g_scan_view.size(); i++) {
        ScanServer& s = g_scan_view[i];
        string t = s.name + "|" + s.ip + ":" + to_string(s.port) + "|" + (s.locked ? "1" : "0");
        SendMessageA(g_scan_list, LB_ADDSTRING, 0, (LPARAM)t.c_str());
    }
    if (!g_scan_view.empty()) SendMessageA(g_scan_list, LB_SETCURSEL, 0, 0);
    InvalidateRect(g_scan_list, NULL, TRUE);
    if (g_scan_tip) {
        string tip;
        if (g_scan_busy) tip = "正在扫描局域网…";
        else if (g_scan_view.empty()) tip = "没找到服务器，检查是否同一网段后点「重新扫描」";
        else tip = "找到 " + to_string(g_scan_view.size()) + " 台服务器，双击直接连接";
        SetWindowTextA(g_scan_tip, tip.c_str());
    }
    if (g_scan_empty) {
        if (g_scan_view.empty()) {
            SetWindowTextA(g_scan_empty, g_scan_busy ? "正在局域网里找服务器…" : "没有发现服务器，点「重新扫描」再试一次");
            ShowWindow(g_scan_empty, SW_SHOW);
            SetWindowPos(g_scan_empty, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        } else ShowWindow(g_scan_empty, SW_HIDE);
    }
}
static void scan_pick_selected(HWND h) {
    if (!g_scan_list) return;
    int sel = (int)SendMessageA(g_scan_list, LB_GETCURSEL, 0, 0);
    if (sel == LB_ERR || sel < 0 || sel >= (int)g_scan_view.size()) { SetWindowTextA(g_scan_tip, "先选中一台服务器"); return; }
    ScanServer s = g_scan_view[sel];
    fill_addr_edit(s.ip + ":" + to_string(s.port));
    string st = "  已选择 " + s.name + (s.locked ? "（有密码，连接前填密码）" : "（无密码，直接连接）");
    SetWindowTextA(g_status_label, st.c_str());
    DestroyWindow(h);
}
int g_scan_hover = -1;
static void draw_scan_item(DRAWITEMSTRUCT* d) {
    if (!d || d->itemID == (UINT)-1) return;
    char buf[512] = {0};
    SendMessageA(d->hwndItem, LB_GETTEXT, (WPARAM)d->itemID, (LPARAM)buf);
    string name, addr; bool locked = false;
    scan_split(string(buf), name, addr, locked);
    RECT r = d->rcItem;
    ThemeFull& st = g_themes_full[current_theme];
    bool sel = (d->itemState & ODS_SELECTED) != 0;
    bool hov = (!sel && (int)d->itemID == g_scan_hover);
    COLORREF selBg = (current_theme == 0) ? RGB(40, 70, 120) : RGB(228, 239, 255);
    COLORREF hovBg = (current_theme == 0) ? RGB(34, 46, 66) : RGB(240, 245, 251);
    COLORREF bgc = sel ? selBg : (hov ? hovBg : st.edit_bg);
    HBRUSH bg = CreateSolidBrush(bgc);
    FillRect(d->hDC, &r, bg); DeleteObject(bg);
    HPEN pen = CreatePen(PS_SOLID, 1, current_theme == 0 ? RGB(48, 56, 70) : RGB(238, 242, 247));
    HPEN op = (HPEN)SelectObject(d->hDC, pen);
    MoveToEx(d->hDC, r.left + SC(12), r.bottom - 1, NULL);
    LineTo(d->hDC, r.right - SC(12), r.bottom - 1);
    SelectObject(d->hDC, op); DeleteObject(pen);
    HFONT of = (HFONT)SelectObject(d->hDC, g_font);
    SetBkMode(d->hDC, TRANSPARENT);
    RECT nr = { r.left + SC(14), r.top + SC(6), r.right - SC(104), r.top + SC(28) };
    SetTextColor(d->hDC, st.normal_fg);
    DrawTextA(d->hDC, name.c_str(), -1, &nr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(d->hDC, g_small_font);
    SetTextColor(d->hDC, st.status_fg);
    RECT ar = { r.left + SC(14), r.top + SC(27), r.right - SC(104), r.top + SC(46) };
    DrawTextA(d->hDC, addr.c_str(), -1, &ar, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    int lw = SC(72), lh = SC(24);
    int lx = r.right - lw - SC(14), ly = r.top + (r.bottom - r.top - lh) / 2;
    draw_round_rect(d->hDC, lx, ly, lw, lh, SC(12), locked ? RGB(255, 243, 224) : RGB(230, 248, 240), CLR_INVALID, true);
    SetTextColor(d->hDC, locked ? RGB(200, 122, 20) : RGB(20, 138, 90));
    RECT lr = { lx, ly, lx + lw, ly + lh };
    DrawTextA(d->hDC, locked ? "有密码" : "无密码", -1, &lr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(d->hDC, of);
}
static WNDPROC g_scan_list_oldproc = NULL;
static LRESULT CALLBACK ScanListProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEWHEEL) { list_wheel_scroll(hwnd, wp); return 0; }
    if (msg == WM_MOUSEMOVE) {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        DWORD_PTR hit = SendMessageA(hwnd, LB_ITEMFROMPOINT, 0, MAKELPARAM(LOWORD(lp), HIWORD(lp)));
        int idx = LOWORD(hit);
        int cnt = (int)SendMessageA(hwnd, LB_GETCOUNT, 0, 0);
        int nh = (HIWORD(hit) == 0 && idx >= 0 && idx < cnt) ? idx : -1;
        if (nh != g_scan_hover) { g_scan_hover = nh; InvalidateRect(hwnd, NULL, FALSE); }
    } else if (msg == WM_MOUSELEAVE) {
        if (g_scan_hover != -1) { g_scan_hover = -1; InvalidateRect(hwnd, NULL, FALSE); }
    }
    LRESULT r = CallWindowProcA(g_scan_list_oldproc, hwnd, msg, wp, lp);
    if (msg == WM_PAINT) {
        int cnt = (int)SendMessageA(hwnd, LB_GETCOUNT, 0, 0);
        if (cnt > 0) draw_list_thumb(hwnd);
    }
    return r;
}
static LRESULT CALLBACK ScanDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        g_scan_tip = CreateWindowExA(0, "STATIC", "正在扫描局域网…", WS_CHILD | WS_VISIBLE, SC(26), SC(62), SC(560), SC(20), h, (HMENU)3305, NULL, NULL);
        SendMessageA(g_scan_tip, WM_SETFONT, (WPARAM)g_small_font, TRUE);
        g_scan_list = CreateWindowExA(0, "LISTBOX", "", WS_CHILD | WS_VISIBLE | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
                                      SC(26), SC(92), SC(568), SC(298), h, (HMENU)3301, NULL, NULL);
        SendMessageA(g_scan_list, LB_SETITEMHEIGHT, 0, SC(SCAN_ROW_H));
        g_scan_list_oldproc = (WNDPROC)SetWindowLongPtrA(g_scan_list, GWLP_WNDPROC, (LONG_PTR)ScanListProc);
        { HRGN srgn = CreateRoundRectRgn(0, 0, SC(568) + 1, SC(298) + 1, SC(8), SC(8)); SetWindowRgn(g_scan_list, srgn, TRUE); }
        // 空态提示：做成盖在列表上的静态控件，父窗口自己画会被列表盖掉
        g_scan_empty = CreateWindowExA(0, "STATIC", "", WS_CHILD | SS_CENTER | SS_CENTERIMAGE, SC(26), SC(92), SC(568), SC(298), h, (HMENU)3307, NULL, NULL);
        SendMessageA(g_scan_empty, WM_SETFONT, (WPARAM)g_small_font, TRUE);
        CreateWindowExA(0, "BUTTON", "连接选中", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(62), SC(406), SC(220), SC(44), h, (HMENU)3302, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "重新扫描", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(294), SC(406), SC(150), SC(44), h, (HMENU)3303, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "关闭", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(456), SC(406), SC(140), SC(44), h, (HMENU)3304, NULL, NULL);
        create_dlg_close_btn(h, SC(620), 3306);
        apply_dlg_rgn(h, SC(620), SC(500));
        scan_refresh_list(0);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc); int w = rc.right;
        ThemeFull& st = g_themes_full[current_theme];
        draw_round_rect(hdc, 0, 0, w, SC(500), SC(16), st.panel_bg, st.titlebar, true);
        // 标题条：v8.9.7 P0-3 统一外壳
        draw_dlg_titlebar(hdc, w, "局域网服务器");
        // 列表容器：圆角描边，把原生 LISTBOX 的直角边收进卡片里
        draw_round_rect(hdc, SC(24), SC(90), SC(572), SC(302), SC(10), st.edit_bg, st.titlebar, true);
        EndPaint(h, &ps); return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp; ThemeFull& st = g_themes_full[current_theme];
        SetTextColor(dc, st.status_fg); SetBkColor(dc, st.edit_bg);
        return (LRESULT)g_edit_bg;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp; if (!d) return 0;
        if (d->CtlID == 3301) { draw_scan_item(d); return 0; }
        RECT r = d->rcItem; int bw = r.right - r.left, bh = r.bottom - r.top;
        if (bw <= 0 || bh <= 0) return 0;
        bool pressed = (d->itemState & ODS_SELECTED) != 0;
        if (d->CtlID == 3306) {
            HBRUSH hb = CreateSolidBrush(RGB(45, 104, 235)); FillRect(d->hDC, &r, hb); DeleteObject(hb);
            draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(8), pressed ? RGB(29, 78, 216) : RGB(74, 128, 246), CLR_INVALID, true);
            HFONT old = (HFONT)SelectObject(d->hDC, g_title_font);
            SetTextColor(d->hDC, RGB(255, 255, 255)); SetBkMode(d->hDC, TRANSPARENT);
            DrawTextA(d->hDC, "×", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(d->hDC, old);
            return 0;
        }
        bool primary = (d->CtlID == 3302);
        COLORREF bg, bd, tx; theme_flat_button_colors(primary, pressed, bg, bd, tx);
        fill_owner_button_base(d->hDC, r);
        draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(10), bg, bd, true);
        HFONT old2 = (HFONT)SelectObject(d->hDC, g_font);
        SetTextColor(d->hDC, tx); SetBkMode(d->hDC, TRANSPARENT);
        const char* label = (d->CtlID == 3302) ? "连接选中" : ((d->CtlID == 3303) ? "重新扫描" : "关闭");
        DrawTextA(d->hDC, label, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(d->hDC, old2);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 3301 && HIWORD(wp) == LBN_DBLCLK) { scan_pick_selected(h); return 0; }
        if (id == 3302) { scan_pick_selected(h); return 0; }
        if (id == 3303) { scan_lan_servers(true); return 0; }
        if (id == 3304 || id == 3306) { DestroyWindow(h); return 0; }
        return 0;
    }
    case WM_LBUTTONDOWN: { POINT pt = { LOWORD(lp), HIWORD(lp) }; if (pt.y < SC(52)) { ReleaseCapture(); SendMessageA(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); } return 0; }
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: g_scan_dlg = NULL; g_scan_list = NULL; g_scan_tip = NULL; g_scan_empty = NULL; return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}
static void open_scan_result_dialog(HWND owner) {
    if (g_scan_dlg && IsWindow(g_scan_dlg)) { SetForegroundWindow(g_scan_dlg); return; }
    WNDCLASSA wc = {}; wc.lpfnWndProc = ScanDlgProc; wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpszClassName = "ScanDlgV895"; RegisterClassA(&wc);
    RECT rc; GetWindowRect(owner, &rc);
    int dw = SC(620), dh = SC(500);
    int dx = rc.left + ((rc.right - rc.left) - dw) / 2, dy = rc.top + ((rc.bottom - rc.top) - dh) / 2;
    g_scan_dlg = CreateWindowExA(WS_EX_TOOLWINDOW, "ScanDlgV895", "局域网服务器", WS_POPUP | WS_CLIPCHILDREN, dx, dy, dw, dh, owner, NULL, GetModuleHandleA(NULL), NULL);
    if (g_scan_dlg) { ShowWindow(g_scan_dlg, SW_SHOW); SetForegroundWindow(g_scan_dlg); }
}
void scan_lan_servers(bool show_dialog) {
    g_scan_busy = true;
    if (show_dialog) {
        open_scan_result_dialog(g_hwnd);
        scan_refresh_list(0);
    }
    SetWindowTextA(g_status_label, "  正在扫描局域网...");
    thread([show_dialog]() {
        SOCKET udp = socket(AF_INET, SOCK_DGRAM, 0);
        if (udp == INVALID_SOCKET) return;
        BOOL broadcast = TRUE;
        setsockopt(udp, SOL_SOCKET, SO_BROADCAST, (char*)&broadcast, sizeof(broadcast));
        sockaddr_in addr = { 0 }; addr.sin_family = AF_INET; addr.sin_addr.s_addr = inet_addr("255.255.255.255");
        const char* msg = "LAN_CHAT_DISCOVER";
        for (int p = 8888; p <= 8897; p++) { addr.sin_port = htons((unsigned short)p); sendto(udp, msg, strlen(msg), 0, (sockaddr*)&addr, sizeof(addr)); }
        DWORD timeout = 1800; setsockopt(udp, SOL_SOCKET, SO_RCVTIMEO, (char*)&timeout, sizeof(timeout));
        char buf[512]; sockaddr_in from; int len = sizeof(from);
        vector<ScanServer> found;
        while (true) {
            int r = recvfrom(udp, buf, 511, 0, (sockaddr*)&from, &len);
            if (r <= 0) break;
            buf[(r < 511) ? r : 511] = 0;
            if (!strstr(buf, "LAN_CHAT_SERVER_V1")) continue;
            ScanServer s; s.ip = inet_ntoa(from.sin_addr); s.port = 8888; s.name = "局域网聊天服务器"; s.locked = false;
            string line = buf;
            vector<string> parts; string cur;
            for (size_t i = 0; i < line.size(); i++) { if (line[i] == '|') { parts.push_back(cur); cur.clear(); } else cur += line[i]; }
            parts.push_back(cur);
            if (parts.size() > 1) { int p = atoi(parts[1].c_str()); if (p >= 1 && p <= 65535) s.port = p; }
            if (parts.size() > 2) s.locked = (atoi(parts[2].c_str()) != 0);
            if (parts.size() > 3 && !parts[3].empty()) s.name = parts[3];
            bool dup = false;
            for (size_t i = 0; i < found.size(); i++) if (found[i].ip == s.ip && found[i].port == s.port) { dup = true; break; }
            if (!dup) found.push_back(s);
        }
        closesocket(udp);
        { lock_guard<mutex> lk(g_scan_mutex); g_scan_servers = found; }
        PostMessageA(g_hwnd, WM_SCAN_DONE, (WPARAM)found.size(), show_dialog ? 1 : 0);
    }).detach();
}
// ============ Markdown / 代码高亮解析 ============
vector<MdSegment> parse_markdown(const string& text) {
    vector<MdSegment> result; string buf; bool bold = false, italic = false, code = false; int i = 0, n = text.length();
    auto flush = [&]() { if (!buf.empty()) { MdSegment seg; seg.text = buf; seg.bold = bold; seg.italic = italic; seg.code = code; seg.code_block = false; seg.link = false; seg.color = 0; result.push_back(seg); buf.clear(); } };
    while (i < n) {
        // v8.9.7：``` 围栏代码块（流式未闭合时按代码块处理到末尾），块内不解析 markdown
        if (i + 2 < n && text[i] == '`' && text[i+1] == '`' && text[i+2] == '`') {
            flush();
            int start = i + 3;
            while (start < n && text[start] != '\n') start++;
            if (start < n && text[start] == '\n') start++;
            int end = start;
            while (end < n && !(end + 2 < n && text[end] == '`' && text[end+1] == '`' && text[end+2] == '`')) end++;
            string code_text = text.substr(start, end - start);
            while (!code_text.empty() && (code_text[0] == '\n' || code_text[0] == '\r')) code_text.erase(code_text.begin());
            while (!code_text.empty() && (code_text.back() == '\n' || code_text.back() == '\r')) code_text.pop_back();
            MdSegment seg; seg.text = code_text; seg.bold = false; seg.italic = false; seg.code = true; seg.code_block = true; seg.link = false; seg.color = 0;
            result.push_back(seg);
            i = (end < n) ? end + 3 : n;
            bold = italic = code = false;
            continue;
        }
        if (i + 1 < n && text[i] == '*' && text[i+1] == '*') { flush(); bold = !bold; i += 2; continue; }
        if (text[i] == '*') { flush(); italic = !italic; i++; continue; }
        if (text[i] == '`') { flush(); code = !code; i++; continue; }
        buf += text[i]; i++;
    }
    flush(); return result;
}
// ============ v8.9.4 彩色表情：纯 GDI 自绘，不依赖字体与外部图片 ============
struct EmojiDef { const char* code; const char* label; COLORREF base; COLORREF deep; int face; };
static const EmojiDef g_emoji_defs[] = {
    { "smile",    "微笑",  RGB(255,206, 74), RGB(232,160, 26),  0 },
    { "grin",     "大笑",  RGB(255,196, 58), RGB(226,148, 22),  1 },
    { "joy",      "笑哭",  RGB(255,210, 86), RGB(228,158, 30),  2 },
    { "wink",     "眨眼",  RGB(255,214, 98), RGB(230,166, 38),  3 },
    { "cool",     "酷",    RGB(255,200, 62), RGB(226,152, 24),  4 },
    { "love",     "爱心眼", RGB(255,178,190), RGB(226,108,128),  5 },
    { "cry",      "哭",    RGB(160,206,255), RGB( 86,148,220),  6 },
    { "angry",    "生气",  RGB(255,138,118), RGB(208, 78, 68),  7 },
    { "shock",    "震惊",  RGB(250,246,238), RGB(198,188,172),  8 },
    { "think",    "思考",  RGB(255,208, 82), RGB(226,156, 28),  9 },
    { "shy",      "害羞",  RGB(255,190,200), RGB(228,128,148), 10 },
    { "sleep",    "困",    RGB(190,200,255), RGB(128,144,222), 11 },
    { "fire",     "火",    RGB(255,152, 62), RGB(218, 68, 24), 12 },
    { "star",     "星",    RGB(255,226, 92), RGB(220,168, 18), 13 },
    { "heart",    "红心",  RGB(255,108,132), RGB(198, 38, 68), 14 },
    { "ok",       "OK",    RGB(118,220,160), RGB( 48,158, 98), 15 },
    { "party",    "撒花",  RGB(255,172,120), RGB(208, 88,158), 16 },
    { "rain",     "下雨",  RGB(150,190,236), RGB( 76,128,200), 17 },
    { "sun",      "太阳",  RGB(255,216, 80), RGB(228,158, 18), 18 },
    { "moon",     "月亮",  RGB(250,236,162), RGB(198,178, 88), 19 },
    { "coffee",   "咖啡",  RGB(208,162,120), RGB(148, 98, 68), 20 },
    { "cat",      "猫",    RGB(255,192,152), RGB(224,138, 98), 21 },
    { "thumbsup", "点赞",  RGB(255,206,152), RGB(218,158,108), 22 },
    { "ghost",    "幽灵",  RGB(232,236,248), RGB(168,178,200), 23 },
    { "sweat",    "汗",    RGB(255,214, 98), RGB(230,166, 38), 24 },
    { "mask",     "口罩",  RGB(255,214, 98), RGB(230,166, 38), 25 },
    { "nerd",     "眼镜",  RGB(255,214, 98), RGB(230,166, 38), 26 },
    { "fist",     "加油",  RGB(255,206,152), RGB(218,158,108), 27 },
    { "wave",     "挥手",  RGB(255,206,152), RGB(218,158,108), 28 },
    { "kiss",     "飞吻",  RGB(255,178,190), RGB(226,108,128), 29 },
    { "thumbdown","踩",    RGB(255,206,152), RGB(218,158,108), 30 },
    { "gift",     "礼物",  RGB(255,120,140), RGB(200, 50, 80), 31 },
    { "cake",     "蛋糕",  RGB(255,196,150), RGB(220,140, 90), 32 },
    { "rose",     "玫瑰",  RGB(255,108,132), RGB(198, 38, 68), 33 },
    { "trophy",   "奖杯",  RGB(255,214, 92), RGB(214,160, 30), 34 },
    { "crown",    "皇冠",  RGB(255,220, 90), RGB(214,160, 24), 35 },
    { "rocket",   "火箭",  RGB(220,228,240), RGB(120,140,170), 36 },
    { "beer",     "啤酒",  RGB(255,206, 96), RGB(214,150, 40), 37 },
    { "music",    "音符",  RGB(170,140,255), RGB(110, 80,210), 38 },
    { "game",     "手柄",  RGB(150,200,255), RGB( 70,130,210), 39 }
};
static const int g_emoji_count = (int)(sizeof(g_emoji_defs) / sizeof(g_emoji_defs[0]));
static void em_ellipse(HDC hdc, int x, int y, int w, int h, COLORREF c) {
    if (w <= 0 || h <= 0) return;
    HBRUSH br = CreateSolidBrush(c); HBRUSH ob = (HBRUSH)SelectObject(hdc, br);
    HPEN np = (HPEN)GetStockObject(NULL_PEN); HPEN op = (HPEN)SelectObject(hdc, np);
    Ellipse(hdc, x, y, x + w, y + h);
    SelectObject(hdc, op); SelectObject(hdc, ob); DeleteObject(br);
}
static void em_line(HDC hdc, int x1, int y1, int x2, int y2, COLORREF c, int lw) {
    HPEN p = CreatePen(PS_SOLID, lw < 1 ? 1 : lw, c); HPEN op = (HPEN)SelectObject(hdc, p);
    MoveToEx(hdc, x1, y1, NULL); LineTo(hdc, x2, y2);
    SelectObject(hdc, op); DeleteObject(p);
}
static void em_curve(HDC hdc, int cx, int cy, int w, int amp, COLORREF c, int lw, int dir) {
    int steps = w < 8 ? 8 : w;
    HPEN p = CreatePen(PS_SOLID, lw < 1 ? 1 : lw, c); HPEN op = (HPEN)SelectObject(hdc, p);
    for (int i = 0; i <= steps; i++) {
        double t = (double)i / steps * 2.0 - 1.0;
        int px = cx - w / 2 + i * w / steps;
        int py = cy + (int)(dir * amp * (1.0 - t * t));
        if (i == 0) MoveToEx(hdc, px, py, NULL); else LineTo(hdc, px, py);
    }
    SelectObject(hdc, op); DeleteObject(p);
}
static void em_rrect(HDC hdc, int x, int y, int w, int h, int rad, COLORREF c) {
    if (w <= 0 || h <= 0) return;
    if (rad < 1) rad = 1; if (rad > w / 2) rad = w / 2; if (rad > h / 2) rad = h / 2;
    HBRUSH br = CreateSolidBrush(c); HBRUSH ob = (HBRUSH)SelectObject(hdc, br);
    HPEN np = (HPEN)GetStockObject(NULL_PEN); HPEN op = (HPEN)SelectObject(hdc, np);
    RoundRect(hdc, x, y, x + w, y + h, rad * 2, rad * 2);
    SelectObject(hdc, op); SelectObject(hdc, ob); DeleteObject(br);
}
static void em_poly(HDC hdc, POINT* pts, int n, COLORREF c) {
    if (n < 3) return;
    HBRUSH br = CreateSolidBrush(c); HBRUSH ob = (HBRUSH)SelectObject(hdc, br);
    HPEN np = (HPEN)GetStockObject(NULL_PEN); HPEN op = (HPEN)SelectObject(hdc, np);
    Polygon(hdc, pts, n);
    SelectObject(hdc, op); SelectObject(hdc, ob); DeleteObject(br);
}
// 画一颗 24×24 基准的彩色表情，s 为边长，bg 用于月亮/幽灵这类需要“挖色”的形状
static void draw_emoji(HDC hdc, int x, int y, int s, int idx, COLORREF bg) {
    if (idx < 0 || idx >= g_emoji_count) return;
    if (s < 8) s = 8;
    const EmojiDef& d = g_emoji_defs[idx];
    int cx = x + s / 2, cy = y + s / 2;
    int eo = s / 16; if (eo < 1) eo = 1;
    int eye = s / 5; if (eye < 2) eye = 2;
    int mouth_w = s / 2, mouth_amp = s / 8;
    COLORREF dark = RGB(56, 40, 34), white = RGB(255, 255, 255);
    switch (d.face) {
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7:
    case 8: case 9: case 10: case 11: case 15: case 16: case 21:
    case 24: case 25: case 26: case 29: {
        em_ellipse(hdc, x, y, s, s, d.deep);
        em_ellipse(hdc, x + eo, y + eo, s - 2 * eo, s - 2 * eo, d.base);
        break;
    }
    default: break;
    }
    switch (d.face) {
    case 0: {   // 微笑
        em_ellipse(hdc, cx - s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_ellipse(hdc, cx + s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_ellipse(hdc, cx - s / 5 - eye / 2 + 1, cy - s / 9 - eye / 2 + 1, eye / 3, eye / 3, white);
        em_ellipse(hdc, cx + s / 5 - eye / 2 + 1, cy - s / 9 - eye / 2 + 1, eye / 3, eye / 3, white);
        em_curve(hdc, cx, cy + s / 9, mouth_w, mouth_amp, dark, s / 14, 1);
        break;
    }
    case 1: {   // 大笑
        em_ellipse(hdc, cx - s / 5 - eye / 2, cy - s / 8 - eye / 2, eye, eye, dark);
        em_ellipse(hdc, cx + s / 5 - eye / 2, cy - s / 8 - eye / 2, eye, eye, dark);
        em_ellipse(hdc, cx - s / 4, cy + s / 24, s / 2, s / 4, dark);
        em_ellipse(hdc, cx - s / 4 + 2, cy + s / 24 + s / 24, s / 2 - 4, s / 10, RGB(230, 120, 120));
        break;
    }
    case 2: {   // 笑哭
        em_curve(hdc, cx - s / 5, cy - s / 12, eye + 2, s / 20, dark, s / 14, -1);
        em_curve(hdc, cx + s / 5, cy - s / 12, eye + 2, s / 20, dark, s / 14, -1);
        em_ellipse(hdc, cx - s / 4, cy + s / 24, s / 2, s / 3, dark);
        em_ellipse(hdc, cx - s / 4 + 2, cy + s / 24 + s / 20, s / 2 - 4, s / 12, RGB(232, 122, 122));
        em_ellipse(hdc, x + s / 8, cy + s / 20, s / 12, s / 7, RGB(90, 170, 240));
        em_ellipse(hdc, x + s - s / 8 - s / 12, cy + s / 20, s / 12, s / 7, RGB(90, 170, 240));
        break;
    }
    case 3: {   // 眨眼
        em_ellipse(hdc, cx - s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_ellipse(hdc, cx - s / 5 - eye / 2 + 1, cy - s / 9 - eye / 2 + 1, eye / 3, eye / 3, white);
        em_line(hdc, cx + s / 5 - eye / 2, cy - s / 9, cx + s / 5 + eye / 2, cy - s / 9, dark, s / 16);
        em_curve(hdc, cx, cy + s / 10, mouth_w, mouth_amp, dark, s / 14, 1);
        break;
    }
    case 4: {   // 酷
        em_rrect(hdc, cx - s / 3, cy - s / 7, s / 3, s / 7, s / 20, dark);
        em_rrect(hdc, cx + s / 30, cy - s / 7, s / 3, s / 7, s / 20, dark);
        em_line(hdc, cx - s / 3 + s / 3, cy - s / 16, cx + s / 30, cy - s / 16, dark, s / 22);
        em_curve(hdc, cx, cy + s / 9, mouth_w - s / 8, mouth_amp, dark, s / 14, 1);
        break;
    }
    case 5: {   // 爱心眼
        for (int side = -1; side <= 1; side += 2) {
            int hx = cx + side * s / 5;
            em_ellipse(hdc, hx - eye, cy - s / 8 - eye, eye, eye, RGB(232, 40, 76));
            em_ellipse(hdc, hx, cy - s / 8 - eye, eye, eye, RGB(232, 40, 76));
            POINT hp[3] = { { hx - eye, cy - s / 8 - eye / 2 }, { hx + eye, cy - s / 8 - eye / 2 }, { hx, cy - s / 8 + eye } };
            em_poly(hdc, hp, 3, RGB(232, 40, 76));
        }
        em_curve(hdc, cx, cy + s / 9, mouth_w, mouth_amp, dark, s / 14, 1);
        break;
    }
    case 6: {   // 哭
        em_ellipse(hdc, cx - s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_ellipse(hdc, cx + s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_line(hdc, cx - s / 5, cy - s / 9, cx - s / 5, cy + s / 5, RGB(70, 150, 230), s / 16);
        em_line(hdc, cx + s / 5, cy - s / 9, cx + s / 5, cy + s / 5, RGB(70, 150, 230), s / 16);
        em_curve(hdc, cx, cy + s / 6, mouth_w - s / 8, mouth_amp, dark, s / 14, -1);
        em_ellipse(hdc, cx - s / 5 - s / 24, cy + s / 4, s / 12, s / 8, RGB(90, 170, 240));
        em_ellipse(hdc, cx + s / 5 - s / 24, cy + s / 4, s / 12, s / 8, RGB(90, 170, 240));
        break;
    }
    case 7: {   // 生气
        em_line(hdc, cx - s / 3, cy - s / 4, cx - s / 10, cy - s / 6, dark, s / 16);
        em_line(hdc, cx + s / 3, cy - s / 4, cx + s / 10, cy - s / 6, dark, s / 16);
        em_ellipse(hdc, cx - s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_ellipse(hdc, cx + s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_curve(hdc, cx, cy + s / 6, mouth_w - s / 8, mouth_amp, dark, s / 14, -1);
        break;
    }
    case 8: {   // 震惊
        em_ellipse(hdc, cx - s / 4 - eye / 2, cy - s / 8 - eye / 2, eye + 1, eye + 1, dark);
        em_ellipse(hdc, cx + s / 4 - eye / 2, cy - s / 8 - eye / 2, eye + 1, eye + 1, dark);
        em_ellipse(hdc, cx - s / 10, cy + s / 12, s / 5, s / 4, dark);
        break;
    }
    case 9: {   // 思考
        em_ellipse(hdc, cx - s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_ellipse(hdc, cx + s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_line(hdc, cx - s / 5, cy + s / 6, cx + s / 12, cy + s / 6, dark, s / 16);
        em_ellipse(hdc, x + s - s / 4, y + s / 16, s / 6, s / 6, white);
        em_ellipse(hdc, x + s - s / 3, y + s / 5, s / 10, s / 10, white);
        break;
    }
    case 10: {  // 害羞
        em_curve(hdc, cx - s / 5, cy - s / 10, eye + 1, s / 24, dark, s / 14, -1);
        em_curve(hdc, cx + s / 5, cy - s / 10, eye + 1, s / 24, dark, s / 14, -1);
        em_ellipse(hdc, x + s / 8, cy, s / 5, s / 8, RGB(255, 150, 168));
        em_ellipse(hdc, x + s - s / 8 - s / 5, cy, s / 5, s / 8, RGB(255, 150, 168));
        em_curve(hdc, cx, cy + s / 7, mouth_w - s / 8, s / 20, dark, s / 16, 1);
        break;
    }
    case 11: {  // 困
        em_line(hdc, cx - s / 4, cy - s / 10, cx - s / 12, cy - s / 10, dark, s / 16);
        em_line(hdc, cx + s / 12, cy - s / 10, cx + s / 4, cy - s / 10, dark, s / 16);
        em_ellipse(hdc, cx - s / 12, cy + s / 8, s / 6, s / 8, dark);
        em_line(hdc, x + s / 2, y + s / 10, x + s * 5 / 8, y + s / 10, RGB(90, 110, 210), s / 18);
        em_line(hdc, x + s * 5 / 8, y + s / 10, x + s / 2, y + s / 5, RGB(90, 110, 210), s / 18);
        em_line(hdc, x + s / 2, y + s / 5, x + s * 5 / 8, y + s / 5, RGB(90, 110, 210), s / 18);
        break;
    }
    case 12: {  // 火
        POINT fl[7] = { { cx, y }, { x + s * 11 / 16, y + s / 3 }, { x + s * 13 / 16, y + s * 3 / 4 },
                        { cx + s / 16, y + s }, { x + s / 4, y + s * 7 / 10 }, { x + s / 4, y + s / 3 }, { cx - s / 8, y + s / 2 } };
        em_poly(hdc, fl, 7, d.deep);
        POINT in[5] = { { cx, y + s / 4 }, { x + s * 3 / 4, y + s * 2 / 3 }, { cx, y + s * 15 / 16 }, { x + s * 3 / 10, y + s * 2 / 3 }, { cx, y + s / 2 } };
        em_poly(hdc, in, 5, d.base);
        break;
    }
    case 13: {  // 星
        POINT st[10]; int k = 0;
        for (int i = 0; i < 10; i++) {
            double ang = -3.14159 / 2 + i * 3.14159 / 5;
            double rad = (i % 2 == 0) ? s / 2 : s / 5;
            st[k].x = cx + (int)(rad * cos(ang)); st[k].y = cy + (int)(rad * sin(ang)); k++;
        }
        em_poly(hdc, st, 10, d.base);
        break;
    }
    case 14: {  // 红心
        em_ellipse(hdc, x + s / 12, y + s / 6, s * 5 / 12, s * 5 / 12, d.base);
        em_ellipse(hdc, x + s * 5 / 12, y + s / 6, s * 5 / 12, s * 5 / 12, d.base);
        POINT ht[3] = { { x + s / 12, y + s * 7 / 16 }, { x + s * 11 / 12, y + s * 7 / 16 }, { cx, y + s * 11 / 12 } };
        em_poly(hdc, ht, 3, d.base);
        em_ellipse(hdc, x + s / 5, y + s / 4, s / 8, s / 10, RGB(255, 190, 200));
        break;
    }
    case 15: {  // OK
        HFONT f = CreateFontA(s / 3, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "Arial");
        HFONT of = (HFONT)SelectObject(hdc, f);
        SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT); SetTextAlign(hdc, TA_CENTER | TA_BASELINE);
        TextOutA(hdc, cx, cy + s / 5, "OK", 2);
        SetTextAlign(hdc, TA_LEFT | TA_TOP); SelectObject(hdc, of); DeleteObject(f);
        break;
    }
    case 16: {  // 撒花
        COLORREF cs[6] = { RGB(255, 96, 120), RGB(120, 200, 255), RGB(255, 220, 90), RGB(140, 230, 140), RGB(200, 140, 255), RGB(255, 170, 90) };
        for (int i = 0; i < 6; i++) {
            int px = x + s / 8 + (i % 3) * s / 3 + (i / 3) * s / 8;
            int py = y + s / 6 + (i / 3) * s / 2;
            if (i % 2) em_line(hdc, px, py, px + s / 6, py + s / 12, cs[i], s / 16);
            else em_ellipse(hdc, px, py, s / 10, s / 10, cs[i]);
        }
        break;
    }
    case 17: {  // 下雨
        em_ellipse(hdc, x + s / 8, y + s / 5, s * 3 / 4, s / 3, d.base);
        em_ellipse(hdc, x + s / 6, y + s / 8, s / 3, s / 3, d.base);
        em_ellipse(hdc, x + s / 2, y + s / 8, s / 3, s / 3, d.base);
        for (int i = 0; i < 3; i++) em_line(hdc, x + s / 4 + i * s / 4, y + s * 3 / 5, x + s / 4 + i * s / 4 - s / 16, y + s * 17 / 20, RGB(70, 140, 220), s / 20);
        break;
    }
    case 18: {  // 太阳
        for (int i = 0; i < 8; i++) {
            double ang = i * 3.14159 / 4;
            int x1 = cx + (int)(s / 3 * cos(ang)), y1 = cy + (int)(s / 3 * sin(ang));
            int x2 = cx + (int)(s / 2 * cos(ang)), y2 = cy + (int)(s / 2 * sin(ang));
            em_line(hdc, x1, y1, x2, y2, d.deep, s / 14);
        }
        em_ellipse(hdc, cx - s / 4, cy - s / 4, s / 2, s / 2, d.base);
        break;
    }
    case 19: {  // 月亮
        em_ellipse(hdc, x, y, s, s, d.base);
        em_ellipse(hdc, x + s / 3, y - s / 8, s * 3 / 4, s, bg);
        break;
    }
    case 20: {  // 咖啡
        em_rrect(hdc, x + s / 5, y + s / 4, s * 3 / 5, s / 2, s / 12, d.base);
        em_line(hdc, x + s * 4 / 5, y + s / 3, x + s * 15 / 16, y + s / 3, d.deep, s / 18);
        em_line(hdc, x + s * 4 / 5, y + s / 2, x + s * 15 / 16, y + s / 2, d.deep, s / 18);
        em_curve(hdc, x + s / 3, y + s / 5, s / 6, s / 24, RGB(220, 220, 225), s / 20, -1);
        em_curve(hdc, x + s * 3 / 5, y + s / 5, s / 6, s / 24, RGB(220, 220, 225), s / 20, -1);
        break;
    }
    case 21: {  // 猫
        POINT e1[3] = { { x + s / 6, y + s / 3 }, { x + s / 6, y + s / 16 }, { x + s / 2, y + s / 5 } };
        POINT e2[3] = { { x + s * 5 / 6, y + s / 3 }, { x + s * 5 / 6, y + s / 16 }, { x + s / 2, y + s / 5 } };
        em_poly(hdc, e1, 3, d.deep); em_poly(hdc, e2, 3, d.deep);
        em_ellipse(hdc, cx - s / 5 - eye / 2, cy - s / 10 - eye / 2, eye, eye / 2, dark);
        em_ellipse(hdc, cx + s / 5 - eye / 2, cy - s / 10 - eye / 2, eye, eye / 2, dark);
        em_ellipse(hdc, cx - s / 24, cy + s / 14, s / 12, s / 12, RGB(232, 120, 140));
        for (int i = -1; i <= 1; i += 2)
            for (int j = 0; j < 2; j++)
                em_line(hdc, cx + i * s / 6, cy + s / 6 + j * s / 14, cx + i * s / 2, cy + s / 10 + j * s / 12, dark, 1);
        break;
    }
    case 22: {  // 点赞
        em_rrect(hdc, x + s * 20 / 100, y + s * 12 / 100, s * 17 / 100, s * 36 / 100, s * 8 / 100, d.base);
        em_rrect(hdc, x + s * 24 / 100, y + s * 40 / 100, s * 52 / 100, s * 40 / 100, s * 10 / 100, d.base);
        for (int i = 0; i < 3; i++)
            em_line(hdc, x + s * 40 / 100, y + s * (48 + i * 9) / 100, x + s * 72 / 100, y + s * (48 + i * 9) / 100, d.deep, s / 22);
        em_line(hdc, x + s * 23 / 100, y + s * 20 / 100, x + s * 34 / 100, y + s * 20 / 100, d.deep, s / 24);
        break;
    }
    case 23: {  // 幽灵
        POINT gh[8] = { { x + s / 6, y + s * 13 / 16 }, { x + s / 6, y + s / 3 }, { x + s / 3, y + s / 8 },
                        { x + s * 2 / 3, y + s / 8 }, { x + s * 5 / 6, y + s / 3 }, { x + s * 5 / 6, y + s * 13 / 16 },
                        { cx, y + s * 11 / 16 }, { x + s / 3, y + s * 13 / 16 } };
        em_poly(hdc, gh, 8, d.base);
        em_ellipse(hdc, cx - s / 5 - eye / 3, y + s / 3, eye, eye, RGB(70, 80, 110));
        em_ellipse(hdc, cx + s / 5 - eye / 3, y + s / 3, eye, eye, RGB(70, 80, 110));
        em_ellipse(hdc, cx - s / 12, y + s * 7 / 12, s / 6, s / 8, RGB(70, 80, 110));
        break;
    }
    case 24: {  // 汗
        em_ellipse(hdc, cx - s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_ellipse(hdc, cx + s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_curve(hdc, cx, cy + s / 8, mouth_w - s / 10, mouth_amp, dark, s / 14, -1);
        int hx = x + s * 5 / 6, hy = y + s / 5;
        em_ellipse(hdc, hx - s / 16, hy, s / 8, s / 10, RGB(90, 170, 240));
        POINT hd[3] = { { hx, hy - s / 8 }, { hx - s / 16, hy + s / 16 }, { hx + s / 16, hy + s / 16 } };
        em_poly(hdc, hd, 3, RGB(90, 170, 240));
        break;
    }
    case 25: {  // 口罩
        em_curve(hdc, cx - s / 5, cy - s / 10, eye + 1, s / 24, dark, s / 14, -1);
        em_curve(hdc, cx + s / 5, cy - s / 10, eye + 1, s / 24, dark, s / 14, -1);
        em_rrect(hdc, x + s / 6, cy - s / 6, s * 2 / 3, s / 3, s / 12, RGB(235, 242, 250));
        em_line(hdc, x + s / 6, cy, x + s / 12, cy - s / 8, RGB(180, 195, 210), s / 20);
        em_line(hdc, x + s * 5 / 6, cy, x + s * 11 / 12, cy - s / 8, RGB(180, 195, 210), s / 20);
        em_line(hdc, x + s / 6, cy + s / 12, x + s * 5 / 6, cy + s / 12, RGB(200, 214, 228), s / 24);
        break;
    }
    case 26: {  // 眼镜
        em_rrect(hdc, cx - s / 3, cy - s / 8, s / 3, s / 6, s / 12, dark);
        em_rrect(hdc, cx + s / 30, cy - s / 8, s / 3, s / 6, s / 12, dark);
        em_rrect(hdc, cx - s / 3 + s / 24, cy - s / 8 + s / 24, s / 3 - s / 12, s / 6 - s / 12, s / 14, RGB(220, 235, 250));
        em_rrect(hdc, cx + s / 30 + s / 24, cy - s / 8 + s / 24, s / 3 - s / 12, s / 6 - s / 12, s / 14, RGB(220, 235, 250));
        em_line(hdc, cx - s / 3 + s / 3, cy - s / 12, cx + s / 30, cy - s / 12, dark, s / 22);
        em_curve(hdc, cx, cy + s / 8, mouth_w - s / 10, mouth_amp, dark, s / 14, 1);
        break;
    }
    case 27: {  // 加油拳头
        em_rrect(hdc, x + s * 20 / 100, y + s * 34 / 100, s * 60 / 100, s * 48 / 100, s * 12 / 100, d.base);
        for (int i = 0; i < 4; i++)
            em_ellipse(hdc, x + s * (21 + i * 14) / 100, y + s * 24 / 100, s * 13 / 100, s * 16 / 100, d.base);
        for (int i = 0; i < 3; i++)
            em_line(hdc, x + s * (35 + i * 14) / 100, y + s * 28 / 100, x + s * (35 + i * 14) / 100, y + s * 38 / 100, d.deep, s / 24);
        em_rrect(hdc, x + s * 16 / 100, y + s * 52 / 100, s * 42 / 100, s * 17 / 100, s * 8 / 100, d.base);
        em_line(hdc, x + s * 20 / 100, y + s * 52 / 100, x + s * 54 / 100, y + s * 52 / 100, d.deep, s / 22);
        em_line(hdc, x + s * 20 / 100, y + s * 69 / 100, x + s * 54 / 100, y + s * 69 / 100, d.deep, s / 22);
        break;
    }
    case 28: {  // 挥手
        em_rrect(hdc, cx - s * 15 / 100, cy - s * 2 / 100, s * 30 / 100, s * 32 / 100, s * 10 / 100, d.base);
        em_rrect(hdc, cx - s * 110 / 1000, y + s * 24 / 100, s * 50 / 1000, s * 26 / 100, s * 20 / 100, d.base);
        em_rrect(hdc, cx - s * 48 / 1000, y + s * 20 / 100, s * 50 / 1000, s * 30 / 100, s * 20 / 100, d.base);
        em_rrect(hdc, cx + s * 14 / 1000, y + s * 22 / 100, s * 50 / 1000, s * 28 / 100, s * 20 / 100, d.base);
        em_rrect(hdc, cx + s * 76 / 1000, y + s * 28 / 100, s * 50 / 1000, s * 22 / 100, s * 20 / 100, d.base);
        em_line(hdc, cx - s * 13 / 100, cy + s * 2 / 100, cx - s * 27 / 100, cy - s * 10 / 100, d.base, s / 12);
        em_curve(hdc, cx, cy + s * 12 / 100, s * 18 / 100, s * 3 / 100, d.deep, s / 22, 1);
        em_curve(hdc, cx + s * 27 / 100, cy - s * 12 / 100, s * 16 / 100, s * 10 / 100, RGB(255, 170, 70), s / 16, -1);
        em_curve(hdc, cx + s * 31 / 100, cy + s * 2 / 100, s * 14 / 100, s * 8 / 100, RGB(255, 170, 70), s / 16, -1);
        break;
    }
    case 29: {  // 飞吻
        em_ellipse(hdc, cx - s / 5 - eye / 2, cy - s / 9 - eye / 2, eye, eye, dark);
        em_curve(hdc, cx + s / 5, cy - s / 10, eye + 1, s / 24, dark, s / 14, -1);
        em_ellipse(hdc, cx - s / 12, cy + s / 8, s / 8, s / 8, RGB(232, 40, 76));
        int hx = x + s * 5 / 6, hy = y + s * 3 / 5, hs = s / 5;
        em_ellipse(hdc, hx - hs / 2, hy - hs / 2, hs / 2, hs / 2, RGB(232, 40, 76));
        em_ellipse(hdc, hx, hy - hs / 2, hs / 2, hs / 2, RGB(232, 40, 76));
        POINT hp[3] = { { hx - hs / 2, hy }, { hx + hs / 2, hy }, { hx, hy + hs / 2 } };
        em_poly(hdc, hp, 3, RGB(232, 40, 76));
        break;
    }
    case 30: {  // 踩
        em_rrect(hdc, x + s * 24 / 100, y + s * 20 / 100, s * 52 / 100, s * 40 / 100, s * 10 / 100, d.base);
        em_rrect(hdc, x + s * 20 / 100, y + s * 42 / 100, s * 17 / 100, s * 36 / 100, s * 8 / 100, d.base);
        for (int i = 0; i < 3; i++)
            em_line(hdc, x + s * 40 / 100, y + s * (28 + i * 9) / 100, x + s * 72 / 100, y + s * (28 + i * 9) / 100, d.deep, s / 22);
        em_line(hdc, x + s * 23 / 100, y + s * 70 / 100, x + s * 34 / 100, y + s * 70 / 100, d.deep, s / 24);
        break;
    }
    case 31: {  // 礼物
        em_rrect(hdc, x + s / 6, y + s * 2 / 5, s * 2 / 3, s / 2, s / 12, d.base);
        em_rrect(hdc, x + s / 6, y + s * 2 / 5, s * 2 / 3, s / 8, s / 12, d.deep);
        em_line(hdc, cx, y + s * 2 / 5, cx, y + s * 9 / 10, d.deep, s / 16);
        em_ellipse(hdc, cx - s / 6, y + s / 8, s / 6, s / 8, d.deep);
        em_ellipse(hdc, cx, y + s / 8, s / 6, s / 8, d.deep);
        break;
    }
    case 32: {  // 蛋糕
        em_rrect(hdc, x + s / 6, y + s / 2, s * 2 / 3, s * 2 / 5, s / 10, d.base);
        em_rrect(hdc, x + s / 4, y + s / 3, s / 2, s / 5, s / 10, RGB(255, 235, 200));
        em_line(hdc, cx, y + s / 3, cx, y + s / 8, RGB(240, 200, 120), s / 20);
        em_ellipse(hdc, cx - s / 12, y + s / 12, s / 6, s / 8, RGB(255, 180, 60));
        for (int i = 0; i < 3; i++)
            em_ellipse(hdc, x + s / 4 + i * s / 6, y + s / 2 - s / 20, s / 10, s / 10, RGB(255, 255, 255));
        break;
    }
    case 33: {  // 玫瑰
        em_line(hdc, cx, y + s / 3, cx, y + s * 15 / 16, RGB(70, 150, 80), s / 18);
        em_ellipse(hdc, x + s / 4, y + s * 3 / 5, s / 5, s / 8, RGB(90, 170, 90));
        em_ellipse(hdc, cx - s / 4, y + s / 8, s / 2, s / 2, d.deep);
        em_ellipse(hdc, cx - s / 5, y + s / 10, s * 2 / 5, s * 2 / 5, d.base);
        em_ellipse(hdc, cx - s / 10, y + s / 6, s / 5, s / 5, RGB(255, 150, 170));
        break;
    }
    case 34: {  // 奖杯
        em_rrect(hdc, cx - s * 28 / 100, y + s * 10 / 100, s * 56 / 100, s * 7 / 100, s * 4 / 100, d.deep);
        em_rrect(hdc, cx - s * 24 / 100, y + s * 12 / 100, s * 48 / 100, s * 34 / 100, s * 10 / 100, d.base);
        em_line(hdc, cx - s * 24 / 100, y + s * 16 / 100, cx - s * 37 / 100, y + s * 20 / 100, d.deep, s / 14);
        em_line(hdc, cx - s * 37 / 100, y + s * 20 / 100, cx - s * 37 / 100, y + s * 32 / 100, d.deep, s / 14);
        em_line(hdc, cx - s * 37 / 100, y + s * 32 / 100, cx - s * 24 / 100, y + s * 36 / 100, d.deep, s / 14);
        em_line(hdc, cx + s * 24 / 100, y + s * 16 / 100, cx + s * 37 / 100, y + s * 20 / 100, d.deep, s / 14);
        em_line(hdc, cx + s * 37 / 100, y + s * 20 / 100, cx + s * 37 / 100, y + s * 32 / 100, d.deep, s / 14);
        em_line(hdc, cx + s * 37 / 100, y + s * 32 / 100, cx + s * 24 / 100, y + s * 36 / 100, d.deep, s / 14);
        em_rrect(hdc, cx - s * 6 / 100, y + s * 46 / 100, s * 12 / 100, s * 14 / 100, s * 3 / 100, d.deep);
        em_rrect(hdc, cx - s * 20 / 100, y + s * 60 / 100, s * 40 / 100, s * 9 / 100, s * 4 / 100, d.base);
        em_rrect(hdc, cx - s * 26 / 100, y + s * 69 / 100, s * 52 / 100, s * 9 / 100, s * 4 / 100, d.deep);
        int sy = y + s * 29 / 100;
        POINT st[10] = {
            { cx, sy - s * 1300 / 10000 }, { cx + s * 306 / 10000, sy - s * 421 / 10000 },
            { cx + s * 1236 / 10000, sy - s * 402 / 10000 }, { cx + s * 495 / 10000, sy + s * 161 / 10000 },
            { cx + s * 764 / 10000, sy + s * 1052 / 10000 }, { cx, sy + s * 520 / 10000 },
            { cx - s * 764 / 10000, sy + s * 1052 / 10000 }, { cx - s * 495 / 10000, sy + s * 161 / 10000 },
            { cx - s * 1236 / 10000, sy - s * 402 / 10000 }, { cx - s * 306 / 10000, sy - s * 421 / 10000 }
        };
        em_poly(hdc, st, 10, d.deep);
        break;
    }
    case 35: {  // 皇冠
        POINT cr[5] = { { x + s / 8, y + s * 3 / 5 }, { x + s / 8, y + s / 4 }, { cx, y + s / 2 },
                        { x + s * 7 / 8, y + s / 4 }, { x + s * 7 / 8, y + s * 3 / 5 } };
        em_poly(hdc, cr, 5, d.base);
        em_rrect(hdc, x + s / 8, y + s * 3 / 5, s * 3 / 4, s / 8, s / 6, d.deep);
        em_ellipse(hdc, cx - s / 8, y + s / 3, s / 8, s / 8, RGB(232, 60, 90));
        em_ellipse(hdc, cx + s / 16, y + s / 3, s / 8, s / 8, RGB(80, 160, 230));
        break;
    }
    case 36: {  // 火箭
        em_rrect(hdc, cx - s / 6, y + s / 4, s / 3, s / 2, s / 10, d.base);
        POINT nose[3] = { { cx - s / 6, y + s / 4 }, { cx + s / 6, y + s / 4 }, { cx, y + s / 8 } };
        em_poly(hdc, nose, 3, d.deep);
        em_ellipse(hdc, cx - s / 10, y + s / 3, s / 5, s / 5, RGB(120, 180, 230));
        POINT fl[3] = { { cx - s / 8, y + s * 3 / 4 }, { cx + s / 8, y + s * 3 / 4 }, { cx, y + s * 15 / 16 } };
        em_poly(hdc, fl, 3, RGB(255, 160, 60));
        POINT wl[3] = { { x + s * 5 / 8, y + s / 2 }, { x + s * 3 / 4, y + s * 3 / 5 }, { x + s * 5 / 8, y + s * 3 / 5 } };
        em_poly(hdc, wl, 3, d.deep);
        POINT wr[3] = { { x + s * 3 / 8, y + s / 2 }, { x + s / 4, y + s * 3 / 5 }, { x + s * 3 / 8, y + s * 3 / 5 } };
        em_poly(hdc, wr, 3, d.deep);
        break;
    }
    case 37: {  // 啤酒
        em_rrect(hdc, x + s / 5, y + s / 3, s / 2, s / 2, s / 8, d.base);
        em_ellipse(hdc, x + s / 5, y + s / 4, s / 8, s / 8, RGB(255, 255, 255));
        em_ellipse(hdc, x + s * 5 / 12, y + s / 4, s / 8, s / 8, RGB(255, 255, 255));
        em_rrect(hdc, x + s / 5, y + s / 3, s / 2, s / 8, s / 8, RGB(255, 255, 255));
        em_line(hdc, x + s * 7 / 10, y + s / 2, x + s * 15 / 16, y + s / 2, d.deep, s / 16);
        em_line(hdc, x + s * 7 / 10, y + s * 2 / 3, x + s * 15 / 16, y + s * 2 / 3, d.deep, s / 16);
        em_line(hdc, x + s * 15 / 16, y + s / 2, x + s * 15 / 16, y + s * 2 / 3, d.deep, s / 16);
        break;
    }
    case 38: {  // 音符
        em_ellipse(hdc, x + s / 6, y + s * 3 / 5, s / 4, s / 3, d.base);
        em_ellipse(hdc, x + s * 5 / 12, y + s * 3 / 5, s / 4, s / 3, d.base);
        em_line(hdc, x + s * 2 / 5, y + s * 3 / 5, x + s * 2 / 5, y + s / 6, d.base, s / 14);
        em_line(hdc, x + s * 3 / 5, y + s * 3 / 5, x + s * 3 / 5, y + s / 6, d.base, s / 14);
        em_line(hdc, x + s * 2 / 5, y + s / 6, x + s * 3 / 5, y + s / 6, d.base, s / 12);
        break;
    }
    case 39: {  // 手柄
        em_rrect(hdc, x + s / 8, y + s * 2 / 5, s * 3 / 4, s * 2 / 5, s / 8, d.base);
        em_rrect(hdc, x + s / 5, y + s * 3 / 5, s / 10, s / 5, s / 40, d.deep);
        em_rrect(hdc, x + s / 5 - s / 20, y + s * 3 / 5 + s / 20, s / 5, s / 10, s / 40, d.deep);
        em_ellipse(hdc, x + s * 3 / 5, y + s * 3 / 5, s / 10, s / 10, RGB(232, 80, 100));
        em_ellipse(hdc, x + s * 2 / 3, y + s * 3 / 5 + s / 10, s / 10, s / 10, RGB(80, 160, 230));
        break;
    }
    default: break;
    }
}
static int emoji_index_of(const string& code) {
    for (int i = 0; i < g_emoji_count; i++) if (code == g_emoji_defs[i].code) return i;
    return -1;
}
// 从 pos 开始的 :code: 记号长度；命中则回填表情下标
static int emoji_token_len(const string& s, size_t pos, int& idx) {
    if (pos >= s.size() || s[pos] != ':') return 0;
    size_t q = s.find(':', pos + 1);
    if (q == string::npos) return 0;
    size_t n = q - pos - 1;
    if (n < 2 || n > 12) return 0;
    int i = emoji_index_of(s.substr(pos + 1, n));
    if (i < 0) return 0;
    idx = i; return (int)(q - pos + 1);
}
static bool text_has_emoji(const string& s) {
    for (size_t i = 0; i < s.size(); i++) { int idx = -1; if (emoji_token_len(s, i, idx) > 0) return true; }
    return false;
}
// 排布（含表情）并用当前字体绘制，返回占用高度；draw=false 只测高
static int rich_text_layout(HDC hdc, const string& text, int x, int y, int maxw, bool draw, COLORREF color) {
    if (text.empty()) return 0;
    TEXTMETRICA tm; GetTextMetricsA(hdc, &tm);
    int base_h = tm.tmHeight + 2;
    int line_h = base_h;
    int cx = x, cy = y;
    SetBkMode(hdc, TRANSPARENT);
    if (draw) SetTextColor(hdc, color);
    size_t i = 0;
    while (i < text.size()) {
        if (text[i] == '\n') { cx = x; cy += line_h; line_h = base_h; i++; continue; }
        int eidx = -1; int tlen = emoji_token_len(text, i, eidx);
        if (tlen > 0) {
            int e_sz = (int)(base_h * 1.75);
            if (e_sz < 26) e_sz = 26;
            if (e_sz > 50) e_sz = 50;
            if (cx + e_sz > x + maxw && cx > x) { cx = x; cy += line_h; line_h = base_h; }
            if (e_sz + 2 > line_h) line_h = e_sz + 2;
            if (draw) draw_emoji(hdc, cx, cy + (line_h - e_sz) / 2, e_sz, eidx, RGB(255, 255, 255));
            cx += e_sz + 2; i += (size_t)tlen; continue;
        }
        int nbytes = 1;
        if ((unsigned char)text[i] >= 0x81 && i + 1 < text.size()) nbytes = 2;
        SIZE sz2 = { 0, 0 };
        GetTextExtentPoint32A(hdc, text.c_str() + i, nbytes, &sz2);
        if (cx + sz2.cx > x + maxw && cx > x) { cx = x; cy += line_h; line_h = base_h; }
        if (draw) TextOutA(hdc, cx, cy, text.c_str() + i, nbytes);
        cx += sz2.cx; i += (size_t)nbytes;
    }
    return cy + line_h - y;
}
// v8.9.7：按当前 HDC 字体把文本折成不超过 max_w 的多行。
// 与 DT_WORDBREAK 不同，连续无空格的超长串（如 1000! 的 2568 位结果）也会在字符边界硬断，避免画出气泡右边界。
static vector<string> wrap_text_to_lines(HDC hdc, const string& text, int max_w) {
    vector<string> lines;
    if (text.empty()) { lines.push_back(string()); return lines; }
    auto measure = [&](const string& s) -> int {
        if (s.empty()) return 0;
        SIZE sz; if (GetTextExtentPoint32A(hdc, s.c_str(), (int)s.size(), &sz)) return sz.cx;
        return 0;
    };
    string cur; int cur_w = 0; size_t i = 0;
    while (i < text.size()) {
        unsigned char c = (unsigned char)text[i];
        if (c == '\r') { ++i; continue; }
        if (c == '\n') { lines.push_back(cur); cur.clear(); cur_w = 0; ++i; continue; }
        int clen = IsDBCSLeadByteEx(936, c) ? 2 : 1;
        if (i + (size_t)clen > text.size()) clen = 1;
        string ch = text.substr(i, clen);
        int cw = measure(ch);
        if (!cur.empty() && cur_w + cw > max_w) {
            // 优先回退到最后一个空格按词断行；没有空格（连续数字/URL/中文）才在字符边界硬断
            size_t sp = string::npos;
            for (size_t k = cur.size(); k > 0; --k) {
                if ((unsigned char)cur[k - 1] == ' ') { sp = k - 1; break; }
            }
            if (sp != string::npos && sp > 0) {
                lines.push_back(cur.substr(0, sp));
                cur = cur.substr(sp + 1) + ch;
            } else {
                lines.push_back(cur);
                cur = ch;
            }
            cur_w = measure(cur);
        } else {
            cur += ch; cur_w += cw;
        }
        i += clen;
    }
    lines.push_back(cur);
    return lines;
}
int calc_md_height(const vector<MdSegment>& segs, int max_width) {
    if (segs.empty()) return 0;
    HDC hdc = GetDC(NULL);
    HFONT hf = CreateFontA(current_font_size - 4, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT old = (HFONT)SelectObject(hdc, hf);
    int total_h = 0;
    for (auto& s : segs) {
        if (s.text.empty()) continue;
        if (s.code_block) {
            int pad = 8;
            HFONT cf = CreateFontA(current_font_size - 5, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "Consolas");
            HFONT co = (HFONT)SelectObject(hdc, cf);
            int inner_w = max_width - 2 * pad;
            vector<string> cl = wrap_text_to_lines(hdc, s.text, inner_w);
            int ch = 0;
            for (size_t li = 0; li < cl.size(); ++li) { RECT rc = { 0, 0, inner_w, 0 }; ch += DrawTextA(hdc, cl[li].c_str(), -1, &rc, DT_CALCRECT | DT_LEFT | DT_TOP); }
            SelectObject(hdc, co); DeleteObject(cf);
            total_h += 2 * pad + ch + 6;
            continue;
        }
        if (text_has_emoji(s.text)) { total_h += rich_text_layout(hdc, s.text, 0, 0, max_width, false, 0); continue; }
        // v8.9.7：先按宽度硬折行（连续数字/英文长串也能断），再逐行测高
        vector<string> lines = wrap_text_to_lines(hdc, s.text, max_width);
        for (size_t li = 0; li < lines.size(); ++li) {
            RECT rc = { 0, 0, max_width, 0 };
            total_h += DrawTextA(hdc, lines[li].c_str(), -1, &rc, DT_CALCRECT | DT_LEFT | DT_TOP);
        }
    }
    SelectObject(hdc, old); DeleteObject(hf); ReleaseDC(NULL, hdc); return total_h;
}
void draw_md_segments(HDC hdc, const vector<MdSegment>& segs, int x, int y, int max_width, COLORREF base_text = CLR_INVALID) {
    if (segs.empty()) return;
    int cy = y;
    for (auto& s : segs) {
        if (s.text.empty()) continue;
        if (s.code_block) {
            int pad = 8;
            HFONT cf = CreateFontA(current_font_size - 5, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "Consolas");
            HFONT oldf = (HFONT)SelectObject(hdc, cf);
            SetTextColor(hdc, RGB(38, 46, 58)); SetBkMode(hdc, TRANSPARENT);
            int inner_w = max_width - 2 * pad;
            vector<string> cl = wrap_text_to_lines(hdc, s.text, inner_w);
            vector<int> lh(cl.size(), 0); int ch = 0;
            for (size_t li = 0; li < cl.size(); ++li) { RECT rc = { 0, 0, inner_w, 0 }; lh[li] = DrawTextA(hdc, cl[li].c_str(), -1, &rc, DT_CALCRECT | DT_LEFT | DT_TOP); ch += lh[li]; }
            int block_h = 2 * pad + ch;
            draw_round_rect(hdc, x, cy, max_width, block_h, 6, RGB(244, 246, 250), RGB(206, 214, 226));
            int ly = cy + pad;
            for (size_t li = 0; li < cl.size(); ++li) { RECT rc = { x + pad, ly, x + pad + inner_w, ly + lh[li] }; DrawTextA(hdc, cl[li].c_str(), -1, &rc, DT_LEFT | DT_TOP); ly += lh[li]; }
            SelectObject(hdc, oldf); DeleteObject(cf);
            cy += block_h + 6;
            continue;
        }
        HFONT hf;
        if (s.code) hf = CreateFontA(current_font_size - 4, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "Consolas");
        else if (s.bold) hf = CreateFontA(current_font_size - 4, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        else hf = CreateFontA(current_font_size - 4, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        HFONT old_font = (HFONT)SelectObject(hdc, hf);
        COLORREF clr = s.code ? RGB(200, 50, 50) : (base_text != CLR_INVALID ? base_text : RGB(30, 30, 30));
        SetTextColor(hdc, clr); SetBkMode(hdc, TRANSPARENT);
        if (text_has_emoji(s.text)) {
            cy += rich_text_layout(hdc, s.text, x, cy, max_width, true, clr);
            SelectObject(hdc, old_font); DeleteObject(hf); continue;
        }
        // v8.9.7：硬折行后逐行绘制，测高与 calc_md_height 保持一致
        vector<string> lines = wrap_text_to_lines(hdc, s.text, max_width);
        int total_h = 0; vector<int> line_h(lines.size(), 0);
        for (size_t li = 0; li < lines.size(); ++li) {
            RECT rc = { 0, 0, max_width, 0 };
            line_h[li] = DrawTextA(hdc, lines[li].c_str(), -1, &rc, DT_CALCRECT | DT_LEFT | DT_TOP);
            total_h += line_h[li];
        }
        if (s.code) draw_round_rect(hdc, x, cy, max_width, total_h, 4, RGB(240, 240, 245), RGB(200, 200, 200));
        int ly = cy;
        for (size_t li = 0; li < lines.size(); ++li) {
            RECT rc = { x, ly, x + max_width, ly + line_h[li] };
            DrawTextA(hdc, lines[li].c_str(), -1, &rc, DT_LEFT | DT_TOP);
            ly += line_h[li];
        }
        cy += total_h; SelectObject(hdc, old_font); DeleteObject(hf);
    }
}
// ============ 群聊自绘 ============
static bool msg_is_voice(const GroupMessage& m) {
    if (m.is_system) return false;
    if (!m.media_file.empty()) {
        string low = m.media_file;
        for (size_t i = 0; i < low.size(); ++i) low[i] = (char)tolower((unsigned char)low[i]);
        if (low.size() >= 4 && low.compare(low.size() - 4, 4, ".wav") == 0) return true;
    }
    return m.content.compare(0, 4, "[语音]") == 0;
}
static int voice_secs_of(const GroupMessage& m) {
    size_t p = m.content.find(']');
    if (p == string::npos) return 0;
    int a = 0, b = -1;
    int n = sscanf(m.content.c_str() + p + 1, " %d:%d", &a, &b);
    if (n >= 2) return a * 60 + b;
    if (n == 1) return a;
    return 0;
}
static void draw_voice_bubble_content(HDC hdc, const GroupMessage& m, int x, int y, int w, int h, bool is_self) {
    int secs = voice_secs_of(m);
    COLORREF fg = is_self ? RGB(255, 255, 255) : RGB(38, 46, 58);
    int ic = 30, iy = y + (h - ic) / 2, ix = x + 4;
    COLORREF icon_bg = is_self ? RGB(255, 255, 255) : RGB(60, 150, 240);
    HBRUSH ib = CreateSolidBrush(icon_bg);
    HPEN np = (HPEN)GetStockObject(NULL_PEN);
    HBRUSH ob = (HBRUSH)SelectObject(hdc, ib); HPEN op = (HPEN)SelectObject(hdc, np);
    Ellipse(hdc, ix, iy, ix + ic, iy + ic);
    SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(ib);
    COLORREF horn = is_self ? RGB(0, 110, 210) : RGB(255, 255, 255);
    HBRUSH hb = CreateSolidBrush(horn); HPEN hp = CreatePen(PS_SOLID, 1, horn);
    HBRUSH oh = (HBRUSH)SelectObject(hdc, hb); HPEN ohp = (HPEN)SelectObject(hdc, hp);
    int cx = ix + ic / 2, cy = iy + ic / 2;
    POINT pts[6] = { {cx-8,cy-3},{cx-4,cy-3},{cx+2,cy-7},{cx+2,cy+7},{cx-4,cy+3},{cx-8,cy+3} };
    Polygon(hdc, pts, 6);
    SelectObject(hdc, oh); SelectObject(hdc, ohp); DeleteObject(hb); DeleteObject(hp);
    HPEN sp = CreatePen(PS_SOLID, 2, horn); HPEN osp = (HPEN)SelectObject(hdc, sp);
    POINT a1[3] = { {cx+3,cy-4},{cx+7,cy},{cx+3,cy+4} }; Polyline(hdc, a1, 3);
    POINT a2[3] = { {cx+5,cy-7},{cx+12,cy},{cx+5,cy+7} }; Polyline(hdc, a2, 3);
    SelectObject(hdc, osp); DeleteObject(sp);
    int tx = ix + ic + 10;
    HFONT hf = CreateFontA(current_font_size - 1, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT of = (HFONT)SelectObject(hdc, hf); SetTextColor(hdc, fg); SetBkMode(hdc, TRANSPARENT);
    char tbuf[16]; int mm = secs / 60, ss = secs % 60; snprintf(tbuf, sizeof(tbuf), "%d:%02d", mm, ss);
    RECT tr = { tx, y + 2, tx + 72, y + h - 2 }; DrawTextA(hdc, tbuf, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SIZE ts; GetTextExtentPoint32A(hdc, tbuf, (int)strlen(tbuf), &ts);
    SelectObject(hdc, of); DeleteObject(hf);
    int wx = tx + ts.cx + 10;
    int maxw = x + w - 8 - wx;
    int bars = 9, gap = 3, bw = 3;
    int total = bars * bw + (bars - 1) * gap;
    if (total > maxw) { bars = max(3, (maxw + gap) / (bw + gap)); total = bars * bw + (bars - 1) * gap; }
    if (bars > 0 && maxw > 10) {
        COLORREF wv = is_self ? RGB(214, 234, 250) : RGB(150, 170, 190);
        HPEN wp = CreatePen(PS_SOLID, bw, wv); HPEN owp = (HPEN)SelectObject(hdc, wp);
        int wy = y + h / 2;
        for (int i = 0; i < bars; ++i) { int bh = 6 + ((i * 7 + secs * 3) % 15); int bx = wx + i * (bw + gap); MoveToEx(hdc, bx, wy - bh / 2, NULL); LineTo(hdc, bx, wy + bh / 2); }
        SelectObject(hdc, owp); DeleteObject(wp);
    }
}
static int measure_msg_bubble_w(const GroupMessage& m) {
    if (m.is_system || msg_is_voice(m)) return 0;
    HDC hdc = GetDC(NULL);
    HFONT hf = CreateFontA(current_font_size - 4, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT old = (HFONT)SelectObject(hdc, hf);
    int natural = 0;
    const string& all = m.content;
    size_t start = 0;
    while (start <= all.size()) {
        size_t nl = all.find('\n', start);
        string line = (nl == string::npos) ? all.substr(start) : all.substr(start, nl - start);
        if (!line.empty()) {
            RECT rc = { 0, 0, 0, 0 };
            DrawTextA(hdc, line.c_str(), -1, &rc, DT_CALCRECT | DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
            int w = rc.right - rc.left;
            if (w > natural) natural = w;
        }
        if (nl == string::npos) break;
        start = nl + 1;
    }
    SelectObject(hdc, old); DeleteObject(hf); ReleaseDC(NULL, hdc);
    int bw = natural + 2 * GRP_PADDING + 8;
    if (bw < 150) bw = 150;
    if (bw > GRP_MAX_BUBBLE) bw = GRP_MAX_BUBBLE;
    return bw;
}
void calc_group_msg_height(GroupMessage& m) {
    if (m.height_cached) return;
    if (m.is_system) { m.height = calc_md_height(m.segments, g_group_view_width - 40) + 16; m.height_cached = true; return; }
    if (msg_is_voice(m)) { m.height = 74; m.height_cached = true; return; }
    int text_h = calc_md_height(m.segments, GRP_MAX_BUBBLE - 2 * GRP_PADDING);
    m.bubble_w = measure_msg_bubble_w(m);
    int quote_h = 0;
    // v8.9.5 引用回复：气泡顶部多一块引用卡片
    if (!m.quote_sender.empty() || !m.quote_excerpt.empty()) quote_h = (current_font_size - 6) + 16;
    m.height = 22 + quote_h + text_h + 2 * GRP_PADDING;
    if (m.height < GRP_AVATAR_SIZE + 2 * GRP_PADDING) m.height = GRP_AVATAR_SIZE + 2 * GRP_PADDING;
    m.height_cached = true;
}
void recalc_group_layout() {
    int y = 10;
    for (auto& m : g_group_messages) { calc_group_msg_height(m); m.y = y; y += m.height + GRP_MSG_GAP; }
    g_group_total_height = y + 10;
}
void draw_avatar(HDC hdc, int x, int y, int size, const string& name, bool is_system) {
    unsigned int hash = 0; for (char c : name) hash = hash * 31 + (unsigned char)c;
    BYTE r = 80 + ((hash >> 16) & 0x7F), gr = 80 + ((hash >> 8) & 0x7F), b = 80 + (hash & 0x7F);
    if (is_system) { r = 160; gr = 160; b = 160; }
    HBRUSH br = CreateSolidBrush(RGB(r, gr, b));
    HBRUSH old_br = (HBRUSH)SelectObject(hdc, br); HPEN null_pen = (HPEN)GetStockObject(NULL_PEN); HPEN old_pen = (HPEN)SelectObject(hdc, null_pen);
    Ellipse(hdc, x, y, x + size, y + size);
    SelectObject(hdc, old_br); SelectObject(hdc, old_pen); DeleteObject(br);
    string text = is_system ? "SYS" : (name.empty() ? "?" : name.substr(0, 1));
    HFONT font = CreateFontA(size / 2, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT old_font = (HFONT)SelectObject(hdc, font); SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT);
    RECT rc = { x, y, x + size, y + size }; DrawTextA(hdc, text.c_str(), -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, old_font); DeleteObject(font);
}
void draw_one_group_msg(HDC hdc, GroupMessage& m, int client_w) {
    int y = m.y - g_group_scroll_y, fs = current_font_size - 4;
    if (m.is_system) {
        HFONT font = CreateFontA(fs, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        HFONT old = (HFONT)SelectObject(hdc, font); SetTextColor(hdc, m.sys_color); SetBkMode(hdc, TRANSPARENT);
        RECT rc = { 0, y, client_w, y + m.height }; DrawTextA(hdc, m.content.c_str(), -1, &rc, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
        SelectObject(hdc, old); DeleteObject(font); return;
    }
    ThemeFull& t = g_themes_full[current_theme];
    int avatar_x = m.is_self ? (client_w - GRP_AVATAR_SIZE - 10) : 10;
    int bubble_w = (m.bubble_w > 0 ? m.bubble_w : GRP_MAX_BUBBLE);
    int bubble_x = m.is_self ? (avatar_x - 8 - bubble_w) : (GRP_AVATAR_SIZE + 18);
    if (m.is_self && bubble_x < GRP_AVATAR_SIZE + 20) bubble_x = GRP_AVATAR_SIZE + 20;
    COLORREF bubble_color = m.is_self ? t.bubble_self : t.bubble_other;
    COLORREF border_color = (current_theme == 0) ? RGB(0, 90, 170) : RGB(180, 210, 240);
    COLORREF sender_color = (current_theme == 0) ? RGB(120, 200, 120) : RGB(0, 130, 50);
    if (m.is_self && bubble_x + bubble_w > client_w - GRP_AVATAR_SIZE - 18) bubble_w = client_w - GRP_AVATAR_SIZE - 18 - bubble_x;
    if (bubble_w < 100) bubble_w = 100;
    if (bubble_x + bubble_w > client_w - 10) bubble_w = client_w - 10 - bubble_x;
    bool is_voice_msg = msg_is_voice(m);
    int voice_sec = is_voice_msg ? voice_secs_of(m) : 0;
    if (is_voice_msg) {
        bubble_w = 158 + min(voice_sec, 60) * 5;
        if (bubble_w > 268) bubble_w = 268;
        if (bubble_w < 158) bubble_w = 158;
        if (m.is_self) { bubble_x = avatar_x - 8 - bubble_w; if (bubble_x < GRP_AVATAR_SIZE + 20) bubble_x = GRP_AVATAR_SIZE + 20; }
        else { bubble_x = GRP_AVATAR_SIZE + 18; }
    }
    int bubble_h = m.height, header_h = fs + 6;
    draw_round_rect(hdc, bubble_x, y, bubble_w, bubble_h, GRP_RADIUS, bubble_color, border_color);
    HFONT font_sender = CreateFontA(fs - 1, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT old_font = (HFONT)SelectObject(hdc, font_sender); SetTextColor(hdc, sender_color); SetBkMode(hdc, TRANSPARENT);
    string sender_label = m.sender + (m.edited ? "（已编辑）" : "");
    RECT sender_rc = { bubble_x + GRP_PADDING, y + 3, bubble_x + GRP_PADDING + 250, y + 3 + fs + 4 };
    DrawTextA(hdc, sender_label.c_str(), -1, &sender_rc, DT_LEFT | DT_TOP | DT_SINGLELINE);
    // v8.9.5 消息回执：自己的消息名后画 √ / √√
    if (m.is_self && m.send_state >= 2) {
        RECT calc = sender_rc; calc.right = calc.left + 250;
        DrawTextA(hdc, sender_label.c_str(), -1, &calc, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_CALCRECT);
        int tx = calc.right + 6; if (tx > bubble_x + bubble_w - 70) tx = bubble_x + bubble_w - 70;
        SetTextColor(hdc, m.send_state >= 3 ? RGB(60, 150, 240) : RGB(170, 175, 185));
        RECT tick_rc = { tx, y + 3, tx + 40, y + 3 + fs + 4 };
        DrawTextA(hdc, m.send_state >= 3 ? "√√" : "√", -1, &tick_rc, DT_LEFT | DT_TOP | DT_SINGLELINE);
    }
    SelectObject(hdc, old_font); DeleteObject(font_sender);
    char ts[16]; strftime(ts, sizeof(ts), "%H:%M", localtime(&m.timestamp));
    HFONT font_time = CreateFontA(fs - 2, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    old_font = (HFONT)SelectObject(hdc, font_time); SetTextColor(hdc, RGB(170, 170, 175));
    RECT time_rc = { bubble_x + bubble_w - 60, y + 4, bubble_x + bubble_w - GRP_PADDING, y + 4 + fs + 4 };
    DrawTextA(hdc, ts, -1, &time_rc, DT_RIGHT | DT_TOP | DT_SINGLELINE);
    SelectObject(hdc, old_font); DeleteObject(font_time);
    int text_top = y + header_h + 2;
    // v8.9.5 引用回复：画一块引用卡片
    if (!is_voice_msg && (!m.quote_sender.empty() || !m.quote_excerpt.empty())) {
        int qh = fs + 14;
        draw_round_rect(hdc, bubble_x + GRP_PADDING, text_top, bubble_w - 2 * GRP_PADDING, qh, 6, t.status_bg, CLR_INVALID, true);
        HBRUSH bar = CreateSolidBrush(RGB(60, 150, 240));
        RECT bar_rc = { bubble_x + GRP_PADDING, text_top + 2, bubble_x + GRP_PADDING + 3, text_top + qh - 2 };
        FillRect(hdc, &bar_rc, bar); DeleteObject(bar);
        HFONT font_q = CreateFontA(fs - 2, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        HFONT old_q = (HFONT)SelectObject(hdc, font_q); SetTextColor(hdc, t.section_fg); SetBkMode(hdc, TRANSPARENT);
        string qt = m.quote_sender.empty() ? ("引用: " + m.quote_excerpt) : (m.quote_sender + ": " + m.quote_excerpt);
        RECT q_rc = { bubble_x + GRP_PADDING + 10, text_top + 2, bubble_x + bubble_w - GRP_PADDING - 6, text_top + qh - 2 };
        DrawTextA(hdc, qt.c_str(), -1, &q_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(hdc, old_q); DeleteObject(font_q);
        text_top += qh;
    }
    if (is_voice_msg) draw_voice_bubble_content(hdc, m, bubble_x + GRP_PADDING, text_top, bubble_w - 2 * GRP_PADDING, 34, m.is_self);
    else draw_md_segments(hdc, m.segments, bubble_x + GRP_PADDING, text_top, bubble_w - 2 * GRP_PADDING, m.is_self ? RGB(255, 255, 255) : t.normal_fg);
    draw_avatar(hdc, avatar_x, y, GRP_AVATAR_SIZE, m.sender, false);
}
void draw_group_canvas(HWND hwnd) {
    PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc);
    int width = rc.right - rc.left, height = rc.bottom - rc.top;
    g_group_view_height = height; g_group_view_width = width;
    HDC memDC = CreateCompatibleDC(hdc); HBITMAP memBmp = CreateCompatibleBitmap(hdc, width, height); HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);
    ThemeFull& t = g_themes_full[current_theme]; HBRUSH bg_br = CreateSolidBrush(t.chat_bg);
    FillRect(memDC, &rc, bg_br); DeleteObject(bg_br);
    if (g_group_messages.empty()) {
        HFONT of = (HFONT)SelectObject(memDC, g_small_font ? g_small_font : GetStockObject(DEFAULT_GUI_FONT));
        SetBkMode(memDC, TRANSPARENT); SetTextColor(memDC, RGB(158, 164, 176));
        RECT tr = { 0, height / 2 - SC(14), width, height / 2 + SC(14) };
        DrawTextA(memDC, connected ? "还没有消息，说点什么吧" : "还没有连接服务器，连上后这里会显示聊天记录", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(memDC, of);
    }
    int mi_hl = 0;
    for (auto& m : g_group_messages) {
        int y = m.y - g_group_scroll_y;
        if (!(y + m.height < 0 || y > height)) {
            if (mi_hl == g_search_hit_index) { RECT hr = { 0, y, width, y + m.height }; HBRUSH hb = CreateSolidBrush(RGB(255, 246, 190)); FillRect(memDC, &hr, hb); DeleteObject(hb); }
            draw_one_group_msg(memDC, m, width);
            if (g_unread > 0 && g_unread_start_index >= 0 && mi_hl == g_unread_start_index) {
                int ly = y + SC(2);
                COLORREF lc = (current_theme == 0) ? RGB(240, 150, 90) : RGB(224, 110, 60);
                HPEN lpen = CreatePen(PS_SOLID, 1, lc); HPEN lop = (HPEN)SelectObject(memDC, lpen);
                MoveToEx(memDC, SC(12), ly, NULL); LineTo(memDC, width - SC(12), ly);
                SelectObject(memDC, lop); DeleteObject(lpen);
                const char* lt = "以下为未读消息";
                HFONT lf = (HFONT)SelectObject(memDC, g_tiny_font ? g_tiny_font : g_small_font);
                SIZE ts; GetTextExtentPoint32A(memDC, lt, (int)strlen(lt), &ts);
                int tw = ts.cx + SC(16), th = ts.cy + SC(6);
                int tx = (width - tw) / 2, ty = ly - th / 2;
                HBRUSH lb = CreateSolidBrush(t.chat_bg);
                RECT lr = { tx, ty, tx + tw, ty + th }; FillRect(memDC, &lr, lb); DeleteObject(lb);
                SetBkMode(memDC, TRANSPARENT); SetTextColor(memDC, lc);
                RECT ltr = { tx, ty, tx + tw, ty + th }; DrawTextA(memDC, lt, -1, &ltr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(memDC, lf);
            }
        }
        mi_hl++;
    }
    BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp); DeleteObject(memBmp); DeleteDC(memDC); EndPaint(hwnd, &ps);
}
void update_jump_btn();
void group_scroll_to_bottom() { if (!g_group_canvas) return; g_group_scroll_y = max(0, g_group_total_height - g_group_view_height); SetScrollPos(g_group_canvas, SB_VERT, g_group_scroll_y, TRUE); InvalidateRect(g_group_canvas, NULL, FALSE); update_jump_btn(); }
void update_group_scrollbar() {
    if (!g_group_canvas) return; SCROLLINFO si = {sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS};
    si.nMin = 0; si.nMax = g_group_total_height; si.nPage = g_group_view_height; si.nPos = g_group_scroll_y;
    SetScrollInfo(g_group_canvas, SB_VERT, &si, TRUE);
}
void update_jump_btn() { if (!g_jump_btn) return; int mx = max(0, g_group_total_height - g_group_view_height); bool show = (mx - g_group_scroll_y) > 60; ShowWindow(g_jump_btn, show ? SW_SHOW : SW_HIDE); }
void add_group_message(const string& sender, const string& content, bool is_self, bool is_system = false, bool is_file = false, COLORREF sys_color = RGB(150, 150, 150), const string& msg_id = "", const string& quote_sender = "", const string& quote_excerpt = "", const string& media_file = "") {
    GroupMessage m; m.sender = sender; m.content = content; m.msg_id = msg_id;
    m.send_state = 0; m.bubble_w = 0; m.quote_sender = quote_sender; m.quote_excerpt = quote_excerpt; m.media_file = media_file;
    if (!is_system && !is_file) m.segments = parse_markdown(content);
    else { MdSegment seg; seg.text = content; seg.bold = false; seg.italic = false; seg.code = false; seg.link = false; seg.color = 0; m.segments.push_back(seg); }
    m.timestamp = time(0); m.is_self = is_self; m.is_system = is_system; m.is_file = is_file; m.is_recalled = false; m.sys_color = sys_color; m.height_cached = false;
    if (!is_system && !m.is_recalled) {
        time_t last_day = 0;
        for (int i = (int)g_group_messages.size() - 1; i >= 0; --i) { if (!g_group_messages[i].is_system) { last_day = g_group_messages[i].timestamp; break; } }
        struct tm t2 = *localtime(&m.timestamp);
        bool need_sep = (last_day == 0);
        if (last_day != 0) { struct tm t1 = *localtime(&last_day); need_sep = (t1.tm_year != t2.tm_year || t1.tm_yday != t2.tm_yday); }
        if (need_sep) {
            char ds[64]; strftime(ds, sizeof(ds), "%Y年%m月%d日", &t2);
            GroupMessage sep; sep.sender = "系统"; sep.content = string("— ") + ds + " —";
            MdSegment sg; sg.text = sep.content; sg.bold = false; sg.italic = false; sg.code = false; sg.link = false; sg.color = 0; sep.segments.push_back(sg);
            sep.timestamp = m.timestamp; sep.is_self = false; sep.is_system = true; sep.is_file = false; sep.is_recalled = false;
            sep.sys_color = RGB(150, 150, 155); sep.height_cached = false; sep.send_state = 0;
            g_group_messages.push_back(sep);
        }
    }
    g_group_messages.push_back(m); recalc_group_layout(); update_group_scrollbar(); group_scroll_to_bottom();
    // v8.9.6: 上限从 500 提到 2000，一次裁 200 条；裁剪时在顶部留一行提示，
    // 免得用户以为是消息丢了（更早的内容可以用「导出」看）
    if (g_group_messages.size() > 2000) {
        g_group_messages.erase(g_group_messages.begin(), g_group_messages.begin() + 200);
        GroupMessage tip;
        tip.sender = "系统"; tip.content = "[系统] 更早的消息已折叠，需要回看请用「导出」保存完整记录";
        tip.timestamp = time(0); tip.is_self = false; tip.is_system = true; tip.is_file = false; tip.is_recalled = false;
        tip.sys_color = RGB(150, 150, 150); tip.height_cached = false;
        MdSegment tseg; tseg.text = tip.content; tseg.bold = false; tseg.italic = true; tseg.code = false; tseg.link = false; tseg.color = RGB(150, 150, 150);
        tip.segments.clear(); tip.segments.push_back(tseg);
        g_group_messages.insert(g_group_messages.begin(), tip);
        recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE);
    }
}
void open_media_from_message(const string& text);
void open_group_media(GroupMessage& gm);
// 在线用户列表空态提示（列表自身控件画一层灰字，避免大面积空白）
static WNDPROC g_user_list_oldproc = NULL;
int g_user_hover = -1;
static LRESULT CALLBACK UserListProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEWHEEL) { list_wheel_scroll(hwnd, wp); return 0; }
    if (msg == WM_LBUTTONDBLCLK) {
        int sel = (int)SendMessageA(hwnd, LB_GETCURSEL, 0, 0);
        if (sel >= 0 && sel < (int)g_user_rows.size()) {
            string nick = g_user_rows[sel].nick;
            if (!nick.empty() && nick != my_nickname) {
                string pre = "/w " + nick + " ";
                SetWindowTextA(g_input, pre.c_str());
                SetFocus(g_input);
                SendMessageA(g_input, EM_SETSEL, (WPARAM)pre.length(), (LPARAM)pre.length());
                SetWindowTextA(g_status_label, ("  私聊 " + nick + "：输入内容后回车发送（/w 指令）").c_str());
            }
        }
        return 0;
    }
    if (msg == WM_MOUSEMOVE) {
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        DWORD_PTR hit = SendMessageA(hwnd, LB_ITEMFROMPOINT, 0, MAKELPARAM(LOWORD(lp), HIWORD(lp)));
        int idx = LOWORD(hit);
        int cnt = (int)SendMessageA(hwnd, LB_GETCOUNT, 0, 0);
        int nh = (HIWORD(hit) == 0 && idx >= 0 && idx < cnt) ? idx : -1;
        if (nh != g_user_hover) { g_user_hover = nh; InvalidateRect(hwnd, NULL, FALSE); }
    } else if (msg == WM_MOUSELEAVE) {
        if (g_user_hover != -1) { g_user_hover = -1; InvalidateRect(hwnd, NULL, FALSE); }
    } else if (msg == WM_SIZE) {
        RECT rc; GetClientRect(hwnd, &rc);
        HRGN rgn = CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1, SC(10), SC(10));
        SetWindowRgn(hwnd, rgn, TRUE);
    }
    LRESULT r = CallWindowProcA(g_user_list_oldproc, hwnd, msg, wp, lp);
    if (msg == WM_PAINT) {
        int cnt = (int)SendMessageA(hwnd, LB_GETCOUNT, 0, 0);
        if (cnt > 0) draw_list_thumb(hwnd);
        else {
            HDC dc = GetDC(hwnd); RECT rc; GetClientRect(hwnd, &rc);
            HFONT of = (HFONT)SelectObject(dc, g_small_font ? g_small_font : GetStockObject(DEFAULT_GUI_FONT));
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(158, 164, 176));
            RECT tr = { SC(10), SC(8), rc.right - SC(10), SC(48) };
            DrawTextA(dc, connected ? "暂时只有你一个人在线" : "未连接服务器", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dc, of); ReleaseDC(hwnd, dc);
        }
    }
    return r;
}
LRESULT CALLBACK GroupCanvasProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: draw_group_canvas(hwnd); return 0;
        case WM_KEYDOWN: { if (wp == 'F' && (GetKeyState(VK_CONTROL) & 0x8000)) { show_search_dialog(); return 0; } break; }
        case WM_ERASEBKGND: return 1;
        case WM_VSCROLL: {
            SCROLLINFO si = {sizeof(si), SIF_ALL}; GetScrollInfo(hwnd, SB_VERT, &si);
            int new_pos = si.nPos;
            switch (LOWORD(wp)) {
                case SB_LINEUP: new_pos -= 30; break; case SB_LINEDOWN: new_pos += 30; break;
                case SB_PAGEUP: new_pos -= si.nPage; break; case SB_PAGEDOWN: new_pos += si.nPage; break;
                case SB_THUMBTRACK: case SB_THUMBPOSITION: new_pos = si.nTrackPos; break;
            }
            int max_scroll = max(0, g_group_total_height - g_group_view_height);
            new_pos = max(0, min(new_pos, max_scroll));
            if (new_pos != g_group_scroll_y) { g_group_scroll_y = new_pos; SetScrollPos(hwnd, SB_VERT, new_pos, TRUE); InvalidateRect(hwnd, NULL, FALSE); update_jump_btn(); }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp); g_group_scroll_y -= delta / 120 * 50;
            int max_scroll = max(0, g_group_total_height - g_group_view_height);
            g_group_scroll_y = max(0, min(g_group_scroll_y, max_scroll));
            SetScrollPos(hwnd, SB_VERT, g_group_scroll_y, TRUE); InvalidateRect(hwnd, NULL, FALSE); update_jump_btn(); return 0;
        }
        case WM_SIZE: {
            g_group_view_width = LOWORD(lp); g_group_view_height = HIWORD(lp);
            update_group_scrollbar(); for (auto& m : g_group_messages) m.height_cached = false; recalc_group_layout(); InvalidateRect(hwnd, NULL, FALSE); return 0;
        }
        case WM_LBUTTONDBLCLK: {
            POINT pt = { LOWORD(lp), HIWORD(lp) };
            int hit = -1;
            for (size_t i = 0; i < g_group_messages.size(); i++) {
                int y1 = g_group_messages[i].y - g_group_scroll_y, y2 = y1 + g_group_messages[i].height;
                if (pt.y >= y1 && pt.y <= y2) { hit = (int)i; break; }
            }
            if (hit >= 0 && g_group_messages[hit].is_file) open_group_media(g_group_messages[hit]);
            return 0;
        }
        case WM_LBUTTONUP: {
            POINT pt = { LOWORD(lp), HIWORD(lp) };
            int hit = -1;
            for (size_t i = 0; i < g_group_messages.size(); i++) {
                int y1 = g_group_messages[i].y - g_group_scroll_y, y2 = y1 + g_group_messages[i].height;
                if (pt.y >= y1 && pt.y <= y2) { hit = (int)i; break; }
            }
            if (hit >= 0 && msg_is_voice(g_group_messages[hit])) {
                open_group_media(g_group_messages[hit]);
                return 0;
            }
            static DWORD last_t = 0; static int last_i = -1;
            DWORD now = GetTickCount();
            if (hit >= 0 && g_group_messages[hit].is_file && last_i == hit && now - last_t < 500) {
                last_i = -1; last_t = 0;
                open_group_media(g_group_messages[hit]);
                return 0;
            }
            last_i = hit; last_t = now;
            return 0;
        }        case WM_RBUTTONUP: {
            POINT ptScreen; GetCursorPos(&ptScreen); POINT ptClient = ptScreen; ScreenToClient(hwnd, &ptClient);
            int clicked = -1;
            for (size_t i = 0; i < g_group_messages.size(); i++) {
                int y1 = g_group_messages[i].y - g_group_scroll_y, y2 = y1 + g_group_messages[i].height;
                if (ptClient.y >= y1 && ptClient.y <= y2) { clicked = (int)i; break; }
            }
            if (clicked < 0 || g_group_messages[clicked].is_system) return 0;
            HMENU hMenu = CreatePopupMenu(); AppendMenuA(hMenu, MF_STRING, 7001, "复制内容"); AppendMenuA(hMenu, MF_STRING, 7002, "复制为引用");
            GroupMessage& gm = g_group_messages[clicked];
            if (gm.is_self && !gm.msg_id.empty() && (time(0) - gm.timestamp < 120)) {
                AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL); AppendMenuA(hMenu, MF_STRING, 7003, "撤回此消息");
                if (!gm.is_file && !gm.is_recalled) AppendMenuA(hMenu, MF_STRING, 7005, "编辑此消息");
            }
            // v8.9.5 引用回复
            if (!gm.is_system) { AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL); AppendMenuA(hMenu, MF_STRING, 7004, "引用回复"); }
            string q_id = gm.msg_id, q_sender = gm.sender, q_excerpt = gm.content;
            if (q_excerpt.length() > 40) q_excerpt = q_excerpt.substr(0, 40) + "...";
            for (size_t qi = 0; qi < q_excerpt.size(); qi++) { if (q_excerpt[qi] == '|' || q_excerpt[qi] == '\r' || q_excerpt[qi] == '\n') q_excerpt[qi] = ' '; }
            SetForegroundWindow(hwnd);
            int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, ptScreen.x, ptScreen.y, 0, hwnd, NULL);
            DestroyMenu(hMenu);
            if (cmd == 7001 || cmd == 7002) {
                string text = (cmd == 7002) ? (gm.sender + ": " + gm.content) : gm.content;
                if (OpenClipboard(hwnd)) {
                    EmptyClipboard(); HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, text.length() + 1);
                    if (hMem) { char* p = (char*)GlobalLock(hMem); memcpy(p, text.c_str(), text.length() + 1); GlobalUnlock(hMem); SetClipboardData(CF_TEXT, hMem); }
                    CloseClipboard();
                }
            } else if (cmd == 7003) { send_msg("[RECALL]" + gm.msg_id); }
            else if (cmd == 7005) {
                g_editing_msg_id = gm.msg_id;
                SetWindowTextA(g_input, gm.content.c_str());
                SetFocus(g_input);
                SendMessageA(g_input, EM_SETSEL, 0, -1);
                SetWindowTextA(g_status_label, "  正在编辑消息，回车保存，Esc 取消");
            }
            else if (cmd == 7004) {
                g_reply_id = q_id; g_reply_sender = q_sender; g_reply_excerpt = q_excerpt;
                if (g_reply_id.empty()) g_reply_id = "local";
                SetFocus(g_input);
                if (g_hwnd) InvalidateRect(g_hwnd, NULL, TRUE);
            }
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}
// ============ AI 界面绘制 ============
int get_bubble_max_width() {
    // v8.9.7：宽窗下气泡按画布宽度放宽（带上限），窄窗回退到字号基准，避免右侧大片空白或溢出
    int base = 200 + g_ai_font_size * 10;
    if (g_ai_view_width > 0) {
        int fit = g_ai_view_width - 2 * (AI_AVATAR_SIZE + 18) - 20;
        if (fit > base) base = fit;
        if (base > 680) base = 680;
        if (base < 240) base = 240;
    }
    return base;
}
static int measure_ai_bubble_w(const ChatMessage& m) {
    int maxw = get_bubble_max_width();
    HDC hdc = GetDC(NULL);
    HFONT hf = CreateFontA(current_font_size - 4, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT old = (HFONT)SelectObject(hdc, hf);
    int natural = 0;
    const string& all = m.content;
    size_t st = 0;
    while (st <= all.size()) {
        size_t nl = all.find('\n', st);
        string line = (nl == string::npos) ? all.substr(st) : all.substr(st, nl - st);
        if (!line.empty()) {
            RECT rc = { 0, 0, 0, 0 };
            DrawTextA(hdc, line.c_str(), -1, &rc, DT_CALCRECT | DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
            int w = rc.right - rc.left;
            if (w > natural) natural = w;
        }
        if (nl == string::npos) break;
        st = nl + 1;
    }
    SelectObject(hdc, old); DeleteObject(hf); ReleaseDC(NULL, hdc);
    int bw = natural + 2 * AI_PADDING + 8;
    if (bw < 180) bw = 180;
    if (bw > maxw) bw = maxw;
    return bw;
}
void calc_ai_msg_height(ChatMessage& m) {
    if (m.height_cached) return;
    if (m.is_tool) {
        // v8.9.7：工具卡片高度随参数/结果行数自适应，字体走 SC()，不再固定 80 高导致文字被裁
        HDC tdc = GetDC(NULL);
        HFONT tf = CreateFontA(SC(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        HFONT to = (HFONT)SelectObject(tdc, tf);
        int card_w = g_ai_view_width > 0 ? g_ai_view_width - 40 : 320;
        int inner_w = card_w - 2 * SC(10);
        string details = "参数: " + m.tool_args;
        if (!m.tool_result.empty()) details += "  |  结果: " + m.tool_result.substr(0, 50) + "...";
        vector<string> dl = wrap_text_to_lines(tdc, details, inner_w);
        int line_h = SC(15);
        int details_h = (int)dl.size() * line_h;
        int title_h = SC(18);
        m.height = SC(8) + title_h + SC(4) + details_h + SC(8);
        if (m.height < SC(56)) m.height = SC(56);
        SelectObject(tdc, to); DeleteObject(tf); ReleaseDC(NULL, tdc);
        m.height_cached = true; return;
    }
    int text_w = get_bubble_max_width() - 2 * AI_PADDING;
    int text_h = calc_md_height(m.segments, text_w);
    m.bubble_w = measure_ai_bubble_w(m);
    int header_h = g_ai_font_size + 8;
    m.height = header_h + text_h + 2 * AI_PADDING;
    if (m.height < AI_AVATAR_SIZE + 2 * AI_PADDING) m.height = AI_AVATAR_SIZE + 2 * AI_PADDING;
    m.height_cached = true;
}
void recalc_ai_layout() {
    int y = 10;
    for (auto& m : g_ai_messages) { calc_ai_msg_height(m); m.y = y; y += m.height + AI_MSG_GAP; }
    g_ai_total_height = y + 10;
}
void draw_one_ai_message(HDC hdc, ChatMessage& m, int client_w) {
    int y = m.y - g_ai_scroll_y, fs = g_ai_font_size;
    ThemeFull& th = g_themes_full[current_theme];
    // 绘制工具卡片
    if (m.is_tool) {
        int w = client_w - 40, x = 20;
        draw_round_rect(hdc, x, y, w, m.height, AI_RADIUS, th.status_bg, th.edit_bg);
        HFONT font = CreateFontA(SC(12), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        HFONT old = (HFONT)SelectObject(hdc, font);
        SetTextColor(hdc, th.section_fg); SetBkMode(hdc, TRANSPARENT);
        string title = "已调用工具: " + m.tool_name;
        RECT rc1 = { x + SC(10), y + SC(8), x + w - SC(10), y + SC(8) + SC(18) };
        DrawTextA(hdc, title.c_str(), -1, &rc1, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        HFONT font2 = CreateFontA(SC(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        SelectObject(hdc, font2);
        SetTextColor(hdc, th.status_fg);
        string details = "参数: " + m.tool_args;
        if (!m.tool_result.empty()) details += "  |  结果: " + m.tool_result.substr(0, 50) + "...";
        int inner_w = w - 2 * SC(10);
        vector<string> dl = wrap_text_to_lines(hdc, details, inner_w);
        int ly = y + SC(8) + SC(20);
        int line_h = SC(15);
        for (size_t li = 0; li < dl.size(); ++li) {
            RECT rc2 = { x + SC(10), ly, x + w - SC(10), ly + line_h };
            DrawTextA(hdc, dl[li].c_str(), -1, &rc2, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            ly += line_h;
        }
        SelectObject(hdc, old); DeleteObject(font); DeleteObject(font2);
        return;
    }
    // 绘制普通气泡
    int avatar_x = m.is_user ? (client_w - AI_AVATAR_SIZE - 10) : 10;
    int bubble_w = (m.bubble_w > 0 ? m.bubble_w : get_bubble_max_width());
    int bubble_x = m.is_user ? (avatar_x - 8 - bubble_w) : (AI_AVATAR_SIZE + 18);
    if (m.is_user && bubble_x < AI_AVATAR_SIZE + 20) bubble_x = AI_AVATAR_SIZE + 20;
    COLORREF bubble_color = m.is_user ? th.bubble_self : th.bubble_other;
    COLORREF border_color = m.is_user ? th.bubble_self : th.edit_bg;
    COLORREF sender_color = m.is_user ? RGB(255, 255, 255) : th.section_fg;
    int right_limit = client_w - AI_AVATAR_SIZE - 18;
    if (bubble_x + bubble_w > right_limit) bubble_w = right_limit - bubble_x;
    if (bubble_w < 120) bubble_w = 120;
    int bubble_h = m.height, header_h = fs + 8;
    draw_round_rect(hdc, bubble_x, y, bubble_w, bubble_h, AI_RADIUS, bubble_color, border_color);
    HFONT font_sender = CreateFontA(fs - 2 < 8 ? 8 : fs - 2, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT old_font = (HFONT)SelectObject(hdc, font_sender); SetTextColor(hdc, sender_color); SetBkMode(hdc, TRANSPARENT);
    RECT sender_rc = { bubble_x + AI_PADDING, y + 4, bubble_x + AI_PADDING + 200, y + 4 + fs + 4 };
    DrawTextA(hdc, m.sender.c_str(), -1, &sender_rc, DT_LEFT | DT_TOP | DT_SINGLELINE);
    SelectObject(hdc, old_font); DeleteObject(font_sender);
    char ts[16]; strftime(ts, sizeof(ts), "%H:%M", localtime(&m.timestamp));
    HFONT font_time = CreateFontA(fs - 3 < 7 ? 7 : fs - 3, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    old_font = (HFONT)SelectObject(hdc, font_time); SetTextColor(hdc, m.is_user ? RGB(228, 238, 250) : th.status_fg);
    RECT time_rc = { bubble_x + bubble_w - 70, y + 4, bubble_x + bubble_w - AI_PADDING, y + 4 + fs + 4 };
    DrawTextA(hdc, ts, -1, &time_rc, DT_RIGHT | DT_TOP | DT_SINGLELINE);
    SelectObject(hdc, old_font); DeleteObject(font_time);
    draw_md_segments(hdc, m.segments, bubble_x + AI_PADDING, y + header_h + 2, bubble_w - 2 * AI_PADDING, m.is_user ? RGB(255, 255, 255) : th.normal_fg);
    draw_avatar(hdc, avatar_x, y, AI_AVATAR_SIZE, m.sender, false);
}
void draw_ai_canvas(HWND hwnd) {
    PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc);
    int width = rc.right - rc.left, height = rc.bottom - rc.top;
    g_ai_view_height = height; g_ai_view_width = width;
    HDC memDC = CreateCompatibleDC(hdc); HBITMAP memBmp = CreateCompatibleBitmap(hdc, width, height); HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);
    ThemeFull& cth = g_themes_full[current_theme];
    HBRUSH bg_br = CreateSolidBrush(cth.chat_bg); FillRect(memDC, &rc, bg_br); DeleteObject(bg_br);
    for (auto& m : g_ai_messages) {
        int y = m.y - g_ai_scroll_y;
        if (y + m.height < 0 || y > height) continue;
        draw_one_ai_message(memDC, m, width);
    }
    BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp); DeleteObject(memBmp); DeleteDC(memDC); EndPaint(hwnd, &ps);
}
void scroll_ai_to_bottom() { if (!g_ai_canvas) return; g_ai_scroll_y = max(0, g_ai_total_height - g_ai_view_height); SetScrollPos(g_ai_canvas, SB_VERT, g_ai_scroll_y, TRUE); InvalidateRect(g_ai_canvas, NULL, FALSE); }
void update_ai_scrollbar() {
    if (!g_ai_canvas) return; SCROLLINFO si = {sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS};
    si.nMin = 0; si.nMax = g_ai_total_height; si.nPage = g_ai_view_height; si.nPos = g_ai_scroll_y;
    SetScrollInfo(g_ai_canvas, SB_VERT, &si, TRUE);
}
void add_ai_message(const string& sender, const string& msg) {
    ChatMessage m; m.sender = sender; m.content = msg; m.segments = parse_markdown(msg); m.timestamp = time(0); m.is_user = (sender == "我"); m.is_tool = false; m.height_cached = false;
    g_ai_messages.push_back(m); recalc_ai_layout(); update_ai_scrollbar(); scroll_ai_to_bottom();
}
void add_ai_tool_msg(const string& name, const string& args) {
    ChatMessage m; m.sender = "系统"; m.is_tool = true; m.tool_name = name; m.tool_args = args; m.height_cached = false;
    g_ai_messages.push_back(m); recalc_ai_layout(); update_ai_scrollbar(); scroll_ai_to_bottom();
}
void update_ai_tool_end(const string& result) {
    for (auto it = g_ai_messages.rbegin(); it != g_ai_messages.rend(); ++it) {
        if (it->is_tool && it->tool_result.empty()) { it->tool_result = result; it->height_cached = false; break; }
    }
    recalc_ai_layout(); update_ai_scrollbar(); InvalidateRect(g_ai_canvas, NULL, TRUE);
}
void set_ai_status(const string& status) {
    if (!g_ai_status) return;
    SetWindowTextA(g_ai_status, status.c_str());
    ShowWindow(g_ai_status, status.empty() ? SW_HIDE : SW_SHOW);
}
void update_ai_send_stop_ui() {
    bool busy = g_ai_waiting || g_ai_streaming;
    if (g_ai_send_btn) ShowWindow(g_ai_send_btn, busy ? SW_HIDE : SW_SHOW);
    if (g_ai_stop_btn) { ShowWindow(g_ai_stop_btn, busy ? SW_SHOW : SW_HIDE); EnableWindow(g_ai_stop_btn, busy); }
}
void start_ai_stream() {
    g_ai_streaming = true; g_ai_stream_buffer = ""; g_ai_stream_msg_added = false; g_ai_stream_msg_index = -1;
    set_ai_status("AI 正在回复...");
    SetWindowTextA(g_ai_stop_btn, "停止"); EnableWindow(g_ai_stop_btn, TRUE);
    update_ai_send_stop_ui();
}
void append_ai_stream_chunk(const string& chunk) {
    g_ai_stream_buffer += chunk;
    if (!g_ai_stream_msg_added) {
        ChatMessage m; m.sender = "AI"; m.content = g_ai_stream_buffer; m.segments = parse_markdown(m.content); m.timestamp = time(0); m.is_user = false; m.height_cached = false;
        g_ai_messages.push_back(m); g_ai_stream_msg_index = (int)g_ai_messages.size() - 1; g_ai_stream_msg_added = true;
    } else if (g_ai_stream_msg_index >= 0 && g_ai_stream_msg_index < (int)g_ai_messages.size()) {
        g_ai_messages[g_ai_stream_msg_index].content = g_ai_stream_buffer;
        g_ai_messages[g_ai_stream_msg_index].segments = parse_markdown(g_ai_stream_buffer);
        g_ai_messages[g_ai_stream_msg_index].height_cached = false;
    }
    recalc_ai_layout(); update_ai_scrollbar(); scroll_ai_to_bottom();
}
void end_ai_stream() {
    g_ai_streaming = false; g_ai_stream_buffer = ""; g_ai_stream_msg_added = false; g_ai_stream_msg_index = -1;
    g_ai_waiting = false; set_ai_status("");
    SetWindowTextA(g_ai_stop_btn, "停止"); EnableWindow(g_ai_stop_btn, FALSE);
    update_ai_send_stop_ui();
}
LRESULT CALLBACK AICanvasProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: draw_ai_canvas(hwnd); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_VSCROLL: {
            SCROLLINFO si = {sizeof(si), SIF_ALL}; GetScrollInfo(hwnd, SB_VERT, &si);
            int new_pos = si.nPos;
            switch (LOWORD(wp)) {
                case SB_LINEUP: new_pos -= 30; break; case SB_LINEDOWN: new_pos += 30; break;
                case SB_PAGEUP: new_pos -= si.nPage; break; case SB_PAGEDOWN: new_pos += si.nPage; break;
                case SB_THUMBTRACK: case SB_THUMBPOSITION: new_pos = si.nTrackPos; break;
            }
            int max_scroll = max(0, g_ai_total_height - g_ai_view_height);
            new_pos = max(0, min(new_pos, max_scroll));
            if (new_pos != g_ai_scroll_y) { g_ai_scroll_y = new_pos; SetScrollPos(hwnd, SB_VERT, new_pos, TRUE); InvalidateRect(hwnd, NULL, FALSE); }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp); g_ai_scroll_y -= delta / 120 * 50;
            int max_scroll = max(0, g_ai_total_height - g_ai_view_height);
            g_ai_scroll_y = max(0, min(g_ai_scroll_y, max_scroll));
            SetScrollPos(hwnd, SB_VERT, g_ai_scroll_y, TRUE); InvalidateRect(hwnd, NULL, FALSE); return 0;
        }
        case WM_SIZE: {
            g_ai_view_width = LOWORD(lp); g_ai_view_height = HIWORD(lp);
            int mx = g_ai_total_height - g_ai_view_height; if (mx < 0) mx = 0;
            if (g_ai_scroll_y > mx) g_ai_scroll_y = mx;
            update_ai_scrollbar(); InvalidateRect(hwnd, NULL, FALSE); return 0;
        }
        case WM_LBUTTONDBLCLK: {
            POINT pt = { LOWORD(lp), HIWORD(lp) };
            int hit = -1;
            for (size_t i = 0; i < g_group_messages.size(); i++) {
                int y1 = g_group_messages[i].y - g_group_scroll_y, y2 = y1 + g_group_messages[i].height;
                if (pt.y >= y1 && pt.y <= y2) { hit = (int)i; break; }
            }
            if (hit >= 0 && g_group_messages[hit].is_file) open_group_media(g_group_messages[hit]);
            return 0;
        }
        case WM_LBUTTONUP: {
            POINT pt = { LOWORD(lp), HIWORD(lp) };
            int hit = -1;
            for (size_t i = 0; i < g_group_messages.size(); i++) {
                int y1 = g_group_messages[i].y - g_group_scroll_y, y2 = y1 + g_group_messages[i].height;
                if (pt.y >= y1 && pt.y <= y2) { hit = (int)i; break; }
            }
            static DWORD last_t = 0; static int last_i = -1;
            DWORD now = GetTickCount();
            if (hit >= 0 && g_group_messages[hit].is_file && last_i == hit && now - last_t < 500) {
                last_i = -1; last_t = 0;
                open_group_media(g_group_messages[hit]);
                return 0;
            }
            last_i = hit; last_t = now;
            return 0;
        }        case WM_RBUTTONUP: {
            POINT ptScreen; GetCursorPos(&ptScreen); POINT ptClient = ptScreen; ScreenToClient(hwnd, &ptClient);
            int clicked = -1;
            for (size_t i = 0; i < g_ai_messages.size(); i++) {
                int y1 = g_ai_messages[i].y - g_ai_scroll_y, y2 = y1 + g_ai_messages[i].height;
                if (ptClient.y >= y1 && ptClient.y <= y2) { clicked = (int)i; break; }
            }
            if (clicked < 0 || g_ai_messages[clicked].is_tool) return 0; g_ai_selected_msg = clicked;
            HMENU hMenu = CreatePopupMenu(); AppendMenuA(hMenu, MF_STRING, 6001, "复制内容"); AppendMenuA(hMenu, MF_STRING, 6002, "复制为引用");
            SetForegroundWindow(hwnd);
            int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, ptScreen.x, ptScreen.y, 0, hwnd, NULL);
            DestroyMenu(hMenu);
            if (cmd == 6001 || cmd == 6002) {
                const ChatMessage& m = g_ai_messages[g_ai_selected_msg];
                string text = (cmd == 6002) ? (m.sender + ": " + m.content) : m.content;
                if (OpenClipboard(hwnd)) {
                    EmptyClipboard(); HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, text.length() + 1);
                    if (hMem) { char* p = (char*)GlobalLock(hMem); memcpy(p, text.c_str(), text.length() + 1); GlobalUnlock(hMem); SetClipboardData(CF_TEXT, hMem); }
                    CloseClipboard();
                }
                set_ai_status("已复制");
            }
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}
// ============ 主窗口逻辑 ============
struct ClientRects {
    int row1_y, row2_y, ctl_h;
    RECT toolbar, chatCard, sideCard, inputCard, canvas, chatTitle, sideTitle1, roomCombo, sideTitle2, userList, msgLabel, inputBox, sendBtn, collapse, emojiBtn, voiceBtn, exportBtn;
};
static void client_rects(int w, int h, ClientRects& r) {
    if (g_scale100 > 0) { w = w * 100 / g_scale100; h = h * 100 / g_scale100; }
    r.ctl_h = 30;
    r.row1_y = 40 + 16;
    r.row2_y = r.row1_y + 40;
    RECT tb = { 8, 40 + 4, w - 8, r.row2_y + 48 };
    r.toolbar = tb;
    int input_h = 96;
    RECT ic = { 8, h - input_h - 16, w - 8, h - 16 };
    r.inputCard = ic;
    int card_top = tb.bottom + 16, card_bottom = ic.top - 16;
    if (card_bottom < card_top + 160) card_bottom = card_top + 160;
    int side = g_sidebar_collapsed ? 0 : SIDEBAR_WIDTH;
    RECT cc = { 8, card_top, w - side - 8, card_bottom };
    if (cc.right < cc.left + 200) cc.right = cc.left + 200;
    r.chatCard = cc;
    RECT sc = { cc.right + 8, card_top, w - 8, card_bottom };
    r.sideCard = sc;
    r.chatTitle.left = cc.left + 14; r.chatTitle.top = cc.top + 10; r.chatTitle.right = cc.right - 14; r.chatTitle.bottom = cc.top + 30;
    r.canvas.left = cc.left + 12; r.canvas.top = cc.top + 36; r.canvas.right = cc.right - 12; r.canvas.bottom = cc.bottom - 12;
    r.sideTitle1.left = sc.left + 14; r.sideTitle1.top = sc.top + 10; r.sideTitle1.right = sc.right - 14; r.sideTitle1.bottom = sc.top + 30;
    r.roomCombo.left = sc.left + 12; r.roomCombo.top = sc.top + 36; r.roomCombo.right = sc.right - 52; r.roomCombo.bottom = sc.top + 64;
    r.sideTitle2.left = sc.left + 14; r.sideTitle2.top = sc.top + 76; r.sideTitle2.right = sc.right - 14; r.sideTitle2.bottom = sc.top + 96;
    r.userList.left = sc.left + 12; r.userList.top = sc.top + 100; r.userList.right = sc.right - 12; r.userList.bottom = sc.bottom - 12;
    r.collapse.left = w - 40; r.collapse.top = card_top + 8; r.collapse.right = w - 12; r.collapse.bottom = card_top + 36;
    // v8.9.7：「消息:」按 20 号字给足宽度，输入框右移，避免标签压到输入框
    r.msgLabel.left = ic.left + 14; r.msgLabel.top = ic.top + 12; r.msgLabel.right = ic.left + 78; r.msgLabel.bottom = ic.bottom - 12;
    r.inputBox.left = ic.left + 82; r.inputBox.top = ic.top + 12; r.inputBox.right = ic.right - 282; r.inputBox.bottom = ic.bottom - 12;
    r.emojiBtn.left = ic.right - 160; r.emojiBtn.top = ic.top + 12; r.emojiBtn.right = ic.right - 112; r.emojiBtn.bottom = ic.bottom - 12;
    r.voiceBtn.left = ic.right - 216; r.voiceBtn.top = ic.top + 12; r.voiceBtn.right = ic.right - 168; r.voiceBtn.bottom = ic.bottom - 12;
    r.exportBtn.left = ic.right - 272; r.exportBtn.top = ic.top + 12; r.exportBtn.right = ic.right - 224; r.exportBtn.bottom = ic.bottom - 12;
    r.sendBtn.left = ic.right - 104; r.sendBtn.top = ic.top + 12; r.sendBtn.right = ic.right - 16; r.sendBtn.bottom = ic.bottom - 12;
}
// v8.9.5 引用回复：提示条位置（主窗口客户区坐标，贴在输入卡片上沿）
void reply_chip_rect(int w, int h, RECT& out) {
    ClientRects r; client_rects(w, h, r);
    int bottom = SC(r.inputCard.top) - SC(6);
    int left = SC(r.inputCard.left) + SC(8);
    int maxw = SC(r.inputCard.right - r.inputCard.left) - SC(16);
    out.left = left;
    out.right = left + (maxw > SC(460) ? SC(460) : maxw);
    out.bottom = bottom;
    out.top = bottom - SC(30);
}
// 房间名同步到自绘下拉按钮上
void update_room_combo_show() {
    if (!g_room_btn) return;
    string txt = connected ? current_room : string("选择房间");
    if (txt.empty()) txt = "大厅";
    SetWindowTextA(g_room_btn, txt.c_str());
    InvalidateRect(g_room_btn, NULL, TRUE);
}
void draw_client_cards(HDC hdc, int w, int h) {
    ThemeFull& t = g_themes_full[current_theme];
    ClientRects r; client_rects(w, h, r);
    draw_round_rect(hdc, SC(r.toolbar.left), SC(r.toolbar.top), SC(r.toolbar.right - r.toolbar.left), SC(r.toolbar.bottom - r.toolbar.top), SC(10), t.panel_bg, t.status_bg, true);
    draw_round_rect(hdc, SC(r.chatCard.left), SC(r.chatCard.top), SC(r.chatCard.right - r.chatCard.left), SC(r.chatCard.bottom - r.chatCard.top), SC(10), t.panel_bg, t.status_bg, true);
    if (!g_sidebar_collapsed) draw_round_rect(hdc, SC(r.sideCard.left), SC(r.sideCard.top), SC(r.sideCard.right - r.sideCard.left), SC(r.sideCard.bottom - r.sideCard.top), SC(10), t.panel_bg, t.status_bg, true);
    // 未连接时房间下拉为空：画一条安静的灰色占位条，代替空荡荡的原生白框
    // 输入框胶囊底：让原生输入框和圆角卡片是一套语言
    for (map<HWND, RECT>::iterator it = g_edit_wells.begin(); it != g_edit_wells.end(); ++it) {
        if (!IsWindowVisible(it->first)) continue;
        RECT q = it->second;
        draw_round_rect(hdc, SC(q.left), SC(q.top), SC(q.right - q.left), SC(q.bottom - q.top), SC(10), input_well_color(), CLR_INVALID, true);
    }
    draw_round_rect(hdc, SC(r.inputCard.left), SC(r.inputCard.top), SC(r.inputCard.right - r.inputCard.left), SC(r.inputCard.bottom - r.inputCard.top), SC(10), t.panel_bg, t.status_bg, true);
    draw_round_rect(hdc, SC(r.inputBox.left), SC(r.inputBox.top), SC(r.inputBox.right - r.inputBox.left), SC(r.inputBox.bottom - r.inputBox.top), SC(8), input_well_color(), input_well_border(), true);
    // v8.9.5 引用回复：输入框上方的待引用提示条
    if (!g_reply_id.empty()) {
        RECT chip; reply_chip_rect(w, h, chip);
        draw_round_rect(hdc, chip.left, chip.top, chip.right - chip.left, chip.bottom - chip.top, SC(8), t.status_bg, t.bubble_self, true);
        HFONT of = (HFONT)SelectObject(hdc, g_small_font);
        SetTextColor(hdc, t.section_fg); SetBkMode(hdc, TRANSPARENT);
        string txt = "引用 " + (g_reply_sender.empty() ? string("") : (g_reply_sender + ": ")) + g_reply_excerpt;
        RECT tr = { chip.left + 10, chip.top, chip.right - 80, chip.bottom };
        DrawTextA(hdc, txt.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SetTextColor(hdc, RGB(200, 90, 90));
        RECT xr = { chip.right - 64, chip.top, chip.right - 8, chip.bottom };
        DrawTextA(hdc, "取消 ×", -1, &xr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of);
    }
}
void draw_client_button(DRAWITEMSTRUCT* d) {
    ThemeFull& t = g_themes_full[current_theme];
    int id = d->CtlID;
    // 侧栏折叠钮：融入卡片底色的轻量图标，不画实心按钮框，点击时给一点底色反馈
    if (id == 2060) {
        RECT cr = d->rcItem;
        bool cpressed = (d->itemState & ODS_SELECTED) != 0;
        draw_round_rect(d->hDC, cr.left, cr.top, cr.right - cr.left, cr.bottom - cr.top, SC(6),
                        cpressed ? t.status_bg : t.panel_bg, CLR_INVALID, true);
        char cl[16] = {0}; GetWindowTextA(d->hwndItem, cl, 16);
        HFONT oldf = (HFONT)SelectObject(d->hDC, g_font);
        SetTextColor(d->hDC, t.section_fg); SetBkMode(d->hDC, TRANSPARENT);
        DrawTextA(d->hDC, cl, -1, &cr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(d->hDC, oldf);
        return;
    }
    // v8.9.8 按住说话：录音中语音按钮红色高亮 + 白字时长
    if (id == 2007 && g_voice_rec) {
        RECT vr = d->rcItem;
        bool arm = g_voice_cancel_arm;
        COLORREF vbg = arm ? RGB(150, 45, 45) : RGB(220, 60, 60);
        draw_round_rect(d->hDC, vr.left, vr.top, vr.right - vr.left, vr.bottom - vr.top, 8, vbg, vbg, true);
        char vl[32] = {0}; GetWindowTextA(d->hwndItem, vl, 32);
        const char* vt = arm ? "取消" : vl;
        HFONT vf = (HFONT)SelectObject(d->hDC, g_font);
        SetTextColor(d->hDC, RGB(255, 255, 255)); SetBkMode(d->hDC, TRANSPARENT);
        DrawTextA(d->hDC, vt, -1, &vr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(d->hDC, vf);
        return;
    }
    bool primary = (id == 2001 || id == 2005 || id == 2050 || id == 2055);
    bool pressed = (d->itemState & ODS_SELECTED) != 0;
    bool disabled = (d->itemState & ODS_DISABLED) != 0;
    COLORREF bg = primary ? t.bubble_self : t.panel_bg;
    COLORREF bd = primary ? t.bubble_self : t.status_bg;
    COLORREF tx = primary ? RGB(255, 255, 255) : t.normal_fg;
    if (pressed && !primary) bg = t.status_bg;
    if (disabled) {
        if (primary) {
            int cr = GetRValue(t.bubble_self), cg = GetGValue(t.bubble_self), cb = GetBValue(t.bubble_self);
            bg = RGB(cr + (255 - cr) * 70 / 100, cg + (255 - cg) * 70 / 100, cb + (255 - cb) * 70 / 100);
            bd = bg; tx = t.bubble_self;
        } else { bg = t.status_bg; bd = t.status_bg; tx = t.status_fg; }
    }
    RECT r = d->rcItem;
    int bw = r.right - r.left, bh = r.bottom - r.top;
    if (bw <= 0 || bh <= 0) return;
    draw_round_rect(d->hDC, r.left, r.top, bw, bh, 8, bg, bd, true);
    char label[128] = {0};
    GetWindowTextA(d->hwndItem, label, 128);
    // 房间按钮的文字永远跟当前房间对齐，不需要到处手动刷新
    if (id == 2012) {
        string rl = connected ? current_room : string("选择房间");
        if (rl.empty()) rl = "大厅";
        strncpy(label, rl.c_str(), 127); label[127] = 0;
    }
    HFONT old = (HFONT)SelectObject(d->hDC, g_font);
    SetTextColor(d->hDC, tx); SetBkMode(d->hDC, TRANSPARENT);
    RECT tr = r; if (pressed) tr.top += 1;
    if (id == 2012) {
        // 房间下拉：左对齐文字 + 右侧小三角
        RECT lr = tr; lr.left += SC(14); lr.right -= SC(26);
        DrawTextA(d->hDC, label, -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        int cx = r.right - SC(16), cy = (r.top + r.bottom) / 2;
        POINT tri[3]; tri[0].x = cx - SC(5); tri[0].y = cy - SC(2); tri[1].x = cx + SC(5); tri[1].y = cy - SC(2); tri[2].x = cx; tri[2].y = cy + SC(4);
        HBRUSH tb = CreateSolidBrush(tx); HBRUSH ob2 = (HBRUSH)SelectObject(d->hDC, tb); HPEN op = (HPEN)SelectObject(d->hDC, GetStockObject(NULL_PEN));
        Polygon(d->hDC, tri, 3);
        SelectObject(d->hDC, ob2); SelectObject(d->hDC, op); DeleteObject(tb);
    } else {
        DrawTextA(d->hDC, label, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    SelectObject(d->hDC, old);
}
void draw_user_row(DRAWITEMSTRUCT* d) {
    if (!d || d->itemID == (UINT)-1) return;
    char buf[512] = {0};
    SendMessageA(d->hwndItem, LB_GETTEXT, (WPARAM)d->itemID, (LPARAM)buf);
    string s = buf; string nick = s, ip; bool muted = false;
    size_t p1 = s.find("|");
    if (p1 != string::npos) {
        nick = s.substr(0, p1);
        size_t p2 = s.find("|", p1 + 1);
        if (p2 == string::npos) ip = s.substr(p1 + 1);
        else { ip = s.substr(p1 + 1, p2 - p1 - 1); muted = (s.substr(p2 + 1) == "1"); }
    }
    ThemeFull& th = g_themes_full[current_theme];
    RECT r = d->rcItem;
    int w = r.right - r.left, h = r.bottom - r.top;
    bool sel = (d->itemState & ODS_SELECTED) != 0;
    bool hov = (!sel && (int)d->itemID == g_user_hover);
    COLORREF hb = (current_theme == 0) ? RGB(40, 70, 120) : RGB(228, 240, 255);
    if (sel) draw_round_rect(d->hDC, r.left + SC(2), r.top + SC(1), w - SC(4), h - SC(2), SC(8), hb, CLR_INVALID, true);
    else if (hov) { COLORREF hb2 = (current_theme == 0) ? RGB(34, 46, 66) : RGB(237, 243, 252); draw_round_rect(d->hDC, r.left + SC(2), r.top + SC(1), w - SC(4), h - SC(2), SC(8), hb2, CLR_INVALID, true); }
    int av = h - SC(12);
    if (av > SC(30)) av = SC(30);
    if (av < SC(16)) av = SC(16);
    int ax = r.left + SC(10), ay = r.top + (h - av) / 2;
    unsigned int hash = 0;
    for (size_t i = 0; i < nick.size(); i++) hash = hash * 31 + (unsigned char)nick[i];
    COLORREF ac = RGB(70 + (int)((hash >> 16) % 120), 70 + (int)((hash >> 8) % 120), 70 + (int)(hash % 120));
    HBRUSH br = CreateSolidBrush(ac); HBRUSH ob = (HBRUSH)SelectObject(d->hDC, br);
    HPEN np = (HPEN)GetStockObject(NULL_PEN); HPEN op = (HPEN)SelectObject(d->hDC, np);
    Ellipse(d->hDC, ax, ay, ax + av, ay + av);
    SelectObject(d->hDC, op); SelectObject(d->hDC, ob); DeleteObject(br);
    string ini = nick.empty() ? "?" : nick.substr(0, 1);
    HFONT oldf = (HFONT)SelectObject(d->hDC, g_small_font);
    SetTextColor(d->hDC, RGB(255, 255, 255)); SetBkMode(d->hDC, TRANSPARENT);
    RECT ir = { ax, ay, ax + av, ay + av };
    DrawTextA(d->hDC, ini.c_str(), -1, &ir, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(d->hDC, oldf);
    int tx = ax + av + SC(10);
    int tw = r.right - SC(10) - tx - (muted ? SC(46) : 0);
    if (tw < SC(24)) tw = SC(24);
    int half = h / 2;
    HFONT of = (HFONT)SelectObject(d->hDC, g_font);
    SetTextColor(d->hDC, th.normal_fg);
    RECT nr = { tx, r.top + SC(2), tx + tw, r.top + half + SC(1) };
    DrawTextA(d->hDC, nick.c_str(), -1, &nr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(d->hDC, g_tiny_font);
    SetTextColor(d->hDC, th.status_fg);
    string sub = ip.empty() ? string("局域网") : ip;
    RECT sr = { tx, r.top + half, tx + tw, r.bottom - SC(2) };
    DrawTextA(d->hDC, sub.c_str(), -1, &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(d->hDC, of);
    if (muted) {
        int bh = SC(20), bw = SC(40);
        int bx = r.right - SC(10) - bw, by = r.top + (h - bh) / 2;
        draw_round_rect(d->hDC, bx, by, bw, bh, SC(6), RGB(253, 226, 226), CLR_INVALID, true);
        SelectObject(d->hDC, g_tiny_font); SetTextColor(d->hDC, RGB(190, 60, 60)); SetBkMode(d->hDC, TRANSPARENT);
        RECT mr = { bx, by, bx + bw, by + bh };
        DrawTextA(d->hDC, "禁言", -1, &mr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(d->hDC, of);
    }
}
void rebuild_user_list() {
    if (!g_user_list) return;
    SendMessageA(g_user_list, LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < g_user_rows.size(); i++) {
        string item = g_user_rows[i].nick + "|" + g_user_rows[i].ip + "|" + (g_user_rows[i].muted ? "1" : "0");
        SendMessageA(g_user_list, LB_ADDSTRING, 0, (LPARAM)item.c_str());
    }
}
void SP(HWND c, int x, int y, int w, int h) {
    if (!c) return;
    SetWindowPos(c, NULL, SC(x), SC(y), SC(w), SC(h), SWP_NOZORDER);
}
// 带胶囊底的输入框
void SP_EDIT(HWND c, int x, int y, int w, int h) {
    if (!c) return;
    SetWindowPos(c, NULL, SC(x), SC(y), SC(w), SC(h), SWP_NOZORDER);
    RECT rr = { x - 9, y - 6, x + w + 9, y + h + 6 };
    g_edit_wells[c] = rr;
}
void layout_client(int w, int h) {
    if (!g_hwnd) return; if (w < 1000) w = 1000; if (h < 700) h = 700;
    ClientRects r; client_rects(w, h, r);
    int ch = r.ctl_h, x = 22, y1 = r.row1_y, y2 = r.row2_y;
    // v8.9.7 界面修正：标签按 20 号字给足宽度，避免透明 STATIC 文字溢出压到输入框
    if (g_lbl_nick) SP(g_lbl_nick, x, y1, 68, ch); x += 70;
    if (g_nick_edit) SP_EDIT(g_nick_edit, x, y1, 122, ch); x += 132;
    if (g_lbl_ip) SP(g_lbl_ip, x, y1, 38, ch); x += 40;
    if (g_ip_edit) SP_EDIT(g_ip_edit, x, y1, 200, ch); x += 210;
    if (g_scan_btn) SP(g_scan_btn, x, y1, 58, ch); x += 68;
    if (g_lbl_pwd) SP(g_lbl_pwd, x, y1, 68, ch); x += 70;
    if (g_pwd_edit) SP_EDIT(g_pwd_edit, x, y1, 96, ch); x += 106;
    if (g_conn_btn) SP(g_conn_btn, x, y1, 86, ch); x += 96;
    if (g_account_btn) SP(g_account_btn, x, y1, 60, ch); x += 70;
    if (g_hist_btn) SP(g_hist_btn, x, y1, 60, ch); x += 78;
    x = 22;
    if (g_lbl_theme) ShowWindow(g_lbl_theme, SW_HIDE);
    if (g_theme_cb) ShowWindow(g_theme_cb, SW_HIDE);
    if (g_clipboard_check) ShowWindow(g_clipboard_check, SW_HIDE);
    if (g_set_btn) SP(g_set_btn, x, y2, 86, ch); x += 96;
    if (g_file_btn) SP(g_file_btn, x, y2, 112, ch); x += 122;
    if (g_help_btn) SP(g_help_btn, x, y2, 56, ch); x += 66;
    if (g_font_up_btn) SP(g_font_up_btn, x, y2, 44, ch); x += 52;
    if (g_font_down_btn) SP(g_font_down_btn, x, y2, 44, ch); x += 52;
    if (g_clear_btn) SP(g_clear_btn, x, y2, 56, ch); x += 66;
    if (g_ai_btn) { SP(g_ai_btn, x, y2, 92, ch); x += 104; }
    if (g_game_btn) { SP(g_game_btn, x, y2, 64, ch); x += 76; }
    // 状态文字放第二行右侧，比挤在第一行末尾宽得多，不再被裁成半个字
    if (g_status_label) {
        int st_x = x - 10;
        int st_w = r.toolbar.right - 8 - st_x;
        if (st_w < 80) st_w = 80;
        SP(g_status_label, st_x, y2, st_w, ch);
    }
    if (g_chat_title) SP(g_chat_title, r.chatTitle.left, r.chatTitle.top, r.chatTitle.right - r.chatTitle.left, r.chatTitle.bottom - r.chatTitle.top);
    if (g_group_canvas) SP(g_group_canvas, r.canvas.left, r.canvas.top, r.canvas.right - r.canvas.left, r.canvas.bottom - r.canvas.top);
    if (g_collapse_btn) SP(g_collapse_btn, r.collapse.left, r.collapse.top, r.collapse.right - r.collapse.left, r.collapse.bottom - r.collapse.top);
    if (!g_sidebar_collapsed) {
        if (g_room_title) SP(g_room_title, r.sideTitle1.left, r.sideTitle1.top, r.sideTitle1.right - r.sideTitle1.left, r.sideTitle1.bottom - r.sideTitle1.top);
        if (g_room_cb) SP(g_room_cb, r.roomCombo.left, r.roomCombo.top, r.roomCombo.right - r.roomCombo.left, 200);
        if (g_room_btn) SP(g_room_btn, r.roomCombo.left, r.roomCombo.top, r.roomCombo.right - r.roomCombo.left, 30);
        if (g_user_title) SP(g_user_title, r.sideTitle2.left, r.sideTitle2.top, r.sideTitle2.right - r.sideTitle2.left, r.sideTitle2.bottom - r.sideTitle2.top);
        if (g_user_list) SP(g_user_list, r.userList.left, r.userList.top, r.userList.right - r.userList.left, r.userList.bottom - r.userList.top);
    }
    if (g_msg_label) SP(g_msg_label, r.msgLabel.left, r.msgLabel.top, r.msgLabel.right - r.msgLabel.left, r.msgLabel.bottom - r.msgLabel.top);
    if (g_input) SP(g_input, r.inputBox.left + 2, r.inputBox.top + 2, r.inputBox.right - r.inputBox.left - 4, r.inputBox.bottom - r.inputBox.top - 4);
    if (g_send_btn) SP(g_send_btn, r.sendBtn.left, r.sendBtn.top, r.sendBtn.right - r.sendBtn.left, r.sendBtn.bottom - r.sendBtn.top);
    if (g_emoji_btn) SP(g_emoji_btn, r.emojiBtn.left, r.emojiBtn.top, r.emojiBtn.right - r.emojiBtn.left, r.emojiBtn.bottom - r.emojiBtn.top);
    if (g_voice_btn) SP(g_voice_btn, r.voiceBtn.left, r.voiceBtn.top, r.voiceBtn.right - r.voiceBtn.left, r.voiceBtn.bottom - r.voiceBtn.top);
    if (g_export_btn) SP(g_export_btn, r.exportBtn.left, r.exportBtn.top, r.exportBtn.right - r.exportBtn.left, r.exportBtn.bottom - r.exportBtn.top);
    if (g_jump_btn) SP(g_jump_btn, r.canvas.right - 96, r.canvas.bottom - 38, 90, 30);
}
void layout_and_refresh(int w, int h);
void toggle_sidebar() {
    if (!g_hwnd) return;
    g_sidebar_collapsed = !g_sidebar_collapsed;
    if (g_collapse_btn) SetWindowTextA(g_collapse_btn, g_sidebar_collapsed ? ">" : "<");
    if (g_room_cb) update_room_combo_show();
    if (g_room_btn) ShowWindow(g_room_btn, g_sidebar_collapsed ? SW_HIDE : SW_SHOW);
    if (g_user_title) ShowWindow(g_user_title, g_sidebar_collapsed ? SW_HIDE : SW_SHOW);
    if (g_user_list) ShowWindow(g_user_list, g_sidebar_collapsed ? SW_HIDE : SW_SHOW);
    if (g_room_title) ShowWindow(g_room_title, g_sidebar_collapsed ? SW_HIDE : SW_SHOW);
    layout_and_refresh(win_w, win_h);
}
void layout_and_refresh(int w, int h) {
    layout_client(w, h);
    if (g_hwnd) { EnumChildWindows(g_hwnd, RepaintCallback, 0); RECT rc_title; GetClientRect(g_hwnd, &rc_title); rc_title.bottom = g_titlebar_h; InvalidateRect(g_hwnd, &rc_title, FALSE); }
}
void check_clipboard_image() {
    if (!g_clipboard_enabled || !connected) return;
    if (!OpenClipboard(g_hwnd)) return;
    DWORD seq = GetClipboardSequenceNumber();
    if (seq == g_last_clipboard_seq) { CloseClipboard(); return; }
    g_last_clipboard_seq = seq;
    if (IsClipboardFormatAvailable(CF_DIB)) {
        HANDLE hDib = GetClipboardData(CF_DIB);
        if (hDib) {
            BITMAPINFO* bi = (BITMAPINFO*)GlobalLock(hDib);
            if (bi) {
                BITMAPFILEHEADER bfh = {}; bfh.bfType = 0x4D42;
                bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + bi->bmiHeader.biClrUsed * sizeof(RGBQUAD);
                DWORD dataSize = GlobalSize(hDib); bfh.bfSize = bfh.bfOffBits + dataSize;
                string file_data; file_data.append((char*)&bfh, sizeof(bfh)); file_data.append((char*)&bi->bmiHeader, sizeof(BITMAPINFOHEADER)); file_data.append((char*)bi + sizeof(BITMAPINFOHEADER), dataSize - sizeof(BITMAPINFOHEADER));
                GlobalUnlock(hDib); CloseClipboard();
                char tempPath[MAX_PATH]; GetTempPathA(MAX_PATH, tempPath);
                string fname = string(tempPath) + "clipboard_" + to_string(time(0)) + ".bmp";
                ofstream of(fname, ios::binary);
                if (of) {
                    of.write(file_data.c_str(), file_data.length()); of.close();
                    string file_id = to_string(time(0)) + "_" + to_string(rand() % 10000); g_upload_files[file_id] = fname;
                    send_msg("[UPLOAD_START]" + file_id + "|" + ("clipboard_" + to_string(time(0)) + ".bmp") + "|" + to_string(file_data.length()));
                    thread([file_id, file_data]() {
                        int total_chunks = (file_data.length() + CHUNK_SIZE - 1) / CHUNK_SIZE;
                        for (int i = 0; i < total_chunks; i++) {
                            int offset = i * CHUNK_SIZE; int len = min(CHUNK_SIZE, (int)file_data.length() - offset);
                            string chunk = file_data.substr(offset, len); send_msg("[UPLOAD_CHUNK]" + file_id + "|" + to_string(i) + "|" + to_string(len) + "\n" + chunk); Sleep(10);
                        }
                        send_msg("[UPLOAD_END]" + file_id);
                    }).detach();
                }
            } else CloseClipboard();
        } else CloseClipboard();
    } else CloseClipboard();
}
LRESULT CALLBACK ClipboardWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) { if (msg == WM_CLIPBOARDUPDATE) PostMessageA(g_hwnd, WM_CLIPBOARD_IMAGE, 0, 0); return DefWindowProc(hwnd, msg, wp, lp); }
// ============ 补齐的前置函数 ============
void save_file_data(const string& data, const string& fn) {
    string safe = fn;
    size_t p = safe.find_last_of("\\/");
    if (p != string::npos) safe = safe.substr(p + 1);
    if (safe.empty() || safe == "." || safe == "..") return;
    string fp = save_folder + safe;
    ofstream of(fp, ios::binary);
    if (of) { of.write(data.c_str(), data.length()); of.close(); register_media_path(safe, fp); }
}
bool is_window_active() {
    return IsWindowVisible(g_hwnd) && GetForegroundWindow() == g_hwnd;
}
void apply_tray_icon(bool visible) {
    if (!g_tray_added) return;
    g_nid.uFlags = NIF_ICON;
    g_nid.hIcon = visible ? LoadIcon(NULL, IDI_APPLICATION) : NULL;
    Shell_NotifyIconA(NIM_MODIFY, &g_nid);
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.hIcon = LoadIcon(NULL, IDI_APPLICATION);
}
void start_tray_blink() { if (!g_tray_added || g_tray_blinking) return; g_tray_blinking = true; SetTimer(g_hwnd, 3, 600, NULL); }
void stop_tray_blink() { if (!g_tray_blinking) return; g_tray_blinking = false; KillTimer(g_hwnd, 3); apply_tray_icon(true); }
void mark_unread() {
    if (g_unread == 0) g_unread_start_index = (int)g_group_messages.size() - 1;
    g_unread++; InvalidateRect(g_hwnd, NULL, TRUE);
    start_tray_blink();
    if (g_notify_sound) MessageBeep(MB_ICONASTERISK);
}
// v8.9.7 P2-1 托盘右键菜单自绘：主题色底 + hover 高亮，替代系统白框菜单
void draw_tray_menu_item(DRAWITEMSTRUCT* d) {
    if (!d || d->CtlType != ODT_MENU) return;
    ThemeFull& t = g_themes_full[current_theme];
    RECT r = d->rcItem;
    bool hov = (d->itemState & ODS_SELECTED) != 0;
    bool sep = (d->itemID == 0);
    COLORREF bg = sep ? t.panel_bg : (hov ? (current_theme == 0 ? RGB(40, 70, 120) : RGB(228, 239, 255)) : t.panel_bg);
    HBRUSH hb = CreateSolidBrush(bg); FillRect(d->hDC, &r, hb); DeleteObject(hb);
    if (sep) {
        HPEN p = CreatePen(PS_SOLID, 1, current_theme == 0 ? RGB(52, 60, 74) : RGB(226, 232, 240));
        HPEN op = (HPEN)SelectObject(d->hDC, p);
        MoveToEx(d->hDC, r.left + SC(10), (r.top + r.bottom) / 2, NULL);
        LineTo(d->hDC, r.right - SC(10), (r.top + r.bottom) / 2);
        SelectObject(d->hDC, op); DeleteObject(p);
        return;
    }
    const char* txt = "";
    switch (d->itemID) {
        case 4001: txt = "显示窗口"; break;
        case 4004: txt = "搜索消息"; break;
        case 4003: txt = g_notify_sound ? "提示音：开" : "提示音：关"; break;
        case 4002: txt = "退出"; break;
        default: return;
    }
    HFONT of = (HFONT)SelectObject(d->hDC, g_font ? g_font : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, hov ? (current_theme == 0 ? RGB(255, 255, 255) : RGB(30, 60, 120)) : t.normal_fg);
    RECT tr = { r.left + SC(14), r.top, r.right - SC(8), r.bottom };
    DrawTextA(d->hDC, txt, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(d->hDC, of);
}
void show_balloon(const string& title, const string& msg) {
    if (!g_tray_added) return;
    g_nid.uFlags |= NIF_INFO;
    strncpy(g_nid.szInfoTitle, title.c_str(), sizeof(g_nid.szInfoTitle) - 1);
    strncpy(g_nid.szInfo, msg.c_str(), sizeof(g_nid.szInfo) - 1);
    g_nid.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconA(NIM_MODIFY, &g_nid);
    g_nid.uFlags &= ~NIF_INFO;
}
// ★ 补上托盘图标的创建与移除
void add_tray_icon() {
    if (g_tray_added || !g_hwnd) return;
    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    strcpy(g_nid.szTip, ("局域网聊天客户端 v" MY_VERSION));
    if (Shell_NotifyIconA(NIM_ADD, &g_nid)) g_tray_added = true;
}
void remove_tray_icon() {
    if (g_tray_added) { Shell_NotifyIconA(NIM_DELETE, &g_nid); g_tray_added = false; }
}
// ============ 接收消息处理 ============
static string hist_field(const string& row, int idx) {
    size_t p = 0;
    for (int i = 0; i < idx; ++i) { p = row.find('\x1F', p); if (p == string::npos) return ""; ++p; }
    size_t q = row.find('\x1F', p);
    return (q == string::npos) ? row.substr(p) : row.substr(p, q - p);
}
void on_hist_data(const string& data) {
    g_hist_busy = false;
    vector<string> rows; size_t p = 0;
    while (p < data.size()) {
        size_t q = data.find('\x1E', p); if (q == string::npos) q = data.size();
        if (q > p) rows.push_back(data.substr(p, q - p));
        p = q + 1;
    }
    if (rows.empty()) {
        add_group_message("系统", "[系统] 云端没有更早的消息了", false, true, false, RGB(150, 150, 150));
        return;
    }
    string min_id = g_hist_last_id; int added = 0;
    for (int i = (int)rows.size() - 1; i >= 0; --i) {
        string id = hist_field(rows[i], 0);
        string nk = hist_field(rows[i], 1);
        string bd = hist_field(rows[i], 2);
        if (bd.empty()) continue;
        GroupMessage m; m.sender = nk; m.content = bd; m.segments = parse_markdown(bd);
        m.timestamp = time(0); m.is_self = false; m.is_system = false; m.is_file = false; m.is_recalled = false;
        m.sys_color = RGB(150, 150, 150); m.height_cached = false; m.send_state = 0; m.bubble_w = 0; m.media_file.clear(); m.quote_sender.clear(); m.quote_excerpt.clear();
        g_group_messages.insert(g_group_messages.begin(), m); ++added;
        if (!id.empty() && (min_id.empty() || _atoi64(id.c_str()) < _atoi64(min_id.c_str()))) min_id = id;
    }
    g_hist_last_id = min_id;
    g_group_scroll_y += added * 60;
    recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE);
    SetWindowTextA(g_status_label, ("  已加载云端历史 " + to_string(added) + " 条").c_str());
}
void hist_request_next() {
    if (!connected) { notice(g_hwnd, "提示", "还没连上服务器。", NOTICE_INFO); return; }
    if (!g_account_bound) { notice(g_hwnd, "提示", "云端历史要先登录云端账号。\n\n连上服务器后点「账号」登录即可。", NOTICE_INFO); return; }
    if (g_hist_busy) return;
    g_hist_busy = true;
    send_msg("[HIST_REQ]" + current_room + "|" + g_hist_last_id);
    SetWindowTextA(g_status_label, "  正在读取云端历史...");
}
// ==================== v9.0-alpha 游戏空间（前置声明） ====================
struct GameRow { string nick; bool ai; bool alive; int votes; string say; bool voted; };
HWND g_game_wnd = NULL;
bool g_game_cls = false;
int g_game_view = 0;
int g_game_room_id = 0, g_game_type = 0, g_game_phase = 0, g_game_round = 0, g_game_turn = 0, g_game_max = 8;
bool g_game_started = false;
string g_game_owner, g_game_myword, g_game_myrole;
string g_game_shot_for;   // 等待开枪的玩家昵称（等于自己时点击玩家发 GAME_SHOT）
int g_game_wolf_cfg[7] = { 1, 1, 1, 1, 1, 1, 0 };  // 狼人杀开局角色配置：狼,狼王,预,女,猎,守,白
vector<GameRow> g_game_rows;
vector<string> g_game_hall;
vector<string> g_game_logs;
vector<string> g_game_who;          // 邀请候选（服务器上还没进房间的人）
int g_game_who_on = 0;              // 邀请面板是否展开
int g_game_who_hover = -1;
int g_game_invite_hover = 0;         // 邀请面板内「邀请」按钮悬停
float g_game_anim = 0.0f, g_game_vfade = 1.0f;
float g_game_open_p = 1.0f;          // 打开游戏空间的开场幕布动画进度 0→1
float g_game_room_p = 1.0f;          // 进入房间的面板滑入/冲击波进度 0→1
int g_game_hover = -1, g_game_log_scroll = 0;
HWND g_game_edit = NULL;
WNDPROC g_game_edit_old = NULL;
HWND g_game_invite_edit = NULL;      // 邀请浮层里的手动昵称输入框
WNDPROC g_game_invite_edit_old = NULL;
void game_open();
void game_close();
void game_on_server_msg(const string& msg);
void game_send(const string& s);
void game_show_invite();
void game_join_room(int id);
void game_reset_room_state();
#define WM_GAME_INV_SHOW (WM_USER + 137)
#define WM_GAME_PRIV_SHOW (WM_USER + 138)
// v9.0.1: 夜间会连发多条 [GAME_PRIV]（身份/刀口/验人结果），不能在收包处理里直接弹模态，
// 否则多条嵌套并禁用游戏窗，观感像“卡死”。统一入队，由 UI 线程串行弹完一条再弹下一条。
vector<pair<string,string> > g_game_priv_queue;
bool g_game_priv_showing = false;
void game_show_priv_queue();

void on_message(const string& msg_in) {
    string msg = msg_in;
    // ================= 1. 底层控制与系统指令 =================
    if (msg == "[BANNED]") { notice(g_hwnd, "封禁", "你的 IP 已被服务器封禁。", NOTICE_ERROR); running = false; return; }
    if (msg == "[PING]") { send_msg("[PONG]"); return; }
    if (msg == "[PONG]") return;
    if (msg.find("[BIND_OK]") == 0) {
        g_account_bound = true;
        string dn = msg.substr(9); (void)dn;
        PostMessageA(g_hwnd, WM_USER + 103, 1, 0); return;
    }
    if (msg.find("[BIND_FAIL]") == 0) {
        string r = msg.substr(11);
        char* cp = new char[r.length() + 1]; strcpy(cp, r.c_str());
        PostMessageA(g_hwnd, WM_USER + 103, 0, (LPARAM)cp); return;
    }
    if (msg.find("[HIST_DATA]") == 0) { on_hist_data(msg.substr(11)); return; }
    if (msg == "[UNBIND_OK]") {
        g_account_bound = false;
        PostMessageA(g_hwnd, WM_USER + 107, 0, 0); return;
    }
    if (msg == "[SERVER_SHUTDOWN]") {
        connected = false; add_group_message("系统", "[系统] 服务器已关闭", false, true, false, RGB(255, 80, 80));
        PostMessageA(g_hwnd, WM_SERVER_CLOSED, 0, 0); return;
    }
    if (msg.find("你被踢出") != string::npos) {
        connected = false; add_group_message("系统", "[系统] 你已被踢出服务器", false, true, false, RGB(255, 80, 80));
        PostMessageA(g_hwnd, WM_KICKED, 0, 0); return;
    }
    // ================= 2. AI 相关指令 =================
    if (msg.find("[GAME_") == 0) { game_on_server_msg(msg); return; }
    if (msg == "[AI_STREAM_START]") { start_ai_stream(); return; }
    if (msg.find("[AI_STREAM_CHUNK]") == 0) { append_ai_stream_chunk(msg.substr(17)); return; }
    if (msg == "[AI_STREAM_END]") { end_ai_stream(); return; }
    if (msg.find("[AI_TOOL_START]") == 0) {
        string rest = msg.substr(15); size_t p = rest.find("|");
        string name = (p != string::npos) ? rest.substr(0, p) : rest;
        string args = (p != string::npos) ? rest.substr(p + 1) : "";
        add_ai_tool_msg(name, args); return;
    }
    if (msg.find("[AI_TOOL_END]") == 0) {
        string rest = msg.substr(13); size_t p = rest.find("|");
        string res = (p != string::npos) ? rest.substr(p + 1) : "";
        update_ai_tool_end(res); return;
    }
    if (msg.find("[AI_RESP]") == 0) { add_ai_message("AI", msg.substr(9)); g_ai_waiting = false; set_ai_status(""); update_ai_send_stop_ui(); return; }
    if (msg.find("[UPLOAD_ACK]") == 0) {
        string rest = msg.substr(12);
        size_t p = rest.find("|");
        if (p != string::npos) {
            string id = rest.substr(0, p);
            long long off = atoll(rest.substr(p + 1).c_str());
            { lock_guard<mutex> lk(g_up_mutex); g_up_ack[id] = off; }
            g_up_cv.notify_all();
        }
        return;
    }
    if (msg.find("[UPLOAD_NACK]") == 0) {
        string id = msg.substr(13);
        { lock_guard<mutex> lk(g_up_mutex); g_up_nack.insert(id); }
        g_up_cv.notify_all();
        return;
    }
    // ================= 3. 列表与状态同步 =================
    if (msg.find("[USERS2]") == 0) {
        string d = msg.substr(8); g_user_rows.clear(); size_t pos;
        while ((pos = d.find(",")) != string::npos) {
            string u = d.substr(0, pos); d.erase(0, pos + 1);
            if (u.empty()) continue;
            ChatUserRow row; row.muted = false;
            size_t p1 = u.find("|");
            if (p1 == string::npos) row.nick = u;
            else {
                row.nick = u.substr(0, p1);
                size_t p2 = u.find("|", p1 + 1);
                if (p2 == string::npos) row.ip = u.substr(p1 + 1);
                else { row.ip = u.substr(p1 + 1, p2 - p1 - 1); row.muted = (u.substr(p2 + 1) == "1"); }
            }
            g_user_rows.push_back(row);
        }
        rebuild_user_list();
        return;
    }
    if (msg.find("[USERS]") == 0) {
        string d = msg.substr(7); g_user_rows.clear(); size_t pos;
        while ((pos = d.find(",")) != string::npos) {
            string u = d.substr(0, pos); d.erase(0, pos + 1);
            if (u.empty()) continue;
            ChatUserRow row; row.nick = u; row.muted = false;
            g_user_rows.push_back(row);
        }
        rebuild_user_list();
        return;
    }
    if (msg.find("[ROOMS]") == 0) {
        string d = msg.substr(7); rooms.clear(); SendMessageA(g_room_cb, CB_RESETCONTENT, 0, 0); size_t pos;
        while ((pos = d.find(",")) != string::npos) {
            string r = d.substr(0, pos);
            if (!r.empty()) { rooms.push_back(r); SendMessageA(g_room_cb, CB_ADDSTRING, 0, (LPARAM)r.c_str()); }
            d.erase(0, pos + 1);
        }
        SendMessageA(g_room_cb, CB_SETCURSEL, 0, 0); update_room_combo_show(); return;
    }
    if (msg.find("[JOIN_FAIL]") == 0) { notice(g_hwnd, "错误", ("进房失败: " + msg.substr(11)).c_str(), NOTICE_ERROR); return; }
    if (msg.find("[ROOMDEL]") == 0) {
        string deleted_room = msg.substr(9);
        for (auto it = rooms.begin(); it != rooms.end(); ++it) if (*it == deleted_room) { rooms.erase(it); break; }
        SendMessageA(g_room_cb, CB_RESETCONTENT, 0, 0); for (auto& r : rooms) SendMessageA(g_room_cb, CB_ADDSTRING, 0, (LPARAM)r.c_str());
        if (current_room == deleted_room) { current_room = "大厅"; g_hist_last_id.clear(); g_hist_busy = false; SendMessageA(g_room_cb, CB_SETCURSEL, 0, 0); add_group_message("系统", "[系统] 房间已删除，你已移至大厅", false, true, false, RGB(255, 180, 0)); }
        add_group_message("系统", "[系统] 房间 '" + deleted_room + "' 已被删除", false, true, false, RGB(255, 180, 0)); update_room_combo_show(); return;
    }
    // ================= 4. 特殊内容：撤回、文件、公告 =================
    if (msg.find("[RECALLED]") == 0) {
        string msg_id = msg.substr(10);
        for (auto& m : g_group_messages) {
            if (m.msg_id == msg_id) {
                m.is_recalled = true; m.content = "[此消息已被撤回]"; MdSegment seg; seg.text = m.content; seg.bold = false; seg.italic = true; seg.code = false; seg.link = false; seg.color = RGB(150, 150, 150); m.segments.clear(); m.segments.push_back(seg); m.height_cached = false; break;
            }
        }
        recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE); return;
    }
    // v8.9.9 消息编辑回执：[EDITED]msg_id|新内容
    if (msg.find("[EDITED]") == 0) {
        string body = msg.substr(8);
        size_t bar = body.find('|');
        if (bar != string::npos) {
            string edit_id = body.substr(0, bar);
            string edit_text = body.substr(bar + 1);
            for (auto& m : g_group_messages) {
                if (m.msg_id == edit_id) {
                    m.content = edit_text; m.edited = true;
                    m.segments = parse_markdown(edit_text);
                    m.height_cached = false;
                    break;
                }
            }
            recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE);
        }
        return;
    }
    if (msg.find("GODNOTICE:") == 0) { add_group_message("公告", msg.substr(10), false, true, false, RGB(255, 0, 0)); flash_window(); Beep(1500, 200); Sleep(50); Beep(2000, 200); mark_unread(); return; }
    if (msg.find("[公告]") != string::npos) { add_group_message("公告", msg, false, true, false, RGB(255, 180, 0)); flash_window(); Beep(1200, 300); mark_unread(); return; }
    // 兼容旧服务端："[文件] 昵称 发送了文件\n[FILE]..." 拆成通知 + 数据
    if (msg.find("[文件] ") == 0) {
        size_t cut = msg.find("\n[FILE]");
        if (cut == string::npos) cut = msg.find("\n[IMAGE]");
        if (cut != string::npos) {
            add_group_message("系统", msg.substr(0, cut), false, true, false, RGB(80, 180, 80));
            msg = msg.substr(cut + 1);
        }
    }
        if (msg.find("[FILE]") == 0 || msg.find("[IMAGE]") == 0) {
        size_t ne = msg.find("\n");
        if (ne == string::npos) return;   // 残缺的文件包：丢掉，绝不当文本显示
        if (ne != string::npos) {
            string fi = msg.substr(0, ne);
            string fd = msg.substr(ne + 1);   // ★ 拆分声明
            size_t sp = fi.find("|");         // ★ 明确类型为 size_t
            if (sp != string::npos) {
                size_t rb = fi.find("]");
                if (rb != string::npos) {
                    string fn = fi.substr(rb + 1, sp - rb - 1); // ★ 这一行现在会完美推导为 string
                    save_file_data(fd, fn);
                    register_media_path(fn, save_folder + fn);
                    { int mk = media_kind(fn);
                      string hint = (mk == 1) ? "  · 双击看图" : (mk == 2 ? "  · 双击播放" : (mk == 3 ? "  · 双击听歌" : "  · 双击打开"));
                      add_group_message("文件", "[文件] 收到: " + fn + hint, false, false, true); }
                }
            }
        }
        flash_window();
        return;
    }
    if (msg.find("[Private] ") == 0) { add_group_message("私聊", msg.substr(10), false, true, false, RGB(200, 120, 200)); return; }
    if (msg.find("[私聊]") != string::npos) {
        add_group_message("私聊", msg, false, true, false, RGB(200, 120, 200));
        flash_window(); mark_unread(); return;
    }
    if (msg.find("[@") != string::npos) {
        add_group_message("@提醒", msg, false, true, false, RGB(255, 80, 80));
        flash_window(); mark_unread(); return;
    }
    if (msg.find("[SYSTEM] 已切换: ") == 0) return;
    if (msg.find("[UPLOAD_PROGRESS]") == 0 || msg.find("[UPLOAD_ACK]") == 0 || msg.find("[UPLOAD_NACK]") == 0
        || msg.find("[UPLOAD_START]") == 0 || msg.find("[UPLOAD_CHUNK]") == 0 || msg.find("[UPLOAD_END]") == 0
        || msg.find("[UPLOAD_QUERY]") == 0) return;
    // ==================== v8.9.5 新协议 ====================
    // 1) 消息回执：服务器确认收到自己发出的某条消息
    if (msg.find("[ACK]") == 0) {
        string mid = msg.substr(5);
        for (size_t i = 0; i < g_group_messages.size(); i++) {
            GroupMessage& gm = g_group_messages[i];
            if (gm.is_self && gm.send_state == 1 && gm.msg_id.length() > 1 && gm.msg_id[0] == '_' && gm.msg_id[1] == 'p') { gm.msg_id = mid; gm.send_state = 2; break; }
        }
        InvalidateRect(g_group_canvas, NULL, TRUE); return;
    }
    // 2) 已读回执：房间里有人看过
    if (msg.find("[READ]") == 0) {
        for (size_t i = 0; i < g_group_messages.size(); i++) { if (g_group_messages[i].is_self && g_group_messages[i].send_state == 2) g_group_messages[i].send_state = 3; }
        InvalidateRect(g_group_canvas, NULL, TRUE); return;
    }
    // 3) 动作消息：[EMOTE]昵称|动作
    if (msg.find("[EMOTE]") == 0) {
        string body = msg.substr(7); size_t p = body.find('|');
        string who = (p == string::npos) ? string("") : body.substr(0, p);
        string act = (p == string::npos) ? body : body.substr(p + 1);
        add_group_message("系统", "* " + who + " " + act, false, true, false, RGB(130, 130, 140)); return;
    }
    // 4) 引用回复：[Q]id|qid|qsender|excerpt|nick|正文
    if (msg.find("[Q]") == 0) {
        string body = msg.substr(3); vector<string> f; size_t sp = 0;
        for (int k = 0; k < 5; k++) { size_t p = body.find('|', sp); if (p == string::npos) break; f.push_back(body.substr(sp, p - sp)); sp = p + 1; }
        if (f.size() == 5) {
            string mid = f[0], qs = f[2], qe = f[3], nk = f[4], rp = body.substr(sp);
            bool self = (nk == my_nickname);
            add_group_message(nk, rp, self, false, false, RGB(150, 150, 150), mid, qs, qe);
            if (!self) { flash_window(); if (!IsWindowVisible(g_hwnd)) show_balloon("新消息", nk + ": " + rp); mark_unread(); }
            return;
        }
    }
    // 5) 语音消息：[VOICE]秒数|字节数\n<wav 二进制>
    if (msg.find("[VOICE]") == 0) { voice_on_recv(msg); return; }
    // 6) v8.9.6 @所有人：[ATALL]id|昵称|正文
    if (msg.find("[ATALL]") == 0) {
        string body = msg.substr(7);
        size_t q1 = body.find('|');
        size_t q2 = (q1 == string::npos) ? string::npos : body.find('|', q1 + 1);
        if (q2 != string::npos) {
            string mid = body.substr(0, q1), nk = body.substr(q1 + 1, q2 - q1 - 1), tx = body.substr(q2 + 1);
            bool self = (nk == my_nickname);
            add_group_message(nk, "【@所有人】" + tx, self, false, false, RGB(255, 90, 90), mid);
            if (!self) { flash_window(); if (!IsWindowVisible(g_hwnd)) show_balloon("@所有人", nk + ": " + tx); mark_unread(); }
            return;
        }
    }
    // v8.9.6: 未知协议标签一律丢弃
    // 规则：方括号内全是 A-Z / 0-9 / _ 且至少含一个大写字母，就是协议标签而不是聊天内容
    // （正常消息是 "[时间戳数字]昵称: 正文"，方括号里只有数字，不会被误伤）
    if (!msg.empty() && msg[0] == '[') {
        size_t rb = msg.find("]");
        if (rb != string::npos && rb > 1 && rb <= 24) {
            bool tag_like = true, has_alpha = false;
            for (size_t k = 1; k < rb; k++) {
                char ch = msg[k];
                if (ch >= 'A' && ch <= 'Z') { has_alpha = true; continue; }
                if ((ch >= '0' && ch <= '9') || ch == '_') continue;
                tag_like = false; break;
            }
            if (tag_like && has_alpha) return;
        }
    }
    // ================= 5. 稳健解析：普通用户消息 vs 系统提示 =================
    string msg_id, rest;
    bool is_user_msg = false;
    // 5.1 尝试剥离 `[ID]` 前缀
    if (msg[0] == '[') {
        size_t rb = msg.find("]");
        if (rb != string::npos) {
            msg_id = msg.substr(1, rb - 1);
            rest = msg.substr(rb + 1);
            // 如果剥离后包含了 ": "，说明这确实是一条带 ID 的用户消息
            if (rest.find(": ") != string::npos) is_user_msg = true;
        }
    } else {
        // 如果完全不以 `[` 开头，只要含有 ": " 也是用户消息
        if (msg.find(": ") != string::npos) is_user_msg = true;
        rest = msg;
    }
    // 5.2 渲染用户消息
    if (is_user_msg) {
        size_t cp = rest.find(": ");
        string sender = rest.substr(0, cp);
        string content = rest.substr(cp + 2);
        bool is_self = (sender == my_nickname);
        add_group_message(sender, content, is_self, false, false, RGB(150, 150, 150), msg_id);
        if (!is_self) {
            flash_window();
            if (!IsWindowVisible(g_hwnd)) show_balloon("新消息", sender + ": " + content);
            mark_unread();
        }
        return;
    }
    // 5.3 如果不是用户消息，且以 `[` 开头，说明是纯系统提示
    if (msg.find("[") == 0) {
        add_group_message("系统", msg, false, true, false, RGB(80, 180, 80));
        return;
    }
    // 5.4 兜底：纯文本系统提示（如“欢迎进入大厅”）
    add_group_message("系统", msg, false, true, false, RGB(80, 180, 80));
}
// v8.9.5: 接收线程绑定到自己那条 socket，并且一旦 sock 被换掉就立刻退出。
// 旧版 recv_thread 读的是全局 sock：重连把 sock 指向新连接后，旧线程可能在极小窗口里
// 和新线程同时 recv 同一个 socket，一条消息被两边各读一半，表现为乱序或丢消息。
void recv_thread(SOCKET s) {
    while (running && connected && s == sock) {
        string msg = recv_msg_s(s);
        if (msg.empty()) break;
        lock_guard<mutex> lock(msg_mutex); msg_queue.push(msg);
    }
    // 只有“当前在用的这条连接”断了才报掉线；被重连替换掉的旧线程静默退出
    if (s == sock && running && connected) {
        connected = false;
        lock_guard<mutex> lock(msg_mutex); msg_queue.push("[系统] 与服务器断开连接");
        PostMessageA(g_hwnd, WM_SERVER_CLOSED, 0, 0);
    }
}
void heartbeat_thread(SOCKET s) { while (running && connected && s == sock) { Sleep(30000); if (connected && s == sock && sock != INVALID_SOCKET) send_msg("[PING]"); } }
void connect_thread_func(string ip, int port, string nick, string pwd) {
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET) { PostMessageA(g_hwnd, WM_USER + 100, 0, 0); return; }
    u_long mode = 1; ioctlsocket(sock, FIONBIO, &mode);
    struct sockaddr_in addr; addr.sin_family = AF_INET; addr.sin_port = htons(port); addr.sin_addr.s_addr = inet_addr(ip.c_str());
    connect(sock, (struct sockaddr*)&addr, sizeof(addr));
    fd_set fdw; FD_ZERO(&fdw); FD_SET(sock, &fdw); struct timeval tv = { 3, 0 };
    int result = select(0, NULL, &fdw, NULL, &tv);
    if (result <= 0) { closesocket(sock); sock = INVALID_SOCKET; PostMessageA(g_hwnd, WM_USER + 100, 0, 0); return; }
    mode = 0; ioctlsocket(sock, FIONBIO, &mode); { int sndt = 3000; setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&sndt, sizeof(sndt)); }
    string welcome = recv_msg();
    if (welcome != "[WELCOME]") { closesocket(sock); sock = INVALID_SOCKET; PostMessageA(g_hwnd, WM_USER + 100, 0, 0); return; }
    send_msg("0|" + nick + "|" + pwd);   // server password only; cloud account is bound after connecting
    string auth_result = recv_msg();
    if (auth_result.find("[AUTH_OK]") == 0) {
        if (auth_result.length() > 10) my_nickname = auth_result.substr(10);
        // v8.9.6: 上报协议版本。老服务端会把它当未知标签吞进自己的日志，不会广播，所以是安全的。
        send_msg("[HELLO]" + string(MY_VERSION));
        PostMessageA(g_hwnd, WM_USER + 101, 0, 0);
    }
    else if (auth_result.find("[AUTH_FAIL]") == 0) { string reason = auth_result.substr(11); closesocket(sock); sock = INVALID_SOCKET; char* reason_copy = new char[reason.length() + 1]; strcpy(reason_copy, reason.c_str()); PostMessageA(g_hwnd, WM_USER + 102, 0, (LPARAM)reason_copy); }
    else { closesocket(sock); sock = INVALID_SOCKET; PostMessageA(g_hwnd, WM_USER + 100, 0, 0); }
}
bool do_connect() {
    char nick[256], ip_port[256], pwd[256];
    GetWindowTextA(g_nick_edit, nick, 256); GetWindowTextA(g_ip_edit, ip_port, 256); GetWindowTextA(g_pwd_edit, pwd, 256);
    if (strlen(nick) == 0) { notice(g_hwnd, "提示", "请输入昵称", NOTICE_INFO); return false; }
    if (strlen(ip_port) == 0) strcpy(ip_port, "127.0.0.1:8888");
    my_nickname = nick; string ip = ip_port; int port = 8888; size_t c = ip.find(":");
    if (c != string::npos) { port = stoi(ip.substr(c + 1)); ip = ip.substr(0, c); }
    EnableWindow(g_conn_btn, FALSE); SetWindowTextA(g_status_label, "  连接中...");
    thread(connect_thread_func, ip, port, string(nick), string(pwd)).detach(); return true;
}
// ============ 账号弹窗动作 ============
static void acct_do_login(const string& nick, const string& pwd) {
    g_sync_nick = nick; g_sync_pwd = pwd;
    if (connected) {
        connected = false;
        if (sock != INVALID_SOCKET) { closesocket(sock); sock = INVALID_SOCKET; }
        Sleep(120);
    }
    SetWindowTextA(g_nick_edit, nick.c_str());
    SetWindowTextA(g_pwd_edit, pwd.c_str());
    do_connect();
}
static void acct_do_register(const string& nick, const string& pwd) {
    char ipp[256] = { 0 };
    GetWindowTextA(g_ip_edit, ipp, 256);
    string addr = (strlen(ipp) > 0) ? string(ipp) : string("127.0.0.1:8888");
    string ip = addr; int port = 8888;
    size_t c = ip.find(":");
    if (c != string::npos) { port = atoi(ip.substr(c + 1).c_str()); ip = ip.substr(0, c); }
    SetWindowTextA(g_status_label, "  正在注册...");
    thread(reg_thread_func, ip, port, nick, pwd).detach();
}
// ==================== cloud account dialog (v8.9.1) ====================
static HWND g_acct_dlg = NULL, g_ad_email = NULL, g_ad_pwd = NULL, g_ad_nick = NULL;
static bool  g_ad_done = false, g_ad_ok = false, g_ad_reg = false;
struct AcctEditSet { HWND h[16]; int n; };
static BOOL CALLBACK acct_collect_edit(HWND c, LPARAM lp) {
    char cls[64]; cls[0] = 0; GetClassNameA(c, cls, 64);
    if (_stricmp(cls, "Edit") == 0) {
        AcctEditSet* s = (AcctEditSet*)lp;
        if (s->n < 16) s->h[s->n++] = c;
    }
    return TRUE;
}
static void acct_read_fields(HWND dlg, char* e, char* pwd, char* n) {
    e[0] = 0; pwd[0] = 0; n[0] = 0;
    AcctEditSet s; s.n = 0;
    EnumChildWindows(dlg, acct_collect_edit, (LPARAM)&s);
    for (int i = 0; i < s.n; i++)
        for (int j = i + 1; j < s.n; j++) {
            RECT ri, rj; GetWindowRect(s.h[i], &ri); GetWindowRect(s.h[j], &rj);
            if (rj.top < ri.top) { HWND tmp = s.h[i]; s.h[i] = s.h[j]; s.h[j] = tmp; }
        }
    if (s.n > 0) GetWindowTextA(s.h[0], e, 256);
    if (s.n > 1) GetWindowTextA(s.h[1], pwd, 256);
    if (s.n > 2) GetWindowTextA(s.h[2], n, 256);
}
// 去掉首尾空白
static void acct_trim(char* s) {
    int len = (int)strlen(s), st = 0;
    while (st < len && (s[st] == ' ' || s[st] == '\t' || s[st] == '\r' || s[st] == '\n')) st++;
    while (len > st && (s[len-1] == ' ' || s[len-1] == '\t' || s[len-1] == '\r' || s[len-1] == '\n')) len--;
    memmove(s, s + st, len - st); s[len - st] = 0;
}
#define ACCT_W 460
#define ACCT_H 372
static HFONT g_acct_title_font = NULL, g_acct_sub_font = NULL, g_acct_label_font = NULL, g_acct_edit_font = NULL, g_acct_btn_font = NULL;
static HBRUSH g_acct_white_brush = NULL;
static void acct_create_fonts() {
    if (!g_acct_title_font) g_acct_title_font = CreateFontA(SC(19), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    if (!g_acct_sub_font) g_acct_sub_font = CreateFontA(SC(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    if (!g_acct_label_font) g_acct_label_font = CreateFontA(SC(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    if (!g_acct_edit_font) g_acct_edit_font = CreateFontA(SC(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    if (!g_acct_btn_font) g_acct_btn_font = CreateFontA(SC(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    if (!g_acct_white_brush) g_acct_white_brush = CreateSolidBrush(RGB(255, 255, 255));
}
static void acct_text(HDC hdc, HFONT f, COLORREF c, int x, int y, int w, int hgt, const char* s, UINT fmt) {
    HFONT old = (HFONT)SelectObject(hdc, f);
    SetTextColor(hdc, c); SetBkMode(hdc, TRANSPARENT);
    RECT r = { x, y, x + w, y + hgt };
    DrawTextA(hdc, s, -1, &r, fmt);
    SelectObject(hdc, old);
}
static int g_acct_mode = 0;   // 0 = 登录窗口, 1 = 注册窗口
static int g_ad_switch = -1;  // 切窗口请求（-1 无）
LRESULT CALLBACK AcctDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        acct_create_fonts();
        g_ad_nick = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, SC(106), SC(98), SC(330), SC(34), h, NULL, NULL, NULL);
        g_ad_pwd = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_PASSWORD | ES_AUTOHSCROLL, SC(106), SC(150), SC(330), SC(34), h, NULL, NULL, NULL);
        g_ad_email = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_PASSWORD | ES_AUTOHSCROLL, SC(106), SC(202), SC(330), SC(34), h, NULL, NULL, NULL);
        SendMessageA(g_ad_email, WM_SETFONT, (WPARAM)g_acct_edit_font, TRUE);
        SendMessageA(g_ad_pwd, WM_SETFONT, (WPARAM)g_acct_edit_font, TRUE);
        SendMessageA(g_ad_nick, WM_SETFONT, (WPARAM)g_acct_edit_font, TRUE);
        SendMessageA(g_ad_email, EM_SETLIMITTEXT, 200, 0);
        SendMessageA(g_ad_pwd, EM_SETLIMITTEXT, 200, 0);
        SendMessageA(g_ad_nick, EM_SETLIMITTEXT, 40, 0);
        SendMessageA(g_ad_email, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(SC(8), SC(8)));
        SendMessageA(g_ad_pwd, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(SC(8), SC(8)));
        SendMessageA(g_ad_nick, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(SC(8), SC(8)));
        CreateWindowExA(0, "BUTTON", "登录", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(38), SC(316), SC(152), SC(44), h, (HMENU)3101, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "注册", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(202), SC(316), SC(110), SC(44), h, (HMENU)3102, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "取消", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(324), SC(316), SC(112), SC(44), h, (HMENU)3103, NULL, NULL);
        create_dlg_close_btn(h, SC(ACCT_W), 3104);
        apply_dlg_rgn(h, SC(ACCT_W), SC(ACCT_H));
        if (g_acct_mode == 0) ShowWindow(g_ad_email, SW_HIDE);
        SetWindowTextA(h, g_acct_mode ? "注册账号" : "登录账号");
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        int w = rc.right;
        ThemeFull& st = g_themes_full[current_theme];
        draw_round_rect(hdc, 0, 0, w, SC(ACCT_H), SC(16), st.panel_bg, st.titlebar, true);
        draw_dlg_titlebar(hdc, w, g_acct_mode ? "注册账号" : "登录账号");
        acct_text(hdc, g_acct_sub_font, st.status_fg, SC(26), SC(56), SC(380), SC(20), g_acct_mode ? "新昵称在这里注册，注册后可在任意服务器登录" : "输入已注册的昵称和密码登录服务器", DT_LEFT | DT_SINGLELINE);
        acct_text(hdc, g_acct_label_font, st.normal_fg, SC(32), SC(110), SC(70), SC(26), "昵称", DT_LEFT | DT_SINGLELINE);
        acct_text(hdc, g_acct_label_font, st.normal_fg, SC(32), SC(162), SC(70), SC(26), "密码", DT_LEFT | DT_SINGLELINE);
        if (g_acct_mode) acct_text(hdc, g_acct_label_font, st.normal_fg, SC(32), SC(214), SC(88), SC(26), "确认密码", DT_LEFT | DT_SINGLELINE);
        int ys[3] = { SC(95), SC(147), SC(199) };
        int rows = g_acct_mode ? 3 : 2; for (int i = 0; i < rows; i++) draw_round_rect(hdc, SC(103), ys[i], SC(336), SC(40), SC(8), st.edit_bg, current_theme == 0 ? RGB(60, 70, 86) : RGB(203, 213, 225), true);
        acct_text(hdc, g_acct_sub_font, st.status_fg, SC(32), SC(258), SC(420), SC(22), g_acct_mode ? "注册：昵称 2-20 字，密码至少 3 位，两次密码要一致。" : "登录：用已注册的昵称和密码，登录后设置跟着账号走。", DT_LEFT | DT_SINGLELINE);
        acct_text(hdc, g_acct_sub_font, st.status_fg, SC(32), SC(278), SC(420), SC(22), g_acct_mode ? "已经有账号？点「返回登录」。" : "没有账号？点「去注册」新建一个。", DT_LEFT | DT_SINGLELINE);
        { HPEN pen = CreatePen(PS_SOLID, 1, current_theme == 0 ? RGB(48, 56, 70) : RGB(238, 242, 247)); HPEN op = (HPEN)SelectObject(hdc, pen);
          MoveToEx(hdc, SC(32), SC(306), NULL); LineTo(hdc, w - SC(32), SC(306)); SelectObject(hdc, op); DeleteObject(pen); }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)wp; ThemeFull& st = g_themes_full[current_theme];
        SetTextColor(dc, st.normal_fg); SetBkColor(dc, st.edit_bg);
        return (LRESULT)g_edit_bg;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp;
        if (!d) return 0;
        if (d->CtlID == 3104) {
            bool p2 = (d->itemState & ODS_SELECTED) != 0;
            RECT r2 = d->rcItem;
            HBRUSH hb2 = CreateSolidBrush(RGB(45, 104, 235)); FillRect(d->hDC, &r2, hb2); DeleteObject(hb2);
            draw_round_rect(d->hDC, r2.left, r2.top, r2.right - r2.left, r2.bottom - r2.top, SC(8), p2 ? RGB(29, 78, 216) : RGB(74, 128, 246), CLR_INVALID, true);
            acct_text(d->hDC, g_acct_title_font, RGB(255, 255, 255), r2.left, r2.top, r2.right - r2.left, r2.bottom - r2.top, "×", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            return 0;
        }
        bool primary = (d->CtlID == 3101);
        bool pressed = (d->itemState & ODS_SELECTED) != 0;
        RECT r = d->rcItem;
        int bw = r.right - r.left, bh = r.bottom - r.top;
        COLORREF bg, bd, tx; theme_flat_button_colors(primary, pressed, bg, bd, tx);
        fill_owner_button_base(d->hDC, r);
        draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(10), bg, bd, true);
        const char* label = (d->CtlID == 3101) ? (g_acct_mode ? "注册" : "登录") : (d->CtlID == 3102 ? (g_acct_mode ? "返回登录" : "去注册") : "取消");
        acct_text(d->hDC, g_acct_btn_font, tx, r.left, r.top + (pressed ? 1 : 0), bw, bh, label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { LOWORD(lp), HIWORD(lp) };
        if (pt.x >= SC(ACCT_W - 60) && pt.y <= SC(44)) return 0;
        if (pt.y < SC(52)) { ReleaseCapture(); SendMessageA(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); }
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT pt = { LOWORD(lp), HIWORD(lp) };
        if (pt.x >= SC(ACCT_W - 60) && pt.y <= SC(44)) { g_ad_ok = false; g_ad_done = true; DestroyWindow(h); }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 3102) { g_ad_switch = 1 - g_acct_mode; g_ad_ok = false; g_ad_done = true; DestroyWindow(h); return 0; }
        if (id == 3101) {
            char a1[256] = {0}, a2[256] = {0}, a3[256] = {0};
            acct_read_fields(h, a1, a2, a3);
            acct_trim(a1); acct_trim(a2); acct_trim(a3);
            if (strlen(a1) == 0) { notice(h, "提示", "昵称不能为空", NOTICE_INFO); return 0; }
            if (strlen(a2) < 3) { notice(h, "提示", "密码至少 3 位", NOTICE_INFO); return 0; }
            if (g_acct_mode == 1 && strcmp(a2, a3) != 0) { notice(h, "提示", "两次输入的密码不一致", NOTICE_INFO); return 0; }
            string nick = a1, pwd = a2;
            g_ad_ok = false; g_ad_done = true; DestroyWindow(h);
            if (g_acct_mode == 1) acct_do_register(nick, pwd); else acct_do_login(nick, pwd);
            return 0;
        }
        if (id == 3104) { g_ad_ok = false; g_ad_done = true; DestroyWindow(h); return 0; }
        if (id == 3103) { g_ad_ok = false; g_ad_done = true; DestroyWindow(h); return 0; }
        return 0;
    }
    case WM_CLOSE: g_ad_ok = false; g_ad_done = true; DestroyWindow(h); return 0;
    }
    return DefWindowProc(h, m, wp, lp);
}
void show_account_dialog_mode(HWND owner, int mode);
void show_account_dialog(HWND owner) { show_account_dialog_mode(owner, 0); }
void show_account_dialog_mode(HWND owner, int mode) {
    g_acct_mode = mode;
    WNDCLASSA wc = {};
    wc.lpfnWndProc = AcctDlgProc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = "AcctDlgV884";
    RegisterClassA(&wc);
    if (g_acct_dlg && IsWindow(g_acct_dlg)) { SetForegroundWindow(g_acct_dlg); return; }
    g_ad_done = false; g_ad_ok = false;
    RECT rc = {0, 0, 0, 0}; if (owner) GetWindowRect(owner, &rc);
    int dw = SC(ACCT_W), dh = SC(ACCT_H);
    int dx = (int)rc.left + (((rc.right - rc.left) > dw) ? (((rc.right - rc.left) - dw) / 2) : 20);
    int dy = (int)rc.top + (((rc.bottom - rc.top) > dh) ? (((rc.bottom - rc.top) - dh) / 2) : 20);
    g_acct_dlg = CreateWindowExA(WS_EX_TOOLWINDOW, "AcctDlgV884", "账号登录 / 注册",
                                 WS_POPUP | WS_CLIPCHILDREN, dx, dy, dw, dh,
                                 owner, NULL, GetModuleHandleA(NULL), NULL);
    if (!g_acct_dlg) return;
    ShowWindow(g_acct_dlg, SW_SHOW); SetForegroundWindow(g_acct_dlg);
    MSG msg;
    while (!g_ad_done && GetMessage(&msg, NULL, 0, 0)) {
        if (IsDialogMessage(g_acct_dlg, &msg)) continue;
        TranslateMessage(&msg); DispatchMessage(&msg);
    }
    g_acct_dlg = NULL;
    if (g_ad_switch >= 0) { int nm = g_ad_switch; g_ad_switch = -1; show_account_dialog_mode(owner, nm); return; }
    if (g_ad_ok) {
        if (!connected || sock == INVALID_SOCKET) {
            notice(owner, "提示", "请先连接到服务器，连上之后可以选择登录云端账号。", NOTICE_INFO);
            return;
        }
        g_account_register = g_ad_reg;
        if (g_ad_reg) send_msg("[BINDREG]" + g_acct_email + "|" + g_acct_pwd + "|" + g_acct_nick);
        else          send_msg("[BIND]" + g_acct_email + "|" + g_acct_pwd);
        SetWindowTextA(g_status_label, "  正在登录云端账号...");
    }
}
void quick_send() {
    if (!connected) return;
    char buf[4096]; GetWindowTextA(g_input, buf, 4096); string ms(buf);
    if (ms.empty()) return;
    // v8.9.9 编辑态：回车保存编辑，不发新消息
    if (!g_editing_msg_id.empty()) {
        if (ms == "/cancel" || ms == "/取消") {
            g_editing_msg_id.clear(); SetWindowTextA(g_input, ""); SetWindowTextA(g_status_label, "  已取消编辑"); return;
        }
        send_msg("[EDIT]" + g_editing_msg_id + "|" + ms);
        for (auto& m : g_group_messages) { if (m.msg_id == g_editing_msg_id) { m.content = ms; m.edited = true; m.segments = parse_markdown(ms); m.height_cached = false; break; } }
        g_editing_msg_id.clear(); SetWindowTextA(g_input, ""); SetWindowTextA(g_status_label, "  消息已编辑");
        recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE);
        return;
    }
    // ===== v8.9.5 快捷指令：全部在客户端本地解析 =====
    if (ms == "/clear" || ms == "/清屏") {
        g_group_messages.clear(); recalc_group_layout(); update_group_scrollbar();
        InvalidateRect(g_group_canvas, NULL, TRUE); SetWindowTextA(g_input, ""); return;
    }
    if (ms == "/help" || ms == "/帮助") {
        add_group_message("系统", "指令: /me 动作  /roll [上限]  /shrug  /w 昵称 内容  /clear；完整说明点主窗「帮助」按钮。", false, true, false, RGB(80, 160, 220));
        SetWindowTextA(g_input, ""); return;
    }
    if (ms == "/shrug") { ms = "ˉ\\_(ツ)_/ˉ"; }
    else if (ms.find("/me ") == 0) {
        string act = ms.substr(4);
        if (!act.empty()) { send_msg("[EMOTE]" + act); add_group_message("系统", "* " + string(my_nickname) + " " + act, false, true, false, RGB(130, 130, 140)); }
        SetWindowTextA(g_input, ""); return;
    }
    else if (ms == "/roll" || ms.find("/roll ") == 0) {
        int maxn = 100;
        if (ms.length() > 6) { int v = atoi(ms.c_str() + 6); if (v >= 2 && v <= 100000) maxn = v; }
        int val = (int)(rand() % maxn) + 1;
        string act = "掷出了 " + to_string(val) + " 点（1-" + to_string(maxn) + "）";
        send_msg("[EMOTE]" + act);
        add_group_message("系统", "* " + string(my_nickname) + " " + act, false, true, false, RGB(130, 130, 140));
        SetWindowTextA(g_input, ""); return;
    }
    if (g_input_history.empty() || g_input_history.back() != ms) { g_input_history.push_back(ms); if (g_input_history.size() > 100) g_input_history.erase(g_input_history.begin()); }
    g_history_pos = -1; g_draft.clear();
    if (ms.find("/w ") == 0) {
        send_msg(ms, true);
        size_t sp = ms.find(" ", 3);
        if (sp != string::npos) add_group_message("私聊", "[私聊] 我 -> " + ms.substr(3, sp - 3) + ": " + ms.substr(sp + 1), true, false, false, RGB(200, 120, 200));
        else add_group_message("系统", "[系统] 用法: /w 昵称 内容", false, true, false, RGB(255, 180, 0));
    } else if (!g_reply_id.empty()) {
        // v8.9.5 引用回复
        string qid = (g_reply_id == "local") ? string("0") : g_reply_id;
        string tmp = "_p" + to_string(++g_self_seq);
        send_msg("[QUOTE]" + qid + "|" + g_reply_sender + "|" + g_reply_excerpt + "|" + ms, true);
        add_group_message(my_nickname, ms, true, false, false, RGB(150, 150, 150), tmp, g_reply_sender, g_reply_excerpt);
        for (int i = (int)g_group_messages.size() - 1; i >= 0; --i) { if (g_group_messages[i].msg_id == tmp) { g_group_messages[i].send_state = 1; break; } }
        g_reply_id.clear(); g_reply_sender.clear(); g_reply_excerpt.clear();
        if (g_hwnd) InvalidateRect(g_hwnd, NULL, TRUE);
    } else {
        string tmp = "_p" + to_string(++g_self_seq);
        send_msg(ms, true);
        add_group_message(my_nickname, ms, true, false, false, RGB(150, 150, 150), tmp);
        for (int i = (int)g_group_messages.size() - 1; i >= 0; --i) { if (g_group_messages[i].msg_id == tmp) { g_group_messages[i].send_state = 1; break; } }
    }
    SetWindowTextA(g_input, "");
}
void send_file_by_path(const string& p) {
    if (!connected) return; ifstream check_file(p, ios::binary | ios::ate);
    if (!check_file.is_open()) { notice(g_hwnd, "错误", ("无法打开文件:\n" + p).c_str(), NOTICE_ERROR); return; }
    long long file_size = check_file.tellg(); check_file.close();
    if (file_size > MAX_FILE_SIZE) { notice(g_hwnd, "错误", "文件过大！最大5GB", NOTICE_ERROR); return; }
    string d = read_file(p); if (d.empty()) return;
    string nm = p; size_t ps = nm.find_last_of("\\/"); if (ps != string::npos) nm = nm.substr(ps + 1);
    if (d.length() < CHUNK_SIZE) {
        string pre = "[FILE]"; string l = nm; for (char& ch : l) ch = tolower(ch);
        if (l.find(".jpg") != string::npos || l.find(".png") != string::npos || l.find(".gif") != string::npos || l.find(".bmp") != string::npos) pre = "[IMAGE]";
        send_msg(pre + nm + "|" + to_string(d.length()) + "\n" + d); add_group_message("系统", "[系统] 已发送: " + nm, false, true, false, RGB(80, 160, 220)); return;
    }
    // 稳定 ID：同名同大小文件重发时可命中服务器残留会话，从断点继续
    string file_id = string(my_nickname) + "_" + nm + "_" + to_string((long long)d.length());
    for (size_t i = 0; i < file_id.length(); i++) {
        if (file_id[i] == '|' || file_id[i] == '\n' || file_id[i] == '\r' || file_id[i] == '[' || file_id[i] == ']') file_id[i] = '_';
    }
    g_upload_files[file_id] = p; register_media_path(nm, p);
    add_group_message("系统", "[系统] 开始上传: " + nm + " (" + to_string(d.length()/1024) + " KB)", false, true, false, RGB(80, 160, 220));
    thread([file_id, d, nm]() {
        int total_chunks = (d.length() + CHUNK_SIZE - 1) / CHUNK_SIZE;
        long long offset = 0;
        {
            { lock_guard<mutex> lk(g_up_mutex); g_up_ack.erase(file_id); g_up_nack.erase(file_id); }
            send_msg("[UPLOAD_QUERY]" + file_id);
            unique_lock<mutex> lk(g_up_mutex);
            g_up_cv.wait_for(lk, chrono::seconds(2), [&]() { return g_up_ack.count(file_id) > 0 || g_up_nack.count(file_id) > 0; });
            if (g_up_ack.count(file_id) > 0) offset = g_up_ack[file_id];
            g_up_ack.erase(file_id); g_up_nack.erase(file_id);
        }
        if (offset > 0 && offset < (long long)d.length()) {
            add_group_message("系统", "[系统] 检测到未完成的上传，从 " + to_string(offset / 1024) + " KB 处续传: " + nm, false, true, false, RGB(80, 160, 220));
        } else {
            offset = 0;
            send_msg("[UPLOAD_START]" + file_id + "|" + nm + "|" + to_string(d.length()));
        }
        int start_chunk = (int)(offset / CHUNK_SIZE);
        for (int i = start_chunk; i < total_chunks; i++) {
            int off = i * CHUNK_SIZE, len = min(CHUNK_SIZE, (int)d.length() - off);
            send_msg("[UPLOAD_CHUNK]" + file_id + "|" + to_string(i) + "|" + to_string(len) + "\n" + d.substr(off, len)); Sleep(5);
        }
        send_msg("[UPLOAD_END]" + file_id);
    }).detach();
}
void send_file() {
    if (!connected) return;
    OPENFILENAMEA ofn = {}; char fn[MAX_PATH] = "";
    ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = g_hwnd; ofn.lpstrFilter = "所有文件\0*.*\0"; ofn.lpstrFile = fn;
    ofn.nMaxFile = MAX_PATH; ofn.Flags = OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER;
    if (GetOpenFileNameA(&ofn)) {
        string first(fn);
        if (fn[first.length() + 1] == '\0') send_file_by_path(first);
        else { string dir = first; char* p = fn + dir.length() + 1; while (*p) { string name(p); send_file_by_path(dir + "\\" + name); p += name.length() + 1; } }
    }
}
// ==================== v8.9.1 媒体预览：图片 / 视频 / 音乐 ====================
map<string, string> g_media_path;
void register_media_path(const string& name, const string& full) { if (!name.empty() && !full.empty()) g_media_path[name] = full; }
string media_lookup(const string& name) {
    map<string, string>::iterator it = g_media_path.find(name);
    if (it != g_media_path.end() && GetFileAttributesA(it->second.c_str()) != INVALID_FILE_ATTRIBUTES) return it->second;
    string p = save_folder + name;
    if (GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES) return p;
    return "";
}
static string file_ext_lower(const string& p) {
    size_t d = p.find_last_of('.');
    if (d == string::npos) return "";
    string e = p.substr(d + 1);
    for (size_t i = 0; i < e.size(); i++) e[i] = (char)tolower((unsigned char)e[i]);
    return e;
}
int media_kind(const string& p) {
    string e = file_ext_lower(p);
    if (e == "png" || e == "jpg" || e == "jpeg" || e == "bmp" || e == "gif" || e == "webp" || e == "tif" || e == "tiff" || e == "ico") return 1;
    if (e == "mp4" || e == "m4v" || e == "avi" || e == "mkv" || e == "mov" || e == "wmv" || e == "flv" || e == "mpg" || e == "mpeg" || e == "ts" || e == "webm" || e == "rmvb" || e == "3gp") return 2;
    if (e == "mp3" || e == "wav" || e == "m4a" || e == "aac" || e == "flac" || e == "ogg" || e == "wma" || e == "ape" || e == "mid" || e == "midi" || e == "amr" || e == "opus") return 3;
    return 0;
}
static wstring to_wide_path(const string& s) {
    wstring w;
    if (s.empty()) return w;
    int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, NULL, 0);
    if (n <= 1) return w;
    w.resize(n - 1);
    MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, &w[0], n);
    return w;
}
ULONG_PTR g_gdiplus_token = 0;
static void gdiplus_begin() { if (!g_gdiplus_token) { Gdiplus::GdiplusStartupInput in; Gdiplus::GdiplusStartup(&g_gdiplus_token, &in, NULL); } }
static void gdiplus_end() { if (g_gdiplus_token) { Gdiplus::GdiplusShutdown(g_gdiplus_token); g_gdiplus_token = 0; } }
static void open_with_shell(const string& path) { ShellExecuteA(NULL, "open", path.c_str(), NULL, NULL, SW_SHOWNORMAL); }
namespace GP = Gdiplus;
#define WF(s) (W8(s).c_str())
static wstring W8(const char* s) { return to_wide_path(string(s)); }
static GP::Color gc(COLORREF c, BYTE a = 255) {
    return GP::Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}
static void gp_round(GP::Graphics& g, GP::RectF r, float rad, GP::Color fill, GP::Color line, bool has_line) {
    GP::GraphicsPath p;
    float d = rad * 2;
    if (d > r.Width) d = r.Width;
    if (d > r.Height) d = r.Height;
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    p.CloseFigure();
    GP::SolidBrush br(fill);
    g.FillPath(&br, &p);
    if (has_line) { GP::Pen pen(line, 1.0f); g.DrawPath(&pen, &p); }
}
// align: 0 左 1 中 2 右
static void gp_text(GP::Graphics& g, const wstring& s, GP::RectF r, int px, GP::Color col, bool bold, int align, bool ellipsis = true) {
    if (s.empty()) return;
    GP::FontFamily fam(L"Microsoft YaHei");
    GP::Font font(&fam, (float)px, bold ? GP::FontStyleBold : GP::FontStyleRegular, GP::UnitPixel);
    GP::StringFormat fmt;
    fmt.SetAlignment(align == 1 ? GP::StringAlignmentCenter : (align == 2 ? GP::StringAlignmentFar : GP::StringAlignmentNear));
    fmt.SetLineAlignment(GP::StringAlignmentCenter);
    fmt.SetFormatFlags(GP::StringFormatFlagsNoWrap);
    if (ellipsis) fmt.SetTrimming(GP::StringTrimmingEllipsisCharacter);
    GP::SolidBrush br(col);
    g.DrawString(s.c_str(), -1, &font, r, &fmt, &br);
}
// 统一的深色界面配色
#define MC_BG        RGB(20, 22, 27)
#define MC_BAR       RGB(33, 36, 43)
#define MC_LINE      RGB(56, 61, 72)
#define MC_TEXT      RGB(232, 236, 243)
#define MC_MUTED     RGB(150, 158, 172)
#define MC_ACCENT    RGB(59, 130, 246)
#define MC_HOVER     RGB(52, 57, 68)
#define MC_PRESS     RGB(28, 31, 38)
#define MC_DANGER    RGB(211, 66, 71)
static void mp_fmt_time(double sec, wchar_t* buf, int n) {
    if (sec < 0 || sec > 360000) sec = 0;
    int total = (int)(sec + 0.5);
    int hh = total / 3600, mm = (total / 60) % 60, ss = total % 60;
    if (hh > 0) StringCchPrintfW(buf, n, L"%d:%02d:%02d", hh, mm, ss);
    else StringCchPrintfW(buf, n, L"%02d:%02d", mm, ss);
}
// 绘制按钮底：悬停 / 按下 / 危险（关闭）
static void gp_icon_plus(GP::Graphics& g, GP::RectF r, GP::Color c, bool minus) {
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2, half = r.Height * 0.28f;
    GP::Pen pen(c, 1.6f);
    g.DrawLine(&pen, cx - half, cy, cx + half, cy);
    if (!minus) g.DrawLine(&pen, cx, cy - half, cx, cy + half);
}
static void gp_icon_close(GP::Graphics& g, GP::RectF r, GP::Color c) {
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2, half = r.Height * 0.26f;
    GP::Pen pen(c, 1.6f);
    g.DrawLine(&pen, cx - half, cy - half, cx + half, cy + half);
    g.DrawLine(&pen, cx + half, cy - half, cx - half, cy + half);
}
static void gp_icon_play(GP::Graphics& g, GP::RectF r, GP::Color c) {
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2, s = r.Height * 0.30f;
    GP::PointF pts[3] = { GP::PointF(cx - s * 0.75f, cy - s), GP::PointF(cx + s * 0.95f, cy), GP::PointF(cx - s * 0.75f, cy + s) };
    GP::SolidBrush br(c);
    g.FillPolygon(&br, pts, 3);
}
static void gp_icon_pause(GP::Graphics& g, GP::RectF r, GP::Color c) {
    float w = r.Height * 0.16f, h = r.Height * 0.62f;
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2;
    GP::SolidBrush br(c);
    g.FillRectangle(&br, cx - w * 1.5f - w / 2, cy - h / 2, w, h);
    g.FillRectangle(&br, cx + w * 1.5f - w / 2, cy - h / 2, w, h);
}
static void gp_icon_stop(GP::Graphics& g, GP::RectF r, GP::Color c) {
    float s = r.Height * 0.30f;
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2;
    GP::SolidBrush br(c);
    g.FillRectangle(&br, cx - s, cy - s, s * 2, s * 2);
}
static void gp_icon_note(GP::Graphics& g, GP::RectF r, GP::Color c) {
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2;
    float s = r.Height * 0.26f;
    GP::SolidBrush br(c);
    g.FillEllipse(&br, cx - s * 1.15f, cy + s * 0.55f, s * 1.5f, s * 1.1f);
    GP::Pen pen(c, 2.0f);
    g.DrawLine(&pen, cx + s * 0.15f, cy - s * 1.35f, cx + s * 0.15f, cy + s * 1.0f);
    g.DrawLine(&pen, cx + s * 0.15f, cy - s * 1.35f, cx + s * 1.35f, cy - s * 1.72f);
}
// ================== 图片查看器 v2 ==================
#define IMG_CLASS "ImgViewV890b"
#define IMG_W 980
#define IMG_H 740
#define IMG_TB 44
#define IMG_SB 28
struct ImgState {
    GP::Image* img; int iw, ih;
    double zoom; bool fit;
    int ox, oy;
    string name; wstring wname;
    HWND h;
    bool dragging; int drag_x, drag_y, ox0, oy0;
    bool btn_down;
    int hot, pressed;
    DWORD born;
    int cw, ch;
};
static ImgState* g_img = NULL;
static void img_layout_rects(ImgState* s, int cw, int ch, RECT* area, GP::RectF* btn, int n) {
    RECT body = { 0, SC(IMG_TB), cw, ch - SC(IMG_SB) };
    if (body.bottom < body.top + SC(60)) body.bottom = body.top + SC(60);
    *area = body;
    int bh = SC(30), gap = SC(8);
    int w_fit = SC(62), w_11 = SC(52), w_minus = SC(36), w_plus = SC(36), w_close = SC(34);
    int total = w_fit + w_11 + w_minus + w_plus + w_close + gap * 4;
    int x = cw - SC(14) - total;
    int y = SC(7);
    int ws[5] = { w_fit, w_11, w_minus, w_plus, w_close };
    for (int i = 0; i < 5; i++) {
        btn[i] = GP::RectF((float)x, (float)y, (float)ws[i], (float)bh);
        x += ws[i] + gap;
    }
}
static int img_hit(ImgState* s, POINT pt) {
    RECT area; GP::RectF btn[5];
    img_layout_rects(s, s->cw, s->ch, &area, btn, 5);
    for (int i = 0; i < 5; i++) {
        if (pt.x >= btn[i].X && pt.x <= btn[i].X + btn[i].Width && pt.y >= btn[i].Y && pt.y <= btn[i].Y + btn[i].Height) return i;
    }
    return -1;
}
static void img_fit_zoom(ImgState* s) {
    if (!s || s->iw <= 0 || s->ih <= 0) return;
    RECT area; GP::RectF b[5];
    img_layout_rects(s, s->cw, s->ch, &area, b, 5);
    double avail_w = area.right - area.left - SC(24);
    double avail_h = area.bottom - area.top - SC(24);
    if (avail_w < 20) avail_w = 20;
    if (avail_h < 20) avail_h = 20;
    double z = avail_w / s->iw;
    double z2 = avail_h / s->ih;
    if (z2 < z) z = z2;
    if (z > 1.0) z = 1.0;
    if (z < 0.02) z = 0.02;
    s->zoom = z;
    s->ox = 0;
    s->oy = 0;
}
static void img_clamp_offset(ImgState* s) {
    if (!s || s->iw <= 0) return;
    RECT area; GP::RectF b[5];
    img_layout_rects(s, s->cw, s->ch, &area, b, 5);
    int aw = area.right - area.left, ah = area.bottom - area.top;
    int dw = (int)(s->iw * s->zoom), dh = (int)(s->ih * s->zoom);
    int maxx = (dw + aw) / 2 - SC(80);
    int maxy = (dh + ah) / 2 - SC(60);
    if (maxx < 0) maxx = 0;
    if (maxy < 0) maxy = 0;
    if (s->ox > maxx) s->ox = maxx;
    if (s->ox < -maxx) s->ox = -maxx;
    if (s->oy > maxy) s->oy = maxy;
    if (s->oy < -maxy) s->oy = -maxy;
}
static void img_update_title(ImgState* s) {
    if (!s || !s->h) return;
    img_clamp_offset(s);
    wchar_t t[512];
    StringCchPrintfW(t, 512, WF("图片预览 · %s  （%d × %d，%.0f%%）"), s->wname.c_str(), s->iw, s->ih, s->zoom * 100);
    SetWindowTextW(s->h, t);
}
// ================== 查看器主题（跟随主界面主题） ==================
static COLORREF tv_mix(COLORREF a, COLORREF b, int pa) {
    int pb = 100 - pa;
    if (pa < 0) pa = 0; if (pa > 100) pa = 100; pb = 100 - pa;
    return RGB((GetRValue(a) * pa + GetRValue(b) * pb) / 100,
               (GetGValue(a) * pa + GetGValue(b) * pb) / 100,
               (GetBValue(a) * pa + GetBValue(b) * pb) / 100);
}
static ThemeFull& tv_th() { return g_themes_full[current_theme]; }
static COLORREF tv_body()   { return tv_th().bg; }
static COLORREF tv_panel()  { return tv_th().panel_bg; }
static COLORREF tv_bar()    { return tv_th().titlebar; }
static COLORREF tv_barfg()  { return tv_th().titlebar_fg; }
static COLORREF tv_text()   { return tv_th().edit_fg; }
static COLORREF tv_muted()  { return tv_th().status_fg; }
static COLORREF tv_accent() { return tv_th().bubble_self; }
static COLORREF tv_line()   { return tv_mix(tv_text(), tv_panel(), 16); }
static COLORREF tv_onbar(int pa) { return tv_mix(tv_barfg(), tv_bar(), pa); }
// 标题栏里的半透明胶囊按钮（适应 / 1:1）
static void tv_pill(GP::Graphics& g, GP::RectF r, bool hot, bool press) {
    int a = press ? 135 : (hot ? 95 : 48);
    gp_round(g, r, (float)SC(6), gc(RGB(255, 255, 255), (BYTE)a), gc(RGB(255, 255, 255), (BYTE)(hot ? 190 : 110)), true);
}
// 标题栏里的图标按钮底
static void tv_glyph_bg(GP::Graphics& g, GP::RectF r, bool hot, bool press) {
    if (press) gp_round(g, r, (float)SC(6), gc(RGB(255, 255, 255), 115), gc(0, 0), false);
    else if (hot) gp_round(g, r, (float)SC(6), gc(RGB(255, 255, 255), 60), gc(0, 0), false);
}
// 让预览窗也带 Win11 圆角（老系统上调用失败就直接忽略）
static void round_corner_window(HWND h) {
    typedef HRESULT (WINAPI* FnDwmAttr)(HWND, DWORD, LPCVOID, DWORD);
    static FnDwmAttr fn = (FnDwmAttr)GetProcAddress(LoadLibraryA("dwmapi.dll"), "DwmSetWindowAttribute");
    if (!fn) return;
    DWORD pref = 2; // DWMWCP_ROUND
    fn(h, (DWORD)33, &pref, sizeof(pref));
}
// 通用按钮底（跟随主题）
static void gp_btn_bg(GP::Graphics& g, GP::RectF r, bool hot, bool press, bool danger) {
    COLORREF fill = tv_mix(tv_text(), tv_panel(), 7);
    COLORREF line = tv_line();
    if (hot) fill = tv_mix(tv_accent(), fill, 14);
    if (press) fill = tv_mix(tv_accent(), fill, 28);
    if (danger && (hot || press)) { fill = RGB(211, 66, 71); line = fill; }
    gp_round(g, r, (float)SC(7), gc(fill, 255), gc(line, 255), true);
}
static void img_paint(HWND h) {
    if (!g_img) return;
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(h, &ps);
    RECT rc; GetClientRect(h, &rc);
    int w = rc.right, hgt = rc.bottom;
    if (w <= 0 || hgt <= 0) { EndPaint(h, &ps); return; }
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, hgt);
    HBITMAP oldb = (HBITMAP)SelectObject(mem, bmp);
    {
        GP::Graphics g(mem);
        g.SetSmoothingMode(GP::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(GP::TextRenderingHintClearTypeGridFit);
        g.SetInterpolationMode(GP::InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(GP::PixelOffsetModeHighQuality);
        RECT area; GP::RectF btn[5];
        img_layout_rects(g_img, w, hgt, &area, btn, 5);
        // 窗口底（与主界面同色）
        GP::SolidBrush bgb(gc(tv_body()));
        g.FillRectangle(&bgb, 0, 0, w, hgt);
        // 画布：一张柔和的浅色纸面，图片落在上面
        GP::RectF canvas((float)area.left + (float)SC(10), (float)area.top + (float)SC(8),
                         (float)(area.right - area.left) - (float)SC(20),
                         (float)(area.bottom - area.top) - (float)SC(16));
        if (canvas.Width > (float)SC(40) && canvas.Height > (float)SC(40)) {
            gp_round(g, canvas, (float)SC(12), gc(tv_panel(), 255), gc(tv_line(), 255), true);
        }
        // 图片
        if (g_img->img && g_img->iw > 0) {
            int dw = (int)(g_img->iw * g_img->zoom);
            int dh = (int)(g_img->ih * g_img->zoom);
            if (dw < 1) dw = 1;
            if (dh < 1) dh = 1;
            int ax = area.left, ay = area.top, aw = area.right - area.left, ah = area.bottom - area.top;
            int x = ax + (aw - dw) / 2 + g_img->ox;
            int y = ay + (ah - dh) / 2 + g_img->oy;
            GP::SolidBrush sh1(gc(RGB(46, 52, 66), 30));
            g.FillRectangle(&sh1, (float)(x + SC(2)), (float)(y + SC(6)), (float)dw, (float)dh);
            GP::SolidBrush sh2(gc(RGB(46, 52, 66), 20));
            g.FillRectangle(&sh2, (float)(x + SC(1)), (float)(y + SC(3)), (float)dw, (float)dh);
            g.DrawImage(g_img->img, x, y, dw, dh);
            GP::Pen frame(gc(tv_line(), 255), 1.0f);
            g.DrawRectangle(&frame, (float)(x - 1), (float)(y - 1), (float)(dw + 1), (float)(dh + 1));
        }
        // 标题栏（和主窗口同一套蓝底白字）
        GP::SolidBrush tbg(gc(tv_bar()));
        g.FillRectangle(&tbg, 0, 0, w, SC(IMG_TB));
        GP::RectF tr((float)SC(16), 0, (float)(btn[0].X - SC(16) - SC(14)), (float)SC(IMG_TB));
        gp_text(g, W8("图片预览"), tr, SC(13), gc(tv_barfg()), true, 0, false);
        float tx = SC(16) + (float)SC(13) * 4.35f;
        gp_text(g, g_img->wname, GP::RectF(tx, 0, (float)(btn[0].X - tx - SC(14)), (float)SC(IMG_TB)), SC(12), gc(tv_onbar(58)), false, 0, true);
        // 按钮
        for (int i = 0; i < 5; i++) {
            bool hot = (g_img->hot == i), press = (g_img->pressed == i);
            bool danger = (i == 4);
            if (i < 2) {
                tv_pill(g, btn[i], hot, press);
                bool act = (i == 0 && g_img->fit) || (i == 1 && !g_img->fit && fabs(g_img->zoom - 1.0) < 1e-6);
                wstring lb = (i == 0) ? W8("适应") : L"1:1";
                gp_text(g, lb, btn[i], SC(12), gc(tv_barfg(), act ? (BYTE)255 : (BYTE)186), act, 1, false);
            } else {
                if (danger && (hot || press)) gp_round(g, btn[i], (float)SC(6), gc(RGB(211, 66, 71)), gc(0, 0), false);
                else tv_glyph_bg(g, btn[i], hot, press);
                GP::Color ic = gc(RGB(255, 255, 255), 240);
                if (i == 2) gp_icon_plus(g, btn[i], ic, true);
                else if (i == 3) gp_icon_plus(g, btn[i], ic, false);
                else gp_icon_close(g, btn[i], ic);
            }
        }
        // 状态栏
        GP::Pen ln(gc(tv_line(), 255), 1.0f);
        g.DrawLine(&ln, 0.0f, (float)(hgt - SC(IMG_SB)), (float)w, (float)(hgt - SC(IMG_SB)));
        wchar_t left[256];
        StringCchPrintfW(left, 256, WF("%d × %d    %.0f%%    %s"), g_img->iw, g_img->ih, g_img->zoom * 100, g_img->fit ? W8("适应窗口").c_str() : W8("原始比例/自由缩放").c_str());
        GP::RectF sl((float)SC(16), (float)(hgt - SC(IMG_SB)), (float)(w / 2), (float)SC(IMG_SB));
        gp_text(g, left, sl, SC(11), gc(tv_muted()), false, 0, false);
        GP::RectF sr((float)(w / 2), (float)(hgt - SC(IMG_SB)), (float)(w / 2 - SC(16)), (float)SC(IMG_SB));
        gp_text(g, W8("滚轮缩放 · 按住拖动 · 单击切换 · Esc 关闭"), sr, SC(11), gc(tv_muted()), false, 2, false);
    }
    BitBlt(hdc, 0, 0, w, hgt, mem, 0, 0, SRCCOPY);
    SelectObject(mem, oldb); DeleteObject(bmp); DeleteDC(mem);
    EndPaint(h, &ps);
}
static LRESULT CALLBACK ImgViewProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        g_img->h = h;
        RECT rc; GetClientRect(h, &rc);
        g_img->cw = rc.right; g_img->ch = rc.bottom;
        g_img->born = GetTickCount();
        g_img->hot = -1; g_img->pressed = -1;
        img_fit_zoom(g_img);
        img_update_title(g_img);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: img_paint(h); return 0;
    case WM_NCCALCSIZE: { if (wp) return 0; break; }
    case WM_NCHITTEST: {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ScreenToClient(h, &pt);
        RECT rc; GetClientRect(h, &rc);
        int b = SC(8);
        bool L = pt.x < b, R = pt.x >= rc.right - b, T = pt.y < b, B = pt.y >= rc.bottom - b;
        if (T && L) return HTTOPLEFT;
        if (T && R) return HTTOPRIGHT;
        if (B && L) return HTBOTTOMLEFT;
        if (B && R) return HTBOTTOMRIGHT;
        if (L) return HTLEFT;
        if (R) return HTRIGHT;
        if (T) return HTTOP;
        if (B) return HTBOTTOM;
        if (pt.y < SC(IMG_TB) && g_img) return (img_hit(g_img, pt) >= 0) ? HTCLIENT : HTCAPTION;
        return HTCLIENT;
    }
    case WM_SIZE: {
        if (!g_img) return 0;
        g_img->cw = LOWORD(lp); g_img->ch = HIWORD(lp);
        if (g_img->fit) img_fit_zoom(g_img);
        img_update_title(g_img);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (!g_img) return 0;
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (g_img->dragging) {
            g_img->ox = g_img->ox0 + (pt.x - g_img->drag_x);
            g_img->oy = g_img->oy0 + (pt.y - g_img->drag_y);
            img_clamp_offset(g_img);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        int hit = img_hit(g_img, pt);
        if (hit != g_img->hot) {
            g_img->hot = hit;
            SetCursor(LoadCursor(NULL, hit >= 0 ? IDC_HAND : (g_img->zoom > 1.0 ? IDC_SIZEALL : IDC_ARROW)));
            InvalidateRect(h, NULL, FALSE);
        } else {
            SetCursor(LoadCursor(NULL, hit >= 0 ? IDC_HAND : (g_img->zoom > 1.0 ? IDC_SIZEALL : IDC_ARROW)));
        }
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE:
        if (g_img) { g_img->hot = -1; InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_LBUTTONDOWN: {
        if (!g_img) return 0;
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        int hit = img_hit(g_img, pt);
        if (hit >= 0) { g_img->pressed = hit; SetCapture(h); InvalidateRect(h, NULL, FALSE); return 0; }
        if (pt.y < SC(IMG_TB)) {
            ReleaseCapture();
            SendMessageA(h, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        }
        g_img->btn_down = true;
        g_img->drag_x = pt.x; g_img->drag_y = pt.y;
        g_img->ox0 = g_img->ox; g_img->oy0 = g_img->oy;
        g_img->dragging = true;
        SetCapture(h);
        SetCursor(LoadCursor(NULL, IDC_SIZEALL));
        return 0;
    }
    case WM_LBUTTONUP: {
        if (!g_img) return 0;
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (GetCapture() == h) ReleaseCapture();
        if (g_img->pressed >= 0) {
            int hit = img_hit(g_img, pt);
            int press = g_img->pressed;
            g_img->pressed = -1;
            if (hit == press) {
                if (press == 0) { g_img->fit = true; img_fit_zoom(g_img); }
                else if (press == 1) { g_img->fit = false; g_img->zoom = 1.0; g_img->ox = g_img->oy = 0; }
                else if (press == 2) {
                    g_img->fit = false;
                    g_img->zoom /= 1.25; if (g_img->zoom < 0.02) g_img->zoom = 0.02;
                } else if (press == 3) {
                    g_img->fit = false;
                    g_img->zoom *= 1.25; if (g_img->zoom > 16.0) g_img->zoom = 16.0;
                } else if (press == 4) {
                    DestroyWindow(h);
                    return 0;
                }
                img_update_title(g_img);
            }
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        bool was_drag = g_img->btn_down;
        g_img->dragging = false;
        bool moved = abs(pt.x - g_img->drag_x) >= 4 || abs(pt.y - g_img->drag_y) >= 4;
        g_img->btn_down = false;
        // 双击打开时尾随的松开事件不应触发切换
        if (was_drag && !moved && GetTickCount() - g_img->born > 250 && pt.y > SC(IMG_TB)) {
            g_img->fit = !g_img->fit;
            if (g_img->fit) img_fit_zoom(g_img);
            else { g_img->zoom = 1.0; g_img->ox = g_img->oy = 0; }
            img_update_title(g_img);
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (!g_img || !g_img->img) return 0;
        POINT sp = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(h, &sp);
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        double oldz = g_img->zoom;
        double nz = g_img->zoom * (delta > 0 ? 1.18 : (1.0 / 1.18));
        if (nz < 0.02) nz = 0.02;
        if (nz > 16.0) nz = 16.0;
        g_img->fit = false;
        g_img->zoom = nz;
        if (oldz > 0) {
            // 以光标为锚点缩放
            double k = nz / oldz;
            g_img->ox = (int)((g_img->ox - (sp.x - g_img->cw / 2)) * k + (sp.x - g_img->cw / 2));
            g_img->oy = (int)((g_img->oy - (sp.y - (SC(IMG_TB) + (g_img->ch - SC(IMG_SB) - SC(IMG_TB)) / 2))) * k
                              + (sp.y - (SC(IMG_TB) + (g_img->ch - SC(IMG_SB) - SC(IMG_TB)) / 2)));
        }
        img_update_title(g_img);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_KEYDOWN: {
        if (!g_img) return 0;
        if (wp == VK_ESCAPE) { DestroyWindow(h); return 0; }
        if (wp == VK_ADD || wp == VK_OEM_PLUS) { g_img->fit = false; g_img->zoom *= 1.25; if (g_img->zoom > 16.0) g_img->zoom = 16.0; img_update_title(g_img); InvalidateRect(h, NULL, FALSE); }
        if (wp == VK_SUBTRACT || wp == VK_OEM_MINUS) { g_img->fit = false; g_img->zoom /= 1.25; if (g_img->zoom < 0.02) g_img->zoom = 0.02; img_update_title(g_img); InvalidateRect(h, NULL, FALSE); }
        if (wp == '0') { g_img->fit = false; g_img->zoom = 1.0; g_img->ox = g_img->oy = 0; img_update_title(g_img); InvalidateRect(h, NULL, FALSE); }
        if (wp == 'F') { g_img->fit = true; img_fit_zoom(g_img); img_update_title(g_img); InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY:
        if (g_img) {
            if (g_img->img) { delete g_img->img; g_img->img = NULL; }
            delete g_img; g_img = NULL;
        }
        return 0;
    }
    return DefWindowProc(h, m, wp, lp);
}
// ================== WIC 兜底解码（WebP / HEIC / AVIF / 16bit PNG 等） ==================
static const GUID kCLSID_WICImagingFactory2 = { 0xcacaf262, 0x9370, 0x4615, { 0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a } };
static const GUID kGUID_PF32BGRA = { 0x6fddc324, 0x4e03, 0x4bfe, { 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0f } };
static GP::Image* wic_load_image(const wstring& path) {
    static bool com_ready = false;
    if (!com_ready) { CoInitializeEx(NULL, COINIT_APARTMENTTHREADED); com_ready = true; }
    IWICImagingFactory* fac = NULL;
    if (FAILED(CoCreateInstance(kCLSID_WICImagingFactory2, NULL, CLSCTX_INPROC_SERVER, kCLSID_WICImagingFactory2, (void**)&fac)) || !fac) return NULL;
    IWICBitmapDecoder* dec = NULL;
    IWICBitmapFrameDecode* fr = NULL;
    IWICFormatConverter* cv = NULL;
    GP::Image* out = NULL;
    if (SUCCEEDED(fac->CreateDecoderFromFilename(path.c_str(), NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec)) && dec &&
        SUCCEEDED(dec->GetFrame(0, &fr)) && fr) {
        UINT iw = 0, ih = 0;
        if (SUCCEEDED(fr->GetSize(&iw, &ih)) && iw > 0 && ih > 0 && iw <= 20000 && ih <= 20000) {
            if (SUCCEEDED(fac->CreateFormatConverter(&cv)) && cv) {
                if (SUCCEEDED(cv->Initialize(fr, kGUID_PF32BGRA, WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom))) {
                    UINT stride = iw * 4, size = stride * ih;
                    BYTE* buf = new BYTE[size];
                    if (SUCCEEDED(cv->CopyPixels(NULL, stride, size, buf))) {
                        GP::Bitmap* bmp = new GP::Bitmap((INT)iw, (INT)ih, PixelFormat32bppARGB);
                        GP::Rect rr(0, 0, (INT)iw, (INT)ih);
                        GP::BitmapData bd;
                        if (bmp->LockBits(&rr, GP::ImageLockModeWrite, PixelFormat32bppARGB, &bd) == GP::Ok) {
                            for (UINT y = 0; y < ih; y++) memcpy((BYTE*)bd.Scan0 + (size_t)y * bd.Stride, buf + (size_t)y * stride, stride);
                            bmp->UnlockBits(&bd);
                            out = bmp;
                        } else { delete bmp; }
                    }
                    delete[] buf;
                }
            }
        }
    }
    if (cv) cv->Release();
    if (fr) fr->Release();
    if (dec) dec->Release();
    if (fac) fac->Release();
    return out;
}
void open_image_viewer(const string& path, const string& name) {
    if (g_img && g_img->h && IsWindow(g_img->h)) { ShowWindow(g_img->h, SW_SHOW); SetForegroundWindow(g_img->h); return; }
    gdiplus_begin();
    static bool reg = false;
    if (!reg) {
        WNDCLASSA wc = {};
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = ImgViewProc;
        wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = IMG_CLASS;
        RegisterClassA(&wc);
        reg = true;
    }
    wstring wpath = to_wide_path(path);
    GP::Image* im = GP::Image::FromFile(wpath.c_str());
    if (!im || im->GetLastStatus() != GP::Ok) {
        if (im) delete im;
        im = wic_load_image(wpath);
    }
    if (!im) {
        notice(g_hwnd, "图片预览", "这个文件打不开：格式不受支持，或文件已损坏。", NOTICE_WARN);
        return;
    }
    int iw = (int)im->GetWidth(), ih = (int)im->GetHeight();
    if (iw <= 0 || ih <= 0) {
        delete im;
        notice(g_hwnd, "图片预览", "图片尺寸读取失败，文件可能已损坏。", NOTICE_WARN);
        return;
    }
    g_img = new ImgState();
    g_img->img = im; g_img->iw = iw; g_img->ih = ih;
    g_img->zoom = 1.0; g_img->fit = true; g_img->ox = g_img->oy = 0;
    g_img->name = name; g_img->wname = to_wide_path(name);
    g_img->h = NULL; g_img->dragging = false; g_img->btn_down = false;
    g_img->drag_x = g_img->drag_y = g_img->ox0 = g_img->oy0 = 0;
    g_img->hot = -1; g_img->pressed = -1;
    g_img->cw = SC(IMG_W); g_img->ch = SC(IMG_H);
    RECT orc = { 0, 0, 0, 0 };
    if (g_hwnd) GetWindowRect(g_hwnd, &orc);
    int ww = SC(IMG_W), wh = SC(IMG_H);
    int x = orc.left + ((orc.right - orc.left) - ww) / 2;
    int y = orc.top + ((orc.bottom - orc.top) - wh) / 2;
    if (x < SC(20)) x = SC(20);
    if (y < SC(20)) y = SC(20);
    HWND hw = CreateWindowExA(WS_EX_TOOLWINDOW, IMG_CLASS, "图片预览", WS_POPUP | WS_THICKFRAME | WS_CLIPCHILDREN,
                              x, y, ww, wh, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
    if (hw) kill_gray_frame(hw);
    if (!hw) {
        delete im; delete g_img; g_img = NULL;
        notice(g_hwnd, "图片预览", "预览窗口创建失败。", NOTICE_WARN);
        return;
    }
    round_corner_window(hw);
    ShowWindow(hw, SW_SHOW);
    SetForegroundWindow(hw);
    SetFocus(hw);
    // 重新按真实客户区计算一次适应比例
    RECT cr; GetClientRect(hw, &cr);
    g_img->cw = cr.right; g_img->ch = cr.bottom;
    img_fit_zoom(g_img);
    img_update_title(g_img);
    InvalidateRect(hw, NULL, TRUE);
}
void open_media_from_message(const string& text) {
    string name;
    size_t p = text.rfind(": ");
    if (p != string::npos) name = text.substr(p + 2);
    size_t tail = name.find("  · ");
    if (tail != string::npos) name = name.substr(0, tail);
    else { size_t t2 = name.find("（"); if (t2 != string::npos) name = name.substr(0, t2); }
    if (name.empty()) return;
    string path = media_lookup(name);
    if (path.empty()) { notice(g_hwnd, "提示", "找不到这个文件，可能已经被移动或删除。", NOTICE_WARN); return; }
    int kind = media_kind(path);
    if (kind == 1) open_image_viewer(path, name);
    else open_with_shell(path);
}
// ==================== v8.9.5 @ 选择器 ====================
static vector<string> g_at_names;
int at_row_h() { return SC(26); }
int at_panel_w() { return SC(190); }
void at_panel_build() {
    g_at_names.clear();
    string me = string(my_nickname);
    // v8.9.6: 第一行永远是「所有人」，选它就发 @所有人
    if (!g_user_rows.empty()) g_at_names.push_back("所有人");
    for (size_t i = 0; i < g_user_rows.size(); i++) {
        if (g_user_rows[i].nick.empty()) continue;
        if (g_user_rows[i].nick == me) continue;
        g_at_names.push_back(g_user_rows[i].nick);
        if (g_at_names.size() >= 10) break;
    }
}
void at_panel_pick(const string& nick) {
    if (!g_input || g_at_pos < 0) { at_panel_hide(); return; }
    int len = GetWindowTextLengthA(g_input);
    vector<char> vb(len + 2, 0); GetWindowTextA(g_input, &vb[0], len + 1); string cur(&vb[0]);
    if (g_at_pos >= (int)cur.size()) { at_panel_hide(); return; }
    DWORD sel = (DWORD)SendMessageA(g_input, EM_GETSEL, 0, 0);
    int caret = (int)HIWORD(sel);
    if (caret < g_at_pos + 1) caret = g_at_pos + 1;
    if (caret > (int)cur.size()) caret = (int)cur.size();
    string nt = cur.substr(0, g_at_pos) + "@" + nick + " " + cur.substr(caret);
    SetWindowTextA(g_input, nt.c_str());
    int np = g_at_pos + 1 + (int)nick.size() + 1;
    SendMessageA(g_input, EM_SETSEL, np, np);
    SetFocus(g_input);
    at_panel_hide();
}
LRESULT CALLBACK AtPanelProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        if (rc.right <= 0 || rc.bottom <= 0) { EndPaint(h, &ps); return 0; }
        ThemeFull& t = g_themes_full[current_theme];
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HBITMAP ob = (HBITMAP)SelectObject(mem, bmp);
        draw_round_rect(mem, 0, 0, rc.right, rc.bottom, SC(10), t.panel_bg, t.status_bg, true);
        HFONT of = (HFONT)SelectObject(mem, g_font);
        SetBkMode(mem, TRANSPARENT);
        int rh = at_row_h();
        for (size_t i = 0; i < g_at_names.size(); i++) {
            int y = SC(4) + (int)i * rh;
            if (y + rh > rc.bottom) break;
            if (g_at_hover == (int)i) draw_round_rect(mem, SC(4), y, rc.right - SC(8), rh, SC(6), t.status_bg, CLR_INVALID, true);
            SetTextColor(mem, t.normal_fg);
            RECT tr = { SC(12), y, rc.right - SC(8), y + rh };
            string label = "@ " + g_at_names[i];
            DrawTextA(mem, label.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        SelectObject(mem, of);
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps); return 0;
    }
    case WM_MOUSEMOVE: {
        int y = GET_Y_LPARAM(lp);
        int idx = (y - SC(4)) / at_row_h();
        if (idx < 0 || idx >= (int)g_at_names.size()) idx = -1;
        if (idx != g_at_hover) { g_at_hover = idx; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 }; TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE: { g_at_hover = -1; InvalidateRect(h, NULL, FALSE); return 0; }
    case WM_LBUTTONDOWN: {
        int y = GET_Y_LPARAM(lp);
        int idx = (y - SC(4)) / at_row_h();
        if (idx >= 0 && idx < (int)g_at_names.size()) at_panel_pick(g_at_names[idx]);
        else at_panel_hide();
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: InvalidateRect(h, NULL, TRUE); return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}
void at_panel_hide() {
    if (g_at_panel) ShowWindow(g_at_panel, SW_HIDE);
    g_at_show = false; g_at_hover = -1; g_at_pos = -1;
}
void at_panel_show() {
    at_panel_build();
    if (g_at_names.empty()) { at_panel_hide(); return; }
    if (!g_at_panel) {
        if (!g_at_class_registered) {
            WNDCLASSEXA wc; ZeroMemory(&wc, sizeof(wc));
            wc.cbSize = sizeof(wc); wc.style = CS_HREDRAW | CS_VREDRAW;
            wc.lpfnWndProc = AtPanelProc;
            wc.hInstance = GetModuleHandleA(NULL);
            wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
            wc.lpszClassName = "AtPanel895";
            if (RegisterClassExA(&wc)) g_at_class_registered = true;
        }
        g_at_panel = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, "AtPanel895", "", WS_POPUP, 0, 0, 10, 10, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
        if (!g_at_panel) return;
        SetWindowLongPtrA(g_at_panel, GWLP_WNDPROC, (LONG_PTR)AtPanelProc);
    }
    int rows = (int)g_at_names.size(); if (rows > 8) rows = 8;
    int w = at_panel_w(), hh = rows * at_row_h() + SC(8);
    RECT ir; GetWindowRect(g_input, &ir);
    int x = ir.left, y = ir.top - hh - SC(4); if (y < 4) y = 4;
    SetWindowPos(g_at_panel, HWND_TOP, x, y, w, hh, SWP_SHOWWINDOW);
    g_at_show = true; g_at_hover = -1;
    RedrawWindow(g_at_panel, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN);
}
// ==================== v8.9.5 语音消息 ====================
static HWAVEIN s_voice_in = NULL;
static vector<char> s_voice_pcm;
static vector<WAVEHDR*> s_voice_hdrs;
static CRITICAL_SECTION s_voice_cs;
static bool s_voice_cs_ready = false;
#include <cstdio>
#include <cstdarg>
// v8.9.8 语音诊断日志（exe 同目录 voice_debug.log），定位录音/播放问题
static void voice_dbg_log(const char* fmt, ...) {
    char vpath[MAX_PATH]; GetModuleFileNameA(NULL, vpath, MAX_PATH);
    char* vsl = strrchr(vpath, '\\'); if (vsl) vsl[1] = 0; else vpath[0] = 0;
    strcat(vpath, "voice_debug.log");
    FILE* vf = fopen(vpath, "a"); if (!vf) return;
    SYSTEMTIME vst; GetLocalTime(&vst);
    fprintf(vf, "[%02d:%02d:%02d.%03d] ", vst.wHour, vst.wMinute, vst.wSecond, vst.wMilliseconds);
    va_list vap; va_start(vap, fmt); vfprintf(vf, fmt, vap); va_end(vap);
    fputc('\n', vf); fclose(vf);
}
// v8.9.6: 16k -> 8k，同样是 16bit 单声道，30 秒从 ~960KB 降到 ~480KB，人声基本无损
// v8.9.7: 采样率改为运行时全局 g_voice_rate（设置窗可切 8k/16k，默认 8k 省流量）
static const int VOICE_CHUNK = 8000;
// v8.9.8 修复：改用 CALLBACK_WINDOW，MM_WIM_DATA 在 UI 线程派发，
// 避免 CALLBACK_FUNCTION 回调线程内 waveInAddBuffer 重排队在本机 Intel SST 驱动上采不到数据。
static void voice_on_wim_data(WPARAM wp, LPARAM lp) {
    WAVEHDR* wh = (WAVEHDR*)lp;
    if (!wh) return;
    if (wh->dwBytesRecorded > 0) {
        EnterCriticalSection(&s_voice_cs);
        s_voice_pcm.insert(s_voice_pcm.end(), wh->lpData, wh->lpData + wh->dwBytesRecorded);
        LeaveCriticalSection(&s_voice_cs);
    }
    // 录音进行中在 UI 线程重新排队；停止阶段 g_voice_rec=false，不再 AddBuffer
    if (g_voice_rec && s_voice_in) waveInAddBuffer(s_voice_in, wh, sizeof(WAVEHDR));
}
string wav_build(const vector<char>& pcm) {
    string out; char hdr[44];
    int data_len = (int)pcm.size();
    int byte_rate = g_voice_rate * 2;
    int riff = 36 + data_len;
    memcpy(hdr, "RIFF", 4); memcpy(hdr + 4, &riff, 4); memcpy(hdr + 8, "WAVEfmt ", 8);
    int sz = 16; memcpy(hdr + 16, &sz, 4);
    short fmt = 1; memcpy(hdr + 20, &fmt, 2);
    short chs = 1; memcpy(hdr + 22, &chs, 2);
    int rate = g_voice_rate; memcpy(hdr + 24, &rate, 4);
    memcpy(hdr + 28, &byte_rate, 4);
    short ba = 2; memcpy(hdr + 32, &ba, 2);
    short bs = 16; memcpy(hdr + 34, &bs, 2);
    memcpy(hdr + 36, "data", 4); memcpy(hdr + 40, &data_len, 4);
    out.assign(hdr, 44);
    if (data_len > 0) out.append(&pcm[0], data_len);
    return out;
}
string fmt_secs(int sec) {
    if (sec < 0) sec = 0;
    int m = sec / 60, s = sec % 60;
    string r = to_string(m) + ":";
    if (s < 10) r += "0";
    r += to_string(s);
    return r;
}
void voice_start_rec() {
    if (!s_voice_cs_ready) { InitializeCriticalSection(&s_voice_cs); s_voice_cs_ready = true; }
    WAVEFORMATEX wf; ZeroMemory(&wf, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM; wf.nChannels = 1; wf.nSamplesPerSec = g_voice_rate; wf.wBitsPerSample = 16;
    wf.nBlockAlign = 2; wf.nAvgBytesPerSec = g_voice_rate * 2; wf.cbSize = 0;
    MMRESULT v_open = waveInOpen(&s_voice_in, WAVE_MAPPER, &wf, (DWORD_PTR)g_hwnd, 0, CALLBACK_WINDOW);
    voice_dbg_log("start rate=%d devs=%u open=%d", g_voice_rate, waveInGetNumDevs(), (int)v_open);
    if (v_open != MMSYSERR_NOERROR) {
        s_voice_in = NULL;
        voice_dbg_log("waveInOpen failed");
        notice(g_hwnd, "语音消息", "没有找到可用的麦克风，无法录制语音。", NOTICE_WARN);
        return;
    }
    EnterCriticalSection(&s_voice_cs); s_voice_pcm.clear(); LeaveCriticalSection(&s_voice_cs);
    for (int i = 0; i < 4; i++) {
        WAVEHDR* wh = new WAVEHDR(); ZeroMemory(wh, sizeof(WAVEHDR));
        wh->lpData = new char[VOICE_CHUNK]; wh->dwBufferLength = VOICE_CHUNK;
        waveInPrepareHeader(s_voice_in, wh, sizeof(WAVEHDR));
        waveInAddBuffer(s_voice_in, wh, sizeof(WAVEHDR));
        s_voice_hdrs.push_back(wh);
    }
    g_voice_rec = true; g_voice_start = GetTickCount(); g_voice_seconds = 0;
    MMRESULT v_start = waveInStart(s_voice_in);   // v8.9.8 修复：之前只 open+排队缓冲，漏了启动采集
    voice_dbg_log("waveInStart=%d", (int)v_start);
    if (g_voice_btn) { char vb[32]; sprintf(vb, "● 0s"); SetWindowTextA(g_voice_btn, vb); }
    SetTimer(g_hwnd, 3021, 500, NULL);
}
void voice_stop_rec(bool send_it) {
    g_voice_rec = false;
    g_voice_cancel_arm = false;
    KillTimer(g_hwnd, 3021);
    if (s_voice_in) {
        waveInStop(s_voice_in);
        waveInReset(s_voice_in);
        // CALLBACK_WINDOW：reset 归还缓冲的 MM_WIM_DATA 异步投递，UI 线程泵消息收齐最后一段
        DWORD v_t0 = GetTickCount(); MSG v_msg;
        while (GetTickCount() - v_t0 < 200) {
            while (PeekMessageA(&v_msg, NULL, MM_WIM_DATA, MM_WIM_DATA, PM_REMOVE)) {
                TranslateMessage(&v_msg); DispatchMessageA(&v_msg);
            }
            Sleep(5);
        }
    }
    for (size_t i = 0; i < s_voice_hdrs.size(); i++) {
        WAVEHDR* wh = s_voice_hdrs[i];
        if (s_voice_in) waveInUnprepareHeader(s_voice_in, wh, sizeof(WAVEHDR));
        delete[] wh->lpData; delete wh;
    }
    s_voice_hdrs.clear();
    if (s_voice_in) { waveInClose(s_voice_in); s_voice_in = NULL; }
    vector<char> pcm;
    EnterCriticalSection(&s_voice_cs); pcm = s_voice_pcm; LeaveCriticalSection(&s_voice_cs);
    if (g_voice_btn) SetWindowTextA(g_voice_btn, "语音");
    voice_dbg_log("stop pcm=%zu rate=%d send=%d", pcm.size(), g_voice_rate, send_it ? 1 : 0);
    if (pcm.size() < (size_t)(g_voice_rate * 2)) {
        voice_dbg_log("too short, cancelled");
        if (send_it) add_group_message("系统", "[系统] 录音太短，已取消", false, true, false, RGB(200, 160, 60));
        return;
    }
    if (!send_it) return;   // 上滑取消：丢弃录音，不构建/写入 wav，不发送、不留消息
    int secs = (int)((pcm.size() + g_voice_rate) / (g_voice_rate * 2));
    string wav = wav_build(pcm);
    string fn = "voice_" + to_string((long long)time(0)) + "_" + to_string(rand() % 1000) + ".wav";
    ofstream vf(save_folder + fn, ios::binary);
    if (vf) { vf.write(wav.c_str(), wav.length()); vf.close(); register_media_path(fn, save_folder + fn); }
    string head = "[VOICE]" + to_string(secs) + "|" + to_string((long long)wav.size()) + "\n";
    send_msg(head + wav);
    string tmp = "_p" + to_string(++g_self_seq);
    add_group_message(my_nickname, "[语音] " + fmt_secs(secs), true, false, true, RGB(80, 160, 220), tmp, "", "", fn);
    for (int i = (int)g_group_messages.size() - 1; i >= 0; --i) { if (g_group_messages[i].msg_id == tmp) { g_group_messages[i].send_state = 1; break; } }
}
void voice_toggle() {
    if (!connected) return;
    if (g_voice_rec) voice_stop_rec(true);
    else voice_start_rec();
}
// v8.9.8 按住说话：语音按钮子类化。按下开始录音并捕获鼠标，松开结束并发送；
// 未连接时放行默认点击（走 voice_toggle 静默提示），键盘空格/回车仍可触发切换。
LRESULT CALLBACK VoiceBtnSubclassProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_LBUTTONDOWN) {
        if (!connected) return CallWindowProcA(g_old_voice_btn_proc, h, msg, wp, lp);
        if (!g_voice_rec) {
            g_voice_down_y = (int)(short)HIWORD(lp);
            g_voice_cancel_arm = false;
            SetCapture(h); voice_start_rec(); InvalidateRect(h, NULL, TRUE);
        }
        return 0;  // 吞掉默认按下，避免随后 BN_CLICKED 又触发 voice_toggle
    }
    if (msg == WM_MOUSEMOVE && g_voice_rec) {
        int y = (int)(short)HIWORD(lp);
        bool arm = (g_voice_down_y - y) > SC(48);   // 上滑超过约 48 设计像素进入取消候选，滑回则恢复
        if (arm != g_voice_cancel_arm) { g_voice_cancel_arm = arm; InvalidateRect(h, NULL, TRUE); }
        return 0;
    }
    if (msg == WM_LBUTTONUP) {
        if (g_voice_rec) {
            bool cancel = g_voice_cancel_arm;
            voice_stop_rec(cancel ? false : true);
            if (GetCapture() == h) ReleaseCapture();
            g_voice_cancel_arm = false;
            InvalidateRect(h, NULL, TRUE);
        } else {
            return CallWindowProcA(g_old_voice_btn_proc, h, msg, wp, lp);
        }
        return 0;
    }
    if (msg == WM_CAPTURECHANGED) {
        // 捕获被系统夺走（Alt-Tab / 弹窗等）且仍在录音：结束并发送，避免录音悬挂
        if (g_voice_rec) voice_stop_rec(true);
        return 0;
    }
    return CallWindowProcA(g_old_voice_btn_proc, h, msg, wp, lp);
}
void voice_on_recv(const string& msg) {
    size_t nl = msg.find('\n');
    if (nl == string::npos) return;
    string head = msg.substr(7, nl - 7);
    string data = msg.substr(nl + 1);
    string who = "语音";
    size_t p1 = head.find('|');
    int secs = 0;
    if (p1 != string::npos) {
        who = head.substr(0, p1);
        secs = atoi(head.c_str() + p1 + 1);
    }
    if (data.length() < 44) return;
    if (data.length() > 4 * 1024 * 1024) return;
    string fn = "voice_" + to_string((long long)time(0)) + "_" + to_string(rand() % 1000) + ".wav";
    save_file_data(data, fn);
    add_group_message(who, "[语音] " + fmt_secs(secs), false, false, true, RGB(80, 160, 220), "", "", "", fn);
    flash_window(); mark_unread();
}
// ==================== v8.9.5 导出聊天记录 ====================
// v8.9.9 导出筛选：关键词 / 日期范围 / 是否含系统消息
struct ExportFilter { bool ok; string keyword, date_from, date_to; bool include_sys; };
static ExportFilter g_export_filter;
static HWND g_exp_dlg = NULL, g_exp_kw = NULL, g_exp_from = NULL, g_exp_to = NULL, g_exp_sys = NULL;
static bool g_exp_done = false;
static LRESULT CALLBACK ExportDlgProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_COMMAND:
            if (LOWORD(w) == IDOK) {
                char b[256]; b[0] = 0;
                if (g_exp_kw) { GetWindowTextA(g_exp_kw, b, 256); g_export_filter.keyword = b; }
                if (g_exp_from) { GetWindowTextA(g_exp_from, b, 256); g_export_filter.date_from = b; }
                if (g_exp_to) { GetWindowTextA(g_exp_to, b, 256); g_export_filter.date_to = b; }
                g_export_filter.include_sys = (g_exp_sys && SendMessageA(g_exp_sys, BM_GETCHECK, 0, 0) == BST_CHECKED);
                g_export_filter.ok = true; g_exp_done = true; DestroyWindow(h); return 0;
            }
            if (LOWORD(w) == IDCANCEL) { g_export_filter.ok = false; g_exp_done = true; DestroyWindow(h); return 0; }
            break;
        case WM_CLOSE: g_export_filter.ok = false; g_exp_done = true; DestroyWindow(h); return 0;
    }
    return DefWindowProcA(h, m, w, l);
}
static bool show_export_filter_dialog(HWND owner) {
    g_export_filter.ok = false; g_exp_done = false;
    WNDCLASSA wc = {};
    wc.lpfnWndProc = ExportDlgProc; wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpszClassName = "ExportFilterDlg899";
    RegisterClassA(&wc);
    RECT rc = {0, 0, 0, 0}; if (owner) GetWindowRect(owner, &rc);
    int dw = SC(430), dh = SC(312);
    int dx = (int)rc.left + (((rc.right - rc.left) > dw) ? (((rc.right - rc.left) - dw) / 2) : 20);
    int dy = (int)rc.top + (((rc.bottom - rc.top) > dh) ? (((rc.bottom - rc.top) - dh) / 2) : 20);
    g_exp_dlg = CreateWindowExA(WS_EX_TOOLWINDOW, "ExportFilterDlg899", "导出聊天记录 · 筛选",
                                WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
                                dx, dy, dw, dh, owner, NULL, GetModuleHandleA(NULL), NULL);
    if (!g_exp_dlg) return false;
    HFONT f = g_small_font ? g_small_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    auto mk = [&](const char* cls, const char* txt, DWORD style, int x, int y, int w, int h, int id) -> HWND {
        HWND c = CreateWindowExA(0, cls, txt, WS_CHILD | WS_VISIBLE | style, SC(x), SC(y), SC(w), SC(h), g_exp_dlg, (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);
        if (c) SendMessageA(c, WM_SETFONT, (WPARAM)f, TRUE);
        return c;
    };
    mk("STATIC", "导出当前房间已加载的记录，可按关键词 / 日期筛选：", SS_LEFT, 16, 14, 398, 20, 0);
    mk("STATIC", "关键词（可选，匹配昵称或内容）", SS_LEFT, 16, 42, 240, 18, 0);
    g_exp_kw = mk("EDIT", "", WS_BORDER | ES_AUTOHSCROLL, 16, 62, 398, 26, 1001);
    mk("STATIC", "起始日期 YYYY-MM-DD（可选）", SS_LEFT, 16, 98, 220, 18, 0);
    mk("STATIC", "结束日期 YYYY-MM-DD（可选）", SS_LEFT, 224, 98, 200, 18, 0);
    g_exp_from = mk("EDIT", "", WS_BORDER | ES_AUTOHSCROLL, 16, 118, 186, 26, 1002);
    g_exp_to   = mk("EDIT", "", WS_BORDER | ES_AUTOHSCROLL, 224, 118, 190, 26, 1003);
    g_exp_sys = mk("BUTTON", "包含系统消息", BS_AUTOCHECKBOX, 16, 154, 200, 22, 1004);
    mk("STATIC", "日期按本机时间，留空表示不限制；结果导出为单文件 HTML。", SS_LEFT, 16, 184, 398, 18, 0);
    mk("BUTTON", "导出", BS_DEFPUSHBUTTON, 226, 244, 86, 30, IDOK);
    mk("BUTTON", "取消", BS_PUSHBUTTON, 326, 244, 86, 30, IDCANCEL);
    ShowWindow(g_exp_dlg, SW_SHOW); UpdateWindow(g_exp_dlg); SetForegroundWindow(g_exp_dlg);
    MSG msg;
    while (!g_exp_done && GetMessage(&msg, NULL, 0, 0)) {
        if (IsDialogMessage(g_exp_dlg, &msg)) continue;
        TranslateMessage(&msg); DispatchMessage(&msg);
    }
    g_exp_dlg = NULL; g_exp_kw = g_exp_from = g_exp_to = g_exp_sys = NULL;
    return g_export_filter.ok;
}
static bool export_msg_passes(const GroupMessage& m, const ExportFilter& f) {
    if (m.is_system && !f.include_sys) return false;
    if (!f.keyword.empty()) {
        string hay = m.sender + " " + m.content, kw = f.keyword;
        for (size_t i = 0; i < hay.size(); i++) hay[i] = (char)tolower((unsigned char)hay[i]);
        for (size_t i = 0; i < kw.size(); i++) kw[i] = (char)tolower((unsigned char)kw[i]);
        if (hay.find(kw) == string::npos) return false;
    }
    if (!f.date_from.empty() || !f.date_to.empty()) {
        int y = 0, mo = 0, d = 0;
        if (!f.date_from.empty() && sscanf(f.date_from.c_str(), "%d-%d-%d", &y, &mo, &d) == 3) {
            struct tm b = {}; b.tm_year = y - 1900; b.tm_mon = mo - 1; b.tm_mday = d; b.tm_hour = 0; b.tm_min = 0; b.tm_sec = 0;
            if (m.timestamp < mktime(&b)) return false;
        }
        if (!f.date_to.empty() && sscanf(f.date_to.c_str(), "%d-%d-%d", &y, &mo, &d) == 3) {
            struct tm e = {}; e.tm_year = y - 1900; e.tm_mon = mo - 1; e.tm_mday = d; e.tm_hour = 23; e.tm_min = 59; e.tm_sec = 59;
            if (m.timestamp > mktime(&e)) return false;
        }
    }
    return true;
}
string html_escape(const string& s) {
    string r;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (c == '&') r += "&amp;";
        else if (c == '<') r += "&lt;";
        else if (c == '>') r += "&gt;";
        else if (c == '"') r += "&quot;";
        else if (c == '\n') r += "<br>";
        else r += c;
    }
    return r;
}
void export_chat_html() {
    if (g_group_messages.empty()) { notice(g_hwnd, "导出记录", "当前没有聊天记录可以导出。", NOTICE_INFO); return; }
    if (!show_export_filter_dialog(g_hwnd)) return;
    char fn[MAX_PATH] = "聊天记录.html";
    OPENFILENAMEA ofn; ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = "网页文件\0*.html\0所有文件\0*.*\0";
    ofn.lpstrFile = fn; ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = "html";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameA(&ofn)) return;
    string h;
    h += "<!DOCTYPE html><html><head><meta charset=\"gbk\"><title>聊天记录</title>";
    h += "<style>body{background:#f5f7fa;font-family:'微软雅黑',sans-serif;margin:0;padding:24px;color:#222}";
    h += ".wrap{max-width:880px;margin:0 auto}h1{font-size:18px;color:#2d508c;font-weight:600}";
    h += ".m{margin:10px 0;padding:10px 14px;background:#fff;border-radius:10px;box-shadow:0 1px 2px rgba(0,0,0,.06)}";
    h += ".s{color:#888}.meta{font-size:12px;color:#999;margin-bottom:4px}.self{background:#e8f4ff}";
    h += ".sys{background:transparent;box-shadow:none;color:#888;font-size:13px;text-align:center}</style></head><body><div class=\"wrap\">";
    char tb[64]; time_t now = time(0); strftime(tb, sizeof(tb), "%Y-%m-%d %H:%M", localtime(&now));
    string filter_desc = "当前房间 " + html_escape(current_room);
    if (!g_export_filter.keyword.empty()) filter_desc += " · 关键词 \"" + html_escape(g_export_filter.keyword) + "\"";
    if (!g_export_filter.date_from.empty() || !g_export_filter.date_to.empty())
        filter_desc += " · 日期 " + html_escape(g_export_filter.date_from) + " 至 " + html_escape(g_export_filter.date_to);
    if (!g_export_filter.include_sys) filter_desc += " · 不含系统消息";
    h += "<h1>局域网聊天记录 · " + filter_desc + " · 导出于 " + tb + "</h1>";
    int exported = 0;
    for (size_t i = 0; i < g_group_messages.size(); i++) {
        GroupMessage& m = g_group_messages[i];
        if (!export_msg_passes(m, g_export_filter)) continue;
        exported++;
        char ts[16]; strftime(ts, sizeof(ts), "%H:%M", localtime(&m.timestamp));
        if (m.is_system) { h += "<div class=\"m sys\">" + html_escape(m.content) + "</div>"; continue; }
        h += string("<div class=\"m") + (m.is_self ? " self" : "") + "\">";
        h += string("<div class=\"meta\">") + html_escape(m.sender) + " · " + ts + (m.edited ? " · 已编辑" : "") + "</div>";
        if (!m.quote_sender.empty() || !m.quote_excerpt.empty()) {
            h += "<div style=\"border-left:3px solid #3c96f0;padding-left:8px;color:#666;font-size:13px;margin-bottom:6px\">"
                 + html_escape(m.quote_sender + ": " + m.quote_excerpt) + "</div>";
        }
        h += "<div>" + html_escape(m.content) + "</div></div>";
    }
    h += "</div></body></html>";
    ofstream of(fn, ios::binary);
    if (!of) { notice(g_hwnd, "导出记录", "写入文件失败。", NOTICE_ERROR); return; }
    of.write(h.c_str(), h.length()); of.close();
    notice(g_hwnd, "导出记录", ("已导出 " + to_string(exported) + " 条记录到:\n" + string(fn)).c_str(), NOTICE_INFO);
}
// 语音消息程序内在线播放（不弹外部播放器）；失败再兜底系统打开
void play_voice_inapp(const string& path) {
    if (path.empty()) { voice_dbg_log("play: empty path"); return; }
    if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        voice_dbg_log("play: missing %s err=%lu", path.c_str(), GetLastError());
        open_with_shell(path); return;
    }
    PlaySoundW(NULL, NULL, 0);
    BOOL ok = PlaySoundW(W8(path.c_str()).c_str(), NULL, SND_FILENAME | SND_ASYNC);
    voice_dbg_log("play: %s ok=%d err=%lu", path.c_str(), (int)ok, GetLastError());
    if (!ok) open_with_shell(path);
}
// 统一的媒体打开入口：语音等带 media_file 的消息走真实文件名
void open_group_media(GroupMessage& gm) {
    if (!gm.media_file.empty()) {
        string p = media_lookup(gm.media_file);
        if (!p.empty()) {
            string low = p;
            for (size_t i = 0; i < low.size(); ++i) low[i] = (char)tolower((unsigned char)low[i]);
            bool is_voice = (gm.content.compare(0, 4, "[语音]") == 0) ||
                            (low.size() >= 4 && low.compare(low.size() - 4, 4, ".wav") == 0);
            if (is_voice) { play_voice_inapp(p); return; }
            open_with_shell(p); return;
        }
        open_media_from_message(": " + gm.media_file); return;
    }
    open_media_from_message(gm.content);
}
// ============ 主窗口过程 ============
void apply_theme() {
    ThemeFull& t = g_themes_full[current_theme];
    if (g_bg) DeleteObject(g_bg); if (g_panel_bg) DeleteObject(g_panel_bg); if (g_edit_bg) DeleteObject(g_edit_bg);
    if (g_status_bg) DeleteObject(g_status_bg); if (g_light_bg) DeleteObject(g_light_bg); if (g_well_bg) DeleteObject(g_well_bg);
    g_bg = CreateSolidBrush(t.bg); g_panel_bg = CreateSolidBrush(t.panel_bg); g_edit_bg = CreateSolidBrush(t.edit_bg); g_status_bg = CreateSolidBrush(t.status_bg); g_light_bg = CreateSolidBrush(t.bg); g_well_bg = CreateSolidBrush(input_well_color());
    if (g_hwnd) { EnumChildWindows(g_hwnd, RepaintCallback, 0); InvalidateRect(g_hwnd, NULL, TRUE); UpdateWindow(g_hwnd); }
    // v8.9.7 P1-7：扫描/AI/设置/账号是独立弹出窗，不属于主窗口子窗口，主题切换时单独刷新
    HWND g_theme_dlgs[3] = { g_scan_dlg, g_ai_dialog, g_acct_dlg };
    for (int i = 0; i < 3; i++) { if (g_theme_dlgs[i] && IsWindow(g_theme_dlgs[i])) { EnumChildWindows(g_theme_dlgs[i], RepaintCallback, 0); InvalidateRect(g_theme_dlgs[i], NULL, TRUE); UpdateWindow(g_theme_dlgs[i]); } }
    if (g_ai_canvas && IsWindow(g_ai_canvas)) InvalidateRect(g_ai_canvas, NULL, TRUE);
    // v8.9.7: 设置窗 g_set_dlg 定义在本函数之后（static），用固定类名查找补齐主题跟随，保证弹窗同刷
    HWND g_set_win = FindWindowA("SetDlgV886", NULL);
    if (g_set_win && IsWindow(g_set_win)) { EnumChildWindows(g_set_win, RepaintCallback, 0); InvalidateRect(g_set_win, NULL, TRUE); UpdateWindow(g_set_win); }
    HWND g_help_win = FindWindowA("HelpDlgV899", NULL);
    if (g_help_win && IsWindow(g_help_win)) { EnumChildWindows(g_help_win, RepaintCallback, 0); InvalidateRect(g_help_win, NULL, TRUE); UpdateWindow(g_help_win); }
}
// ==================== v8.9.2 Ctrl+F 消息搜索 ====================
HWND g_search_dlg = NULL, g_search_edit = NULL, g_search_list = NULL, g_search_hint = NULL;
vector<int> g_search_hits;
void search_run(HWND dlg) {
    if (!g_search_edit || !g_search_list) return;
    char kw[256] = {0}; GetWindowTextA(g_search_edit, kw, 256);
    string k = kw;
    SendMessageA(g_search_list, LB_RESETCONTENT, 0, 0);
    g_search_hits.clear();
    if (k.empty()) { SetWindowTextA(dlg, "搜索消息"); return; }
    string kl = k; for (size_t i = 0; i < kl.size(); i++) kl[i] = (char)tolower(kl[i]);
    for (int i = 0; i < (int)g_group_messages.size(); i++) {
        GroupMessage& m = g_group_messages[i];
        if (m.is_system && m.segments.size() == 1 && m.content.find("—") == 0) continue;
        string bl = m.content; for (size_t j = 0; j < bl.size(); j++) bl[j] = (char)tolower(bl[j]);
        if (bl.find(kl) == string::npos) continue;
        char ts[64]; struct tm* tmv = localtime(&m.timestamp); strftime(ts, sizeof(ts), "%m-%d %H:%M", tmv);
        string snip = m.content; if (snip.size() > 60) snip = snip.substr(0, 60) + "...";
        string line = string(ts) + "  " + m.sender + "：" + snip;
        SendMessageA(g_search_list, LB_ADDSTRING, 0, (LPARAM)line.c_str());
        g_search_hits.push_back(i);
        if (g_search_hits.size() >= 200) break;
    }
    char cnt[128]; sprintf(cnt, "搜索消息 - 命中 %d 条", (int)g_search_hits.size());
    SetWindowTextA(dlg, cnt);
}
void search_jump(HWND dlg) {
    int sel = (int)SendMessageA(g_search_list, LB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= (int)g_search_hits.size()) return;
    int idx = g_search_hits[sel];
    if (idx < 0 || idx >= (int)g_group_messages.size()) return;
    g_search_hit_index = idx;
    int maxs = max(0, g_group_total_height - g_group_view_height);
    int want = g_group_messages[idx].y - SC(40);
    g_group_scroll_y = min(maxs, max(0, want));
    if (g_group_canvas) { SetScrollPos(g_group_canvas, SB_VERT, g_group_scroll_y, TRUE); InvalidateRect(g_group_canvas, NULL, TRUE); update_jump_btn(); }
    DestroyWindow(dlg);
}
LRESULT CALLBACK SearchDlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (id == 2) { search_run(hwnd); return 0; }
        if (id == 3 && code == LBN_DBLCLK) { search_jump(hwnd); return 0; }
        break;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp; SetTextColor(hdc, RGB(148, 156, 168)); SetBkMode(hdc, TRANSPARENT);
        return (LRESULT)GetStockObject(NULL_BRUSH);
    }
    case WM_CLOSE: DestroyWindow(hwnd); return 0;
    case WM_DESTROY: g_search_dlg = NULL; g_search_edit = NULL; g_search_list = NULL; g_search_hint = NULL; return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}
void show_search_dialog() {
    if (g_search_dlg) { ShowWindow(g_search_dlg, SW_SHOW); SetForegroundWindow(g_search_dlg); SetFocus(g_search_edit); return; }
    static bool reg = false;
    if (!reg) {
        WNDCLASSA wc = {}; wc.lpfnWndProc = SearchDlgProc; wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = CreateSolidBrush(COLOR_PANEL_BG);
        wc.lpszClassName = "LanChatSearchDlg"; RegisterClassA(&wc); reg = true;
    }
    int w = SC(470), h = SC(470);
    int x = GetSystemMetrics(SM_CXSCREEN) / 2 - w / 2, y = GetSystemMetrics(SM_CYSCREEN) / 2 - h / 2;
    g_search_dlg = CreateWindowExA(0, "LanChatSearchDlg", "搜索消息", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, x, y, w, h, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
    if (!g_search_dlg) return;
    g_search_hint = CreateWindowExA(0, "STATIC", "仅在内存中最近 2,000 条里查找，更早的请用「导出」", WS_CHILD | WS_VISIBLE | SS_LEFT, SC(14), SC(8), SC(442), SC(18), g_search_dlg, (HMENU)4, NULL, NULL);
    g_search_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, SC(14), SC(30), SC(360), SC(28), g_search_dlg, (HMENU)1, NULL, NULL);
    HWND btn = CreateWindowExA(0, "BUTTON", "搜索", WS_CHILD | WS_VISIBLE, SC(384), SC(30), SC(68), SC(28), g_search_dlg, (HMENU)2, NULL, NULL);
    g_search_list = CreateWindowExA(0, "LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY, SC(14), SC(64), SC(438), SC(386), g_search_dlg, (HMENU)3, NULL, NULL);
    if (g_font) { SendMessageA(g_search_edit, WM_SETFONT, (WPARAM)g_font, TRUE); SendMessageA(btn, WM_SETFONT, (WPARAM)g_font, TRUE); SendMessageA(g_search_list, WM_SETFONT, (WPARAM)g_font, TRUE); }
    if (g_tiny_font) SendMessageA(g_search_hint, WM_SETFONT, (WPARAM)g_tiny_font, TRUE);
    SetFocus(g_search_edit);
}
void draw_search_button(DRAWITEMSTRUCT* d) {
    ThemeFull& t = g_themes_full[current_theme];
    RECT r = d->rcItem;
    bool pressed = (d->itemState & ODS_SELECTED) != 0;
    COLORREF bg = pressed ? RGB(226, 233, 245) : t.titlebar;
    HBRUSH bb = CreateSolidBrush(bg); FillRect(d->hDC, &r, bb); DeleteObject(bb);
    COLORREF fg = pressed ? t.titlebar : RGB(240, 246, 255);
    HFONT old = (HFONT)SelectObject(d->hDC, g_small_font);
    SetTextColor(d->hDC, fg); SetBkMode(d->hDC, TRANSPARENT);
    RECT tr = { r.left, r.top, r.right, r.bottom };
    DrawTextA(d->hDC, "搜索消息", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(d->hDC, old);
}
void draw_quit_button(DRAWITEMSTRUCT* d) {
    ThemeFull& t = g_themes_full[current_theme];
    RECT r = d->rcItem;
    bool pressed = (d->itemState & ODS_SELECTED) != 0;
    int h = r.bottom - r.top;
    COLORREF bg = pressed ? RGB(226, 233, 245) : t.titlebar;
    HBRUSH bb = CreateSolidBrush(bg);
    FillRect(d->hDC, &r, bb); DeleteObject(bb);
    COLORREF fg = pressed ? t.titlebar : RGB(240, 246, 255);
    HFONT old = (HFONT)SelectObject(d->hDC, g_small_font);
    SetTextColor(d->hDC, fg); SetBkMode(d->hDC, TRANSPARENT);
    RECT tr = { r.left + SC(2), r.top, r.right - SC(4), r.bottom };
    DrawTextA(d->hDC, "退出程序", -1, &tr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(d->hDC, old);
}
void draw_titlebar(HDC hdc, int w) {
    ThemeFull& t = g_themes_full[current_theme];
    HBRUSH br = CreateSolidBrush(t.titlebar); RECT rc = { 0, 0, w, g_titlebar_h }; FillRect(hdc, &rc, br); DeleteObject(br);
    HFONT old = (HFONT)SelectObject(hdc, g_title_font); SetTextColor(hdc, t.titlebar_fg); SetBkMode(hdc, TRANSPARENT);
    RECT title_rc = { 12, 0, w - 200, g_titlebar_h }; string title = ("局域网聊天客户端 v" MY_VERSION); if (g_unread > 0) title = "(" + to_string(g_unread) + ") " + title;
    DrawTextA(hdc, title.c_str(), -1, &title_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE); SelectObject(hdc, old);
    int bx = w - SC(90), by = SC(8), bw = SC(34), bh = SC(24);
    HPEN pen = CreatePen(PS_SOLID, 1, t.titlebar_fg); HPEN old_pen = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, bx + SC(8), by + bh / 2, NULL); LineTo(hdc, bx + bw - SC(8), by + bh / 2); SelectObject(hdc, old_pen); DeleteObject(pen);
    int cx = w - SC(46); pen = CreatePen(PS_SOLID, 1, t.titlebar_fg); old_pen = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, cx + SC(8), by + SC(8), NULL); LineTo(hdc, cx + bw - SC(8), by + bh - SC(8)); MoveToEx(hdc, cx + bw - SC(8), by + SC(8), NULL); LineTo(hdc, cx + SC(8), by + bh - SC(8));
    SelectObject(hdc, old_pen); DeleteObject(pen);
}
LRESULT CALLBACK InputSubclassProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    // v8.9.5 @ 选择器：敲 '@' 就弹出在线成员
    if (m == WM_CHAR && w == '@') {
        LRESULT r = CallWindowProcA(g_old_input_proc, h, m, w, l);
        DWORD sel = (DWORD)SendMessageA(h, EM_GETSEL, 0, 0);
        int caret = (int)HIWORD(sel);
        g_at_pos = caret - 1;
        at_panel_show();
        return r;
    }
    if (m == WM_KEYDOWN) {
        if (w == VK_ESCAPE) { emoji_panel_hide(); at_panel_hide(); g_reply_id.clear(); g_reply_sender.clear(); g_reply_excerpt.clear(); if (!g_editing_msg_id.empty()) { g_editing_msg_id.clear(); SetWindowTextA(g_input, ""); SetWindowTextA(g_status_label, "  已取消编辑"); } if (g_hwnd) InvalidateRect(g_hwnd, NULL, TRUE); return 0; }
        if (w == VK_RETURN) {
            if (GetKeyState(VK_SHIFT) & 0x8000) return CallWindowProcA(g_old_input_proc, h, m, w, l);
            else { PostMessageA(g_hwnd, WM_COMMAND, 2005, 0); return 0; }
        }
        if (w == VK_UP && !g_input_history.empty()) {
            if (g_history_pos == -1) { char buf[4096]; GetWindowTextA(g_input, buf, 4096); g_draft = buf; g_history_pos = (int)g_input_history.size() - 1; }
            else if (g_history_pos > 0) g_history_pos--;
            SetWindowTextA(g_input, g_input_history[g_history_pos].c_str()); int len = GetWindowTextLengthA(g_input); SendMessageA(g_input, EM_SETSEL, len, len); return 0;
        }
        if (w == VK_DOWN && g_history_pos >= 0) {
            if (g_history_pos < (int)g_input_history.size() - 1) { g_history_pos++; SetWindowTextA(g_input, g_input_history[g_history_pos].c_str()); }
            else { g_history_pos = -1; SetWindowTextA(g_input, g_draft.c_str()); }
            int len = GetWindowTextLengthA(g_input); SendMessageA(g_input, EM_SETSEL, len, len); return 0;
        }
    }
    return CallWindowProcA(g_old_input_proc, h, m, w, l);
}
LRESULT CALLBACK AIInputSubclassProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == VK_RETURN) {
        if (GetKeyState(VK_SHIFT) & 0x8000) return CallWindowProcA(g_old_ai_input_proc, h, m, w, l);
        else { PostMessageA(g_ai_dialog, WM_COMMAND, 3001, 0); return 0; }
    }
    return CallWindowProcA(g_old_ai_input_proc, h, m, w, l);
}
void send_ai_message() {
    if (!g_ai_input) return;
    if (!connected) { add_ai_message("系统", "未连接服务器"); return; }
    if (g_ai_waiting) return;
    char buf[4096]; GetWindowTextA(g_ai_input, buf, 4096); string ms(buf); if (ms.empty()) return;
    add_ai_message("我", ms); send_msg("[AI_REQ]" + ms); SetWindowTextA(g_ai_input, ""); g_ai_waiting = true; set_ai_status("AI 正在思考..."); update_ai_send_stop_ui();
}
void layout_ai_dialog(int w, int h) {
    if (w < SC(620)) w = SC(620); if (h < SC(560)) h = SC(560);
    int padding = SC(12), status_h = SC(20), input_h = SC(74), btn_w = SC(92), top_h = SC(30), top_y = SC(58), top_right = w - padding;
    if (g_ai_font_down_btn) SetWindowPos(g_ai_font_down_btn, NULL, top_right - SC(52), top_y, SC(52), top_h, SWP_NOZORDER);
    if (g_ai_font_up_btn) SetWindowPos(g_ai_font_up_btn, NULL, top_right - SC(110), top_y, SC(52), top_h, SWP_NOZORDER);
    HWND clear_btn = GetDlgItem(g_ai_dialog, 3002);
    if (clear_btn) SetWindowPos(clear_btn, NULL, top_right - SC(110) - SC(72) - SC(6), top_y, SC(72), top_h, SWP_NOZORDER);
    int canvas_y = top_y + top_h + SC(6);
    int canvas_h = h - canvas_y - input_h - status_h - 3 * padding;
    if (canvas_h < SC(160)) canvas_h = SC(160);
    if (g_ai_canvas) SetWindowPos(g_ai_canvas, NULL, padding, canvas_y, w - 2 * padding, canvas_h, SWP_NOZORDER);
    int status_y = canvas_y + canvas_h + SC(2);
    if (g_ai_status) SetWindowPos(g_ai_status, NULL, padding, status_y, w - 2 * padding, status_h, SWP_NOZORDER);
    int input_y = h - input_h - padding;
    int input_x = padding, input_w = w - 2 * padding - btn_w - SC(10);
    if (g_ai_input) SetWindowPos(g_ai_input, NULL, input_x + SC(10), input_y + SC(6), input_w - SC(20), input_h - SC(12), SWP_NOZORDER);
    if (g_ai_send_btn) SetWindowPos(g_ai_send_btn, NULL, w - padding - btn_w, input_y, btn_w, input_h, SWP_NOZORDER);
    if (g_ai_stop_btn) SetWindowPos(g_ai_stop_btn, NULL, w - padding - btn_w, input_y, btn_w, input_h, SWP_NOZORDER);
    if (g_ai_canvas) { RECT rc; GetClientRect(g_ai_canvas, &rc); g_ai_view_width = rc.right; g_ai_view_height = rc.bottom; }
    // v8.9.7：画布宽度变化后清缓存重算气泡高度，让气泡宽度自适应生效
    {
        static int s_ai_last_w = 0;
        if (g_ai_view_width != s_ai_last_w) {
            s_ai_last_w = g_ai_view_width;
            for (size_t i = 0; i < g_ai_messages.size(); ++i) g_ai_messages[i].height_cached = false;
            recalc_ai_layout();
        }
    }
    { int _maxsy = g_ai_total_height - g_ai_view_height; if (_maxsy < 0) _maxsy = 0; if (g_ai_scroll_y > _maxsy) g_ai_scroll_y = _maxsy; if (g_ai_scroll_y < 0) g_ai_scroll_y = 0; update_ai_scrollbar(); }
    InvalidateRect(g_ai_dialog, NULL, TRUE);
}
LRESULT CALLBACK AIDialogProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            g_ai_dialog = hwnd;
            g_ai_canvas = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL, 0, 0, 0, 0, hwnd, (HMENU)3100, NULL, NULL);
            SetWindowLongPtrA(g_ai_canvas, GWLP_WNDPROC, (LONG_PTR)AICanvasProc);
            g_ai_status = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            g_ai_input = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_WANTRETURN, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            g_ai_send_btn = CreateWindowExA(0, "BUTTON", "发送", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)3001, NULL, NULL);
            g_ai_stop_btn = CreateWindowExA(0, "BUTTON", "停止", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)3005, NULL, NULL);
            ShowWindow(g_ai_stop_btn, SW_HIDE);
            CreateWindowExA(0, "BUTTON", "清空", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)3002, NULL, NULL);
            g_ai_font_up_btn = CreateWindowExA(0, "BUTTON", "A+", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)3003, NULL, NULL);
            g_ai_font_down_btn = CreateWindowExA(0, "BUTTON", "A-", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)3004, NULL, NULL);
            create_dlg_close_btn(hwnd, SC(780), 3006);
            ShowWindow(g_ai_status, SW_HIDE);
            g_old_ai_input_proc = (WNDPROC)SetWindowLongPtrA(g_ai_input, GWLP_WNDPROC, (LONG_PTR)AIInputSubclassProc);
            SendMessageA(g_ai_input, WM_SETFONT, (WPARAM)g_font, TRUE); SendMessageA(g_ai_status, WM_SETFONT, (WPARAM)g_small_font, TRUE);
            if (g_ai_messages.empty()) add_ai_message("AI", "你好！有什么可以帮你的？");
            else { recalc_ai_layout(); update_ai_scrollbar(); }
            RECT rc; GetClientRect(hwnd, &rc); layout_ai_dialog(rc.right, rc.bottom);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc); int w = rc.right, h = rc.bottom;
            ThemeFull& st = g_themes_full[current_theme];
            draw_round_rect(hdc, 0, 0, w, h, SC(16), st.panel_bg, st.titlebar, true);
            draw_dlg_titlebar(hdc, w, "AI 助手");
            int pad = SC(12), in_h = SC(74), btn_w = SC(92), in_y = h - in_h - pad;
            int in_x = pad, in_w = w - 2 * pad - btn_w - SC(10);
            draw_round_rect(hdc, in_x, in_y, in_w, in_h, SC(10), input_well_color(), input_well_border(), true);
            EndPaint(hwnd, &ps); return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC dc = (HDC)wp; ThemeFull& st = g_themes_full[current_theme];
            SetTextColor(dc, st.status_fg); SetBkColor(dc, st.panel_bg);
            return (LRESULT)g_panel_bg;
        }
        case WM_CTLCOLOREDIT: {
            HDC dc = (HDC)wp; ThemeFull& st = g_themes_full[current_theme];
            SetTextColor(dc, st.edit_fg); SetBkColor(dc, input_well_color());
            return (LRESULT)(g_well_bg ? g_well_bg : g_edit_bg);
        }
        case WM_DRAWITEM: {
            DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp; if (!d) return 0;
            RECT r = d->rcItem; int bw = r.right - r.left, bh = r.bottom - r.top;
            if (bw <= 0 || bh <= 0) return 0;
            int id = d->CtlID;
            bool pressed = (d->itemState & ODS_SELECTED) != 0;
            if (id == 3006) {
                ThemeFull& cst = g_themes_full[current_theme];
                COLORREF close_bg = pressed ? RGB(220, 70, 70) : cst.titlebar;
                HBRUSH hb = CreateSolidBrush(close_bg); FillRect(d->hDC, &r, hb); DeleteObject(hb);
                HFONT cf = CreateFontA(SC(16), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
                HFONT ocf = (HFONT)SelectObject(d->hDC, cf); SetTextColor(d->hDC, RGB(255, 255, 255)); SetBkMode(d->hDC, TRANSPARENT);
                DrawTextA(d->hDC, "×", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(d->hDC, ocf); DeleteObject(cf); return 0;
            }
            bool primary = (id == 3001);
            ThemeFull& bt = g_themes_full[current_theme];
            COLORREF bg, bd, tx;
            if (primary) { bg = pressed ? bt.titlebar : bt.bubble_self; bd = bg; tx = RGB(255, 255, 255); }
            else if (id == 3005) {
                if (current_theme == 1) { bg = pressed ? RGB(254, 226, 226) : RGB(255, 241, 242); bd = RGB(240, 180, 180); tx = RGB(200, 50, 50); }
                else { bg = pressed ? RGB(96, 42, 46) : RGB(58, 34, 38); bd = RGB(150, 70, 70); tx = RGB(255, 150, 150); }
            }
            else {
                if (current_theme == 1) { bg = pressed ? RGB(226, 232, 240) : RGB(243, 244, 246); bd = RGB(222, 228, 236); tx = RGB(55, 65, 81); }
                else { bg = pressed ? bt.edit_bg : bt.status_bg; bd = bt.edit_bg; tx = bt.normal_fg; }
            }
            fill_owner_button_base(d->hDC, r);
            draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(8), bg, bd, true);
            const char* label = (id == 3001) ? "发送" : (id == 3005) ? "停止" : (id == 3002) ? "清空" : (id == 3003) ? "A+" : (id == 3004) ? "A-" : "";
            HFONT bf = CreateFontA(SC(13), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
            HFONT obf = (HFONT)SelectObject(d->hDC, bf); SetTextColor(d->hDC, tx); SetBkMode(d->hDC, TRANSPARENT);
            RECT tr = r; if (pressed) tr.top += 1;
            DrawTextA(d->hDC, label, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(d->hDC, obf); DeleteObject(bf); return 0;
        }
        case WM_LBUTTONDOWN: { POINT pt = { LOWORD(lp), HIWORD(lp) }; if (pt.y < SC(52)) { ReleaseCapture(); SendMessageA(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0); } return 0; }
        case WM_SIZE: { layout_ai_dialog(LOWORD(lp), HIWORD(lp)); return 0; }
        case WM_GETMINMAXINFO: { MINMAXINFO* mmi = (MINMAXINFO*)lp; mmi->ptMinTrackSize.x = 450; mmi->ptMinTrackSize.y = 450; return 0; }
        case WM_COMMAND: {
            int id = LOWORD(wp);
            if (id == 3001) send_ai_message();
            else if (id == 3005) { send_msg("[AI_STOP]"); g_ai_waiting = false; set_ai_status("已停止生成"); update_ai_send_stop_ui(); }
            else if (id == 3002) { g_ai_messages.clear(); recalc_ai_layout(); update_ai_scrollbar(); InvalidateRect(g_ai_canvas, NULL, TRUE); send_msg("[AI_CLEAR]"); add_ai_message("系统", "对话已清空"); }
            else if (id == 3003) { if (g_ai_font_size < 32) { g_ai_font_size += 2; for (auto& m : g_ai_messages) m.height_cached = false; recalc_ai_layout(); update_ai_scrollbar(); InvalidateRect(g_ai_canvas, NULL, TRUE); } }
            else if (id == 3004) { if (g_ai_font_size > 8) { g_ai_font_size -= 2; for (auto& m : g_ai_messages) m.height_cached = false; recalc_ai_layout(); update_ai_scrollbar(); InvalidateRect(g_ai_canvas, NULL, TRUE); } }
            else if (id == 3006) { DestroyWindow(hwnd); }
            break;
        }
        case WM_CLOSE: { DestroyWindow(hwnd); return 0; }
        case WM_DESTROY: {
            g_ai_dialog = NULL; g_ai_canvas = NULL; g_ai_input = NULL; g_ai_send_btn = NULL;
            g_ai_status = NULL; g_ai_font_up_btn = NULL; g_ai_font_down_btn = NULL; g_ai_stop_btn = NULL; return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}
void open_ai_dialog() {
    if (g_ai_dialog && IsWindow(g_ai_dialog)) { ShowWindow(g_ai_dialog, SW_SHOW); SetForegroundWindow(g_ai_dialog); return; }
    static bool registered = false;
    if (!registered) {
        WNDCLASSA wc = {}; wc.lpfnWndProc = AIDialogProc; wc.hInstance = GetModuleHandle(NULL);
        wc.lpszClassName = "AIDialogClassV883"; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL; RegisterClassA(&wc); registered = true;
    }
    RECT ai_owner_rc; GetWindowRect(g_hwnd, &ai_owner_rc);
    RECT wa = { 0, 0, 0, 0 }; SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
    int wa_w = wa.right - wa.left, wa_h = wa.bottom - wa.top;
    int ai_w = SC(780), ai_h = SC(820);
    if (ai_w > wa_w - SC(16)) ai_w = wa_w - SC(16);
    if (ai_h > wa_h - SC(16)) ai_h = wa_h - SC(16);
    int ai_x = ai_owner_rc.left + ((ai_owner_rc.right - ai_owner_rc.left) - ai_w) / 2;
    int ai_y = ai_owner_rc.top + ((ai_owner_rc.bottom - ai_owner_rc.top) - ai_h) / 2;
    if (ai_x < wa.left + SC(8)) ai_x = wa.left + SC(8);
    if (ai_y < wa.top + SC(8)) ai_y = wa.top + SC(8);
    if (ai_x + ai_w > wa.right - SC(8)) ai_x = wa.right - SC(8) - ai_w;
    if (ai_y + ai_h > wa.bottom - SC(8)) ai_y = wa.bottom - SC(8) - ai_h;
    g_ai_dialog = CreateWindowExA(WS_EX_TOOLWINDOW, "AIDialogClassV883", "AI 助手", WS_POPUP | WS_CLIPCHILDREN, ai_x, ai_y, ai_w, ai_h, g_hwnd, NULL, GetModuleHandle(NULL), NULL);
    if (g_ai_dialog) apply_dlg_rgn(g_ai_dialog, ai_w, ai_h);
    if (g_ai_dialog) {
        ShowWindow(g_ai_dialog, SW_SHOW); SetForegroundWindow(g_ai_dialog);
        RECT rca; GetClientRect(g_ai_dialog, &rca);
        layout_ai_dialog(rca.right, rca.bottom);
        recalc_ai_layout();
        g_ai_scroll_y = g_ai_total_height - g_ai_view_height; if (g_ai_scroll_y < 0) g_ai_scroll_y = 0;
        update_ai_scrollbar(); InvalidateRect(g_ai_canvas, NULL, TRUE);
    }
}
void EnableDPIAware() {
    HMODULE hUser32 = LoadLibraryA("user32.dll");
    if (hUser32) {
        typedef BOOL (WINAPI *SetDpiCtxFunc)(HANDLE); SetDpiCtxFunc pSetCtx = (SetDpiCtxFunc)GetProcAddress(hUser32, "SetProcessDpiAwarenessContext");
        if (pSetCtx && pSetCtx((HANDLE)-4)) return;
        typedef BOOL (WINAPI *SPDAFunc)(); SPDAFunc pSPDA = (SPDAFunc)GetProcAddress(hUser32, "SetProcessDPIAware");
        if (pSPDA && pSPDA()) return;
    }
    HMODULE hShcore = LoadLibraryA("shcore.dll");
    if (hShcore) { typedef HRESULT (WINAPI *SPDAFunc2)(int); SPDAFunc2 pSPDA2 = (SPDAFunc2)GetProcAddress(hShcore, "SetProcessDpiAwareness"); if (pSPDA2) pSPDA2(1); }
}
// ---------- 服务器召回监听（UDP，服务器可在掉线后主动唤醒本机重连） ----------
void start_wake_listener() {
    if (g_wake_sock != INVALID_SOCKET) return;
    for (int p = 8898; p < 8908; p++) {
        SOCKET u = socket(AF_INET, SOCK_DGRAM, 0);
        if (u == INVALID_SOCKET) return;
        sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_addr.s_addr = INADDR_ANY; a.sin_port = htons((unsigned short)p);
        if (bind(u, (sockaddr*)&a, sizeof(a)) != SOCKET_ERROR) { g_wake_sock = u; g_wake_port = p; break; }
        closesocket(u);
    }
    if (g_wake_sock == INVALID_SOCKET) return;
    thread([]() {
        char buf[128]; DWORD tv = 1000;
        setsockopt(g_wake_sock, SOL_SOCKET, SO_RCVTIMEO, (char*)&tv, sizeof(tv));
        while (running) {
            sockaddr_in from; int fl = sizeof(from);
            int r = recvfrom(g_wake_sock, buf, 127, 0, (sockaddr*)&from, &fl);
            if (r <= 0) continue;
            buf[(r < 127) ? r : 127] = 0;
            if (strstr(buf, "LAN_CHAT_RELINK") && g_hwnd) PostMessageA(g_hwnd, WM_SERVER_CLOSED, 0, 0);
        }
    }).detach();
}
// ---------- in-process auto reconnect ----------
void start_reconnect() {
    if (g_reconnecting) return;
    if (connected && sock != INVALID_SOCKET) return;
    g_reconnecting = true;
    if (g_conn_btn) EnableWindow(g_conn_btn, FALSE);   // 重连中禁止手动连接，避免并发操作同一 sock
    if (sock != INVALID_SOCKET) { closesocket(sock); sock = INVALID_SOCKET; }
    SetWindowTextA(g_status_label, "  连接断开，正在自动重连...");
    thread([]() {
        string ip = g_last_addr; int port = 8888;
        size_t c = ip.find(":"); if (c != string::npos) { port = atoi(ip.c_str() + c + 1); ip = ip.substr(0, c); }
        if (ip.empty()) ip = "127.0.0.1";
        string nick = g_last_nick, pwd = g_last_pwd, want_room = g_last_room;
        int delays[10] = {1, 2, 3, 5, 8, 10, 12, 15, 20, 30};   // v8.9.8 #56: 阶梯退避，封顶 30s
        for (int attempt = 0; attempt < 10; ++attempt) {
            if (!running) { g_reconnecting = false; return; }
            Sleep(delays[attempt] * 1000);
            char st[64]; sprintf(st, "  自动重连中 %d/10 ...", attempt + 1); SetWindowTextA(g_status_label, st);
            SOCKET s2 = socket(AF_INET, SOCK_STREAM, 0);
            if (s2 == INVALID_SOCKET) continue;
            u_long nb = 1; ioctlsocket(s2, FIONBIO, &nb);
            sockaddr_in a; a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = inet_addr(ip.c_str());
            connect(s2, (sockaddr*)&a, sizeof(a));
            fd_set fw; FD_ZERO(&fw); FD_SET(s2, &fw); timeval tv = {3, 0};
            if (select(0, NULL, &fw, NULL, &tv) <= 0) { closesocket(s2); continue; }
            nb = 0; ioctlsocket(s2, FIONBIO, &nb); { int sndt = 3000; setsockopt(s2, SOL_SOCKET, SO_SNDTIMEO, (const char*)&sndt, sizeof(sndt)); }
            sock = s2;
            string welcome = recv_msg_s(s2);
            if (welcome != "[WELCOME]") { closesocket(s2); sock = INVALID_SOCKET; continue; }
            send_msg("0|" + nick + "|" + pwd);
            string ar = recv_msg_s(s2);
            if (ar.find("[AUTH_OK]") == 0) {
                if (ar.length() > 10) my_nickname = ar.substr(10);
                connected = true; running = true; g_reconnecting = false; g_last_online = true;
                send_msg("[HELLO]" + string(MY_VERSION));
                if (g_wake_port > 0) send_msg("[UDP]" + to_string(g_wake_port));
                if (!want_room.empty() && want_room != "大厅") { current_room = want_room; send_msg("[JOINROOM]" + current_room); }
                PostMessageA(g_hwnd, WM_USER + 105, 0, 0);
                return;
            }
            closesocket(s2); sock = INVALID_SOCKET;
        }
        g_reconnecting = false;
        PostMessageA(g_hwnd, WM_USER + 106, 0, 0);
    }).detach();
}
// v8.9.8 #56: 重连成功后按序补发断线期间缓存的聊天消息；再次断线/发送失败则把剩余放回队首
void flush_send_outbox() {
    vector<string> pending;
    { lock_guard<mutex> lk(g_outbox_mu); pending.swap(g_send_outbox); }
    if (pending.empty()) return;
    thread([pending]() {
        for (size_t i = 0; i < pending.size(); ++i) {
            if (!connected || sock == INVALID_SOCKET) {
                lock_guard<mutex> lk(g_outbox_mu);
                g_send_outbox.insert(g_send_outbox.begin(), pending.begin() + i, pending.end());
                return;
            }
            if (!send_msg(pending[i])) {
                lock_guard<mutex> lk(g_outbox_mu);
                g_send_outbox.insert(g_send_outbox.begin(), pending.begin() + i, pending.end());
                return;
            }
        }
    }).detach();
}
// ==================== 设置窗口 (v8.9.1) ====================
// ============ v8.9.4 设置随账号迁移（走服务端 [SET_GET] / [SET_PUT]） ============
static string srv_recv_line(SOCKET s) {
    string out; char c;
    for (int guard = 0; guard < 8192; guard++) { int r = recv(s, &c, 1, 0); if (r <= 0) break; if (c == '\n') break; if (c != '\r') out += c; }
    return out;
}
static bool srv_call(const string& req, string& resp, string& err) {
    string addr = g_last_addr;
    char b[256] = {0}; if (addr.empty() && g_ip_edit) { GetWindowTextA(g_ip_edit, b, 256); addr = b; }
    if (addr.empty()) addr = "127.0.0.1:8888";
    size_t cp = addr.find(':'); string ip = (cp == string::npos) ? addr : addr.substr(0, cp);
    int port = (cp == string::npos) ? 8888 : atoi(addr.substr(cp + 1).c_str());
    SOCKET ts = socket(AF_INET, SOCK_STREAM, 0); if (ts == INVALID_SOCKET) { err = "创建连接失败"; return false; }
    sockaddr_in sa = {0}; sa.sin_family = AF_INET; sa.sin_port = htons((unsigned short)port); sa.sin_addr.s_addr = inet_addr(ip.c_str());
    unsigned long nb = 1; ioctlsocket(ts, FIONBIO, &nb);
    connect(ts, (sockaddr*)&sa, sizeof(sa));
    fd_set wf; FD_ZERO(&wf); FD_SET(ts, &wf); timeval tv = { 3, 0 };
    if (select(0, NULL, &wf, NULL, &tv) <= 0) { closesocket(ts); err = "连不上服务器"; return false; }
    u_long mode = 0; ioctlsocket(ts, FIONBIO, &mode);
    DWORD rto = 3000; setsockopt(ts, SOL_SOCKET, SO_RCVTIMEO, (char*)&rto, sizeof(rto));
    string w = srv_recv_line(ts);
    if (w != "[WELCOME]") { closesocket(ts); err = "服务器应答异常"; return false; }
    string out = req + "\n";
    send(ts, out.c_str(), (int)out.size(), 0);
    resp = srv_recv_line(ts);
    closesocket(ts);
    return true;
}
static string settings_pack() {
    char b[512]; sprintf(b, "theme=%d;font=%d;clip=%d;sound=%d;autoscan=%d", current_theme, current_font_size, g_clipboard_enabled ? 1 : 0, g_notify_sound ? 1 : 0, g_auto_scan ? 1 : 0);
    return string(b);
}
static void settings_unpack(const string& s) {
    bool theme_changed = false, font_changed = false;
    size_t p = 0;
    while (p < s.size()) {
        size_t e = s.find(';', p); if (e == string::npos) e = s.size();
        string kv = s.substr(p, e - p); size_t eq = kv.find('=');
        if (eq != string::npos) {
            string k = kv.substr(0, eq), v = kv.substr(eq + 1);
            if (k == "theme") { int t = atoi(v.c_str()); if (t >= 0 && t <= 2 && t != current_theme) { current_theme = t; theme_changed = true; if (g_theme_cb) SendMessageA(g_theme_cb, CB_SETCURSEL, t, 0); } }
            else if (k == "font") { int fs = atoi(v.c_str()); if (fs >= 10 && fs <= 40) { current_font_size = fs; font_changed = true; } }
            else if (k == "clip") g_clipboard_enabled = (atoi(v.c_str()) != 0);
            else if (k == "sound") g_notify_sound = (atoi(v.c_str()) != 0);
            else if (k == "autoscan") g_auto_scan = (atoi(v.c_str()) != 0);
        }
        p = e + 1;
    }
    if (theme_changed) apply_theme();
    if (font_changed) { refresh_all_fonts(); layout_and_refresh(win_w, win_h); }
    if (g_clipboard_check) { SetWindowTextA(g_clipboard_check, g_clipboard_enabled ? "[v] 图片同步" : "[ ] 图片同步"); SendMessageA(g_clipboard_check, BM_SETCHECK, g_clipboard_enabled ? BST_CHECKED : BST_UNCHECKED, 0); }
    save_config();
}
static bool sync_push(string& msg) {
    if (g_sync_nick.empty() || g_sync_pwd.empty()) { msg = "先登录账号再同步设置"; return false; }
    string resp, err;
    if (!srv_call("[SET_PUT]" + g_sync_nick + "|" + g_sync_pwd + "|" + settings_pack(), resp, err)) { msg = err; return false; }
    if (resp.find("[SET_OK]") == 0) { msg = "已上传到账号 " + g_sync_nick; return true; }
    msg = resp.find("[SET_FAIL]") == 0 ? ("上传失败：" + resp.substr(10)) : "上传失败";
    return false;
}
static bool sync_pull(string& msg) {
    if (g_sync_nick.empty() || g_sync_pwd.empty()) { msg = "先登录账号再同步设置"; return false; }
    string resp, err;
    if (!srv_call("[SET_GET]" + g_sync_nick + "|" + g_sync_pwd, resp, err)) { msg = err; return false; }
    if (resp.find("[SET_DATA]") == 0) { settings_unpack(resp.substr(10)); msg = "已从账号 " + g_sync_nick + " 恢复设置"; return true; }
    msg = resp.find("[SET_FAIL]") == 0 ? ("读取失败：" + resp.substr(10)) : "读取失败";
    return false;
}
#define SET_W 420
#define SET_H 600
static HWND g_set_dlg = NULL, g_set_theme_cb = NULL, g_set_font_val = NULL, g_set_clip_chk = NULL, g_set_voice_cb = NULL;
#define WM_SYNC_RESULT (WM_USER + 141)   // v8.9.5: 设置同步完成通知
static atomic<bool> g_sync_busy(false);
// v8.9.5: 设置同步挪到后台线程。旧版在按钮回调里同步 connect + recv，
// 最长 3 秒建连 + 3 秒读，点一下面板就冻住六秒。
static void sync_start_async(bool push) {
    if (g_sync_nick.empty() || g_sync_pwd.empty()) { notice(g_set_dlg, "同步失败", "先登录账号再同步设置", NOTICE_WARN); return; }
    bool expect = false;
    if (!g_sync_busy.compare_exchange_strong(expect, true)) return;   // 上一次还没回来
    string nick = g_sync_nick, pwd = g_sync_pwd;
    thread([nick, pwd, push]() {
        int code = 111;
        string payload, resp, err;
        if (push) {
            if (srv_call("[SET_PUT]" + nick + "|" + pwd + "|" + settings_pack(), resp, err)) {
                if (resp.find("[SET_OK]") == 0) { code = 100; payload = "已上传到账号 " + nick; }
                else payload = resp.find("[SET_FAIL]") == 0 ? ("上传失败：" + resp.substr(10)) : "上传失败";
            } else payload = err;
        } else {
            if (srv_call("[SET_GET]" + nick + "|" + pwd, resp, err)) {
                if (resp.find("[SET_DATA]") == 0) { code = 110; payload = resp.substr(10); }
                else payload = resp.find("[SET_FAIL]") == 0 ? ("读取失败：" + resp.substr(10)) : "读取失败";
            } else payload = err;
        }
        char* pc = new char[payload.size() + 1];
        strcpy(pc, payload.c_str());
        HWND target = g_set_dlg;
        if (target && IsWindow(target)) { if (!PostMessageA(target, WM_SYNC_RESULT, (WPARAM)code, (LPARAM)pc)) delete[] pc; }
        else delete[] pc;
        g_sync_busy = false;
    }).detach();
}
void apply_font_change(int delta) {
    int n = current_font_size + delta;
    if (n < 10 || n > 40) return;
    current_font_size = n;
    refresh_all_fonts(); layout_and_refresh(win_w, win_h);
    for (auto& m : g_group_messages) m.height_cached = false;
    recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE);
}
static LRESULT CALLBACK SetDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        acct_create_fonts();
        // 卡片A 外观与字号
        g_set_theme_cb = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, SC(112), SC(98), SC(268), SC(200), h, (HMENU)3201, NULL, NULL);
        for (int i = 0; i < 3; i++) SendMessageA(g_set_theme_cb, CB_ADDSTRING, 0, (LPARAM)themes[i].name.c_str());
        SendMessageA(g_set_theme_cb, CB_ADDSTRING, 0, (LPARAM)"跟随系统");
        SendMessageA(g_set_theme_cb, CB_SETCURSEL, g_theme_follow ? 3 : current_theme, 0);
        SendMessageA(g_set_theme_cb, WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);
        CreateWindowExA(0, "BUTTON", "A-", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(112), SC(138), SC(56), SC(32), h, (HMENU)3202, NULL, NULL);
        g_set_font_val = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, SC(176), SC(138), SC(56), SC(32), h, NULL, NULL, NULL);
        SendMessageA(g_set_font_val, WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);
        char fb[16]; sprintf(fb, "%d", current_font_size); SetWindowTextA(g_set_font_val, fb);
        CreateWindowExA(0, "BUTTON", "A+", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(240), SC(138), SC(56), SC(32), h, (HMENU)3203, NULL, NULL);
        // 卡片B 通用开关（owner-draw 复选框，去掉深色原生白框）
        g_set_clip_chk = CreateWindowExA(0, "BUTTON", "图片同步", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_OWNERDRAW, SC(40), SC(228), SC(340), SC(28), h, (HMENU)3204, NULL, NULL);
        SendMessageA(g_set_clip_chk, WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);
        if (g_clipboard_enabled) SendMessageA(g_set_clip_chk, BM_SETCHECK, BST_CHECKED, 0);
        CreateWindowExA(0, "BUTTON", "启动时自动扫描局域网", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_OWNERDRAW, SC(40), SC(262), SC(340), SC(28), h, (HMENU)3207, NULL, NULL);
        SendMessageA(GetDlgItem(h, 3207), WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);
        if (g_auto_scan) SendMessageA(GetDlgItem(h, 3207), BM_SETCHECK, BST_CHECKED, 0);
        CreateWindowExA(0, "BUTTON", "新消息提示音", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_OWNERDRAW, SC(40), SC(296), SC(340), SC(28), h, (HMENU)3208, NULL, NULL);
        SendMessageA(GetDlgItem(h, 3208), WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);
        if (g_notify_sound) SendMessageA(GetDlgItem(h, 3208), BM_SETCHECK, BST_CHECKED, 0);
        // 卡片C 语音音质
        g_set_voice_cb = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, SC(128), SC(372), SC(252), SC(200), h, (HMENU)3212, NULL, NULL);
        SendMessageA(g_set_voice_cb, CB_ADDSTRING, 0, (LPARAM)"标准 16 kHz");
        SendMessageA(g_set_voice_cb, CB_ADDSTRING, 0, (LPARAM)"省流量 8 kHz");
        SendMessageA(g_set_voice_cb, CB_SETCURSEL, g_voice_rate == 16000 ? 0 : 1, 0);
        SendMessageA(g_set_voice_cb, WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);
        // 卡片D 账号与设置同步
        CreateWindowExA(0, "BUTTON", "上传设置", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(40), SC(478), SC(164), SC(36), h, (HMENU)3209, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "恢复设置", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(216), SC(478), SC(164), SC(36), h, (HMENU)3210, NULL, NULL);
        if (g_sync_nick.empty()) { EnableWindow(GetDlgItem(h, 3209), FALSE); EnableWindow(GetDlgItem(h, 3210), FALSE); }
        // 底部按钮：取消（次）在左，保存（主）在右
        CreateWindowExA(0, "BUTTON", "取消", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(96), SC(548), SC(120), SC(40), h, (HMENU)3211, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "保存", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(228), SC(548), SC(168), SC(40), h, (HMENU)3205, NULL, NULL);
        create_dlg_close_btn(h, SC(SET_W), 3206);
        apply_dlg_rgn(h, SC(SET_W), SC(SET_H));
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc); int w = rc.right;
        ThemeFull& st = g_themes_full[current_theme];
        draw_round_rect(hdc, 0, 0, w, SC(SET_H), SC(16), st.panel_bg, st.titlebar, true);
        draw_dlg_titlebar(hdc, w, "设置");
        // 四张分组卡片
        draw_round_rect(hdc, SC(24), SC(64), SC(372), SC(120), SC(12), st.edit_bg, st.status_bg, true);
        draw_round_rect(hdc, SC(24), SC(196), SC(372), SC(136), SC(12), st.edit_bg, st.status_bg, true);
        draw_round_rect(hdc, SC(24), SC(344), SC(372), SC(64), SC(12), st.edit_bg, st.status_bg, true);
        draw_round_rect(hdc, SC(24), SC(420), SC(372), SC(116), SC(12), st.edit_bg, st.status_bg, true);
        // 组标题
        acct_text(hdc, g_acct_sub_font, st.section_fg, SC(40), SC(72), SC(200), SC(20), "外观与字号", DT_LEFT | DT_SINGLELINE);
        acct_text(hdc, g_acct_sub_font, st.section_fg, SC(40), SC(204), SC(200), SC(20), "通用开关", DT_LEFT | DT_SINGLELINE);
        acct_text(hdc, g_acct_sub_font, st.section_fg, SC(40), SC(352), SC(200), SC(20), "语音", DT_LEFT | DT_SINGLELINE);
        acct_text(hdc, g_acct_sub_font, st.section_fg, SC(40), SC(428), SC(240), SC(20), "账号与设置同步", DT_LEFT | DT_SINGLELINE);
        // 字段标签
        acct_text(hdc, g_acct_label_font, st.normal_fg, SC(40), SC(100), SC(64), SC(26), "主题", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        acct_text(hdc, g_acct_label_font, st.normal_fg, SC(40), SC(140), SC(64), SC(26), "字号", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        acct_text(hdc, g_acct_sub_font, st.status_fg, SC(304), SC(142), SC(76), SC(24), "范围 10–40", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        acct_text(hdc, g_acct_label_font, st.normal_fg, SC(40), SC(374), SC(80), SC(26), "语音音质", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        // 账号状态与同步说明
        { char ab[512]; sprintf(ab, "%s%s", g_sync_nick.empty() ? "未登录账号（登录后可同步设置）" : "已登录 ", g_sync_nick.empty() ? "" : g_sync_nick.c_str());
          acct_text(hdc, g_acct_sub_font, st.status_fg, SC(40), SC(450), SC(340), SC(22), ab, DT_LEFT | DT_VCENTER | DT_SINGLELINE); }
        acct_text(hdc, g_acct_sub_font, st.status_fg, SC(40), SC(516), SC(340), SC(18), "主题 / 字号 / 开关跟随账号，换电脑点「恢复设置」。", DT_LEFT | DT_SINGLELINE);
        EndPaint(h, &ps); return 0;
    }
    case WM_CTLCOLORSTATIC: { HDC dc = (HDC)wp; ThemeFull& st = g_themes_full[current_theme]; SetTextColor(dc, st.normal_fg); SetBkColor(dc, st.edit_bg); return (LRESULT)g_edit_bg; }
    case WM_CTLCOLOREDIT: { HDC dc = (HDC)wp; ThemeFull& st = g_themes_full[current_theme]; SetTextColor(dc, st.normal_fg); SetBkColor(dc, st.edit_bg); return (LRESULT)g_edit_bg; }
    case WM_CTLCOLORLISTBOX: { HDC dc = (HDC)wp; ThemeFull& st = g_themes_full[current_theme]; SetTextColor(dc, st.normal_fg); SetBkColor(dc, st.edit_bg); return (LRESULT)g_edit_bg; }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp; if (!d) return 0;
        RECT r = d->rcItem; int bw = r.right - r.left, bh = r.bottom - r.top;
        if (bw <= 0 || bh <= 0) return 0;
        if (d->CtlID == 3206) {
            bool p2 = (d->itemState & ODS_SELECTED) != 0;
            HBRUSH hb2 = CreateSolidBrush(RGB(45, 104, 235)); FillRect(d->hDC, &r, hb2); DeleteObject(hb2);
            draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(8), p2 ? RGB(29, 78, 216) : RGB(74, 128, 246), CLR_INVALID, true);
            acct_text(d->hDC, g_acct_title_font, RGB(255, 255, 255), r.left, r.top, bw, bh, "×", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            return 0;
        }
        if (d->CtlID == 3204 || d->CtlID == 3207 || d->CtlID == 3208) {
            ThemeFull& stc = g_themes_full[current_theme];
            HBRUSH cbb = CreateSolidBrush(stc.edit_bg); FillRect(d->hDC, &r, cbb); DeleteObject(cbb);
            bool checked = (d->itemState & ODS_CHECKED) != 0;
            int box = SC(18), by = r.top + (bh - box) / 2, bx = r.left + SC(2);
            COLORREF boxBg = checked ? stc.bubble_self : stc.status_bg;
            draw_round_rect(d->hDC, bx, by, box, box, SC(4), boxBg, checked ? stc.bubble_self : stc.status_fg, true);
            if (checked) {
                HPEN pen = CreatePen(PS_SOLID, SC(2), RGB(255, 255, 255)); HPEN op = (HPEN)SelectObject(d->hDC, pen);
                POINT pts[3] = { { bx + SC(4), by + SC(9) }, { bx + SC(7), by + SC(13) }, { bx + SC(14), by + SC(5) } };
                Polyline(d->hDC, pts, 3); SelectObject(d->hDC, op); DeleteObject(pen);
            }
            const char* cl = (d->CtlID == 3204) ? "图片同步" : (d->CtlID == 3207 ? "启动时自动扫描局域网" : "新消息提示音");
            acct_text(d->hDC, g_acct_label_font, stc.normal_fg, r.left + SC(28), r.top, bw - SC(30), bh, cl, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            return 0;
        }
        bool enabled = IsWindowEnabled(d->hwndItem);
        bool primary = (d->CtlID == 3205);
        bool pressed = enabled && ((d->itemState & ODS_SELECTED) != 0);
        COLORREF bg, bd, tx;
        if (!enabled) { ThemeFull& std = g_themes_full[current_theme]; bg = std.status_bg; bd = std.status_bg; tx = std.status_fg; }
        else theme_flat_button_colors(primary, pressed, bg, bd, tx);
        ThemeFull& stb = g_themes_full[current_theme];
        HBRUSH base = CreateSolidBrush((d->CtlID == 3209 || d->CtlID == 3210) ? stb.edit_bg : stb.panel_bg);
        FillRect(d->hDC, &r, base); DeleteObject(base);
        draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(10), bg, bd, true);
        const char* label = (d->CtlID == 3205) ? "保存" : (d->CtlID == 3202 ? "A-" : (d->CtlID == 3203 ? "A+" : (d->CtlID == 3209 ? "上传设置" : (d->CtlID == 3210 ? "恢复设置" : "取消"))));
        acct_text(d->hDC, g_acct_btn_font, tx, r.left, r.top + (pressed ? 1 : 0), bw, bh, label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { LOWORD(lp), HIWORD(lp) };
        if (pt.y < SC(52)) { ReleaseCapture(); SendMessageA(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 3201 && HIWORD(wp) == CBN_SELCHANGE) {
            int sel = (int)SendMessageA(g_set_theme_cb, CB_GETCURSEL, 0, 0);
            if (sel == 3) { g_theme_follow = 1; current_theme = (get_system_theme() == 0) ? 0 : 1; }
            else { g_theme_follow = 0; if (sel >= 0 && sel <= 2) current_theme = sel; }
            if (g_theme_cb) SendMessageA(g_theme_cb, CB_SETCURSEL, g_theme_follow ? 3 : current_theme, 0);
            save_config();
            apply_theme();
        }
        else if (id == 3202 || id == 3203) {
            apply_font_change(id == 3203 ? 2 : -2);
            char fb[16]; sprintf(fb, "%d", current_font_size); SetWindowTextA(g_set_font_val, fb);
        }
        else if (id == 3204) {
            g_clipboard_enabled = (SendMessageA(g_set_clip_chk, BM_GETCHECK, 0, 0) == BST_CHECKED);
            if (g_clipboard_check) {
                SetWindowTextA(g_clipboard_check, g_clipboard_enabled ? "[√] 图片同步" : "[ ] 图片同步");
                SendMessageA(g_clipboard_check, BM_SETCHECK, g_clipboard_enabled ? BST_CHECKED : BST_UNCHECKED, 0);
            }
        }
        else if (id == 3207) { g_auto_scan = (SendMessageA(GetDlgItem(h, 3207), BM_GETCHECK, 0, 0) == BST_CHECKED); save_config(); }
        else if (id == 3208) { g_notify_sound = (SendMessageA(GetDlgItem(h, 3208), BM_GETCHECK, 0, 0) == BST_CHECKED); save_config(); }
        else if (id == 3212 && HIWORD(wp) == CBN_SELCHANGE) {
            int sel = (int)SendMessageA(g_set_voice_cb, CB_GETCURSEL, 0, 0);
            g_voice_rate = (sel == 0) ? 16000 : 8000;
            save_config();
            if (g_voice_btn && !g_voice_rec) SetWindowTextA(g_voice_btn, "语音");
        }
        else if (id == 3209) { sync_start_async(true); }
        else if (id == 3210) { sync_start_async(false); }
        else if (id == 3205 || id == 3206 || id == 3211) { save_config(); DestroyWindow(h); }
        return 0;
    }
    case WM_SYNC_RESULT: {
        char* pc = (char*)lp;
        string m = pc ? pc : "";
        delete[] pc;
        if (wp == 110) { settings_unpack(m); notice(h, "同步", ("已从账号 " + g_sync_nick + " 恢复设置").c_str(), NOTICE_INFO); }
        else if (wp == 100) notice(h, "同步", m.c_str(), NOTICE_INFO);
        else notice(h, "同步失败", m.c_str(), NOTICE_WARN);
        InvalidateRect(h, NULL, TRUE);
        g_sync_busy = false;
        return 0;
    }
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: g_set_dlg = NULL; g_set_theme_cb = NULL; g_set_font_val = NULL; g_set_clip_chk = NULL; return 0;
    }
    return DefWindowProc(h, m, wp, lp);
}
void open_settings_dialog(HWND owner) {
    if (g_set_dlg && IsWindow(g_set_dlg)) { SetForegroundWindow(g_set_dlg); return; }
    WNDCLASSA wc = {};
    wc.lpfnWndProc = SetDlgProc; wc.hInstance = GetModuleHandleA(NULL); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL; wc.lpszClassName = "SetDlgV886"; RegisterClassA(&wc);
    RECT rc; GetWindowRect(owner, &rc);
    int dw = SC(SET_W), dh = SC(SET_H);
    int dx = rc.left + ((rc.right - rc.left) - dw) / 2, dy = rc.top + ((rc.bottom - rc.top) - dh) / 2;
    g_set_dlg = CreateWindowExA(WS_EX_TOOLWINDOW, "SetDlgV886", "设置", WS_POPUP | WS_CLIPCHILDREN, dx, dy, dw, dh, owner, NULL, GetModuleHandleA(NULL), NULL);
    if (g_set_dlg) { ShowWindow(g_set_dlg, SW_SHOW); SetForegroundWindow(g_set_dlg); }
}
// ==================== end settings ====================
// ==================== 帮助窗口 (v9.0.0) ====================
#define HELP_W 580
#define HELP_H 640
static HWND g_help_dlg = NULL, g_help_edit = NULL;
static string help_full_text() {
    string s;
    s += "局域网聊天客户端 v9.0.0  使用帮助\r\n\r\n";
    s += "【快速上手】\r\n";
    s += "  1. 顶部输入服务器 IP:端口（默认 8888），点「连接」。\r\n";
    s += "  2. 输入昵称进入房间；左侧可切换房间、查看在线成员。\r\n";
    s += "  3. 回车发送，Shift+回车换行；输入框支持直接拖入文件。\r\n\r\n";
    s += "【聊天与消息】\r\n";
    s += "  · 回车 / Shift+回车：发送 / 换行；上、下箭头调出历史输入。\r\n";
    s += "  · 右键自己 2 分钟内的消息可撤回；本人 120 秒内可「编辑此消息」，回车保存、Esc 取消。\r\n";
    s += "  · 输入 @ 弹出成员列表；右键消息可「引用回复」。\r\n";
    s += "  · 单勾 = 服务器已收到；双勾 = 房间里有人已读。\r\n";
    s += "  · 双击在线成员昵称，自动填入 /w 昵称 私聊指令。\r\n";
    s += "  · 快捷指令：/me 动作  /roll [上限]  /shrug  /w 昵称 内容  /clear  /help。\r\n\r\n";
    s += "【语音消息】\r\n";
    s += "  · 按住麦克风按钮说话，松开发送；上滑取消，最长 30 秒自动发送。\r\n";
    s += "  · 收到语音可在程序内直接播放；设置里可切 16kHz 标准 / 8kHz 省流量。\r\n\r\n";
    s += "【文件与图片】\r\n";
    s += "  · 拖文件到窗口即可发送，大文件自动分块，断网重连后可续传。\r\n";
    s += "  · 双击聊天里的文件：图片应用内预览，视频 / 音乐调用系统默认程序。\r\n";
    s += "  · 勾选「图片同步」后，Ctrl+C 复制的图片会自动发送。\r\n\r\n";
    s += "【搜索与导出】\r\n";
    s += "  · Ctrl+F 或标题栏「搜索消息」，双击结果跳转到原消息。\r\n";
    s += "  · 点「导出」可按关键词、起止日期、是否含系统消息筛选，存为单文件 HTML。\r\n\r\n";
    s += "【AI 助手】\r\n";
    s += "  · 点「AI 助手」打开对话窗，支持代码块、长文本断行与深色主题。\r\n\r\n";
    s += "【游戏空间】\r\n";
    s += "  · 点工具栏「游戏」进入，三张卡片：狼人杀 / 剧本杀 / 谁是卧底。\r\n";
    s += "  · 先进等待厅，人齐了点「开始」；也可以点「加 AI」让 AI 玩家补位。\r\n";
    s += "  · 剧本杀与谁是卧底的题目、AI 的发言和投票，都由服务端实时调用大模型生成。\r\n";
    s += "  · 发言阶段在底部输入一句话，回车发送；投票阶段点左侧玩家投票。\r\n";
    s += "  · 「邀请」把服务器内其他人拉进房间；对方在大厅顶部看到邀请条，点一下即进房。\r\n\r\n";
    s += "【其他】\r\n";
    s += "  · 「扫描」列出局域网内全部服务器，双击直接连接。\r\n";
    s += "  · 主题、字号、提示音、自动扫描与语音音质在「设置」中调整，可随账号同步。\r\n";
    s += "  · 断线后自动重连，离线消息进入发件箱，重连后按序补发。\r\n";
    s += "  · 关闭主窗会收到托盘，点托盘图标恢复；真正退出请用标题栏「退出程序」。\r\n\r\n";
    s += "【v9.0.0 更新】\r\n";
    s += "  新增游戏空间：狼人杀 / 剧本杀 / 谁是卧底，AI 现场出题、AI 玩家真实调模型发言投票；\r\n";
    s += "  大厅可邀请服务器内其他人加入，进房有转场动画。帮助与设置界面重排，操作入口更集中。\r\n";
    return s;
}
static LRESULT CALLBACK HelpDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        acct_create_fonts();
        g_help_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
            SC(24), SC(102), SC(532), SC(472), h, (HMENU)3400, NULL, NULL);
        SendMessageA(g_help_edit, WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);
        SetWindowTextA(g_help_edit, help_full_text().c_str());
        CreateWindowExA(0, "BUTTON", "打开设置", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(24), SC(586), SC(150), SC(40), h, (HMENU)3402, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "关闭", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(406), SC(586), SC(150), SC(40), h, (HMENU)3401, NULL, NULL);
        create_dlg_close_btn(h, SC(HELP_W), 3403);
        apply_dlg_rgn(h, SC(HELP_W), SC(HELP_H));
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc); int w = rc.right;
        ThemeFull& st = g_themes_full[current_theme];
        draw_round_rect(hdc, 0, 0, w, SC(HELP_H), SC(16), st.panel_bg, st.titlebar, true);
        draw_dlg_titlebar(hdc, w, "使用帮助");
        acct_text(hdc, g_acct_sub_font, st.status_fg, SC(24), SC(62), SC(532), SC(24), "客户端 v9.0.0 · 操作说明与快捷键（内容可滚动、可选中复制）", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        draw_round_rect(hdc, SC(22), SC(100), SC(536), SC(476), SC(12), st.edit_bg, st.status_bg, true);
        EndPaint(h, &ps); return 0;
    }
    case WM_CTLCOLOREDIT: { HDC dc = (HDC)wp; ThemeFull& st = g_themes_full[current_theme]; SetTextColor(dc, st.normal_fg); SetBkColor(dc, st.edit_bg); return (LRESULT)g_edit_bg; }
    case WM_CTLCOLORSTATIC: { HDC dc = (HDC)wp; ThemeFull& st = g_themes_full[current_theme]; SetTextColor(dc, st.normal_fg); SetBkColor(dc, st.panel_bg); return (LRESULT)g_panel_bg; }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp; if (!d) return 0;
        RECT r = d->rcItem; int bw = r.right - r.left, bh = r.bottom - r.top;
        if (bw <= 0 || bh <= 0) return 0;
        if (d->CtlID == 3403) {
            bool p2 = (d->itemState & ODS_SELECTED) != 0;
            HBRUSH hb2 = CreateSolidBrush(RGB(45, 104, 235)); FillRect(d->hDC, &r, hb2); DeleteObject(hb2);
            draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(8), p2 ? RGB(29, 78, 216) : RGB(74, 128, 246), CLR_INVALID, true);
            acct_text(d->hDC, g_acct_title_font, RGB(255, 255, 255), r.left, r.top, bw, bh, "×", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            return 0;
        }
        bool primary = (d->CtlID == 3401);
        bool pressed = (d->itemState & ODS_SELECTED) != 0;
        COLORREF bg, bd, tx; theme_flat_button_colors(primary, pressed, bg, bd, tx);
        fill_owner_button_base(d->hDC, r);
        draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(10), bg, bd, true);
        const char* label = (d->CtlID == 3401) ? "关闭" : "打开设置";
        acct_text(d->hDC, g_acct_btn_font, tx, r.left, r.top + (pressed ? 1 : 0), bw, bh, label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { LOWORD(lp), HIWORD(lp) };
        if (pt.y < SC(52)) { ReleaseCapture(); SendMessageA(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 3401 || id == 3403) { DestroyWindow(h); }
        else if (id == 3402) { open_settings_dialog(g_hwnd); }
        return 0;
    }
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: g_help_dlg = NULL; g_help_edit = NULL; return 0;
    }
    return DefWindowProc(h, m, wp, lp);
}
void open_help_dialog(HWND owner) {
    if (g_help_dlg && IsWindow(g_help_dlg)) { SetForegroundWindow(g_help_dlg); return; }
    WNDCLASSA wc = {};
    wc.lpfnWndProc = HelpDlgProc; wc.hInstance = GetModuleHandleA(NULL); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL; wc.lpszClassName = "HelpDlgV899"; RegisterClassA(&wc);
    RECT rc; GetWindowRect(owner, &rc);
    int dw = SC(HELP_W), dh = SC(HELP_H);
    int dx = rc.left + ((rc.right - rc.left) - dw) / 2, dy = rc.top + ((rc.bottom - rc.top) - dh) / 2;
    g_help_dlg = CreateWindowExA(WS_EX_TOOLWINDOW, "HelpDlgV899", "使用帮助", WS_POPUP | WS_CLIPCHILDREN, dx, dy, dw, dh, owner, NULL, GetModuleHandleA(NULL), NULL);
    if (g_help_dlg) { ShowWindow(g_help_dlg, SW_SHOW); SetForegroundWindow(g_help_dlg); }
}
// ==================== end help ====================
// 窗口跑到屏幕外时拉回工作区中央
void ensure_window_on_screen(HWND h) {
    RECT wr; GetWindowRect(h, &wr);
    RECT wa; SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN), vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN), vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    bool outside = (wr.right < vx + 240) || (wr.bottom < vy + 120) || (wr.left > vx + vw - 240) || (wr.top > vy + vh - 120);
    if (!outside) return;
    int w = wr.right - wr.left, hh = wr.bottom - wr.top;
    int x = wa.left + ((wa.right - wa.left) - w) / 2, y = wa.top + ((wa.bottom - wa.top) - hh) / 2;
    if (x < wa.left) x = wa.left;
    if (y < wa.top) y = wa.top;
    SetWindowPos(h, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
// ============ v8.9.4 表情面板（独立弹出窗，尺寸按物理像素算，不会被遮挡/裁切） ============
#define EMOJI_COLS 8
#define EMOJI_CELL 54
#define EMOJI_TIMER 11
static bool g_emoji_class_registered = false;
static int g_emoji_hover = -1;
struct EmojiMetrics {
    int cell, pad, title_h, rows, pw, ph;
};
static EmojiMetrics emoji_metrics() {
    EmojiMetrics m;
    m.cell = SC(EMOJI_CELL); if (m.cell < 24) m.cell = 24;
    m.pad = SC(14);
    m.title_h = SC(30);
    m.rows = (g_emoji_count + EMOJI_COLS - 1) / EMOJI_COLS;
    if (m.rows < 1) m.rows = 1;
    m.pw = EMOJI_COLS * m.cell + m.pad * 2;
    m.ph = m.title_h + m.rows * m.cell + m.pad;
    return m;
}
static void emoji_panel_screen_rect(int w, int h, RECT& rc) {
    EmojiMetrics m = emoji_metrics();
    ClientRects r; client_rects(w, h, r);
    POINT o = { 0, 0 }; if (g_hwnd) ClientToScreen(g_hwnd, &o);
    rc.bottom = o.y + SC(r.inputCard.top) - SC(10);
    rc.top = rc.bottom - m.ph;
    if (g_emoji_btn) {
        RECT br; GetWindowRect(g_emoji_btn, &br); rc.right = br.right;
    } else {
        rc.right = o.x + SC(r.emojiBtn.right);
    }
    rc.left = rc.right - m.pw;
    int sw = GetSystemMetrics(SM_CXSCREEN);
    if (rc.left < 4) { rc.left = 4; rc.right = rc.left + m.pw; }
    if (rc.right > sw - 4) { rc.right = sw - 4; rc.left = rc.right - m.pw; }
    if (rc.top < 4) { rc.top = 4; rc.bottom = rc.top + m.ph; }
}
void emoji_panel_hide() {
    if (g_hwnd) KillTimer(g_hwnd, EMOJI_TIMER);
    if (g_emoji_panel) ShowWindow(g_emoji_panel, SW_HIDE);
    g_emoji_show = false;
    g_emoji_hover = -1;
}
static void emoji_panel_insert(int idx) {
    if (!g_input || idx < 0 || idx >= g_emoji_count) return;
    string code = ":" + string(g_emoji_defs[idx].code) + ":";
    SendMessageA(g_input, EM_REPLACESEL, TRUE, (LPARAM)code.c_str());
    SetFocus(g_input);
    emoji_panel_hide();
    quick_send();
}
static int emoji_panel_hit(HWND h, int mx, int my) {
    EmojiMetrics m = emoji_metrics();
    RECT cr; GetClientRect(h, &cr);
    int gx = (cr.right - EMOJI_COLS * m.cell) / 2;
    if (gx < m.pad) gx = m.pad;
    if (mx < gx || my < m.title_h) return -1;
    int col = (mx - gx) / m.cell, row = (my - m.title_h) / m.cell;
    if (col < 0 || col >= EMOJI_COLS || row < 0) return -1;
    int idx = row * EMOJI_COLS + col;
    if (idx >= g_emoji_count) return -1;
    return idx;
}
LRESULT CALLBACK EmojiPanelProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        if (rc.right <= 0 || rc.bottom <= 0) { EndPaint(h, &ps); return 0; }
        ThemeFull& t = g_themes_full[current_theme];
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HBITMAP ob = (HBITMAP)SelectObject(mem, bmp);
        HBRUSH bgb = CreateSolidBrush(t.panel_bg); FillRect(mem, &rc, bgb); DeleteObject(bgb);
        draw_round_rect(mem, 0, 0, rc.right, rc.bottom, SC(10), t.panel_bg, t.status_bg, true);
        EmojiMetrics mm = emoji_metrics();
        HFONT of = (HFONT)SelectObject(mem, g_small_font);
        SetTextColor(mem, t.section_fg); SetBkMode(mem, TRANSPARENT);
        RECT tr = { mm.pad, SC(6), rc.right - mm.pad, SC(6) + mm.title_h };
        string em_title = g_emoji_hover >= 0 ? ("彩色表情 · " + string(g_emoji_defs[g_emoji_hover].label) + "（点击发送）") : "彩色表情    点一下直接发送";
        DrawTextA(mem, em_title.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        RECT sep = { mm.pad, mm.title_h - SC(1), rc.right - mm.pad, mm.title_h };
        HBRUSH sep_b = CreateSolidBrush(t.status_bg); FillRect(mem, &sep, sep_b); DeleteObject(sep_b);
        int sz = mm.cell - SC(10);
        int gx = (rc.right - EMOJI_COLS * mm.cell) / 2;
        if (gx < mm.pad) gx = mm.pad;
        for (int i = 0; i < g_emoji_count; i++) {
            int col = i % EMOJI_COLS, row = i / EMOJI_COLS;
            int cxp = gx + col * mm.cell, cyp = mm.title_h + row * mm.cell;
            if (cxp + mm.cell > rc.right || cyp + mm.cell > rc.bottom) continue;
            if (g_emoji_hover == i) {
                draw_round_rect(mem, cxp, cyp, mm.cell, mm.cell, SC(8), t.status_bg, t.bubble_self, true);
            }
            draw_emoji(mem, cxp + (mm.cell - sz) / 2, cyp + (mm.cell - sz) / 2 + SC(1), sz, i, t.panel_bg);
        }
        SelectObject(mem, of);
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps); return 0;
    }
    case WM_MOUSEMOVE: {
        int idx = emoji_panel_hit(h, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (idx != g_emoji_hover) { g_emoji_hover = idx; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 }; TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE: { g_emoji_hover = -1; InvalidateRect(h, NULL, FALSE); return 0; }
    case WM_LBUTTONDOWN: {
        int idx = emoji_panel_hit(h, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (idx >= 0) emoji_panel_insert(idx);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: InvalidateRect(h, NULL, TRUE); return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}
void emoji_panel_toggle(int w, int h) {
    if (!g_emoji_panel) {
        if (!g_emoji_class_registered) {
            WNDCLASSEXA wc; ZeroMemory(&wc, sizeof(wc));
            wc.cbSize = sizeof(wc); wc.style = CS_HREDRAW | CS_VREDRAW;
            wc.lpfnWndProc = EmojiPanelProc;
            wc.hInstance = GetModuleHandleA(NULL);
            wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
            wc.lpszClassName = "EmojiPanel893";
            if (RegisterClassExA(&wc)) g_emoji_class_registered = true;
        }
        g_emoji_panel = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, "EmojiPanel893", "", WS_POPUP,
                                        0, 0, 10, 10, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
        if (!g_emoji_panel) return;
        SetWindowLongPtrA(g_emoji_panel, GWLP_WNDPROC, (LONG_PTR)EmojiPanelProc);
    }
    RECT rc; emoji_panel_screen_rect(w, h, rc);
    SetWindowPos(g_emoji_panel, HWND_TOP, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                 SWP_SHOWWINDOW | SWP_FRAMECHANGED);
    g_emoji_show = true; g_emoji_hover = -1;
    RedrawWindow(g_emoji_panel, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    // 面板不靠悬停收起，只靠点击空白/失焦/再点按钮收起
}
// ================= 自绘房间下拉（替掉原生 COMBOBOX） =================
static int room_item_h() { return SC(34); }
static void room_menu_hide() {
    if (g_room_menu) ShowWindow(g_room_menu, SW_HIDE);
    g_room_hover = -1;
}
static void room_pick(int idx) {
    if (idx < 0 || idx >= (int)rooms.size()) return;
    string new_room = rooms[idx];
    while (!new_room.empty() && new_room.back() == ' ') new_room.pop_back();
    if (new_room.find("[私密]") != string::npos) {
        size_t p = new_room.find("[私密]"); new_room = new_room.substr(0, p);
        notice(g_hwnd, "提示", "这是私密房间，需要密码。\n在聊天输入框输入 /pwd 密码 后发送即可进入。", NOTICE_INFO);
        add_group_message("系统", "[系统] 请输入 /pwd 密码 进入私密房间: " + new_room, false, true, false, RGB(255, 180, 0));
        return;
    }
    current_room = new_room;
    send_msg("[JOINROOM]" + current_room);
    g_hist_last_id.clear(); g_hist_busy = false;
    g_group_messages.clear(); recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE);
    add_group_message("系统", "[系统] 房间: " + current_room, false, true, false, RGB(80, 180, 80));
    update_room_combo_show();
}
static int room_menu_show_items() {
    int n = (int)rooms.size(); if (n < 1) n = 1;
    int mx = 8; return n < mx ? n : mx;
}
static int room_menu_hit(HWND h, int my) {
    int pad = SC(8), ih = room_item_h();
    int idx = g_room_top + (my - pad) / (ih > 0 ? ih : 1);
    if (my < pad) return -1;
    if (idx < 0 || idx >= (int)rooms.size()) return -1;
    return idx;
}
LRESULT CALLBACK RoomMenuProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        if (rc.right <= 0 || rc.bottom <= 0) { EndPaint(h, &ps); return 0; }
        ThemeFull& t = g_themes_full[current_theme];
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HBITMAP ob = (HBITMAP)SelectObject(mem, bmp);
        HBRUSH bg = CreateSolidBrush(t.panel_bg); FillRect(mem, &rc, bg); DeleteObject(bg);
        draw_round_rect(mem, 1, 1, rc.right - 2, rc.bottom - 2, SC(10), t.panel_bg, t.status_bg, true);
        HFONT of = (HFONT)SelectObject(mem, g_font);
        int pad = SC(8), ih = room_item_h();
        for (int i = 0; i < (int)rooms.size(); i++) {
            int y = pad + (i - g_room_top) * ih;
            if (y + ih > rc.bottom - pad + 1) break;
            bool cur = (rooms[i] == current_room);
            if (i == g_room_hover) draw_round_rect(mem, SC(6), y, rc.right - SC(12), ih - SC(2), SC(7), t.status_bg, CLR_INVALID, true);
            else if (cur) draw_round_rect(mem, SC(6), y, rc.right - SC(12), ih - SC(2), SC(7), input_well_color(), CLR_INVALID, true);
            SetTextColor(mem, cur ? t.bubble_self : t.normal_fg); SetBkMode(mem, TRANSPARENT);
            RECT tr = { SC(16), y, rc.right - SC(34), y + ih };
            DrawTextA(mem, rooms[i].c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (cur) {
                SetTextColor(mem, t.bubble_self);
                RECT mr = { rc.right - SC(34), y, rc.right - SC(12), y + ih };
                DrawTextA(mem, "●", -1, &mr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }
        SelectObject(mem, of);
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps); return 0;
    }
    case WM_MOUSEMOVE: {
        int idx = room_menu_hit(h, GET_Y_LPARAM(lp));
        if (idx != g_room_hover) { g_room_hover = idx; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 }; TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE: { g_room_hover = -1; InvalidateRect(h, NULL, FALSE); return 0; }
    case WM_LBUTTONDOWN: {
        int idx = room_menu_hit(h, GET_Y_LPARAM(lp));
        if (idx >= 0) { room_pick(idx); }
        room_menu_hide();
        return 0;
    }
    case WM_MOUSEWHEEL: {
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        int maxTop = (int)rooms.size() - room_menu_show_items();
        if (maxTop < 0) maxTop = 0;
        if (delta < 0) g_room_top++; else g_room_top--;
        if (g_room_top < 0) g_room_top = 0;
        if (g_room_top > maxTop) g_room_top = maxTop;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_ACTIVATE: { if (LOWORD(wp) == WA_INACTIVE) room_menu_hide(); return 0; }
    case WM_ERASEBKGND: return 1;
    }
    return DefWindowProcA(h, m, wp, lp);
}
void room_menu_show() {
    if (!g_room_btn) return;
    if (!g_room_menu) {
        if (!g_room_menu_cls) {
            WNDCLASSEXA wc; ZeroMemory(&wc, sizeof(wc));
            wc.cbSize = sizeof(wc); wc.style = CS_HREDRAW | CS_VREDRAW;
            wc.lpfnWndProc = RoomMenuProc;
            wc.hInstance = GetModuleHandleA(NULL);
            wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
            wc.lpszClassName = "RoomMenu896";
            if (RegisterClassExA(&wc)) g_room_menu_cls = true;
        }
        g_room_menu = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, "RoomMenu896", "", WS_POPUP,
                                      0, 0, 10, 10, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
        if (!g_room_menu) return;
    }
    RECT br; GetWindowRect(g_room_btn, &br);
    int w = br.right - br.left;
    int show = room_menu_show_items();
    int h = SC(16) + show * room_item_h();
    int x = br.left, y = br.bottom + SC(4);
    RECT wa; SystemParametersInfoA(0x0030 /*SPI_GETWORKAREA*/, 0, &wa, 0);
    if (y + h > wa.bottom - SC(8)) y = br.top - h - SC(4);
    if (y < wa.top + SC(4)) y = wa.top + SC(4);
    g_room_top = 0;
    g_room_hover = -1;
    SetWindowPos(g_room_menu, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, SC(20), SC(20));
    SetWindowRgn(g_room_menu, rgn, TRUE);
    RedrawWindow(g_room_menu, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    SetForegroundWindow(g_room_menu);
}
void room_menu_toggle() {
    if (g_room_menu && IsWindowVisible(g_room_menu)) room_menu_hide();
    else room_menu_show();
}
// ==================== v9.0-alpha 游戏空间 ====================
static RECT g_gg_card[3], g_gg_close, g_gg_btn[4], g_gg_log, g_gg_players, g_gg_hall;
static int g_gg_btnn = 0;
static string g_gg_inv_from;
static int g_gg_inv_id = 0, g_gg_inv_type = 0;
static bool g_gg_inv_on = false;

static vector<string> gg_split(const string& s, char d) {
    vector<string> o; size_t st = 0;
    while (true) {
        size_t p = s.find(d, st);
        if (p == string::npos) { o.push_back(s.substr(st)); break; }
        o.push_back(s.substr(st, p - st)); st = p + 1;
    }
    return o;
}
static vector<string> gg_lines(const string& s) {
    vector<string> o; size_t st = 0;
    if (s.empty()) return o;
    while (true) {
        size_t p = s.find('\n', st);
        string line = (p == string::npos) ? s.substr(st) : s.substr(st, p - st);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) o.push_back(line);
        if (p == string::npos) break;
        st = p + 1;
    }
    return o;
}
static COLORREF gg_accent(int t) {
    if (t == 1) return RGB(206, 72, 84);
    if (t == 2) return RGB(150, 96, 210);
    return RGB(0, 168, 176);
}
static const char* gg_name(int t) {
    if (t == 1) return "狼人杀";
    if (t == 2) return "剧本杀";
    return "谁是卧底";
}
static const char* gg_sub(int t) {
    if (t == 1) return "狼人 · 预言家 · 女巫 · 平民 · 夜间行动";
    if (t == 2) return "AI 现写剧本 · 分幕搜证 · 投票指认";
    return "AI 出题 · 一句话描述 · 投票揪人";
}
static const char* gg_phase_txt(int p) {
    if (p == 0) return "等待开始";
    if (p == 1) return "发言阶段";
    if (p == 2) return "投票阶段";
    if (p == 4) return "夜间行动";
    return "已结束";
}
static void gg_round_r(HDC dc, RECT r, int rad, COLORREF fill, COLORREF bd) {
    HBRUSH b = CreateSolidBrush(fill); HPEN p = CreatePen(PS_SOLID, 1, bd);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, rad, rad);
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
}
static void gg_txt(HDC dc, const string& s, RECT r, COLORREF c, HFONT f, UINT fmt) {
    SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT);
    HGDIOBJ of = NULL; if (f) of = SelectObject(dc, f);
    DrawTextA(dc, s.c_str(), -1, &r, fmt);
    if (of) SelectObject(dc, of);
}

// 转场缓动：easeOutCubic 用于缩放/展开，easeOutBack 用于卡片弹入
static float gg_ease_out_cubic(float p) { if (p <= 0.0f) return 0.0f; if (p >= 1.0f) return 1.0f; float q = 1.0f - p; return 1.0f - q * q * q; }
static float gg_ease_out_back(float p) { if (p <= 0.0f) return 0.0f; if (p >= 1.0f) return 1.0f; float c1 = 1.70158f, c3 = c1 + 1.0f, q = p - 1.0f; return 1.0f + c3 * q * q * q + c1 * q * q; }

static void gg_layout(int W, int H) {
    int hd = SC(46), pad = SC(22), i;
    g_gg_close = { W - SC(44), 0, W, hd };
    for (i = 0; i < 3; i++) g_gg_card[i] = { 0, 0, 0, 0 };
    g_gg_hall = { 0, 0, 0, 0 };
    g_gg_log = { 0, 0, 0, 0 };
    g_gg_players = { 0, 0, 0, 0 };
    g_gg_btnn = 0;
    if (g_game_view == 0) {
        int cy = hd + SC(54), chh = SC(186);
        int cw = (W - pad * 2 - SC(36)) / 3;
        for (i = 0; i < 3; i++) {
            int x = pad + i * (cw + SC(18));
            g_gg_card[i] = { x, cy, x + cw, cy + chh };
        }
        g_gg_hall = { pad, cy + chh + SC(52), W - pad, H - SC(12) };
    } else {
        int iy = hd + SC(72);
        g_gg_players = { pad, iy, pad + SC(228), H - SC(92) };
        g_gg_log = { g_gg_players.right + SC(14), iy, W - pad, H - SC(92) };
        int bw = SC(92), bh = SC(30), bx = W - pad, by = H - SC(56);
        for (i = 3; i >= 0; i--) { bx -= bw; g_gg_btn[i] = { bx, by, bx + bw, by + bh }; bx -= SC(10); }
        g_gg_btnn = 4;
    }
}

// 邀请浮层几何：面板、手动输入框、邀请按钮、候选首行 y、候选行数（绘制与点击共用）
static void gg_who_geom(int W, int H, RECT& pr, RECT& ie, RECT& ib, int& ry0, int& rows) {
    int cnt = (int)g_game_who.size();
    rows = cnt < 1 ? 1 : (cnt > 8 ? 8 : cnt);
    int pw = SC(360);
    int phh = SC(42) + SC(34) + SC(10) + (cnt > 0 ? rows * SC(32) : SC(58)) + SC(12);
    pr = { (W - pw) / 2, (H - phh) / 2, (W + pw) / 2, (H + phh) / 2 };
    int iy = pr.top + SC(42);
    ie = { pr.left + SC(12), iy, pr.right - SC(12) - SC(78), iy + SC(34) };
    ib = { ie.right + SC(8), iy, pr.right - SC(12), iy + SC(34) };
    ry0 = iy + SC(44);
}

static void gg_paint(HWND hwnd, HDC hdc0) {
    RECT rc; GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    if (W < 10 || H < 10) return;
    gg_layout(W, H);
    HDC dc = CreateCompatibleDC(hdc0);
    HBITMAP bmp = CreateCompatibleBitmap(hdc0, W, H);
    HGDIOBJ obm = SelectObject(dc, bmp);
    ThemeFull& t = g_themes_full[current_theme];
    HBRUSH bgb = CreateSolidBrush(t.bg); FillRect(dc, &rc, bgb); DeleteObject(bgb);
    int hd = SC(46), pad = SC(22);
    HFONT hf = g_font, ht = (g_title_font ? g_title_font : g_font), hs = (g_small_font ? g_small_font : g_font);

    float open_e = gg_ease_out_cubic(g_game_open_p);
    int barW = (int)(W * open_e), barX = (W - barW) / 2, seg = barW / 3;
    for (int i = 0; i < 3; i++) {
        RECT s = { barX + i * seg, 0, barX + (i == 2 ? barW : (i + 1) * seg), SC(3) };
        HBRUSH b = CreateSolidBrush(gg_accent(i + 1)); FillRect(dc, &s, b); DeleteObject(b);
    }
    RECT trc = { pad - (int)((1.0f - open_e) * SC(12)), 0, g_gg_close.left - SC(8), hd };
    gg_txt(dc, "游戏空间", trc, t.titlebar_fg, ht, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    if (g_game_hover == 1) { HBRUSH b = CreateSolidBrush(RGB(196, 62, 62)); FillRect(dc, &g_gg_close, b); DeleteObject(b); }
    gg_txt(dc, "X", g_gg_close, (g_game_hover == 1 ? RGB(255, 255, 255) : t.status_fg), hf,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    if (g_game_view == 0) {
        int hallDy = (int)((1.0f - open_e) * SC(18));
        g_gg_hall.top += hallDy; g_gg_hall.bottom += hallDy;
        RECT sub = { pad, hd + SC(8), W - pad, hd + SC(40) };
        gg_txt(dc, "挑一个玩法，拉服务器里的人一起玩，也可以塞几个 AI 玩家进去", sub, t.status_fg, hs,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        for (int i = 0; i < 3; i++) {
            // 三张卡片在幕布掀开后依次弹入：延迟 + 缩放 + 上滑
            float cp = (g_game_open_p - 0.50f - i * 0.08f) / 0.35f;
            if (cp < 0.0f) cp = 0.0f; if (cp > 1.0f) cp = 1.0f;
            float ce = gg_ease_out_back(cp);
            RECT crd = g_gg_card[i];
            int ccx = (crd.left + crd.right) / 2, ccy = (crd.top + crd.bottom) / 2;
            float csc = 0.90f + 0.10f * ce;
            int chw = (int)((crd.right - crd.left) / 2 * csc), chh = (int)((crd.bottom - crd.top) / 2 * csc);
            int cdy = (int)((1.0f - ce) * SC(26));
            crd = { ccx - chw, ccy - chh + cdy, ccx + chw, ccy + chh + cdy };
            bool hv = (g_game_hover == 10 + i);
            COLORREF acc = gg_accent(i + 1);
            gg_round_r(dc, crd, SC(12), hv ? t.panel_bg : t.edit_bg, hv ? acc : t.status_bg);
            RECT top = { crd.left + SC(1), crd.top + SC(1), crd.right - SC(1), crd.top + SC(54) };
            gg_round_r(dc, top, SC(12), acc, acc);
            RECT nrc = { crd.left + SC(16), crd.top + SC(4), crd.right - SC(12), crd.top + SC(50) };
            gg_txt(dc, gg_name(i + 1), nrc, RGB(255, 255, 255), ht, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            RECT s2 = { crd.left + SC(16), crd.top + SC(70), crd.right - SC(16), crd.top + SC(132) };
            gg_txt(dc, gg_sub(i + 1), s2, t.normal_fg, hs, DT_LEFT | DT_WORDBREAK);
            string tip = (i == 0) ? "狼人夜战 · 5~10 人" : ((i == 1) ? "AI 编剧 · 多人搜证" : "AI 出词 · 3~8 人");
            RECT tg = { crd.left + SC(16), crd.bottom - SC(44), crd.right - SC(14), crd.bottom - SC(14) };
            gg_txt(dc, tip, tg, acc, hs, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            RECT dot = { crd.left + SC(16), crd.bottom - SC(48), crd.left + SC(60), crd.bottom - SC(45) };
            HBRUSH b = CreateSolidBrush(acc); FillRect(dc, &dot, b); DeleteObject(b);
        }
        RECT htt = { pad, g_gg_hall.top - SC(32), W - pad, g_gg_hall.top - SC(6) };
        gg_txt(dc, "进行中的房间", htt, t.section_fg, hf, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        if (g_gg_inv_on) {
            RECT iv = { g_gg_hall.left + SC(12), g_gg_hall.top + SC(8), g_gg_hall.right - SC(12), g_gg_hall.top + SC(38) };
            gg_round_r(dc, iv, SC(8), gg_accent(g_gg_inv_type), gg_accent(g_gg_inv_type));
            gg_txt(dc, "邀请：" + g_gg_inv_from + " 开了「" + gg_name(g_gg_inv_type) + "」，点这里加入房间 #" + to_string(g_gg_inv_id),
                   iv, RGB(255, 255, 255), hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        gg_round_r(dc, g_gg_hall, SC(10), t.chat_bg, t.status_bg);
        int ry = g_gg_hall.top + (g_gg_inv_on ? SC(46) : SC(10));
        int rh = SC(34);
        if (g_game_hall.empty()) {
            RECT e = { g_gg_hall.left + SC(16), ry, g_gg_hall.right - SC(16), ry + SC(30) };
            gg_txt(dc, "暂时没有房间，点上面任意一张卡片就能开一局", e, t.status_fg, hs,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        } else {
            for (size_t i = 0; i < g_game_hall.size() && ry + rh <= g_gg_hall.bottom - SC(6); i++) {
                vector<string> f = gg_split(g_game_hall[i], '|');
                if (f.size() < 6) continue;
                RECT row = { g_gg_hall.left + SC(8), ry, g_gg_hall.right - SC(8), ry + rh - SC(4) };
                bool hv = (g_game_hover == 100 + (int)i);
                if (hv) gg_round_r(dc, row, SC(8), t.edit_bg, gg_accent(atoi(f[1].c_str())));
                string line = "#" + f[0] + "  " + gg_name(atoi(f[1].c_str())) + "   房主 " + f[2] + "   "
                            + f[3] + "/" + f[4] + "   " + (f[5] == "1" ? "进行中" : "等待中");
                RECT lr = { row.left + SC(10), row.top, row.right - SC(80), row.bottom };
                gg_txt(dc, line, lr, t.normal_fg, hs, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                RECT jr = { row.right - SC(74), row.top, row.right - SC(8), row.bottom };
                gg_txt(dc, "加入 >", jr, gg_accent(atoi(f[1].c_str())), hs, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
                ry += rh;
            }
        }
        // 开场 splash 幕布：中心 Logo 弹入 + 扩散光环 + 扫光，随后幕布上掀露出大厅
        if (g_game_open_p < 1.0f) {
            float lift = (g_game_open_p < 0.55f) ? 0.0f : gg_ease_out_cubic((g_game_open_p - 0.55f) / 0.45f);
            int curtainTop = (int)(-lift * H);
            RECT curtain = { 0, curtainTop, W, H + curtainTop };
            HBRUSH cb = CreateSolidBrush(t.bg); FillRect(dc, &curtain, cb); DeleteObject(cb);
            for (int i = 0; i < 3; i++) {
                RECT cs = { i * (W / 3), curtainTop, (i == 2 ? W : (i + 1) * (W / 3)), curtainTop + SC(4) };
                HBRUSH cb2 = CreateSolidBrush(gg_accent(i + 1)); FillRect(dc, &cs, cb2); DeleteObject(cb2);
            }
            int ccx = W / 2, ccy = H / 2 + curtainTop;
            COLORREF acc = gg_accent(1);
            float ringP = gg_ease_out_cubic(g_game_open_p / 0.55f);
            if (ringP > 0.0f) {
                for (int ri = 0; ri < 2; ri++) {
                    int rr = (int)(SC(150) * ringP) - ri * SC(26);
                    if (rr > SC(4)) {
                        HPEN pen = CreatePen(PS_SOLID, SC(4), acc);
                        HPEN oldPen = (HPEN)SelectObject(dc, pen);
                        HBRUSH oldBr = (HBRUSH)SelectObject(dc, GetStockObject(NULL_BRUSH));
                        Ellipse(dc, ccx - rr, ccy - SC(34) - rr, ccx + rr, ccy - SC(34) + rr);
                        SelectObject(dc, oldPen); SelectObject(dc, oldBr); DeleteObject(pen);
                    }
                }
            }
            static HICON s_splash_icon = NULL;
            if (!s_splash_icon) s_splash_icon = (HICON)LoadImageA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(1), IMAGE_ICON, SC(96), SC(96), LR_DEFAULTCOLOR);
            float logoP = gg_ease_out_back(g_game_open_p / 0.5f);
            int ls = (int)(SC(96) * (0.6f + 0.4f * logoP));
            if (s_splash_icon && ls > 4) DrawIconEx(dc, ccx - ls / 2, ccy - SC(72) - ls / 2, s_splash_icon, ls, ls, 0, NULL, DI_NORMAL);
            RECT ttr = { 0, ccy + SC(26), W, ccy + SC(76) };
            gg_txt(dc, "游戏空间", ttr, acc, ht, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            RECT str = { 0, ccy + SC(80), W, ccy + SC(108) };
            gg_txt(dc, "局域网联机 · 狼人杀 / 剧本杀 / 谁是卧底", str, t.status_fg, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            if (g_game_open_p > 0.08f && g_game_open_p < 0.52f) {
                float swp = (g_game_open_p - 0.08f) / 0.44f;
                int bx = (int)(-SC(120) + swp * (W + SC(240)));
                COLORREF glow = RGB((GetRValue(acc) + 255) / 2, (GetGValue(acc) + 255) / 2, (GetBValue(acc) + 255) / 2);
                RECT band = { bx, curtainTop, bx + SC(70), H + curtainTop };
                HBRUSH bb = CreateSolidBrush(glow); FillRect(dc, &band, bb); DeleteObject(bb);
            }
        }
    } else {
        // 进房转场：左玩家列表从左滑入、右日志从右滑入、底部按钮上滑
        float room_e = gg_ease_out_cubic(g_game_room_p);
        int slide = (int)((1.0f - room_e) * SC(28));
        g_gg_players.left -= slide; g_gg_players.right -= slide;
        g_gg_log.left += slide; g_gg_log.right += slide;
        for (int bi = 0; bi < g_gg_btnn; bi++) {
            int bdy = (int)((1.0f - room_e) * SC(22));
            g_gg_btn[bi].top += bdy; g_gg_btn[bi].bottom += bdy;
        }
        RECT ib = { pad, hd + SC(2), W - pad, hd + SC(30) };
        gg_txt(dc, string(gg_name(g_game_type)) + "    #" + to_string(g_game_room_id), ib, t.titlebar_fg, ht,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        RECT stt = { ib.right - SC(320), ib.top, ib.right, ib.bottom };
        string ph = string(gg_phase_txt(g_game_phase));
        if (g_game_round > 0) ph += "  ·  第 " + to_string(g_game_round) + " 轮";
        gg_txt(dc, ph, stt, gg_accent(g_game_type), hs, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

        // 第二行：左边我的词，右边轮到谁 / 该干嘛。这两条原来画在底部，会被输入框压住。
        bool my_turn = (g_game_phase == 1 && g_game_turn >= 0 && g_game_turn < (int)g_game_rows.size()
                        && g_game_rows[g_game_turn].nick == my_nickname);
        RECT l2 = { pad, hd + SC(32), W / 2 + SC(40), hd + SC(64) };
        if (g_game_type == 1 || g_game_type == 2) {
            // 狼人杀 / 剧本杀没有"词"，这一行放身份
            if (!g_game_myrole.empty())
                gg_txt(dc, g_game_myrole, l2, gg_accent(g_game_type), hf, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            else
                gg_txt(dc, g_game_started ? "身份：（未分配）" : "等人齐了点「开始」，AI 会现场开局", l2, t.status_fg, hs,
                       DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        } else if (g_game_myword.empty()) {
            gg_txt(dc, g_game_started ? "你的词：（未知）" : "等人齐了点「开始」，AI 会现场出题", l2, t.status_fg, hs,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        } else {
            gg_txt(dc, "你的词：" + g_game_myword, l2, gg_accent(g_game_type), hf, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        RECT r2 = { W / 2 - SC(20), hd + SC(32), W - pad, hd + SC(64) };
        string tip;
        COLORREF tipc = t.status_fg;
        if (!g_game_shot_for.empty() && g_game_shot_for == my_nickname) {
            tip = "你已出局：点左边存活玩家开枪带走一人，点自己=放弃"; tipc = RGB(230, 90, 90);
        } else if (g_game_phase == 1) {
            string who = (g_game_turn < (int)g_game_rows.size()) ? g_game_rows[g_game_turn].nick : string("?");
            if (my_turn) { tip = "轮到你发言：在下面输入一句话，回车发送"; tipc = gg_accent(g_game_type); }
            else { tip = "等 " + who + " 发言…"; }
        } else if (g_game_phase == 2) {
            tip = "投票阶段：点左边的玩家投票"; tipc = gg_accent(g_game_type);
        } else if (g_game_phase == 4) {
            if (g_game_myrole.find("守卫") != string::npos) tip = "夜晚：点左边玩家守护（可点自己守自己）";
            else if (g_game_myrole.find("猎人") != string::npos || g_game_myrole.find("狼王") != string::npos) tip = "夜晚：你没有行动，等待天亮";
            else tip = "夜晚：点左边玩家下手，点自己=这夜不动";
            tipc = gg_accent(g_game_type);
        } else if (g_game_phase == 3) {
            tip = (g_game_owner == my_nickname) ? "本局结束，点「再来一局」开下一把" : "本局结束，等待房主开始下一把";
        } else {
            tip = "房主 " + g_game_owner + " 可以点「开始」";
        }
        gg_txt(dc, tip, r2, tipc, my_turn ? hf : hs, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

        gg_round_r(dc, g_gg_players, SC(10), t.chat_bg, t.status_bg);
        int py = g_gg_players.top + SC(8), phh = SC(32);
        for (size_t i = 0; i < g_game_rows.size() && py + phh <= g_gg_players.bottom - SC(6); i++) {
            GameRow& p = g_game_rows[i];
            RECT row = { g_gg_players.left + SC(6), py, g_gg_players.right - SC(6), py + phh - SC(3) };
            bool me = (p.nick == my_nickname);
            bool hov = (g_game_hover == 200 + (int)i);
            if (p.voted || hov) gg_round_r(dc, row, SC(7), p.voted ? t.edit_bg : t.status_bg, t.status_bg);
            else if (me) gg_round_r(dc, row, SC(7), t.bg, gg_accent(g_game_type));
            COLORREF dotc = p.alive ? RGB(80, 190, 110) : RGB(110, 110, 118);
            RECT dot = { row.left + SC(10), row.top + phh / 2 - SC(10), row.left + SC(10) + SC(8), row.top + phh / 2 - SC(2) };
            HBRUSH b = CreateSolidBrush(dotc); HGDIOBJ ob2 = SelectObject(dc, b);
            Ellipse(dc, dot.left, dot.top, dot.right, dot.bottom); SelectObject(dc, ob2); DeleteObject(b);
            string nm = p.nick;
            if (p.nick == g_game_owner) nm = "★ " + nm;
            if (p.ai) nm += " ·AI";
            if (me) nm += " ·我";
            RECT nr = { row.left + SC(26), row.top, row.right - SC(46), row.bottom };
            gg_txt(dc, nm, nr, p.alive ? t.normal_fg : RGB(120, 120, 128), hs,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (p.votes > 0) {
                RECT vr = { row.right - SC(40), row.top + SC(4), row.right - SC(8), row.bottom - SC(4) };
                gg_round_r(dc, vr, SC(6), gg_accent(g_game_type), gg_accent(g_game_type));
                gg_txt(dc, to_string(p.votes), vr, RGB(255, 255, 255), hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
            int sy = row.bottom - SC(1);
            py += phh;
            (void)sy;
        }
        if (g_game_rows.empty()) {
            RECT e = { g_gg_players.left + SC(14), g_gg_players.top + SC(12), g_gg_players.right - SC(14), g_gg_players.top + SC(44) };
            gg_txt(dc, "还没有人", e, t.status_fg, hs, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        gg_round_r(dc, g_gg_log, SC(10), t.chat_bg, t.status_bg);
        {
            int lx = g_gg_log.left + SC(12), lw = (g_gg_log.right - g_gg_log.left) - SC(24);
            int ly = g_gg_log.bottom - SC(10);
            for (int i = (int)g_game_logs.size() - 1; i >= 0; i--) {
                RECT mr = { lx, 0, lx + lw, 0 };
                if (hs) { HGDIOBJ of = SelectObject(dc, hs); DrawTextA(dc, g_game_logs[i].c_str(), -1, &mr, DT_CALCRECT | DT_WORDBREAK); SelectObject(dc, of); }
                int hgt = (mr.bottom - mr.top) + SC(6);
                if (ly - hgt < g_gg_log.top + SC(8)) break;
                ly -= hgt;
                RECT tr2 = { lx, ly, lx + lw, ly + hgt };
                bool sysline = (g_game_logs[i].size() > 2 && g_game_logs[i].find("——") == 0);
                gg_txt(dc, g_game_logs[i], tr2, sysline ? gg_accent(g_game_type) : t.normal_fg, hs, DT_WORDBREAK);
            }
        }
        string bl[4] = { "开始", "加 AI", "邀请", "离开" };
        bool ended = (g_game_phase == 3);
        bool is_owner = (g_game_owner == my_nickname);
        if (ended && is_owner) bl[0] = "再来一局";
        for (int i = 0; i < g_gg_btnn; i++) {
            bool hv = (g_game_hover == 300 + i);
            bool pri = (i == 0);
            bool disabled = (i == 0 && ended && !is_owner);
            COLORREF f, bdc, tx;
            if (disabled) { f = t.status_bg; bdc = t.status_bg; tx = t.status_fg; }
            else if (pri) { f = hv ? gg_accent(g_game_type) : t.bubble_self; bdc = f; tx = RGB(255, 255, 255); }
            else { f = hv ? t.edit_bg : t.status_bg; bdc = t.status_bg; tx = t.normal_fg; }
            gg_round_r(dc, g_gg_btn[i], SC(7), f, bdc);
            gg_txt(dc, bl[i], g_gg_btn[i], tx, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        RECT hint = { pad, H - SC(96), g_gg_btn[0].left - SC(12), H - SC(66) };
        string htxt;
        if (g_game_phase == 1) htxt = "★ 是房主 · 输入后按回车发言";
        else if (g_game_phase == 2) htxt = "★ 是房主 · 点左边玩家投票";
        else if (g_game_phase == 4) htxt = "★ 是房主 · 夜晚点左边玩家行动";
        else htxt = "★ 是房主";
        gg_txt(dc, htxt, hint, t.status_fg, hs, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        // 进房冲击波：accent 圆环从中心扩散，不遮挡内容
        if (g_game_room_p < 1.0f) {
            int cx = W / 2, cy = H / 2, maxR = (W + H) / 2;
            int rr = (int)(room_e * maxR);
            if (rr > SC(2)) {
                HPEN pen = CreatePen(PS_SOLID, SC(5), gg_accent(g_game_type));
                HPEN oldPen = (HPEN)SelectObject(dc, pen);
                HBRUSH oldBr = (HBRUSH)SelectObject(dc, GetStockObject(NULL_BRUSH));
                Ellipse(dc, cx - rr, cy - rr, cx + rr, cy + rr);
                SelectObject(dc, oldPen); SelectObject(dc, oldBr); DeleteObject(pen);
            }
        }
        // 邀请面板：点「邀请」后浮在房间中央，可手动输昵称，也可点候选列表
        if (g_game_who_on) {
            RECT pr, ie, ib; int ry0, rows;
            gg_who_geom(W, H, pr, ie, ib, ry0, rows);
            gg_round_r(dc, pr, SC(10), t.bg, gg_accent(g_game_type));
            RECT tr = { pr.left + SC(14), pr.top + SC(6), pr.right - SC(14), pr.top + SC(40) };
            gg_txt(dc, "邀请谁进来？", tr, t.titlebar_fg, ht, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            // 输入行容器（真实 Edit 覆盖在 ie 上，右侧自绘「邀请」按钮）
            RECT box = { ie.left - SC(2), ie.top - SC(2), ib.right + SC(2), ib.bottom + SC(2) };
            gg_round_r(dc, box, SC(7), t.edit_bg, t.status_bg);
            bool ibhv = (g_game_invite_hover == 1);
            gg_round_r(dc, ib, SC(6), ibhv ? gg_accent(g_game_type) : t.status_bg, ibhv ? gg_accent(g_game_type) : t.status_bg);
            gg_txt(dc, "邀请", ib, ibhv ? RGB(255, 255, 255) : gg_accent(g_game_type), hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            int cnt = (int)g_game_who.size();
            if (cnt == 0) {
                RECT er = { pr.left + SC(14), ry0, pr.right - SC(14), pr.bottom - SC(8) };
                gg_txt(dc, "可直接在上方输入对方昵称后点「邀请」；\n或让对方先连上服务器，再从下面列表选择。", er, t.status_fg, hs, DT_LEFT | DT_WORDBREAK);
            } else {
                int ry2 = ry0;
                for (int i = 0; i < cnt && i < 8; i++) {
                    RECT rr = { pr.left + SC(10), ry2, pr.right - SC(10), ry2 + SC(30) };
                    if (g_game_who_hover == i) gg_round_r(dc, rr, SC(6), t.edit_bg, t.status_bg);
                    else gg_round_r(dc, rr, SC(6), t.chat_bg, t.status_bg);
                    gg_txt(dc, g_game_who[i], rr, t.normal_fg, hs, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                    gg_txt(dc, "邀请 >", rr, gg_accent(g_game_type), hs, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
                    ry2 += SC(32);
                }
            }
            if (g_game_invite_edit) {
                MoveWindow(g_game_invite_edit, ie.left + SC(5), ie.top + SC(4), ie.right - ie.left - SC(10), ie.bottom - ie.top - SC(8), TRUE);
                if (!IsWindowVisible(g_game_invite_edit)) ShowWindow(g_game_invite_edit, SW_SHOW);
            }
        } else if (g_game_invite_edit && IsWindowVisible(g_game_invite_edit)) {
            ShowWindow(g_game_invite_edit, SW_HIDE);
        }
    }

    BitBlt(hdc0, 0, 0, W, H, dc, 0, 0, SRCCOPY);
    SelectObject(dc, obm);
    DeleteObject(bmp);
    DeleteDC(dc);
}

static LRESULT CALLBACK GameEditProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == VK_RETURN) {
        char buf[512] = { 0 };
        GetWindowTextA(h, buf, 500);
        string txt = buf;
        while (!txt.empty() && (txt.back() == ' ' || txt.back() == '\r' || txt.back() == '\n')) txt.pop_back();
        if (txt.empty()) return 0;
        if (g_game_phase != 1) {
            // 等待开局：底部输入昵称回车 = 邀请进房（与「邀请」按钮一致）
            if (g_game_phase == 0 && !txt.empty()) {
                game_send("[GAME_INVITE]" + txt);
                SetWindowTextA(h, "");
                return 0;
            }
            // 非发言阶段：输入框留着能打字，但回车不发送，只在日志里说清楚现在该干嘛。
            string tip;
            if (g_game_phase == 2) tip = "—— 现在是投票阶段，点左边玩家投票";
            else if (g_game_phase == 4) tip = "—— 天黑了，点左边玩家行动";
            else if (g_game_phase == 3) tip = (g_game_owner == my_nickname)
                ? "—— 本局已结束，点底部「再来一局」"
                : "—— 本局已结束，等待房主开始下一把";
            else tip = "—— 还没开始，等房主点「开始」";
            g_game_logs.push_back(tip);
            if (g_game_logs.size() > 400) g_game_logs.erase(g_game_logs.begin(), g_game_logs.begin() + 200);
            if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
            SetWindowTextA(h, "");
            return 0;
        }
        game_send("[GAME_SAY]" + txt);
        SetWindowTextA(h, "");
        return 0;
    }
    if (m == WM_CHAR && (w == '\r' || w == '\n')) return 0;
    return CallWindowProcA(g_game_edit_old, h, m, w, l);
}

void game_send(const string& s) { if (connected) send_msg(s); }

// 邀请浮层输入框：回车 = 邀请该昵称并关闭面板
static LRESULT CALLBACK GameInviteEditProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == VK_RETURN) {
        char buf[256] = { 0 };
        GetWindowTextA(h, buf, 250);
        string who = buf;
        while (!who.empty() && (who.back() == ' ' || who.back() == '\r' || who.back() == '\n')) who.pop_back();
        if (!who.empty()) {
            game_send("[GAME_INVITE]" + who);
            SetWindowTextA(h, "");
            g_game_who_on = 0;
            g_game_invite_hover = 0;
            if (g_game_invite_edit) ShowWindow(g_game_invite_edit, SW_HIDE);
            if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        }
        return 0;
    }
    if (m == WM_CHAR && (w == '\r' || w == '\n')) return 0;
    return CallWindowProcA(g_game_invite_edit_old, h, m, w, l);
}

// 清掉本地房间态。退房、关窗、进新房都走这里，避免各处漏清导致界面挂旧数据。
void game_reset_room_state() {
    g_game_room_id = 0;
    g_game_type = 0;
    g_game_round = 0;
    g_game_turn = 0;
    g_game_owner.clear();
    g_game_rows.clear();
    g_game_started = false;
    g_game_phase = 0;
    g_game_myword.clear();
    g_game_myrole.clear();
    g_game_shot_for.clear();
    g_game_who_on = 0;
    g_game_who_hover = -1;
    g_game_invite_hover = 0;
    g_game_who.clear();
    g_game_priv_queue.clear();
    if (g_game_invite_edit) ShowWindow(g_game_invite_edit, SW_HIDE);
}

// 进房间统一入口：已在别的房间先退，再发 JOIN。邀请条点击、大厅点行、接受邀请都走这里。
void game_join_room(int id) {
    if (id <= 0) return;
    if (!connected) { notice(g_hwnd, "游戏空间", "还没连上服务器，先连接再进游戏空间。", NOTICE_INFO); return; }
    if (g_game_room_id > 0 && g_game_room_id != id) {
        game_send("[GAME_QUIT]");
        game_reset_room_state();
    }
    g_game_logs.clear();
    game_send("[GAME_JOIN]" + to_string(id));
    if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
}

void game_close() {
    if (!g_game_wnd) return;
    // 关窗 = 退房。以前只 DestroyWindow 不通知服务端，服务端一直以为人还在房里，
    // 大厅就会挂着一个「房主 1/8 等待中」的空房子，别人也进不去。
    if (g_game_room_id > 0) {
        game_send("[GAME_QUIT]");
        game_reset_room_state();
    }
    g_game_view = 0;
    KillTimer(g_game_wnd, 1);
    if (g_game_edit) { DestroyWindow(g_game_edit); g_game_edit = NULL; }
    if (g_game_invite_edit) { DestroyWindow(g_game_invite_edit); g_game_invite_edit = NULL; }
    DestroyWindow(g_game_wnd);
    g_game_wnd = NULL;
}

static LRESULT CALLBACK GameSpaceProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_game_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, hwnd,
                                      (HMENU)9001, GetModuleHandleA(NULL), NULL);
        if (g_game_edit) {
            SendMessageA(g_game_edit, WM_SETFONT, (WPARAM)(g_font ? g_font : GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            g_game_edit_old = (WNDPROC)SetWindowLongPtrA(g_game_edit, GWLP_WNDPROC, (LONG_PTR)GameEditProc);
            ShowWindow(g_game_edit, SW_HIDE);
        }
        g_game_invite_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 10, 10, hwnd,
                                             (HMENU)9002, GetModuleHandleA(NULL), NULL);
        if (g_game_invite_edit) {
            SendMessageA(g_game_invite_edit, WM_SETFONT, (WPARAM)(g_font ? g_font : GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            g_game_invite_edit_old = (WNDPROC)SetWindowLongPtrA(g_game_invite_edit, GWLP_WNDPROC, (LONG_PTR)GameInviteEditProc);
            ShowWindow(g_game_invite_edit, SW_HIDE);
        }
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        ThemeFull& te = g_themes_full[current_theme];
        SetTextColor(hdc, te.edit_fg);
        SetBkColor(hdc, te.edit_bg);
        static HBRUSH s_game_edit_bg = NULL;
        if (!s_game_edit_bg) s_game_edit_bg = CreateSolidBrush(te.edit_bg);
        return (LRESULT)s_game_edit_bg;
    }
    case WM_SIZE: return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps);
        gg_paint(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_TIMER: {
        if (wp != 1) break;
        bool need = false;
        // 窗口固定铺满，只用整窗 alpha 淡入；不逐帧 SetWindowPos 改尺寸，避免分层窗口缩放卡顿
        if (g_game_anim < 1.0f) {
            g_game_anim += 0.085f; if (g_game_anim > 1.0f) g_game_anim = 1.0f;
            SetLayeredWindowAttributes(hwnd, 0, (BYTE)(120 + 135 * g_game_anim), LWA_ALPHA);
            need = true;
        } else {
            SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
        }
        if (g_game_open_p < 1.0f) {
            g_game_open_p += 0.035f; if (g_game_open_p > 1.0f) g_game_open_p = 1.0f;
            need = true;
        }
        if (g_game_room_p < 1.0f) {
            g_game_room_p += 0.085f; if (g_game_room_p > 1.0f) g_game_room_p = 1.0f;
            need = true;
        }
        if (g_game_vfade < 1.0f) {
            g_game_vfade += 0.17f; if (g_game_vfade > 1.0f) g_game_vfade = 1.0f;
            need = true;
        }
        if (need) InvalidateRect(hwnd, NULL, FALSE);
        else KillTimer(hwnd, 1);
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        int hv = -1;
        if (PtInRect(&g_gg_close, pt)) hv = 1;
        for (int i = 0; i < 3; i++) if (g_game_view == 0 && g_gg_card[i].right > 0 && PtInRect(&g_gg_card[i], pt)) hv = 10 + i;
        if (g_game_view == 0 && g_gg_hall.right > 0 && PtInRect(&g_gg_hall, pt)) {
            int rh = SC(34), ry = g_gg_hall.top + (g_gg_inv_on ? SC(46) : SC(10));
            for (size_t i = 0; i < g_game_hall.size(); i++) {
                RECT row = { g_gg_hall.left, ry, g_gg_hall.right, ry + rh };
                if (PtInRect(&row, pt)) { hv = 100 + (int)i; break; }
                ry += rh;
            }
        }
        for (int i = 0; i < g_gg_btnn; i++) if (PtInRect(&g_gg_btn[i], pt)) hv = 300 + i;
        if (g_game_who_on) {
            RECT rc2; GetClientRect(hwnd, &rc2);
            RECT pr, ie, ib; int ry0, rows;
            gg_who_geom(rc2.right, rc2.bottom, pr, ie, ib, ry0, rows);
            int cnt = (int)g_game_who.size();
            int wh = -1, ry2 = ry0;
            for (int i = 0; i < cnt && i < 8; i++) {
                RECT rr = { pr.left + SC(10), ry2, pr.right - SC(10), ry2 + SC(30) };
                if (PtInRect(&rr, pt)) { wh = i; break; }
                ry2 += SC(32);
            }
            int ih = PtInRect(&ib, pt) ? 1 : 0;
            if (wh != g_game_who_hover || ih != g_game_invite_hover) {
                g_game_who_hover = wh; g_game_invite_hover = ih;
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        if (g_game_view == 1 && PtInRect(&g_gg_players, pt)) {
            int phh = SC(32), py = g_gg_players.top + SC(8);
            for (size_t i = 0; i < g_game_rows.size(); i++) {
                RECT row = { g_gg_players.left, py, g_gg_players.right, py + phh };
                if (PtInRect(&row, pt)) { hv = 200 + (int)i; break; }
                py += phh;
            }
        }
        if (hv != g_game_hover) { g_game_hover = hv; InvalidateRect(hwnd, NULL, FALSE); }
        TRACKMOUSEEVENT tm = { sizeof(tm), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tm);
        return 0;
    }
    case WM_MOUSELEAVE: {
        if (g_game_hover != -1) { g_game_hover = -1; InvalidateRect(hwnd, NULL, FALSE); }
        if (g_game_who_hover != -1 || g_game_invite_hover) {
            g_game_who_hover = -1; g_game_invite_hover = 0; InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (PtInRect(&g_gg_close, pt)) { game_close(); return 0; }
        if (g_game_view == 0) {
            if (g_gg_inv_on) {
                RECT iv = { g_gg_hall.left + SC(12), g_gg_hall.top + SC(8), g_gg_hall.right - SC(12), g_gg_hall.top + SC(38) };
                if (PtInRect(&iv, pt)) { g_gg_inv_on = false; game_join_room(g_gg_inv_id); return 0; }
            }
            for (int i = 0; i < 3; i++) {
                if (g_gg_card[i].right > 0 && PtInRect(&g_gg_card[i], pt)) {
                    if (g_game_room_id != 0) break;
                    game_send("[GAME_NEW]" + to_string(i + 1) + "|8");
                    g_game_logs.clear();
                    return 0;
                }
            }
            int rh = SC(34), ry = g_gg_hall.top + (g_gg_inv_on ? SC(46) : SC(10));
            for (size_t i = 0; i < g_game_hall.size(); i++) {
                RECT row = { g_gg_hall.left, ry, g_gg_hall.right, ry + rh };
                if (PtInRect(&row, pt)) {
                    vector<string> f = gg_split(g_game_hall[i], '|');
                    if (!f.empty()) game_join_room(atoi(f[0].c_str()));
                    return 0;
                }
                ry += rh;
            }
            return 0;
        }
        // 邀请面板优先吃掉点击
        if (g_game_who_on) {
            RECT rc2; GetClientRect(hwnd, &rc2);
            RECT pr, ie, ib; int ry0, rows;
            gg_who_geom(rc2.right, rc2.bottom, pr, ie, ib, ry0, rows);
            if (PtInRect(&pr, pt)) {
                // 右侧「邀请」按钮：读手动输入框
                if (PtInRect(&ib, pt)) {
                    char buf[256] = { 0 };
                    if (g_game_invite_edit) GetWindowTextA(g_game_invite_edit, buf, 250);
                    string who = buf;
                    while (!who.empty() && (who.back() == ' ' || who.back() == '\r' || who.back() == '\n')) who.pop_back();
                    if (!who.empty()) {
                        game_send("[GAME_INVITE]" + who);
                        if (g_game_invite_edit) SetWindowTextA(g_game_invite_edit, "");
                        g_game_who_on = 0; g_game_invite_hover = 0;
                        if (g_game_invite_edit) ShowWindow(g_game_invite_edit, SW_HIDE);
                        InvalidateRect(hwnd, NULL, FALSE);
                    } else if (g_game_invite_edit) {
                        SetFocus(g_game_invite_edit);
                    }
                    return 0;
                }
                // 候选玩家行：点整行直接邀请
                int ry2 = ry0;
                for (int i = 0; i < (int)g_game_who.size() && i < 8; i++) {
                    RECT rr = { pr.left + SC(10), ry2, pr.right - SC(10), ry2 + SC(30) };
                    if (PtInRect(&rr, pt)) {
                        game_send("[GAME_INVITE]" + g_game_who[i]);
                        g_game_who_on = 0; g_game_invite_hover = 0;
                        if (g_game_invite_edit) ShowWindow(g_game_invite_edit, SW_HIDE);
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                    ry2 += SC(32);
                }
                // 面板内标题/输入框/空白：不关闭（输入框是子窗口，点击由它自己处理）
                return 0;
            }
            // 点面板外部：关闭
            g_game_who_on = 0; g_game_invite_hover = 0;
            if (g_game_invite_edit) ShowWindow(g_game_invite_edit, SW_HIDE);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        for (int i = 0; i < g_gg_btnn; i++) {
            if (!PtInRect(&g_gg_btn[i], pt)) continue;
            if (i == 0) {
                // 狼人杀等待开局：房主先弹角色自选窗；结束后「再来一局」复用上次配置
                if (g_game_type == 1 && g_game_owner == my_nickname && g_game_phase == 0) {
                    int n = (int)g_game_rows.size();
                    if (n < 5) {
                        MessageBoxA(g_game_wnd, "狼人杀至少需要 5 名玩家（含 AI）。\n请先点「加 AI」补到 5 人以上，再点开始。", "无法开始狼人杀", MB_OK | MB_ICONINFORMATION);
                        return 0;
                    }
                    int cfg[7] = { 1, (n >= 7) ? 1 : 0, 1, 1, (n >= 6) ? 1 : 0, (n >= 7) ? 1 : 0, (n >= 9) ? 1 : 0 };
                    if (wolf_role_dialog(g_game_wnd, n, cfg) == IDOK) {
                        for (int k = 0; k < 7; k++) g_game_wolf_cfg[k] = cfg[k];
                        char buf[80];
                        sprintf_s(buf, "%d,%d,%d,%d,%d,%d,%d", cfg[0], cfg[1], cfg[2], cfg[3], cfg[4], cfg[5], cfg[6]);
                        game_send(string("[GAME_START]") + buf);
                    }
                } else if (g_game_type == 1 && g_game_owner == my_nickname && g_game_phase == 3) {
                    char buf[80];
                    sprintf_s(buf, "%d,%d,%d,%d,%d,%d,%d", g_game_wolf_cfg[0], g_game_wolf_cfg[1], g_game_wolf_cfg[2],
                              g_game_wolf_cfg[3], g_game_wolf_cfg[4], g_game_wolf_cfg[5], g_game_wolf_cfg[6]);
                    game_send(string("[GAME_START]") + buf);
                } else if (!(g_game_phase == 3 && g_game_owner != my_nickname)) {
                    game_send("[GAME_START]");
                }
            }
            else if (i == 1) game_send("[GAME_ADD_AI]");
            else if (i == 2) {
                char buf[256] = { 0 };
                if (g_game_edit) GetWindowTextA(g_game_edit, buf, 200);
                string who = buf;
                while (!who.empty() && (who.back() == ' ' || who.back() == '\r' || who.back() == '\n')) who.pop_back();
                // 输入框里写了昵称就直接邀请；没写就弹出服务器上可邀请的人
                if (!who.empty()) { game_send("[GAME_INVITE]" + who); if (g_game_edit) SetWindowTextA(g_game_edit, ""); }
                else game_send("[GAME_WHO]");
            }
            else if (i == 3) {
            game_send("[GAME_QUIT]");
            game_reset_room_state();
            g_game_view = 0; g_game_vfade = 0.0f; g_game_room_p = 1.0f;
            if (g_game_edit) ShowWindow(g_game_edit, SW_HIDE);
            game_send("[GAME_HALL]");
            SetTimer(hwnd, 1, 16, NULL);
        }
            return 0;
        }
        if (PtInRect(&g_gg_players, pt) && (g_game_phase == 2 || g_game_phase == 4 || (!g_game_shot_for.empty() && g_game_shot_for == my_nickname))) {
            int phh = SC(32), py = g_gg_players.top + SC(8);
            for (size_t i = 0; i < g_game_rows.size(); i++) {
                RECT row = { g_gg_players.left, py, g_gg_players.right, py + phh };
                if (PtInRect(&row, pt)) {
                    if (!g_game_shot_for.empty() && g_game_shot_for == my_nickname) {
                        // 开枪阶段：点存活玩家开枪，点自己（已出局）=放弃
                        if (g_game_rows[i].alive || g_game_rows[i].nick == my_nickname)
                            game_send("[GAME_SHOT]" + g_game_rows[i].nick);
                    } else if (g_game_phase == 2) {
                        if (g_game_rows[i].alive && g_game_rows[i].nick != my_nickname) game_send("[GAME_VOTE]" + g_game_rows[i].nick);
                    } else {
                        game_send("[GAME_ACT]" + g_game_rows[i].nick);
                    }
                    return 0;
                }
                py += phh;
            }
        }
        return 0;
    }
    case WM_NCHITTEST: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(hwnd, &pt);
        RECT rc; GetClientRect(hwnd, &rc);
        (void)rc;
        if (pt.y < SC(46)) {
            if (pt.x > g_gg_close.left) return HTCLIENT;
            return HTCAPTION;
        }
        return HTCLIENT;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { game_close(); return 0; }
        break;
    case WM_CLOSE:
        game_close();
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

void game_open() {
    if (g_game_wnd) { SetForegroundWindow(g_game_wnd); return; }
    if (!connected) { notice(g_hwnd, "游戏空间", "还没连上服务器，先连接再进游戏空间。", NOTICE_INFO); return; }
    if (!g_game_cls) {
        WNDCLASSEXA wc = { 0 };
        wc.cbSize = sizeof(wc);
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = GameSpaceProc;
        wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.lpszClassName = "GameSpaceV900";
        if (!RegisterClassExA(&wc)) return;
        g_game_cls = true;
    }
    // 固定铺满主窗整个窗口区域并置顶（不做窗口尺寸缩放，避免分层窗口逐帧改大小卡顿）；开场用内部幕布动画。
    RECT wr; GetWindowRect(g_hwnd, &wr);
    int TW = wr.right - wr.left, TH = wr.bottom - wr.top, TX = wr.left, TY = wr.top;
    if (TW < SC(800) || TH < SC(560)) {  // 主窗最小化等异常情况兜底居中
        TW = SC(920); TH = SC(632);
        TX = wr.left + ((wr.right - wr.left) - TW) / 2;
        TY = wr.top + ((wr.bottom - wr.top) - TH) / 2;
    }
    g_game_wnd = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TOPMOST, "GameSpaceV900", "游戏空间",
                                 WS_POPUP | WS_CLIPCHILDREN, TX, TY, TW, TH, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
    if (!g_game_wnd) return;
    SetLayeredWindowAttributes(g_game_wnd, 0, 0, LWA_ALPHA);  // 初始全透明，由 g_game_anim 淡入
    ShowWindow(g_game_wnd, SW_SHOW);
    SetForegroundWindow(g_game_wnd);
    g_game_anim = 0.0f; g_game_vfade = 1.0f; g_game_view = 0; g_game_hover = -1;
    g_game_open_p = 0.0f; g_game_room_p = 1.0f;
    SetTimer(g_game_wnd, 1, 16, NULL);
    if (g_game_edit) ShowWindow(g_game_edit, SW_HIDE);
    game_send("[GAME_HALL]");
    g_game_logs.clear();
}

void game_on_server_msg(const string& msg) {
    if (msg.find("[GAME_HALL]") == 0) {
        g_game_hall = gg_lines(msg.substr(11));
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        return;
    }
    if (msg.find("[GAME_ROOM]") == 0) {
        vector<string> lines = gg_lines(msg.substr(11));
        if (lines.empty()) return;
        vector<string> h = gg_split(lines[0], '|');
        if (h.size() >= 8) {
            g_game_room_id = atoi(h[0].c_str());
            g_game_type = atoi(h[1].c_str());
            g_game_phase = atoi(h[2].c_str());
            g_game_round = atoi(h[3].c_str());
            g_game_turn = atoi(h[4].c_str());
            g_game_max = atoi(h[5].c_str());
            g_game_owner = h[6];
            g_game_started = (h[7] == "1");
            g_game_shot_for = (h.size() >= 10) ? h[9] : string("");
        }
        g_game_rows.clear();
        for (size_t i = 1; i < lines.size(); i++) {
            vector<string> f = gg_split(lines[i], '|');
            if (f.size() < 6) continue;
            GameRow r;
            r.nick = f[0]; r.ai = (f[1] == "1"); r.alive = (f[2] == "1");
            r.votes = atoi(f[3].c_str()); r.say = f[4]; r.voted = (f[5] == "1");
            g_game_rows.push_back(r);
        }
        if (g_game_wnd) {
            if (g_game_view != 1) {
                g_game_view = 1; g_game_vfade = 0.0f; g_game_room_p = 0.0f;
                SetLayeredWindowAttributes(g_game_wnd, 0, 255, LWA_ALPHA);
                SetTimer(g_game_wnd, 1, 16, NULL);
            }
            // 输入框常驻：不再按阶段隐藏，避免"看不见输入框"。阶段变化只改框里的灰色提示。
            if (g_game_edit) {
                RECT rc; GetClientRect(g_game_wnd, &rc);
                gg_layout(rc.right, rc.bottom);
                int ex = SC(22), ey = rc.bottom - SC(56), ew = g_gg_btn[0].left - SC(32) - ex;
                if (ew < SC(60)) ew = SC(60);
                MoveWindow(g_game_edit, ex, ey, ew, SC(30), TRUE);
                ShowWindow(g_game_edit, SW_SHOW);
                wstring cue;
                bool mine = (g_game_phase == 1 && g_game_turn >= 0 && g_game_turn < (int)g_game_rows.size()
                             && g_game_rows[g_game_turn].nick == my_nickname);
                if (!g_game_shot_for.empty() && g_game_shot_for == my_nickname) cue = L"你已出局：点左边玩家开枪，点自己=放弃";
                else if (g_game_phase == 0) cue = L"输入昵称回车邀请，或点「邀请」选在线玩家；房主可点「开始」";
                else if (g_game_phase == 1) cue = mine ? L"轮到你了：输入一句话，回车发送" : L"等别人说完就轮到你，可以先想词";
                else if (g_game_phase == 2) cue = L"投票阶段：点左边玩家投票";
                else if (g_game_phase == 4) cue = L"夜晚：点左边玩家行动，点自己=不动";
                else if (g_game_phase == 3) cue = (g_game_owner == my_nickname)
                    ? L"本局已结束，点底部「再来一局」开下一把"
                    : L"本局已结束，等待房主开始下一把";
                else cue = L"本局已结束，点「离开」回大厅";
                SendMessageA(g_game_edit, 0x1501, TRUE, (LPARAM)cue.c_str());
            }
            InvalidateRect(g_game_wnd, NULL, FALSE);
        }
        return;
    }
    if (msg.find("[GAME_LOG]") == 0) {
        g_game_logs.push_back(msg.substr(10));
        if (g_game_logs.size() > 400) g_game_logs.erase(g_game_logs.begin(), g_game_logs.begin() + 200);
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        return;
    }
    if (msg.find("[GAME_WORD]") == 0) { g_game_myword = msg.substr(11); if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE); return; }
    if (msg.find("[GAME_PRIV]") == 0) {
        // 身份牌：标题|正文，正文可以多行。标题同步成顶部那行身份，正文单独弹一次。
        string rest = msg.substr(11);
        size_t bar = rest.find('|');
        string title = (bar == string::npos) ? rest : rest.substr(0, bar);
        string body = (bar == string::npos) ? string("") : rest.substr(bar + 1);
        if (title.find("身份") != string::npos || title.find("角色") != string::npos) g_game_myrole = title;
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        if (!body.empty()) {
            g_game_priv_queue.push_back(make_pair(title, body));
            if (!g_game_priv_showing && g_hwnd) PostMessageA(g_hwnd, WM_GAME_PRIV_SHOW, 0, 0);
        }
        return;
    }
    if (msg.find("[GAME_WHO]") == 0) {
        g_game_who = gg_lines(msg.substr(10));
        g_game_who_on = 1;
        g_game_who_hover = -1;
        g_game_invite_hover = 0;
        if (g_game_invite_edit) { ShowWindow(g_game_invite_edit, SW_SHOW); SetFocus(g_game_invite_edit); }
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        return;
    }
    if (msg.find("[GAME_ENTER]") == 0) {
        g_game_room_id = atoi(msg.substr(12).c_str());
        g_game_logs.clear();
        g_game_myrole.clear();
        g_game_myword.clear();
        g_game_shot_for.clear();
        g_game_who_on = 0;
        if (g_game_invite_edit) ShowWindow(g_game_invite_edit, SW_HIDE);
        g_game_anim = 1.0f;
        if (g_game_wnd) {
            SetLayeredWindowAttributes(g_game_wnd, 0, 255, LWA_ALPHA);
            g_game_view = 1; g_game_vfade = 0.0f; g_game_room_p = 0.0f; SetTimer(g_game_wnd, 1, 16, NULL); InvalidateRect(g_game_wnd, NULL, FALSE);
        }
        return;
    }
    if (msg.find("[GAME_EXIT]") == 0) {
        g_game_room_id = 0; g_game_rows.clear(); g_game_started = false; g_game_phase = 0;
        g_game_myword.clear(); g_game_myrole.clear(); g_game_shot_for.clear(); g_game_who_on = 0; g_game_who.clear();
        if (g_game_invite_edit) ShowWindow(g_game_invite_edit, SW_HIDE);
        if (g_game_wnd) {
            g_game_view = 0; g_game_vfade = 0.0f; g_game_room_p = 1.0f; SetTimer(g_game_wnd, 1, 16, NULL);
            if (g_game_edit) ShowWindow(g_game_edit, SW_HIDE);
            InvalidateRect(g_game_wnd, NULL, FALSE);
            game_send("[GAME_HALL]");
        }
        return;
    }
    if (msg.find("[GAME_ERR]") == 0) {
        g_game_logs.push_back("[!] " + msg.substr(10));
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        return;
    }
    if (msg.find("[GAME_INV]") == 0) {
        vector<string> f = gg_split(msg.substr(10), '|');
        if (f.size() >= 3) {
            g_gg_inv_from = f[0];
            g_gg_inv_id = atoi(f[1].c_str());
            g_gg_inv_type = atoi(f[2].c_str());
            g_gg_inv_on = true;
            // 接收线程只存状态，界面和发包一律交给 UI 线程，避免在收包线程里跑模态循环
            if (g_hwnd) PostMessageA(g_hwnd, WM_GAME_INV_SHOW, 0, 0);
        }
        return;
    }
}

// UI 线程串行弹完队列里的游戏私信；notice 模态循环期间若又有新私信入队，while 会继续取，不丢不嵌套。
void game_show_priv_queue() {
    if (g_game_priv_showing) return;
    g_game_priv_showing = true;
    while (!g_game_priv_queue.empty()) {
        pair<string,string> item = g_game_priv_queue.front();
        g_game_priv_queue.erase(g_game_priv_queue.begin());
        notice(g_game_wnd ? g_game_wnd : g_hwnd, item.first.c_str(), item.second.c_str(), NOTICE_INFO);
    }
    g_game_priv_showing = false;
}

void game_show_invite() {
    if (g_gg_inv_id <= 0) return;
    if (!connected) { g_gg_inv_on = false; return; }
    static string tip;
    tip = g_gg_inv_from + " 邀请你一起玩「" + string(gg_name(g_gg_inv_type)) + "」（房间 #"
        + to_string(g_gg_inv_id) + "）。\n\n现在进房间？";
    int want = g_gg_inv_id;
    g_gg_inv_on = false;
    int ans = notice(g_game_wnd ? g_game_wnd : g_hwnd, "游戏邀请", tip.c_str(), NOTICE_CONFIRM);
    if (ans != IDYES) {
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        return;
    }
    if (!g_game_wnd) game_open();
    if (g_game_wnd && g_game_view != 0) {
        g_game_view = 0; g_game_vfade = 0.0f; g_game_room_p = 1.0f; SetTimer(g_game_wnd, 1, 16, NULL);
        if (g_game_edit) ShowWindow(g_game_edit, SW_HIDE);
    }
    game_join_room(want);
    if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            g_hwnd = hwnd; create_fonts();
            if (g_theme_follow) current_theme = (get_system_theme() == 0) ? 0 : 1;
            ThemeFull& t = g_themes_full[current_theme];
            g_bg = CreateSolidBrush(t.bg); g_panel_bg = CreateSolidBrush(t.panel_bg); g_edit_bg = CreateSolidBrush(t.edit_bg);
            g_status_bg = CreateSolidBrush(t.status_bg); g_light_bg = CreateSolidBrush(t.bg);
            g_lbl_nick = CreateWindowExA(0, "STATIC", "昵称:", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, (HMENU)5001, NULL, NULL);
            g_nick_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            g_lbl_ip = CreateWindowExA(0, "STATIC", "IP:", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, (HMENU)5002, NULL, NULL);
            g_ip_edit = CreateWindowExA(0, "EDIT", "127.0.0.1", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            g_scan_btn = CreateWindowExA(0, "BUTTON", "扫描", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2002, NULL, NULL);
            g_lbl_pwd = CreateWindowExA(0, "STATIC", "密码:", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, (HMENU)5003, NULL, NULL);
            g_pwd_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_PASSWORD | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            SendMessageA(g_pwd_edit, EM_SETLIMITTEXT, 32, 0);
            slim_edit(g_nick_edit); slim_edit(g_ip_edit); slim_edit(g_pwd_edit);
            // 输入框灰色占位提示，省得空框看着像坏了
            edit_cue(g_nick_edit, "输入昵称");
            edit_cue(g_ip_edit, "IP:端口");
            edit_cue(g_pwd_edit, "密码");
            SendMessageA(g_nick_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(8, 8)); SendMessageA(g_ip_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(8, 8)); SendMessageA(g_pwd_edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(8, 8));
            g_conn_btn = CreateWindowExA(0, "BUTTON", "连接", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2001, NULL, NULL);
            g_account_btn = CreateWindowExA(0, "BUTTON", "账号", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2030, NULL, NULL);
            g_hist_btn = CreateWindowExA(0, "BUTTON", "历史", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2035, NULL, NULL);
            g_status_label = CreateWindowExA(0, "STATIC", "未连接", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | SS_ENDELLIPSIS, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            g_lbl_theme = CreateWindowExA(0, "STATIC", "主题:", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, (HMENU)5004, NULL, NULL);
            g_theme_cb = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 0, 0, 0, 0, hwnd, (HMENU)2010, NULL, NULL);
            for (int i = 0; i < 3; i++) SendMessageA(g_theme_cb, CB_ADDSTRING, 0, (LPARAM)themes[i].name.c_str());
            SendMessageA(g_theme_cb, CB_ADDSTRING, 0, (LPARAM)"跟随系统");
            SendMessageA(g_theme_cb, CB_SETCURSEL, g_theme_follow ? 3 : current_theme, 0);
            g_file_btn = CreateWindowExA(0, "BUTTON", "发送文件", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2006, NULL, NULL);
            g_help_btn = CreateWindowExA(0, "BUTTON", "帮助", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2020, NULL, NULL);
            g_font_up_btn = CreateWindowExA(0, "BUTTON", "A+", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2031, NULL, NULL);
            g_font_down_btn = CreateWindowExA(0, "BUTTON", "A-", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2032, NULL, NULL);
            g_clear_btn = CreateWindowExA(0, "BUTTON", "清屏", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2033, NULL, NULL);
            g_clipboard_check = CreateWindowExA(0, "BUTTON", "图片同步", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_FLAT, 0, 0, 0, 0, hwnd, (HMENU)2070, NULL, NULL);
            g_set_btn = CreateWindowExA(0, "BUTTON", "设置", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2065, NULL, NULL);
            g_ai_btn = CreateWindowExA(0, "BUTTON", "AI 助手", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2050, NULL, NULL);
            g_game_btn = CreateWindowExA(0, "BUTTON", "游戏", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2055, NULL, NULL);
            g_chat_title = CreateWindowExA(0, "STATIC", "聊天记录", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            g_group_canvas = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL, 0, 0, 0, 0, hwnd, (HMENU)4000, NULL, NULL);
            SetWindowLongPtrA(g_group_canvas, GWLP_WNDPROC, (LONG_PTR)GroupCanvasProc);
            g_room_title = CreateWindowExA(0, "STATIC", "当前房间", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            g_room_cb = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL, 0, 0, 0, 0, hwnd, (HMENU)2003, NULL, NULL);
            // 自绘房间下拉按钮，替掉原生 COMBOBOX 的白底黑三角
            g_room_btn = CreateWindowExA(0, "BUTTON", "选择房间", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2012, NULL, NULL);
            update_room_combo_show();
            g_user_title = CreateWindowExA(0, "STATIC", "在线用户", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            g_user_list = CreateWindowExA(0, "LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS, 0, 0, 0, 0, hwnd, (HMENU)2080, NULL, NULL);
            SendMessageA(g_user_list, LB_SETITEMHEIGHT, 0, SC(44));
            g_user_list_oldproc = (WNDPROC)SetWindowLongPtrA(g_user_list, GWLP_WNDPROC, (LONG_PTR)UserListProc);
            g_collapse_btn = CreateWindowExA(0, "BUTTON", "<", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2060, NULL, NULL);
            g_msg_label = CreateWindowExA(0, "STATIC", "消息:", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            g_input = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            edit_cue(g_input, "输入消息，回车发送（Shift+回车换行）");
            slim_edit(g_input);
            g_jump_btn = CreateWindowExA(0, "BUTTON", "↓ 最新", WS_CHILD | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2040, NULL, NULL);
            g_emoji_btn = CreateWindowExA(0, "BUTTON", "表情", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2045, NULL, NULL);
    g_voice_btn = CreateWindowExA(0, "BUTTON", "语音", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2007, NULL, NULL);
    g_old_voice_btn_proc = (WNDPROC)SetWindowLongPtrA(g_voice_btn, GWLP_WNDPROC, (LONG_PTR)VoiceBtnSubclassProc);
    g_export_btn = CreateWindowExA(0, "BUTTON", "导出", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2008, NULL, NULL);
            g_send_btn = CreateWindowExA(0, "BUTTON", "发送", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2005, NULL, NULL);
            SendMessageA(g_input, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(8, 8));
            g_old_input_proc = (WNDPROC)SetWindowLongPtrA(g_input, GWLP_WNDPROC, (LONG_PTR)InputSubclassProc);
            DragAcceptFiles(hwnd, TRUE);
            refresh_all_fonts();
            // 接收的文件、语音消息、媒体统一存到程序所在目录下的「收到的文件」，
            // 安装版（%LOCALAPPDATA%\LanChat）与便携版都在 exe 同目录，不再放到桌面。
            char exe_path[MAX_PATH] = { 0 };
            GetModuleFileNameA(NULL, exe_path, MAX_PATH);
            string exe_dir = exe_path;
            size_t slash_pos = exe_dir.find_last_of("\\/");
            if (slash_pos != string::npos) exe_dir = exe_dir.substr(0, slash_pos + 1);
            save_folder = exe_dir + "收到的文件\\";
            CreateDirectoryA(save_folder.c_str(), NULL);
            SetTimer(hwnd, 5, 1000, NULL);
            SetTimer(hwnd, 21, 1200, NULL);
            layout_and_refresh(win_w, win_h);
            SetTimer(hwnd, 1, 80, NULL); SetTimer(hwnd, 2, 500, NULL);
            check_update_async();
            return 0;
        }
        case WM_GETMINMAXINFO: { MINMAXINFO* mmi = (MINMAXINFO*)lp; mmi->ptMinTrackSize.x = SC(1020); mmi->ptMinTrackSize.y = SC(740); return 0; }
        case WM_SIZE: {
            RECT rc; GetClientRect(hwnd, &rc); win_w = rc.right; win_h = rc.bottom;
            if (rc.right < SC(940) && !g_sidebar_collapsed) { g_auto_collapsed = true; toggle_sidebar(); }
            else if (rc.right > SC(1010) && g_sidebar_collapsed && g_auto_collapsed) { g_auto_collapsed = false; toggle_sidebar(); }
            if (!g_search_btn) {
                g_search_btn = CreateWindowA("BUTTON", "", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 10, 10, hwnd, (HMENU)4004, GetModuleHandleA(NULL), NULL);
            }
            if (g_search_btn) MoveWindow(g_search_btn, win_w - SC(272), SC(4), SC(74), g_titlebar_h - SC(8), TRUE);
            if (!g_quit_btn) {
                g_quit_btn = CreateWindowA("BUTTON", "", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 10, 10, hwnd, (HMENU)4003, GetModuleHandleA(NULL), NULL);
            }
            if (g_quit_btn) MoveWindow(g_quit_btn, win_w - SC(190), SC(4), SC(100), g_titlebar_h - SC(8), TRUE);
            layout_client(win_w, win_h); if (g_emoji_show && g_emoji_panel) emoji_panel_toggle(win_w, win_h); break;
        }
        case WM_USER + 110: { g_auto_collapsed = false; toggle_sidebar(); break; }
        case WM_SETTINGCHANGE: {
            if (wp == 0 && lp != 0) {
                if (!g_theme_follow) break;
                int sysTheme = get_system_theme(); int expected = (sysTheme == 0) ? 0 : 1;
                if ((current_theme == 0 || current_theme == 1) && current_theme != expected) { current_theme = expected; if (g_theme_cb) SendMessageA(g_theme_cb, CB_SETCURSEL, current_theme, 0); apply_theme(); }
            }
            break;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc);
            ThemeFull& t = g_themes_full[current_theme]; HBRUSH bg_br = CreateSolidBrush(t.bg);
            FillRect(hdc, &rc, bg_br); DeleteObject(bg_br);
            draw_client_cards(hdc, rc.right, rc.bottom);
            draw_titlebar(hdc, rc.right); EndPaint(hwnd, &ps); return 0;
        }
        case WM_ERASEBKGND: {
            HDC hdc = (HDC)wp; RECT rc; GetClientRect(hwnd, &rc); ThemeFull& t = g_themes_full[current_theme];
            HBRUSH bg_br = CreateSolidBrush(t.bg); FillRect(hdc, &rc, bg_br); DeleteObject(bg_br); return 1;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wp; ThemeFull& t = g_themes_full[current_theme];
            HWND ctl = (HWND)lp;
            if (ctl == g_status_label) SetTextColor(hdc, connected ? RGB(22, 163, 74) : t.status_fg);
            else if (ctl == g_chat_title || ctl == g_room_title || ctl == g_user_title) SetTextColor(hdc, t.section_fg);
            else SetTextColor(hdc, t.normal_fg);
            SetBkColor(hdc, t.panel_bg); return (LRESULT)g_panel_bg;
        }
        case WM_CTLCOLOREDIT: { HDC hdc = (HDC)wp; ThemeFull& t = g_themes_full[current_theme]; SetTextColor(hdc, t.edit_fg); SetBkColor(hdc, input_well_color()); return (LRESULT)(g_well_bg ? g_well_bg : g_edit_bg); }
        case WM_CTLCOLORLISTBOX: { HDC hdc = (HDC)wp; ThemeFull& t = g_themes_full[current_theme]; SetTextColor(hdc, t.normal_fg); SetBkColor(hdc, t.panel_bg); return (LRESULT)g_panel_bg; }
        case WM_MEASUREITEM: {
            MEASUREITEMSTRUCT* m = (MEASUREITEMSTRUCT*)lp;
            if (m && m->CtlType == ODT_MENU) {
                if (m->itemID == 0) { m->itemHeight = SC(9); m->itemWidth = SC(190); }
                else { m->itemHeight = SC(34); m->itemWidth = SC(190); }
                return 1;
            }
            break;
        }
        case WM_DRAWITEM: {
            DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp;
            if (!d) break;
            if (d->CtlType == ODT_MENU) { draw_tray_menu_item(d); return 0; }
            if (d->CtlID == 4003) { draw_quit_button(d); return 0; }
            if (d->CtlID == 4004) { draw_search_button(d); return 0; }
            if (d->CtlID == 2070) break;
            if (d->hwndItem == g_user_list) { draw_user_row(d); return TRUE; }
            draw_client_button(d);
            return 0;
        }        case WM_CTLCOLORBTN: { HDC hdc = (HDC)wp; ThemeFull& t = g_themes_full[current_theme]; SetTextColor(hdc, t.normal_fg); SetBkColor(hdc, t.bg); return (LRESULT)g_bg; }
        case WM_LBUTTONDOWN: { if (g_emoji_show) emoji_panel_hide(); if (g_at_show) at_panel_hide();
            // 点引用提示条 = 取消引用
            if (!g_reply_id.empty()) { RECT cr0; GetClientRect(hwnd, &cr0); RECT chip; reply_chip_rect(cr0.right, cr0.bottom, chip); POINT pt = { LOWORD(lp), HIWORD(lp) }; if (PtInRect(&chip, pt)) { g_reply_id.clear(); g_reply_sender.clear(); g_reply_excerpt.clear(); InvalidateRect(hwnd, NULL, TRUE); return 0; } }
            break; }
        case WM_PARENTNOTIFY: {
            if (LOWORD(wp) == WM_LBUTTONDOWN || LOWORD(wp) == WM_RBUTTONDOWN) { if (g_emoji_show && (HWND)lp != g_emoji_btn) emoji_panel_hide(); if (g_at_show && (HWND)lp != g_input) at_panel_hide(); }
            break;
        }
        // v8.9.6: 客户区铺满整个窗口，去掉 WS_THICKFRAME 留下的那圈灰边
        case WM_NCCALCSIZE: { if (wp) return 0; break; }
        case WM_NCHITTEST: {
            POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            ScreenToClient(hwnd, &pt);
            RECT rc; GetClientRect(hwnd, &rc);
            int rw = rc.right;
            // 标题栏右上角的关闭 / 最小化按钮优先，别被边缘拉伸区吃掉
            if (pt.y < g_titlebar_h && pt.x > rw - SC(90)) {
                if (pt.x > rw - SC(46)) return HTCLOSE;
                return HTMINBUTTON;
            }
            int b = SC(8);
            bool L = pt.x < b, R = pt.x >= rw - b, T = pt.y < b, B = pt.y >= rc.bottom - b;
            if (T && L) return HTTOPLEFT;
            if (T && R) return HTTOPRIGHT;
            if (B && L) return HTBOTTOMLEFT;
            if (B && R) return HTBOTTOMRIGHT;
            if (L) return HTLEFT;
            if (R) return HTRIGHT;
            if (T) return HTTOP;
            if (B) return HTBOTTOM;
            if (pt.y < g_titlebar_h) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_NCLBUTTONDOWN: {
            if (wp == HTCLOSE) { PostMessageA(hwnd, WM_CLOSE, 0, 0); return 0; }
            if (wp == HTMINBUTTON) { ShowWindow(hwnd, SW_MINIMIZE); return 0; }
            break;
        }
        case WM_DROPFILES: {
            HDROP hDrop = (HDROP)wp; UINT count = DragQueryFileA(hDrop, 0xFFFFFFFF, NULL, 0);
            if (count == 0) { DragFinish(hDrop); break; }
            if (!connected) { notice(hwnd, "提示", "未连接服务器", NOTICE_WARN); DragFinish(hDrop); break; }
            for (UINT i = 0; i < count; i++) {
                char path[MAX_PATH]; DragQueryFileA(hDrop, i, path, MAX_PATH); DWORD attr = GetFileAttributesA(path);
                if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) continue;
                send_file_by_path(string(path));
            }
            DragFinish(hDrop); break;
        }
        case WM_ACTIVATE: { if (LOWORD(wp) == WA_INACTIVE) { if (g_emoji_show) emoji_panel_hide(); if (g_at_show) at_panel_hide(); } else { stop_tray_blink(); if (g_unread > 0) { g_unread = 0; InvalidateRect(hwnd, NULL, TRUE); } if (connected) send_msg("[READ]"); } break; }
        case WM_CLIPBOARD_IMAGE: { check_clipboard_image(); break; }
        case WM_UPDATE_FOUND: {
            UpdateInfo* info = (UpdateInfo*)lp; string cl = info->changelog; string clean_cl;
            for (size_t i = 0; i < cl.length(); i++) { if (cl[i] == '\\' && i + 1 < cl.length() && cl[i+1] == 'n') { clean_cl += '\n'; i++; } else clean_cl += cl[i]; }
            char cur_exe[MAX_PATH]; GetModuleFileNameA(NULL, cur_exe, MAX_PATH);
            string msg = "发现新版本 " + info->version + "\n\n更新内容：\n" + clean_cl + "\n\n将下载到当前程序所在文件夹：\n" + cur_exe + "\n新版本文件名为 client_v" + info->version + ".exe，下载校验后可一键启动。\n\n是否立即下载？";
            if (notice(hwnd, "自动更新", msg.c_str(), NOTICE_CONFIRM) == IDYES) {
                if (!info->url.empty()) { download_and_restart(info->url, info->version); }
                else notice(hwnd, "错误", "未找到下载地址", NOTICE_ERROR);
            }
            delete info; break;
        }
        case WM_SCAN_DONE: {
            int n = (int)wp;
            bool want_dialog = (lp != 0);
            g_scan_busy = false;
            // 结果窗开着就原地刷新，不再重开一个
            if (g_scan_dlg && IsWindow(g_scan_dlg)) { scan_refresh_list(n); break; }
            if (want_dialog) { open_scan_result_dialog(hwnd); scan_refresh_list(n); break; }
            if (n <= 0) SetWindowTextA(g_status_label, "  未发现局域网服务器，点「扫描」");
            else if (n == 1) {
                lock_guard<mutex> lk(g_scan_mutex);
                if (!g_scan_servers.empty()) {
                    ScanServer s = g_scan_servers[0];
                    fill_addr_edit(s.ip + ":" + to_string(s.port));
                    string st = "  发现 " + s.name + (s.locked ? "（有密码）" : "（无密码）");
                    SetWindowTextA(g_status_label, st.c_str());
                }
            } else open_scan_result_dialog(hwnd);
            break;
        }
        case MM_WIM_DATA: {
            voice_on_wim_data(wp, lp);
            return 0;
        }
        case WM_TIMER: {
            if (wp == 1) { lock_guard<mutex> lock(msg_mutex); while (!msg_queue.empty()) { string m = msg_queue.front(); msg_queue.pop(); on_message(m); } }
            else if (wp == 21) { KillTimer(hwnd, 21); if (g_auto_scan) scan_lan_servers(); }
            // v8.9.5 录音计时 + 30 秒自动截止
            else if (wp == 3021) {
                if (!g_voice_rec) { KillTimer(hwnd, 3021); }
                else {
                    int sec = (int)((GetTickCount() - g_voice_start) / 1000);
                    g_voice_seconds = sec;
                    if (g_voice_btn) { string lb = "● " + to_string(sec) + "s"; SetWindowTextA(g_voice_btn, lb.c_str()); InvalidateRect(g_voice_btn, NULL, TRUE); }
                    if (sec >= 30) voice_stop_rec(true);
                }
            }
            else if (wp == 2) { KillTimer(hwnd, 2); add_tray_icon(); }
            else if (wp == 9) {
                KillTimer(hwnd, 9);
                char nm[8] = {0}; if (g_nick_edit) GetWindowTextA(g_nick_edit, nm, 8);
                if (nm[0]) PostMessageA(hwnd, WM_COMMAND, 2001, 0);
                else SetWindowTextA(g_status_label, "  填好昵称后点连接");
            }
            else if (wp == 3) { static bool blink_on = false; blink_on = !blink_on; apply_tray_icon(blink_on); }
            else if (wp == 5) {
                KillTimer(hwnd, 5); static bool clip_registered = false;
                if (!clip_registered) {
                    WNDCLASSA wcClip = {}; wcClip.lpfnWndProc = ClipboardWndProc; wcClip.hInstance = GetModuleHandle(NULL); wcClip.lpszClassName = "ClipWndV883"; RegisterClassA(&wcClip);
                    g_clipboard_next = CreateWindowExA(0, "ClipWndV883", "", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, GetModuleHandle(NULL), NULL);
                    if (g_clipboard_next && _AddClipboardFormatListener) { _AddClipboardFormatListener(g_clipboard_next); clip_registered = true; }
                }
            }
            break;
        }
        case WM_TRAYICON: {
            if (lp == WM_LBUTTONDBLCLK) { ShowWindow(hwnd, SW_SHOW); SetForegroundWindow(hwnd); stop_tray_blink(); if (g_unread > 0) { g_unread = 0; InvalidateRect(hwnd, NULL, TRUE); } }
            else if (lp == NIN_BALLOONUSERCLICK) { ShowWindow(hwnd, SW_SHOW); SetForegroundWindow(hwnd); stop_tray_blink(); if (g_unread > 0) { g_unread = 0; InvalidateRect(hwnd, NULL, TRUE); } }
            else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
                POINT pt; GetCursorPos(&pt); HMENU hMenu = CreatePopupMenu();
                AppendMenuA(hMenu, MF_OWNERDRAW, 4001, NULL); AppendMenuA(hMenu, MF_OWNERDRAW, 4004, NULL); AppendMenuA(hMenu, MF_OWNERDRAW | MF_SEPARATOR, 0, NULL);
                AppendMenuA(hMenu, MF_OWNERDRAW, 4003, NULL); AppendMenuA(hMenu, MF_OWNERDRAW | MF_SEPARATOR, 0, NULL); AppendMenuA(hMenu, MF_OWNERDRAW, 4002, NULL);
                SetForegroundWindow(hwnd); int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, NULL);
                DestroyMenu(hMenu); PostMessageA(hwnd, WM_NULL, 0, 0);
                if (cmd == 4001) { ShowWindow(hwnd, SW_SHOW); SetForegroundWindow(hwnd); stop_tray_blink(); if (g_unread > 0) { g_unread = 0; InvalidateRect(hwnd, NULL, TRUE); } }
                else if (cmd == 4004) { show_search_dialog(); }
                else if (cmd == 4003) { g_notify_sound = !g_notify_sound; save_config(); }
                else if (cmd == 4002) { remember_session(); g_last_online = false; save_config(); running = false; connected = false; if (sock != INVALID_SOCKET) { closesocket(sock); sock = INVALID_SOCKET; } remove_tray_icon(); DestroyWindow(hwnd); }
            }
            break;
        }
        case WM_KICKED: { notice(g_hwnd, "已断开", "你已被踢出服务器。", NOTICE_WARN); running = false; remove_tray_icon(); DestroyWindow(hwnd); break; }
        case WM_GAME_INV_SHOW: { game_show_invite(); break; }
        case WM_GAME_PRIV_SHOW: { game_show_priv_queue(); break; }
        case WM_SERVER_CLOSED: { game_close(); start_reconnect(); break; }
        case WM_USER + 100: { EnableWindow(g_conn_btn, TRUE); SetWindowTextA(g_status_label, "  连接失败"); notice(g_hwnd, "错误", "连接失败！", NOTICE_ERROR); break; }
        case WM_USER + 101: {
            connected = true; g_account_bound = false; g_last_online = true;
            SetWindowTextA(g_status_label, ("  已连接 - " + my_nickname).c_str());
            EnableWindow(g_conn_btn, FALSE); EnableWindow(g_nick_edit, FALSE); EnableWindow(g_pwd_edit, FALSE); EnableWindow(g_ip_edit, FALSE);
            if (g_wake_port > 0) send_msg("[UDP]" + to_string(g_wake_port));
            if (!g_last_room.empty() && g_last_room != "大厅") { current_room = g_last_room; send_msg("[JOINROOM]" + current_room); }
            remember_session();
            thread(recv_thread, sock).detach(); thread(heartbeat_thread, sock).detach();
            PostMessageA(hwnd, WM_USER + 104, 0, 0);
            break;
        }
        case WM_USER + 103: {
            if (wp == 1) {
                SetWindowTextA(g_status_label, ("  已连接 - " + my_nickname + "（云端）").c_str());
                notice(hwnd, "云端账号", "已登录云端账号，聊天记录会留档到云端。", NOTICE_INFO);
            } else {
                char* reason = (char*)lp; string r = reason ? reason : "未知原因"; delete[] reason;
                notice(hwnd, "提示", ("登录云端账号失败：\n\n" + r).c_str(), NOTICE_WARN);
            }
            break;
        }
        case WM_USER + 105: {
            thread(recv_thread, sock).detach(); thread(heartbeat_thread, sock).detach();
            g_last_online = true;
            EnableWindow(g_conn_btn, FALSE);
            EnableWindow(g_nick_edit, FALSE); EnableWindow(g_pwd_edit, FALSE); EnableWindow(g_ip_edit, FALSE);
            SetWindowTextA(g_status_label, ("  已连接 - " + my_nickname).c_str());
            if (!g_acct_email.empty()) send_msg("[BIND]" + g_acct_email + "|" + g_acct_pwd);
            if (GetForegroundWindow() == g_hwnd) { g_unread = 0; InvalidateRect(g_hwnd, NULL, TRUE); send_msg("[READ]"); }
            flush_send_outbox();   // v8.9.8 #56: 补发断线期间缓存的聊天消息
            remember_session();
            break;
        }
        case WM_USER + 106: {
            EnableWindow(g_conn_btn, TRUE);
            EnableWindow(g_nick_edit, TRUE); EnableWindow(g_pwd_edit, TRUE); EnableWindow(g_ip_edit, TRUE);
            SetWindowTextA(g_status_label, "  重连失败，请手动连接");
            notice(g_hwnd, "自动重连失败", "多次自动重连未成功，请检查网络或服务器后手动点击「连接」。", NOTICE_WARN);
            break;
        }
        case WM_USER + 107: {
            SetWindowTextA(g_status_label, ("  已连接 - " + my_nickname).c_str());
            notice(hwnd, "云端账号", "已退出云端账号，聊天照常，只是不再留档。", NOTICE_INFO);
            break;
        }
        case WM_USER + 104: {
            break;
        }
        case WM_ACCT_RESULT: {
            string s = lp ? *(string*)lp : string();
            if (lp) delete (string*)lp;
            if (wp) {
                SetWindowTextA(g_status_label, "  注册成功，点「连接」登录");
                notice(hwnd, "注册成功", s.c_str(), NOTICE_INFO);
            } else {
                SetWindowTextA(g_status_label, "  注册失败");
                notice(hwnd, "注册失败", s.c_str(), NOTICE_WARN);
            }
            break;
        }        case WM_USER + 102: {
            char* reason = (char*)lp; string r = reason ? reason : "密码错误"; delete[] reason;
            EnableWindow(g_conn_btn, TRUE); SetWindowTextA(g_status_label, "  认证失败");
            notice(g_hwnd, "错误", ("连接失败：\n\n" + r).c_str(), NOTICE_ERROR); break;
        }
        case WM_COMMAND: {
            int id = LOWORD(wp);
            if (id == 2001) do_connect();
            else if (id == 2055) game_open();
            else if (id == 2030) {
                show_account_dialog(hwnd);
            }
            else if (id == 2035) { hist_request_next(); }
            else if (id == 2002) scan_lan_servers(true);
            else if (id == 2012) room_menu_toggle();
            else if (id == 2003) {
                if (HIWORD(wp) == CBN_SELCHANGE) {
                    int idx = SendMessageA(g_room_cb, CB_GETCURSEL, 0, 0);
                    if (idx >= 0 && idx < (int)rooms.size()) {
                        string new_room = rooms[idx]; while (!new_room.empty() && new_room.back() == ' ') new_room.pop_back();
                        if (new_room.find("[私密]") != string::npos) {
                            size_t p = new_room.find("[私密]"); new_room = new_room.substr(0, p);
                            notice(g_hwnd, "提示", "请输入房间密码：\n(请在聊天输入框输入 /pwd 密码 后发送)", NOTICE_INFO);
                            add_group_message("系统", "[系统] 请输入 /pwd 密码 进入私密房间: " + new_room, false, true, false, RGB(255, 180, 0)); return 0;
                        }
                        current_room = new_room; send_msg("[JOINROOM]" + current_room); g_hist_last_id.clear(); g_hist_busy = false;
                        g_group_messages.clear(); recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE);
                        add_group_message("系统", "[系统] 房间: " + current_room, false, true, false, RGB(80, 180, 80));
                    }
                }
            }
            else if (id == 2005) quick_send();
            else if (id == 2045) { if (g_emoji_show) emoji_panel_hide(); else emoji_panel_toggle(win_w, win_h); }
            else if (id == 2007) voice_toggle();
            else if (id == 2008) export_chat_html();
            else if (id == 2006) send_file();
            else if (id == 2010) {
                if (HIWORD(wp) == CBN_SELCHANGE) {
                    int sel = (int)SendMessageA(g_theme_cb, CB_GETCURSEL, 0, 0);
                    if (sel == 3) { g_theme_follow = 1; current_theme = (get_system_theme() == 0) ? 0 : 1; }
                    else { g_theme_follow = 0; if (sel >= 0 && sel <= 2) current_theme = sel; }
                    if (g_set_theme_cb) SendMessageA(g_set_theme_cb, CB_SETCURSEL, g_theme_follow ? 3 : current_theme, 0);
                    apply_theme(); save_config();
                }
            }
            else if (id == 2031) {
                if (current_font_size < 40) { current_font_size += 2; refresh_all_fonts(); layout_and_refresh(win_w, win_h); for (auto& m : g_group_messages) m.height_cached = false; recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE); }
            }
            else if (id == 2032) {
                if (current_font_size > 10) { current_font_size -= 2; refresh_all_fonts(); layout_and_refresh(win_w, win_h); for (auto& m : g_group_messages) m.height_cached = false; recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE); }
            }
            else if (id == 2033) { g_group_messages.clear(); recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE); }
            else if (id == 2050) open_ai_dialog();
            else if (id == 2065) open_settings_dialog(hwnd);
            else if (id == 2060) { g_auto_collapsed = false; toggle_sidebar(); }
            else if (id == 2040) group_scroll_to_bottom();
            else if (id == 2070) {
                g_clipboard_enabled = (SendMessageA(g_clipboard_check, BM_GETCHECK, 0, 0) == BST_CHECKED);
                string txt = g_clipboard_enabled ? "[√] 图片同步" : "[ ] 图片同步";
                SetWindowTextA(g_clipboard_check, txt.c_str());
            }
            else if (id == 4004) { show_search_dialog(); }
            else if (id == 4003) {
                remember_session(); g_last_online = false; save_config();
                running = false; connected = false;
                if (sock != INVALID_SOCKET) { closesocket(sock); sock = INVALID_SOCKET; }
                remove_tray_icon();
                DestroyWindow(hwnd);
            }
            else if (id == 2020) {
                open_help_dialog(hwnd);
            }
            break;
        }
        // 关闭窗口 = 收到托盘，进程继续；要真正退出请点标题栏的“退出程序”
        case WM_CLOSE: {
            ShowWindow(hwnd, SW_HIDE);
            add_tray_icon();
            show_balloon(("局域网聊天客户端 v" MY_VERSION), "窗口已收到托盘；要退出请点标题栏的「退出程序」");
            return 0;
        }
        case WM_DESTROY: {
            if (g_clipboard_next) { if (_RemoveClipboardFormatListener) _RemoveClipboardFormatListener(g_clipboard_next); DestroyWindow(g_clipboard_next); g_clipboard_next = NULL; }
            DragAcceptFiles(hwnd, FALSE); remove_tray_icon(); if (g_ai_dialog && IsWindow(g_ai_dialog)) DestroyWindow(g_ai_dialog);
            DeleteObject(g_font); DeleteObject(g_title_font); DeleteObject(g_small_font); DeleteObject(g_tiny_font);
            DeleteObject(g_bg); DeleteObject(g_panel_bg); DeleteObject(g_edit_bg); DeleteObject(g_status_bg); DeleteObject(g_light_bg);
            save_config();
            PostQuitMessage(0); break;
        }
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR lpCmdLine, int nS) {
    load_winhttp_cli(); load_clipboard_api(); EnableDPIAware();
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    { HDC dc0 = GetDC(NULL); int dpi0 = GetDeviceCaps(dc0, LOGPIXELSY); ReleaseDC(NULL, dc0); if (dpi0 < 96) dpi0 = 96; g_scale100 = dpi0 * 100 / 96; g_titlebar_h = SC(40); }
    SetConsoleOutputCP(936); SetConsoleCP(936);
    INITCOMMONCONTROLSEX icex; icex.dwSize = sizeof(icex); icex.dwICC = ICC_STANDARD_CLASSES; InitCommonControlsEx(&icex);
    WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
    char path[MAX_PATH]; GetModuleFileNameA(NULL, path, MAX_PATH);
    string dir = path; size_t ps = dir.find_last_of("\\/"); if (ps != string::npos) dir = dir.substr(0, ps + 1);
    config_path = dir + "client_config.ini";
    load_config();
    WNDCLASSA wc = {}; wc.lpfnWndProc = WndProc; wc.hInstance = hi; wc.lpszClassName = "ClientV883";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = NULL; RegisterClassA(&wc);
    int cpx = win_x, cpy = win_y;
    if (cpx != CW_USEDEFAULT) cpx = SC(cpx);
    if (cpy != CW_USEDEFAULT) cpy = SC(cpy);
    g_hwnd = CreateWindowExA(0, "ClientV883", ("局域网聊天客户端 v" MY_VERSION), WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_CLIPCHILDREN, cpx, cpy, SC(win_w), SC(win_h), NULL, NULL, hi, NULL);
    kill_gray_frame(g_hwnd);   // v8.9.6: 去掉选中时那圈灰边
    if (!g_hwnd) { notice(NULL, "错误", "创建窗口失败！", NOTICE_ERROR); return 1; }
    MARGINS margins = { 1, 1, 1, 1 }; DwmExtendFrameIntoClientArea(g_hwnd, &margins);
    ShowWindow(g_hwnd, SW_SHOWNORMAL); UpdateWindow(g_hwnd); ensure_window_on_screen(g_hwnd);
    { RECT rc; GetClientRect(g_hwnd, &rc); win_w = rc.right; win_h = rc.bottom; layout_and_refresh(win_w, win_h); }
    SetTimer(g_hwnd, 1, 80, NULL);
    start_wake_listener();
        // ★ 解析传进来的 --reconnect 参数自动重连
    string cmd = lpCmdLine;
    if (cmd.find("--relink") == string::npos && g_last_online && !g_last_addr.empty()) {
        SetWindowTextA(g_ip_edit, g_last_addr.c_str());
        if (!g_last_nick.empty()) SetWindowTextA(g_nick_edit, g_last_nick.c_str());
        SetWindowTextA(g_pwd_edit, g_last_pwd.c_str());
        SetWindowTextA(g_status_label, "  正在自动连接上次的服务器...");
        SetTimer(g_hwnd, 9, 900, NULL);
    }
    if (cmd.find("--relink") != string::npos) {
        g_from_hub = true;
        size_t p1 = cmd.find("\"", cmd.find("--relink")); // 找第一个引号
        if (p1 != string::npos) {
            size_t p2 = cmd.find("\"", p1 + 1);
            if (p2 != string::npos) {
                string path = cmd.substr(p1 + 1, p2 - p1 - 1);
                ifstream rf(path.c_str());
                if (rf.is_open()) {
                    string ln_nick, ln_ip, ln_pwd;
                    if (!getline(rf, ln_nick)) ln_nick = "";
                    if (!getline(rf, ln_ip)) ln_ip = "";
                    if (!getline(rf, ln_pwd)) ln_pwd = "";
                    rf.close();
                    SetWindowTextA(g_nick_edit, ln_nick.c_str());
                    SetWindowTextA(g_ip_edit, ln_ip.c_str());
                    SetWindowTextA(g_pwd_edit, ln_pwd.c_str());
                }
                DeleteFileA(path.c_str());
            }
        }
        char cur_ip[256] = {0};
        GetWindowTextA(g_ip_edit, cur_ip, 256);
        string addr_only = cur_ip;
        size_t cc = addr_only.find(":"); if (cc != string::npos) addr_only = addr_only.substr(0, cc);
        if (addr_only.empty()) {
            SetWindowTextA(g_status_label, "  已恢复上次昵称 / 密码，请填服务器 IP 后连接");
        } else {
            if (strlen(cur_ip) > 0) g_last_addr = cur_ip;
            g_last_online = true;
            SetWindowTextA(g_status_label, "  正在自动连接上次的服务器...");
            PostMessageA(g_hwnd, WM_COMMAND, 2001, 0); // 自动点击连接按钮
        }
    }
    MSG m;
    while (running && GetMessage(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessage(&m); }
    ExitProcess(0);
    return 0;
}