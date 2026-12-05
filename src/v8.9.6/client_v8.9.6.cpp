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

#define MY_VERSION "8.9.6"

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
bool g_at_show = false;
int g_at_pos = -1;                 // 输入框里 '@' 的下标
int g_at_hover = -1;
bool g_at_class_registered = false;
long long g_self_seq = 0;          // 本地待回执消息序号
string g_reply_id, g_reply_sender, g_reply_excerpt;   // 引用回复目标
bool g_voice_rec = false;          // 是否正在录音
DWORD g_voice_start = 0;           // 录音开始时刻
int g_voice_seconds = 0;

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

HWND g_font_up_btn = NULL, g_font_down_btn = NULL, g_clear_btn = NULL, g_ai_btn = NULL;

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



struct MdSegment { string text; bool bold, italic, code, link; string link_url; COLORREF color; };

struct ChatMessage { string sender, content; vector<MdSegment> segments; time_t timestamp; bool is_user, is_tool; int height, y; bool height_cached; string tool_name, tool_args, tool_result; };

vector<ChatMessage> g_ai_messages;

int g_ai_scroll_y = 0, g_ai_total_height = 0;

int g_ai_view_height = 0, g_ai_view_width = 0;

const int AI_AVATAR_SIZE = 36, AI_PADDING = 12, AI_MSG_GAP = 10, AI_RADIUS = 12;

int g_ai_selected_msg = -1;



struct GroupMessage {
    string sender, content, msg_id;
    vector<MdSegment> segments;
    time_t timestamp;
    bool is_self, is_system, is_file, is_recalled;
    COLORREF sys_color;
    int height, y;
    bool height_cached;
    // v8.9.5 新功能
    string quote_sender, quote_excerpt;   // 引用回复
    string media_file;                    // 语音等非正文媒体的真实文件名
    int send_state;                       // 0 无 / 1 待回执 / 2 已送达 / 3 已读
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
void send_msg(const string& msg) {
    lock_guard<mutex> lk(g_send_mu);
    int len = msg.length(); if (!send_all((char*)&len, 4)) return; send_all(msg.c_str(), len);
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

            }

        }

    }

}

void save_config() {

    ofstream f(config_path);

    if (f) {

        RECT rc; GetWindowRect(g_hwnd, &rc);

        f << "theme=" << current_theme << "\nthemefollow=" << (g_theme_follow ? 1 : 0) << "\nfont=" << current_font_size << "\nclip=" << (g_clipboard_enabled ? 1 : 0) << "\nsound=" << (g_notify_sound ? 1 : 0) << "\nautoscan=" << (g_auto_scan ? 1 : 0) << "\n";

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

BOOL CALLBACK SetFontCallback(HWND hChild, LPARAM lp) { SendMessageA(hChild, WM_SETFONT, (WPARAM)g_font, TRUE); return TRUE; }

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

        MessageBoxA(g_hwnd, "下载到的更新包校验失败（不是有效的客户端程序），已中止更新。", "错误", MB_OK | MB_ICONERROR);

        DeleteFileA(new_exe.c_str());

        return;

    }

    if (!success || total_size < 1024) {

        SetWindowTextA(g_status_label, "  下载失败");

        MessageBoxA(g_hwnd, "下载新版本失败，请检查网络或稍后再试。", "错误", MB_OK | MB_ICONERROR);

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

        MessageBoxA(g_hwnd, em.c_str(), "错误", MB_OK | MB_ICONERROR);

        DeleteFileA(new_exe.c_str());

        return;

    }



    // 不再写 update.bat 去自杀重启（容易被安全软件当成木马），改成提示用户手动替换

    remember_session(); g_last_online = true; save_config();

    string msg = "新版本已经下载好：\n" + target_exe + "\n\n关掉现在这个客户端，双击新文件就能继续用，昵称和服务器会自动填好。";

    MessageBoxA(g_hwnd, msg.c_str(), "更新完成", MB_OK | MB_ICONINFORMATION);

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

static void draw_scan_item(DRAWITEMSTRUCT* d) {

    if (!d || d->itemID == (UINT)-1) return;

    char buf[512] = {0};
    SendMessageA(d->hwndItem, LB_GETTEXT, (WPARAM)d->itemID, (LPARAM)buf);

    string name, addr; bool locked = false;
    scan_split(string(buf), name, addr, locked);

    RECT r = d->rcItem;
    bool sel = (d->itemState & ODS_SELECTED) != 0;

    HBRUSH bg = CreateSolidBrush(sel ? RGB(228, 239, 255) : RGB(255, 255, 255));
    FillRect(d->hDC, &r, bg); DeleteObject(bg);

    HPEN pen = CreatePen(PS_SOLID, 1, RGB(238, 242, 247));
    HPEN op = (HPEN)SelectObject(d->hDC, pen);
    MoveToEx(d->hDC, r.left + SC(12), r.bottom - 1, NULL);
    LineTo(d->hDC, r.right - SC(12), r.bottom - 1);
    SelectObject(d->hDC, op); DeleteObject(pen);

    HFONT of = (HFONT)SelectObject(d->hDC, g_font);
    SetBkMode(d->hDC, TRANSPARENT);

    RECT nr = { r.left + SC(14), r.top + SC(6), r.right - SC(104), r.top + SC(28) };
    SetTextColor(d->hDC, RGB(28, 40, 56));
    DrawTextA(d->hDC, name.c_str(), -1, &nr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    SelectObject(d->hDC, g_small_font);
    SetTextColor(d->hDC, RGB(122, 133, 148));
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

static LRESULT CALLBACK ScanDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {

    switch (m) {

    case WM_CREATE: {

        g_scan_tip = CreateWindowExA(0, "STATIC", "正在扫描局域网…", WS_CHILD | WS_VISIBLE, SC(26), SC(62), SC(560), SC(20), h, (HMENU)3305, NULL, NULL);
        SendMessageA(g_scan_tip, WM_SETFONT, (WPARAM)g_small_font, TRUE);

        g_scan_list = CreateWindowExA(0, "LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
                                      SC(26), SC(92), SC(568), SC(298), h, (HMENU)3301, NULL, NULL);
        SendMessageA(g_scan_list, LB_SETITEMHEIGHT, 0, SC(SCAN_ROW_H));

        // 空态提示：做成盖在列表上的静态控件，父窗口自己画会被列表盖掉
        g_scan_empty = CreateWindowExA(0, "STATIC", "", WS_CHILD | SS_CENTER | SS_CENTERIMAGE, SC(26), SC(92), SC(568), SC(298), h, (HMENU)3307, NULL, NULL);
        SendMessageA(g_scan_empty, WM_SETFONT, (WPARAM)g_small_font, TRUE);

        CreateWindowExA(0, "BUTTON", "连接选中", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(24), SC(406), SC(220), SC(44), h, (HMENU)3302, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "重新扫描", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(294), SC(406), SC(150), SC(44), h, (HMENU)3303, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "关闭", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(456), SC(406), SC(140), SC(44), h, (HMENU)3304, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "×", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(560), SC(9), SC(36), SC(34), h, (HMENU)3306, NULL, NULL);

        HRGN rgn = CreateRoundRectRgn(0, 0, SC(620) + 1, SC(500) + 1, SC(32), SC(32));
        SetWindowRgn(h, rgn, TRUE);
        scan_refresh_list(0);
        return 0;

    }

    case WM_ERASEBKGND: return 1;

    case WM_PAINT: {

        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc); int w = rc.right;
        draw_round_rect(hdc, 0, 0, w, SC(500), SC(16), RGB(252, 253, 255), RGB(214, 222, 233), true);
        // 标题条：和主窗口同一块深蓝，圆角与窗口一致，底边补直角，避免顶角露白
        draw_round_rect(hdc, 0, 0, w, SC(52), SC(16), RGB(45, 104, 235), CLR_INVALID, true);
        { HBRUSH hb = CreateSolidBrush(RGB(45, 104, 235)); RECT r2 = { 0, SC(28), w, SC(52) }; FillRect(hdc, &r2, hb); DeleteObject(hb); }
        HFONT old = (HFONT)SelectObject(hdc, g_title_font);
        SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT);
        RECT tr = { SC(26), 0, SC(460), SC(52) };
        DrawTextA(hdc, "局域网服务器", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, old);

        // 列表容器：圆角描边，把原生 LISTBOX 的直角边收进卡片里
        draw_round_rect(hdc, SC(24), SC(90), SC(572), SC(302), SC(10), RGB(255, 255, 255), RGB(230, 236, 244), true);
        EndPaint(h, &ps); return 0;

    }

    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp; SetTextColor(dc, RGB(120, 132, 148)); SetBkColor(dc, RGB(255, 255, 255));
        if (!g_scan_white) g_scan_white = CreateSolidBrush(RGB(255, 255, 255));
        return (LRESULT)g_scan_white;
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
        COLORREF bg = primary ? (pressed ? RGB(29, 78, 216) : RGB(45, 104, 235)) : (pressed ? RGB(226, 232, 240) : RGB(243, 244, 246));
        COLORREF bd = primary ? bg : RGB(222, 228, 236);
        COLORREF tx = primary ? RGB(255, 255, 255) : RGB(55, 65, 81);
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

    auto flush = [&]() { if (!buf.empty()) { MdSegment seg; seg.text = buf; seg.bold = bold; seg.italic = italic; seg.code = code; seg.link = false; seg.color = 0; result.push_back(seg); buf.clear(); } };

    while (i < n) {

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
    { "ghost",    "幽灵",  RGB(232,236,248), RGB(168,178,200), 23 }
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
    case 8: case 9: case 10: case 11: case 15: case 16: case 21: {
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
        em_rrect(hdc, x + s / 5, y + s / 3, s / 2, s / 2, s / 10, d.base);
        em_rrect(hdc, x + s / 5, y + s / 8, s / 4, s / 3, s / 16, d.base);
        em_line(hdc, x + s / 5, y + s / 3, x + s * 7 / 10, y + s / 3, d.deep, s / 20);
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

int calc_md_height(const vector<MdSegment>& segs, int max_width) {

    if (segs.empty()) return 0;

    HDC hdc = GetDC(NULL);

    HFONT hf = CreateFontA(current_font_size - 4, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");

    HFONT old = (HFONT)SelectObject(hdc, hf);

    int total_h = 0;

    for (auto& s : segs) {

        if (s.text.empty()) continue;
        if (text_has_emoji(s.text)) { total_h += rich_text_layout(hdc, s.text, 0, 0, max_width, false, 0); continue; }


        RECT rc = { 0, 0, max_width, 0 };

        total_h += DrawTextA(hdc, s.text.c_str(), -1, &rc, DT_CALCRECT | DT_WORDBREAK | DT_LEFT | DT_TOP);

    }

    SelectObject(hdc, old); DeleteObject(hf); ReleaseDC(NULL, hdc); return total_h;

}



void draw_md_segments(HDC hdc, const vector<MdSegment>& segs, int x, int y, int max_width) {

    if (segs.empty()) return;

    int cy = y;

    for (auto& s : segs) {

        if (s.text.empty()) continue;

        HFONT hf;

        if (s.code) hf = CreateFontA(current_font_size - 4, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "Consolas");

        else if (s.bold) hf = CreateFontA(current_font_size - 4, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");

        else hf = CreateFontA(current_font_size - 4, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");

        HFONT old_font = (HFONT)SelectObject(hdc, hf);

        COLORREF clr = s.code ? RGB(200, 50, 50) : RGB(30, 30, 30);

        SetTextColor(hdc, clr); SetBkMode(hdc, TRANSPARENT);
        if (text_has_emoji(s.text)) {
            cy += rich_text_layout(hdc, s.text, x, cy, max_width, true, clr);
            SelectObject(hdc, old_font); DeleteObject(hf); continue;
        }


        RECT rc = { x, cy, x + max_width, cy + 2000 };

        int height = DrawTextA(hdc, s.text.c_str(), -1, &rc, DT_CALCRECT | DT_WORDBREAK | DT_LEFT | DT_TOP);

        rc.bottom = cy + height;

        if (s.code) draw_round_rect(hdc, x, cy, max_width, height, 4, RGB(240, 240, 245), RGB(200, 200, 200));

        DrawTextA(hdc, s.text.c_str(), -1, &rc, DT_LEFT | DT_TOP | DT_WORDBREAK);

        cy += height; SelectObject(hdc, old_font); DeleteObject(hf);

    }

}



// ============ 群聊自绘 ============

void calc_group_msg_height(GroupMessage& m) {

    if (m.height_cached) return;

    if (m.is_system) { m.height = calc_md_height(m.segments, g_group_view_width - 40) + 16; m.height_cached = true; return; }

    int text_h = calc_md_height(m.segments, GRP_MAX_BUBBLE - 2 * GRP_PADDING);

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

    int bubble_x = m.is_self ? (avatar_x - 8 - GRP_MAX_BUBBLE) : (GRP_AVATAR_SIZE + 18);

    if (m.is_self && bubble_x < GRP_AVATAR_SIZE + 20) bubble_x = GRP_AVATAR_SIZE + 20;

    

    COLORREF bubble_color = m.is_self ? t.bubble_self : t.bubble_other;

    COLORREF border_color = (current_theme == 0) ? RGB(0, 90, 170) : RGB(180, 210, 240);

    COLORREF sender_color = (current_theme == 0) ? RGB(120, 200, 120) : RGB(0, 130, 50);

    

    int bubble_w = GRP_MAX_BUBBLE;

    if (m.is_self && bubble_x + bubble_w > client_w - GRP_AVATAR_SIZE - 18) bubble_w = client_w - GRP_AVATAR_SIZE - 18 - bubble_x;

    if (bubble_w < 100) bubble_w = 100;

    if (bubble_x + bubble_w > client_w - 10) bubble_w = client_w - 10 - bubble_x;

    int bubble_h = m.height, header_h = fs + 6;

    

    draw_round_rect(hdc, bubble_x, y, bubble_w, bubble_h, GRP_RADIUS, bubble_color, border_color);

    

    HFONT font_sender = CreateFontA(fs - 1, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");

    HFONT old_font = (HFONT)SelectObject(hdc, font_sender); SetTextColor(hdc, sender_color); SetBkMode(hdc, TRANSPARENT);

    RECT sender_rc = { bubble_x + GRP_PADDING, y + 3, bubble_x + GRP_PADDING + 250, y + 3 + fs + 4 };

    DrawTextA(hdc, m.sender.c_str(), -1, &sender_rc, DT_LEFT | DT_TOP | DT_SINGLELINE);

    // v8.9.5 消息回执：自己的消息名后画 √ / √√
    if (m.is_self && m.send_state >= 2) {

        RECT calc = sender_rc; calc.right = calc.left + 250;

        DrawTextA(hdc, m.sender.c_str(), -1, &calc, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_CALCRECT);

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
    if (!m.quote_sender.empty() || !m.quote_excerpt.empty()) {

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

    draw_md_segments(hdc, m.segments, bubble_x + GRP_PADDING, text_top, bubble_w - 2 * GRP_PADDING);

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

    m.send_state = 0; m.quote_sender = quote_sender; m.quote_excerpt = quote_excerpt; m.media_file = media_file;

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
static LRESULT CALLBACK UserListProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT r = CallWindowProcA(g_user_list_oldproc, hwnd, msg, wp, lp);
    if (msg == WM_PAINT && SendMessageA(hwnd, LB_GETCOUNT, 0, 0) <= 0) {
        HDC dc = GetDC(hwnd); RECT rc; GetClientRect(hwnd, &rc);
        HFONT of = (HFONT)SelectObject(dc, g_small_font ? g_small_font : GetStockObject(DEFAULT_GUI_FONT));
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(158, 164, 176));
        RECT tr = { SC(10), SC(8), rc.right - SC(10), SC(48) };
        DrawTextA(dc, connected ? "暂时只有你一个人在线" : "未连接服务器", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, of); ReleaseDC(hwnd, dc);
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

            if (gm.is_self && !gm.msg_id.empty() && (time(0) - gm.timestamp < 120)) { AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL); AppendMenuA(hMenu, MF_STRING, 7003, "撤回此消息"); }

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

int get_bubble_max_width() { return 200 + g_ai_font_size * 10; }

void calc_ai_msg_height(ChatMessage& m) {

    if (m.height_cached) return;

    if (m.is_tool) { m.height = 80; m.height_cached = true; return; } // 工具调用卡片固定高度

    int text_w = get_bubble_max_width() - 2 * AI_PADDING;

    int text_h = calc_md_height(m.segments, text_w);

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

    

    // 绘制工具卡片

    if (m.is_tool) {

        int w = client_w - 40, x = 20;

        draw_round_rect(hdc, x, y, w, m.height, AI_RADIUS, RGB(240, 240, 200), RGB(200, 200, 100));

        HFONT font = CreateFontA(12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");

        HFONT old = (HFONT)SelectObject(hdc, font);

        SetTextColor(hdc, RGB(100, 100, 0)); SetBkMode(hdc, TRANSPARENT);

        

        string title = "已调用工具: " + m.tool_name;

        RECT rc1 = { x + 10, y + 10, x + w - 10, y + 30 };

        DrawTextA(hdc, title.c_str(), -1, &rc1, DT_LEFT | DT_TOP | DT_SINGLELINE);

        

        HFONT font2 = CreateFontA(12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");

        SelectObject(hdc, font2);

        SetTextColor(hdc, RGB(80, 80, 80));

        

        string details = "参数: " + m.tool_args;

        if (!m.tool_result.empty()) details += "  |  结果: " + m.tool_result.substr(0, 50) + "...";

        RECT rc2 = { x + 10, y + 32, x + w - 10, y + 70 };

        DrawTextA(hdc, details.c_str(), -1, &rc2, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);

        

        SelectObject(hdc, old); DeleteObject(font); DeleteObject(font2);

        return;

    }

    

    // 绘制普通气泡

    int avatar_x = m.is_user ? (client_w - AI_AVATAR_SIZE - 10) : 10;

    int bubble_x = m.is_user ? (avatar_x - 8 - get_bubble_max_width()) : (AI_AVATAR_SIZE + 18);

    if (m.is_user && bubble_x < AI_AVATAR_SIZE + 20) bubble_x = AI_AVATAR_SIZE + 20;

    

    COLORREF bubble_color = m.is_user ? RGB(220, 235, 250) : RGB(240, 248, 240);

    COLORREF border_color = m.is_user ? RGB(180, 210, 240) : RGB(200, 225, 200);

    COLORREF sender_color = m.is_user ? RGB(0, 100, 200) : RGB(0, 150, 50);

    

    int bubble_w = get_bubble_max_width();

    if (m.is_user && bubble_x + bubble_w > client_w - AI_AVATAR_SIZE - 18) bubble_w = client_w - AI_AVATAR_SIZE - 18 - bubble_x;

    if (bubble_w < 100) bubble_w = 100;

    

    int bubble_h = m.height, header_h = fs + 8;

    draw_round_rect(hdc, bubble_x, y, bubble_w, bubble_h, AI_RADIUS, bubble_color, border_color);

    

    HFONT font_sender = CreateFontA(fs - 2 < 8 ? 8 : fs - 2, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");

    HFONT old_font = (HFONT)SelectObject(hdc, font_sender); SetTextColor(hdc, sender_color); SetBkMode(hdc, TRANSPARENT);

    RECT sender_rc = { bubble_x + AI_PADDING, y + 4, bubble_x + AI_PADDING + 200, y + 4 + fs + 4 };

    DrawTextA(hdc, m.sender.c_str(), -1, &sender_rc, DT_LEFT | DT_TOP | DT_SINGLELINE);

    SelectObject(hdc, old_font); DeleteObject(font_sender);

    

    char ts[16]; strftime(ts, sizeof(ts), "%H:%M", localtime(&m.timestamp));

    HFONT font_time = CreateFontA(fs - 3 < 7 ? 7 : fs - 3, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");

    old_font = (HFONT)SelectObject(hdc, font_time); SetTextColor(hdc, RGB(150, 150, 150));

    RECT time_rc = { bubble_x + bubble_w - 70, y + 4, bubble_x + bubble_w - AI_PADDING, y + 4 + fs + 4 };

    DrawTextA(hdc, ts, -1, &time_rc, DT_RIGHT | DT_TOP | DT_SINGLELINE);

    SelectObject(hdc, old_font); DeleteObject(font_time);

    

    draw_md_segments(hdc, m.segments, bubble_x + AI_PADDING, y + header_h + 2, bubble_w - 2 * AI_PADDING);

    draw_avatar(hdc, avatar_x, y, AI_AVATAR_SIZE, m.sender, false);

}



void draw_ai_canvas(HWND hwnd) {

    PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc);

    int width = rc.right - rc.left, height = rc.bottom - rc.top;

    g_ai_view_height = height; g_ai_view_width = width;

    HDC memDC = CreateCompatibleDC(hdc); HBITMAP memBmp = CreateCompatibleBitmap(hdc, width, height); HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

    HBRUSH bg_br = CreateSolidBrush(RGB(250, 250, 252)); FillRect(memDC, &rc, bg_br); DeleteObject(bg_br);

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



void set_ai_status(const string& status) { if (g_ai_status) SetWindowTextA(g_ai_status, status.c_str()); }

void start_ai_stream() {

    g_ai_streaming = true; g_ai_stream_buffer = ""; g_ai_stream_msg_added = false; g_ai_stream_msg_index = -1;

    set_ai_status("AI 正在回复...");

    SetWindowTextA(g_ai_stop_btn, "停止"); EnableWindow(g_ai_stop_btn, TRUE);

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

    r.collapse.left = w - 42; r.collapse.top = card_top + 10; r.collapse.right = w - 16; r.collapse.bottom = card_top + 34;

    r.msgLabel.left = ic.left + 16; r.msgLabel.top = ic.top + 12; r.msgLabel.right = ic.left + 66; r.msgLabel.bottom = ic.bottom - 12;

    r.inputBox.left = ic.left + 70; r.inputBox.top = ic.top + 12; r.inputBox.right = ic.right - 282; r.inputBox.bottom = ic.bottom - 12;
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

    bool primary = (id == 2001 || id == 2005 || id == 2050);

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

    COLORREF hb = (current_theme == 0) ? RGB(40, 70, 120) : RGB(228, 240, 255);

    if (sel) draw_round_rect(d->hDC, r.left + SC(2), r.top + SC(1), w - SC(4), h - SC(2), SC(8), hb, CLR_INVALID, true);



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

    if (g_lbl_nick) SP(g_lbl_nick, x, y1, 42, ch); x += 44;

    if (g_nick_edit) SP_EDIT(g_nick_edit, x, y1, 122, ch); x += 132;

    if (g_lbl_ip) SP(g_lbl_ip, x, y1, 30, ch); x += 32;

    if (g_ip_edit) SP_EDIT(g_ip_edit, x, y1, 158, ch); x += 168;

    if (g_scan_btn) SP(g_scan_btn, x, y1, 58, ch); x += 68;

    if (g_lbl_pwd) SP(g_lbl_pwd, x, y1, 42, ch); x += 44;

    if (g_pwd_edit) SP_EDIT(g_pwd_edit, x, y1, 96, ch); x += 106;

    if (g_conn_btn) SP(g_conn_btn, x, y1, 86, ch); x += 96;

    if (g_account_btn) SP(g_account_btn, x, y1, 60, ch); x += 70;

    if (g_hist_btn) SP(g_hist_btn, x, y1, 60, ch); x += 78;




    x = 22;

    if (g_lbl_theme) ShowWindow(g_lbl_theme, SW_HIDE);

    if (g_theme_cb) ShowWindow(g_theme_cb, SW_HIDE);

    if (g_clipboard_check) ShowWindow(g_clipboard_check, SW_HIDE);

    if (g_set_btn) SP(g_set_btn, x, y2, 86, ch); x += 96;

    if (g_file_btn) SP(g_file_btn, x, y2, 92, ch); x += 102;

    if (g_help_btn) SP(g_help_btn, x, y2, 56, ch); x += 66;

    if (g_font_up_btn) SP(g_font_up_btn, x, y2, 44, ch); x += 52;

    if (g_font_down_btn) SP(g_font_down_btn, x, y2, 44, ch); x += 52;

    if (g_clear_btn) SP(g_clear_btn, x, y2, 56, ch); x += 66;

    if (g_ai_btn) { SP(g_ai_btn, x, y2, 92, ch); x += 104; }

    // 状态文字放第二行右侧，比挤在第一行末尾宽得多，不再被裁成半个字
    if (g_status_label) SP(g_status_label, x - 10, y2, (w - 32 - (x - 10) > 80 ? w - 32 - (x - 10) : 80), ch);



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
    g_unread++; InvalidateRect(g_hwnd, NULL, TRUE);
    start_tray_blink();
    if (g_notify_sound) MessageBeep(MB_ICONASTERISK);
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

        m.sys_color = RGB(150, 150, 150); m.height_cached = false; m.send_state = 0; m.media_file.clear(); m.quote_sender.clear(); m.quote_excerpt.clear();

        g_group_messages.insert(g_group_messages.begin(), m); ++added;

        if (!id.empty() && (min_id.empty() || _atoi64(id.c_str()) < _atoi64(min_id.c_str()))) min_id = id;

    }

    g_hist_last_id = min_id;

    g_group_scroll_y += added * 60;

    recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE);

    SetWindowTextA(g_status_label, ("  已加载云端历史 " + to_string(added) + " 条").c_str());

}



void hist_request_next() {

    if (!connected) { MessageBoxA(g_hwnd, "还没连上服务器。", "提示", MB_OK); return; }

    if (!g_account_bound) { MessageBoxA(g_hwnd, "云端历史要先登录云端账号。\n\n连上服务器后点「账号」登录即可。", "提示", MB_OK | MB_ICONINFORMATION); return; }

    if (g_hist_busy) return;

    g_hist_busy = true;

    send_msg("[HIST_REQ]" + current_room + "|" + g_hist_last_id);

    SetWindowTextA(g_status_label, "  正在读取云端历史...");

}



void on_message(const string& msg_in) {

    string msg = msg_in;

    // ================= 1. 底层控制与系统指令 =================

    if (msg == "[BANNED]") { MessageBoxA(g_hwnd, "你的 IP 已被服务器封禁。", "封禁", MB_OK | MB_ICONERROR); running = false; return; }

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

    if (msg.find("[AI_RESP]") == 0) { add_ai_message("AI", msg.substr(9)); g_ai_waiting = false; set_ai_status(""); return; }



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

    if (msg.find("[JOIN_FAIL]") == 0) { MessageBoxA(g_hwnd, ("进房失败: " + msg.substr(11)).c_str(), "错误", MB_OK | MB_ICONERROR); return; }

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

void heartbeat_thread() { while (running && connected) { Sleep(30000); if (connected && sock != INVALID_SOCKET) send_msg("[PING]"); } }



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



    if (strlen(nick) == 0) { MessageBoxA(g_hwnd, "请输入昵称", "提示", MB_OK); return false; }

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

        CreateWindowExA(0, "BUTTON", "登录", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(32), SC(316), SC(152), SC(44), h, (HMENU)3101, NULL, NULL);

        CreateWindowExA(0, "BUTTON", "注册", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(196), SC(316), SC(110), SC(44), h, (HMENU)3102, NULL, NULL);

        CreateWindowExA(0, "BUTTON", "取消", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(320), SC(316), SC(112), SC(44), h, (HMENU)3103, NULL, NULL);

        CreateWindowExA(0, "BUTTON", "×", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(ACCT_W - 48), SC(8), SC(36), SC(34), h, (HMENU)3104, NULL, NULL);

        HRGN rgn = CreateRoundRectRgn(0, 0, SC(ACCT_W) + 1, SC(ACCT_H) + 1, SC(16), SC(16));

        SetWindowRgn(h, rgn, TRUE);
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

        draw_round_rect(hdc, 0, 0, w, SC(ACCT_H), SC(8), RGB(252, 253, 255), RGB(214, 222, 233), true);

        draw_round_rect(hdc, 0, 0, w, SC(66), SC(8), RGB(45, 104, 235), CLR_INVALID, true);

        { HBRUSH hb = CreateSolidBrush(RGB(45, 104, 235)); RECT r2 = { 0, SC(46), w, SC(66) }; FillRect(hdc, &r2, hb); DeleteObject(hb); }

        acct_text(hdc, g_acct_title_font, RGB(255, 255, 255), SC(26), SC(10), SC(300), SC(26), g_acct_mode ? "注册新账号" : "登录账号", DT_LEFT | DT_SINGLELINE);

        acct_text(hdc, g_acct_sub_font, RGB(205, 222, 255), SC(26), SC(39), SC(380), SC(20), g_acct_mode ? "新昵称在这里注册，注册后可在任意服务器登录" : "输入已注册的昵称和密码登录服务器", DT_LEFT | DT_SINGLELINE);

        acct_text(hdc, g_acct_label_font, RGB(55, 65, 81), SC(32), SC(110), SC(70), SC(26), "昵称", DT_LEFT | DT_SINGLELINE);

        acct_text(hdc, g_acct_label_font, RGB(55, 65, 81), SC(32), SC(162), SC(70), SC(26), "密码", DT_LEFT | DT_SINGLELINE);

        if (g_acct_mode) acct_text(hdc, g_acct_label_font, RGB(55, 65, 81), SC(32), SC(214), SC(88), SC(26), "确认密码", DT_LEFT | DT_SINGLELINE);

        int ys[3] = { SC(95), SC(147), SC(199) };

        int rows = g_acct_mode ? 3 : 2; for (int i = 0; i < rows; i++) draw_round_rect(hdc, SC(103), ys[i], SC(336), SC(40), SC(8), RGB(255, 255, 255), RGB(203, 213, 225), true);

        acct_text(hdc, g_acct_sub_font, RGB(110, 118, 132), SC(32), SC(258), SC(420), SC(22), g_acct_mode ? "注册：昵称 2-20 字，密码至少 3 位，两次密码要一致。" : "登录：用已注册的昵称和密码，登录后设置跟着账号走。", DT_LEFT | DT_SINGLELINE);

        acct_text(hdc, g_acct_sub_font, RGB(110, 118, 132), SC(32), SC(278), SC(420), SC(22), g_acct_mode ? "已经有账号？点「返回登录」。" : "没有账号？点「去注册」新建一个。", DT_LEFT | DT_SINGLELINE);

        { HPEN pen = CreatePen(PS_SOLID, 1, RGB(238, 242, 247)); HPEN op = (HPEN)SelectObject(hdc, pen);

          MoveToEx(hdc, SC(32), SC(306), NULL); LineTo(hdc, w - SC(32), SC(306)); SelectObject(hdc, op); DeleteObject(pen); }

        EndPaint(h, &ps);

        return 0;

    }

    case WM_CTLCOLOREDIT: {

        HDC dc = (HDC)wp;

        SetTextColor(dc, RGB(31, 41, 55));

        SetBkColor(dc, RGB(255, 255, 255));

        return (LRESULT)g_acct_white_brush;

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

        COLORREF bg = primary ? (pressed ? RGB(29, 78, 216) : RGB(45, 104, 235)) : (pressed ? RGB(226, 232, 240) : RGB(243, 244, 246));

        COLORREF bd = primary ? (pressed ? RGB(29, 78, 216) : RGB(45, 104, 235)) : RGB(222, 228, 236);

        COLORREF tx = primary ? RGB(255, 255, 255) : RGB(55, 65, 81);

        RECT r = d->rcItem;

        int bw = r.right - r.left, bh = r.bottom - r.top;

        draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(10), bg, bd, true);

        const char* label = (d->CtlID == 3101) ? (g_acct_mode ? "注册" : "登录") : (d->CtlID == 3102 ? (g_acct_mode ? "返回登录" : "去注册") : "取消");

        acct_text(d->hDC, g_acct_btn_font, tx, r.left, r.top + (pressed ? 1 : 0), bw, bh, label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        return 0;

    }

    case WM_LBUTTONDOWN: {

        POINT pt = { LOWORD(lp), HIWORD(lp) };

        if (pt.x >= SC(ACCT_W - 52) && pt.y <= SC(46)) return 0;

        if (pt.y < SC(66)) { ReleaseCapture(); SendMessageA(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); }

        return 0;

    }

    case WM_LBUTTONUP: {

        POINT pt = { LOWORD(lp), HIWORD(lp) };

        if (pt.x >= SC(ACCT_W - 52) && pt.y <= SC(46)) { g_ad_ok = false; g_ad_done = true; DestroyWindow(h); }

        return 0;

    }

    case WM_COMMAND: {

        int id = LOWORD(wp);

        if (id == 3102) { g_ad_switch = 1 - g_acct_mode; g_ad_ok = false; g_ad_done = true; DestroyWindow(h); return 0; }

        if (id == 3101) {

            char a1[256] = {0}, a2[256] = {0}, a3[256] = {0};

            acct_read_fields(h, a1, a2, a3);

            acct_trim(a1); acct_trim(a2); acct_trim(a3);

            if (strlen(a1) == 0) { MessageBoxA(h, "昵称不能为空", "提示", MB_OK); return 0; }

            if (strlen(a2) < 3) { MessageBoxA(h, "密码至少 3 位", "提示", MB_OK); return 0; }

            if (g_acct_mode == 1 && strcmp(a2, a3) != 0) { MessageBoxA(h, "两次输入的密码不一致", "提示", MB_OK); return 0; }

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

            MessageBoxA(owner, "请先连接到服务器，连上之后可以选择登录云端账号。", "提示", MB_OK);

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

    // ===== v8.9.5 快捷指令：全部在客户端本地解析 =====
    if (ms == "/clear" || ms == "/清屏") {

        g_group_messages.clear(); recalc_group_layout(); update_group_scrollbar();
        InvalidateRect(g_group_canvas, NULL, TRUE); SetWindowTextA(g_input, ""); return;

    }

    if (ms == "/help" || ms == "/帮助") {

        add_group_message("系统", "指令: /me 动作   /roll [上限]   /shrug   清屏   /w 昵称 内容", false, true, false, RGB(80, 160, 220));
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

        send_msg(ms);
        size_t sp = ms.find(" ", 3);
        if (sp != string::npos) add_group_message("私聊", "[私聊] 我 -> " + ms.substr(3, sp - 3) + ": " + ms.substr(sp + 1), true, false, false, RGB(200, 120, 200));
        else add_group_message("系统", "[系统] 用法: /w 昵称 内容", false, true, false, RGB(255, 180, 0));

    } else if (!g_reply_id.empty()) {

        // v8.9.5 引用回复
        string qid = (g_reply_id == "local") ? string("0") : g_reply_id;
        string tmp = "_p" + to_string(++g_self_seq);
        send_msg("[QUOTE]" + qid + "|" + g_reply_sender + "|" + g_reply_excerpt + "|" + ms);
        add_group_message(my_nickname, ms, true, false, false, RGB(150, 150, 150), tmp, g_reply_sender, g_reply_excerpt);
        for (int i = (int)g_group_messages.size() - 1; i >= 0; --i) { if (g_group_messages[i].msg_id == tmp) { g_group_messages[i].send_state = 1; break; } }
        g_reply_id.clear(); g_reply_sender.clear(); g_reply_excerpt.clear();
        if (g_hwnd) InvalidateRect(g_hwnd, NULL, TRUE);

    } else {

        string tmp = "_p" + to_string(++g_self_seq);
        send_msg(ms);
        add_group_message(my_nickname, ms, true, false, false, RGB(150, 150, 150), tmp);
        for (int i = (int)g_group_messages.size() - 1; i >= 0; --i) { if (g_group_messages[i].msg_id == tmp) { g_group_messages[i].send_state = 1; break; } }

    }

    SetWindowTextA(g_input, "");

}



void send_file_by_path(const string& p) {

    if (!connected) return; ifstream check_file(p, ios::binary | ios::ate);

    if (!check_file.is_open()) { MessageBoxA(g_hwnd, ("无法打开文件:\n" + p).c_str(), "错误", MB_OK | MB_ICONERROR); return; }

    long long file_size = check_file.tellg(); check_file.close();

    if (file_size > MAX_FILE_SIZE) { MessageBoxA(g_hwnd, "文件过大！最大5GB", "错误", MB_OK | MB_ICONERROR); return; }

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

        MessageBoxA(g_hwnd, "这个文件打不开：格式不受支持，或文件已损坏。", "图片预览", MB_OK | MB_ICONWARNING);

        return;

    }

    int iw = (int)im->GetWidth(), ih = (int)im->GetHeight();

    if (iw <= 0 || ih <= 0) {

        delete im;

        MessageBoxA(g_hwnd, "图片尺寸读取失败，文件可能已损坏。", "图片预览", MB_OK | MB_ICONWARNING);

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

        MessageBoxA(g_hwnd, "预览窗口创建失败。", "图片预览", MB_OK | MB_ICONWARNING);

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

    if (path.empty()) { MessageBoxA(g_hwnd, "找不到这个文件，可能已经被移动或删除。", "提示", MB_OK | MB_ICONWARNING); return; }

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
// v8.9.6: 16k -> 8k，同样是 16bit 单声道，30 秒从 ~960KB 降到 ~480KB，人声基本无损
static const int VOICE_RATE = 8000;
static const int VOICE_CHUNK = 8000;

void CALLBACK VoiceWaveProc(HWAVEIN hwi, UINT uMsg, DWORD_PTR dw1, DWORD_PTR dw2) {

    if (uMsg != WIM_DATA) return;
    WAVEHDR* wh = (WAVEHDR*)dw1;
    if (!wh || !g_voice_rec) return;

    if (wh->dwBytesRecorded > 0) {

        EnterCriticalSection(&s_voice_cs);
        s_voice_pcm.insert(s_voice_pcm.end(), wh->lpData, wh->lpData + wh->dwBytesRecorded);
        LeaveCriticalSection(&s_voice_cs);

    }

    wh->dwBytesRecorded = 0;
    wh->dwFlags = 0;
    if (s_voice_in) waveInAddBuffer(hwi, wh, sizeof(WAVEHDR));

}

string wav_build(const vector<char>& pcm) {

    string out; char hdr[44];
    int data_len = (int)pcm.size();
    int byte_rate = VOICE_RATE * 2;
    int riff = 36 + data_len;

    memcpy(hdr, "RIFF", 4); memcpy(hdr + 4, &riff, 4); memcpy(hdr + 8, "WAVEfmt ", 8);
    int sz = 16; memcpy(hdr + 16, &sz, 4);
    short fmt = 1; memcpy(hdr + 20, &fmt, 2);
    short chs = 1; memcpy(hdr + 22, &chs, 2);
    int rate = VOICE_RATE; memcpy(hdr + 24, &rate, 4);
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
    wf.wFormatTag = WAVE_FORMAT_PCM; wf.nChannels = 1; wf.nSamplesPerSec = VOICE_RATE; wf.wBitsPerSample = 16;
    wf.nBlockAlign = 2; wf.nAvgBytesPerSec = VOICE_RATE * 2; wf.cbSize = 0;

    if (waveInOpen(&s_voice_in, WAVE_MAPPER, &wf, (DWORD_PTR)VoiceWaveProc, 0, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {

        s_voice_in = NULL;
        MessageBoxA(g_hwnd, "没有找到可用的麦克风，无法录制语音。", "语音消息", MB_OK | MB_ICONWARNING);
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
    if (g_voice_btn) SetWindowTextA(g_voice_btn, "● 0s");
    SetTimer(g_hwnd, 3021, 500, NULL);

}

void voice_stop_rec(bool send_it) {

    g_voice_rec = false;
    KillTimer(g_hwnd, 3021);

    if (s_voice_in) { waveInStop(s_voice_in); waveInReset(s_voice_in); }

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

    int secs = (int)(pcm.size() / (VOICE_RATE * 2));
    if (secs < 1) { if (send_it) add_group_message("系统", "[系统] 录音太短，已取消", false, true, false, RGB(200, 160, 60)); return; }

    string wav = wav_build(pcm);

    string fn = "voice_" + to_string((long long)time(0)) + "_" + to_string(rand() % 1000) + ".wav";
    ofstream vf(save_folder + fn, ios::binary);
    if (vf) { vf.write(wav.c_str(), wav.length()); vf.close(); register_media_path(fn, save_folder + fn); }

    if (!send_it) return;

    string head = "[VOICE]" + to_string(secs) + "|" + to_string((long long)wav.size()) + "\n";
    send_msg(head + wav);

    string tmp = "_p" + to_string(++g_self_seq);
    add_group_message(my_nickname, "[语音] " + fmt_secs(secs) + "   双击播放", true, false, true, RGB(80, 160, 220), tmp, "", fn);
    for (int i = (int)g_group_messages.size() - 1; i >= 0; --i) { if (g_group_messages[i].msg_id == tmp) { g_group_messages[i].send_state = 1; break; } }

}

void voice_toggle() {

    if (!connected) return;

    if (g_voice_rec) voice_stop_rec(true);
    else voice_start_rec();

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

    add_group_message(who, "[语音] " + fmt_secs(secs) + "   双击播放", false, false, true, RGB(80, 160, 220), "", "", fn);

    flash_window(); mark_unread();

}

// ==================== v8.9.5 导出聊天记录 ====================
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

    if (g_group_messages.empty()) { MessageBoxA(g_hwnd, "当前没有聊天记录可以导出。", "导出记录", MB_OK | MB_ICONINFORMATION); return; }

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
    h += string("<h1>局域网聊天记录 · 房间 ") + html_escape(current_room) + " · 导出于 " + tb + "</h1>";

    for (size_t i = 0; i < g_group_messages.size(); i++) {

        GroupMessage& m = g_group_messages[i];
        char ts[16]; strftime(ts, sizeof(ts), "%H:%M", localtime(&m.timestamp));

        if (m.is_system) { h += "<div class=\"m sys\">" + html_escape(m.content) + "</div>"; continue; }

        h += string("<div class=\"m") + (m.is_self ? " self" : "") + "\">";
        h += string("<div class=\"meta\">") + html_escape(m.sender) + " · " + ts + "</div>";

        if (!m.quote_sender.empty() || !m.quote_excerpt.empty()) {

            h += "<div style=\"border-left:3px solid #3c96f0;padding-left:8px;color:#666;font-size:13px;margin-bottom:6px\">"
                 + html_escape(m.quote_sender + ": " + m.quote_excerpt) + "</div>";

        }

        h += "<div>" + html_escape(m.content) + "</div></div>";

    }

    h += "</div></body></html>";

    ofstream of(fn, ios::binary);
    if (!of) { MessageBoxA(g_hwnd, "写入文件失败。", "导出记录", MB_OK | MB_ICONERROR); return; }
    of.write(h.c_str(), h.length()); of.close();

    MessageBoxA(g_hwnd, ("已导出 " + to_string(g_group_messages.size()) + " 条记录到:\n" + string(fn)).c_str(), "导出记录", MB_OK | MB_ICONINFORMATION);

}

// 统一的媒体打开入口：语音等带 media_file 的消息走真实文件名
void open_group_media(GroupMessage& gm) {

    if (!gm.media_file.empty()) {

        string p = media_lookup(gm.media_file);
        if (!p.empty()) { open_with_shell(p); return; }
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

}



// ==================== v8.9.2 Ctrl+F 消息搜索 ====================
HWND g_search_dlg = NULL, g_search_edit = NULL, g_search_list = NULL;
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
    case WM_CLOSE: DestroyWindow(hwnd); return 0;
    case WM_DESTROY: g_search_dlg = NULL; g_search_edit = NULL; g_search_list = NULL; return 0;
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
    g_search_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, SC(14), SC(16), SC(360), SC(28), g_search_dlg, (HMENU)1, NULL, NULL);
    HWND btn = CreateWindowExA(0, "BUTTON", "搜索", WS_CHILD | WS_VISIBLE, SC(384), SC(16), SC(68), SC(28), g_search_dlg, (HMENU)2, NULL, NULL);
    g_search_list = CreateWindowExA(0, "LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY, SC(14), SC(54), SC(438), SC(400), g_search_dlg, (HMENU)3, NULL, NULL);
    if (g_font) { SendMessageA(g_search_edit, WM_SETFONT, (WPARAM)g_font, TRUE); SendMessageA(btn, WM_SETFONT, (WPARAM)g_font, TRUE); SendMessageA(g_search_list, WM_SETFONT, (WPARAM)g_font, TRUE); }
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
        if (w == VK_ESCAPE) { emoji_panel_hide(); at_panel_hide(); g_reply_id.clear(); g_reply_sender.clear(); g_reply_excerpt.clear(); if (g_hwnd) InvalidateRect(g_hwnd, NULL, TRUE); return 0; }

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

    add_ai_message("我", ms); send_msg("[AI_REQ]" + ms); SetWindowTextA(g_ai_input, ""); g_ai_waiting = true; set_ai_status("AI 正在思考...");

}



void layout_ai_dialog(int w, int h) {

    if (w < SC(620)) w = SC(620); if (h < SC(560)) h = SC(560);

    int padding = SC(12), status_h = SC(24), input_h = SC(96), btn_w = SC(110), top_h = SC(34), top_y = SC(12), top_right = w - padding;

    if (g_ai_font_down_btn) SetWindowPos(g_ai_font_down_btn, NULL, top_right - SC(60), top_y, SC(60), top_h, SWP_NOZORDER);

    if (g_ai_font_up_btn) SetWindowPos(g_ai_font_up_btn, NULL, top_right - SC(126), top_y, SC(60), top_h, SWP_NOZORDER);

    HWND clear_btn = GetDlgItem(g_ai_dialog, 3002);

    if (clear_btn) SetWindowPos(clear_btn, NULL, top_right - SC(126) - SC(84) - SC(6), top_y, SC(84), top_h, SWP_NOZORDER);

    int canvas_y = top_y + top_h + SC(6);

    int canvas_h = h - canvas_y - input_h - status_h - 3 * padding;

    if (canvas_h < SC(160)) canvas_h = SC(160);

    if (g_ai_canvas) SetWindowPos(g_ai_canvas, NULL, padding, canvas_y, w - 2 * padding, canvas_h, SWP_NOZORDER);

    int status_y = canvas_y + canvas_h + SC(4);

    if (g_ai_status) SetWindowPos(g_ai_status, NULL, padding, status_y, w - 2 * padding, status_h, SWP_NOZORDER);

    int input_y = h - input_h - padding;

    if (g_ai_input) SetWindowPos(g_ai_input, NULL, padding, input_y, w - 2 * padding - btn_w - SC(12), input_h, SWP_NOZORDER);

    if (g_ai_send_btn) SetWindowPos(g_ai_send_btn, NULL, w - padding - btn_w, input_y, btn_w, input_h, SWP_NOZORDER);

    if (g_ai_stop_btn) SetWindowPos(g_ai_stop_btn, NULL, w - padding - btn_w, input_y, btn_w, input_h, SWP_NOZORDER);

    if (g_ai_canvas) { RECT rc; GetClientRect(g_ai_canvas, &rc); g_ai_view_width = rc.right; g_ai_view_height = rc.bottom; }

    { int _maxsy = g_ai_total_height - g_ai_view_height; if (_maxsy < 0) _maxsy = 0; if (g_ai_scroll_y > _maxsy) g_ai_scroll_y = _maxsy; if (g_ai_scroll_y < 0) g_ai_scroll_y = 0; update_ai_scrollbar(); }

    InvalidateRect(g_ai_dialog, NULL, TRUE);

}



LRESULT CALLBACK AIDialogProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {

    switch (msg) {

        case WM_CREATE: {

            g_ai_dialog = hwnd;

            g_ai_canvas = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_EX_CLIENTEDGE, 0, 0, 0, 0, hwnd, (HMENU)3100, NULL, NULL);

            SetWindowLongPtrA(g_ai_canvas, GWLP_WNDPROC, (LONG_PTR)AICanvasProc);

            g_ai_status = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);

            g_ai_input = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE | ES_WANTRETURN, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);

            g_ai_send_btn = CreateWindowExA(0, "BUTTON", "发送", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0, hwnd, (HMENU)3001, NULL, NULL);

            g_ai_stop_btn = CreateWindowExA(0, "BUTTON", "停止", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0, hwnd, (HMENU)3005, NULL, NULL);

            EnableWindow(g_ai_stop_btn, FALSE);

            CreateWindowExA(0, "BUTTON", "清空", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0, hwnd, (HMENU)3002, NULL, NULL);

            g_ai_font_up_btn = CreateWindowExA(0, "BUTTON", "A+", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0, hwnd, (HMENU)3003, NULL, NULL);

            g_ai_font_down_btn = CreateWindowExA(0, "BUTTON", "A-", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0, hwnd, (HMENU)3004, NULL, NULL);

            g_old_ai_input_proc = (WNDPROC)SetWindowLongPtrA(g_ai_input, GWLP_WNDPROC, (LONG_PTR)AIInputSubclassProc);

            SendMessageA(g_ai_input, WM_SETFONT, (WPARAM)g_font, TRUE); SendMessageA(g_ai_status, WM_SETFONT, (WPARAM)g_small_font, TRUE);

            

            if (g_ai_messages.empty()) add_ai_message("AI", "你好！有什么可以帮你的？");

            else { recalc_ai_layout(); update_ai_scrollbar(); }

            RECT rc; GetClientRect(hwnd, &rc); layout_ai_dialog(rc.right, rc.bottom);

            return 0;

        }

        case WM_SIZE: { layout_ai_dialog(LOWORD(lp), HIWORD(lp)); return 0; }

        case WM_GETMINMAXINFO: { MINMAXINFO* mmi = (MINMAXINFO*)lp; mmi->ptMinTrackSize.x = 450; mmi->ptMinTrackSize.y = 450; return 0; }

        case WM_COMMAND: {

            int id = LOWORD(wp);

            if (id == 3001) send_ai_message();

            else if (id == 3005) { send_msg("[AI_STOP]"); g_ai_waiting = false; set_ai_status("已停止生成"); }

            else if (id == 3002) { g_ai_messages.clear(); recalc_ai_layout(); update_ai_scrollbar(); InvalidateRect(g_ai_canvas, NULL, TRUE); send_msg("[AI_CLEAR]"); add_ai_message("系统", "对话已清空"); }

            else if (id == 3003) { if (g_ai_font_size < 32) { g_ai_font_size += 2; for (auto& m : g_ai_messages) m.height_cached = false; recalc_ai_layout(); update_ai_scrollbar(); InvalidateRect(g_ai_canvas, NULL, TRUE); } }

            else if (id == 3004) { if (g_ai_font_size > 8) { g_ai_font_size -= 2; for (auto& m : g_ai_messages) m.height_cached = false; recalc_ai_layout(); update_ai_scrollbar(); InvalidateRect(g_ai_canvas, NULL, TRUE); } }

            break;

        }

        case WM_CLOSE: { DestroyWindow(hwnd); return 0; }

        case WM_DESTROY: {

            g_ai_dialog = NULL; g_ai_canvas = NULL; g_ai_input = NULL; g_ai_send_btn = NULL;

            g_ai_status = NULL; g_ai_font_up_btn = NULL; g_ai_font_down_btn = NULL; return 0;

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

        wc.hbrBackground = CreateSolidBrush(RGB(240, 242, 246)); RegisterClassA(&wc); registered = true;

    }

    g_ai_dialog = CreateWindowExA(0, "AIDialogClassV883", "AI 助手", WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, SC(780), SC(820), g_hwnd, NULL, GetModuleHandle(NULL), NULL);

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

    if (sock != INVALID_SOCKET) { closesocket(sock); sock = INVALID_SOCKET; }

    SetWindowTextA(g_status_label, "  连接断开，正在自动重连...");

    thread([]() {

        string ip = g_last_addr; int port = 8888;

        size_t c = ip.find(":"); if (c != string::npos) { port = atoi(ip.c_str() + c + 1); ip = ip.substr(0, c); }

        if (ip.empty()) ip = "127.0.0.1";

        string nick = g_last_nick, pwd = g_last_pwd, want_room = g_last_room;

        int delays[10] = {1, 1, 2, 2, 3, 4, 5, 6, 8, 10};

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

#define SET_H 520

static HWND g_set_dlg = NULL, g_set_theme_cb = NULL, g_set_font_val = NULL, g_set_clip_chk = NULL;
#define WM_SYNC_RESULT (WM_USER + 141)   // v8.9.5: 设置同步完成通知
static atomic<bool> g_sync_busy(false);

// v8.9.5: 设置同步挪到后台线程。旧版在按钮回调里同步 connect + recv，
// 最长 3 秒建连 + 3 秒读，点一下面板就冻住六秒。
static void sync_start_async(bool push) {
    if (g_sync_nick.empty() || g_sync_pwd.empty()) { MessageBoxA(g_set_dlg, "先登录账号再同步设置", "同步失败", MB_OK | MB_ICONWARNING); return; }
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

        g_set_theme_cb = CreateWindowExA(0, "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, SC(140), SC(96), SC(200), SC(200), h, (HMENU)3201, NULL, NULL);

        for (int i = 0; i < 3; i++) SendMessageA(g_set_theme_cb, CB_ADDSTRING, 0, (LPARAM)themes[i].name.c_str());

        SendMessageA(g_set_theme_cb, CB_ADDSTRING, 0, (LPARAM)"跟随系统");

        SendMessageA(g_set_theme_cb, CB_SETCURSEL, g_theme_follow ? 3 : current_theme, 0);

        SendMessageA(g_set_theme_cb, WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);

        CreateWindowExA(0, "BUTTON", "A-", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(140), SC(144), SC(60), SC(34), h, (HMENU)3202, NULL, NULL);

        g_set_font_val = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, SC(220), SC(144), SC(64), SC(34), h, NULL, NULL, NULL);

        SendMessageA(g_set_font_val, WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);

        char fb[16]; sprintf(fb, "%d", current_font_size); SetWindowTextA(g_set_font_val, fb);

        CreateWindowExA(0, "BUTTON", "A+", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(300), SC(144), SC(60), SC(34), h, (HMENU)3203, NULL, NULL);

        g_set_clip_chk = CreateWindowExA(0, "BUTTON", "图片同步", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_FLAT, SC(140), SC(190), SC(200), SC(34), h, (HMENU)3204, NULL, NULL);

        SendMessageA(g_set_clip_chk, WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);

        if (g_clipboard_enabled) SendMessageA(g_set_clip_chk, BM_SETCHECK, BST_CHECKED, 0);

        CreateWindowExA(0, "BUTTON", "完成", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(140), SC(430), SC(118), SC(40), h, (HMENU)3205, NULL, NULL);

        CreateWindowExA(0, "BUTTON", "启动时自动扫描局域网", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_FLAT, SC(140), SC(252), SC(240), SC(30), h, (HMENU)3207, NULL, NULL);

        SendMessageA(GetDlgItem(h, 3207), WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);

        if (g_auto_scan) SendMessageA(GetDlgItem(h, 3207), BM_SETCHECK, BST_CHECKED, 0);

        CreateWindowExA(0, "BUTTON", "新消息提示音", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_FLAT, SC(140), SC(288), SC(240), SC(30), h, (HMENU)3208, NULL, NULL);

        SendMessageA(GetDlgItem(h, 3208), WM_SETFONT, (WPARAM)g_acct_label_font, TRUE);

        if (g_notify_sound) SendMessageA(GetDlgItem(h, 3208), BM_SETCHECK, BST_CHECKED, 0);

        CreateWindowExA(0, "BUTTON", "上传设置", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(140), SC(368), SC(118), SC(38), h, (HMENU)3209, NULL, NULL);

        CreateWindowExA(0, "BUTTON", "恢复设置", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(268), SC(368), SC(118), SC(38), h, (HMENU)3210, NULL, NULL);

        CreateWindowExA(0, "BUTTON", "取消", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(268), SC(430), SC(118), SC(40), h, (HMENU)3211, NULL, NULL);

        CreateWindowExA(0, "BUTTON", "×", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(SET_W - 48), SC(8), SC(36), SC(34), h, (HMENU)3206, NULL, NULL);

        HRGN rgn = CreateRoundRectRgn(0, 0, SC(SET_W) + 1, SC(SET_H) + 1, SC(16), SC(16)); SetWindowRgn(h, rgn, TRUE);

        return 0;

    }

    case WM_ERASEBKGND: return 1;

    case WM_PAINT: {

        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc); int w = rc.right;

        draw_round_rect(hdc, 0, 0, w, SC(SET_H), SC(8), RGB(252, 253, 255), RGB(214, 222, 233), true);

        draw_round_rect(hdc, 0, 0, w, SC(66), SC(8), RGB(45, 104, 235), CLR_INVALID, true);

        { HBRUSH hb = CreateSolidBrush(RGB(45, 104, 235)); RECT r2 = { 0, SC(46), w, SC(66) }; FillRect(hdc, &r2, hb); DeleteObject(hb); }

        acct_text(hdc, g_acct_title_font, RGB(255, 255, 255), SC(26), SC(10), SC(300), SC(26), "设置", DT_LEFT | DT_SINGLELINE);

        acct_text(hdc, g_acct_sub_font, RGB(205, 222, 255), SC(26), SC(39), SC(340), SC(20), "主题 / 字号 / 图片同步", DT_LEFT | DT_SINGLELINE);

        acct_text(hdc, g_acct_label_font, RGB(55, 65, 81), SC(32), SC(100), SC(100), SC(26), "主题", DT_LEFT | DT_SINGLELINE);

        acct_text(hdc, g_acct_label_font, RGB(55, 65, 81), SC(32), SC(150), SC(100), SC(26), "字号", DT_LEFT | DT_SINGLELINE);

        acct_text(hdc, g_acct_label_font, RGB(55, 65, 81), SC(32), SC(196), SC(100), SC(26), "同步", DT_LEFT | DT_SINGLELINE);

        { HPEN pen = CreatePen(PS_SOLID, 1, RGB(232, 236, 242)); HPEN op = (HPEN)SelectObject(hdc, pen);

          MoveToEx(hdc, SC(32), SC(236), NULL); LineTo(hdc, w - SC(32), SC(236)); SelectObject(hdc, op); DeleteObject(pen); }

        acct_text(hdc, g_acct_label_font, RGB(55, 65, 81), SC(32), SC(330), SC(300), SC(24), "账号与设置同步", DT_LEFT | DT_SINGLELINE);

        { char ab[512]; sprintf(ab, "%s%s", g_sync_nick.empty() ? "未登录账号" : "已登录 ", g_sync_nick.empty() ? "" : g_sync_nick.c_str());

          acct_text(hdc, g_acct_sub_font, RGB(110, 118, 132), SC(32), SC(352), SC(356), SC(22), ab, DT_LEFT | DT_SINGLELINE); }

        acct_text(hdc, g_acct_sub_font, RGB(110, 118, 132), SC(32), SC(486), SC(356), SC(22), "主题 / 字号 / 开关会跟随账号，换电脑点「恢复设置」。", DT_LEFT | DT_SINGLELINE);


        EndPaint(h, &ps); return 0;

    }

    case WM_CTLCOLORSTATIC: { HDC dc = (HDC)wp; SetTextColor(dc, RGB(31, 41, 55)); SetBkColor(dc, RGB(252, 253, 255)); return (LRESULT)g_acct_white_brush; }

    case WM_CTLCOLOREDIT: { HDC dc = (HDC)wp; SetTextColor(dc, RGB(31, 41, 55)); SetBkColor(dc, RGB(255, 255, 255)); return (LRESULT)g_acct_white_brush; }

    case WM_CTLCOLORLISTBOX: { HDC dc = (HDC)wp; SetTextColor(dc, RGB(31, 41, 55)); SetBkColor(dc, RGB(255, 255, 255)); return (LRESULT)g_acct_white_brush; }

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

        bool primary = (d->CtlID == 3205);

        bool pressed = (d->itemState & ODS_SELECTED) != 0;

        COLORREF bg = primary ? (pressed ? RGB(29, 78, 216) : RGB(45, 104, 235)) : (pressed ? RGB(226, 232, 240) : RGB(243, 244, 246));

        COLORREF bd = primary ? bg : RGB(222, 228, 236);

        COLORREF tx = primary ? RGB(255, 255, 255) : RGB(55, 65, 81);

        draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(10), bg, bd, true);

        const char* label = (d->CtlID == 3205) ? "保存" : (d->CtlID == 3202 ? "A-" : (d->CtlID == 3203 ? "A+" : (d->CtlID == 3209 ? "上传设置" : (d->CtlID == 3210 ? "恢复设置" : "取消"))));

        acct_text(d->hDC, g_acct_btn_font, tx, r.left, r.top + (pressed ? 1 : 0), bw, bh, label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        return 0;

    }

    case WM_LBUTTONDOWN: {

        POINT pt = { LOWORD(lp), HIWORD(lp) };

        if (pt.y < SC(66)) { ReleaseCapture(); SendMessageA(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); }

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

        else if (id == 3209) { sync_start_async(true); }

        else if (id == 3210) { sync_start_async(false); }

        else if (id == 3205 || id == 3206 || id == 3211) { save_config(); DestroyWindow(h); }

        return 0;

    }

    case WM_SYNC_RESULT: {
        char* pc = (char*)lp;
        string m = pc ? pc : "";
        delete[] pc;
        if (wp == 110) { settings_unpack(m); MessageBoxA(h, ("已从账号 " + g_sync_nick + " 恢复设置").c_str(), "同步", MB_OK | MB_ICONINFORMATION); }
        else if (wp == 100) MessageBoxA(h, m.c_str(), "同步", MB_OK | MB_ICONINFORMATION);
        else MessageBoxA(h, m.c_str(), "同步失败", MB_OK | MB_ICONWARNING);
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
#define EMOJI_COLS 6
#define EMOJI_CELL 64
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
        DrawTextA(mem, "彩色表情    点一下直接发送", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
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
        MessageBoxA(g_hwnd, "这是私密房间，需要密码。\n在聊天输入框输入 /pwd 密码 后发送即可进入。", "提示", MB_OK);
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

    g_export_btn = CreateWindowExA(0, "BUTTON", "导出", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2008, NULL, NULL);
            g_send_btn = CreateWindowExA(0, "BUTTON", "发送", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd, (HMENU)2005, NULL, NULL);

            

            SendMessageA(g_input, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(8, 8));

            g_old_input_proc = (WNDPROC)SetWindowLongPtrA(g_input, GWLP_WNDPROC, (LONG_PTR)InputSubclassProc);

            DragAcceptFiles(hwnd, TRUE);

            refresh_all_fonts();

            

            char desktop[MAX_PATH]; SHGetFolderPathA(NULL, CSIDL_DESKTOP, NULL, 0, desktop);

            save_folder = string(desktop) + "\\收到的文件\\"; CreateDirectoryA(save_folder.c_str(), NULL);

            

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

        case WM_DRAWITEM: {

            DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp;

            if (!d) break;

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

            if (!connected) { MessageBoxA(hwnd, "未连接服务器", "提示", MB_OK | MB_ICONWARNING); DragFinish(hDrop); break; }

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

            string msg = "发现新版本 " + info->version + "\n\n更新内容：\n" + clean_cl + "\n\n更新方式：覆盖当前程序，文件名和位置都不变：\n" + cur_exe + "\n\n是否立即下载并重启更新？";

            if (MessageBoxA(hwnd, msg.c_str(), "自动更新", MB_YESNO | MB_ICONQUESTION) == IDYES) {

                if (!info->url.empty()) { download_and_restart(info->url, info->version); }

                else MessageBoxA(hwnd, "未找到下载地址", "错误", MB_OK | MB_ICONERROR);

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

            if (n <= 0) SetWindowTextA(g_status_label, "  未发现局域网服务器，点「扫描」自己找一遍");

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

            else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {

                POINT pt; GetCursorPos(&pt); HMENU hMenu = CreatePopupMenu();

                AppendMenuA(hMenu, MF_STRING, 4001, "显示窗口"); AppendMenuA(hMenu, MF_STRING, 4004, "搜索消息"); AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL);
                AppendMenuA(hMenu, MF_STRING, 4003, g_notify_sound ? "提示音：开" : "提示音：关"); AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL); AppendMenuA(hMenu, MF_STRING, 4002, "退出");

                SetForegroundWindow(hwnd); int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, NULL);

                DestroyMenu(hMenu); PostMessageA(hwnd, WM_NULL, 0, 0);

                if (cmd == 4001) { ShowWindow(hwnd, SW_SHOW); SetForegroundWindow(hwnd); stop_tray_blink(); if (g_unread > 0) { g_unread = 0; InvalidateRect(hwnd, NULL, TRUE); } }
                else if (cmd == 4004) { show_search_dialog(); }
                else if (cmd == 4003) { g_notify_sound = !g_notify_sound; save_config(); }

                else if (cmd == 4002) { remember_session(); g_last_online = false; save_config(); running = false; connected = false; if (sock != INVALID_SOCKET) { closesocket(sock); sock = INVALID_SOCKET; } remove_tray_icon(); DestroyWindow(hwnd); }

            }

            break;

        }

        case WM_KICKED: { MessageBoxA(g_hwnd, "你已被踢出服务器。", "已断开", MB_OK | MB_ICONWARNING); running = false; remove_tray_icon(); DestroyWindow(hwnd); break; }

        case WM_SERVER_CLOSED: { start_reconnect(); break; }

        case WM_USER + 100: { EnableWindow(g_conn_btn, TRUE); SetWindowTextA(g_status_label, "  连接失败"); MessageBoxA(g_hwnd, "连接失败！", "错误", MB_OK | MB_ICONERROR); break; }

        case WM_USER + 101: {

            connected = true; g_account_bound = false; g_last_online = true;

            SetWindowTextA(g_status_label, ("  已连接 - " + my_nickname).c_str());

            EnableWindow(g_conn_btn, FALSE); EnableWindow(g_nick_edit, FALSE); EnableWindow(g_pwd_edit, FALSE); EnableWindow(g_ip_edit, FALSE);

            if (g_wake_port > 0) send_msg("[UDP]" + to_string(g_wake_port));

            if (!g_last_room.empty() && g_last_room != "大厅") { current_room = g_last_room; send_msg("[JOINROOM]" + current_room); }

            remember_session();

            thread(recv_thread, sock).detach(); thread(heartbeat_thread).detach();

            PostMessageA(hwnd, WM_USER + 104, 0, 0);

            break;

        }

        case WM_USER + 103: {

            if (wp == 1) {

                SetWindowTextA(g_status_label, ("  已连接 - " + my_nickname + "（云端）").c_str());

                MessageBoxA(hwnd, "已登录云端账号，聊天记录会留档到云端。", "云端账号", MB_OK | MB_ICONINFORMATION);

            } else {

                char* reason = (char*)lp; string r = reason ? reason : "未知原因"; delete[] reason;

                MessageBoxA(hwnd, ("登录云端账号失败：\n\n" + r).c_str(), "提示", MB_OK | MB_ICONWARNING);

            }

            break;

        }

        case WM_USER + 105: {

            thread(recv_thread, sock).detach(); thread(heartbeat_thread).detach();

            g_last_online = true;

            SetWindowTextA(g_status_label, ("  已连接 - " + my_nickname).c_str());

            if (!g_acct_email.empty()) send_msg("[BIND]" + g_acct_email + "|" + g_acct_pwd);

            remember_session();

            break;

        }

        case WM_USER + 106: {

            EnableWindow(g_conn_btn, TRUE);

            SetWindowTextA(g_status_label, "  重连失败，请手动连接");

            break;

        }

        case WM_USER + 107: {

            SetWindowTextA(g_status_label, ("  已连接 - " + my_nickname).c_str());

            MessageBoxA(hwnd, "已退出云端账号，聊天照常，只是不再留档。", "云端账号", MB_OK | MB_ICONINFORMATION);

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

                MessageBoxA(hwnd, s.c_str(), "注册成功", MB_OK | MB_ICONINFORMATION);

            } else {

                SetWindowTextA(g_status_label, "  注册失败");

                MessageBoxA(hwnd, s.c_str(), "注册失败", MB_OK | MB_ICONWARNING);

            }

            break;

        }        case WM_USER + 102: {

            char* reason = (char*)lp; string r = reason ? reason : "密码错误"; delete[] reason;

            EnableWindow(g_conn_btn, TRUE); SetWindowTextA(g_status_label, "  认证失败");

            MessageBoxA(g_hwnd, ("连接失败：\n\n" + r).c_str(), "错误", MB_OK | MB_ICONERROR); break;

        }

        

        case WM_COMMAND: {

            int id = LOWORD(wp);

            if (id == 2001) do_connect();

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

                            MessageBoxA(g_hwnd, "请输入房间密码：\n(请在聊天输入框输入 /pwd 密码 后发送)", "提示", MB_OK);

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
                std::string help = std::string("客户端 v") + MY_VERSION + "\r\n";
                help += "=====================\r\n";
                help += "【快捷操作】\r\n  回车 / Shift+回车\r\n  上/下箭头 历史\r\n  拖文件\r\n\r\n";
                help += "【撤回消息】\r\n  右键自己的消息\r\n  2 分钟内可撤回\r\n\r\n";
                help += "【图片同步】\r\n  勾选 '图片同步'\r\n  Ctrl+C 复制的图片自动发送\r\n\r\n";
                help += "【断点续传】\r\n  大文件自动分块上传\r\n  断网后重连可续传\r\n\r\n";
                help += "【媒体预览】\r\n  双击聊天里的文件\r\n  图片在应用内预览，视频 / 音乐交给系统默认程序\r\n\r\n";
                help += "【搜索消息】\r\n  Ctrl+F 或标题栏「搜索消息」\r\n  支持双击跳转到命中的那条\r\n\r\n";
                help += "【消息回执】\r\n  单勾 = 服务器已收到\r\n  双勾 = 房间里有人已读\r\n\r\n";
                help += "【@提醒 / 引用回复】\r\n  输入 @ 弹出成员列表\r\n  右键消息选「引用回复」\r\n\r\n";
                help += "【快捷指令】\r\n  /me /roll /shrug /clear /help\r\n\r\n";
                help += "【语音消息】\r\n  点麦克风按钮开始录音\r\n  最长 30 秒，再点一次发送\r\n\r\n";
                help += "【导出记录】\r\n  点「导出」，存成单文件 HTML\r\n\r\n";
                help += "【扫描服务器】\r\n  点「扫描」列出局域网内全部服务器\r\n  双击直接连接\r\n\r\n";
                help += "【AI 助手】\r\n  点 'AI 助手' 按钮\r\n";
                MessageBoxA(hwnd, help.c_str(), "使用说明", MB_OK | MB_ICONINFORMATION);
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

    if (!g_hwnd) { MessageBoxA(NULL, "创建窗口失败！", "错误", MB_OK | MB_ICONERROR); return 1; }

    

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

