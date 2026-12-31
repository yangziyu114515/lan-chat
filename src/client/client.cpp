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
// MFPlay 的完整定义被 #if (WINVER >= _WIN32_WINNT_WIN7) 包着，而本文件顶部把 WINVER 定成 Vista(0x0600)，
// 所以只在包含 MF 头文件期间临时抬到 Win7，不动全局宏（实测可与 dshow / wincodec / gdiplus 共存）
#pragma push_macro("WINVER")
#undef WINVER
#define WINVER 0x0601
#include <mfapi.h>
#include <mfplay.h>
#pragma pop_macro("WINVER")
#include <string>
#include <thread>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <chrono>
#include <fstream>
#include <sstream>
#include <deque>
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
#define WM_UPDATE_DONE (WM_USER + 501)
#define WM_CLIPBOARD_IMAGE (WM_USER + 400)
#define WM_KICKED (WM_USER + 200)
#define WM_SERVER_CLOSED (WM_USER + 201)
#define WM_UPLOAD_PROGRESS (WM_USER + 510)
#define WM_DOWNLOAD_PROGRESS (WM_USER + 511)
struct UploadProgressMsg { string file_id; string name; int pct; bool done; long long size = -1; bool failed = false; };
#ifndef WM_CLIPBOARDUPDATE
#define WM_CLIPBOARDUPDATE 0x031D
#endif
// ============ 版本配置 ============
#include "protocol.h"
#include "client_internal.h"
#include "lc_util.h"
#include "lc_update.h"
#include "lc_wincompat.h"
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
// v9.0.2 M5: 播放倍速/音量记忆（内联语音条与独立播放窗共用；键名 play_rate/play_volume，避开录音采样率 voice_rate）
float g_play_rate = 1.0f;
int g_play_volume = 100;
// ===== v9.0.4 M6：崩溃记录与运行日志（best-effort，文件落在 exe 同目录） =====
bool g_run_log_enabled = true;
bool g_auto_update = true;   // v9.0.6 Steam 式启动静默增量更新（ini: auto_update=0 关闭）
static string lc_exe_dir() {
    char buf[MAX_PATH]; GetModuleFileNameA(NULL, buf, MAX_PATH);
    char* s = strrchr(buf, '\\'); if (s) { s[1] = 0; return string(buf); }
    return string("");
}
static void lc_dump_stack(FILE* fp);
static LONG WINAPI lc_crash_filter(EXCEPTION_POINTERS* ep) {
    string f = lc_exe_dir() + "client_crash.log";
    FILE* fp = fopen(f.c_str(), "a");
    if (fp) {
        SYSTEMTIME st; GetLocalTime(&st);
        DWORD code = (ep && ep->ExceptionRecord) ? ep->ExceptionRecord->ExceptionCode : 0;
        void* addr = (ep && ep->ExceptionRecord) ? ep->ExceptionRecord->ExceptionAddress : NULL;
        fprintf(fp, "[%04d-%02d-%02d %02d:%02d:%02d] 崩溃 异常码=0x%08X 地址=%p PID=%lu\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
            code, addr, GetCurrentProcessId());
        // 抓取调用栈返回地址（相对主模块偏移），便于 addr2line 定位
        lc_dump_stack(fp);
        fclose(fp);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
void lc_log(const char* tag, const string& msg) {
    if (!g_run_log_enabled) return;
    FILE* fp = fopen((lc_exe_dir() + "client_run.log").c_str(), "a");
    if (!fp) return;
    SYSTEMTIME st; GetLocalTime(&st);
    fprintf(fp, "[%04d-%02d-%02d %02d:%02d:%02d] [%s] %s\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
        tag ? tag : "", msg.c_str());
    fclose(fp);
}
static void lc_dump_stack(FILE* fp) {
    void* frames[40]; USHORT n = RtlCaptureStackBackTrace(0, 40, frames, NULL);
    for (USHORT i = 0; i < n; i++) {
        HMODULE m = NULL; DWORD_PTR off = 0;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)frames[i], &m) && m) {
            off = (DWORD_PTR)frames[i] - (DWORD_PTR)m;
            char mn[MAX_PATH] = {0}; GetModuleFileNameA(m, mn, MAX_PATH);
            fprintf(fp, "  [#%02d] %s!+0x%p\n", i, mn, (void*)off);
        } else fprintf(fp, "  [#%02d] %p\n", i, frames[i]);
    }
}
static void lc_terminate_handler() {
    FILE* fp = fopen((lc_exe_dir() + "client_crash.log").c_str(), "a");
    if (fp) {
        SYSTEMTIME st; GetLocalTime(&st);
        fprintf(fp, "[%04d-%02d-%02d %02d:%02d:%02d] terminate: 未捕获 C++ 异常 PID=%lu\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, GetCurrentProcessId());
        lc_dump_stack(fp);
        fclose(fp);
    }
    abort();
}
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
long long g_max_upload_mb = 20480;   // v9.0.2 M3: 上行单文件上限 MB，0=不限（ini max_upload_mb，流式落盘）
const int CHUNK_SIZE = 64 * 1024;
const int DL_CHUNK_SIZE = 256 * 1024; // v9.0.2 M3: 下行块大小，与服务器一致

// v9.0.2 M3: 下行接收会话（流式写 .part，DL_END 校验后 rename）
struct DownloadSession { string file_id, filename, save_path, part_path, sender; long long total, received; int next_pct; unique_ptr<ofstream> out; set<int> chunks; time_t last_active; bool done; };
map<string, DownloadSession> g_downloads;
mutex g_dl_mutex;
void handle_dl_message(const string& msg);
void download_resume_all();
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
    int up_pct = -1;                      // 上传进度条：-1 非上传中；0..100
    string up_id;                         // 上传会话 id，进度回写用
    // v9.0.2 M2 视频缩略图（仅运行时内存，不写入聊天日志）
    string thumb_path;                    // 缓存缩略图 jpg 绝对路径
    int thumb_state = 0;                  // 0 待生成 1 生成中 2 完成 3 失败
    long long file_size = -1;             // 运行时文件大小（字节），-1 未知
    // v9.0.3 P1 一起看卡片（仅运行时内存，不写入聊天日志）
    string watch_room, watch_host, watch_file, watch_name;
    int watch_state = -1;                 // -1 非一起看；0 等待 1 播放 2 暂停 3 结束
    long long watch_pos = 0;
    int watch_members = 1;
};
HWND g_group_canvas = NULL;
vector<GroupMessage> g_group_messages;
int g_group_scroll_y = 0, g_group_total_height = 0;
// v9.0.3 P1 一起看当前会话（单例，绑定当前聊天房间）
struct WatchState {
    bool active = false, is_host = false, joined = false;
    string room, host, file_id, name, media_hash;
    long long size = 0, duration = 0, pos_ms = 0;
    bool playing = false;
    float rate = 1.0f, volume = 1.0f;
    int seq = 0;
};
WatchState g_watch;
#define WM_WATCH_OPEN (WM_USER + 142)   // v9.0.3 主线程打开一起看播放器
static bool g_watch_join_opening = false;   // 加入者播放器正在打开/已打开
static DWORD g_watch_sync_tick = 0;         // 加入者位置基准时间
static DWORD g_watch_join_miss = 0;         // 找不到本地文件的提示节流
int g_group_view_height = 0, g_group_view_width = 0;
const int GRP_AVATAR_SIZE = 32, GRP_PADDING = 10, GRP_MSG_GAP = 8, GRP_RADIUS = 12, GRP_MAX_BUBBLE = 500;
// v9.0.2 M2 视频卡片（定义在 VlcKernel 之后，此处前向声明供布局/画布使用）
bool msg_is_video(const GroupMessage& m);
void ensure_video_thumb(GroupMessage& m);
void draw_video_card(HDC hdc, GroupMessage& m, int x, int y, int w, int h, bool is_self);
int  video_card_hit(const GroupMessage& m, int client_w, int cx, int cy);
void video_thumb_notify();
void video_card_size(int client_w, int& card_w, int& card_h);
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
    if (len <= 0 || len > 2000 * 1024 * 1024) return "";   // 支持服务器主动发送大文件（上限约 2GB，协议长度为 int）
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
            if (w.find(LC_TAG_WELCOME) != 0) err = "服务器应答异常。";
            else {
                tmp_send(ts, LC_TAG_ACC_REG + nick + "|" + pwd);
                string r = tmp_recv(ts);
                if (r.find(LC_TAG_AUTH_OK) == 0) {
                    closesocket(ts);
                    PostMessageA(g_hwnd, WM_ACCT_RESULT, 1, (LPARAM)new string("注册成功，现在点「连接」就能用这个昵称登录。"));
                    return;
                }
                if (r.find(LC_TAG_AUTH_FAIL) == 0) err = "注册失败：" + r.substr(11);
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
                else if (k == "max_upload_mb") { long long mv = _atoi64(v.c_str()); if (mv >= 0) g_max_upload_mb = mv; }
                else if (k == "play_rate") { double pr = atof(v.c_str()); if (pr >= 0.25 && pr <= 4.0) g_play_rate = (float)pr; }
                else if (k == "play_volume") { int pv = atoi(v.c_str()); if (pv >= 0 && pv <= 100) g_play_volume = pv; }
                else if (k == "run_log") g_run_log_enabled = (atoi(v.c_str()) != 0);
                else if (k == "auto_update") g_auto_update = (atoi(v.c_str()) != 0);
            }
        }
    }
}
void save_config() {
    ofstream f(config_path);
    if (f) {
        RECT rc; GetWindowRect(g_hwnd, &rc);
        f << "theme=" << current_theme << "\nthemefollow=" << (g_theme_follow ? 1 : 0) << "\nfont=" << current_font_size << "\nclip=" << (g_clipboard_enabled ? 1 : 0) << "\nsound=" << (g_notify_sound ? 1 : 0) << "\nautoscan=" << (g_auto_scan ? 1 : 0) << "\nvoice_rate=" << g_voice_rate << "\nmax_upload_mb=" << g_max_upload_mb << "\nplay_rate=" << g_play_rate << "\nplay_volume=" << g_play_volume << "\nrun_log=" << (g_run_log_enabled ? 1 : 0) << "\nauto_update=" << (g_auto_update ? 1 : 0) << "\n";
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
// 全局字号变化后：枚举本进程所有顶层窗口，子控件换字体并重绘；
// 设置窗（SetDlgV886）使用独立的账号字体体系，只重绘不替换其子控件字体。
BOOL CALLBACK EnumTopFontCallback(HWND hTop, LPARAM lp) {
    DWORD pid = 0;
    GetWindowThreadProcessId(hTop, &pid);
    if (pid != GetCurrentProcessId()) return TRUE;
    char cls[32] = { 0 };
    GetClassNameA(hTop, cls, sizeof(cls));
    if (strcmp(cls, "SetDlgV886") != 0) EnumChildWindows(hTop, SetFontCallback, 0);
    if (IsWindowVisible(hTop)) InvalidateRect(hTop, NULL, TRUE);
    return TRUE;
}
void refresh_all_fonts() {
    create_fonts();
    if (g_hwnd) EnumChildWindows(g_hwnd, SetFontCallback, 0);
    EnumWindows(EnumTopFontCallback, 0);
    if (g_hwnd) InvalidateRect(g_hwnd, NULL, TRUE);
}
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

// ============ 狼人杀板子推荐（与服务端 wolf_recommend 同构） ============
static void wolf_recommend_cfg(int n, int cfg[12]) {
    for (int i = 0; i < 12; i++) cfg[i] = 0;
    cfg[11] = 1;  // 版本
    cfg[1] = 1;   // 预言家
    cfg[2] = 1;   // 女巫
    if (n >= 6) cfg[3] = 1;  // 猎人
    if (n >= 7) cfg[4] = 1;  // 守卫
    if (n >= 8) cfg[5] = 1;  // 白痴
    if (n >= 9) cfg[6] = 1;  // 骑士
    if (n >= 10) cfg[7] = 1; // 丘比特
    int wolf_total = (n <= 6) ? 2 : (n <= 9 ? 3 : (n <= 12 ? 4 : 5));
    int gods = cfg[1] + cfg[2] + cfg[3] + cfg[4] + cfg[5] + cfg[6] + cfg[7];
    int civil = n - wolf_total - gods;
    int optGods[5] = { 7, 6, 5, 4, 3 };  // 丘比特、骑士、白痴、守卫、猎人
    for (int k = 0; k < 5 && civil < 0; k++) {
        if (cfg[optGods[k]]) { cfg[optGods[k]] = 0; civil++; }
    }
    if (civil < 0) civil = 0;
    if (wolf_total >= 3 && n >= 7) cfg[0] = 1;   // 狼王
    if (wolf_total >= 4 && n >= 11) cfg[8] = 1; // 白狼王
    cfg[9] = civil;
    cfg[10] = wolf_total - cfg[0] - cfg[8];      // 普通狼
    if (cfg[10] < 1) cfg[10] = 1;
}

struct WolfRoleInfo { const char* name; const char* ability; };
static const WolfRoleInfo g_wolf_role_info[] = {
    { "狼人", "夜晚和队友一起刀人，白天伪装成好人。" },
    { "狼王", "狼人阵营；被放逐或被刀出局时可开枪带走一人，被女巫毒死不能开枪。" },
    { "白狼王", "狼人阵营；白天发言阶段可发动自爆，立即出局并带走一名玩家。" },
    { "预言家", "每晚可查验一名玩家是好人还是狼人，结果只发给你。" },
    { "女巫", "解药、毒药各一瓶；解药救当夜被刀者，毒药毒杀一人，同一夜只能用一瓶。" },
    { "猎人", "被放逐或被刀出局时可开枪带走一人，被女巫毒死不能开枪。" },
    { "守卫", "每晚守护一人（可守自己），被守护者当夜不会被狼刀死；不能连续两晚守同一人。" },
    { "白痴", "被放逐时翻牌免死，但从此失去投票权。" },
    { "骑士", "白天发言阶段可决斗一次：目标是狼则狼死，是好人则骑士死，每局一次。" },
    { "丘比特", "首夜选择两名玩家结为情侣；一方出局，另一方立即殉情，殉情出局不能开枪。" },
    { "平民", "没有夜间行动，白天靠发言和投票找出狼人；本局有平民时，平民全部出局则狼人屠民获胜。" }
};

static const char* wolf_ability_text() {
    static string s;
    if (!s.empty()) return s.c_str();
    s = "【狼人阵营】\r\n";
    for (int i = 0; i <= 2; i++) { s += "· "; s += g_wolf_role_info[i].name; s += "："; s += g_wolf_role_info[i].ability; s += "\r\n"; }
    s += "\r\n【好人神职】\r\n";
    for (int i = 3; i <= 9; i++) { s += "· "; s += g_wolf_role_info[i].name; s += "："; s += g_wolf_role_info[i].ability; s += "\r\n"; }
    s += "\r\n【平民】\r\n· 平民："; s += g_wolf_role_info[10].ability; s += "\r\n";
    s += "\r\n【胜负规则】\r\n狼人全部出局 → 好人获胜。\r\n神职全部出局（屠神），或本局有平民且平民全部出局（屠民）→ 狼人获胜。\r\n丘比特情侣中若有人出局，另一人立即殉情，殉情出局不能开枪。";
    return s.c_str();
}

// 按服务器广播的板子摘要（如 “狼×2 狼王 预言家 平民×1”）只列本局出场角色
static vector<string> gg_split(const string& s, char d);  // 定义在游戏空间布局段
static string wolf_board_confirm_text(const string& board) {
    vector<string> toks = gg_split(board, ' ');
    bool present[11] = { false };
    int count[11] = { 0 };
    if (board.empty()) {
        for (int i = 0; i < 11; i++) present[i] = true;  // 兜底：摘要缺失时展示全部
    } else {
        for (size_t t = 0; t < toks.size(); t++) {
            string tk = toks[t];
            for (int i = 0; i < 11; i++) {
                string nm = g_wolf_role_info[i].name;
                if (tk == nm) { present[i] = true; count[i] = 1; }
                else if (nm == "狼人" && tk.compare(0, 2, "狼×") == 0) { present[i] = true; count[i] = atoi(tk.c_str() + 2); }
                else if (nm == "平民" && tk.compare(0, 3, "平民×") == 0) { present[i] = true; count[i] = atoi(tk.c_str() + 3); }
            }
        }
    }
    string s = "本局板子：" + (board.empty() ? string("（服务器未提供摘要，以下为全部角色）") : board) + "\r\n";
    s += "请先确认本局出场角色与能力，再点下方按钮确认开局。\r\n\r\n";
    for (int i = 0; i < 11; i++) {
        if (!present[i]) continue;
        s += "【";
        s += g_wolf_role_info[i].name;
        if (count[i] > 1) { s += " ×"; s += to_string(count[i]); }
        s += "】\r\n";
        s += g_wolf_role_info[i].ability;
        s += "\r\n\r\n";
    }
    s += "【胜负】狼人全灭→好人胜；神职全灭（屠神），或本局平民全灭（屠民）→狼人胜。";
    return s;
}

// ============ 狼人杀开局板子弹窗（房主点开始时弹出，12 字段） ============
struct WolfRoleState {
    int nplayers;
    int* cfg;
    HWND chk[9];
    HWND edWolf, edCivil, err, total;
    int result;
};

static void wolf_dlg_refresh(HWND h, WolfRoleState* st) {
    if (!st || !st->total) return;
    int sum = 0;
    for (int i = 0; i < 9; i++)
        if (SendMessageA(st->chk[i], BM_GETCHECK, 0, 0) == BST_CHECKED) sum++;
    char wb[16] = { 0 }, cb[16] = { 0 };
    GetWindowTextA(st->edWolf, wb, 15);
    GetWindowTextA(st->edCivil, cb, 15);
    int wolves = atoi(wb), civil = atoi(cb);
    if (wolves < 0) wolves = 0;
    if (civil < 0) civil = 0;
    sum += wolves + civil;
    char buf[96];
    sprintf_s(buf, "合计 %d / %d 人（普通狼 %d，平民 %d）", sum, st->nplayers, wolves, civil);
    SetWindowTextA(st->total, buf);
    SetWindowTextA(st->err, sum == st->nplayers ? "" : "数量合计必须等于房间人数，可点「推荐板子」自动配平。");
    InvalidateRect(st->total, NULL, TRUE);
    InvalidateRect(st->err, NULL, TRUE);
}

static LRESULT CALLBACK WolfRoleDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    WolfRoleState* st = (WolfRoleState*)GetWindowLongPtrA(h, GWLP_USERDATA);
    switch (m) {
    case WM_CREATE: {
        CREATESTRUCTA* cs = (CREATESTRUCTA*)lp;
        st = (WolfRoleState*)cs->lpCreateParams;
        SetWindowLongPtrA(h, GWLP_USERDATA, (LONG_PTR)st);
        const char* names[9] = {
            "狼王（狼阵营，出局可开枪）", "预言家（每晚查验一人）", "女巫（解药/毒药各一瓶）",
            "猎人（出局可开枪带人）", "守卫（每晚守护一人）", "白痴（被投翻牌免死）",
            "骑士（白天决斗一次）", "丘比特（首夜连情侣）", "白狼王（自爆带走一人）"
        };
        int W = SC(640), x = SC(24), y = SC(78), ch = SC(27);
        for (int i = 0; i < 9; i++) {
            st->chk[i] = CreateWindowExA(0, "BUTTON", names[i], WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                         x, y + i * ch, SC(330), ch,
                                         h, (HMENU)(INT_PTR)(3400 + i), GetModuleHandleA(NULL), NULL);
            SendMessageA(st->chk[i], BM_SETCHECK, st->cfg[i] ? BST_CHECKED : BST_UNCHECKED, 0);
        }
        int rx = SC(386), rw = SC(230);
        CreateWindowExA(0, "STATIC", "普通狼数量（不含狼王/白狼王）", WS_CHILD | WS_VISIBLE | SS_LEFT,
                        rx, SC(78), rw, SC(30), h, (HMENU)34201, GetModuleHandleA(NULL), NULL);
        st->edWolf = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_NUMBER,
                                     rx, SC(108), SC(80), SC(24), h, (HMENU)3420, GetModuleHandleA(NULL), NULL);
        char num[16]; sprintf_s(num, "%d", st->cfg[10]); SetWindowTextA(st->edWolf, num);
        CreateWindowExA(0, "STATIC", "平民数量", WS_CHILD | WS_VISIBLE | SS_LEFT,
                        rx, SC(142), rw, SC(20), h, (HMENU)34202, GetModuleHandleA(NULL), NULL);
        st->edCivil = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_NUMBER,
                                       rx, SC(164), SC(80), SC(24), h, (HMENU)3421, GetModuleHandleA(NULL), NULL);
        sprintf_s(num, "%d", st->cfg[9]); SetWindowTextA(st->edCivil, num);
        st->total = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                    rx, SC(196), rw, SC(20), h, (HMENU)3411, GetModuleHandleA(NULL), NULL);
        CreateWindowExA(0, "BUTTON", "按人数推荐板子", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                        rx, SC(224), SC(150), SC(32), h, (HMENU)3430, GetModuleHandleA(NULL), NULL);
        CreateWindowExA(0, "STATIC",
                        "狼王、白狼王都属于狼人阵营；所有角色数量之和必须等于房间人数。",
                        WS_CHILD | WS_VISIBLE | SS_LEFT,
                        rx, SC(264), rw, SC(56), h, (HMENU)34203, GetModuleHandleA(NULL), NULL);
        CreateWindowExA(0, "STATIC", "角色能力说明（开局前可对照）", WS_CHILD | WS_VISIBLE | SS_LEFT,
                        x, SC(330), SC(300), SC(18), h, (HMENU)34120, GetModuleHandleA(NULL), NULL);
        CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", wolf_ability_text(),
                        WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL,
                        x, SC(350), W - SC(48), SC(178), h, (HMENU)3412, GetModuleHandleA(NULL), NULL);
        st->err = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                  x, SC(536), W - SC(48), SC(20), h, (HMENU)3410, GetModuleHandleA(NULL), NULL);
        int btnW = SC(118), btnH = SC(38), gap = SC(12), right = SC(22), btnY = SC(590);
        CreateWindowExA(0, "BUTTON", "确定开局", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                        W - right - btnW, btnY, btnW, btnH, h, (HMENU)(INT_PTR)IDOK, GetModuleHandleA(NULL), NULL);
        CreateWindowExA(0, "BUTTON", "取消", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                        W - right - btnW - gap - btnW, btnY, btnW, btnH, h, (HMENU)(INT_PTR)IDCANCEL, GetModuleHandleA(NULL), NULL);
        wolf_dlg_refresh(h, st);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        SetBkMode(hdc, TRANSPARENT);
        int cid = GetDlgCtrlID((HWND)lp);
        if (m == WM_CTLCOLORSTATIC && cid == 3410) SetTextColor(hdc, RGB(232, 96, 96));
        else if (m == WM_CTLCOLORSTATIC && cid == 3411) SetTextColor(hdc, RGB(45, 104, 235));
        else SetTextColor(hdc, g_themes_full[current_theme].normal_fg);
        static HBRUSH s_bg = NULL;
        if (!s_bg) s_bg = CreateSolidBrush(g_themes_full[current_theme].panel_bg);
        return (LRESULT)s_bg;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        SetBkColor(hdc, input_well_color());
        SetTextColor(hdc, g_themes_full[current_theme].normal_fg);
        static HBRUSH s_ed = NULL;
        if (!s_ed) s_ed = CreateSolidBrush(input_well_color());
        return (LRESULT)s_ed;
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
        DrawTextA(hdc, "配置本局板子（11 种角色 · 最多 16 人）", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of);
        HFONT bf = (HFONT)SelectObject(hdc, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(hdc, g_themes_full[current_theme].status_fg);
        RECT hr = { SC(24), th + SC(6), W - SC(48), SC(20) };
        DrawTextA(hdc, "勾选特殊角色并填写普通狼/平民数量，合计必须等于房间人数；开局后全员确认才发牌。", -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, bf);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp;
        if (!d || (d->CtlID != IDOK && d->CtlID != IDCANCEL && d->CtlID != 3430)) return 0;
        bool pressed = (d->itemState & ODS_SELECTED) != 0;
        RECT r = d->rcItem; int bw = r.right - r.left, bh = r.bottom - r.top;
        bool primary = (d->CtlID == IDOK);
        COLORREF bg, bd, tx;
        if (primary) { bg = pressed ? RGB(29, 78, 216) : RGB(45, 104, 235); bd = bg; tx = RGB(255, 255, 255); }
        else if (d->CtlID == 3430) { bg = pressed ? input_well_border() : input_well_color(); bd = input_well_border(); tx = RGB(45, 104, 235); }
        else { bg = pressed ? input_well_border() : input_well_color(); bd = input_well_border(); tx = g_themes_full[current_theme].normal_fg; }
        draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(10), bg, bd, true);
        HFONT of = (HFONT)SelectObject(d->hDC, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(d->hDC, tx); SetBkMode(d->hDC, TRANSPARENT);
        const char* lab = primary ? "确定开局" : (d->CtlID == 3430 ? "推荐板子" : "取消");
        DrawTextA(d->hDC, lab, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(d->hDC, of);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        if (id >= 3400 && id <= 3408 && code == BN_CLICKED) { wolf_dlg_refresh(h, st); return 0; }
        if ((id == 3420 || id == 3421) && code == EN_CHANGE) { wolf_dlg_refresh(h, st); return 0; }
        if (id == 3430) {
            int tmp[12];
            wolf_recommend_cfg(st->nplayers, tmp);
            for (int i = 0; i < 9; i++) SendMessageA(st->chk[i], BM_SETCHECK, tmp[i] ? BST_CHECKED : BST_UNCHECKED, 0);
            char num[16];
            sprintf_s(num, "%d", tmp[10]); SetWindowTextA(st->edWolf, num);
            sprintf_s(num, "%d", tmp[9]); SetWindowTextA(st->edCivil, num);
            wolf_dlg_refresh(h, st);
            return 0;
        }
        if (id == IDOK) {
            int v[12] = { 0 };
            for (int i = 0; i < 9; i++) v[i] = (SendMessageA(st->chk[i], BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
            char wb[16] = { 0 }, cb[16] = { 0 };
            GetWindowTextA(st->edWolf, wb, 15);
            GetWindowTextA(st->edCivil, cb, 15);
            v[10] = atoi(wb); v[9] = atoi(cb); v[11] = 1;
            if (v[9] < 0 || v[10] < 0) { SetWindowTextA(st->err, "数量不能为负数。"); return 0; }
            int sum = v[0] + v[1] + v[2] + v[3] + v[4] + v[5] + v[6] + v[7] + v[8] + v[9] + v[10];
            if (sum != st->nplayers) {
                char e[128]; sprintf_s(e, "合计 %d 人与房间 %d 人不一致，请调整或点「推荐板子」。", sum, st->nplayers);
                SetWindowTextA(st->err, e);
                return 0;
            }
            if (v[0] + v[8] + v[10] < 1) { SetWindowTextA(st->err, "至少要有 1 名狼人阵营玩家。"); return 0; }
            for (int i = 0; i < 12; i++) st->cfg[i] = v[i];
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

// 模态弹出板子配置；返回 IDOK/IDCANCEL，cfg 为 12 字段
static int wolf_role_dialog(HWND owner, int nplayers, int cfg[12]) {
    static bool cls = false;
    if (!cls) {
        WNDCLASSA wc = {};
        wc.lpfnWndProc = WolfRoleDlgProc; wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = NULL;
        wc.lpszClassName = "LcWolfRoleV907";
        RegisterClassA(&wc); cls = true;
    }
    int W = SC(640), H = SC(644);
    int sx, sy;
    if (owner && IsWindow(owner)) {
        RECT orc; GetWindowRect(owner, &orc);
        sx = orc.left + ((orc.right - orc.left) - W) / 2;
        sy = orc.top + ((orc.bottom - orc.top) - H) / 2;
    } else { sx = (GetSystemMetrics(SM_CXSCREEN) - W) / 2; sy = (GetSystemMetrics(SM_CYSCREEN) - H) / 2; }
    if (sx < 0) sx = 0; if (sy < 0) sy = 0;
    WolfRoleState* st = new WolfRoleState();
    st->nplayers = nplayers; st->cfg = cfg; st->result = IDCANCEL;
    HWND h = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, "LcWolfRoleV907", "配置狼人杀板子",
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

// ============ 狼人杀角色图鉴（只读模态） ============
static LRESULT CALLBACK WolfBookDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        int W = SC(520), H = SC(560);
        CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", wolf_ability_text(),
                        WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL,
                        SC(18), SC(58), W - SC(36), H - SC(120), h, (HMENU)3500, GetModuleHandleA(NULL), NULL);
        CreateWindowExA(0, "BUTTON", "我知道了", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                        W - SC(138), H - SC(52), SC(120), SC(36), h, (HMENU)IDOK, GetModuleHandleA(NULL), NULL);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp; SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, g_themes_full[current_theme].normal_fg);
        static HBRUSH s_bg = NULL;
        if (!s_bg) s_bg = CreateSolidBrush(g_themes_full[current_theme].panel_bg);
        return (LRESULT)s_bg;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        SetBkColor(hdc, input_well_color());
        SetTextColor(hdc, g_themes_full[current_theme].normal_fg);
        static HBRUSH s_ed = NULL;
        if (!s_ed) s_ed = CreateSolidBrush(input_well_color());
        return (LRESULT)s_ed;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc); int W = rc.right, H = rc.bottom;
        draw_round_rect(hdc, 0, 0, W, H, SC(16), g_themes_full[current_theme].panel_bg, input_well_border(), true);
        int th = SC(46);
        draw_round_rect(hdc, 0, 0, W, th, SC(16), RGB(45, 104, 235), CLR_INVALID, true);
        { HBRUSH hb = CreateSolidBrush(RGB(45, 104, 235)); RECT r2 = { 0, th - SC(16), W, th }; FillRect(hdc, &r2, hb); DeleteObject(hb); }
        HFONT of = (HFONT)SelectObject(hdc, g_title_font ? g_title_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT);
        RECT tr = { SC(20), 0, W - SC(20), th };
        DrawTextA(hdc, "狼人杀角色图鉴", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp;
        if (!d || d->CtlID != IDOK) return 0;
        bool pressed = (d->itemState & ODS_SELECTED) != 0;
        RECT r = d->rcItem;
        COLORREF bg = pressed ? RGB(29, 78, 216) : RGB(45, 104, 235);
        draw_round_rect(d->hDC, r.left, r.top, r.right - r.left, r.bottom - r.top, SC(10), bg, bg, true);
        HFONT of = (HFONT)SelectObject(d->hDC, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(d->hDC, RGB(255, 255, 255)); SetBkMode(d->hDC, TRANSPARENT);
        DrawTextA(d->hDC, "我知道了", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(d->hDC, of);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) DestroyWindow(h);
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { DestroyWindow(h); return 0; }
        return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}

static void wolf_book_dialog(HWND owner) {
    static bool cls = false;
    if (!cls) {
        WNDCLASSA wc = {};
        wc.lpfnWndProc = WolfBookDlgProc; wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = NULL;
        wc.lpszClassName = "LcWolfBookV907";
        RegisterClassA(&wc); cls = true;
    }
    int W = SC(520), H = SC(560);
    int sx, sy;
    if (owner && IsWindow(owner)) {
        RECT orc; GetWindowRect(owner, &orc);
        sx = orc.left + ((orc.right - orc.left) - W) / 2;
        sy = orc.top + ((orc.bottom - orc.top) - H) / 2;
    } else { sx = (GetSystemMetrics(SM_CXSCREEN) - W) / 2; sy = (GetSystemMetrics(SM_CYSCREEN) - H) / 2; }
    if (sx < 0) sx = 0; if (sy < 0) sy = 0;
    HWND h = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, "LcWolfBookV907", "角色图鉴",
                             WS_POPUP | WS_CLIPCHILDREN, sx, sy, W, H, owner, NULL, GetModuleHandleA(NULL), NULL);
    if (!h) return;
    HRGN rgn = CreateRoundRectRgn(0, 0, W + 1, H + 1, SC(16), SC(16));
    SetWindowRgn(h, rgn, TRUE);
    bool od = false;
    if (owner && IsWindowEnabled(owner) && GetWindowThreadProcessId(owner, NULL) == GetCurrentThreadId()) {
        EnableWindow(owner, FALSE); od = true;
    }
    ShowWindow(h, SW_SHOW); UpdateWindow(h);
    MSG msg;
    while (IsWindow(h)) {
        BOOL r = GetMessageA(&msg, NULL, 0, 0);
        if (r <= 0) break;
        TranslateMessage(&msg); DispatchMessageA(&msg);
    }
    if (od && owner && IsWindow(owner)) { EnableWindow(owner, TRUE); SetForegroundWindow(owner); }
}
// ============ 开局前「本局角色+能力」强制确认窗 ============
struct WolfConfirmState { string text; bool already; int result; };
static LRESULT CALLBACK WolfConfirmDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    WolfConfirmState* st = (WolfConfirmState*)GetWindowLongPtrA(h, GWLP_USERDATA);
    switch (m) {
    case WM_CREATE: {
        CREATESTRUCTA* cs = (CREATESTRUCTA*)lp;
        st = (WolfConfirmState*)cs->lpCreateParams;
        SetWindowLongPtrA(h, GWLP_USERDATA, (LONG_PTR)st);
        int W = SC(560), H = SC(600);
        CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", st->text.c_str(),
                        WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL,
                        SC(18), SC(58), W - SC(36), H - SC(122), h, (HMENU)3600, GetModuleHandleA(NULL), NULL);
        int btnW = SC(168), btnH = SC(38), gap = SC(12), right = SC(20), btnY = H - SC(54);
        CreateWindowExA(0, "BUTTON", st->already ? "我已确认（关闭）" : "我已阅读并确认",
                        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                        W - right - btnW, btnY, btnW, btnH, h, (HMENU)IDOK, GetModuleHandleA(NULL), NULL);
        CreateWindowExA(0, "BUTTON", "再看看", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                        W - right - btnW - gap - SC(96), btnY, SC(96), btnH, h, (HMENU)IDCANCEL, GetModuleHandleA(NULL), NULL);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp; SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, g_themes_full[current_theme].normal_fg);
        static HBRUSH s_bg = NULL;
        if (!s_bg) s_bg = CreateSolidBrush(g_themes_full[current_theme].panel_bg);
        return (LRESULT)s_bg;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        SetBkColor(hdc, input_well_color());
        SetTextColor(hdc, g_themes_full[current_theme].normal_fg);
        static HBRUSH s_ed = NULL;
        if (!s_ed) s_ed = CreateSolidBrush(input_well_color());
        return (LRESULT)s_ed;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc); int W = rc.right, H = rc.bottom;
        draw_round_rect(hdc, 0, 0, W, H, SC(16), g_themes_full[current_theme].panel_bg, input_well_border(), true);
        int th = SC(46);
        draw_round_rect(hdc, 0, 0, W, th, SC(16), RGB(45, 104, 235), CLR_INVALID, true);
        { HBRUSH hb = CreateSolidBrush(RGB(45, 104, 235)); RECT r2 = { 0, th - SC(16), W, th }; FillRect(hdc, &r2, hb); DeleteObject(hb); }
        HFONT of = (HFONT)SelectObject(hdc, g_title_font ? g_title_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT);
        RECT tr = { SC(20), 0, W - SC(20), th };
        DrawTextA(hdc, "确认本局板子与角色能力", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of);
        HFONT bf = (HFONT)SelectObject(hdc, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(hdc, g_themes_full[current_theme].status_fg);
        RECT hr = { SC(20), th + SC(4), W - SC(40), SC(18) };
        DrawTextA(hdc, "看完本局出场角色与能力后，点右下角按钮确认；全员确认后才会发牌开始行动。", -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, bf);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp;
        if (!d || (d->CtlID != IDOK && d->CtlID != IDCANCEL)) return 0;
        bool pressed = (d->itemState & ODS_SELECTED) != 0;
        RECT r = d->rcItem;
        bool primary = (d->CtlID == IDOK);
        COLORREF bg, bd, tx;
        if (primary) { bg = pressed ? RGB(29, 78, 216) : RGB(45, 104, 235); bd = bg; tx = RGB(255, 255, 255); }
        else { bg = pressed ? input_well_border() : input_well_color(); bd = input_well_border(); tx = g_themes_full[current_theme].normal_fg; }
        draw_round_rect(d->hDC, r.left, r.top, r.right - r.left, r.bottom - r.top, SC(10), bg, bd, true);
        HFONT of = (HFONT)SelectObject(d->hDC, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(d->hDC, tx); SetBkMode(d->hDC, TRANSPARENT);
        const char* lab = primary ? (st && st->already ? "我已确认（关闭）" : "我已阅读并确认") : "再看看";
        DrawTextA(d->hDC, lab, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(d->hDC, of);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) { if (st) st->result = IDOK; DestroyWindow(h); }
        else if (LOWORD(wp) == IDCANCEL) { if (st) st->result = IDCANCEL; DestroyWindow(h); }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { DestroyWindow(h); return 0; }
        return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: SetWindowLongPtrA(h, GWLP_USERDATA, 0); return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}

// 模态弹出本局板子确认；返回 IDOK 表示玩家点了确认
static int wolf_board_confirm_dialog(HWND owner, const string& board, bool already_ready) {
    static bool cls = false;
    if (!cls) {
        WNDCLASSA wc = {};
        wc.lpfnWndProc = WolfConfirmDlgProc; wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = NULL;
        wc.lpszClassName = "LcWolfConfirmV907";
        RegisterClassA(&wc); cls = true;
    }
    int W = SC(560), H = SC(600);
    int sx, sy;
    if (owner && IsWindow(owner)) {
        RECT orc; GetWindowRect(owner, &orc);
        sx = orc.left + ((orc.right - orc.left) - W) / 2;
        sy = orc.top + ((orc.bottom - orc.top) - H) / 2;
    } else { sx = (GetSystemMetrics(SM_CXSCREEN) - W) / 2; sy = (GetSystemMetrics(SM_CYSCREEN) - H) / 2; }
    if (sx < 0) sx = 0; if (sy < 0) sy = 0;
    WolfConfirmState* st = new WolfConfirmState();
    st->text = wolf_board_confirm_text(board);
    st->already = already_ready;
    st->result = IDCANCEL;
    HWND h = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, "LcWolfConfirmV907", "确认本局板子",
                             WS_POPUP | WS_CLIPCHILDREN, sx, sy, W, H, owner, NULL, GetModuleHandleA(NULL), st);
    if (!h) { delete st; return IDCANCEL; }
    HRGN rgn = CreateRoundRectRgn(0, 0, W + 1, H + 1, SC(16), SC(16));
    SetWindowRgn(h, rgn, TRUE);
    bool od = false;
    if (owner && IsWindowEnabled(owner) && GetWindowThreadProcessId(owner, NULL) == GetCurrentThreadId()) {
        EnableWindow(owner, FALSE); od = true;
    }
    ShowWindow(h, SW_SHOW); UpdateWindow(h);
    MSG msg;
    while (IsWindow(h)) {
        BOOL r = GetMessageA(&msg, NULL, 0, 0);
        if (r <= 0) break;
        TranslateMessage(&msg); DispatchMessageA(&msg);
    }
    int result = st->result;
    delete st;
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
            switch (e) {
                case 'n': result += '\n'; break;
                case 'r': result += '\r'; break;
                case 't': result += '\t'; break;
                case '"': result += '"'; break;
                case '\\': result += '\\'; break;
                case '/': result += '/'; break;
                case 'u': {  // 解码 \uXXXX（含代理对），否则 \u003E 会残留成 u003E
                    unsigned int cp = 0; bool ok = (p + 4 < json.size());
                    for (int k = 1; ok && k <= 4; k++) {
                        char h = json[p + k]; int v;
                        if (h >= '0' && h <= '9') v = h - '0';
                        else if (h >= 'a' && h <= 'f') v = h - 'a' + 10;
                        else if (h >= 'A' && h <= 'F') v = h - 'A' + 10;
                        else { ok = false; break; }
                        cp = (cp << 4) | (unsigned int)v;
                    }
                    if (ok) {
                        p += 4;
                        if (cp >= 0xD800 && cp <= 0xDBFF && p + 6 < json.size() && json[p + 1] == '\\' && json[p + 2] == 'u') {
                            unsigned int lo = 0; bool ok2 = true;
                            for (int k = 3; ok2 && k <= 6; k++) {
                                char h = json[p + k]; int v;
                                if (h >= '0' && h <= '9') v = h - '0';
                                else if (h >= 'a' && h <= 'f') v = h - 'a' + 10;
                                else if (h >= 'A' && h <= 'F') v = h - 'A' + 10;
                                else { ok2 = false; break; }
                                lo = (lo << 4) | (unsigned int)v;
                            }
                            if (ok2 && lo >= 0xDC00 && lo <= 0xDFFF) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); p += 6; }
                        }
                        if (cp < 0x80) result += (char)cp;
                        else if (cp < 0x800) { result += (char)(0xC0 | (cp >> 6)); result += (char)(0x80 | (cp & 0x3F)); }
                        else if (cp < 0x10000) { result += (char)(0xE0 | (cp >> 12)); result += (char)(0x80 | ((cp >> 6) & 0x3F)); result += (char)(0x80 | (cp & 0x3F)); }
                        else { result += (char)(0xF0 | (cp >> 18)); result += (char)(0x80 | ((cp >> 12) & 0x3F)); result += (char)(0x80 | ((cp >> 6) & 0x3F)); result += (char)(0x80 | (cp & 0x3F)); }
                    } else result += 'u';
                    break;
                }
                default: result += e;
            }
        } else if (c == '"') break; else result += c;
        p++;
    }
    return result;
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
struct UpdateDlResult { bool ok = false; string target, version, error; };
static bool g_update_dl_busy = false;

static void update_download_worker(string url, string ver) {
    UpdateDlResult* r = new UpdateDlResult;
    r->version = ver;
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
    if (!ok_binary || !success || total_size < 1024) {
        r->error = (!ok_binary) ? "下载到的更新包校验失败（不是有效的客户端程序），已中止更新。"
                                : "下载新版本失败，请检查网络或稍后再试。";
        DeleteFileA(new_exe.c_str());
    } else {
        char current_exe[MAX_PATH]; GetModuleFileNameA(NULL, current_exe, MAX_PATH);
        string cur_exe = current_exe;
        string cur_dir = cur_exe; size_t cps = cur_dir.find_last_of("\\/");
        if (cps != string::npos) cur_dir = cur_dir.substr(0, cps + 1); else cur_dir = "";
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
            r->error = "新版本文件写入失败：\n" + target_exe + "\n\n请手动到发布页下载。";
            DeleteFileA(new_exe.c_str());
        } else {
            remember_session(); g_last_online = true; save_config();
            r->ok = true; r->target = target_exe;
        }
    }
    g_update_dl_busy = false;
    PostMessageA(g_hwnd, WM_UPDATE_DONE, 0, (LPARAM)r);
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
// ============ v9.0.2 更新内容对话框：markdown 转干净纯文本，可滚动/复制 ============
// 行内清理：链接/图片整体保留，去掉 ** __ ~~ ` * _ 等标记符号（URL 内的下划线不会被误删）
static string md_inline_plain(const string& s) {
    string out; bool code = false;
    for (size_t i = 0; i < s.size(); ) {
        char c = s[i];
        if (!code && i + 1 < s.size() && c == '!' && s[i + 1] == '[') {
            size_t br = s.find("](", i + 2);
            if (br != string::npos) {
                size_t pe = s.find(')', br + 2);
                if (pe != string::npos) {
                    string alt = s.substr(i + 2, br - (i + 2));
                    out += "[图片"; if (!alt.empty()) { out += ":"; out += alt; } out += "]";
                    i = pe + 1; continue;
                }
            }
        }
        if (!code && c == '[') {
            size_t br = s.find("](", i + 1);
            if (br != string::npos) {
                size_t pe = s.find(')', br + 2);
                if (pe != string::npos) {
                    string txt = s.substr(i + 1, br - (i + 1));
                    string url = s.substr(br + 2, pe - (br + 2));
                    out += txt; out += "（"; out += url; out += "）";
                    i = pe + 1; continue;
                }
            }
        }
        if (c == '`') { code = !code; i++; continue; }
        if (!code && i + 1 < s.size() && c == '*' && s[i + 1] == '*') { i += 2; continue; }
        if (!code && i + 1 < s.size() && c == '_' && s[i + 1] == '_') { i += 2; continue; }
        if (!code && i + 1 < s.size() && c == '~' && s[i + 1] == '~') { i += 2; continue; }
        if (!code && (c == '*' || c == '_')) { i++; continue; }
        if (!code && c == '\\' && i + 1 < s.size()) { out += s[i + 1]; i += 2; continue; }
        out += c; i++;
    }
    return out;
}
// 把 release 的 markdown 更新说明转成易读纯文本：去 # 标题、** 粗体、反引号、[]() 符号，列表转 •
static string markdown_to_plain_text(const string& md) {
    string s = md;
    for (size_t i = 0; i + 1 < s.size(); ) {  // 字面 \n 兜底
        if (s[i] == '\\' && s[i + 1] == 'n') { s.replace(i, 2, "\n"); continue; }
        ++i;
    }
    for (size_t i = 0; i < s.size(); ) {  // <br> 转换行
        if (s[i] == '<' && i + 2 < s.size() && (s[i + 1] == 'b' || s[i + 1] == 'B') && (s[i + 2] == 'r' || s[i + 2] == 'R')) {
            size_t gt = s.find('>', i);
            if (gt != string::npos) { s.replace(i, gt - i + 1, "\n"); continue; }
        }
        ++i;
    }
    for (size_t i = 0; i < s.size(); ++i) {  // 统一换行
        if (s[i] == '\r') { s[i] = '\n'; if (i + 1 < s.size() && s[i + 1] == '\n') s.erase(i + 1, 1); }
    }
    string out; bool in_code = false;
    size_t start = 0;
    while (start <= s.size()) {
        size_t nl = s.find('\n', start);
        string line = (nl == string::npos) ? s.substr(start) : s.substr(start, nl - start);
        start = (nl == string::npos) ? s.size() + 1 : nl + 1;
        size_t a = 0; while (a < line.size() && (line[a] == ' ' || line[a] == '\t')) a++;
        if (line.compare(a, 3, "```") == 0) { in_code = !in_code; continue; }  // 围栏代码块标记行跳过
        if (in_code) { out += line; out += "\n"; continue; }
        string cleaned;  // 去掉其余 HTML 标签
        for (size_t i = 0; i < line.size(); ) {
            if (line[i] == '<') { size_t gt = line.find('>', i); if (gt == string::npos) break; i = gt + 1; continue; }
            cleaned += line[i++];
        }
        line = cleaned;
        size_t b = 0; while (b < line.size() && (line[b] == ' ' || line[b] == '\t')) b++;
        string body = line.substr(b);
        int h = 0; while (h < (int)body.size() && body[h] == '#') h++;  // 标题去 #
        if (h > 0 && h <= 6 && (h == (int)body.size() || body[h] == ' ')) {
            body = body.substr(h); size_t q = 0; while (q < body.size() && (body[q] == ' ' || body[q] == '\t')) q++; body = body.substr(q);
                if (h == 1) continue;
                out += "\n"; body = "■ " + body;
        }
        if (!body.empty() && body[0] == '>') {  // 引用去 >
            body.erase(body.begin()); size_t q = 0; while (q < body.size() && (body[q] == ' ' || body[q] == '\t')) q++; body = body.substr(q);
        }
        bool hr = body.size() >= 3;  // 分隔线
        if (hr) {
            char fc = body[0];
            if (fc == '-' || fc == '*' || fc == '_') {
                for (size_t k = 1; k < body.size(); ++k) if (body[k] != fc && body[k] != ' ' && body[k] != '\t') { hr = false; break; }
                if (hr) { out += "----------------------------------------\n"; continue; }
            }
        }
        if (body.size() >= 2 && (body[0] == '-' || body[0] == '*' || body[0] == '+') && body[1] == ' ')
            body = "• " + body.substr(2);  // 无序列表转 •
        body = md_inline_plain(body);
        while (!body.empty() && (body.back() == ' ' || body.back() == '\t' || body.back() == '\r')) body.pop_back();
        out += body; out += "\n";
    }
    string res; int blank = 0;  // 压缩连续空行
    for (size_t i = 0; i < out.size(); ++i) {
        if (out[i] == '\n') { blank++; if (blank <= 2) res += '\n'; }
        else { blank = 0; res += out[i]; }
    }
    size_t fs = res.find_first_not_of("\r\n");
    if (fs == string::npos) return "";
    size_t fe = res.find_last_not_of("\r\n");
    return res.substr(fs, fe - fs + 1);
}
// ============ v9.0.3 更新说明：Markdown -> RTF，交给 RichEdit 原生渲染（标题/粗体/列表/引用/代码/链接） ============
// 输入为 GBK 字节串（changelog 已由 utf8_to_gbk 转换）；RTF 内非 ASCII 一律 \'xx 转义，按 ansicpg936 还原，避免 GBK 尾字节撞上 RTF 特殊字符。
static void lc_rtf_append_gbk(string& out, const string& s) {
    for (size_t i = 0; i < s.size(); ) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 0x80 && i + 1 < s.size()) {  // GBK 双字节字符：两个字节都转 \'xx
            char b1[8], b2[8];
            sprintf(b1, "\\'%02x", c); sprintf(b2, "\\'%02x", (unsigned char)s[i + 1]);
            out += b1; out += b2; i += 2;
        } else if (c == '\\' || c == '{' || c == '}') { out += '\\'; out += (char)c; ++i; }
        else if (c < 0x20 || c == 0x7f) { char b[8]; sprintf(b, "\\'%02x", c); out += b; ++i; }
        else { out += (char)c; ++i; }
    }
}
// 行内语法：**粗体** __粗体__ *斜体* _斜体_ ~~删除线~~ `代码` [文字](链接) ![alt](图)
static void lc_rtf_inline(string& out, const string& s, int cf0, int cfLink, int cfCode) {
    size_t i = 0; bool code = false;
    while (i < s.size()) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 0x80 && i + 1 < s.size()) { lc_rtf_append_gbk(out, s.substr(i, 2)); i += 2; continue; }
        if (code) {
            if (c == '`') { code = false; out += "\\f0\\fs20\\cf"; out += to_string(cf0); out += ' '; i++; continue; }
            lc_rtf_append_gbk(out, string(1, (char)c)); i++; continue;
        }
        if (c == '!' && i + 1 < s.size() && s[i + 1] == '[') {  // 图片占位
            size_t br = s.find("](", i + 2);
            if (br != string::npos) { size_t pe = s.find(')', br + 2); if (pe != string::npos) {
                string alt = s.substr(i + 2, br - (i + 2));
                out += "\\cf"; out += to_string(cfCode); out += " [图片:"; lc_rtf_append_gbk(out, alt);
                out += "]\\cf"; out += to_string(cf0); out += ' '; i = pe + 1; continue;
            }}
        }
        if (c == '[') {  // 链接：文字蓝色下划线，URL 本体也输出以便自动识别点击
            size_t br = s.find("](", i + 1);
            if (br != string::npos) { size_t pe = s.find(')', br + 2); if (pe != string::npos) {
                string txt = s.substr(i + 1, br - (i + 1));
                string url = s.substr(br + 2, pe - (br + 2));
                out += "\\cf"; out += to_string(cfLink); out += "\\ul "; lc_rtf_append_gbk(out, txt);
                out += "\\ul0\\cf"; out += to_string(cf0); out += ' ';
                out += "\\cf"; out += to_string(cfLink); out += "\\ul "; lc_rtf_append_gbk(out, url);
                out += "\\ul0\\cf"; out += to_string(cf0); out += ' ';
                i = pe + 1; continue;
            }}
        }
        if (c == '`') { code = true; out += "\\f1\\fs18\\cf"; out += to_string(cfCode); out += ' '; i++; continue; }
        if (i + 1 < s.size() && ((c == '*' && s[i + 1] == '*') || (c == '_' && s[i + 1] == '_'))) {
            string mark = s.substr(i, 2); size_t e = s.find(mark, i + 2);
            if (e != string::npos) { string inner = s.substr(i + 2, e - (i + 2)); out += "\\b "; lc_rtf_inline(out, inner, cf0, cfLink, cfCode); out += "\\b0 "; i = e + 2; continue; }
        }
        if (i + 1 < s.size() && c == '~' && s[i + 1] == '~') {
            size_t e = s.find("~~", i + 2);
            if (e != string::npos) { string inner = s.substr(i + 2, e - (i + 2)); out += "\\strike "; lc_rtf_inline(out, inner, cf0, cfLink, cfCode); out += "\\strike0 "; i = e + 2; continue; }
        }
        if (c == '*' || c == '_') {
            size_t e = s.find(c, i + 1);
            if (e != string::npos && e > i + 1) { string inner = s.substr(i + 1, e - (i + 1)); out += "\\i "; lc_rtf_inline(out, inner, cf0, cfLink, cfCode); out += "\\i0 "; i = e + 1; continue; }
        }
        if (c == '\\' && i + 1 < s.size()) { lc_rtf_append_gbk(out, s.substr(i + 1, 1)); i += 2; continue; }
        lc_rtf_append_gbk(out, string(1, (char)c)); i++;
    }
    if (code) { out += "\\f0\\fs20\\cf"; out += to_string(cf0); out += ' '; }
}
static string markdown_to_rtf(const string& md, COLORREF fg, COLORREF accent, COLORREF muted, COLORREF codebg, COLORREF link) {
    string s = md;
    for (size_t i = 0; i + 1 < s.size(); ) { if (s[i] == '\\' && s[i + 1] == 'n') { s.replace(i, 2, "\n"); continue; } ++i; }
    for (size_t i = 0; i < s.size(); ) { if (s[i] == '<' && i + 2 < s.size() && (s[i + 1] == 'b' || s[i + 1] == 'B') && (s[i + 2] == 'r' || s[i + 2] == 'R')) { size_t gt = s.find('>', i); if (gt != string::npos) { s.replace(i, gt - i + 1, "\n"); continue; } } ++i; }
    for (size_t i = 0; i < s.size(); ++i) { if (s[i] == '\r') { s[i] = '\n'; if (i + 1 < s.size() && s[i + 1] == '\n') s.erase(i + 1, 1); } }
    auto rgb = [](COLORREF c) { char b[32]; sprintf(b, "\\red%d\\green%d\\blue%d", GetRValue(c), GetGValue(c), GetBValue(c)); return string(b); };
    string rtf;
    rtf += "{\\rtf1\\ansi\\ansicpg936\\deff0\n";
    rtf += "{\\fonttbl{\\f0\\fnil\\fcharset134 Microsoft YaHei;}{\\f1\\fnil\\fcharset134 Consolas;}}\n";
    rtf += "{\\colortbl ;";
    rtf += rgb(fg); rtf += ";";      // cf1 正文
    rtf += rgb(accent); rtf += ";";   // cf2 标题
    rtf += rgb(muted); rtf += ";";    // cf3 引用/次要
    rtf += rgb(codebg); rtf += ";";   // cf4 代码块底纹
    rtf += rgb(link); rtf += ";";     // cf5 链接
    rtf += rgb(fg); rtf += ";";       // cf6 代码文字
    rtf += "}\n";
    rtf += "\\viewkind4\\uc1\\pard\\sa40\\sl280\\f0\\fs20\\cf1\n";
    bool in_code = false;
    size_t start = 0;
    while (start <= s.size()) {
        size_t nl = s.find('\n', start);
        string line = (nl == string::npos) ? s.substr(start) : s.substr(start, nl - start);
        start = (nl == string::npos) ? s.size() + 1 : nl + 1;
        size_t a = 0; while (a < line.size() && (line[a] == ' ' || line[a] == '\t')) ++a;
        string body = line.substr(a);
        if (body.compare(0, 3, "```") == 0) { in_code = !in_code; rtf += "\\pard\\par\n"; continue; }
        if (in_code) {
            rtf += "\\pard\\li120\\ri120\\sb40\\sa40\\cb4\\f1\\fs18\\cf6 ";
            lc_rtf_append_gbk(rtf, line); rtf += "\\par\n"; continue;
        }
        string cleaned;  // 去掉其余 HTML 标签
        for (size_t i = 0; i < line.size(); ) { if (line[i] == '<') { size_t gt = line.find('>', i); if (gt == string::npos) break; i = gt + 1; continue; } cleaned += line[i++]; }
        line = cleaned;
        size_t b = 0; while (b < line.size() && (line[b] == ' ' || line[b] == '\t')) ++b;
        body = line.substr(b);
        int h = 0; while (h < (int)body.size() && body[h] == '#') ++h;  // 标题
        if (h > 0 && h <= 6 && (h == (int)body.size() || body[h] == ' ')) {
            body = body.substr(h); size_t q = 0; while (q < body.size() && (body[q] == ' ' || body[q] == '\t')) ++q; body = body.substr(q);
            if (h == 1) { rtf += "\\pard\\par\n"; continue; }  // 弹窗标题已显示版本，跳过正文一级标题
            int fs = (h == 2) ? 26 : (h == 3 ? 23 : 21);
            rtf += "\\pard\\sb140\\sa70\\f0\\fs"; rtf += to_string(fs); rtf += "\\b\\cf2 ";
            lc_rtf_inline(rtf, body, 1, 5, 6); rtf += "\\b0\\par\n"; continue;
        }
        if (!body.empty() && body[0] == '>') {  // 引用
            body.erase(body.begin()); size_t q = 0; while (q < body.size() && (body[q] == ' ' || body[q] == '\t')) ++q; body = body.substr(q);
            rtf += "\\pard\\li220\\sl280\\cf3 "; lc_rtf_inline(rtf, body, 1, 5, 6); rtf += "\\par\n"; continue;
        }
        char fc = body.empty() ? 0 : body[0];
        bool hr = (body.size() >= 3) && (fc == '-' || fc == '*' || fc == '_');  // 分隔线仅以 - * _ 开头才判定
        if (hr) { for (size_t k = 1; k < body.size(); ++k) if (body[k] != fc && body[k] != ' ' && body[k] != '\t') { hr = false; break; } }
        if (hr) { rtf += "\\pard\\brdrb\\brdrs\\brdrw10\\brdrcolor3\\brsp80\\par\n"; continue; }
        if (body.size() >= 2 && (body[0] == '-' || body[0] == '*' || body[0] == '+') && body[1] == ' ') {  // 无序列表
            body = body.substr(2);
            rtf += "\\pard\\li380\\fi-180\\sl280\\cf1\\bullet "; lc_rtf_inline(rtf, body, 1, 5, 6); rtf += "\\par\n"; continue;
        }
        bool ol = false; size_t dot = string::npos;  // 有序列表
        if (!body.empty() && body[0] >= '0' && body[0] <= '9') {
            for (size_t k = 0; k < body.size() && k < 4; ++k) {
                if (body[k] >= '0' && body[k] <= '9') continue;
                if (body[k] == '.' && k + 1 < body.size() && body[k + 1] == ' ') { ol = true; dot = k; }
                break;
            }
        }
        if (ol) {
            string num = body.substr(0, dot + 1); string rest = body.substr(dot + 1);
            size_t q = 0; while (q < rest.size() && (rest[q] == ' ' || rest[q] == '\t')) ++q; rest = rest.substr(q);
            rtf += "\\pard\\li380\\fi-180\\sl280\\cf1 "; lc_rtf_append_gbk(rtf, num); rtf += ' ';
            lc_rtf_inline(rtf, rest, 1, 5, 6); rtf += "\\par\n"; continue;
        }
        if (body.empty()) { rtf += "\\pard\\sa20\\par\n"; continue; }
        rtf += "\\pard\\sl280\\sa60\\cf1 "; lc_rtf_inline(rtf, body, 1, 5, 6); rtf += "\\par\n";
    }
    rtf += "}";
    return rtf;
}
struct LcRtfStreamCtx { const char* data; size_t len; size_t pos; };
static DWORD CALLBACK lc_rtf_stream_cb(DWORD_PTR cookie, LPBYTE buf, LONG cb, LONG* pcb) {
    LcRtfStreamCtx* c = (LcRtfStreamCtx*)cookie;
    if (!c || !buf || cb <= 0) { if (pcb) *pcb = 0; return 0; }
    size_t n = c->len - c->pos; if ((LONG)n > cb) n = cb;
    if (n > 0) memcpy(buf, c->data + c->pos, n);
    c->pos += n; if (pcb) *pcb = (LONG)n;
    return 0;
}
struct UpdateDlgState { UpdateInfo* info; int result; int* out; HWND edit; };
#define UPD_W 600
#define UPD_H 560
static LRESULT CALLBACK UpdateDlgProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    UpdateDlgState* st = (UpdateDlgState*)GetWindowLongPtrA(h, GWLP_USERDATA);
    switch (m) {
    case WM_CREATE: {
        CREATESTRUCTA* cs = (CREATESTRUCTA*)lp;
        st = (UpdateDlgState*)cs->lpCreateParams;
        SetWindowLongPtrA(h, GWLP_USERDATA, (LONG_PTR)st);
        int W = SC(UPD_W), H = SC(UPD_H);
        static bool s_rt_loaded = false;
        if (!s_rt_loaded) { LoadLibraryA("riched20.dll"); s_rt_loaded = true; }
        st->edit = CreateWindowExA(0, RICHEDIT_CLASSA, "", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | ES_NOHIDESEL,
            SC(24), SC(68), SC(552), SC(368), h, (HMENU)3500, NULL, NULL);
        ThemeFull& th0 = g_themes_full[current_theme];
        if (st->edit) {
            SendMessageA(st->edit, EM_SETBKGNDCOLOR, 0, (LPARAM)th0.edit_bg);
            SendMessageA(st->edit, EM_SETEVENTMASK, 0, (LPARAM)ENM_LINK);
            SendMessageA(st->edit, EM_AUTOURLDETECT, TRUE, 0);
            int lum = (GetRValue(th0.edit_bg) * 299 + GetGValue(th0.edit_bg) * 587 + GetBValue(th0.edit_bg) * 114) / 1000;
            COLORREF accent = lum < 128 ? RGB(96, 165, 250) : RGB(29, 78, 216);
            COLORREF muted  = lum < 128 ? RGB(150, 158, 170) : RGB(104, 112, 124);
            COLORREF codebg = lum < 128 ? RGB(30, 33, 43)   : RGB(237, 240, 245);
            COLORREF link   = lum < 128 ? RGB(110, 178, 255) : RGB(25, 80, 200);
            string md = st->info->changelog;
            if (md.empty()) md = "（本次更新未提供详细说明）";
            string rtf = markdown_to_rtf(md, th0.normal_fg, accent, muted, codebg, link);
            LcRtfStreamCtx ctx; ctx.data = rtf.c_str(); ctx.len = rtf.size(); ctx.pos = 0;
            EDITSTREAM es; memset(&es, 0, sizeof(es));
            es.dwCookie = (DWORD_PTR)&ctx; es.pfnCallback = lc_rtf_stream_cb;
            SendMessageA(st->edit, EM_STREAMIN, SF_RTF, (LPARAM)&es);
            SendMessageA(st->edit, EM_AUTOURLDETECT, TRUE, 0);
            SendMessageA(st->edit, EM_SETSEL, 0, 0);
            SendMessageA(st->edit, WM_VSCROLL, SB_TOP, 0);
        } else {  // 极端情况下 RichEdit 不可用，回退纯文本 EDIT
            st->edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | ES_NOHIDESEL,
                SC(24), SC(68), SC(552), SC(368), h, (HMENU)3500, NULL, NULL);
            SendMessageA(st->edit, WM_SETFONT, (WPARAM)(g_small_font ? g_small_font : g_font), TRUE);
            string body = markdown_to_plain_text(st->info->changelog);
            if (body.empty()) body = "（本次更新未提供详细说明）";
            SetWindowTextA(st->edit, body.c_str());
        }
        char cur_exe[MAX_PATH]; GetModuleFileNameA(NULL, cur_exe, MAX_PATH);
        string cur_dir = cur_exe; size_t cps = cur_dir.find_last_of("\\/");
        if (cps != string::npos) cur_dir = cur_dir.substr(0, cps + 1); else cur_dir = "";
        string note = "将下载到：" + cur_dir + "client_v" + st->info->version + ".exe\n下载并校验通过后可一键启动新版本（昵称 / 服务器已记住）。";
        CreateWindowExA(0, "STATIC", note.c_str(), WS_CHILD | WS_VISIBLE | SS_LEFT,
            SC(24), SC(442), SC(552), SC(42), h, (HMENU)3501, NULL, NULL);
        int btnW = SC(132), btnH = SC(40), gap = SC(12), right = SC(24), btnY = H - SC(18) - btnH;
        int okX = W - right - btnW;
        CreateWindowExA(0, "BUTTON", "立即下载", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, okX, btnY, btnW, btnH, h, (HMENU)IDOK, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "稍后再说", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, okX - gap - btnW, btnY, btnW, btnH, h, (HMENU)IDCANCEL, NULL, NULL);
        create_dlg_close_btn(h, W, 3503);
        apply_dlg_rgn(h, W, H);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        if (!st) return 0;
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc); int W = rc.right, H = rc.bottom;
        ThemeFull& th = g_themes_full[current_theme];
        draw_round_rect(hdc, 0, 0, W, H, SC(16), th.panel_bg, th.titlebar, true);
        string title = "发现新版本 v" + st->info->version;
        draw_dlg_titlebar(hdc, W, title.c_str());
        draw_round_rect(hdc, SC(22), SC(64), SC(556), SC(376), SC(12), th.edit_bg, th.status_bg, true);
        EndPaint(h, &ps); return 0;
    }
    case WM_NOTIFY: {  // RichEdit 链接点击：取 URL 并用默认浏览器打开
        NMHDR* nm = (NMHDR*)lp;
        if (nm && nm->idFrom == 3500 && nm->code == EN_LINK && st && st->edit) {
            ENLINK* el = (ENLINK*)lp;
            if (el && el->chrg.cpMax > el->chrg.cpMin) {
                char urlbuf[2048]; memset(urlbuf, 0, sizeof(urlbuf));
                TEXTRANGEA tr; memset(&tr, 0, sizeof(tr));
                tr.chrg = el->chrg; tr.lpstrText = urlbuf;
                SendMessageA(st->edit, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
                string url = urlbuf;
                while (!url.empty() && (url.back() == '.' || url.back() == ',' || url.back() == ')' || url.back() == ' ' || url.back() == '\r' || url.back() == '\n')) url.pop_back();
                if (!url.empty() && (url.compare(0, 4, "http") == 0 || url.compare(0, 4, "www.") == 0))
                    ShellExecuteA(h, "open", url.c_str(), NULL, NULL, SW_SHOWNORMAL);
            }
            return 0;
        }
        return DefWindowProcA(h, m, wp, lp);
    }
    case WM_CTLCOLOREDIT: { HDC dc = (HDC)wp; ThemeFull& th = g_themes_full[current_theme]; SetTextColor(dc, th.normal_fg); SetBkColor(dc, th.edit_bg); return (LRESULT)g_edit_bg; }
    case WM_CTLCOLORSTATIC: { HDC dc = (HDC)wp; ThemeFull& th = g_themes_full[current_theme]; SetTextColor(dc, th.normal_fg); SetBkColor(dc, th.panel_bg); return (LRESULT)g_panel_bg; }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp; if (!d) return 0;
        RECT r = d->rcItem; int bw = r.right - r.left, bh = r.bottom - r.top;
        if (bw <= 0 || bh <= 0) return 0;
        if (d->CtlID == 3503) {
            bool p2 = (d->itemState & ODS_SELECTED) != 0;
            HBRUSH hb = CreateSolidBrush(RGB(45, 104, 235)); FillRect(d->hDC, &r, hb); DeleteObject(hb);
            draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(8), p2 ? RGB(29, 78, 216) : RGB(74, 128, 246), CLR_INVALID, true);
            HFONT of = (HFONT)SelectObject(d->hDC, g_title_font ? g_title_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
            SetTextColor(d->hDC, RGB(255, 255, 255)); SetBkMode(d->hDC, TRANSPARENT);
            DrawTextA(d->hDC, "×", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(d->hDC, of); return 0;
        }
        bool primary = (d->CtlID == IDOK);
        bool pressed = (d->itemState & ODS_SELECTED) != 0;
        COLORREF bg, bd, tx;
        if (primary) { bg = pressed ? RGB(29, 78, 216) : RGB(45, 104, 235); bd = bg; tx = RGB(255, 255, 255); }
        else { bg = pressed ? input_well_border() : input_well_color(); bd = input_well_border(); tx = g_themes_full[current_theme].normal_fg; }
        draw_round_rect(d->hDC, r.left, r.top, bw, bh, SC(10), bg, bd, true);
        HFONT of = (HFONT)SelectObject(d->hDC, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(d->hDC, tx); SetBkMode(d->hDC, TRANSPARENT);
        const char* lab = primary ? "立即下载" : "稍后再说";
        DrawTextA(d->hDC, lab, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(d->hDC, of); return 0;
    }
    case WM_LBUTTONDOWN: { POINT pt = { LOWORD(lp), HIWORD(lp) }; if (pt.y < SC(52)) { ReleaseCapture(); SendMessageA(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); } return 0; }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDOK) { if (st) st->result = IDYES; DestroyWindow(h); }
        else if (id == IDCANCEL || id == 3503) { if (st) st->result = IDNO; DestroyWindow(h); }
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_RETURN) { PostMessageA(h, WM_COMMAND, IDOK, 0); return 0; }
        if (wp == VK_ESCAPE) { PostMessageA(h, WM_COMMAND, IDCANCEL, 0); return 0; }
        return 0;
    case WM_CLOSE: if (st) st->result = IDNO; DestroyWindow(h); return 0;
    case WM_DESTROY:
        if (st) { if (st->out) *st->out = st->result; delete st; }
        SetWindowLongPtrA(h, GWLP_USERDATA, 0); return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}
static int open_update_dialog(HWND owner, UpdateInfo* info) {
    static bool reg = false;
    if (!reg) {
        WNDCLASSA wc = {};
        wc.lpfnWndProc = UpdateDlgProc; wc.hInstance = GetModuleHandleA(NULL); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = NULL; wc.lpszClassName = "LcUpdateDlgV902"; RegisterClassA(&wc); reg = true;
    }
    int W = SC(UPD_W), H = SC(UPD_H);
    int sx, sy;
    if (owner && IsWindow(owner)) { RECT orc; GetWindowRect(owner, &orc); sx = orc.left + ((orc.right - orc.left) - W) / 2; sy = orc.top + ((orc.bottom - orc.top) - H) / 2; }
    else { sx = (GetSystemMetrics(SM_CXSCREEN) - W) / 2; sy = (GetSystemMetrics(SM_CYSCREEN) - H) / 2; }
    if (sx < 0) sx = 0; if (sy < 0) sy = 0;
    int result = IDNO;
    UpdateDlgState* st = new UpdateDlgState(); st->info = info; st->result = IDNO; st->out = &result; st->edit = NULL;
    HWND h = CreateWindowExA(WS_EX_TOOLWINDOW, "LcUpdateDlgV902", "自动更新", WS_POPUP | WS_CLIPCHILDREN, sx, sy, W, H, owner, NULL, GetModuleHandleA(NULL), st);
    if (!h) { delete st; return result; }
    bool owner_disabled = false;
    if (owner && IsWindow(owner) && IsWindowEnabled(owner) && GetWindowThreadProcessId(owner, NULL) == GetCurrentThreadId()) { EnableWindow(owner, FALSE); owner_disabled = true; }
    ShowWindow(h, SW_SHOW); UpdateWindow(h);
    MSG msg; while (IsWindow(h)) { BOOL r = GetMessageA(&msg, NULL, 0, 0); if (r <= 0) break; TranslateMessage(&msg); DispatchMessageA(&msg); }
    if (owner_disabled && owner && IsWindow(owner)) { EnableWindow(owner, TRUE); SetForegroundWindow(owner); }
    return result;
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
void show_connect_wizard(HWND owner);   // v9.0.6 首次启动连接向导（定义在 WinMain 前）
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
// ============ v9.0.2 M1 语音气泡内联播放 ============
struct MfKernel;  // 音频内核定义在后面，此处仅用指针
struct VoiceInlineState {
    string msg_id, path, key;
    MfKernel* ker;
    int state;          // 0 空闲/已停, 1 播放中, 2 暂停
    long long pos_ms, dur_ms;
    float rate;
    bool dragging;
    int down_action;    // 0 无, 1 播放钮待抬起, 2 拖进度, 3 倍速(按下即处理)
    int drag_idx;
    VoiceInlineState() : ker(NULL), state(0), pos_ms(0), dur_ms(0), rate(1.0f), dragging(false), down_action(0), drag_idx(-1) {}
};
static VoiceInlineState g_vi;
// 语音消息唯一键：接收语音 msg_id 为空但必有 media_file，自己发的两者都有；优先 media_file
static string voice_key_of(const GroupMessage& m) { return !m.media_file.empty() ? m.media_file : m.msg_id; }
#define VI_TIMER 4001
#define VI_BTN 28
// 内联条内部几何（相对内容区 x,y,w,h），绘制与命中共用
static void voice_inline_layout(int x, int y, int w, int h, RECT& btn, RECT& bar, RECT& rate, int& bar_x, int& bar_w, int& bar_y) {
    int bs = VI_BTN;
    int by = y + (h - bs) / 2;
    btn = { x + 2, by, x + 2 + bs, by + bs };
    int rate_w = 34, time_w = 32;
    int right = x + w;
    int ry = y + (h - 22) / 2;
    rate = { right - rate_w - 2, ry, right - 2, ry + 22 };
    int time_x = rate.left - time_w - 4;
    bar_x = btn.right + 8;
    bar_w = time_x - 6 - bar_x;
    if (bar_w < 24) bar_w = 24;
    bar_y = y + h / 2 - 2;
    bar = { bar_x, bar_y, bar_x + bar_w, bar_y + 4 };
}
// 计算某条语音消息气泡内容区（客户区坐标），与 draw_one_group_msg 几何保持一致
static void voice_inline_content_rect(const GroupMessage& m, int client_w, RECT& cr) {
    int fs = current_font_size - 4;
    int avatar_x = m.is_self ? (client_w - GRP_AVATAR_SIZE - 10) : 10;
    int bubble_w = 220 + min(voice_secs_of(m), 60) * 3;
    if (bubble_w > 300) bubble_w = 300; if (bubble_w < 220) bubble_w = 220;
    int bubble_x = m.is_self ? (avatar_x - 8 - bubble_w) : (GRP_AVATAR_SIZE + 18);
    if (m.is_self && bubble_x < GRP_AVATAR_SIZE + 20) bubble_x = GRP_AVATAR_SIZE + 20;
    int top = m.y - g_group_scroll_y;
    int header_h = fs + 6;
    int cy = top + header_h + 2;
    cr = { bubble_x + GRP_PADDING, cy, bubble_x + bubble_w - GRP_PADDING, cy + 38 };
}
// 命中：返回 1=播放/暂停钮, 2=进度条, 3=倍速, 0=未命中
static int voice_inline_hit(const GroupMessage& m, int client_w, int cx, int cy) {
    RECT cr; voice_inline_content_rect(m, client_w, cr);
    if (cx < cr.left || cx > cr.right || cy < cr.top || cy > cr.bottom) return 0;
    RECT btn, bar, rate; int bx, bw, by;
    voice_inline_layout(cr.left, cr.top, cr.right - cr.left, cr.bottom - cr.top, btn, bar, rate, bx, bw, by);
    if (cx >= btn.left && cx <= btn.right && cy >= btn.top && cy <= btn.bottom) return 1;
    if (cx >= bar.left - 4 && cx <= bar.right + 4 && cy >= bar.top - 6 && cy <= bar.bottom + 6) return 2;
    if (cx >= rate.left && cx <= rate.right && cy >= rate.top && cy <= rate.bottom) return 3;
    return 0;
}
static void draw_voice_bubble_content(HDC hdc, const GroupMessage& m, int x, int y, int w, int h, bool is_self) {
    int secs = voice_secs_of(m);
    string vk = voice_key_of(m);
    bool active = (!vk.empty() && g_vi.key == vk);
    int st = active ? g_vi.state : 0;
    COLORREF sub = is_self ? RGB(222, 236, 250) : RGB(120, 130, 145);
    COLORREF track = is_self ? RGB(214, 234, 250) : RGB(205, 212, 222);
    COLORREF fill = is_self ? RGB(255, 255, 255) : RGB(60, 150, 240);
    RECT btn, bar, rate; int bar_x, bar_w, bar_y;
    voice_inline_layout(x, y, w, h, btn, bar, rate, bar_x, bar_w, bar_y);
    // 播放/暂停圆钮
    COLORREF btn_bg = is_self ? RGB(255, 255, 255) : RGB(60, 150, 240);
    COLORREF btn_fg = is_self ? RGB(0, 110, 210) : RGB(255, 255, 255);
    HBRUSH bb = CreateSolidBrush(btn_bg); HPEN np = (HPEN)GetStockObject(NULL_PEN);
    HBRUSH ob = (HBRUSH)SelectObject(hdc, bb); HPEN op = (HPEN)SelectObject(hdc, np);
    Ellipse(hdc, btn.left, btn.top, btn.right, btn.bottom);
    SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(bb);
    HBRUSH ib = CreateSolidBrush(btn_fg); HPEN ip = CreatePen(PS_SOLID, 1, btn_fg);
    HBRUSH oib = (HBRUSH)SelectObject(hdc, ib); HPEN oip = (HPEN)SelectObject(hdc, ip);
    int cx = (btn.left + btn.right) / 2, cy = (btn.top + btn.bottom) / 2;
    if (st == 1) {
        RECT r1 = { cx - 4, cy - 6, cx - 1, cy + 6 }; FillRect(hdc, &r1, ib);
        RECT r2 = { cx + 1, cy - 6, cx + 4, cy + 6 }; FillRect(hdc, &r2, ib);
    } else {
        POINT tri[3] = { { cx - 4, cy - 6 }, { cx - 4, cy + 6 }, { cx + 6, cy } }; Polygon(hdc, tri, 3);
    }
    SelectObject(hdc, oib); SelectObject(hdc, oip); DeleteObject(ib); DeleteObject(ip);
    // 进度条
    int ratio = 0;
    if (active && g_vi.dur_ms > 0) ratio = (int)(g_vi.pos_ms * 100 / g_vi.dur_ms);
    if (ratio < 0) ratio = 0; if (ratio > 100) ratio = 100;
    draw_round_rect(hdc, bar.left, bar.top, bar_w, 4, 2, track, CLR_INVALID, true);
    int fw = bar_w * ratio / 100;
    if (fw > 2) draw_round_rect(hdc, bar.left, bar.top, fw, 4, 2, fill, CLR_INVALID, true);
    // 时长（播放中显示当前进度，空闲显示消息总时长）
    long long show_ms = (active && g_vi.dur_ms > 0) ? g_vi.pos_ms : (long long)secs * 1000;
    int show_s = (int)(show_ms / 1000);
    char tb[16]; snprintf(tb, sizeof(tb), "%d:%02d", show_s / 60, show_s % 60);
    HFONT hf = CreateFontA(current_font_size - 5, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT of = (HFONT)SelectObject(hdc, hf); SetTextColor(hdc, sub); SetBkMode(hdc, TRANSPARENT);
    RECT tr = { rate.left - 38, y, rate.left - 4, y + h }; DrawTextA(hdc, tb, -1, &tr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    // 倍速按钮
    char rb[12];
    if (!active || g_vi.rate < 1.1f) snprintf(rb, sizeof(rb), "1.0x");
    else if (g_vi.rate < 1.4f) snprintf(rb, sizeof(rb), "1.25x");
    else if (g_vi.rate < 1.8f) snprintf(rb, sizeof(rb), "1.5x");
    else snprintf(rb, sizeof(rb), "2.0x");
    draw_round_rect(hdc, rate.left, rate.top, rate.right - rate.left, rate.bottom - rate.top, 6, is_self ? RGB(235, 245, 255) : RGB(235, 238, 244), CLR_INVALID, true);
    SetTextColor(hdc, is_self ? RGB(0, 90, 180) : RGB(80, 90, 105));
    DrawTextA(hdc, rb, -1, &rate, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, of); DeleteObject(hf);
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
    if (m.watch_state >= 0) { m.height = 132; m.height_cached = true; return; }   // v9.0.3 一起看卡片
    if (m.up_pct >= 0) {
        m.bubble_w = 300;
        int up_text_h = calc_md_height(m.segments, 300 - 2 * GRP_PADDING);
        m.height = 22 + up_text_h + 2 * GRP_PADDING + 24;
        m.height_cached = true;
        return;
    }
    if (msg_is_video(m)) {
        int cw = 0, ch = 0; video_card_size(g_group_view_width, cw, ch);
        int fs = current_font_size - 4;
        m.height = (fs + 6) + ch + 2 * GRP_PADDING + 4;
        if (m.height < GRP_AVATAR_SIZE + 2 * GRP_PADDING) m.height = GRP_AVATAR_SIZE + 2 * GRP_PADDING;
        m.height_cached = true;
        return;
    }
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
static COLORREF avatar_color(const string& name) {
    unsigned int hash = 0; for (char c : name) hash = hash * 31 + (unsigned char)c;
    BYTE r = 80 + ((hash >> 16) & 0x7F), gr = 80 + ((hash >> 8) & 0x7F), b = 80 + (hash & 0x7F);
    return RGB(r, gr, b);
}
// 取昵称第一个可见字符（GBK 双字节汉字取两字节，避免 substr(0,1) 取到半个汉字乱码）
static string avatar_initial(const string& name) {
    if (name.empty()) return "?";
    unsigned char c0 = (unsigned char)name[0];
    if (c0 >= 0x81 && name.size() >= 2) return name.substr(0, 2);
    return name.substr(0, 1);
}
void draw_avatar(HDC hdc, int x, int y, int size, const string& name, bool is_system) {
    COLORREF bg = is_system ? RGB(160, 160, 160) : avatar_color(name);
    HBRUSH br = CreateSolidBrush(bg);
    HBRUSH old_br = (HBRUSH)SelectObject(hdc, br); HPEN null_pen = (HPEN)GetStockObject(NULL_PEN); HPEN old_pen = (HPEN)SelectObject(hdc, null_pen);
    Ellipse(hdc, x, y, x + size, y + size);
    SelectObject(hdc, old_br); SelectObject(hdc, old_pen); DeleteObject(br);
    // 细描边，让头像在浅色/深色聊天背景上都有清晰边界
    COLORREF ring = (current_theme == 0) ? RGB(74, 84, 102) : RGB(255, 255, 255);
    HPEN ring_pen = CreatePen(PS_SOLID, 2, ring); HBRUSH null_br = (HBRUSH)GetStockObject(NULL_BRUSH);
    HPEN old_rp = (HPEN)SelectObject(hdc, ring_pen); HBRUSH old_nb = (HBRUSH)SelectObject(hdc, null_br);
    Ellipse(hdc, x + 1, y + 1, x + size - 1, y + size - 1);
    SelectObject(hdc, old_rp); SelectObject(hdc, old_nb); DeleteObject(ring_pen);
    string text = is_system ? "SYS" : avatar_initial(name);
    HFONT font = CreateFontA(size / 2, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT old_font = (HFONT)SelectObject(hdc, font); SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT);
    RECT rc = { x, y, x + size, y + size }; DrawTextA(hdc, text.c_str(), -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, old_font); DeleteObject(font);
}
// ==================== v9.0.3 P1 一起看卡片（绘制 + 命中几何共用）====================
struct WatchCardGeo { int bubble_x, bubble_w, body_x, body_y, body_w, btn_x, btn_y, btn_w, btn_h; };
static WatchCardGeo watch_card_geometry(const GroupMessage& m, int client_w, int y) {
    WatchCardGeo g;
    g.bubble_w = 300;
    int avatar_x = m.is_self ? (client_w - GRP_AVATAR_SIZE - 10) : 10;
    g.bubble_x = m.is_self ? (avatar_x - 8 - g.bubble_w) : (GRP_AVATAR_SIZE + 18);
    if (m.is_self && g.bubble_x < GRP_AVATAR_SIZE + 20) g.bubble_x = GRP_AVATAR_SIZE + 20;
    if (g.bubble_x + g.bubble_w > client_w - 10) g.bubble_w = client_w - 10 - g.bubble_x;
    g.body_x = g.bubble_x + GRP_PADDING;
    g.body_y = y + 26;
    g.body_w = g.bubble_w - 2 * GRP_PADDING;
    g.btn_w = 118; g.btn_h = 30;
    g.btn_x = g.body_x;
    g.btn_y = y + m.height - GRP_PADDING - g.btn_h;
    return g;
}
static bool watch_card_joined(const GroupMessage& m) {
    return g_watch.active && g_watch.room == m.watch_room && g_watch.file_id == m.watch_file && g_watch.joined;
}
static void draw_watch_card_full(HDC hdc, GroupMessage& m, int client_w) {
    int y = m.y - g_group_scroll_y, fs = current_font_size - 4;
    ThemeFull& t = g_themes_full[current_theme];
    WatchCardGeo g = watch_card_geometry(m, client_w, y);
    COLORREF bubble_color = m.is_self ? t.bubble_self : t.bubble_other;
    COLORREF border_color = m.is_self ? CLR_INVALID : ((current_theme == 0) ? RGB(58, 70, 96) : RGB(222, 228, 238));
    draw_round_rect(hdc, g.bubble_x, y, g.bubble_w, m.height, GRP_RADIUS, bubble_color, border_color);
    // 发送者
    HFONT font_sender = CreateFontA(fs - 1, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT oldf = (HFONT)SelectObject(hdc, font_sender);
    SetTextColor(hdc, m.is_self ? RGB(255, 255, 255) : ((current_theme == 0) ? RGB(120, 200, 120) : RGB(0, 130, 50)));
    SetBkMode(hdc, TRANSPARENT);
    RECT sr = { g.bubble_x + GRP_PADDING, y + 3, g.bubble_x + g.bubble_w - 66, y + 3 + fs + 4 };
    DrawTextA(hdc, m.sender.c_str(), -1, &sr, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(hdc, oldf); DeleteObject(font_sender);
    char ts[16]; strftime(ts, sizeof(ts), "%H:%M", localtime(&m.timestamp));
    HFONT font_time = CreateFontA(fs - 2, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    oldf = (HFONT)SelectObject(hdc, font_time);
    SetTextColor(hdc, m.is_self ? RGB(224, 238, 255) : RGB(170, 170, 175));
    RECT tr = { g.bubble_x + g.bubble_w - 60, y + 4, g.bubble_x + g.bubble_w - GRP_PADDING, y + 4 + fs + 4 };
    DrawTextA(hdc, ts, -1, &tr, DT_RIGHT | DT_TOP | DT_SINGLELINE);
    SelectObject(hdc, oldf); DeleteObject(font_time);
    // 左侧状态图标块
    COLORREF st_col = m.watch_state == 1 ? RGB(60, 180, 100) : m.watch_state == 2 ? RGB(230, 160, 50) : m.watch_state == 3 ? RGB(150, 150, 150) : RGB(70, 140, 220);
    draw_round_rect(hdc, g.body_x, g.body_y + 2, 44, 44, 8, st_col, CLR_INVALID);
    HFONT font_icon = CreateFontA(20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    oldf = (HFONT)SelectObject(hdc, font_icon); SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT);
    RECT ir = { g.body_x, g.body_y + 2, g.body_x + 44, g.body_y + 46 };
    DrawTextA(hdc, "影", -1, &ir, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldf); DeleteObject(font_icon);
    // 片名 + 状态
    int tx = g.body_x + 54, tw = g.body_w - 54;
    HFONT font_name = CreateFontA(fs, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    oldf = (HFONT)SelectObject(hdc, font_name);
    SetTextColor(hdc, m.is_self ? RGB(255, 255, 255) : t.normal_fg);
    string title = m.watch_name.empty() ? m.content : m.watch_name;
    RECT nr = { tx, g.body_y + 2, tx + tw, g.body_y + 22 };
    DrawTextA(hdc, title.c_str(), -1, &nr, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(hdc, oldf); DeleteObject(font_name);
    const char* st_txt = m.watch_state == 1 ? "播放中" : m.watch_state == 2 ? "已暂停" : m.watch_state == 3 ? "已结束" : "等待房主开始";
    HFONT font_st = CreateFontA(fs - 2, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    oldf = (HFONT)SelectObject(hdc, font_st); SetTextColor(hdc, st_col); SetBkMode(hdc, TRANSPARENT);
    string st_line = string(st_txt) + " · " + to_string(m.watch_members) + " 人在线 · 房主 " + m.watch_host;
    RECT sr2 = { tx, g.body_y + 24, tx + tw, g.body_y + 44 };
    DrawTextA(hdc, st_line.c_str(), -1, &sr2, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(hdc, oldf); DeleteObject(font_st);
    // 进度条（有总时长时）
    if (g_watch.duration > 0 && g_watch.room == m.watch_room && g_watch.file_id == m.watch_file) {
        int pb_y = g.body_y + 50, pb_h = 5;
        draw_round_rect(hdc, g.body_x, pb_y, g.body_w, pb_h, 3, t.status_bg, CLR_INVALID, true);
        int ratio = (int)(g_watch.pos_ms * 100 / g_watch.duration); if (ratio > 100) ratio = 100;
        if (ratio > 0) draw_round_rect(hdc, g.body_x, pb_y, g.body_w * ratio / 100, pb_h, 3, RGB(70, 140, 220), CLR_INVALID, true);
    }
    // 底部按钮
    bool is_host = (m.watch_host == my_nickname);
    bool joined = watch_card_joined(m);
    COLORREF btn_col; const char* btn_txt;
    if (m.watch_state == 3) { btn_col = RGB(150, 150, 150); btn_txt = "已结束"; }
    else if (is_host) { btn_col = RGB(210, 70, 70); btn_txt = "结束一起看"; }
    else if (!joined) { btn_col = RGB(46, 134, 222); btn_txt = "加入一起看"; }
    else { btn_col = RGB(150, 150, 150); btn_txt = "已加入"; }
    draw_round_rect(hdc, g.btn_x, g.btn_y, g.btn_w, g.btn_h, 6, btn_col, CLR_INVALID);
    HFONT font_btn = CreateFontA(fs - 1, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    oldf = (HFONT)SelectObject(hdc, font_btn); SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT);
    RECT br = { g.btn_x, g.btn_y, g.btn_x + g.btn_w, g.btn_y + g.btn_h };
    DrawTextA(hdc, btn_txt, -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldf); DeleteObject(font_btn);
    draw_avatar(hdc, m.is_self ? (client_w - GRP_AVATAR_SIZE - 10) : 10, y, GRP_AVATAR_SIZE, m.sender, false);
}
// 返回 1=加入 2=房主结束 0=无/不可点
static int watch_card_hit(const GroupMessage& m, int client_w, int px, int py) {
    if (m.watch_state < 0 || m.watch_state == 3) return 0;
    int y = m.y - g_group_scroll_y;
    WatchCardGeo g = watch_card_geometry(m, client_w, y);
    if (px >= g.btn_x && px <= g.btn_x + g.btn_w && py >= g.btn_y && py <= g.btn_y + g.btn_h) {
        if (m.watch_host == my_nickname) return 2;
        if (watch_card_joined(m)) return 0;
        return 1;
    }
    return 0;
}
void draw_one_group_msg(HDC hdc, GroupMessage& m, int client_w) {
    int y = m.y - g_group_scroll_y, fs = current_font_size - 4;
    if (m.watch_state >= 0) { draw_watch_card_full(hdc, m, client_w); return; }   // v9.0.3 一起看卡片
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
    COLORREF border_color = m.is_self ? CLR_INVALID : ((current_theme == 0) ? RGB(58, 70, 96) : RGB(222, 228, 238));
    COLORREF sender_color = (current_theme == 0) ? RGB(120, 200, 120) : RGB(0, 130, 50);
    if (m.is_self && bubble_x + bubble_w > client_w - GRP_AVATAR_SIZE - 18) bubble_w = client_w - GRP_AVATAR_SIZE - 18 - bubble_x;
    if (bubble_w < 100) bubble_w = 100;
    if (bubble_x + bubble_w > client_w - 10) bubble_w = client_w - 10 - bubble_x;
    bool is_voice_msg = msg_is_voice(m);
    int voice_sec = is_voice_msg ? voice_secs_of(m) : 0;
    if (is_voice_msg) {
        bubble_w = 220 + min(voice_sec, 60) * 3;
        if (bubble_w > 300) bubble_w = 300;
        if (bubble_w < 220) bubble_w = 220;
        if (m.is_self) { bubble_x = avatar_x - 8 - bubble_w; if (bubble_x < GRP_AVATAR_SIZE + 20) bubble_x = GRP_AVATAR_SIZE + 20; }
        else { bubble_x = GRP_AVATAR_SIZE + 18; }
    }
    bool is_video_msg = msg_is_video(m);
    int video_card_w = 0, video_card_h = 0;
    if (is_video_msg) {
        video_card_size(client_w, video_card_w, video_card_h);
        bubble_w = video_card_w + 2 * GRP_PADDING;
        if (m.is_self) { bubble_x = avatar_x - 8 - bubble_w; if (bubble_x < GRP_AVATAR_SIZE + 20) bubble_x = GRP_AVATAR_SIZE + 20; }
        else { bubble_x = GRP_AVATAR_SIZE + 18; }
    }
    int bubble_h = m.height, header_h = fs + 6;
    draw_round_rect(hdc, bubble_x, y, bubble_w, bubble_h, GRP_RADIUS, bubble_color, border_color);
    HFONT font_sender = CreateFontA(fs - 1, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT old_font = (HFONT)SelectObject(hdc, font_sender);
    COLORREF name_col = m.is_self ? RGB(255, 255, 255) : sender_color;
    SetTextColor(hdc, name_col); SetBkMode(hdc, TRANSPARENT);
    string sender_label = m.sender + (m.edited ? "（已编辑）" : "");
    RECT sender_rc = { bubble_x + GRP_PADDING, y + 3, bubble_x + bubble_w - 66, y + 3 + fs + 4 };
    DrawTextA(hdc, sender_label.c_str(), -1, &sender_rc, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
    // v8.9.5 消息回执：自己的消息名后画 √ / √√（彩色气泡上用白色系保证对比）
    if (m.is_self && m.send_state >= 2) {
        RECT calc = sender_rc; calc.right = calc.left + 250;
        DrawTextA(hdc, sender_label.c_str(), -1, &calc, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_CALCRECT);
        int tx = calc.right + 6; if (tx > bubble_x + bubble_w - 70) tx = bubble_x + bubble_w - 70;
        SetTextColor(hdc, m.send_state >= 3 ? RGB(255, 255, 255) : RGB(214, 232, 255));
        RECT tick_rc = { tx, y + 3, tx + 40, y + 3 + fs + 4 };
        DrawTextA(hdc, m.send_state >= 3 ? "√√" : "√", -1, &tick_rc, DT_LEFT | DT_TOP | DT_SINGLELINE);
    }
    SelectObject(hdc, old_font); DeleteObject(font_sender);
    char ts[16]; strftime(ts, sizeof(ts), "%H:%M", localtime(&m.timestamp));
    HFONT font_time = CreateFontA(fs - 2, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    old_font = (HFONT)SelectObject(hdc, font_time);
    SetTextColor(hdc, m.is_self ? RGB(224, 238, 255) : RGB(170, 170, 175));
    RECT time_rc = { bubble_x + bubble_w - 60, y + 4, bubble_x + bubble_w - GRP_PADDING, y + 4 + fs + 4 };
    DrawTextA(hdc, ts, -1, &time_rc, DT_RIGHT | DT_TOP | DT_SINGLELINE);
    SelectObject(hdc, old_font); DeleteObject(font_time);
    int text_top = y + header_h + 2;
    // v8.9.5 引用回复：画一块引用卡片
    if (!is_voice_msg && !is_video_msg && (!m.quote_sender.empty() || !m.quote_excerpt.empty())) {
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
    if (is_voice_msg) draw_voice_bubble_content(hdc, m, bubble_x + GRP_PADDING, text_top, bubble_w - 2 * GRP_PADDING, 38, m.is_self);
    else if (is_video_msg) draw_video_card(hdc, m, bubble_x + GRP_PADDING, text_top, video_card_w, video_card_h, m.is_self);
    else draw_md_segments(hdc, m.segments, bubble_x + GRP_PADDING, text_top, bubble_w - 2 * GRP_PADDING, m.is_self ? RGB(255, 255, 255) : t.normal_fg);
    if (m.up_pct >= 0) {
        int bar_x = bubble_x + GRP_PADDING;
        int bar_w = bubble_w - 2 * GRP_PADDING;
        int bar_y = y + bubble_h - GRP_PADDING - 10;
        draw_round_rect(hdc, bar_x, bar_y, bar_w, 8, 4, t.status_bg, CLR_INVALID, true);
        int fill_w = bar_w * m.up_pct / 100;
        if (fill_w > 2) draw_round_rect(hdc, bar_x, bar_y, fill_w, 8, 4, t.section_fg, CLR_INVALID, true);
    }
    draw_avatar(hdc, avatar_x, y, GRP_AVATAR_SIZE, m.sender, false);
}
// 群聊头像点击命中（几何与 draw_one_group_msg 保持一致）
static bool group_avatar_hit(const GroupMessage& m, int client_w, int px, int py) {
    if (m.is_system) return false;
    int ax = m.is_self ? (client_w - GRP_AVATAR_SIZE - 10) : 10;
    int ay = m.y - g_group_scroll_y;
    return px >= ax && px <= ax + GRP_AVATAR_SIZE && py >= ay && py <= ay + GRP_AVATAR_SIZE;
}
// ============ v9.0.2 头像点击放大预览 ============
static HWND g_avatar_popup = NULL;
static string g_avatar_popup_name;
static COLORREF g_avatar_popup_color = RGB(120, 140, 200);
#define AV_POP_W 320
#define AV_POP_H 400
#define AV_POP_KEY RGB(255, 0, 255)
static LRESULT CALLBACK AvatarPreviewProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc);
        HBRUSH keyb = CreateSolidBrush(AV_POP_KEY); FillRect(hdc, &rc, keyb); DeleteObject(keyb);
        int cx = 14, cy = 14, cw = AV_POP_W - 28, ch = AV_POP_H - 28;
        draw_round_rect(hdc, cx, cy, cw, ch, 18, RGB(30, 33, 42), CLR_INVALID, true);
        int as = 168, ax = (AV_POP_W - as) / 2, ay = 42;
        HBRUSH ab = CreateSolidBrush(g_avatar_popup_color);
        HBRUSH oab = (HBRUSH)SelectObject(hdc, ab); HPEN np = (HPEN)GetStockObject(NULL_PEN); HPEN op = (HPEN)SelectObject(hdc, np);
        Ellipse(hdc, ax, ay, ax + as, ay + as);
        SelectObject(hdc, oab); SelectObject(hdc, op); DeleteObject(ab);
        HPEN ring = CreatePen(PS_SOLID, 3, RGB(255, 255, 255)); HBRUSH nullbr = (HBRUSH)GetStockObject(NULL_BRUSH);
        HPEN orp = (HPEN)SelectObject(hdc, ring); HBRUSH onb = (HBRUSH)SelectObject(hdc, nullbr);
        Ellipse(hdc, ax, ay, ax + as, ay + as);
        SelectObject(hdc, orp); SelectObject(hdc, onb); DeleteObject(ring);
        string ini = avatar_initial(g_avatar_popup_name);
        HFONT hf = CreateFontA(74, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        HFONT ohf = (HFONT)SelectObject(hdc, hf); SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT);
        RECT ir = { ax, ay, ax + as, ay + as }; DrawTextA(hdc, ini.c_str(), -1, &ir, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, ohf); DeleteObject(hf);
        HFONT nf = CreateFontA(22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        HFONT onf = (HFONT)SelectObject(hdc, nf); SetTextColor(hdc, RGB(245, 247, 252));
        RECT nr = { 20, ay + as + 18, AV_POP_W - 20, ay + as + 52 };
        DrawTextA(hdc, g_avatar_popup_name.c_str(), -1, &nr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(hdc, onf); DeleteObject(nf);
        HFONT tf = CreateFontA(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        HFONT otf = (HFONT)SelectObject(hdc, tf); SetTextColor(hdc, RGB(150, 158, 172));
        RECT tr = { 20, AV_POP_H - 54, AV_POP_W - 20, AV_POP_H - 26 };
        DrawTextA(hdc, "点击卡片或按 Esc 关闭", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, otf); DeleteObject(tf);
        EndPaint(h, &ps); return 0;
    }
    if (msg == WM_LBUTTONDOWN) { DestroyWindow(h); return 0; }
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) { DestroyWindow(h); return 0; }
    if (msg == WM_CLOSE) { DestroyWindow(h); return 0; }
    if (msg == WM_DESTROY) { g_avatar_popup = NULL; return 0; }
    return DefWindowProcA(h, msg, wp, lp);
}
static void show_avatar_preview(const string& name) {
    if (g_avatar_popup) { SetForegroundWindow(g_avatar_popup); return; }
    static bool s_reg = false;
    if (!s_reg) {
        WNDCLASSA wc = {}; wc.lpfnWndProc = AvatarPreviewProc; wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_HAND); wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        wc.lpszClassName = "LcAvatarPreviewV902"; RegisterClassA(&wc); s_reg = true;
    }
    g_avatar_popup_name = name; g_avatar_popup_color = avatar_color(name);
    int sx = GetSystemMetrics(SM_CXSCREEN), sy = GetSystemMetrics(SM_CYSCREEN);
    int x = (sx - AV_POP_W) / 2, y = (sy - AV_POP_H) / 2;
    HWND h = CreateWindowExA(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "LcAvatarPreviewV902", "头像预览",
        WS_POPUP, x, y, AV_POP_W, AV_POP_H, NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (!h) return;
    SetLayeredWindowAttributes(h, AV_POP_KEY, 0, LWA_COLORKEY);
    ShowWindow(h, SW_SHOW); UpdateWindow(h); SetForegroundWindow(h);
    g_avatar_popup = h;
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
void add_group_message(const string& sender, const string& content, bool is_self, bool is_system = false, bool is_file = false, COLORREF sys_color = RGB(150, 150, 150), const string& msg_id = "", const string& quote_sender = "", const string& quote_excerpt = "", const string& media_file = "", long long file_size = -1) {
    GroupMessage m; m.sender = sender; m.content = content; m.msg_id = msg_id;
    m.send_state = 0; m.bubble_w = 0; m.quote_sender = quote_sender; m.quote_excerpt = quote_excerpt; m.media_file = media_file; m.file_size = file_size;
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
// ==================== v9.0.3 P1 一起看：协议处理 ====================
static vector<string> wch_split(const string& s, char d) {
    vector<string> o; size_t st = 0;
    while (true) { size_t p = s.find(d, st); if (p == string::npos) { o.push_back(s.substr(st)); break; } o.push_back(s.substr(st, p - st)); st = p + 1; }
    return o;
}
static int watch_find_card(const string& room, const string& file_id) {
    for (size_t i = 0; i < g_group_messages.size(); ++i)
        if (g_group_messages[i].watch_state >= 0 && g_group_messages[i].watch_room == room && g_group_messages[i].watch_file == file_id) return (int)i;
    return -1;
}
static int watch_find_active_card(const string& room) {
    for (int i = (int)g_group_messages.size() - 1; i >= 0; --i)
        if (g_group_messages[i].watch_state >= 0 && g_group_messages[i].watch_room == room && g_group_messages[i].watch_state != 3) return i;
    return -1;
}
static void watch_refresh_canvas() {
    if (!g_group_canvas) return;
    recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, FALSE);
}
static void watch_upsert_card(const string& room, const string& host, const string& file_id, const string& name,
                             int state, long long pos, int members, bool is_self) {
    int idx = watch_find_card(room, file_id);
    if (idx < 0) {
        add_group_message(host, name, is_self, false, false, RGB(150, 150, 150), "", "", "", "", -1);
        idx = (int)g_group_messages.size() - 1;
        GroupMessage& m = g_group_messages[idx];
        m.watch_room = room; m.watch_host = host; m.watch_file = file_id; m.watch_name = name;
        m.watch_state = state; m.watch_pos = pos; m.watch_members = members; m.height_cached = false;
    } else {
        GroupMessage& m = g_group_messages[idx];
        m.watch_host = host; if (!name.empty()) m.watch_name = name;
        m.watch_state = state; m.watch_pos = pos; m.watch_members = members; m.height_cached = false;
    }
    watch_refresh_canvas();
}
static void watch_join(const GroupMessage& m) {
    if (m.watch_state == 3) return;
    send_msg(LC_TAG_WATCH_JOIN + m.watch_room + "|" + my_nickname);
    g_watch.active = true; g_watch.is_host = false; g_watch.joined = true;
    g_watch.room = m.watch_room; g_watch.host = m.watch_host; g_watch.file_id = m.watch_file; g_watch.name = m.watch_name;
    g_watch.pos_ms = m.watch_pos; g_watch.playing = (m.watch_state == 1);
    int idx = watch_find_card(m.watch_room, m.watch_file);
    if (idx >= 0) { g_group_messages[idx].watch_members++; g_group_messages[idx].height_cached = false; watch_refresh_canvas(); }
}
static void watch_end(const GroupMessage& m) {
    if (m.watch_state == 3) return;
    send_msg(LC_TAG_WATCH_END + m.watch_room + "|" + m.watch_host);
}
void watch_on_server_msg(const string& msg) {
    size_t br = msg.find(']');
    if (br == string::npos) return;
    string tag = msg.substr(0, br + 1), payload = msg.substr(br + 1);
    if (tag == LC_TAG_WATCH_START) {
        vector<string> f = wch_split(payload, '|');
        if (f.size() < 7) return;
        string room = f[0]; if (room != current_room) return;
        string host = f[1], file = f[2], name = f[3];
        long long dur = atoll(f[5].c_str());
        bool self = (host == my_nickname);
        watch_upsert_card(room, host, file, name, 0, 0, 1, self);
        g_watch.active = true; g_watch.room = room; g_watch.host = host; g_watch.file_id = file; g_watch.name = name;
        g_watch.duration = dur; g_watch.pos_ms = 0; g_watch.playing = false; g_watch.is_host = self; g_watch.joined = self;
        return;
    }
    if (tag == LC_TAG_WATCH_STATE) {
        vector<string> f = wch_split(payload, '|');
        if (f.size() < 8) return;
        string room = f[0]; if (room != current_room) return;
        string host = f[1]; bool playing = (f[2] == "1");
        long long pos = atoll(f[3].c_str()); float rate = (float)atof(f[4].c_str()); float vol = (float)atof(f[5].c_str()); int seq = atoi(f[6].c_str());
        if (g_watch.active && g_watch.room == room) {
            g_watch.host = host; g_watch.playing = playing; g_watch.pos_ms = pos; g_watch.rate = rate; g_watch.volume = vol; g_watch.seq = seq;
            g_watch_sync_tick = GetTickCount();
        }
        // 加入者：收到房主状态后回主线程打开本地同名播放器（子线程不能建窗）
        if (g_watch.active && !g_watch.is_host && g_watch.joined && !g_watch_join_opening && g_hwnd)
            PostMessageA(g_hwnd, WM_WATCH_OPEN, 0, 0);
        int idx = watch_find_active_card(room);
        if (idx >= 0) {
            g_group_messages[idx].watch_host = host;
            g_group_messages[idx].watch_state = playing ? 1 : 2;
            g_group_messages[idx].watch_pos = pos; g_group_messages[idx].height_cached = false;
            watch_refresh_canvas();
        }
        return;
    }
    if (tag == LC_TAG_WATCH_CTRL) {
        vector<string> f = wch_split(payload, '|');
        if (f.size() < 8) return;
        string room = f[0]; if (room != current_room) return;
        string host = f[1], action = f[3]; long long pos = atoll(f[4].c_str());
        float rate = (float)atof(f[5].c_str()); float vol = (float)atof(f[6].c_str()); int seq = atoi(f[2].c_str());
        if (g_watch.active && g_watch.room == room && g_watch.joined) {
            g_watch.seq = seq; g_watch.pos_ms = pos; g_watch.rate = rate; g_watch.volume = vol;
            if (action == "play") g_watch.playing = true;
            else if (action == "pause") g_watch.playing = false;
            else if (action == "seek") g_watch.pos_ms = pos;
            g_watch_sync_tick = GetTickCount();
        }
        int idx = watch_find_active_card(room);
        if (idx >= 0) {
            if (action == "play") g_group_messages[idx].watch_state = 1;
            else if (action == "pause") g_group_messages[idx].watch_state = 2;
            else if (action == "seek") g_group_messages[idx].watch_pos = pos;
            g_group_messages[idx].height_cached = false;
            watch_refresh_canvas();
        }
        return;
    }
    if (tag == LC_TAG_WATCH_JOIN) {
        vector<string> f = wch_split(payload, '|');
        if (f.size() < 2 || f[0] != current_room) return;
        int idx = watch_find_active_card(f[0]);
        if (idx >= 0) { g_group_messages[idx].watch_members++; g_group_messages[idx].height_cached = false; watch_refresh_canvas(); }
        return;
    }
    if (tag == LC_TAG_WATCH_LEAVE) {
        vector<string> f = wch_split(payload, '|');
        if (f.size() < 2 || f[0] != current_room) return;
        int idx = watch_find_active_card(f[0]);
        if (idx >= 0) { if (g_group_messages[idx].watch_members > 1) g_group_messages[idx].watch_members--; g_group_messages[idx].height_cached = false; watch_refresh_canvas(); }
        return;
    }
    if (tag == LC_TAG_WATCH_END) {
        vector<string> f = wch_split(payload, '|');
        if (f.size() < 2 || f[0] != current_room) return;
        int idx = watch_find_active_card(f[0]);
        if (idx >= 0) { g_group_messages[idx].watch_state = 3; g_group_messages[idx].height_cached = false; watch_refresh_canvas(); }
        if (g_watch.active && g_watch.room == f[0]) { g_watch.active = false; g_watch.joined = false; g_watch.is_host = false; }
        return;
    }
    if (tag == LC_TAG_WATCH_ERR) {
        notice(g_hwnd, "一起看", payload.c_str(), 0);
        if (g_watch.active) { g_watch.active = false; g_watch.joined = false; watch_refresh_canvas(); }
        return;
    }
}
// ==================== v9.0.3 P1 一起看：发起 / 加入打开 / 控制上报 ====================
bool open_media_player(const string& path, const string& name, int kind);
string media_lookup(const string& name);
static void watch_host_report(const string& action, long long pos, float rate, float vol) {
    if (!g_watch.active || !g_watch.is_host) return;
    g_watch.seq++;
    string m = LC_TAG_WATCH_CTRL + g_watch.room + "|" + g_watch.host + "|" + to_string(g_watch.seq) + "|" + action + "|"
             + to_string(pos) + "|" + to_string(rate) + "|" + to_string(vol) + "|" + to_string((long long)time(0));
    send_msg(m);
}
// 房主：选本地视频/音频发起一起看，并立即本地播放
static bool watch_pick_and_start() {
    if (!connected) { notice(g_hwnd, "一起看", "请先连接服务器。", NOTICE_WARN); return false; }
    if (g_watch.active && g_watch.is_host) { notice(g_hwnd, "一起看", "本房间已有一起看进行中，请先结束。", NOTICE_WARN); return false; }
    OPENFILENAMEA ofn = {}; char fn[MAX_PATH] = "";
    ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = "视频/音频\0*.mp4;*.mkv;*.avi;*.mov;*.wmv;*.flv;*.m4v;*.webm;*.rmvb;*.mp3;*.wav;*.m4a;*.aac;*.flac;*.ogg;*.wma;*.ape;*.amr;*.opus\0所有文件\0*.*\0";
    ofn.lpstrFile = fn; ofn.nMaxFile = MAX_PATH; ofn.Flags = OFN_FILEMUSTEXIST | OFN_EXPLORER;
    if (!GetOpenFileNameA(&ofn)) return false;
    string path(fn);
    string name = path; size_t sl = name.find_last_of("\\/"); if (sl != string::npos) name = name.substr(sl + 1);
    int kind = media_kind(path);
    if (kind != 2 && kind != 3) { notice(g_hwnd, "一起看", "请选择视频或音频文件。", NOTICE_WARN); return false; }
    long long size = 0;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &fad)) {
        LARGE_INTEGER li; li.HighPart = fad.nFileSizeHigh; li.LowPart = fad.nFileSizeLow; size = li.QuadPart;
    }
    g_watch.active = true; g_watch.is_host = true; g_watch.joined = true;
    g_watch.room = current_room; g_watch.host = my_nickname; g_watch.file_id = name; g_watch.name = name;
    g_watch.size = size; g_watch.duration = 0; g_watch.pos_ms = 0; g_watch.playing = false;
    g_watch.rate = 1.0f; g_watch.volume = 1.0f; g_watch.seq = 0;
    g_watch_join_opening = true;
    send_msg(LC_TAG_WATCH_START + current_room + "|" + my_nickname + "|" + name + "|" + name + "|" + to_string(size) + "|0|");
    open_media_player(path, name, kind);
    return true;
}
// 加入者（主线程）：按文件名在接收目录匹配并打开本地播放器
static void watch_open_for_join() {
    if (!g_watch.active || g_watch.is_host || !g_watch.joined) return;
    if (g_watch_join_opening) return;
    g_watch_join_opening = true;
    string path = media_lookup(g_watch.name);
    if (path.empty()) {
        g_watch_join_opening = false;
        DWORD now = GetTickCount();
        if (now - g_watch_join_miss > 5000) {
            g_watch_join_miss = now;
            notice(g_hwnd, "一起看", ("本机未找到《" + g_watch.name + "》，请先接收/下载该文件，再点卡片“加入一起看”。").c_str(), NOTICE_WARN);
        }
        return;
    }
    int kind = media_kind(path);
    if (kind != 2 && kind != 3) { g_watch_join_opening = false; return; }
    open_media_player(path, g_watch.name, kind);
    g_watch_sync_tick = GetTickCount();
}
void open_media_from_message(const string& text);
void open_group_media(GroupMessage& gm);
void inline_voice_stop();
void inline_voice_toggle(GroupMessage& gm);
void inline_voice_seek_to(int idx, int client_x);
void inline_voice_cycle_rate();
void inline_voice_tick();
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
        case WM_LBUTTONDOWN: {
            POINT pt = { LOWORD(lp), HIWORD(lp) };
            int hit = -1;
            for (size_t i = 0; i < g_group_messages.size(); ++i) {
                int y1 = g_group_messages[i].y - g_group_scroll_y, y2 = y1 + g_group_messages[i].height;
                if (pt.y >= y1 && pt.y <= y2) { hit = (int)i; break; }
            }
            g_vi.down_action = 0;
            if (hit >= 0 && msg_is_voice(g_group_messages[hit])) {
                int act = voice_inline_hit(g_group_messages[hit], g_group_view_width, pt.x, pt.y);
                if (act == 1) { g_vi.down_action = 1; g_vi.drag_idx = hit; SetCapture(hwnd); }
                else if (act == 2) { g_vi.down_action = 2; g_vi.dragging = true; g_vi.drag_idx = hit; SetCapture(hwnd); inline_voice_seek_to(hit, pt.x); }
                else if (act == 3) { g_vi.down_action = 3; inline_voice_cycle_rate(); }
            }
            if (g_vi.down_action != 0) return 0;
            break;
        }
        case WM_MOUSEMOVE: {
            if (g_vi.dragging && g_vi.drag_idx >= 0) { inline_voice_seek_to(g_vi.drag_idx, LOWORD(lp)); return 0; }
            POINT mp = { LOWORD(lp), HIWORD(lp) }; bool hand = false;
            for (size_t i = 0; i < g_group_messages.size(); ++i) {
                if (group_avatar_hit(g_group_messages[i], g_group_view_width, mp.x, mp.y)) { hand = true; break; }
            }
            SetCursor(LoadCursor(NULL, hand ? IDC_HAND : IDC_ARROW));
            break;
        }
        case WM_TIMER: {
            if (wp == VI_TIMER) { inline_voice_tick(); return 0; }
            break;
        }
        case WM_DESTROY: inline_voice_stop(); return 0;
        case WM_USER + 120: video_thumb_notify(); return 0;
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
            if (g_vi.dragging) { g_vi.dragging = false; g_vi.drag_idx = -1; ReleaseCapture(); g_vi.down_action = 0; return 0; }
            if (g_vi.down_action == 1) {
                if (g_vi.drag_idx >= 0 && g_vi.drag_idx < (int)g_group_messages.size()) inline_voice_toggle(g_group_messages[g_vi.drag_idx]);
                g_vi.down_action = 0; g_vi.drag_idx = -1; ReleaseCapture(); return 0;
            }
            if (g_vi.down_action == 3) { g_vi.down_action = 0; return 0; }
            g_vi.down_action = 0;
            int hit = -1;
            for (size_t i = 0; i < g_group_messages.size(); i++) {
                int y1 = g_group_messages[i].y - g_group_scroll_y, y2 = y1 + g_group_messages[i].height;
                if (pt.y >= y1 && pt.y <= y2) { hit = (int)i; break; }
            }
            // 点头像：弹出放大预览（优先于语音/视频/文件的点击处理）
            if (hit >= 0 && !g_group_messages[hit].is_system && group_avatar_hit(g_group_messages[hit], g_group_view_width, pt.x, pt.y)) {
                show_avatar_preview(g_group_messages[hit].sender);
                return 0;
            }
            if (hit >= 0 && msg_is_voice(g_group_messages[hit])) {
                open_group_media(g_group_messages[hit]);
                return 0;
            }
            if (hit >= 0 && msg_is_video(g_group_messages[hit])) {
                if (video_card_hit(g_group_messages[hit], g_group_view_width, pt.x, pt.y)) {
                    open_group_media(g_group_messages[hit]);
                    return 0;
                }
            }
            if (hit >= 0 && g_group_messages[hit].watch_state >= 0) {
                int wact = watch_card_hit(g_group_messages[hit], g_group_view_width, pt.x, pt.y);
                if (wact == 1) { watch_join(g_group_messages[hit]); return 0; }
                if (wact == 2) { watch_end(g_group_messages[hit]); return 0; }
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
            AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL); AppendMenuA(hMenu, MF_STRING, 7006, "发起一起看（同步观影/听歌）");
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
            } else if (cmd == 7003) { send_msg(LC_TAG_RECALL + gm.msg_id); }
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
            else if (cmd == 7006) { watch_pick_and_start(); }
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
                    send_msg(LC_TAG_UPLOAD_START + file_id + "|" + ("clipboard_" + to_string(time(0)) + ".bmp") + "|" + to_string(file_data.length()));
                    thread([file_id, file_data]() {
                        int total_chunks = (file_data.length() + CHUNK_SIZE - 1) / CHUNK_SIZE;
                        for (int i = 0; i < total_chunks; i++) {
                            int offset = i * CHUNK_SIZE; int len = min(CHUNK_SIZE, (int)file_data.length() - offset);
                            string chunk = file_data.substr(offset, len); send_msg(LC_TAG_UPLOAD_CHUNK + file_id + "|" + to_string(i) + "|" + to_string(len) + "\n" + chunk); Sleep(10);
                        }
                        send_msg(LC_TAG_UPLOAD_END + file_id);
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
    send_msg(LC_TAG_HIST_REQ + current_room + "|" + g_hist_last_id);
    SetWindowTextA(g_status_label, "  正在读取云端历史...");
}
// ==================== v9.0-alpha 游戏空间（前置声明） ====================
struct GameRow { string nick; bool ai; bool alive; int votes; string say; bool voted; int ai_level; };
struct RtPlayer { string nick; int hp; bool alive; int ai_level; bool is_ai; bool signed_; vector<int> items; };
HWND g_game_wnd = NULL;
bool g_game_cls = false;
int g_game_view = 0;
int g_game_room_id = 0, g_game_type = 0, g_game_phase = 0, g_game_round = 0, g_game_turn = 0, g_game_max = 8;
bool g_game_started = false;
string g_game_owner, g_game_myword, g_game_myrole;
string g_game_shot_for;   // 等待开枪的玩家昵称（等于自己时点击玩家发 GAME_SHOT）
// 狼人杀 v9.0.7 板子配置 12 字段：狼王,预,女,猎,守,白,骑,丘,白狼,平民数,普通狼数,版本
int g_game_wolf_cfg[12] = { 1, 1, 1, 1, 1, 0, 0, 0, 0, 1, 2, 1 };
string g_game_board;                 // 服务器广播的本局板子摘要
vector<string> g_game_ready;         // 已确认开局的玩家昵称
int g_wolf_skill_mode = 0;           // 0 无 1 骑士决斗 2 白狼自爆 3 丘比特连线
vector<string> g_wolf_cupid_pick;    // 丘比特已点的两个昵称
bool g_wolf_board_popup = false;     // 进入确认阶段后自动弹一次板子能力窗
RECT g_wolf_book_rect = { 0, 0, 0, 0 };
RECT g_wolf_cancel_rect = { 0, 0, 0, 0 };
vector<GameRow> g_game_rows;
// 恶魔轮盘赌（type=4）专属状态：[RT_STATE] 驱动
vector<RtPlayer> g_rt_players;
int g_rt_phase = 0, g_rt_turn = -1, g_rt_round = 0, g_rt_live = 0, g_rt_blank = 0, g_rt_shells = 0, g_rt_my_idx = -1;
RECT g_rt_btn[8]; string g_rt_btn_act[8]; int g_rt_btnn = 0;
RECT g_rt_seat[8]; int g_rt_seatn = 0;
RECT g_rt_item_btn[10]; int g_rt_item_btn_id[10]; int g_rt_item_btnn = 0;  // 自己道具图标热区（独立于 g_rt_btn[8]）
static string g_rt_local_msg; static DWORD g_rt_local_msg_tick = 0;  // 点击不可用道具时的本地即时提示（避免点了没反应）
float g_rt_gun_angle = 0.0f;     // 中央霰弹枪旋转角（度），鼠标拖拽可转动视角
RECT g_rt_gun_rect = { 0, 0, 0, 0 };  // 枪图命中矩形（拖拽旋转）
// 拖枪快速重绘：按下时保存一张“不含枪”的整窗快照，拖动过程中只重画枪所在的小块区域，不再整窗重绘
static HDC g_rt_drag_dc = NULL;          // 快照 DC
static HBITMAP g_rt_drag_bmp = NULL;
static int g_rt_drag_w = 0, g_rt_drag_h = 0;
static HDC g_rt_drag_buf = NULL;         // 局部双缓冲
static HBITMAP g_rt_drag_buf_bmp = NULL;
static int g_rt_drag_buf_w = 0, g_rt_drag_buf_h = 0;
static bool g_rt_skip_gun = false;       // 生成快照时跳过枪
static int g_rt_gun_cx = 0, g_rt_gun_cy = 0, g_rt_gun_w = 0, g_rt_gun_h = 0;  // 最近一次绘制时的枪位置与尺寸
bool g_rt_gun_drag = false; POINT g_rt_gun_last = { 0, 0 };
float g_rt_gun_last_ang = 0.0f;     // 拖拽旋转时上一次鼠标相对枪中心的极角（弧度）
RECT g_rt_mid_rect = { 0, 0, 0, 0 }; // 中央枪区面板矩形（拖拽局部重绘）
vector<pair<int,int>> g_rt_revealed; // 自己被私密揭示的膛位：(槽位序号1-based, 1实/0空)
// 开枪过场动画（[RT_SHOT] 驱动）
bool g_rt_shot_active = false;      // 过场是否正在播放
float g_rt_shot_p = 1.0f;           // 进度 0→1
int g_rt_shot_shooter = -1, g_rt_shot_target = -1, g_rt_shot_shell = 0, g_rt_shot_dmg = 0;
// 道具过场动画（[RT_ITEMFX] 驱动）
bool g_rt_item_active = false;
float g_rt_item_p = 1.0f;
int g_rt_item_idx = -1, g_rt_item_id = -1, g_rt_item_tgt = -1;
// 与服务端动画锁对齐的本地输入锁（动画进度结束后仍保留一小段，防止连点抢跑）
DWORD g_rt_fx_lock_until = 0;
// 真人回合 30s 行动倒计时（仅在自己回合、非过场期间递减）
int g_rt_cd_left = 30;
DWORD g_rt_cd_acc = 0;
int g_rt_log_scroll = 0;            // 战斗记录向上滚动的像素偏移（0=贴底最新，>0=翻看历史）
RECT g_rt_log_rect = { 0, 0, 0, 0 };   // 战斗记录面板矩形（滚轮命中）
RECT g_rt_log_sb = { 0, 0, 0, 0 };      // 战斗记录滚动条轨道热区（已向两侧扩边便于点击）
vector<int> g_rt_my_items;   // 自己的道具库存（[RT_ITEMS] 私密下发）
bool g_rt_signed = false;    // 自己是否已手写签生死状
bool g_rt_action_started = false;  // 生死状是否全部签署、行动是否正式开始
HWND g_sign_wnd = NULL;      // 手写签名窗
vector<pair<string,string>> g_rt_signs;  // 房间内玩家手写生死状笔迹（nick -> 点序列编码），含自己与对手
RECT g_rt_sign_view_btn = { 0, 0, 0, 0 };  // 对手面板“查看生死状”按钮热区
string g_rt_sign_view_nick;                // 该按钮对应的对手昵称
bool g_sign_after_start = false; // 签名确认后是否自动发开局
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

string g_server_version;   // v9.0.4 M2: 握手应答里带回的服务器版本
void on_message(const string& msg_in) {
    string msg = msg_in;
    // ================= 1. 底层控制与系统指令 =================
    if (msg == LC_TAG_BANNED) { notice(g_hwnd, "封禁", "你的 IP 已被服务器封禁。", NOTICE_ERROR); running = false; return; }
    if (msg == LC_TAG_PING) { send_msg(LC_TAG_PONG); return; }
    if (msg == LC_TAG_PONG) return;
    // v9.0.4 M2: 握手应答 LC_TAG_HELLO_OK + 服务器版本 + "|" + 协议版本；两端版本不一致时在聊天里提示一次
    if (msg.find(LC_TAG_HELLO_OK) == 0) {
        string rest = msg.substr(strlen(LC_TAG_HELLO_OK));
        string sv = rest; size_t bar = rest.find("|");
        if (bar != string::npos) sv = rest.substr(0, bar);
        g_server_version = sv;
        if (!sv.empty() && compare_version(sv, MY_VERSION) != 0) {
            string note = "[系统] 已连接的服务器为 v" + sv + "，本客户端为 v" MY_VERSION + "，两端版本不一致，部分功能可能不可用，建议更新到同一版本";
            add_group_message("系统", note, false, true, false, RGB(255, 160, 60));
        }
        return;
    }
    if (msg.find(LC_TAG_BIND_OK) == 0) {
        g_account_bound = true;
        string dn = msg.substr(9); (void)dn;
        PostMessageA(g_hwnd, WM_USER + 103, 1, 0); return;
    }
    if (msg.find(LC_TAG_BIND_FAIL) == 0) {
        string r = msg.substr(11);
        char* cp = new char[r.length() + 1]; strcpy(cp, r.c_str());
        PostMessageA(g_hwnd, WM_USER + 103, 0, (LPARAM)cp); return;
    }
    if (msg.find(LC_TAG_HIST_DATA) == 0) { on_hist_data(msg.substr(11)); return; }
    if (msg == LC_TAG_UNBIND_OK) {
        g_account_bound = false;
        PostMessageA(g_hwnd, WM_USER + 107, 0, 0); return;
    }
    if (msg == LC_TAG_SERVER_SHUTDOWN) {
        connected = false; add_group_message("系统", "[系统] 服务器已关闭", false, true, false, RGB(255, 80, 80));
        PostMessageA(g_hwnd, WM_SERVER_CLOSED, 0, 0); return;
    }
    if (msg.find("你被踢出") != string::npos) {
        connected = false; add_group_message("系统", "[系统] 你已被踢出服务器", false, true, false, RGB(255, 80, 80));
        PostMessageA(g_hwnd, WM_KICKED, 0, 0); return;
    }
    // ================= 2. AI 相关指令 =================
    if (msg.find("[GAME_") == 0 || msg.find("[RT_") == 0) { game_on_server_msg(msg); return; }
    if (msg.find("[WATCH_") == 0) { watch_on_server_msg(msg); return; }
    if (msg == LC_TAG_AI_STREAM_START) { start_ai_stream(); return; }
    if (msg.find(LC_TAG_AI_STREAM_CHUNK) == 0) { append_ai_stream_chunk(msg.substr(17)); return; }
    if (msg == LC_TAG_AI_STREAM_END) { end_ai_stream(); return; }
    if (msg.find(LC_TAG_AI_TOOL_START) == 0) {
        string rest = msg.substr(15); size_t p = rest.find("|");
        string name = (p != string::npos) ? rest.substr(0, p) : rest;
        string args = (p != string::npos) ? rest.substr(p + 1) : "";
        add_ai_tool_msg(name, args); return;
    }
    if (msg.find(LC_TAG_AI_TOOL_END) == 0) {
        string rest = msg.substr(13); size_t p = rest.find("|");
        string res = (p != string::npos) ? rest.substr(p + 1) : "";
        update_ai_tool_end(res); return;
    }
    if (msg.find(LC_TAG_AI_RESP) == 0) { add_ai_message("AI", msg.substr(9)); g_ai_waiting = false; set_ai_status(""); update_ai_send_stop_ui(); return; }
    if (msg.find(LC_TAG_UPLOAD_ACK) == 0) {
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
    if (msg.find(LC_TAG_UPLOAD_NACK) == 0) {
        string id = msg.substr(13);
        { lock_guard<mutex> lk(g_up_mutex); g_up_nack.insert(id); }
        g_up_cv.notify_all();
        return;
    }
    // v9.0.2 M3: 服务器→客户端下行分片 [DL_*]
    if (msg.find("[DL_") == 0) { handle_dl_message(msg); return; }
    // ================= 3. 列表与状态同步 =================
    if (msg.find(LC_TAG_USERS2) == 0) {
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
    if (msg.find(LC_TAG_USERS) == 0) {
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
    if (msg.find(LC_TAG_ROOMS) == 0) {
        string d = msg.substr(7); rooms.clear(); SendMessageA(g_room_cb, CB_RESETCONTENT, 0, 0); size_t pos;
        while ((pos = d.find(",")) != string::npos) {
            string r = d.substr(0, pos);
            if (!r.empty()) { rooms.push_back(r); SendMessageA(g_room_cb, CB_ADDSTRING, 0, (LPARAM)r.c_str()); }
            d.erase(0, pos + 1);
        }
        SendMessageA(g_room_cb, CB_SETCURSEL, 0, 0); update_room_combo_show(); return;
    }
    if (msg.find(LC_TAG_JOIN_FAIL) == 0) { notice(g_hwnd, "错误", ("进房失败: " + msg.substr(11)).c_str(), NOTICE_ERROR); return; }
    if (msg.find(LC_TAG_ROOMDEL) == 0) {
        string deleted_room = msg.substr(9);
        for (auto it = rooms.begin(); it != rooms.end(); ++it) if (*it == deleted_room) { rooms.erase(it); break; }
        SendMessageA(g_room_cb, CB_RESETCONTENT, 0, 0); for (auto& r : rooms) SendMessageA(g_room_cb, CB_ADDSTRING, 0, (LPARAM)r.c_str());
        if (current_room == deleted_room) { current_room = "大厅"; g_hist_last_id.clear(); g_hist_busy = false; SendMessageA(g_room_cb, CB_SETCURSEL, 0, 0); add_group_message("系统", "[系统] 房间已删除，你已移至大厅", false, true, false, RGB(255, 180, 0)); }
        add_group_message("系统", "[系统] 房间 '" + deleted_room + "' 已被删除", false, true, false, RGB(255, 180, 0)); update_room_combo_show(); return;
    }
    // ================= 4. 特殊内容：撤回、文件、公告 =================
    if (msg.find(LC_TAG_RECALLED) == 0) {
        string msg_id = msg.substr(10);
        for (auto& m : g_group_messages) {
            if (m.msg_id == msg_id) {
                m.is_recalled = true; m.content = "[此消息已被撤回]"; MdSegment seg; seg.text = m.content; seg.bold = false; seg.italic = true; seg.code = false; seg.link = false; seg.color = RGB(150, 150, 150); m.segments.clear(); m.segments.push_back(seg); m.height_cached = false; break;
            }
        }
        recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE); return;
    }
    // v8.9.9 消息编辑回执：[EDITED]msg_id|新内容
    if (msg.find(LC_TAG_EDITED) == 0) {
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
        if (msg.find(LC_TAG_FILE) == 0 || msg.find(LC_TAG_IMAGE) == 0) {
        size_t ne = msg.find("\n");
        if (ne == string::npos) return;   // 残缺的文件包：丢掉，绝不当文本显示
        if (ne != string::npos) {
            string fi = msg.substr(0, ne);
            string fd = msg.substr(ne + 1);   // ★ 拆分声明
            size_t sp = fi.find("|");
            if (sp != string::npos) {
                size_t rb = fi.find("]");
                if (rb != string::npos) {
                    string fn = fi.substr(rb + 1, sp - rb - 1);
                    string tail = fi.substr(sp + 1);
                    size_t sp2 = tail.find("|");
                    long long fsz = _atoi64((sp2 == string::npos ? tail : tail.substr(0, sp2)).c_str());
                    string sender = (sp2 == string::npos) ? "" : tail.substr(sp2 + 1);
                    if (sender.empty()) sender = "管理员";
                    save_file_data(fd, fn);
                    register_media_path(fn, save_folder + fn);
                    { int mk = media_kind(fn);
                      string hint = (mk == 1) ? "  · 双击看图" : (mk == 2 ? "  · 双击播放" : (mk == 3 ? "  · 双击听歌" : "  · 双击打开"));
                      string szh = (fsz > 0) ? ("  · " + format_file_size(fsz)) : "";
                      add_group_message(sender, "[文件] 收到: " + fn + hint + szh, false, false, true, RGB(80, 160, 220), "", "", "", fn, (fsz > 0 ? fsz : -1)); }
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
    if (msg.find(LC_TAG_UPLOAD_PROGRESS) == 0 || msg.find(LC_TAG_UPLOAD_ACK) == 0 || msg.find(LC_TAG_UPLOAD_NACK) == 0
        || msg.find(LC_TAG_UPLOAD_START) == 0 || msg.find(LC_TAG_UPLOAD_CHUNK) == 0 || msg.find(LC_TAG_UPLOAD_END) == 0
        || msg.find(LC_TAG_UPLOAD_QUERY) == 0 || msg.find("[DL_") == 0) return;
    // 大文件上传完成后服务端回给发送方的系统提示：本地进度气泡已转成可双击播放的文件气泡，不再重复显示
    if (msg.find("[系统] 文件上传完成:") == 0) return;
    // ==================== v8.9.5 新协议 ====================
    // 1) 消息回执：服务器确认收到自己发出的某条消息
    if (msg.find(LC_TAG_ACK) == 0) {
        string mid = msg.substr(5);
        for (size_t i = 0; i < g_group_messages.size(); i++) {
            GroupMessage& gm = g_group_messages[i];
            if (gm.is_self && gm.send_state == 1 && gm.msg_id.length() > 1 && gm.msg_id[0] == '_' && gm.msg_id[1] == 'p') { gm.msg_id = mid; gm.send_state = 2; break; }
        }
        InvalidateRect(g_group_canvas, NULL, TRUE); return;
    }
    // 2) 已读回执：房间里有人看过
    if (msg.find(LC_TAG_READ) == 0) {
        for (size_t i = 0; i < g_group_messages.size(); i++) { if (g_group_messages[i].is_self && g_group_messages[i].send_state == 2) g_group_messages[i].send_state = 3; }
        InvalidateRect(g_group_canvas, NULL, TRUE); return;
    }
    // 3) 动作消息：[EMOTE]昵称|动作
    if (msg.find(LC_TAG_EMOTE) == 0) {
        string body = msg.substr(7); size_t p = body.find('|');
        string who = (p == string::npos) ? string("") : body.substr(0, p);
        string act = (p == string::npos) ? body : body.substr(p + 1);
        add_group_message("系统", "* " + who + " " + act, false, true, false, RGB(130, 130, 140)); return;
    }
    // 4) 引用回复：[Q]id|qid|qsender|excerpt|nick|正文
    if (msg.find(LC_TAG_Q) == 0) {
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
    if (msg.find(LC_TAG_VOICE) == 0) { voice_on_recv(msg); return; }
    // 6) v8.9.6 @所有人：[ATALL]id|昵称|正文
    if (msg.find(LC_TAG_ATALL) == 0) {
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
        lc_log("conn", "与服务器断开连接");
        lock_guard<mutex> lock(msg_mutex); msg_queue.push("[系统] 与服务器断开连接");
        PostMessageA(g_hwnd, WM_SERVER_CLOSED, 0, 0);
    }
}
void heartbeat_thread(SOCKET s) { while (running && connected && s == sock) { Sleep(30000); if (connected && s == sock && sock != INVALID_SOCKET) send_msg(LC_TAG_PING); } }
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
    if (welcome != LC_TAG_WELCOME) { closesocket(sock); sock = INVALID_SOCKET; PostMessageA(g_hwnd, WM_USER + 100, 0, 0); return; }
    send_msg("0|" + nick + "|" + pwd);   // server password only; cloud account is bound after connecting
    string auth_result = recv_msg();
    if (auth_result.find(LC_TAG_AUTH_OK) == 0) {
        if (auth_result.length() > 10) my_nickname = auth_result.substr(10);
        // v8.9.6: 上报协议版本。老服务端会把它当未知标签吞进自己的日志，不会广播，所以是安全的。
        send_msg(LC_TAG_HELLO + string(MY_VERSION));
        PostMessageA(g_hwnd, WM_USER + 101, 0, 0);
    }
    else if (auth_result.find(LC_TAG_AUTH_FAIL) == 0) { string reason = auth_result.substr(11); closesocket(sock); sock = INVALID_SOCKET; char* reason_copy = new char[reason.length() + 1]; strcpy(reason_copy, reason.c_str()); PostMessageA(g_hwnd, WM_USER + 102, 0, (LPARAM)reason_copy); }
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
        g_ad_nick = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, SC(106), SC(98), SC(330), SC(34), h, NULL, NULL, NULL);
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
        if (g_ad_reg) send_msg(LC_TAG_BINDREG + g_acct_email + "|" + g_acct_pwd + "|" + g_acct_nick);
        else          send_msg(LC_TAG_BIND + g_acct_email + "|" + g_acct_pwd);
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
        send_msg(LC_TAG_EDIT + g_editing_msg_id + "|" + ms);
        for (auto& m : g_group_messages) { if (m.msg_id == g_editing_msg_id) { m.content = ms; m.edited = true; m.segments = parse_markdown(ms); m.height_cached = false; break; } }
        g_editing_msg_id.clear(); SetWindowTextA(g_input, ""); SetWindowTextA(g_status_label, "  消息已编辑");
        recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE);
        return;
    }
    // ===== v8.9.5 快捷指令：全部在客户端本地解析 =====
    if (ms == "/clear" || ms == "/清屏") {
        inline_voice_stop();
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
        if (!act.empty()) { send_msg(LC_TAG_EMOTE + act); add_group_message("系统", "* " + string(my_nickname) + " " + act, false, true, false, RGB(130, 130, 140)); }
        SetWindowTextA(g_input, ""); return;
    }
    else if (ms == "/roll" || ms.find("/roll ") == 0) {
        int maxn = 100;
        if (ms.length() > 6) { int v = atoi(ms.c_str() + 6); if (v >= 2 && v <= 100000) maxn = v; }
        int val = (int)(rand() % maxn) + 1;
        string act = "掷出了 " + to_string(val) + " 点（1-" + to_string(maxn) + "）";
        send_msg(LC_TAG_EMOTE + act);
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
        send_msg(LC_TAG_QUOTE + qid + "|" + g_reply_sender + "|" + g_reply_excerpt + "|" + ms, true);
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
// 上传进度气泡：开始时插入一条带进度条的自己消息，进度由工作线程 PostMessage 回写
static int add_upload_bubble(const string& file_id, const string& name) {
    GroupMessage m;
    m.sender = my_nickname;
    m.content = "正在上传: " + name + "  0%";
    m.is_self = true; m.is_system = false; m.is_file = false;
    m.up_pct = 0; m.up_id = file_id; m.bubble_w = 300;
    m.timestamp = time(0); m.height_cached = false; m.send_state = 0;
    MdSegment seg; seg.text = m.content; seg.bold = false; seg.italic = false; seg.code = false; seg.link = false; seg.color = 0;
    m.segments.push_back(seg);
    g_group_messages.push_back(m);
    int idx = (int)g_group_messages.size() - 1;
    recalc_group_layout(); update_group_scrollbar(); group_scroll_to_bottom();
    InvalidateRect(g_group_canvas, NULL, TRUE);
    return idx;
}
// 进度回写：进行中更新百分比与进度条；完成后转成可双击播放的文件气泡
static void update_upload_bubble(const string& file_id, int pct, bool done, const string& name, long long size = -1) {
    for (size_t i = 0; i < g_group_messages.size(); ++i) {
        GroupMessage& m = g_group_messages[i];
        if (m.up_id != file_id) continue;
        if (done) {
            m.up_pct = -1;
            m.is_file = true;
            m.media_file = name;
            int mk = media_kind(name);
            string hint = (mk == 1) ? "  · 双击看图" : (mk == 2 ? "  · 双击播放" : (mk == 3 ? "  · 双击听歌" : "  · 双击打开"));
            m.file_size = size;
            m.content = "[文件] 已发送: " + name + hint + (size > 0 ? ("  · " + format_file_size(size)) : "");
        } else {
            m.up_pct = pct;
            m.content = "正在上传: " + name + "  " + to_string(pct) + "%";
        }
        m.segments.clear();
        MdSegment seg; seg.text = m.content; seg.bold = false; seg.italic = false; seg.code = false; seg.link = false; seg.color = 0;
        m.segments.push_back(seg);
        m.height_cached = false;
        recalc_group_layout(); update_group_scrollbar();
        InvalidateRect(g_group_canvas, NULL, FALSE);
        return;
    }
}
// ============ v9.0.2 M3: 下行分片接收（服务器→客户端，流式写 .part，完成 rename） ============
static string dl_unique_save_path(const string& name) {
    string fn = name;
    size_t slash = fn.find_last_of("\\/"); if (slash != string::npos) fn = fn.substr(slash + 1);
    for (size_t i = 0; i < fn.size(); i++) { char c = fn[i]; if (c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') fn[i] = '_'; }
    if (fn.empty() || fn == "." || fn == "..") fn = "download.bin";
    string full = save_folder + fn;
    if (GetFileAttributesA(full.c_str()) != INVALID_FILE_ATTRIBUTES) {
        size_t dot = fn.find_last_of('.'); string base = (dot == string::npos) ? fn : fn.substr(0, dot); string ext = (dot == string::npos) ? "" : fn.substr(dot);
        for (int n = 1; n < 1000; n++) { string cand = save_folder + base + "(" + to_string(n) + ")" + ext; if (GetFileAttributesA(cand.c_str()) == INVALID_FILE_ATTRIBUTES) { full = cand; break; } }
    }
    return full;
}
// v9.0.2 #124: 下载完成把 .part 移动为正式文件。Windows 的 std::rename 不能覆盖已存在目标
// （同机多客户端并发、重复发送时会失败并让气泡卡在 100%），改用 MoveFileEx 覆盖；仍失败则生成时间戳唯一名兜底。
static bool dl_move_part_to_save(const string& part_path, string& save_path, const string& name) {
    if (MoveFileExA(part_path.c_str(), save_path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) return true;
    size_t dot = name.find_last_of('.');
    string base = (dot == string::npos) ? name : name.substr(0, dot);
    string ext  = (dot == string::npos) ? "" : name.substr(dot);
    for (int n = 1; n < 1000; ++n) {
        string cand = save_folder + base + "_" + to_string((long long)time(0)) + "_" + to_string(n) + ext;
        if (MoveFileExA(part_path.c_str(), cand.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) { save_path = cand; return true; }
    }
    return false;
}
static int add_download_bubble(const string& file_id, const string& name, const string& sender) {
    GroupMessage m;
    m.sender = sender.empty() ? "管理员" : sender;
    m.content = "正在接收: " + name + "  0%";
    m.is_self = false; m.is_system = false; m.is_file = false;
    m.up_pct = 0; m.up_id = file_id; m.bubble_w = 300;
    m.timestamp = time(0); m.height_cached = false; m.send_state = 0;
    MdSegment seg; seg.text = m.content; seg.bold = false; seg.italic = false; seg.code = false; seg.link = false; seg.color = 0;
    m.segments.push_back(seg);
    g_group_messages.push_back(m);
    int idx = (int)g_group_messages.size() - 1;
    recalc_group_layout(); update_group_scrollbar(); group_scroll_to_bottom();
    InvalidateRect(g_group_canvas, NULL, TRUE);
    return idx;
}
static void update_download_bubble(const string& file_id, int pct, bool done, const string& name, long long size = -1, bool failed = false) {
    for (size_t i = 0; i < g_group_messages.size(); ++i) {
        GroupMessage& m = g_group_messages[i];
        if (m.up_id != file_id) continue;
        if (done) {
            m.up_pct = -1; m.is_file = true; m.media_file = name;
            int mk = media_kind(name);
            string hint = (mk == 1) ? "  · 双击看图" : (mk == 2 ? "  · 双击播放" : (mk == 3 ? "  · 双击听歌" : "  · 双击打开"));
            m.file_size = size;
            m.content = "[文件] 收到: " + name + hint + (size > 0 ? ("  · " + format_file_size(size)) : "");
        } else if (failed) {
            m.up_pct = -1; m.is_file = false;
            m.content = "接收失败: " + name + "（临时文件已保留，可请管理员重发）";
        } else {
            m.up_pct = pct; m.content = "正在接收: " + name + "  " + to_string(pct) + "%";
        }
        m.segments.clear();
        MdSegment seg; seg.text = m.content; seg.bold = false; seg.italic = false; seg.code = false; seg.link = false;
        seg.color = failed ? RGB(210, 90, 90) : 0;
        m.segments.push_back(seg);
        m.height_cached = false;
        recalc_group_layout(); update_group_scrollbar();
        InvalidateRect(g_group_canvas, NULL, FALSE);
        return;
    }
}
void handle_dl_message(const string& msg) {
    if (msg.find(LC_TAG_DL_START) == 0) {
        string rest = msg.substr(10); size_t p1 = rest.find("|"), p2 = rest.find("|", p1 + 1);
        if (p1 == string::npos || p2 == string::npos) return;
        string fid = rest.substr(0, p1); string name = rest.substr(p1 + 1, p2 - p1 - 1);
        string tail = rest.substr(p2 + 1);
        size_t p3 = tail.find("|");
        long long total = _atoi64((p3 == string::npos ? tail : tail.substr(0, p3)).c_str());
        string sender = (p3 == string::npos) ? "" : tail.substr(p3 + 1);
        string save_path = dl_unique_save_path(name); string part_path = save_path + ".part";
        unique_ptr<ofstream> out(new ofstream(part_path.c_str(), ios::binary | ios::trunc));
        if (!out->is_open()) { add_group_message("系统", "[系统] 无法创建接收文件: " + name, false, true, false, RGB(200, 80, 80)); return; }
        { lock_guard<mutex> lk(g_dl_mutex); DownloadSession ds; ds.file_id = fid; ds.filename = name; ds.save_path = save_path; ds.part_path = part_path; ds.sender = sender; ds.total = total; ds.received = 0; ds.next_pct = 5; ds.last_active = time(0); ds.done = false; ds.out = move(out); g_downloads[fid] = move(ds); }
        add_download_bubble(fid, name, sender);
        return;
    }
    if (msg.find(LC_TAG_DL_CHUNK) == 0) {
        size_t nl = msg.find("\n"); if (nl == string::npos) return;
        string header = msg.substr(0, nl); string data = msg.substr(nl + 1);
        size_t p1 = header.find("|", 10), p2 = header.find("|", p1 + 1);
        if (p1 == string::npos || p2 == string::npos) return;
        string fid = header.substr(10, p1 - 10); int idx = atoi(header.substr(p1 + 1, p2 - p1 - 1).c_str()); long long dlen = _atoi64(header.substr(p2 + 1).c_str());
        lock_guard<mutex> lk(g_dl_mutex);
        auto it = g_downloads.find(fid);
        if (it == g_downloads.end() || !it->second.out) return;
        if (data.length() != (size_t)dlen) return;
        long long offset = (long long)idx * DL_CHUNK_SIZE;
        if (offset + (long long)data.length() > it->second.total) return;
        bool dup = it->second.chunks.count(idx) > 0;
        it->second.out->seekp(offset); it->second.out->write(data.c_str(), data.length());
        if (!dup) { it->second.chunks.insert(idx); if (offset + (long long)data.length() > it->second.received) it->second.received = offset + (long long)data.length(); }
        it->second.last_active = time(0);
        int pct = (int)(it->second.received * 100 / (it->second.total ? it->second.total : 1));
        if (pct >= it->second.next_pct) {
            it->second.next_pct = ((pct / 5) + 1) * 5;
            UploadProgressMsg* up = new UploadProgressMsg(); up->file_id = fid; up->name = it->second.filename; up->pct = pct; up->done = false;
            if (g_hwnd) PostMessageA(g_hwnd, WM_DOWNLOAD_PROGRESS, 0, (LPARAM)up); else delete up;
        }
        return;
    }
    if (msg.find(LC_TAG_DL_END) == 0) {
        string rest = msg.substr(8); size_t p = rest.find("|"); string fid = (p == string::npos) ? rest : rest.substr(0, p);
        string name, save_path, part_path; long long total = 0; bool ok = false;
        { lock_guard<mutex> lk(g_dl_mutex); auto it = g_downloads.find(fid);
          if (it != g_downloads.end()) {
              name = it->second.filename; total = it->second.total; save_path = it->second.save_path; part_path = it->second.part_path;
              if (it->second.out) { it->second.out->close(); it->second.out.reset(); }
              ifstream chk(part_path.c_str(), ios::binary | ios::ate); streamoff sz = chk.tellg(); chk.close();
              if (sz == (streamoff)total) ok = true;
              g_downloads.erase(it);
          }
        }
        if (ok) {
            string final_save = save_path;
            if (dl_move_part_to_save(part_path, final_save, name)) {
                register_media_path(name, final_save);
                lc_log("file", "接收文件完成: " + name + " (" + to_string(total) + " 字节)");
                UploadProgressMsg* up = new UploadProgressMsg(); up->file_id = fid; up->name = name; up->pct = 100; up->done = true; up->size = total;
                if (g_hwnd) PostMessageA(g_hwnd, WM_DOWNLOAD_PROGRESS, 0, (LPARAM)up); else delete up;
            } else {
                DWORD err = GetLastError();
                add_group_message("系统", "[系统] 文件保存失败（重命名，错误码 " + to_string(err) + "），临时文件已保留: " + name, false, true, false, RGB(200, 80, 80));
                UploadProgressMsg* up = new UploadProgressMsg(); up->file_id = fid; up->name = name; up->pct = 0; up->done = false; up->failed = true;
                if (g_hwnd) PostMessageA(g_hwnd, WM_DOWNLOAD_PROGRESS, 0, (LPARAM)up); else delete up;
            }
        } else {
            add_group_message("系统", "[系统] 文件接收不完整，已保留临时文件，可请管理员重发: " + name, false, true, false, RGB(200, 120, 0));
        }
        return;
    }
    if (msg.find(LC_TAG_DL_NACK) == 0) {
        string rest = msg.substr(9); size_t p = rest.find("|"); string fid = (p == string::npos) ? rest : rest.substr(0, p); string reason = (p == string::npos) ? "" : rest.substr(p + 1);
        string name; { lock_guard<mutex> lk(g_dl_mutex); auto it = g_downloads.find(fid); if (it != g_downloads.end()) { name = it->second.filename; g_downloads.erase(it); } }
        add_group_message("系统", "[系统] 接收失败" + (name.empty() ? "" : (": " + name)) + "，可请管理员重发" + (reason.empty() ? "" : ("（" + reason + "）")), false, true, false, RGB(200, 80, 80));
        return;
    }
    if (msg.find(LC_TAG_DL_ACK) == 0 || msg.find(LC_TAG_DL_QUERY) == 0) return;
}
static void download_cleanup_thread() {
    while (running) {
        Sleep(60000); time_t now = time(0); vector<string> dead;
        { lock_guard<mutex> lk(g_dl_mutex);
          for (auto it = g_downloads.begin(); it != g_downloads.end();) {
              if (now - it->second.last_active > 86400) { if (it->second.out) { it->second.out->close(); it->second.out.reset(); } dead.push_back(it->second.part_path); it = g_downloads.erase(it); }
              else ++it;
          }
        }
        for (size_t i = 0; i < dead.size(); i++) DeleteFileA(dead[i].c_str());
    }
}
void download_resume_all() {
    static atomic<bool> started(false);
    if (!started.exchange(true)) thread(download_cleanup_thread).detach();
    vector<pair<string, long long> > todo;
    { lock_guard<mutex> lk(g_dl_mutex);
      for (auto& kv : g_downloads) { DownloadSession& ds = kv.second; if (!ds.done && ds.received < ds.total) todo.push_back(make_pair(ds.file_id, ds.received)); }
    }
    for (size_t i = 0; i < todo.size(); i++) if (connected && sock != INVALID_SOCKET) send_msg(LC_TAG_DL_QUERY + todo[i].first + "|" + to_string(todo[i].second));
}
void send_file_by_path(const string& p) {
    if (!connected) return; ifstream check_file(p, ios::binary | ios::ate);
    if (!check_file.is_open()) { notice(g_hwnd, "错误", ("无法打开文件:\n" + p).c_str(), NOTICE_ERROR); return; }
    long long file_size = check_file.tellg(); check_file.close();
    if (file_size < 0) file_size = 0;
    if (g_max_upload_mb > 0 && file_size > g_max_upload_mb * 1024LL * 1024LL) {
        notice(g_hwnd, "错误", ("文件过大！当前上限 " + to_string(g_max_upload_mb) + " MB（可在 client_config.ini 调 max_upload_mb，0=不限）").c_str(), NOTICE_ERROR);
        return;
    }
    string nm = p; size_t ps = nm.find_last_of("\\/"); if (ps != string::npos) nm = nm.substr(ps + 1);
    lc_log("file", "发送文件: " + nm + " (" + to_string(file_size) + " 字节)");
    if (file_size < CHUNK_SIZE) {
        ifstream sf(p, ios::binary); string d((istreambuf_iterator<char>(sf)), istreambuf_iterator<char>()); sf.close();
        string pre = LC_TAG_FILE; string l = nm; for (char& ch : l) ch = tolower(ch);
        if (l.find(".jpg") != string::npos || l.find(".png") != string::npos || l.find(".gif") != string::npos || l.find(".bmp") != string::npos) pre = LC_TAG_IMAGE;
        send_msg(pre + nm + "|" + to_string(d.length()) + "\n" + d);
        register_media_path(nm, p);
        int smk = media_kind(nm);
        string shint = (smk == 1) ? "  · 双击看图" : (smk == 2 ? "  · 双击播放" : (smk == 3 ? "  · 双击听歌" : "  · 双击打开"));
        add_group_message(my_nickname, "[文件] 已发送: " + nm + shint, true, false, true, RGB(80, 160, 220), "", "", "", nm);
        return;
    }
    // 稳定 ID：同名同大小文件重发时可命中服务器残留会话，从断点继续
    string file_id = string(my_nickname) + "_" + nm + "_" + to_string(file_size);
    for (size_t i = 0; i < file_id.length(); i++) {
        if (file_id[i] == '|' || file_id[i] == '\n' || file_id[i] == '\r' || file_id[i] == '[' || file_id[i] == ']') file_id[i] = '_';
    }
    g_upload_files[file_id] = p; register_media_path(nm, p);
    add_upload_bubble(file_id, nm);
    thread([file_id, p, nm, file_size]() {
        int total_chunks = (int)((file_size + CHUNK_SIZE - 1) / CHUNK_SIZE);
        long long offset = 0;
        {
            { lock_guard<mutex> lk(g_up_mutex); g_up_ack.erase(file_id); g_up_nack.erase(file_id); }
            send_msg(LC_TAG_UPLOAD_QUERY + file_id);
            unique_lock<mutex> lk(g_up_mutex);
            g_up_cv.wait_for(lk, chrono::seconds(2), [&]() { return g_up_ack.count(file_id) > 0 || g_up_nack.count(file_id) > 0; });
            if (g_up_ack.count(file_id) > 0) offset = g_up_ack[file_id];
            g_up_ack.erase(file_id); g_up_nack.erase(file_id);
        }
        if (offset > 0 && offset < file_size) {
            add_group_message("系统", "[系统] 检测到未完成的上传，从 " + to_string(offset / 1024) + " KB 处续传: " + nm, false, true, false, RGB(80, 160, 220));
        } else {
            offset = 0;
            send_msg(LC_TAG_UPLOAD_START + file_id + "|" + nm + "|" + to_string(file_size));
        }
        int start_chunk = (int)(offset / CHUNK_SIZE);
        int last_pct = -1;
        ifstream uf(p, ios::binary);
        if (!uf.is_open()) { UploadProgressMsg* e = new UploadProgressMsg(); e->file_id = file_id; e->name = nm; e->pct = 0; e->done = true; if (g_hwnd) PostMessageA(g_hwnd, WM_UPLOAD_PROGRESS, 0, (LPARAM)e); return; }
        uf.seekg((streamoff)start_chunk * CHUNK_SIZE, ios::beg);
        char buf[CHUNK_SIZE];
        for (int i = start_chunk; i < total_chunks; i++) {
            uf.read(buf, CHUNK_SIZE);
            streamsize got = uf.gcount();
            if (got <= 0) break;
            string chunk(buf, (size_t)got);
            send_msg(LC_TAG_UPLOAD_CHUNK + file_id + "|" + to_string(i) + "|" + to_string((long long)got) + "\n" + chunk);
            long long sent = min<long long>((long long)(i + 1) * CHUNK_SIZE, file_size);
            int pct = (int)(sent * 100 / (file_size > 0 ? file_size : 1));
            if (pct != last_pct && (pct - last_pct >= 2 || i == total_chunks - 1)) {
                last_pct = pct;
                UploadProgressMsg* up = new UploadProgressMsg();
                up->file_id = file_id; up->name = nm; up->pct = pct; up->done = false;
                if (g_hwnd) PostMessageA(g_hwnd, WM_UPLOAD_PROGRESS, 0, (LPARAM)up);
                else delete up;
            }
            Sleep(5);
        }
        uf.close();
        send_msg(LC_TAG_UPLOAD_END + file_id);
        UploadProgressMsg* done = new UploadProgressMsg();
        done->file_id = file_id; done->name = nm; done->pct = 100; done->done = true; done->size = file_size;
        if (g_hwnd) PostMessageA(g_hwnd, WM_UPLOAD_PROGRESS, 0, (LPARAM)done);
        else delete done;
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
// libVLC 的 libvlc_media_new_path 在 Windows 上要求 UTF-8，而本程序运行时路径是 GBK，
// 含中文目录（如“收到的文件”）时直接传 GBK 会打不开媒体，表现为画面空白、时长 0、播放键无反应
static string gbk_to_utf8(const string& s) {
    if (s.empty()) return s;
    int wlen = MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), NULL, 0);
    if (wlen <= 0) return s;
    wstring w(wlen, L'\0');
    MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), &w[0], wlen);
    int ulen = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), wlen, NULL, 0, NULL, NULL);
    if (ulen <= 0) return s;
    string u(ulen, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), wlen, &u[0], ulen, NULL, NULL);
    return u;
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
    GP::Bitmap* cache; int cache_w, cache_h;   // 当前缩放结果位图缓存：拖动平移时直接 blit，不重复重采样
    bool interacting;                          // 滚轮连续缩放中：先用快速插值，停下后再高清重绘
    UINT_PTR hi_timer;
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
        g.SetInterpolationMode(g_img->interacting ? GP::InterpolationModeBilinear : GP::InterpolationModeHighQualityBicubic);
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
            // 缩放位图缓存：缩小/正常尺寸且总像素不过大时，把缩放结果缓存起来；
            // 拖动平移只 blit 缓存，滚轮缩放才重建，避免每次重绘都对大图做高质量重采样
            bool use_cache = (dw <= g_img->iw * 2 && dh <= g_img->ih * 2 && (long long)dw * dh <= 12000000);
            GP::Bitmap* draw_bmp = NULL;
            if (use_cache) {
                if (!g_img->cache || g_img->cache_w != dw || g_img->cache_h != dh) {
                    delete g_img->cache; g_img->cache = NULL;
                    GP::Bitmap* cb = new GP::Bitmap(dw, dh, PixelFormat32bppARGB);
                    GP::Graphics cg(cb);
                    cg.SetInterpolationMode(g_img->interacting ? GP::InterpolationModeBilinear : GP::InterpolationModeHighQualityBicubic);
                    cg.SetPixelOffsetMode(GP::PixelOffsetModeHighQuality);
                    cg.DrawImage(g_img->img, 0, 0, dw, dh);
                    g_img->cache = cb; g_img->cache_w = dw; g_img->cache_h = dh;
                }
                draw_bmp = g_img->cache;
            }
            GP::SolidBrush sh1(gc(RGB(46, 52, 66), 30));
            g.FillRectangle(&sh1, (float)(x + SC(2)), (float)(y + SC(6)), (float)dw, (float)dh);
            GP::SolidBrush sh2(gc(RGB(46, 52, 66), 20));
            g.FillRectangle(&sh2, (float)(x + SC(1)), (float)(y + SC(3)), (float)dw, (float)dh);
            if (draw_bmp) g.DrawImage(draw_bmp, x, y, dw, dh);
            else g.DrawImage(g_img->img, x, y, dw, dh);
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
        g_img->interacting = true;
        if (g_img->hi_timer) KillTimer(h, g_img->hi_timer);
        g_img->hi_timer = SetTimer(h, 902, 140, NULL);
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
    case WM_TIMER: {
        if (!g_img) return 0;
        if (wp == 902) {
            KillTimer(h, 902);
            g_img->hi_timer = 0;
            g_img->interacting = false;
            delete g_img->cache; g_img->cache = NULL;   // 停下后强制按高质量插值重建一次
            InvalidateRect(h, NULL, FALSE);
        }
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
            if (g_img->hi_timer) KillTimer(h, g_img->hi_timer);
            if (g_img->cache) { delete g_img->cache; g_img->cache = NULL; }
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
    g_img->cache = NULL; g_img->cache_w = g_img->cache_h = 0;
    g_img->interacting = false; g_img->hi_timer = 0;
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
// ================== 内置播放器 v9.0.1（音频走 MF，视频走 libVLC） ==================
// 实测结论（详见 docs\9.0.1方案.md 第十一章）：
//  1) MF 一旦传入真实 HWND，起播会在 MF 工作队列线程里崩在 evr.dll→D3D9（访问违例），
//     所以 MF 只能 hwnd=NULL 跑音频，视频一律交给 libVLC；
//  2) libVLC 必须先 set_hwnd 再 play，裁剪版还要保留 video_output\libdrawable_plugin.dll 才能嵌进宿主；
//  3) 两个内核的事件都不可靠（会迟到甚至不来），状态一律用轮询。
#define MP_CLASS "MediaPlayerV901"
#define MP_W 900
#define MP_H 620
#define MP_TB 44
#define MP_CB 88
#define MP_TIMER 1
#define MP_BTN_N 7
static const float k_mp_speeds[5] = { 1.0f, 1.25f, 1.5f, 2.0f, 0.5f };
static const char* k_mp_speed_lbl[5] = { "1.0倍", "1.25倍", "1.5倍", "2.0倍", "0.5倍" };
struct IMediaKernel {
	virtual ~IMediaKernel() {}
	virtual bool open(const string& path, HWND host) = 0;
	virtual void play() = 0;
	virtual void pause() = 0;
	virtual void stop() = 0;
	virtual bool seek_ms(long long ms) = 0;
	virtual long long pos_ms() = 0;
	virtual long long dur_ms() = 0;
	virtual bool playing() = 0;
	virtual bool paused() = 0;
	virtual bool ended() = 0;
	virtual bool failed() = 0;
	virtual void set_volume(int v) = 0;
	virtual void set_mute(bool m) = 0;
	virtual bool set_rate(float r) = 0;
	virtual void close() = 0;
};
// ---------------- MF 内核（动态加载，不链接 mfplat/mfplay） ----------------
typedef HRESULT (WINAPI *PFN_MFStartup)(ULONG, DWORD);
typedef HRESULT (WINAPI *PFN_MFPCreateMediaPlayer)(LPCWSTR, BOOL, MFP_CREATION_OPTIONS,
	IMFPMediaPlayerCallback*, HWND, IMFPMediaPlayer**);
struct MfCallback : public IMFPMediaPlayerCallback {
	volatile LONG ref, ended, error;
	MfCallback() : ref(1), ended(0), error(0) {}
	// 严格 QI：只认 IUnknown / IMFPMediaPlayerCallback，其它一律 E_NOINTERFACE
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
	STDMETHODIMP_(ULONG) AddRef() { return (ULONG)InterlockedIncrement(&ref); }
	STDMETHODIMP_(ULONG) Release() { return (ULONG)InterlockedDecrement(&ref); }
	STDMETHODIMP_(void) OnMediaPlayerEvent(MFP_EVENT_HEADER* h) {
		if (!h) return;
		if (h->eEventType == MFP_EVENT_TYPE_PLAYBACK_ENDED) InterlockedExchange(&ended, 1);
		else if (h->eEventType == MFP_EVENT_TYPE_ERROR) InterlockedExchange(&error, 1);
	}
};
static HMODULE g_mfplat = NULL, g_mfplay = NULL;
static PFN_MFStartup g_mf_startup = NULL;
static PFN_MFPCreateMediaPlayer g_mf_create = NULL;
static bool g_mf_inited = false;
static MfCallback* g_mf_cb = NULL;	// 进程内常驻：MF 可能在 Shutdown 之后还握着回调引用
static bool mf_ensure() {
	if (g_mf_inited) return g_mf_startup && g_mf_create;
	g_mf_inited = true;
	g_mfplat = LoadLibraryA("mfplat.dll");
	g_mfplay = LoadLibraryA("mfplay.dll");
	if (!g_mfplat || !g_mfplay) return false;
	g_mf_startup = (PFN_MFStartup)GetProcAddress(g_mfplat, "MFStartup");
	g_mf_create = (PFN_MFPCreateMediaPlayer)GetProcAddress(g_mfplay, "MFPCreateMediaPlayer");
	if (!g_mf_startup || !g_mf_create) return false;
	CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);	// 已初始化过也无妨
	if (FAILED(g_mf_startup(MF_VERSION, MFSTARTUP_LITE))) return false;
	if (!g_mf_cb) g_mf_cb = new MfCallback();
	return true;
}
// GetPosition 实测返回 VT_I8，GetDuration 实测返回 VT_UI8，两种都要认
static long long mf_pv_ms(const PROPVARIANT& pv) {
	switch (pv.vt) {
	case VT_I8:  return (long long)(pv.hVal.QuadPart / 10000);
	case VT_UI8: return (long long)(((ULONGLONG)pv.uhVal.QuadPart) / 10000);
	case VT_I4:  return (long long)pv.lVal / 10000;
	case VT_UI4: return (long long)((ULONG)pv.ulVal) / 10000;
	default:     return -1;
	}
}
static long long mf_pv_get(IMFPMediaPlayer* p, bool duration) {
	PROPVARIANT pv; PropVariantInit(&pv);
	long long ms = -1;
	HRESULT hr = duration ? p->GetDuration(MFP_POSITIONTYPE_100NS, &pv)
	                      : p->GetPosition(MFP_POSITIONTYPE_100NS, &pv);
	if (SUCCEEDED(hr)) ms = mf_pv_ms(pv);
	PropVariantClear(&pv);
	return ms;
}
static MFP_MEDIAPLAYER_STATE mf_state(IMFPMediaPlayer* p) {
	MFP_MEDIAPLAYER_STATE st = MFP_MEDIAPLAYER_STATE_EMPTY;
	p->GetState(&st);
	return st;
}
struct MfKernel : public IMediaKernel {
	IMFPMediaPlayer* player;
	MfKernel() : player(NULL) {}
	~MfKernel() { close(); }
	bool open(const string& path, HWND host) {
		(void)host;	// 故意忽略：传窗口必崩
		if (!mf_ensure()) return false;
		close();
		InterlockedExchange(&g_mf_cb->ended, 0);
		InterlockedExchange(&g_mf_cb->error, 0);
		wstring url = to_wide_path(path);
		if (url.empty()) return false;
		// URL 直接交给 MFPCreateMediaPlayer；CreateMediaItemFromURL 返回 S_OK 但 item 为 NULL，是死路
		HRESULT hr = g_mf_create(url.c_str(), FALSE, MFP_OPTION_NONE, g_mf_cb, NULL, &player);
		if (FAILED(hr) || !player) { player = NULL; return false; }
		player->SetMute(FALSE);
		player->SetVolume(1.0f);
		return true;
	}
	void play()  { if (player) player->Play(); }
	void pause() { if (player) player->Pause(); }
	void stop()  { if (player) player->Stop(); }
	bool seek_ms(long long ms) {
		if (!player || ms < 0) return false;
		PROPVARIANT pv; PropVariantInit(&pv);
		pv.vt = VT_I8; pv.hVal.QuadPart = (LONGLONG)(ms * 10000);
		HRESULT hr = player->SetPosition(MFP_POSITIONTYPE_100NS, &pv);
		PropVariantClear(&pv);
		return SUCCEEDED(hr);
	}
	long long pos_ms() { return player ? mf_pv_get(player, false) : -1; }
	long long dur_ms() { return player ? mf_pv_get(player, true) : -1; }
	bool playing() { return player && mf_state(player) == MFP_MEDIAPLAYER_STATE_PLAYING; }
	bool paused()  { return player && mf_state(player) == MFP_MEDIAPLAYER_STATE_PAUSED; }
	bool ended() {
		if (!player) return false;
		if (InterlockedCompareExchange(&g_mf_cb->ended, 0, 0)) return true;
		long long d = dur_ms(), p = pos_ms();
		return mf_state(player) == MFP_MEDIAPLAYER_STATE_STOPPED && d > 0 && p >= d - 300;
	}
	bool failed() { return !player || InterlockedCompareExchange(&g_mf_cb->error, 0, 0) != 0; }
	void set_volume(int v) {
		if (!player) return;
		if (v < 0) v = 0;
		if (v > 100) v = 100;
		player->SetVolume((float)v / 100.0f);
	}
	void set_mute(bool m) { if (player) player->SetMute(m ? TRUE : FALSE); }
	bool set_rate(float r) { return player && SUCCEEDED(player->SetRate(r)); }
	void close() {
		if (player) { player->Stop(); player->Shutdown(); player->Release(); player = NULL; }
	}
};
// ---------------- libVLC 内核（动态加载，仅传核心选项） ----------------
typedef void* vlc_inst;
typedef void* vlc_media;
typedef void* vlc_player;
typedef vlc_inst   (*PFN_vlc_new)(int, const char* const*);
typedef void       (*PFN_vlc_release)(vlc_inst);
typedef vlc_media  (*PFN_vlc_media_new_path)(vlc_inst, const char*);
typedef void       (*PFN_vlc_media_release)(vlc_media);
typedef vlc_player (*PFN_vlc_media_player_new)(vlc_inst);
typedef void       (*PFN_vlc_media_player_release)(vlc_player);
typedef void       (*PFN_vlc_media_player_set_media)(vlc_player, vlc_media);
typedef void       (*PFN_vlc_media_player_set_hwnd)(vlc_player, void*);
typedef int        (*PFN_vlc_media_player_play)(vlc_player);
typedef void       (*PFN_vlc_media_player_stop)(vlc_player);
typedef int        (*PFN_vlc_media_player_set_pause)(vlc_player, int);
typedef long long  (*PFN_vlc_media_player_get_time)(vlc_player);
typedef long long  (*PFN_vlc_media_player_get_length)(vlc_player);
typedef int        (*PFN_vlc_media_player_set_time)(vlc_player, long long);
typedef int        (*PFN_vlc_media_player_get_state)(vlc_player);
typedef int        (*PFN_vlc_media_player_set_rate)(vlc_player, float);
typedef int        (*PFN_vlc_audio_set_volume)(vlc_player, int);
typedef int        (*PFN_vlc_audio_set_mute)(vlc_player, int);
typedef int        (*PFN_vlc_video_get_size)(vlc_player, unsigned*, unsigned*);
struct VlcApi {
	PFN_vlc_new vlc_new;
	PFN_vlc_release vlc_release;
	PFN_vlc_media_new_path vlc_media_new_path;
	PFN_vlc_media_release vlc_media_release;
	PFN_vlc_media_player_new vlc_media_player_new;
	PFN_vlc_media_player_release vlc_media_player_release;
	PFN_vlc_media_player_set_media vlc_media_player_set_media;
	PFN_vlc_media_player_set_hwnd vlc_media_player_set_hwnd;
	PFN_vlc_media_player_play vlc_media_player_play;
	PFN_vlc_media_player_stop vlc_media_player_stop;
	PFN_vlc_media_player_set_pause vlc_media_player_set_pause;
	PFN_vlc_media_player_get_time vlc_media_player_get_time;
	PFN_vlc_media_player_get_length vlc_media_player_get_length;
	PFN_vlc_media_player_set_time vlc_media_player_set_time;
	PFN_vlc_media_player_get_state vlc_media_player_get_state;
	PFN_vlc_media_player_set_rate vlc_media_player_set_rate;
	PFN_vlc_audio_set_volume vlc_audio_set_volume;
	PFN_vlc_audio_set_mute vlc_audio_set_mute;
	PFN_vlc_video_get_size vlc_video_get_size;
};
static HMODULE g_vlc_mod = NULL;
static bool g_vlc_inited = false;
static VlcApi g_vlc;
static string exe_dir() {
	char buf[MAX_PATH] = { 0 };
	GetModuleFileNameA(NULL, buf, MAX_PATH);
	string s(buf);
	size_t p = s.find_last_of("\\/");
	return (p == string::npos) ? string("") : s.substr(0, p);
}
static bool vlc_ensure() {
	if (g_vlc_inited) return g_vlc_mod != NULL;
	g_vlc_inited = true;
	string dir = exe_dir() + "\\vlc";
	string dll = dir + "\\libvlc.dll";
	if (GetFileAttributesA(dll.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
	string plug = dir + "\\plugins";
	SetEnvironmentVariableA("VLC_PLUGIN_PATH", plug.c_str());
	// 必须 LOAD_WITH_ALTERED_SEARCH_PATH，否则同目录的 libvlccore.dll 找不到
	g_vlc_mod = LoadLibraryExA(dll.c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
	if (!g_vlc_mod) return false;
	g_vlc.vlc_new = (PFN_vlc_new)GetProcAddress(g_vlc_mod, "libvlc_new");
	g_vlc.vlc_release = (PFN_vlc_release)GetProcAddress(g_vlc_mod, "libvlc_release");
	g_vlc.vlc_media_new_path = (PFN_vlc_media_new_path)GetProcAddress(g_vlc_mod, "libvlc_media_new_path");
	g_vlc.vlc_media_release = (PFN_vlc_media_release)GetProcAddress(g_vlc_mod, "libvlc_media_release");
	g_vlc.vlc_media_player_new = (PFN_vlc_media_player_new)GetProcAddress(g_vlc_mod, "libvlc_media_player_new");
	g_vlc.vlc_media_player_release = (PFN_vlc_media_player_release)GetProcAddress(g_vlc_mod, "libvlc_media_player_release");
	g_vlc.vlc_media_player_set_media = (PFN_vlc_media_player_set_media)GetProcAddress(g_vlc_mod, "libvlc_media_player_set_media");
	g_vlc.vlc_media_player_set_hwnd = (PFN_vlc_media_player_set_hwnd)GetProcAddress(g_vlc_mod, "libvlc_media_player_set_hwnd");
	g_vlc.vlc_media_player_play = (PFN_vlc_media_player_play)GetProcAddress(g_vlc_mod, "libvlc_media_player_play");
	g_vlc.vlc_media_player_stop = (PFN_vlc_media_player_stop)GetProcAddress(g_vlc_mod, "libvlc_media_player_stop");
	g_vlc.vlc_media_player_set_pause = (PFN_vlc_media_player_set_pause)GetProcAddress(g_vlc_mod, "libvlc_media_player_set_pause");
	g_vlc.vlc_media_player_get_time = (PFN_vlc_media_player_get_time)GetProcAddress(g_vlc_mod, "libvlc_media_player_get_time");
	g_vlc.vlc_media_player_get_length = (PFN_vlc_media_player_get_length)GetProcAddress(g_vlc_mod, "libvlc_media_player_get_length");
	g_vlc.vlc_media_player_set_time = (PFN_vlc_media_player_set_time)GetProcAddress(g_vlc_mod, "libvlc_media_player_set_time");
	g_vlc.vlc_media_player_get_state = (PFN_vlc_media_player_get_state)GetProcAddress(g_vlc_mod, "libvlc_media_player_get_state");
	g_vlc.vlc_media_player_set_rate = (PFN_vlc_media_player_set_rate)GetProcAddress(g_vlc_mod, "libvlc_media_player_set_rate");
	g_vlc.vlc_audio_set_volume = (PFN_vlc_audio_set_volume)GetProcAddress(g_vlc_mod, "libvlc_audio_set_volume");
	g_vlc.vlc_audio_set_mute = (PFN_vlc_audio_set_mute)GetProcAddress(g_vlc_mod, "libvlc_audio_set_mute");
	g_vlc.vlc_video_get_size = (PFN_vlc_video_get_size)GetProcAddress(g_vlc_mod, "libvlc_video_get_size");
	if (!g_vlc.vlc_new || !g_vlc.vlc_release || !g_vlc.vlc_media_new_path || !g_vlc.vlc_media_release ||
	    !g_vlc.vlc_media_player_new || !g_vlc.vlc_media_player_release || !g_vlc.vlc_media_player_set_media ||
	    !g_vlc.vlc_media_player_set_hwnd || !g_vlc.vlc_media_player_play || !g_vlc.vlc_media_player_stop ||
	    !g_vlc.vlc_media_player_set_pause || !g_vlc.vlc_media_player_get_time || !g_vlc.vlc_media_player_get_length ||
	    !g_vlc.vlc_media_player_set_time || !g_vlc.vlc_media_player_get_state || !g_vlc.vlc_media_player_set_rate ||
	    !g_vlc.vlc_audio_set_volume || !g_vlc.vlc_audio_set_mute) {
		FreeLibrary(g_vlc_mod);
		g_vlc_mod = NULL;
		return false;
	}
	return true;
}
struct VlcKernel : public IMediaKernel {
	vlc_inst inst;
	vlc_media media;
	vlc_player player;
	VlcKernel() : inst(NULL), media(NULL), player(NULL) {}
	~VlcKernel() { close(); }
	// 是否为 Vista / Win7（NT 6.x）：这些系统没有可用的 D3D11 画面输出，解码库会退到 DirectDraw，
	// 其硬件叠加层绕过系统合成，窗口模式下容易出现画面撕裂；此时显式指定 Direct3D9 输出。
	static bool is_legacy_windows() {
		static int cached = -1;
		if (cached < 0) {
			cached = 0;
			typedef LONG (WINAPI* PFN_RtlGetVersion)(PRTL_OSVERSIONINFOW);
			HMODULE nt = GetModuleHandleA("ntdll.dll");
			PFN_RtlGetVersion fn = nt ? (PFN_RtlGetVersion)GetProcAddress(nt, "RtlGetVersion") : NULL;
			RTL_OSVERSIONINFOW vi; ZeroMemory(&vi, sizeof(vi)); vi.dwOSVersionInfoSize = sizeof(vi);
			if (fn && fn(&vi) == 0 && vi.dwMajorVersion < 10 && vi.dwBuildNumber < 9200) cached = 1;
		}
		return cached == 1;
	}
	bool open(const string& path, HWND host) {
		if (!vlc_ensure()) return false;
		close();
		// 只能传核心选项：Qt 已裁掉，任何 --no-qt-* 都会让实例创建失败
		const char* args[6] = { "--no-video-title-show", "--no-osd", "--no-spu", "--vout=direct3d9", NULL, NULL };
		int nargs = is_legacy_windows() ? 4 : 3;
		inst = g_vlc.vlc_new(nargs, args);
		if (!inst) return false;
		media = g_vlc.vlc_media_new_path(inst, gbk_to_utf8(path).c_str());
		if (!media) { close(); return false; }
		player = g_vlc.vlc_media_player_new(inst);
		if (!player) { close(); return false; }
		// 关键顺序：set_hwnd 必须在 play 之前，否则 VLC 自建顶层窗口，嵌不进宿主
		if (host) g_vlc.vlc_media_player_set_hwnd(player, (void*)host);
		g_vlc.vlc_media_player_set_media(player, media);
		return true;
	}
	int st() { return player ? g_vlc.vlc_media_player_get_state(player) : 0; }
	void play()  { if (player) g_vlc.vlc_media_player_play(player); }
	void pause() { if (player) g_vlc.vlc_media_player_set_pause(player, 1); }
	void stop()  { if (player) g_vlc.vlc_media_player_stop(player); }
	bool seek_ms(long long ms) { return player && g_vlc.vlc_media_player_set_time(player, ms) == 0; }
	long long pos_ms() { return player ? g_vlc.vlc_media_player_get_time(player) : -1; }
	long long dur_ms() { return player ? g_vlc.vlc_media_player_get_length(player) : -1; }
	bool playing() { return st() == 3; }
	bool paused()  { return st() == 4; }
	bool ended()   { return st() == 6; }
	bool failed()  { return st() == 7; }
	void set_volume(int v) {
		if (!player) return;
		if (v < 0) v = 0;
		if (v > 100) v = 100;
		g_vlc.vlc_audio_set_volume(player, v);
	}
	void set_mute(bool m) { if (player) g_vlc.vlc_audio_set_mute(player, m ? 1 : 0); }
	bool set_rate(float r) { return player && g_vlc.vlc_media_player_set_rate(player, r) == 0; }
	void close() {
		if (player) { g_vlc.vlc_media_player_stop(player); g_vlc.vlc_media_player_release(player); player = NULL; }
		if (media)  { g_vlc.vlc_media_release(media); media = NULL; }
		if (inst)   { g_vlc.vlc_release(inst); inst = NULL; }
	}
};
// ==================== v9.0.2 M2 视频气泡首帧缩略图卡片 ====================
bool msg_is_video(const GroupMessage& m) {
    if (m.is_system) return false;
    if (!m.media_file.empty() && media_kind(m.media_file) == 2) return true;
    if (m.content.compare(0, 4, "[视频]") == 0) return true;
    return false;
}
void video_card_size(int client_w, int& card_w, int& card_h) {
    int avail = client_w - GRP_AVATAR_SIZE - 18 - 2 * GRP_PADDING - 10;
    card_w = SC(200);
    if (avail < card_w) card_w = avail;
    if (card_w < SC(140)) card_w = SC(140);
    card_h = card_w * 9 / 16;
}
static string video_thumb_dir() { return save_folder + "thumbs\\"; }
// v9.0.2 M5: 缩略图缓存 LRU 清理（按最后写入时间升序删最旧，直到总大小 <= max_mb；返回释放字节）
static long long cleanup_video_thumbs(long long max_mb) {
    string dir = video_thumb_dir();
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "*.jpg").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    struct ThumbItem { string path; ULONGLONG wt; long long size; };
    vector<ThumbItem> items;
    long long total = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        ULARGE_INTEGER li; li.LowPart = fd.ftLastWriteTime.dwLowDateTime; li.HighPart = fd.ftLastWriteTime.dwHighDateTime;
        LARGE_INTEGER sz; sz.LowPart = fd.nFileSizeLow; sz.HighPart = fd.nFileSizeHigh;
        ThumbItem it; it.path = dir + fd.cFileName; it.wt = li.QuadPart; it.size = sz.QuadPart;
        items.push_back(it); total += it.size;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    long long limit = max_mb * 1024LL * 1024, freed = 0;
    if (total > limit) {
        sort(items.begin(), items.end(), [](const ThumbItem& a, const ThumbItem& b) { return a.wt < b.wt; });
        for (size_t i = 0; i < items.size() && total > limit; ++i) {
            if (DeleteFileA(items[i].path.c_str())) { total -= items[i].size; freed += items[i].size; }
        }
    }
    return freed;
}
static string video_thumb_path_for(const GroupMessage& m) {
    string key = !m.media_file.empty() ? m.media_file : m.msg_id;
    if (key.empty()) key = m.content;
    unsigned int h = 2166136261u;
    for (size_t i = 0; i < key.size(); ++i) { h ^= (unsigned char)key[i]; h *= 16777619u; }
    char name[40]; snprintf(name, sizeof(name), "%08x.jpg", h);
    return video_thumb_dir() + name;
}
static string video_fmt_size(long long bytes) {
    if (bytes < 0) return "";
    char b[32];
    if (bytes >= 1024LL * 1024 * 1024) snprintf(b, sizeof(b), "%.2f GB", bytes / 1024.0 / 1024 / 1024);
    else if (bytes >= 1024LL * 1024) snprintf(b, sizeof(b), "%.1f MB", bytes / 1024.0 / 1024);
    else if (bytes >= 1024) snprintf(b, sizeof(b), "%.0f KB", bytes / 1024.0);
    else snprintf(b, sizeof(b), "%lld B", bytes);
    return string(b);
}
// ---- 串行后台抓帧队列（单工作线程，避免并发占 CPU） ----
struct ThumbTask { string msg_id, video_path, out_path; };
static CRITICAL_SECTION g_thumb_cs;
static bool g_thumb_cs_init = false;
static std::deque<ThumbTask> g_thumb_queue;
static HANDLE g_thumb_wake = NULL;
static bool g_thumb_worker_started = false;
static void thumb_ensure_cs() { if (!g_thumb_cs_init) { InitializeCriticalSection(&g_thumb_cs); g_thumb_cs_init = true; } }
static HWND g_thumb_host = NULL;
static LRESULT CALLBACK ThumbHostProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) { return DefWindowProcA(h, msg, wp, lp); }
static bool thumb_save_jpg(HBITMAP bmp, int w, int h, const string& out) {
    if (!bmp || w <= 0 || h <= 0) return false;
    gdiplus_begin();
    GP::Bitmap* bm = GP::Bitmap::FromHBITMAP(bmp, NULL);
    if (!bm) return false;
    CLSID clsid; ZeroMemory(&clsid, sizeof(clsid));
    UINT n = 0, sz = 0;
    if (Gdiplus::GetImageEncodersSize(&n, &sz) == GP::Ok && sz > 0) {
        BYTE* buf = new BYTE[sz];
        if (Gdiplus::GetImageEncoders(n, sz, (Gdiplus::ImageCodecInfo*)buf) == GP::Ok) {
            for (UINT i = 0; i < n; ++i) {
                Gdiplus::ImageCodecInfo* ci = &((Gdiplus::ImageCodecInfo*)buf)[i];
                if (wcscmp(ci->MimeType, L"image/jpeg") == 0) { clsid = ci->Clsid; break; }
            }
        }
        delete[] buf;
    }
    bool ok = false;
    if (clsid.Data1) {
        wstring wout = to_wide_path(out);
        ok = (bm->Save(wout.c_str(), &clsid, NULL) == GP::Ok);
    }
    delete bm;
    return ok;
}
// 屏外宿主 + VLC 播放 + PrintWindow 抓首帧；任何失败返回 false（UI 降级占位）
static bool generate_video_thumb(const string& video_path, const string& out_path) {
    if (GetFileAttributesA(video_path.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    if (!vlc_ensure()) return false;
    CreateDirectoryA(video_thumb_dir().c_str(), NULL);
    const int TW = 320, TH = 180;
    static bool reg = false;
    if (!reg) {
        WNDCLASSA wc = {}; wc.lpfnWndProc = ThumbHostProc; wc.hInstance = GetModuleHandleA(NULL);
        wc.lpszClassName = "LcThumbHostV902"; RegisterClassA(&wc); reg = true;
    }
    HWND host = CreateWindowExA(0, "LcThumbHostV902", "", WS_POPUP, -32000, -32000, TW, TH, NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (!host) return false;
    ShowWindow(host, SW_SHOWNOACTIVATE);
    UpdateWindow(host);
    bool ok = false;
    vlc_inst inst = NULL; vlc_media media = NULL; vlc_player player = NULL;
    HDC hdc = NULL; HBITMAP bmp = NULL; HDC memdc = NULL;
    try {
        const char* args[4] = { "--no-audio", "--no-video-title-show", "--no-osd", "--no-spu" };
        inst = g_vlc.vlc_new(4, args);
        if (!inst) goto done;
        media = g_vlc.vlc_media_new_path(inst, gbk_to_utf8(video_path).c_str());
        if (!media) goto done;
        player = g_vlc.vlc_media_player_new(inst);
        if (!player) goto done;
        g_vlc.vlc_media_player_set_hwnd(player, (void*)host);
        g_vlc.vlc_media_player_set_media(player, media);
        if (g_vlc.vlc_media_player_play(player) != 0) goto done;
        DWORD t0 = GetTickCount();
        bool framed = false;
        while (GetTickCount() - t0 < 7000) {
            Sleep(120);
            int st = g_vlc.vlc_media_player_get_state(player);
            if (st == 7) break;
            unsigned vw = 0, vh = 0;
            bool size_ok = g_vlc.vlc_video_get_size && g_vlc.vlc_video_get_size(player, &vw, &vh) == 0 && vw > 0 && vh > 0;
            if (size_ok) {
                long long dur = g_vlc.vlc_media_player_get_length(player);
                if (dur > 2000) g_vlc.vlc_media_player_set_time(player, 1000);
                Sleep(450);
                framed = true; break;
            }
            if (st == 3 && GetTickCount() - t0 > 1300) { framed = true; break; }
        }
        if (!framed) goto done;
        RECT rc; GetClientRect(host, &rc);
        int w = rc.right - rc.left, h = rc.bottom - rc.top;
        if (w <= 0 || h <= 0) { w = TW; h = TH; }
        hdc = GetDC(host);
        memdc = CreateCompatibleDC(hdc);
        bmp = CreateCompatibleBitmap(hdc, w, h);
        HGDIOBJ old = SelectObject(memdc, bmp);
        BOOL pw = PrintWindow(host, memdc, 2 /*PW_RENDERFULLCONTENT*/);
        SelectObject(memdc, old);
        if (pw) ok = thumb_save_jpg(bmp, w, h, out_path);
    } catch (...) { ok = false; }
done:
    if (bmp) DeleteObject(bmp);
    if (memdc) DeleteDC(memdc);
    if (hdc) ReleaseDC(host, hdc);
    if (player) { g_vlc.vlc_media_player_stop(player); g_vlc.vlc_media_player_release(player); }
    if (media) g_vlc.vlc_media_release(media);
    if (inst) g_vlc.vlc_release(inst);
    DestroyWindow(host);
    return ok;
}
static DWORD WINAPI thumb_worker(LPVOID) {
    for (;;) {
        WaitForSingleObject(g_thumb_wake, INFINITE);
        for (;;) {
            ThumbTask t;
            thumb_ensure_cs();
            EnterCriticalSection(&g_thumb_cs);
            if (g_thumb_queue.empty()) { LeaveCriticalSection(&g_thumb_cs); break; }
            t = g_thumb_queue.front(); g_thumb_queue.pop_front();
            LeaveCriticalSection(&g_thumb_cs);
            bool ok = generate_video_thumb(t.video_path, t.out_path);
            (void)ok;
            if (g_group_canvas && IsWindow(g_group_canvas)) PostMessageA(g_group_canvas, WM_USER + 120, 0, 0);
        }
    }
    return 0;
}
void ensure_video_thumb(GroupMessage& m) {
    if (!msg_is_video(m)) return;
    if (m.thumb_state == 2 || m.thumb_state == 1) return;
    string p = media_lookup(m.media_file);
    if (p.empty()) { m.thumb_state = 3; return; }
    if (m.file_size < 0) {
        WIN32_FILE_ATTRIBUTE_DATA fad;
        if (GetFileAttributesExA(p.c_str(), GetFileExInfoStandard, &fad)) {
            LARGE_INTEGER li; li.HighPart = fad.nFileSizeHigh; li.LowPart = fad.nFileSizeLow; m.file_size = li.QuadPart;
        }
    }
    string out = video_thumb_path_for(m);
    if (GetFileAttributesA(out.c_str()) != INVALID_FILE_ATTRIBUTES) { m.thumb_path = out; m.thumb_state = 2; return; }
    m.thumb_state = 1;
    thumb_ensure_cs();
    if (!g_thumb_wake) g_thumb_wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!g_thumb_worker_started) {
        g_thumb_worker_started = true;
        HANDLE ht = CreateThread(NULL, 0, thumb_worker, NULL, 0, NULL);
        if (ht) CloseHandle(ht);
    }
    ThumbTask t; t.msg_id = m.msg_id; t.video_path = p; t.out_path = out;
    EnterCriticalSection(&g_thumb_cs);
    g_thumb_queue.push_back(t);
    LeaveCriticalSection(&g_thumb_cs);
    SetEvent(g_thumb_wake);
    static long long s_thumb_clean_cnt = 0;
    if ((++s_thumb_clean_cnt % 120) == 0) { thread([]() { cleanup_video_thumbs(500); }).detach(); }
}
void video_thumb_notify() {
    if (!g_group_canvas) return;
    for (auto& m : g_group_messages) {
        if (m.thumb_state != 1) continue;
        string out = video_thumb_path_for(m);
        if (GetFileAttributesA(out.c_str()) != INVALID_FILE_ATTRIBUTES) { m.thumb_path = out; m.thumb_state = 2; }
        else m.thumb_state = 3;
    }
    InvalidateRect(g_group_canvas, NULL, FALSE);
}
// 视频卡片热区（相对气泡内容区），整卡可点
int video_card_hit(const GroupMessage& m, int client_w, int cx, int cy) {
    int cw = 0, ch = 0; video_card_size(client_w, cw, ch);
    int avatar_x = m.is_self ? (client_w - GRP_AVATAR_SIZE - 10) : 10;
    int bubble_w = cw + 2 * GRP_PADDING;
    int bubble_x = m.is_self ? (avatar_x - 8 - bubble_w) : (GRP_AVATAR_SIZE + 18);
    if (m.is_self && bubble_x < GRP_AVATAR_SIZE + 20) bubble_x = GRP_AVATAR_SIZE + 20;
    int top = m.y - g_group_scroll_y;
    int fs = current_font_size - 4;
    int cy0 = top + (fs + 6) + 2;
    int x0 = bubble_x + GRP_PADDING;
    if (cx >= x0 && cx <= x0 + cw && cy >= cy0 && cy <= cy0 + ch) return 1;
    return 0;
}
void draw_video_card(HDC hdc, GroupMessage& m, int x, int y, int w, int h, bool is_self) {
    ensure_video_thumb(m);
    bool has_thumb = (m.thumb_state == 2 && !m.thumb_path.empty() && GetFileAttributesA(m.thumb_path.c_str()) != INVALID_FILE_ATTRIBUTES);
    COLORREF card_bg = (current_theme == 0) ? RGB(28, 32, 40) : RGB(228, 231, 237);
    draw_round_rect(hdc, x, y, w, h, 8, card_bg, CLR_INVALID, true);
    // 缩略图（GDI+ 圆角裁剪绘制）
    if (has_thumb) {
        gdiplus_begin();
        GP::Image* im = GP::Image::FromFile(to_wide_path(m.thumb_path).c_str());
        if (im && im->GetLastStatus() == GP::Ok && im->GetWidth() > 0) {
            GP::Graphics g(hdc);
            g.SetInterpolationMode(GP::InterpolationModeHighQualityBicubic);
            GP::GraphicsPath path;
            int r = 8;
            path.AddArc(x, y, r * 2, r * 2, 180, 90);
            path.AddArc(x + w - r * 2, y, r * 2, r * 2, 270, 90);
            path.AddArc(x + w - r * 2, y + h - r * 2, r * 2, r * 2, 0, 90);
            path.AddArc(x, y + h - r * 2, r * 2, r * 2, 90, 90);
            path.CloseFigure();
            g.SetClip(&path);
            g.DrawImage(im, x, y, w, h);
            g.ResetClip();
        }
        if (im) delete im;
    } else {
        // 占位：中央播放钮由下方统一绘制，底部显示文件名 / 生成状态
        string fn = m.media_file;
        if (fn.empty()) { fn = m.content; size_t ps = fn.find_last_of("\\/"); if (ps != string::npos) fn = fn.substr(ps + 1); }
        HFONT ff = CreateFontA(SC(10), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        HFONT of2 = (HFONT)SelectObject(hdc, ff);
        SetTextColor(hdc, (current_theme == 0) ? RGB(165, 175, 190) : RGB(105, 115, 130));
        SetBkMode(hdc, TRANSPARENT);
        string label = (m.thumb_state == 1 ? "缩略图生成中… " : "") + fn;
        RECT fr = { x + SC(8), y + h - SC(20), x + w - SC(8), y + h - SC(5) };
        DrawTextA(hdc, label.c_str(), -1, &fr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(hdc, of2); DeleteObject(ff);
    }
    // 中央半透明播放钮
    int br = SC(20), bcx = x + w / 2, bcy = y + h / 2;
    HBRUSH pb = CreateSolidBrush(RGB(0, 0, 0));
    HPEN pn = (HPEN)GetStockObject(NULL_PEN);
    HBRUSH ob = (HBRUSH)SelectObject(hdc, pb); HPEN op = (HPEN)SelectObject(hdc, pn);
    // 半透明圆用 GDI+ 画
    {
        gdiplus_begin();
        GP::Graphics g(hdc);
        GP::SolidBrush ov(GP::Color(150, 0, 0, 0));
        g.FillEllipse(&ov, (GP::REAL)(bcx - br), (GP::REAL)(bcy - br), (GP::REAL)(br * 2), (GP::REAL)(br * 2));
        GP::SolidBrush wb(GP::Color(235, 255, 255, 255));
        GP::PointF tri[3] = { GP::PointF((GP::REAL)(bcx - br * 0.32), (GP::REAL)(bcy - br * 0.42)), GP::PointF((GP::REAL)(bcx - br * 0.32), (GP::REAL)(bcy + br * 0.42)), GP::PointF((GP::REAL)(bcx + br * 0.42), (GP::REAL)bcy) };
        g.FillPolygon(&wb, tri, 3);
    }
    SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pb);
    // 右下大小角标
    string sz = video_fmt_size(m.file_size);
    if (!sz.empty()) {
        HFONT sf = CreateFontA(SC(10), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        HFONT oldf = (HFONT)SelectObject(hdc, sf);
        SIZE ts; GetTextExtentPoint32A(hdc, sz.c_str(), (int)sz.size(), &ts);
        int pad = SC(6), bw = ts.cx + pad * 2, bh = SC(16);
        int bx = x + w - bw - SC(6), by = y + h - bh - SC(6);
        HBRUSH tag = CreateSolidBrush(RGB(0, 0, 0));
        HBRUSH ot = (HBRUSH)SelectObject(hdc, tag);
        HPEN np2 = (HPEN)GetStockObject(NULL_PEN); HPEN op2 = (HPEN)SelectObject(hdc, np2);
        RoundRect(hdc, bx, by, bx + bw, by + bh, SC(8), SC(8));
        SelectObject(hdc, ot); SelectObject(hdc, op2); DeleteObject(tag);
        SetTextColor(hdc, RGB(255, 255, 255)); SetBkMode(hdc, TRANSPARENT);
        RECT tr = { bx, by, bx + bw, by + bh };
        DrawTextA(hdc, sz.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, oldf); DeleteObject(sf);
    }
}
// ---------------- 播放窗 ----------------
struct MpState {
	HWND h, host;
	IMediaKernel* kern;
	bool is_video;
	string path, name;
	wstring wname;
	int cw, ch;
	int hot, pressed;
	bool seeking;
	double seek_ratio;
	int vol;
	bool muted;
	int vol_apply_left;
	int speed_idx;
	bool playing, paused, ended, failed;
	bool fail_notified;
	long long pos, dur;
};
static MpState* g_mp = NULL;
// 按钮下标：0 播放/暂停 1 停止 2 倍速 3 静音 4 音量滑条 5 进度条(不占按钮位) 6 系统播放器 7 关闭
static void mp_layout(MpState* s, int cw, int ch, RECT* area, RECT* bar, RECT* host, GP::RectF* btn) {
	int tb = SC(MP_TB), cb = SC(MP_CB);
	area->left = 0; area->top = tb; area->right = cw; area->bottom = ch - cb;
	if (area->bottom < area->top + SC(60)) area->bottom = area->top + SC(60);
	*host = *area;
	// 视频宿主四周内缩一点，露出深色卡片底，避免画面硬贴窗口边缘、留白处露出 STATIC 浅灰底
	int inset = SC(8);
	host->left += inset; host->top += inset; host->right -= inset; host->bottom -= inset;
	if (host->right < host->left + SC(40) || host->bottom < host->top + SC(40)) { *host = *area; }
	int y0 = ch - cb;
	bar->left = SC(18); bar->right = cw - SC(18); bar->top = y0 + SC(14); bar->bottom = bar->top + SC(6);
	if (bar->right < bar->left + SC(60)) bar->right = bar->left + SC(60);
	int by = y0 + SC(44), bh = SC(32);
	int ws[MP_BTN_N] = { SC(46), SC(46), SC(76), SC(56), SC(140), 0, SC(118) };
	int x = SC(18);
	for (int i = 0; i < MP_BTN_N; i++) {
		if (i == 5) { btn[i] = GP::RectF(0, 0, 0, 0); continue; }
		if (i == 6) {
			btn[i] = GP::RectF((float)(cw - SC(18) - ws[6]), (float)by, (float)ws[6], (float)bh);
			continue;
		}
		btn[i] = GP::RectF((float)x, (float)by, (float)ws[i], (float)bh);
		x += ws[i] + SC(10);
	}
	(void)s;
}
static GP::RectF mp_close_rect(MpState* s) {
	return GP::RectF((float)(s->cw - SC(14) - SC(34)), (float)SC(7), (float)SC(34), (float)SC(30));
}
static int mp_hit(MpState* s, POINT pt) {
	RECT area, bar, host;
	GP::RectF btn[MP_BTN_N];
	mp_layout(s, s->cw, s->ch, &area, &bar, &host, btn);
	if (pt.y < SC(MP_TB)) {
		GP::RectF cr = mp_close_rect(s);
		if (pt.x >= cr.X && pt.x <= cr.X + cr.Width && pt.y >= cr.Y && pt.y <= cr.Y + cr.Height) return 7;
		return -1;
	}
	if (pt.x >= bar.left && pt.x <= bar.right && pt.y >= bar.top - SC(8) && pt.y <= bar.bottom + SC(8)) return 5;
	for (int i = 0; i < MP_BTN_N; i++) {
		if (i == 5) continue;
		if (pt.x >= btn[i].X && pt.x <= btn[i].X + btn[i].Width &&
		    pt.y >= btn[i].Y && pt.y <= btn[i].Y + btn[i].Height) return i;
	}
	return -1;
}
static void mp_bar_ratio(MpState* s, int x) {
	RECT area, bar, host;
	GP::RectF btn[MP_BTN_N];
	mp_layout(s, s->cw, s->ch, &area, &bar, &host, btn);
	double r = 0;
	if (bar.right > bar.left) r = (double)(x - bar.left) / (double)(bar.right - bar.left);
	if (r < 0) r = 0;
	if (r > 1) r = 1;
	s->seek_ratio = r;
}
static void mp_vol_from_x(MpState* s, int x) {
	RECT area, bar, host;
	GP::RectF btn[MP_BTN_N];
	mp_layout(s, s->cw, s->ch, &area, &bar, &host, btn);
	GP::RectF r = btn[4];
	double v = 0;
	if (r.Width > 1) v = ((double)x - r.X) / r.Width;
	if (v < 0) v = 0;
	if (v > 1) v = 1;
	s->vol = (int)(v * 100 + 0.5);
	s->muted = false;
	if (s->kern) { s->kern->set_volume(s->vol); s->kern->set_mute(false); } g_play_volume = s->vol; save_config();
}
static void mp_poll(MpState* s) {
	if (!s || !s->kern) return;
	s->playing = s->kern->playing();
	s->paused = s->kern->paused();
	s->ended = s->kern->ended();
	s->failed = s->kern->failed();
	s->pos = s->kern->pos_ms();
	s->dur = s->kern->dur_ms();
	if (s->pos < 0) s->pos = 0;
	if (s->dur < 0) s->dur = 0;
	if (s->failed && !s->fail_notified) {
		s->fail_notified = true;
		notice(g_hwnd, "视频播放", "内置播放器无法播放该视频（编码可能不支持，或文件已损坏）。\n可点右下角“系统播放器”用外部播放器打开。", NOTICE_WARN);
	}
	// VLC 的音量接口挂在音频输出上，起播瞬间输出还没建好，开头几次轮询补设一遍
	if (s->vol_apply_left > 0) {
		s->vol_apply_left--;
		s->kern->set_volume(s->vol);
		s->kern->set_mute(s->muted);
	}
}
static void mp_update_title(MpState* s) {
	if (!s || !s->h || !IsWindow(s->h)) return;
	wchar_t t[600];
	StringCchPrintfW(t, 600, WF("%s · %s"), WF(s->is_video ? "视频播放" : "音频播放"), s->wname.c_str());
	SetWindowTextW(s->h, t);
}
// ==================== v9.0.3 P1 一起看：播放器同步引擎（主线程，200ms 定时器调用）====================
static DWORD g_wt_last_hb = 0;
static bool g_wt_have = false;
static bool g_wt_last_playing = false;
static long long g_wt_last_pos = 0;
static float g_wt_last_rate = 1.0f;
static int g_wt_last_vol = -1;
static int g_wt_seek_confirm = 0;
static void watch_player_tick() {
    if (!g_watch.active || !g_mp || !g_mp->kern || !g_mp->h || !IsWindow(g_mp->h)) return;
    // 仅当当前播放源属于本一起看会话（按文件名匹配），避免误控普通播放窗
    if (!g_watch.file_id.empty() && g_mp->name != g_watch.file_id && g_mp->name != g_watch.name) return;
    if (g_watch.is_host) {
        bool playing = g_mp->playing;
        long long pos = g_mp->pos;
        float rate = k_mp_speeds[g_mp->speed_idx];
        int vol = g_mp->vol;
        if (g_wt_have) {
            if (playing != g_wt_last_playing) watch_host_report(playing ? "play" : "pause", pos, 0.0f, 0.0f);
            if (fabs(rate - g_wt_last_rate) > 0.01f) watch_host_report("rate", 0, rate, 0.0f);
            if (vol != g_wt_last_vol) watch_host_report("volume", 0, 0.0f, (float)vol / 100.0f);
            // 拖动进度条：播放中按预期推进，偏差突增且非播放/暂停切换 => seek
            long long expect = g_wt_last_pos + (g_wt_last_playing ? 200 : 0);
            long long diff = pos - expect; if (diff < 0) diff = -diff;
            if (diff > 1200 && playing == g_wt_last_playing) watch_host_report("seek", pos, 0.0f, 0.0f);
        }
        DWORD now = GetTickCount();
        if (now - g_wt_last_hb >= 1000) {
            g_wt_last_hb = now;
            g_watch.pos_ms = pos; g_watch.playing = playing; g_watch.rate = rate; g_watch.volume = (float)vol / 100.0f;
            g_watch.seq++;
            string st = LC_TAG_WATCH_STATE + g_watch.room + "|" + g_watch.host + "|" + (playing ? "1" : "0") + "|"
                      + to_string(pos) + "|" + to_string(rate) + "|" + to_string((float)vol / 100.0f) + "|"
                      + to_string(g_watch.seq) + "|" + to_string((long long)time(0));
            send_msg(st);
        }
        g_wt_last_playing = playing; g_wt_last_pos = pos; g_wt_last_rate = rate; g_wt_last_vol = vol; g_wt_have = true;
    } else if (g_watch.joined) {
        // 加入者跟随房主
        if (g_mp->playing != g_watch.playing) {
            if (g_watch.playing) { if (g_mp->ended) g_mp->kern->seek_ms(0); g_mp->kern->play(); }
            else g_mp->kern->pause();
        }
        int want_vol = (int)(g_watch.volume * 100.0f + 0.5f);
        if (want_vol >= 0 && abs(g_mp->vol - want_vol) > 3) { g_mp->vol = want_vol; g_mp->kern->set_volume(want_vol); }
        // 位置校准：播放中按基准时间外推，暂停时直接用房主位置
        long long target = g_watch.pos_ms;
        if (g_watch.playing && g_watch_sync_tick > 0) target = g_watch.pos_ms + (long long)(GetTickCount() - g_watch_sync_tick);
        long long diff = g_mp->pos - target; if (diff < 0) diff = -diff;
        if (diff > 500) {
            g_wt_seek_confirm++;
            if (g_wt_seek_confirm >= 2) { g_mp->kern->seek_ms(target); g_wt_seek_confirm = 0; }
        } else g_wt_seek_confirm = 0;
    }
}
// 播放器关闭：房主发 END，加入者发 LEAVE
static void watch_on_player_closed() {
    if (!g_watch.active) return;
    if (g_watch.is_host) send_msg(LC_TAG_WATCH_END + g_watch.room + "|" + g_watch.host + "|host_close");
    else if (g_watch.joined) send_msg(LC_TAG_WATCH_LEAVE + g_watch.room + "|" + my_nickname);
    g_watch.active = false; g_watch.joined = false; g_watch.is_host = false;
    g_watch_join_opening = false; g_wt_have = false; g_wt_seek_confirm = 0; g_wt_last_hb = 0;
}
static void mp_action(MpState* s, int idx) {
	if (idx == 7) { PostMessageA(s->h, WM_CLOSE, 0, 0); return; }
	if (idx == 6) { open_with_shell(s->path); return; }
	if (!s->kern) return;
	switch (idx) {
	case 0:
		if (s->playing) s->kern->pause();
		else {
			if (s->ended) s->kern->seek_ms(0);
			s->kern->play();
		}
		break;
	case 1: s->kern->stop(); break;
	case 2:
		s->speed_idx = (s->speed_idx + 1) % 5;
		s->kern->set_rate(k_mp_speeds[s->speed_idx]); g_play_rate = k_mp_speeds[s->speed_idx]; save_config();
		break;
	case 3:
		s->muted = !s->muted;
		s->kern->set_mute(s->muted);
		break;
	default: break;
	}
	mp_poll(s);
}
static void mp_paint(HWND h) {
	if (!g_mp) return;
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
		RECT area, bar, host;
		GP::RectF btn[MP_BTN_N];
		mp_layout(g_mp, w, hgt, &area, &bar, &host, btn);
		GP::SolidBrush bgb(gc(tv_body()));
		g.FillRectangle(&bgb, 0, 0, w, hgt);
		// 标题栏
		GP::SolidBrush tbg(gc(tv_bar()));
		g.FillRectangle(&tbg, 0, 0, w, SC(MP_TB));
		GP::RectF cr = mp_close_rect(g_mp);
		GP::RectF tr((float)SC(16), 0, (float)SC(72), (float)SC(MP_TB));
		gp_text(g, W8(g_mp->is_video ? "视频播放" : "音频播放"), tr, SC(13), gc(tv_barfg()), true, 0, false);
		float tx = SC(16) + (float)SC(13) * 4.4f;
		gp_text(g, g_mp->wname, GP::RectF(tx, 0, (float)(cr.X - tx - SC(10)), (float)SC(MP_TB)),
		        SC(12), gc(tv_onbar(58)), false, 0, true);
		{
			bool hot = (g_mp->hot == 7), press = (g_mp->pressed == 7);
			if (hot || press) gp_round(g, cr, (float)SC(6), gc(RGB(211, 66, 71)), gc(0, 0), false);
			else tv_glyph_bg(g, cr, false, false);
			gp_icon_close(g, cr, gc(RGB(255, 255, 255), 240));
		}
		// 内容区：视频区交给 VLC 子窗口自己画，音频在这里画音符
		if (g_mp->is_video) {
			// 视频宿主内缩后，四周环带填深色卡片底（宿主自身也是黑底，留白为标准黑边）
			GP::SolidBrush vb(gc(RGB(12, 13, 16), 255));
			g.FillRectangle(&vb, (float)area.left, (float)area.top,
				(float)(area.right - area.left), (float)(area.bottom - area.top));
		}
		if (!g_mp->is_video) {
			float cx = (float)(area.left + area.right) / 2, cy = (float)(area.top + area.bottom) / 2;
			GP::RectF nr(cx - (float)SC(60), cy - (float)SC(100), (float)SC(120), (float)SC(120));
			gp_icon_note(g, nr, gc(tv_muted(), 190));
			GP::RectF cap(0, cy + (float)SC(34), (float)w, (float)SC(26));
			gp_text(g, g_mp->wname, cap, SC(13), gc(tv_text()), false, 1, true);
			const char* msg = g_mp->failed ? "播放失败" : (g_mp->ended ? "播放结束"
			                  : (g_mp->playing ? "正在播放" : (g_mp->paused ? "已暂停" : "已停止")));
			GP::RectF st(0, cy + (float)SC(60), (float)w, (float)SC(22));
			gp_text(g, W8(msg), st, SC(11), gc(g_mp->failed ? RGB(214, 64, 64) : tv_muted()), false, 1, false);
		}
		// 控制条
		int y0 = hgt - SC(MP_CB);
		GP::SolidBrush cbgb(gc(tv_panel()));
		g.FillRectangle(&cbgb, 0, y0, w, SC(MP_CB));
		GP::Pen ln(gc(tv_line(), 255), 1.0f);
		g.DrawLine(&ln, 0.0f, (float)y0, (float)w, (float)y0);
		// 进度条
		{
			GP::RectF track((float)bar.left, (float)bar.top, (float)(bar.right - bar.left), (float)(bar.bottom - bar.top));
			gp_round(g, track, (float)SC(3), gc(tv_mix(tv_text(), tv_panel(), 14)), gc(0, 0), false);
			double ratio = 0;
			if (g_mp->seeking) ratio = g_mp->seek_ratio;
			else if (g_mp->dur > 0) ratio = (double)g_mp->pos / (double)g_mp->dur;
			if (ratio < 0) ratio = 0;
			if (ratio > 1) ratio = 1;
			if (ratio > 0) {
				GP::RectF fill(track.X, track.Y, (float)(track.Width * ratio), track.Height);
				gp_round(g, fill, (float)SC(3), gc(tv_accent()), gc(0, 0), false);
			}
			GP::SolidBrush kb(gc((g_mp->hot == 5 || g_mp->seeking) ? tv_accent() : tv_muted()));
			g.FillEllipse(&kb, (float)(track.X + track.Width * ratio - SC(6)), (float)(track.Y - SC(3)),
			              (float)SC(12), (float)(track.Height + SC(6)));
			wchar_t cur[32], tot[32];
			long long show_pos = g_mp->seeking ? (long long)(g_mp->dur * g_mp->seek_ratio) : g_mp->pos;
			mp_fmt_time(show_pos / 1000.0, cur, 32);
			mp_fmt_time(g_mp->dur / 1000.0, tot, 32);
			GP::RectF tl((float)bar.left, (float)(bar.bottom + SC(4)), (float)SC(140), (float)SC(18));
			gp_text(g, cur, tl, SC(11), gc(tv_muted()), false, 0, false);
			GP::RectF trr((float)(bar.right - SC(140)), (float)(bar.bottom + SC(4)), (float)SC(140), (float)SC(18));
			gp_text(g, tot, trr, SC(11), gc(tv_muted()), false, 2, false);
		}
		// 按钮
		for (int i = 0; i < MP_BTN_N; i++) {
			if (i == 5) continue;
			bool hot = (g_mp->hot == i), press = (g_mp->pressed == i);
			if (i == 4) {
				GP::RectF r = btn[i];
				GP::RectF track(r.X, r.Y + r.Height / 2 - (float)SC(2), r.Width, (float)SC(4));
				gp_round(g, track, (float)SC(2), gc(tv_mix(tv_text(), tv_panel(), 14)), gc(0, 0), false);
				double vr = g_mp->muted ? 0 : (double)g_mp->vol / 100.0;
				if (vr > 0) {
					GP::RectF fill(track.X, track.Y, (float)(track.Width * vr), track.Height);
					gp_round(g, fill, (float)SC(2), gc(tv_accent()), gc(0, 0), false);
				}
				GP::SolidBrush kb(gc(hot ? tv_accent() : tv_muted()));
				g.FillEllipse(&kb, (float)(track.X + track.Width * vr - SC(6)), (float)(track.Y - SC(4)),
				              (float)SC(12), (float)SC(12));
				continue;
			}
			if (i == 6) {
				gp_btn_bg(g, btn[i], hot, press, false);
				gp_text(g, W8("系统播放器"), btn[i], SC(11), gc(tv_text(), 235), false, 1, false);
				continue;
			}
			gp_btn_bg(g, btn[i], hot, press, false);
			GP::Color ic = gc(tv_text(), 235);
			if (i == 0) {
				if (g_mp->playing) gp_icon_pause(g, btn[i], ic);
				else gp_icon_play(g, btn[i], ic);
			} else if (i == 1) {
				gp_icon_stop(g, btn[i], ic);
			} else if (i == 2) {
				gp_text(g, W8(k_mp_speed_lbl[g_mp->speed_idx]), btn[i], SC(11), gc(tv_text()), false, 1, false);
			} else if (i == 3) {
				gp_text(g, W8(g_mp->muted ? "静音" : "音量"), btn[i], SC(11),
				        gc(g_mp->muted ? tv_accent() : tv_text()), g_mp->muted, 1, false);
			}
		}
	}
	BitBlt(hdc, 0, 0, w, hgt, mem, 0, 0, SRCCOPY);
	SelectObject(mem, oldb);
	DeleteObject(bmp);
	DeleteDC(mem);
	EndPaint(h, &ps);
}
// 先收内核再毁宿主窗口：VLC 还在往子窗口画图时销毁窗口会出问题
static void mp_shutdown(MpState* s) {
	if (!s) return;
	if (s->kern) { s->kern->close(); delete s->kern; s->kern = NULL; }
	if (s->host && IsWindow(s->host)) DestroyWindow(s->host);
	s->host = NULL;
}
// 复用播放窗时按模式同步宿主子窗口：视频要有宿主给 VLC 嵌，音频要把宿主撤掉否则会盖住音符区
static void mp_sync_host(MpState* s) {
	if (!s || !s->h || !IsWindow(s->h)) return;
	RECT area, bar, host;
	GP::RectF btn[MP_BTN_N];
	mp_layout(s, s->cw, s->ch, &area, &bar, &host, btn);
	if (s->is_video) {
		if (!s->host || !IsWindow(s->host)) {
			s->host = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
			                          host.left, host.top, host.right - host.left, host.bottom - host.top,
			                          s->h, NULL, GetModuleHandleA(NULL), NULL);
		}
	} else {
		if (s->host && IsWindow(s->host)) DestroyWindow(s->host);
		s->host = NULL;
	}
}
static bool mp_open_media(MpState* s, const string& path, const string& name, bool is_video) {
	if (s->kern) { s->kern->close(); delete s->kern; s->kern = NULL; }
	s->path = path;
	s->name = name;
	s->wname = to_wide_path(name);
	s->is_video = is_video;
	s->pos = s->dur = 0;
	s->playing = s->paused = s->ended = s->failed = false;
	s->fail_notified = false;
	s->seeking = false;
	s->speed_idx = 0;
	s->vol_apply_left = 8;
	mp_sync_host(s);
	IMediaKernel* k = NULL;
	if (is_video) {
		VlcKernel* v = new VlcKernel();
		if (!v->open(path, s->host)) { delete v; return false; }
		k = v;
	} else {
		MfKernel* m = new MfKernel();
		if (!m->open(path, NULL)) { delete m; return false; }
		k = m;
	}
	s->kern = k;
	k->set_volume(s->vol);
	k->set_mute(s->muted);
	k->play();
	mp_poll(s);
	return true;
}
static LRESULT CALLBACK MediaPlayerProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
	switch (m) {
	case WM_CREATE: {
		if (!g_mp) return -1;
		g_mp->h = h;
		RECT rc; GetClientRect(h, &rc);
		g_mp->cw = rc.right; g_mp->ch = rc.bottom;
		g_mp->hot = -1; g_mp->pressed = -1;
		mp_sync_host(g_mp);
		SetTimer(h, MP_TIMER, 200, NULL);
		return 0;
	}
	case WM_ERASEBKGND: return 1;
	case WM_CTLCOLORSTATIC: {
		// 视频宿主是 STATIC：未出画/比例留白时用纯黑底，避免露出系统浅灰形成竖条
		if (g_mp && (HWND)lp == g_mp->host) {
			SetBkMode((HDC)wp, OPAQUE);
			SetBkColor((HDC)wp, RGB(0, 0, 0));
			static HBRUSH s_mp_black = CreateSolidBrush(RGB(0, 0, 0));
			return (LRESULT)s_mp_black;
		}
		return DefWindowProcA(h, m, wp, lp);
	}
	case WM_PAINT: mp_paint(h); return 0;
	case WM_NCCALCSIZE: if (wp) return 0; break;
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
		if (g_mp && pt.y < SC(MP_TB)) return (mp_hit(g_mp, pt) >= 0) ? HTCLIENT : HTCAPTION;
		return HTCLIENT;
	}
	case WM_SIZE: {
		if (!g_mp) return 0;
		g_mp->cw = LOWORD(lp); g_mp->ch = HIWORD(lp);
		if (g_mp->host && IsWindow(g_mp->host)) {
			RECT area, bar, host;
			GP::RectF btn[MP_BTN_N];
			mp_layout(g_mp, g_mp->cw, g_mp->ch, &area, &bar, &host, btn);
			SetWindowPos(g_mp->host, NULL, host.left, host.top, host.right - host.left, host.bottom - host.top,
			             SWP_NOZORDER | SWP_NOACTIVATE);
		}
		InvalidateRect(h, NULL, FALSE);
		return 0;
	}
	case WM_TIMER: {
		if (!g_mp) return 0;
		mp_poll(g_mp);
		watch_player_tick();
		RECT rc; GetClientRect(h, &rc);
		RECT cb = { 0, rc.bottom - SC(MP_CB), rc.right, rc.bottom };
		InvalidateRect(h, &cb, FALSE);
		if (!g_mp->is_video) {
			RECT area = { 0, SC(MP_TB), rc.right, rc.bottom - SC(MP_CB) };
			InvalidateRect(h, &area, FALSE);
		}
		return 0;
	}
	case WM_MOUSEMOVE: {
		if (!g_mp) return 0;
		POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
		if (g_mp->seeking) { mp_bar_ratio(g_mp, pt.x); InvalidateRect(h, NULL, FALSE); return 0; }
		if (g_mp->pressed == 4 && GetCapture() == h) { mp_vol_from_x(g_mp, pt.x); InvalidateRect(h, NULL, FALSE); return 0; }
		int hit = mp_hit(g_mp, pt);
		if (hit != g_mp->hot) { g_mp->hot = hit; InvalidateRect(h, NULL, FALSE); }
		SetCursor(LoadCursor(NULL, hit >= 0 ? IDC_HAND : IDC_ARROW));
		TRACKMOUSEEVENT tme; tme.cbSize = sizeof(tme); tme.dwFlags = TME_LEAVE; tme.hwndTrack = h; tme.dwHoverTime = 0;
		TrackMouseEvent(&tme);
		return 0;
	}
	case WM_MOUSELEAVE:
		if (g_mp && !g_mp->seeking && g_mp->pressed < 0) { g_mp->hot = -1; InvalidateRect(h, NULL, FALSE); }
		return 0;
	case WM_LBUTTONDOWN: {
		if (!g_mp) return 0;
		POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
		int hit = mp_hit(g_mp, pt);
		if (hit == 5) {
			g_mp->seeking = true;
			mp_bar_ratio(g_mp, pt.x);
			SetCapture(h);
			InvalidateRect(h, NULL, FALSE);
			return 0;
		}
		if (hit == 4) {
			g_mp->pressed = 4;
			mp_vol_from_x(g_mp, pt.x);
			SetCapture(h);
			InvalidateRect(h, NULL, FALSE);
			return 0;
		}
		if (hit >= 0) {
			g_mp->pressed = hit;
			SetCapture(h);
			InvalidateRect(h, NULL, FALSE);
			return 0;
		}
		if (pt.y < SC(MP_TB)) {
			ReleaseCapture();
			SendMessageA(h, WM_NCLBUTTONDOWN, HTCAPTION, 0);
		}
		return 0;
	}
	case WM_LBUTTONUP: {
		if (!g_mp) return 0;
		POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
		if (GetCapture() == h) ReleaseCapture();
		if (g_mp->seeking) {
			g_mp->seeking = false;
			if (g_mp->kern && g_mp->dur > 0) g_mp->kern->seek_ms((long long)(g_mp->dur * g_mp->seek_ratio));
			mp_poll(g_mp);
			InvalidateRect(h, NULL, FALSE);
			return 0;
		}
		int press = g_mp->pressed;
		g_mp->pressed = -1;
		if (press >= 0) {
			if (mp_hit(g_mp, pt) == press) mp_action(g_mp, press);
			InvalidateRect(h, NULL, FALSE);
		}
		return 0;
	}
	case WM_MOUSEWHEEL: {
		if (!g_mp) return 0;
		int d = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 5 : -5;
		g_mp->vol += d;
		if (g_mp->vol < 0) g_mp->vol = 0;
		if (g_mp->vol > 100) g_mp->vol = 100;
		g_mp->muted = false;
		if (g_mp->kern) { g_mp->kern->set_volume(g_mp->vol); g_mp->kern->set_mute(false); } g_play_volume = g_mp->vol; save_config();
		InvalidateRect(h, NULL, FALSE);
		return 0;
	}
	case WM_KEYDOWN: {
		if (!g_mp) return 0;
		if (wp == VK_ESCAPE) { PostMessageA(h, WM_CLOSE, 0, 0); return 0; }
		if (wp == VK_SPACE)  { mp_action(g_mp, 0); InvalidateRect(h, NULL, FALSE); return 0; }
		if (wp == 'S')       { mp_action(g_mp, 1); InvalidateRect(h, NULL, FALSE); return 0; }
		if (wp == 'M')       { mp_action(g_mp, 3); InvalidateRect(h, NULL, FALSE); return 0; }
		if (wp == VK_LEFT || wp == VK_RIGHT) {
			if (g_mp->kern && g_mp->dur > 0) {
				long long np = g_mp->pos + (wp == VK_RIGHT ? 5000 : -5000);
				if (np < 0) np = 0;
				if (np > g_mp->dur) np = g_mp->dur;
				g_mp->kern->seek_ms(np);
				mp_poll(g_mp);
			}
			InvalidateRect(h, NULL, FALSE);
			return 0;
		}
		if (wp == VK_UP || wp == VK_DOWN) {
			g_mp->vol += (wp == VK_UP ? 5 : -5);
			if (g_mp->vol < 0) g_mp->vol = 0;
			if (g_mp->vol > 100) g_mp->vol = 100;
			g_mp->muted = false;
			if (g_mp->kern) { g_mp->kern->set_volume(g_mp->vol); g_mp->kern->set_mute(false); } g_play_volume = g_mp->vol; save_config();
			InvalidateRect(h, NULL, FALSE);
			return 0;
		}
		return 0;
	}
	case WM_CLOSE: watch_on_player_closed(); mp_shutdown(g_mp); DestroyWindow(h); return 0;
	case WM_DESTROY:
		if (g_mp) {
			KillTimer(h, MP_TIMER);
			mp_shutdown(g_mp);
			delete g_mp;
			g_mp = NULL;
		}
		return 0;
	}
	return DefWindowProcA(h, m, wp, lp);
}
// 统一入口：视频走 libVLC，音频/语音走 MF；内核不可用时提示并用系统播放器兜底
bool open_media_player(const string& path, const string& name, int kind) {
	if (path.empty()) return false;
	if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
		notice(g_hwnd, "播放", "找不到这个文件，可能已经被移动或删除。", NOTICE_WARN);
		return false;
	}
	bool is_video = (kind == 2);
	if (is_video && !vlc_ensure()) {
		notice(g_hwnd, "视频播放", "没有找到视频解码包（程序目录下的 vlc 文件夹）。\n现在改用系统播放器打开。", NOTICE_WARN);
		open_with_shell(path);
		return true;
	}
	if (!is_video && !mf_ensure()) {
		notice(g_hwnd, "音频播放", "系统媒体组件不可用，现在改用系统播放器打开。", NOTICE_WARN);
		open_with_shell(path);
		return true;
	}
	if (g_mp && g_mp->h && IsWindow(g_mp->h)) {
		ShowWindow(g_mp->h, SW_SHOW);
		SetForegroundWindow(g_mp->h);
		if (!mp_open_media(g_mp, path, name, is_video)) {
			notice(g_hwnd, "播放", "内置播放器启动失败，现在改用系统播放器打开。", NOTICE_WARN);
			open_with_shell(path);
			return true;
		}
		mp_update_title(g_mp);
		InvalidateRect(g_mp->h, NULL, FALSE);
		return true;
	}
	gdiplus_begin();
	static bool reg = false;
	if (!reg) {
		WNDCLASSA wc;
		ZeroMemory(&wc, sizeof(wc));
		wc.style = CS_DBLCLKS;
		wc.lpfnWndProc = MediaPlayerProc;
		wc.hInstance = GetModuleHandleA(NULL);
		wc.hCursor = LoadCursor(NULL, IDC_ARROW);
		wc.hIcon = LoadIconA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(1));
		wc.hbrBackground = NULL;
		wc.lpszClassName = MP_CLASS;
		RegisterClassA(&wc);
		reg = true;
	}
	MpState* st = new MpState();
	st->h = NULL; st->host = NULL; st->kern = NULL;
	st->is_video = is_video;
	st->path = path; st->name = name; st->wname = to_wide_path(name);
	st->cw = SC(MP_W); st->ch = SC(MP_H);
	st->hot = -1; st->pressed = -1;
	st->seeking = false; st->seek_ratio = 0;
	st->vol = g_play_volume; st->muted = false;
	int sidx = 0; { float best = 1e9f; for (int si = 0; si < 5; ++si) { float dd = k_mp_speeds[si] - g_play_rate; if (dd < 0) dd = -dd; if (dd < best) { best = dd; sidx = si; } } }
	st->speed_idx = sidx; st->vol_apply_left = 0;
	st->playing = st->paused = st->ended = st->failed = false;
	st->fail_notified = false;
	st->pos = st->dur = 0;
	g_mp = st;
	RECT orc; GetWindowRect(g_hwnd ? g_hwnd : GetDesktopWindow(), &orc);
	int ww = SC(MP_W), wh = SC(MP_H);
	if (ww > (orc.right - orc.left)) ww = orc.right - orc.left - SC(40);
	if (wh > (orc.bottom - orc.top)) wh = orc.bottom - orc.top - SC(40);
	if (ww < SC(480)) ww = SC(480);
	if (wh < SC(360)) wh = SC(360);
	int x = orc.left + ((orc.right - orc.left) - ww) / 2;
	int y = orc.top + ((orc.bottom - orc.top) - wh) / 2;
	if (x < SC(20)) x = SC(20);
	if (y < SC(20)) y = SC(20);
	HWND hw = CreateWindowExA(WS_EX_TOOLWINDOW, MP_CLASS, "媒体播放", WS_POPUP | WS_THICKFRAME | WS_CLIPCHILDREN,
	                          x, y, ww, wh, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
	if (!hw) {
		delete st; g_mp = NULL;
		notice(g_hwnd, "播放", "播放窗口创建失败，现在改用系统播放器打开。", NOTICE_WARN);
		open_with_shell(path);
		return true;
	}
	kill_gray_frame(hw);
	round_corner_window(hw);
	ShowWindow(hw, SW_SHOW);
	SetForegroundWindow(hw);
	SetFocus(hw);
	RECT cr; GetClientRect(hw, &cr);
	st->cw = cr.right; st->ch = cr.bottom;
	if (!mp_open_media(st, path, name, is_video)) {
		notice(g_hwnd, "播放", "内置播放器启动失败，现在改用系统播放器打开。", NOTICE_WARN);
		DestroyWindow(hw);
		open_with_shell(path);
		return true;
	}
	mp_update_title(st);
	InvalidateRect(hw, NULL, TRUE);
	return true;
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
    else if (kind == 2 || kind == 3) open_media_player(path, name, kind);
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
    string head = LC_TAG_VOICE + to_string(secs) + "|" + to_string((long long)wav.size()) + "\n";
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
// ============ v9.0.2 M1 语音内联播放控制 ============
void inline_voice_stop() {
    if (g_vi.ker) { g_vi.ker->close(); delete g_vi.ker; g_vi.ker = NULL; }
    g_vi.state = 0; g_vi.pos_ms = g_vi.dur_ms = 0; g_vi.rate = 1.0f;
    g_vi.msg_id.clear(); g_vi.path.clear(); g_vi.key.clear();
    g_vi.dragging = false; g_vi.down_action = 0; g_vi.drag_idx = -1;
    if (g_group_canvas) { KillTimer(g_group_canvas, VI_TIMER); InvalidateRect(g_group_canvas, NULL, FALSE); }
}
void inline_voice_toggle(GroupMessage& gm) {
    string p = media_lookup(gm.media_file);
    if (p.empty()) { open_group_media(gm); return; }
    string vk = voice_key_of(gm);
    if (!g_vi.key.empty() && g_vi.key == vk && g_vi.ker) {
        if (g_vi.state == 1) { g_vi.ker->pause(); g_vi.state = 2; }
        else { g_vi.ker->play(); g_vi.state = 1; }
        InvalidateRect(g_group_canvas, NULL, FALSE);
        return;
    }
    if (g_vi.ker) { g_vi.ker->close(); delete g_vi.ker; g_vi.ker = NULL; }
    MfKernel* k = new MfKernel();
    if (!k->open(p, NULL)) { delete k; open_group_media(gm); return; }
    float ir = g_play_rate;
    if (ir != 1.0f && ir != 1.25f && ir != 1.5f && ir != 2.0f) ir = 1.0f;
    g_vi.ker = k; g_vi.msg_id = gm.msg_id; g_vi.key = vk; g_vi.path = p; g_vi.state = 1; g_vi.rate = ir;
    g_vi.pos_ms = 0; g_vi.dur_ms = k->dur_ms();
    k->set_rate(g_vi.rate); k->play();
    if (g_group_canvas) SetTimer(g_group_canvas, VI_TIMER, 100, NULL);
    InvalidateRect(g_group_canvas, NULL, FALSE);
}
void inline_voice_seek_to(int idx, int client_x) {
    if (!g_vi.ker || g_vi.dur_ms <= 0 || idx < 0 || idx >= (int)g_group_messages.size()) return;
    RECT cr; voice_inline_content_rect(g_group_messages[idx], g_group_view_width, cr);
    RECT btn, bar, rate; int bx, bw, by;
    voice_inline_layout(cr.left, cr.top, cr.right - cr.left, cr.bottom - cr.top, btn, bar, rate, bx, bw, by);
    int span = bar.right - bar.left;
    int ratio = client_x - bar.left;
    ratio = max(0, min(span, ratio));
    long long ms = (long long)ratio * g_vi.dur_ms / max(1, span);
    g_vi.ker->seek_ms(ms); g_vi.pos_ms = ms;
    InvalidateRect(g_group_canvas, NULL, FALSE);
}
void inline_voice_cycle_rate() {
    if (!g_vi.ker) return;
    float r = g_vi.rate;
    if (r < 1.1f) r = 1.25f; else if (r < 1.4f) r = 1.5f; else if (r < 1.8f) r = 2.0f; else r = 1.0f;
    g_vi.rate = r; g_vi.ker->set_rate(r); g_play_rate = r; save_config();
    InvalidateRect(g_group_canvas, NULL, FALSE);
}
void inline_voice_tick() {
    if (!g_vi.ker) return;
    if (g_vi.dragging) return;
    g_vi.pos_ms = g_vi.ker->pos_ms();
    long long d = g_vi.ker->dur_ms(); if (d > 0) g_vi.dur_ms = d;
    if (g_vi.ker->ended()) { inline_voice_stop(); return; }
    InvalidateRect(g_group_canvas, NULL, FALSE);
}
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
            if (is_voice) { if (!open_media_player(p, gm.media_file, 3)) play_voice_inapp(p); return; }
            int mk = media_kind(p);
            if (mk == 1) { open_image_viewer(p, gm.media_file); return; }
            if (mk == 2 || mk == 3) { open_media_player(p, gm.media_file, mk); return; }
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
    add_ai_message("我", ms); send_msg(LC_TAG_AI_REQ + ms); SetWindowTextA(g_ai_input, ""); g_ai_waiting = true; set_ai_status("AI 正在思考..."); update_ai_send_stop_ui();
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
            else if (id == 3005) { send_msg(LC_TAG_AI_STOP); g_ai_waiting = false; set_ai_status("已停止生成"); update_ai_send_stop_ui(); }
            else if (id == 3002) { g_ai_messages.clear(); recalc_ai_layout(); update_ai_scrollbar(); InvalidateRect(g_ai_canvas, NULL, TRUE); send_msg(LC_TAG_AI_CLEAR); add_ai_message("系统", "对话已清空"); }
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
            if (welcome != LC_TAG_WELCOME) { closesocket(s2); sock = INVALID_SOCKET; continue; }
            send_msg("0|" + nick + "|" + pwd);
            string ar = recv_msg_s(s2);
            if (ar.find(LC_TAG_AUTH_OK) == 0) {
                if (ar.length() > 10) my_nickname = ar.substr(10);
                connected = true; running = true; g_reconnecting = false; g_last_online = true;
                lc_log("conn", "已连接服务器，昵称=" + my_nickname);
                send_msg(LC_TAG_HELLO + string(MY_VERSION));
                if (g_wake_port > 0) send_msg(LC_TAG_UDP + to_string(g_wake_port));
                if (!want_room.empty() && want_room != "大厅") { current_room = want_room; send_msg(LC_TAG_JOINROOM + current_room); }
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
    if (w != LC_TAG_WELCOME) { closesocket(ts); err = "服务器应答异常"; return false; }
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
    if (!srv_call(LC_TAG_SET_PUT + g_sync_nick + "|" + g_sync_pwd + "|" + settings_pack(), resp, err)) { msg = err; return false; }
    if (resp.find(LC_TAG_SET_OK) == 0) { msg = "已上传到账号 " + g_sync_nick; return true; }
    msg = resp.find(LC_TAG_SET_FAIL) == 0 ? ("上传失败：" + resp.substr(10)) : "上传失败";
    return false;
}
static bool sync_pull(string& msg) {
    if (g_sync_nick.empty() || g_sync_pwd.empty()) { msg = "先登录账号再同步设置"; return false; }
    string resp, err;
    if (!srv_call(LC_TAG_SET_GET + g_sync_nick + "|" + g_sync_pwd, resp, err)) { msg = err; return false; }
    if (resp.find(LC_TAG_SET_DATA) == 0) { settings_unpack(resp.substr(10)); msg = "已从账号 " + g_sync_nick + " 恢复设置"; return true; }
    msg = resp.find(LC_TAG_SET_FAIL) == 0 ? ("读取失败：" + resp.substr(10)) : "读取失败";
    return false;
}
#define SET_W 420
#define SET_H 692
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
            if (srv_call(LC_TAG_SET_PUT + nick + "|" + pwd + "|" + settings_pack(), resp, err)) {
                if (resp.find(LC_TAG_SET_OK) == 0) { code = 100; payload = "已上传到账号 " + nick; }
                else payload = resp.find(LC_TAG_SET_FAIL) == 0 ? ("上传失败：" + resp.substr(10)) : "上传失败";
            } else payload = err;
        } else {
            if (srv_call(LC_TAG_SET_GET + nick + "|" + pwd, resp, err)) {
                if (resp.find(LC_TAG_SET_DATA) == 0) { code = 110; payload = resp.substr(10); }
                else payload = resp.find(LC_TAG_SET_FAIL) == 0 ? ("读取失败：" + resp.substr(10)) : "读取失败";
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
void apply_font_size(int n) {
    if (n < 10) n = 10;
    if (n > 40) n = 40;
    if (n == current_font_size) return;
    current_font_size = n;
    refresh_all_fonts();
    layout_and_refresh(win_w, win_h);
    for (auto& m : g_group_messages) m.height_cached = false;
    recalc_group_layout(); update_group_scrollbar();
    if (g_group_canvas) InvalidateRect(g_group_canvas, NULL, TRUE);
    // 快捷键 / 菜单改字号时，设置窗里的数值标签同步
    if (g_set_font_val && IsWindow(g_set_font_val)) {
        char fb[16]; sprintf(fb, "%d", current_font_size);
        SetWindowTextA(g_set_font_val, fb);
    }
    save_config();   // 立即记忆，重启后保留
}
void apply_font_change(int delta) {
    apply_font_size(current_font_size + delta);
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
        // 卡片E 缓存与存储（v9.0.2 M5）
        CreateWindowExA(0, "BUTTON", "清理视频缩略图缓存", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(40), SC(572), SC(180), SC(30), h, (HMENU)3213, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "连接向导", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(236), SC(572), SC(180), SC(30), h, (HMENU)3214, NULL, NULL);
        // 底部按钮：取消（次）在左，保存（主）在右
        CreateWindowExA(0, "BUTTON", "取消", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(96), SC(636), SC(120), SC(40), h, (HMENU)3211, NULL, NULL);
        CreateWindowExA(0, "BUTTON", "保存", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, SC(228), SC(636), SC(168), SC(40), h, (HMENU)3205, NULL, NULL);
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
        draw_round_rect(hdc, SC(24), SC(544), SC(372), SC(84), SC(12), st.edit_bg, st.status_bg, true);
        // 组标题
        acct_text(hdc, g_acct_sub_font, st.section_fg, SC(40), SC(72), SC(200), SC(20), "外观与字号", DT_LEFT | DT_SINGLELINE);
        acct_text(hdc, g_acct_sub_font, st.section_fg, SC(40), SC(204), SC(200), SC(20), "通用开关", DT_LEFT | DT_SINGLELINE);
        acct_text(hdc, g_acct_sub_font, st.section_fg, SC(40), SC(352), SC(200), SC(20), "语音", DT_LEFT | DT_SINGLELINE);
        acct_text(hdc, g_acct_sub_font, st.section_fg, SC(40), SC(428), SC(240), SC(20), "账号与设置同步", DT_LEFT | DT_SINGLELINE);
        // 字段标签
        acct_text(hdc, g_acct_label_font, st.normal_fg, SC(40), SC(100), SC(64), SC(26), "主题", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        acct_text(hdc, g_acct_label_font, st.normal_fg, SC(40), SC(140), SC(64), SC(26), "字号", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        acct_text(hdc, g_acct_sub_font, st.status_fg, SC(302), SC(142), SC(86), SC(24), "Ctrl+滚轮", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        acct_text(hdc, g_acct_label_font, st.normal_fg, SC(40), SC(374), SC(80), SC(26), "语音音质", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        // 账号状态与同步说明
        { char ab[512]; sprintf(ab, "%s%s", g_sync_nick.empty() ? "未登录账号（登录后可同步设置）" : "已登录 ", g_sync_nick.empty() ? "" : g_sync_nick.c_str());
          acct_text(hdc, g_acct_sub_font, st.status_fg, SC(40), SC(450), SC(340), SC(22), ab, DT_LEFT | DT_VCENTER | DT_SINGLELINE); }
        acct_text(hdc, g_acct_sub_font, st.status_fg, SC(40), SC(516), SC(340), SC(18), "主题 / 字号 / 开关跟随账号，换电脑点「恢复设置」。", DT_LEFT | DT_SINGLELINE);
        acct_text(hdc, g_acct_sub_font, st.section_fg, SC(40), SC(550), SC(200), SC(20), "缓存与存储", DT_LEFT | DT_SINGLELINE);
        acct_text(hdc, g_acct_sub_font, st.status_fg, SC(40), SC(604), SC(340), SC(18), "视频缩略图缓存上限 500MB，超限时自动清理最旧文件。", DT_LEFT | DT_SINGLELINE);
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
        const char* label = (d->CtlID == 3205) ? "保存" : (d->CtlID == 3202 ? "A-" : (d->CtlID == 3203 ? "A+" : (d->CtlID == 3209 ? "上传设置" : (d->CtlID == 3210 ? "恢复设置" : (d->CtlID == 3213 ? "清理缩略图缓存" : "取消")))));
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
        else if (id == 3213) {
            long long freed = cleanup_video_thumbs(500);
            string cmsg = freed > 0 ? ("已清理 " + format_file_size(freed) + " 视频缩略图缓存（上限 500MB）。") : "缩略图缓存未超过 500MB，无需清理。";
            notice(h, "缓存清理", cmsg.c_str(), NOTICE_INFO);
        }
        else if (id == 3214) {
            show_connect_wizard(g_hwnd);
        }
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
// ==================== 帮助窗口 (v9.0.1) ====================
#define HELP_W 580
#define HELP_H 640
static HWND g_help_dlg = NULL, g_help_edit = NULL;
static string help_full_text() {
    string s;
    s += "局域网聊天客户端 v9.0.2  使用帮助\r\n\r\n";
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
    s += "  · 双击语音会用内置播放器打开，可暂停、拖进度、调倍速；设置里可切 16kHz 标准 / 8kHz 省流量。\r\n\r\n";
    s += "【文件与图片】\r\n";
    s += "  · 拖文件到窗口即可发送，大文件自动分块，断网重连后可续传。\r\n";
    s += "  · 双击聊天里的文件：图片应用内预览，视频 / 音乐 / 语音用内置播放器，其余类型调用系统默认程序。\r\n";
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
    s += "【v9.0.2 更新】\r\n";
    s += "  · 语音消息改为气泡内联播放条：播放/暂停、可拖进度、1.0/1.25/1.5/2.0 倍速，切房自动停止。\r\n";
    s += "  · 视频消息显示首帧缩略图卡片，点击用内置播放器播放，抓帧失败自动占位、不影响播放。\r\n";
    s += "  · 服务器到客户端大文件分片通道（256KB/块、断点续传、进度气泡）；上行改流式，默认上限 20GB。\r\n";
    s += "  · 播放倍速/音量自动记忆；文件气泡显示大小；设置新增缩略图缓存清理（上限 500MB 自动 LRU）。\r\n";
    s += "  · 修复自动更新弹窗直接显示 Markdown 源码的问题，改为渲染后的只读说明。\r\n";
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
        acct_text(hdc, g_acct_sub_font, st.status_fg, SC(24), SC(62), SC(532), SC(24), "客户端 v9.0.2 · 操作说明与快捷键（内容可滚动、可选中复制）", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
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
    send_msg(LC_TAG_JOINROOM + current_room);
    lc_log("room", "进入房间: " + current_room);
    g_hist_last_id.clear(); g_hist_busy = false;
    inline_voice_stop();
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
static RECT g_gg_card[4], g_gg_close, g_gg_btn[6], g_gg_log, g_gg_players, g_gg_hall;
static int g_gg_btnn = 0;
static int g_gg_btn_id[6] = { 0, 0, 0, 0, 0, 0 };   // 每个槽位对应的动作（GG_BTN_*）
// 底部按钮动作 ID（与槽位顺序解耦，显隐/重排后点击仍准确）
enum { GG_BTN_PRIMARY = 0, GG_BTN_ADD_AI, GG_BTN_BOOK, GG_BTN_INVITE, GG_BTN_QUIT };
struct GgBtnDef { int id; string label; bool enabled; };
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
    if (t == 4) return RGB(210, 54, 54);
    return RGB(0, 168, 176);
}
static const char* gg_name(int t) {
    if (t == 1) return "狼人杀";
    if (t == 2) return "剧本杀";
    if (t == 4) return "恶魔轮盘赌";
    return "谁是卧底";
}
static const char* gg_sub(int t) {
    if (t == 1) return "16 人局 · 狼王/白狼王/骑士/丘比特等 11 角色 · 全员确认开局";
    if (t == 2) return "AI 现写剧本 · 分幕搜证 · 投票指认";
    if (t == 4) return "霰弹枪轮盘 · 多人/人机 · 简单本地AI · 困难DeepSeek";
    return "AI 出题 · 一句话描述 · 投票揪人";
}
static const char* gg_phase_txt(int p) {
    if (p == 0) return "等待开始";
    if (p == 1) return "发言阶段";
    if (p == 2) return "投票阶段";
    if (p == 4) return "夜间行动";
    if (p == 6) return "等待全员确认";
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

// 各玩法人数上限（与服务端建房校验保持一致；恶魔轮盘走独立 UI）
static int gg_max_players(int type) {
    if (type == 1) return 16;   // 狼人杀
    if (type == 2) return 8;    // 剧本杀
    if (type == 3) return 12;   // 谁是卧底
    return 12;
}

// 按当前房间状态生成底部按钮（顺序即从左到右，最右为「离开」）
static vector<GgBtnDef> gg_room_btn_defs() {
    vector<GgBtnDef> v;
    bool owner = (g_game_owner == my_nickname);
    bool wolf = (g_game_type == 1);
    int ph = g_game_phase;

    // 主按钮：开始 / 确认开局 / 再来一局 / 技能 / 阶段状态
    string pLabel;
    bool pEn = true;
    if (wolf) {
        if (ph == 6) { pLabel = "确认开局"; pEn = true; }
        else if (ph == 0) { pLabel = owner ? "开始" : "等待房主"; pEn = owner; }
        else if (ph == 3) { pLabel = owner ? "再来一局" : "本局已结束"; pEn = owner; }
        else if (ph == 1) {
            if (g_game_myrole.find("骑士") != string::npos)
                pLabel = (g_wolf_skill_mode == 1) ? "取消决斗" : "骑士决斗";
            else if (g_game_myrole.find("白狼王") != string::npos)
                pLabel = (g_wolf_skill_mode == 2) ? "取消自爆" : "白狼自爆";
            else { pLabel = "发言中"; pEn = false; }
        } else if (ph == 4) {
            if (g_game_myrole.find("丘比特") != string::npos && g_game_round == 1)
                pLabel = (g_wolf_skill_mode == 3) ? "取消连线" : "丘比特连线";
            else { pLabel = "夜间行动"; pEn = false; }
        } else if (ph == 2) { pLabel = "投票中"; pEn = false; }
        else { pLabel = "进行中"; pEn = false; }
    } else {
        if (ph == 0) { pLabel = owner ? "开始" : "等待房主"; pEn = owner; }
        else if (ph == 3) { pLabel = owner ? "再来一局" : "本局已结束"; pEn = owner; }
        else if (ph == 1) { pLabel = "发言中"; pEn = false; }
        else if (ph == 2) { pLabel = "投票中"; pEn = false; }
        else if (ph == 4) { pLabel = "夜间行动"; pEn = false; }
        else { pLabel = "进行中"; pEn = false; }
    }
    v.push_back({ GG_BTN_PRIMARY, pLabel, pEn });

    // 加 AI：仅房主、开局前等待阶段、未满员（服务端同样限制）
    if (owner && ph == 0 && (int)g_game_rows.size() < gg_max_players(g_game_type))
        v.push_back({ GG_BTN_ADD_AI, "加 AI", true });

    // 角色图鉴：狼人杀房间常驻
    if (wolf)
        v.push_back({ GG_BTN_BOOK, "角色图鉴", true });

    // 邀请：只在等待/结算大厅阶段开放，对局中与确认阶段隐藏，避免无效操作
    if (ph == 0 || ph == 3)
        v.push_back({ GG_BTN_INVITE, "邀请", true });

    v.push_back({ GG_BTN_QUIT, "离开", true });
    return v;
}

// 按当前按钮定义从右向左紧凑排列；窄窗自动收窄，保证不与输入框重叠
static void gg_layout_room_buttons(int W, int H) {
    vector<GgBtnDef> defs = gg_room_btn_defs();
    int n = (int)defs.size();
    if (n > 6) n = 6;
    g_gg_btnn = n;
    int pad = SC(22), by = H - SC(56), bh = SC(30), gap = SC(8);
    int avail = W - pad * 2;
    int bw = SC(92);
    if (n > 0) {
        int fit = (avail - gap * (n - 1)) / n;
        if (fit < bw) bw = fit;
        if (bw < SC(58)) bw = SC(58);
    }
    int x = W - pad;
    for (int i = n - 1; i >= 0; --i) {
        x -= bw;
        g_gg_btn[i] = { x, by, x + bw, by + bh };
        g_gg_btn_id[i] = defs[i].id;
        x -= gap;
    }
}

static void gg_layout(int W, int H) {
    int hd = SC(46), pad = SC(22), i;
    g_gg_close = { W - SC(44), 0, W, hd };
    for (i = 0; i < 4; i++) g_gg_card[i] = { 0, 0, 0, 0 };
    g_gg_hall = { 0, 0, 0, 0 };
    g_gg_log = { 0, 0, 0, 0 };
    g_gg_players = { 0, 0, 0, 0 };
    g_gg_btnn = 0;
    if (g_game_view == 0) {
        int cy = hd + SC(54), chh = SC(186);
        int cw = (W - pad * 2 - SC(18) * 3) / 4;
        for (i = 0; i < 4; i++) {
            int x = pad + i * (cw + SC(18));
            g_gg_card[i] = { x, cy, x + cw, cy + chh };
        }
        g_gg_hall = { pad, cy + chh + SC(52), W - pad, H - SC(12) };
    } else if (g_game_type == 4) {
        // 恶魔轮盘赌走独立 rt_paint，不使用通用玩家列/日志/底部按钮几何
        g_gg_btnn = 0;
    } else {
        int iy = hd + (g_game_type == 1 ? SC(98) : SC(72));
        g_gg_players = { pad, iy, pad + SC(228), H - SC(92) };
        g_gg_log = { g_gg_players.right + SC(14), iy, W - pad, H - SC(92) };
        gg_layout_room_buttons(W, H);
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

// ==================== 恶魔轮盘赌（type=4）专属界面 ====================
static int g_rt_seat_idx[8];

static const char* rt_item_name(int id) {
    switch (id) { case 1: return "放大镜"; case 2: return "啤酒"; case 3: return "香烟"; case 4: return "手铐"; case 5: return "手锯"; case 6: return "肾上腺素"; case 7: return "逆转器"; case 8: return "过期药品"; case 9: return "一次性手机"; }
    return "道具";
}
// 对局内道具槽用短名（节省横向空间）
static const char* rt_item_short(int id) {
    switch (id) { case 1: return "放大镜"; case 2: return "啤酒"; case 3: return "香烟"; case 4: return "手铐"; case 5: return "手锯"; case 6: return "肾上腺素"; case 7: return "逆转器"; case 8: return "过期药"; case 9: return "手机"; }
    return "道具";
}
// 悬停道具时在中央提示行显示的一句话效果
static const char* rt_item_tip(int id) {
    switch (id) {
        case 1: return "放大镜：查看当前膛位是实弹还是空包（仅自己可见）";
        case 2: return "啤酒：退出当前膛位一发子弹，并重新统计实弹 / 空包";
        case 3: return "香烟：回复 1 点生命（满血时使用不消耗）";
        case 4: return "手铐：给对手戴上手铐，其下一回合被跳过";
        case 5: return "手锯：锯短枪管，下一发实弹造成双倍伤害";
        case 6: return "肾上腺素：随机偷取对手一件道具并立即使用";
        case 7: return "逆转器：翻转当前膛位的实弹 / 空包";
        case 8: return "过期药品：40% 回 2 血，60% 掉 1 血（可能致命）";
        case 9: return "一次性手机：揭示当前膛位之后某一发的虚实";
    }
    return "";
}

// ==================== 恶魔轮盘赌：AI 美术素材（resources/rt -> dist/rt -> 安装目录/rt） ====================
static ULONG_PTR g_rt_gdi_token = 0;
static GP::Image* g_rt_img_bg = NULL;
static GP::Image* g_rt_img_gun = NULL;
static GP::Image* g_rt_img_item[10] = { NULL };
static bool g_rt_assets_tried = false;

static void rt_assets_load() {
    if (g_rt_assets_tried) return;
    g_rt_assets_tried = true;
    Gdiplus::GdiplusStartupInput in;
    if (Gdiplus::GdiplusStartup(&g_rt_gdi_token, &in, NULL) != Gdiplus::Ok) return;
    wchar_t exe[MAX_PATH] = { 0 };
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    wstring dir = exe;
    size_t p = dir.find_last_of(L"\\/");
    if (p != wstring::npos) dir = dir.substr(0, p + 1);
    wstring rt = dir + L"rt\\";
    auto load = [&](const wchar_t* fn) -> GP::Image* {
        wstring path = rt + fn;
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return NULL;
        return GP::Image::FromFile(path.c_str(), FALSE);
    };
    g_rt_img_bg = load(L"bg_table.jpg");
    g_rt_img_gun = load(L"shotgun.png");
    for (int id = 1; id <= 9; id++) { wchar_t fn[32]; swprintf(fn, 32, L"item%d.jpg", id); g_rt_img_item[id] = load(fn); }
}

// ==================== 轮盘赌绘制缓存 ====================
// 背景 / 枪 / 道具图标都是大图，原来每次重绘都做高质量重采样（悬停、对手每一步都会触发整窗重绘），
// 导致卡顿。这里改为按尺寸预渲染一次并缓存，之后重绘只做位块拷贝（BitBlt）。

static void rt_draw_img(HDC dc, GP::Image* img, RECT dst, bool cover);

// 背景（牌桌图 + 压暗遮罩）按窗口尺寸缓存
static HDC g_rt_bg_dc = NULL;
static HBITMAP g_rt_bg_bmp = NULL;
static int g_rt_bg_w = 0, g_rt_bg_h = 0;

static void rt_draw_bg_cached(HDC dc, int W, int H) {
    if (W <= 0 || H <= 0) return;
    if (!g_rt_bg_dc) g_rt_bg_dc = CreateCompatibleDC(dc);
    if (!g_rt_bg_bmp || g_rt_bg_w != W || g_rt_bg_h != H) {
        if (g_rt_bg_bmp) { DeleteObject(g_rt_bg_bmp); g_rt_bg_bmp = NULL; }
        g_rt_bg_bmp = CreateCompatibleBitmap(dc, W, H);
        HGDIOBJ old = SelectObject(g_rt_bg_dc, g_rt_bg_bmp);
        RECT fr = { 0, 0, W, H };
        HBRUSH base = CreateSolidBrush(RGB(9, 7, 12)); FillRect(g_rt_bg_dc, &fr, base); DeleteObject(base);
        if (g_rt_img_bg) rt_draw_img(g_rt_bg_dc, g_rt_img_bg, fr, true);
        { GP::Graphics gg(g_rt_bg_dc); GP::SolidBrush veil(GP::Color(172, 9, 7, 12)); gg.FillRectangle(&veil, 0, 0, W, H); }
        // 注意：位图必须保持选入缓存 DC，BitBlt 才能从它拷贝（移出后会拷到空白的 1x1 默认位图）
        g_rt_bg_w = W; g_rt_bg_h = H;
    }
    BitBlt(dc, 0, 0, W, H, g_rt_bg_dc, 0, 0, SRCCOPY);
}

// 枪源图按显示尺寸预缩放一次，旋转时不再对 1024x576 原图做高质量重采样
static GP::Bitmap* g_rt_gun_src = NULL;
static int g_rt_gun_sw = 0, g_rt_gun_sh = 0;

static GP::Bitmap* rt_gun_source(int w, int h) {
    if (!g_rt_img_gun || w <= 0 || h <= 0) return NULL;
    if (g_rt_gun_src && g_rt_gun_sw == w && g_rt_gun_sh == h) return g_rt_gun_src;
    delete g_rt_gun_src; g_rt_gun_src = NULL;
    GP::Bitmap* b = new GP::Bitmap(w, h, PixelFormat32bppARGB);
    if (b->GetLastStatus() != GP::Ok) { delete b; return NULL; }
    {
        GP::Graphics gs(b);
        gs.SetCompositingMode(GP::CompositingModeSourceCopy);
        gs.SetInterpolationMode(GP::InterpolationModeHighQualityBicubic);
        gs.DrawImage(g_rt_img_gun, 0, 0, w, h);
    }
    g_rt_gun_src = b; g_rt_gun_sw = w; g_rt_gun_sh = h;
    return b;
}

// 道具图标按（道具、尺寸）预渲染为位图（含圆角裁剪），绘制时直接 BitBlt
struct RtIconCacheItem { int id, w, h; HDC dc; HBITMAP bmp; };
static vector<RtIconCacheItem> g_rt_icon_cache;

static bool rt_draw_item_icon_cached(HDC dc, int id, GP::Image* im, RECT ir) {
    int w = ir.right - ir.left, h = ir.bottom - ir.top;
    if (w <= 0 || h <= 0) return false;
    for (size_t i = 0; i < g_rt_icon_cache.size(); i++) {
        RtIconCacheItem& c = g_rt_icon_cache[i];
        if (c.id == id && c.w == w && c.h == h) { BitBlt(dc, ir.left, ir.top, w, h, c.dc, 0, 0, SRCCOPY); return true; }
    }
    HDC cdc = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
    if (!cdc || !bmp) { if (cdc) DeleteDC(cdc); if (bmp) DeleteObject(bmp); return false; }
    HGDIOBJ old = SelectObject(cdc, bmp);
    RECT fr = { 0, 0, w, h };
    HBRUSH base = CreateSolidBrush(RGB(16, 14, 17)); FillRect(cdc, &fr, base); DeleteObject(base);
    {
        GP::Graphics g(cdc);
        g.SetInterpolationMode(GP::InterpolationModeHighQualityBicubic);
        int rad = SC(6);
        GP::GraphicsPath path;
        path.AddArc(0, 0, rad * 2, rad * 2, 180.0f, 90.0f);
        path.AddArc(w - rad * 2, 0, rad * 2, rad * 2, 270.0f, 90.0f);
        path.AddArc(w - rad * 2, h - rad * 2, rad * 2, rad * 2, 0.0f, 90.0f);
        path.AddArc(0, h - rad * 2, rad * 2, rad * 2, 90.0f, 90.0f);
        path.CloseFigure();
        g.SetClip(&path);
        float sw = (float)im->GetWidth(), sh = (float)im->GetHeight();
        float dw = (float)w, dh = (float)h;
        float sc = max(dw / sw, dh / sh);
        float w2 = sw * sc, h2 = sh * sc;
        g.DrawImage(im, (INT)((dw - w2) / 2.0f), (INT)((dh - h2) / 2.0f), (INT)w2, (INT)h2);
    }
    // 注意：位图保持选入缓存 DC，BitBlt 才能从它拷贝
    RtIconCacheItem item; item.id = id; item.w = w; item.h = h; item.dc = cdc; item.bmp = bmp;
    g_rt_icon_cache.push_back(item);
    BitBlt(dc, ir.left, ir.top, w, h, cdc, 0, 0, SRCCOPY);
    return true;
}

static void rt_draw_img(HDC dc, GP::Image* img, RECT dst, bool cover) {
    if (!img) return;
    int iw = img->GetWidth(), ih = img->GetHeight();
    if (iw <= 0 || ih <= 0) return;
    GP::Graphics g(dc);
    g.SetInterpolationMode(GP::InterpolationModeHighQualityBicubic);
    INT dw = (INT)(dst.right - dst.left), dh = (INT)(dst.bottom - dst.top);
    if (!cover) { g.DrawImage(img, (INT)dst.left, (INT)dst.top, dw, dh); return; }
    double sr = (double)iw / ih, dr = (double)dw / dh;
    INT sx = 0, sy = 0, sw = iw, sh = ih;
    if (sr > dr) { sw = (INT)(ih * dr); sx = (iw - sw) / 2; }
    else { sh = (INT)(iw / dr); sy = (ih - sh) / 2; }
    g.DrawImage(img, GP::Rect((INT)dst.left, (INT)dst.top, dw, dh), sx, sy, sw, sh, GP::UnitPixel);
}

// 以 (cx,cy) 为中心旋转绘制图片（angleDeg 顺时针），用于拖拽转动枪身视角
static void rt_draw_img_rot(HDC dc, GP::Image* img, int cx, int cy, int w, int h, float angleDeg) {
    if (!img || w <= 0 || h <= 0) return;
    GP::Graphics g(dc);
    g.SetInterpolationMode(g_rt_gun_drag ? GP::InterpolationModeBilinear : GP::InterpolationModeHighQualityBicubic);  // 拖拽时双线性降负载，松手恢复高质量
    g.TranslateTransform((Gdiplus::REAL)cx, (Gdiplus::REAL)cy);
    g.RotateTransform((Gdiplus::REAL)angleDeg);
    g.DrawImage(img, (INT)(-w / 2), (INT)(-h / 2), (INT)w, (INT)h);
}

// 除颤器血量格：存活红色闪电格，失去暗灰格
static void rt_draw_hp(HDC dc, int x, int y, int hp, int maxhp, int sz) {
    for (int h = 0; h < maxhp; h++) {
        RECT r = { x + h * (sz + SC(4)), y, x + h * (sz + SC(4)) + sz, y + sz };
        bool on = (h < hp);
        HBRUSH b = CreateSolidBrush(on ? RGB(222, 66, 66) : RGB(58, 54, 58));
        HPEN p = CreatePen(PS_SOLID, 1, on ? RGB(255, 150, 150) : RGB(38, 34, 38));
        HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, SC(5), SC(5));
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
        if (on) {
            POINT bolt[4] = {
                { r.left + (int)(sz * 0.58), r.top + (int)(sz * 0.16) },
                { r.left + (int)(sz * 0.28), r.top + (int)(sz * 0.56) },
                { r.left + (int)(sz * 0.50), r.top + (int)(sz * 0.56) },
                { r.left + (int)(sz * 0.40), r.top + (int)(sz * 0.84) }
            };
            HBRUSH wb = CreateSolidBrush(RGB(255, 238, 224));
            HGDIOBJ old = SelectObject(dc, wb);
            HPEN np = (HPEN)SelectObject(dc, GetStockObject(NULL_PEN));
            Polygon(dc, bolt, 4);
            SelectObject(dc, np); SelectObject(dc, old); DeleteObject(wb);
        }
    }
}

// 道具图标（AI 素材）+ 数量角标；enabled=false 时灰化
static void rt_draw_item_icon(HDC dc, int id, RECT r, int count, bool enabled, HFONT hs) {
    gg_round_r(dc, r, SC(7), enabled ? RGB(16, 14, 17) : RGB(14, 13, 15), enabled ? RGB(120, 92, 64) : RGB(52, 48, 50));
    GP::Image* im = (id >= 1 && id <= 9) ? g_rt_img_item[id] : NULL;
    RECT ir = { r.left + SC(1), r.top + SC(1), r.right - SC(1), r.bottom - SC(1) };
    if (im) {
        if (!(enabled && rt_draw_item_icon_cached(dc, id, im, ir))) {
            GP::Graphics g(dc);
            g.SetInterpolationMode(GP::InterpolationModeHighQualityBicubic);
            int rad = SC(6);
            GP::GraphicsPath path;
            path.AddArc(ir.left, ir.top, rad * 2, rad * 2, 180.0f, 90.0f);
            path.AddArc(ir.right - rad * 2, ir.top, rad * 2, rad * 2, 270.0f, 90.0f);
            path.AddArc(ir.right - rad * 2, ir.bottom - rad * 2, rad * 2, rad * 2, 0.0f, 90.0f);
            path.AddArc(ir.left, ir.bottom - rad * 2, rad * 2, rad * 2, 90.0f, 90.0f);
            path.CloseFigure();
            g.SetClip(&path);
            float sw = (float)im->GetWidth(), sh = (float)im->GetHeight();
            float dw = (float)(ir.right - ir.left), dh = (float)(ir.bottom - ir.top);
            float sc = max(dw / sw, dh / sh);   // cover 铺满，居中裁剪，不留白边
            float w2 = sw * sc, h2 = sh * sc;
            float dx = ir.left + (dw - w2) / 2.0f, dy = ir.top + (dh - h2) / 2.0f;
            g.DrawImage(im, (INT)dx, (INT)dy, (INT)w2, (INT)h2);
            g.ResetClip();
        }
    } else {
        gg_txt(dc, rt_item_name(id), ir, enabled ? RGB(230, 220, 205) : RGB(120, 114, 110), hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    if (count > 1) {
        int bx = r.right - SC(15), by = r.top - SC(4), bs = SC(17);
        RECT br = { bx, by, bx + bs, by + bs };
        HBRUSH rb = CreateSolidBrush(RGB(196, 48, 48));
        HPEN rp = CreatePen(PS_SOLID, 1, RGB(255, 220, 200));
        HGDIOBJ ob = SelectObject(dc, rb), op = SelectObject(dc, rp);
        Ellipse(dc, br.left, br.top, br.right, br.bottom);
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(rb); DeleteObject(rp);
        gg_txt(dc, to_string(count), br, RGB(255, 255, 255), hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void rt_leave(HWND hwnd) {
    game_send(LC_TAG_GAME_QUIT);
    game_reset_room_state();
    g_game_view = 0; g_game_vfade = 0.0f; g_game_room_p = 1.0f;
    if (g_game_edit) ShowWindow(g_game_edit, SW_HIDE);
    game_send(LC_TAG_GAME_HALL);
    SetTimer(hwnd, 1, 16, NULL);
}

static void rt_open_sign();
static void rt_open_help();
static void rt_open_sign_view(const string& nick);
static void gg_paint(HWND hwnd, HDC hdc0);

// 旋转后的枪身外接矩形（含 4px 抗锯齿边）
static void rt_gun_bbox(float ang, RECT& out) {
    float rad = ang * 3.14159265f / 180.0f, c = cosf(rad), s = sinf(rad);
    float hw = (fabsf(c) * g_rt_gun_w + fabsf(s) * g_rt_gun_h) / 2.0f + 4.0f;
    float hh = (fabsf(s) * g_rt_gun_w + fabsf(c) * g_rt_gun_h) / 2.0f + 4.0f;
    out = { (LONG)(g_rt_gun_cx - hw), (LONG)(g_rt_gun_cy - hh), (LONG)(g_rt_gun_cx + hw), (LONG)(g_rt_gun_cy + hh) };
}

// 生成“不含枪”的整窗快照（拖枪开始时 / 拖枪期间画面被其他消息重绘后调用）
static void rt_drag_snapshot(HWND hwnd) {
    RECT rc; GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    if (W < 10 || H < 10) return;
    HDC wdc = GetDC(hwnd);
    if (!g_rt_drag_dc) g_rt_drag_dc = CreateCompatibleDC(wdc);
    if (!g_rt_drag_bmp || g_rt_drag_w != W || g_rt_drag_h != H) {
        HBITMAP nb = CreateCompatibleBitmap(wdc, W, H);
        HGDIOBJ prev = SelectObject(g_rt_drag_dc, nb);   // 新位图保持选入；旧的移出后删除
        if (g_rt_drag_bmp) DeleteObject(prev);
        g_rt_drag_bmp = nb; g_rt_drag_w = W; g_rt_drag_h = H;
    }
    ReleaseDC(hwnd, wdc);
    if (!g_rt_drag_bmp) return;
    g_rt_skip_gun = true;
    gg_paint(hwnd, g_rt_drag_dc);
    g_rt_skip_gun = false;
}

// 拖枪过程中只重绘 dr 区域：从快照拷回底图 -> 画枪 -> 一次性拷到窗口（局部双缓冲，不闪烁）
static void rt_drag_render(HWND hwnd, RECT dr) {
    RECT rc; GetClientRect(hwnd, &rc);
    IntersectRect(&dr, &dr, &rc);
    int w = dr.right - dr.left, h = dr.bottom - dr.top;
    if (w <= 0 || h <= 0 || !g_rt_drag_bmp || g_rt_gun_w <= 0) return;
    HDC wdc = GetDC(hwnd);
    if (!wdc) return;
    if (!g_rt_drag_buf) g_rt_drag_buf = CreateCompatibleDC(wdc);
    if (!g_rt_drag_buf_bmp || g_rt_drag_buf_w < w || g_rt_drag_buf_h < h) {
        HBITMAP nb = CreateCompatibleBitmap(wdc, w, h);
        HGDIOBJ prev = SelectObject(g_rt_drag_buf, nb);
        if (g_rt_drag_buf_bmp) DeleteObject(prev);
        g_rt_drag_buf_bmp = nb; g_rt_drag_buf_w = w; g_rt_drag_buf_h = h;
    }
    BitBlt(g_rt_drag_buf, 0, 0, w, h, g_rt_drag_dc, dr.left, dr.top, SRCCOPY);
    GP::Bitmap* src = rt_gun_source(g_rt_gun_w, g_rt_gun_h);
    rt_draw_img_rot(g_rt_drag_buf, src ? src : g_rt_img_gun, g_rt_gun_cx - dr.left, g_rt_gun_cy - dr.top, g_rt_gun_w, g_rt_gun_h, g_rt_gun_angle);
    BitBlt(wdc, dr.left, dr.top, w, h, g_rt_drag_buf, 0, 0, SRCCOPY);
    ReleaseDC(hwnd, wdc);
}

static void rt_click(HWND hwnd, POINT pt) {
    if (g_game_type != 4) return;
    // v9.0.6：过场动画播放中点击画面 = 本地快进到末帧（服务端动画锁仍权威，不会抢跑）。
    if (g_rt_phase == 5 && (g_rt_shot_active || g_rt_item_active)) {
        g_rt_shot_active = false; g_rt_shot_p = 1.0f;
        g_rt_item_active = false; g_rt_item_p = 1.0f;
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    bool fx_busy = g_rt_shot_active || g_rt_item_active || GetTickCount() < g_rt_fx_lock_until;   // 过场动画/服务端锁期间禁止开枪与道具
    // 对局中按住中央枪身拖动 = 转动视角
    if (g_rt_phase == 5 && g_rt_gun_rect.right > g_rt_gun_rect.left && PtInRect(&g_rt_gun_rect, pt)) {
        g_rt_gun_drag = true; g_rt_gun_last = pt; SetCapture(hwnd); rt_drag_snapshot(hwnd);
        POINT gc = { (g_rt_gun_rect.left + g_rt_gun_rect.right) / 2, (g_rt_gun_rect.top + g_rt_gun_rect.bottom) / 2 };
        g_rt_gun_last_ang = atan2f((float)(pt.y - gc.y), (float)(pt.x - gc.x));
        return;
    }
    // 战斗记录：点顶部历史提示回最新；点滚动条轨道翻页
    if (g_rt_phase == 5 && g_rt_log_rect.right > g_rt_log_rect.left && PtInRect(&g_rt_log_rect, pt)) {
        if (g_rt_log_scroll > 0 && pt.y < g_rt_log_rect.top + SC(58)) { g_rt_log_scroll = 0; InvalidateRect(hwnd, NULL, FALSE); return; }
        if (g_rt_log_sb.right > g_rt_log_sb.left && PtInRect(&g_rt_log_sb, pt)) {
            g_rt_log_scroll += (pt.y < (g_rt_log_sb.top + g_rt_log_sb.bottom) / 2) ? SC(120) : -SC(120);
            if (g_rt_log_scroll < 0) g_rt_log_scroll = 0;
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
    }
    // 对手面板“查看生死状”按钮（优先于座位开枪热区，避免误触朝对手开枪）
    if (g_rt_phase == 5 && g_rt_sign_view_btn.right > g_rt_sign_view_btn.left && PtInRect(&g_rt_sign_view_btn, pt)) {
        rt_open_sign_view(g_rt_sign_view_nick);
        return;
    }
    // 轮到自己时，点存活对手座位 = 朝他开枪
    if (!fx_busy && g_rt_phase == 5 && g_rt_turn == g_rt_my_idx && g_rt_my_idx >= 0) {
        for (int i = 0; i < g_rt_seatn; i++) {
            if (PtInRect(&g_rt_seat[i], pt)) {
                game_send("[RT_ACT]enemy:" + to_string(g_rt_seat_idx[i]));
                return;
            }
        }
    }
    // 自己道具槽（独立热区；非自己回合 / 未签名也可点，点击给本地提示，避免“点了没反应”）
    if (g_rt_phase == 5 && g_rt_my_idx >= 0) {
        for (int i = 0; i < g_rt_item_btnn; i++) {
            if (PtInRect(&g_rt_item_btn[i], pt)) {
                int id = g_rt_item_btn_id[i];
                if (fx_busy) {
                    g_rt_local_msg = "动画播放中，请稍候再行动";
                    g_rt_local_msg_tick = GetTickCount();
                } else if (g_rt_turn == g_rt_my_idx && g_rt_signed && g_rt_action_started) {
                    if (id >= 1 && id <= 9) game_send(LC_TAG_RT_ITEM + to_string(id));
                } else {
                    if (!g_rt_action_started) g_rt_local_msg = "生死状尚未全部签署，签完后才能使用道具";
                    else g_rt_local_msg = g_rt_signed ? "还没轮到你行动，暂时不能使用道具" : "请先签下生死状，再使用道具";
                    g_rt_local_msg_tick = GetTickCount();
                }
                return;
            }
        }
    }
    for (int i = 0; i < g_rt_btnn; i++) {
        if (!PtInRect(&g_rt_btn[i], pt)) continue;
        string act = g_rt_btn_act[i];
        if (act == "quit") { rt_leave(hwnd); return; }
        if (act == "invite") { game_send(LC_TAG_GAME_WHO); return; }
        if (act == "sign_ui") { g_sign_after_start = false; rt_open_sign(); return; }
        if (act == "sign_view_self") { rt_open_sign_view(my_nickname); return; }
        if (act == "rt_help") { rt_open_help(); return; }
        bool is_action = act.rfind("[RT_ACT]", 0) == 0;
        if (fx_busy && is_action) {
            g_rt_local_msg = "动画播放中，请稍候再行动";
            g_rt_local_msg_tick = GetTickCount();
            return;
        }
        if (act == "[RT_ACT]self") g_rt_gun_angle = -90.0f;                       // 朝自己：枪口转向下方
        else if (act.rfind("[RT_ACT]enemy:", 0) == 0) g_rt_gun_angle = 90.0f;     // 朝对手：枪口转向上方
        if (!act.empty()) game_send(act);
        return;
    }
}

// 手写笔迹序列化：笔画用 # 分隔，笔画内点用 ; 分隔，点坐标 x,y（不含协议分隔符 |，可随 [RT_SIGN] 上传）
static string rt_encode_sign_data(const vector<vector<POINT>>& strokes) {
    string s;
    for (size_t i = 0; i < strokes.size(); i++) {
        if (i) s += "#";
        for (size_t j = 0; j < strokes[i].size(); j++) {
            if (j) s += ";";
            s += to_string(strokes[i][j].x) + "," + to_string(strokes[i][j].y);
        }
    }
    return s;
}
static vector<vector<POINT>> rt_parse_sign_data(const string& data) {
    vector<vector<POINT>> strokes;
    size_t i = 0;
    while (i < data.size()) {
        size_t h = data.find('#', i);
        string stroke = (h == string::npos) ? data.substr(i) : data.substr(i, h - i);
        if (!stroke.empty()) {
            vector<POINT> pts;
            size_t j = 0;
            while (j < stroke.size()) {
                size_t c = stroke.find(';', j);
                string pair = (c == string::npos) ? stroke.substr(j) : stroke.substr(j, c - j);
                size_t cm = pair.find(',');
                if (cm != string::npos) {
                    POINT p = { atoi(pair.substr(0, cm).c_str()), atoi(pair.substr(cm + 1).c_str()) };
                    pts.push_back(p);
                }
                if (c == string::npos) break;
                j = c + 1;
            }
            if (pts.size() >= 2) strokes.push_back(pts);
        }
        if (h == string::npos) break;
        i = h + 1;
    }
    return strokes;
}

// ==================== 恶魔轮盘赌：手写生死状（不打字，纯手绘签名） ====================
static vector<vector<POINT>> g_sign_strokes;
static vector<POINT> g_sign_cur;
static bool g_sign_drawing = false;
static bool g_sign_cls = false;
static RECT g_sign_pad = { 0, 0, 0, 0 };
static HFONT g_sign_f_title = NULL, g_sign_f_body = NULL;

static LRESULT CALLBACK SignProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND: return 1;  // 阻止系统擦背景，WM_PAINT 双缓冲自绘，避免手写时闪烁
    case WM_CREATE: {
        g_sign_strokes.clear(); g_sign_cur.clear(); g_sign_drawing = false;
        g_sign_pad = { SC(28), SC(120), SC(532), SC(332) };
        g_sign_f_title = CreateFontA(SC(30), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Microsoft YaHei");
        g_sign_f_body = CreateFontA(SC(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Microsoft YaHei");
        HWND b1 = CreateWindowExA(0, "BUTTON", "清除重写", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, SC(28), SC(346), SC(120), SC(34), h, (HMENU)1, GetModuleHandleA(NULL), NULL);
        HWND b2 = CreateWindowExA(0, "BUTTON", "确认立状", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, SC(200), SC(346), SC(130), SC(34), h, (HMENU)2, GetModuleHandleA(NULL), NULL);
        HWND b3 = CreateWindowExA(0, "BUTTON", "取消", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, SC(400), SC(346), SC(132), SC(34), h, (HMENU)3, GetModuleHandleA(NULL), NULL);
        if (g_sign_f_body) { SendMessageA(b1, WM_SETFONT, (WPARAM)g_sign_f_body, TRUE); SendMessageA(b2, WM_SETFONT, (WPARAM)g_sign_f_body, TRUE); SendMessageA(b3, WM_SETFONT, (WPARAM)g_sign_f_body, TRUE); }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { LOWORD(lp), HIWORD(lp) };
        if (PtInRect(&g_sign_pad, pt)) { SetCapture(h); g_sign_drawing = true; g_sign_cur.clear(); g_sign_cur.push_back(pt); }
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (g_sign_drawing && (wp & MK_LBUTTON)) {
            POINT pt = { LOWORD(lp), HIWORD(lp) };
            if (g_sign_cur.empty() || abs(pt.x - g_sign_cur.back().x) + abs(pt.y - g_sign_cur.back().y) >= 2) {
                g_sign_cur.push_back(pt); InvalidateRect(h, NULL, FALSE);
            }
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        if (g_sign_drawing) {
            g_sign_drawing = false; ReleaseCapture();
            if (g_sign_cur.size() >= 2) g_sign_strokes.push_back(g_sign_cur);
            g_sign_cur.clear(); InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 1) { g_sign_strokes.clear(); g_sign_cur.clear(); InvalidateRect(h, NULL, FALSE); }
        else if (id == 2) {
            int total = 0; for (size_t i = 0; i < g_sign_strokes.size(); i++) total += (int)g_sign_strokes[i].size();
            if (total < 8) { MessageBoxA(h, "请先在手写板上用鼠标（或触屏）写下签名，不能打字。", "生死状", MB_OK | MB_ICONWARNING); return 0; }
            g_rt_signed = true;
            string sdata = rt_encode_sign_data(g_sign_strokes);
            {
                bool found_self = false;
                for (size_t k = 0; k < g_rt_signs.size(); k++)
                    if (g_rt_signs[k].first == my_nickname) { g_rt_signs[k].second = sdata; found_self = true; break; }
                if (!found_self) g_rt_signs.push_back({ my_nickname, sdata });
            }
            game_send(LC_TAG_RT_SIGN + sdata);
            DestroyWindow(h);
            if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
            return 0;
        } else if (id == 3) { g_sign_after_start = false; DestroyWindow(h); }
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, cw, ch);
        HGDIOBJ oldbmp = SelectObject(mem, bmp);
        HBRUSH bg = CreateSolidBrush(RGB(244, 236, 218)); FillRect(mem, &rc, bg); DeleteObject(bg);
        SetBkMode(mem, TRANSPARENT);
        if (g_sign_f_title) {
            HGDIOBJ of = SelectObject(mem, g_sign_f_title); SetTextColor(mem, RGB(120, 24, 24));
            RECT tr = { 0, SC(12), rc.right, SC(50) }; DrawTextA(mem, "生 死 状", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(mem, of);
        }
        if (g_sign_f_body) {
            HGDIOBJ of = SelectObject(mem, g_sign_f_body); SetTextColor(mem, RGB(70, 50, 40));
            RECT br = { SC(28), SC(54), rc.right - SC(28), SC(116) };
            DrawTextA(mem, "立状人自愿参与恶魔轮盘赌，生死有命、开枪无悔；\n本人以手写签名为证，对局中被淘汰绝无怨言。\n请在下方板内手写签名（鼠标按住拖动，触屏可直接书写）：", -1, &br, DT_LEFT | DT_WORDBREAK);
            SelectObject(mem, of);
        }
        HBRUSH padb = CreateSolidBrush(RGB(252, 248, 238)); FillRect(mem, &g_sign_pad, padb); DeleteObject(padb);
        HPEN border = CreatePen(PS_SOLID, 2, RGB(150, 120, 90)); HGDIOBJ op = SelectObject(mem, border);
        HBRUSH ob = (HBRUSH)SelectObject(mem, GetStockObject(NULL_BRUSH));
        Rectangle(mem, g_sign_pad.left, g_sign_pad.top, g_sign_pad.right, g_sign_pad.bottom);
        SelectObject(mem, op); SelectObject(mem, ob); DeleteObject(border);
        HPEN pen = CreatePen(PS_SOLID, SC(3), RGB(110, 18, 18)); op = SelectObject(mem, pen);
        for (size_t i = 0; i < g_sign_strokes.size(); i++) if (g_sign_strokes[i].size() >= 2) Polyline(mem, &g_sign_strokes[i][0], (int)g_sign_strokes[i].size());
        if (g_sign_cur.size() >= 2) Polyline(mem, &g_sign_cur[0], (int)g_sign_cur.size());
        SelectObject(mem, op); DeleteObject(pen);
        BitBlt(dc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldbmp); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_CLOSE: g_sign_after_start = false; DestroyWindow(h); return 0;
    case WM_DESTROY:
        if (g_sign_f_title) { DeleteObject(g_sign_f_title); g_sign_f_title = NULL; }
        if (g_sign_f_body) { DeleteObject(g_sign_f_body); g_sign_f_body = NULL; }
        g_sign_wnd = NULL; return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

static void rt_open_sign() {
    if (g_sign_wnd) { SetForegroundWindow(g_sign_wnd); return; }
    if (!g_sign_cls) {
        WNDCLASSEXA wc = { 0 };
        wc.cbSize = sizeof(wc); wc.style = CS_HREDRAW | CS_VREDRAW; wc.lpfnWndProc = SignProc;
        wc.hInstance = GetModuleHandleA(NULL); wc.hCursor = LoadCursorA(NULL, IDC_CROSS);
        wc.hbrBackground = NULL; wc.lpszClassName = "LanChatRtSign";
        RegisterClassExA(&wc); g_sign_cls = true;
    }
    int W = SC(560), H = SC(424);
    int sx = GetSystemMetrics(SM_CXSCREEN), sy = GetSystemMetrics(SM_CYSCREEN);
    int x = (sx - W) / 2, y = (sy - H) / 2;
    if (g_game_wnd && IsWindow(g_game_wnd)) { RECT gr; GetWindowRect(g_game_wnd, &gr); x = gr.left + ((gr.right - gr.left) - W) / 2; y = gr.top + ((gr.bottom - gr.top) - H) / 2; }
    g_sign_wnd = CreateWindowExA(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, "LanChatRtSign", "恶魔轮盘赌 · 生死状（手写签名）",
        WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, W, H, g_game_wnd, NULL, GetModuleHandleA(NULL), NULL);
    if (g_sign_wnd) { ShowWindow(g_sign_wnd, SW_SHOW); UpdateWindow(g_sign_wnd); SetForegroundWindow(g_sign_wnd); }
}

// ==================== 恶魔轮盘赌：生死状只读查看窗（查看对手手写签名） ====================
static HWND g_sign_view_wnd = NULL;
static bool g_sign_view_cls = false;
static string g_sign_view_nick;
static vector<vector<POINT>> g_sign_view_strokes;
static RECT g_sign_view_pad = { 0, 0, 0, 0 };
static HFONT g_sign_view_f_title = NULL, g_sign_view_f_body = NULL;

static LRESULT CALLBACK SignViewProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_CREATE: {
        g_sign_view_pad = { SC(28), SC(120), SC(532), SC(332) };
        g_sign_view_f_title = CreateFontA(SC(30), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Microsoft YaHei");
        g_sign_view_f_body = CreateFontA(SC(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Microsoft YaHei");
        HWND b1 = CreateWindowExA(0, "BUTTON", "关闭", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, SC(215), SC(346), SC(130), SC(34), h, (HMENU)1, GetModuleHandleA(NULL), NULL);
        if (g_sign_view_f_body) SendMessageA(b1, WM_SETFONT, (WPARAM)g_sign_view_f_body, TRUE);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == 1) DestroyWindow(h);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, cw, ch);
        HGDIOBJ oldbmp = SelectObject(mem, bmp);
        HBRUSH bg = CreateSolidBrush(RGB(244, 236, 218)); FillRect(mem, &rc, bg); DeleteObject(bg);
        SetBkMode(mem, TRANSPARENT);
        if (g_sign_view_f_title) {
            HGDIOBJ of = SelectObject(mem, g_sign_view_f_title); SetTextColor(mem, RGB(120, 24, 24));
            RECT tr = { 0, SC(12), rc.right, SC(50) }; DrawTextA(mem, "生 死 状", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(mem, of);
        }
        if (g_sign_view_f_body) {
            HGDIOBJ of = SelectObject(mem, g_sign_view_f_body); SetTextColor(mem, RGB(70, 50, 40));
            string tip = "以下为 " + g_sign_view_nick + " 的手写签名（对局内可见，仅供核对，不能代签）：";
            RECT br = { SC(28), SC(54), rc.right - SC(28), SC(116) };
            DrawTextA(mem, tip.c_str(), -1, &br, DT_LEFT | DT_WORDBREAK);
            SelectObject(mem, of);
        }
        HBRUSH padb = CreateSolidBrush(RGB(252, 248, 238)); FillRect(mem, &g_sign_view_pad, padb); DeleteObject(padb);
        HPEN border = CreatePen(PS_SOLID, 2, RGB(150, 120, 90)); HGDIOBJ op = SelectObject(mem, border);
        HBRUSH ob = (HBRUSH)SelectObject(mem, GetStockObject(NULL_BRUSH));
        Rectangle(mem, g_sign_view_pad.left, g_sign_view_pad.top, g_sign_view_pad.right, g_sign_view_pad.bottom);
        SelectObject(mem, op); SelectObject(mem, ob); DeleteObject(border);
        HPEN pen = CreatePen(PS_SOLID, SC(3), RGB(110, 18, 18)); op = SelectObject(mem, pen);
        for (size_t i = 0; i < g_sign_view_strokes.size(); i++) if (g_sign_view_strokes[i].size() >= 2) Polyline(mem, &g_sign_view_strokes[i][0], (int)g_sign_view_strokes[i].size());
        SelectObject(mem, op); DeleteObject(pen);
        BitBlt(dc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldbmp); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY:
        if (g_sign_view_f_title) { DeleteObject(g_sign_view_f_title); g_sign_view_f_title = NULL; }
        if (g_sign_view_f_body) { DeleteObject(g_sign_view_f_body); g_sign_view_f_body = NULL; }
        g_sign_view_wnd = NULL; return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

static void rt_open_sign_view(const string& nick) {
    if (g_sign_view_wnd) { SetForegroundWindow(g_sign_view_wnd); return; }
    string data; bool found = false;
    for (size_t i = 0; i < g_rt_signs.size(); i++) if (g_rt_signs[i].first == nick) { data = g_rt_signs[i].second; found = true; break; }
    if (!found || data.empty()) {
        MessageBoxA(g_game_wnd ? g_game_wnd : NULL, "该玩家的生死状签名数据尚未到达，请稍后再试。", "查看生死状", MB_OK | MB_ICONINFORMATION);
        return;
    }
    vector<vector<POINT>> strokes = rt_parse_sign_data(data);
    if (strokes.empty()) {
        MessageBoxA(g_game_wnd ? g_game_wnd : NULL, "签名数据无法解析，请让对方重新签署一次。", "查看生死状", MB_OK | MB_ICONWARNING);
        return;
    }
    g_sign_view_nick = nick; g_sign_view_strokes = strokes;
    if (!g_sign_view_cls) {
        WNDCLASSEXA wc = { 0 };
        wc.cbSize = sizeof(wc); wc.style = CS_HREDRAW | CS_VREDRAW; wc.lpfnWndProc = SignViewProc;
        wc.hInstance = GetModuleHandleA(NULL); wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
        wc.hbrBackground = NULL; wc.lpszClassName = "LanChatRtSignView";
        RegisterClassExA(&wc); g_sign_view_cls = true;
    }
    int W = SC(560), H = SC(424);
    int sx = GetSystemMetrics(SM_CXSCREEN), sy = GetSystemMetrics(SM_CYSCREEN);
    int x = (sx - W) / 2, y = (sy - H) / 2;
    if (g_game_wnd && IsWindow(g_game_wnd)) { RECT gr; GetWindowRect(g_game_wnd, &gr); x = gr.left + ((gr.right - gr.left) - W) / 2; y = gr.top + ((gr.bottom - gr.top) - H) / 2; }
    string title = "生死状 · " + nick;
    g_sign_view_wnd = CreateWindowExA(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, "LanChatRtSignView", title.c_str(),
        WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, W, H, g_game_wnd, NULL, GetModuleHandleA(NULL), NULL);
    if (g_sign_view_wnd) { ShowWindow(g_sign_view_wnd, SW_SHOW); UpdateWindow(g_sign_view_wnd); SetForegroundWindow(g_sign_view_wnd); }
}

// ==================== 恶魔轮盘赌：道具图鉴帮助窗（深色自绘，双缓冲） ====================
static HWND g_rt_help_wnd = NULL;
static bool g_rt_help_cls = false;
static HFONT g_rt_help_ft = NULL, g_rt_help_fb = NULL;

static LRESULT CALLBACK RtHelpProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_CREATE: {
        g_rt_help_ft = CreateFontA(-SC(20), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Microsoft YaHei");
        g_rt_help_fb = CreateFontA(-SC(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Microsoft YaHei");
        CreateWindowExA(0, "BUTTON", "知道了", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            SC(210), SC(612), SC(160), SC(34), h, (HMENU)1, GetModuleHandleA(NULL), NULL);
        return 0;
    }
    case WM_SIZE: {
        HWND hb = GetDlgItem(h, 1);
        if (hb) { RECT rc; GetClientRect(h, &rc); MoveWindow(hb, (rc.right - SC(160)) / 2, rc.bottom - SC(46), SC(160), SC(34), TRUE); }
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == 1) DestroyWindow(h);
        return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY:
        if (g_rt_help_ft) { DeleteObject(g_rt_help_ft); g_rt_help_ft = NULL; }
        if (g_rt_help_fb) { DeleteObject(g_rt_help_fb); g_rt_help_fb = NULL; }
        g_rt_help_wnd = NULL;
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, cw, ch);
        HGDIOBJ oldbmp = SelectObject(mem, bmp);
        HBRUSH bg = CreateSolidBrush(RGB(26, 28, 36)); FillRect(mem, &rc, bg); DeleteObject(bg);
        SetBkMode(mem, TRANSPARENT);
        if (g_rt_help_ft) {
            HGDIOBJ of = SelectObject(mem, g_rt_help_ft); SetTextColor(mem, RGB(120, 178, 255));
            RECT tr = { SC(24), SC(14), rc.right - SC(24), SC(44) };
            DrawTextA(mem, "恶魔轮盘赌 · 道具图鉴", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            SelectObject(mem, of);
        }
        if (g_rt_help_fb) {
            HGDIOBJ of = SelectObject(mem, g_rt_help_fb); SetTextColor(mem, RGB(190, 196, 208));
            RECT ir = { SC(24), SC(48), rc.right - SC(24), SC(90) };
            DrawTextA(mem, "每人 4 点生命。库存上限 8 件；每次实弹打完重新装填（即一回合）时，存活者各随机获得 2 件道具（种类可重复）。道具不消耗回合，使用后消耗，仅自己回合可使用；对手持有的道具会显示在其座位卡上。", -1, &ir, DT_LEFT | DT_WORDBREAK);
            SelectObject(mem, of);
        }
        struct HItem { const char* name; const char* desc; COLORREF col; };
        static const HItem items[9] = {
            { "放大镜", "私密查看当前膛位是实弹还是空包，仅本人可见。", RGB(120, 200, 255) },
            { "啤酒", "退出当前膛位一发子弹，并重新统计剩余实弹 / 空包数量。", RGB(240, 190, 90) },
            { "香烟", "回复 1 点生命（上限 4 点）；血量已满时使用不会消耗。", RGB(230, 120, 120) },
            { "手铐", "给对手戴上手铐，其下一回合被跳过。", RGB(185, 185, 198) },
            { "手锯", "锯短枪管，下一发实弹造成双倍伤害（朝自己或对手均生效）。", RGB(205, 145, 255) },
            { "肾上腺素", "随机偷取对手一件道具并立即使用；对手无可偷道具时不消耗。", RGB(120, 230, 160) },
            { "逆转器", "翻转当前膛位：实弹变空包、空包变实弹，并重新统计剩余数量。", RGB(110, 210, 235) },
            { "过期药品", "40% 概率回复 2 点生命（不超过 4 点上限），60% 概率损失 1 点生命，可能致命。", RGB(255, 150, 150) },
            { "一次性手机", "随机揭示当前膛位之后某一发子弹是实弹还是空包（不显示当前发）。", RGB(160, 220, 140) },
        };
        int y = SC(96);
        for (int i = 0; i < 9; i++) {
            RECT card = { SC(20), y, rc.right - SC(20), y + SC(52) };
            HBRUSH cb = CreateSolidBrush(RGB(36, 39, 50)); FillRect(mem, &card, cb); DeleteObject(cb);
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(58, 62, 78));
            HGDIOBJ op = SelectObject(mem, pen);
            HBRUSH ob = (HBRUSH)SelectObject(mem, GetStockObject(NULL_BRUSH));
            RoundRect(mem, card.left, card.top, card.right, card.bottom, SC(8), SC(8));
            SelectObject(mem, op); SelectObject(mem, ob); DeleteObject(pen);
            if (g_rt_help_ft) {
                HGDIOBJ of = SelectObject(mem, g_rt_help_ft); SetTextColor(mem, items[i].col);
                RECT nr = { card.left + SC(14), card.top + SC(4), card.left + SC(150), card.top + SC(28) };
                DrawTextA(mem, items[i].name, -1, &nr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                SelectObject(mem, of);
            }
            if (g_rt_help_fb) {
                HGDIOBJ of = SelectObject(mem, g_rt_help_fb); SetTextColor(mem, RGB(214, 218, 228));
                RECT dr = { card.left + SC(14), card.top + SC(28), card.right - SC(12), card.bottom - SC(4) };
                DrawTextA(mem, items[i].desc, -1, &dr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                SelectObject(mem, of);
            }
            y += SC(56);
        }
        BitBlt(dc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldbmp); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcA(h, msg, wp, lp);
}

static void rt_open_help() {
    if (g_rt_help_wnd) { SetForegroundWindow(g_rt_help_wnd); return; }
    if (!g_rt_help_cls) {
        WNDCLASSEXA wc = { 0 };
        wc.cbSize = sizeof(wc); wc.style = CS_HREDRAW | CS_VREDRAW; wc.lpfnWndProc = RtHelpProc;
        wc.hInstance = GetModuleHandleA(NULL); wc.hCursor = LoadCursorA(NULL, IDC_ARROW); wc.hbrBackground = NULL;
        wc.lpszClassName = "LanChatRtHelp";
        RegisterClassExA(&wc); g_rt_help_cls = true;
    }
    int W = SC(580), H = SC(712);
    int sx = GetSystemMetrics(SM_CXSCREEN), sy = GetSystemMetrics(SM_CYSCREEN);
    int x = (sx - W) / 2, y = (sy - H) / 2;
    if (g_game_wnd && IsWindow(g_game_wnd)) { RECT gr; GetWindowRect(g_game_wnd, &gr); x = gr.left + ((gr.right - gr.left) - W) / 2; y = gr.top + ((gr.bottom - gr.top) - H) / 2; }
    g_rt_help_wnd = CreateWindowExA(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, "LanChatRtHelp", "恶魔轮盘赌 · 道具帮助",
        WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, W, H, g_game_wnd, NULL, GetModuleHandleA(NULL), NULL);
    if (g_rt_help_wnd) { ShowWindow(g_rt_help_wnd, SW_SHOW); UpdateWindow(g_rt_help_wnd); SetForegroundWindow(g_rt_help_wnd); }
}

// 轮盘赌房间内的邀请浮层：复用通用 gg_who_geom 几何与 WM_LBUTTONDOWN 点击路由
static void rt_paint_who_panel(HDC dc, int W, int H, const ThemeFull& t, HFONT ht, HFONT hs) {
    if (!g_game_who_on) {
        if (g_game_invite_edit && IsWindowVisible(g_game_invite_edit)) ShowWindow(g_game_invite_edit, SW_HIDE);
        return;
    }
    RECT pr, ie, ib; int ry0, rows;
    gg_who_geom(W, H, pr, ie, ib, ry0, rows);
    gg_round_r(dc, pr, SC(10), t.bg, gg_accent(4));
    RECT tr = { pr.left + SC(14), pr.top + SC(6), pr.right - SC(14), pr.top + SC(40) };
    gg_txt(dc, "邀请谁进来？", tr, t.titlebar_fg, ht, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT box = { ie.left - SC(2), ie.top - SC(2), ib.right + SC(2), ib.bottom + SC(2) };
    gg_round_r(dc, box, SC(7), t.edit_bg, t.status_bg);
    bool ibhv = (g_game_invite_hover == 1);
    gg_round_r(dc, ib, SC(6), ibhv ? gg_accent(4) : t.status_bg, ibhv ? gg_accent(4) : t.status_bg);
    gg_txt(dc, "邀请", ib, ibhv ? RGB(255, 255, 255) : gg_accent(4), hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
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
            gg_txt(dc, "邀请 >", rr, gg_accent(4), hs, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            ry2 += SC(32);
        }
    }
    if (g_game_invite_edit) {
        MoveWindow(g_game_invite_edit, ie.left + SC(5), ie.top + SC(4), ie.right - ie.left - SC(10), ie.bottom - ie.top - SC(8), TRUE);
        if (!IsWindowVisible(g_game_invite_edit)) ShowWindow(g_game_invite_edit, SW_SHOW);
    }
}

// 过场进度缓动：0~0.25 easeOutCubic 弹入，之后保持
static float rt_fx_ease(float p) {
    if (p < 0.25f) { float e = p / 0.25f; return 1.0f - (1.0f - e) * (1.0f - e) * (1.0f - e); }
    return 1.0f;
}
// 过场结尾淡出系数：0.78~1.0 由 1 降到 0
static float rt_fx_fade(float p) { return p > 0.78f ? max(0.0f, (1.0f - p) / 0.22f) : 1.0f; }
// 两色按 k 混合（k=0 为 a，k=1 为 b）
static COLORREF rt_fx_blend(COLORREF a, COLORREF b, float k) {
    int ar = GetRValue(a), ag = GetGValue(a), ab = GetBValue(a);
    int br = GetRValue(b), bg = GetGValue(b), bb = GetBValue(b);
    return RGB((int)(ar + (br - ar) * k), (int)(ag + (bg - ag) * k), (int)(ab + (bb - ab) * k));
}

// 开枪过场：枪口闪光 + 实弹/空包结果字幕，由 [RT_SHOT] 驱动（底图保留，枪身转动动画可见）
static void rt_draw_shot_cutscene(HDC dc, int W, int H, HFONT ht, HFONT hs) {
    if (!g_rt_shot_active) return;
    float p = g_rt_shot_p;
    int cx = W / 2, cy = H / 2;
    if (g_rt_gun_rect.right > g_rt_gun_rect.left) {
        cx = (g_rt_gun_rect.left + g_rt_gun_rect.right) / 2;
        cy = (g_rt_gun_rect.top + g_rt_gun_rect.bottom) / 2;
    }
    // 枪口闪光（前 0.22 秒）：实弹暖橙，空包冷灰蓝
    if (p < 0.22f) {
        float fp = p / 0.22f;
        int R = SC(80) + (int)((1.0f - fp) * SC(170));
        COLORREF fc = g_rt_shot_shell ? RGB(255, 196, 104) : RGB(170, 190, 215);
        HBRUSH fb = CreateSolidBrush(fc);
        HGDIOBJ ob = SelectObject(dc, fb);
        for (int k = 3; k >= 1; k--) {
            int rr = R * k / 3;
            Ellipse(dc, cx - rr, cy - rr, cx + rr, cy + rr);
        }
        SelectObject(dc, ob); DeleteObject(fb);
    }
    string sn = (g_rt_shot_shooter >= 0 && g_rt_shot_shooter < (int)g_rt_players.size()) ? g_rt_players[g_rt_shot_shooter].nick : "?";
    string tn = (g_rt_shot_target >= 0 && g_rt_shot_target < (int)g_rt_players.size()) ? g_rt_players[g_rt_shot_target].nick : "?";
    bool self = g_rt_shot_target == g_rt_shot_shooter;
    string title = g_rt_shot_shell ? "砰！" : "咔哒……";
    string sub;
    if (g_rt_shot_shell) {
        sub = self ? (sn + " 朝自己开枪，HP -" + to_string(g_rt_shot_dmg))
                   : (sn + " 朝 " + tn + " 开枪，HP -" + to_string(g_rt_shot_dmg));
    } else {
        sub = self ? (sn + " 朝自己开枪，空包弹，安然无恙")
                   : (sn + " 朝 " + tn + " 开枪，空包弹，躲过一劫");
    }
    float ease = rt_fx_ease(p), fade = rt_fx_fade(p);
    int rise = (int)((1.0f - ease) * SC(10));
    RECT band = { W / 2 - SC(190), cy - SC(86) + rise, W / 2 + SC(190), cy + SC(58) + rise };
    gg_round_r(dc, band, SC(10), RGB(18, 14, 18), RGB(98, 76, 55));
    COLORREF tc = rt_fx_blend(g_rt_shot_shell ? RGB(255, 96, 78) : RGB(150, 192, 235), RGB(18, 14, 18), 1.0f - fade);
    RECT tr = { band.left, cy - SC(74) + rise, band.right, cy - SC(12) + rise };
    gg_txt(dc, title, tr, tc, ht, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    RECT sr = { band.left, cy + SC(8) + rise, band.right, cy + SC(48) + rise };
    gg_txt(dc, sub, sr, rt_fx_blend(RGB(234, 228, 217), RGB(18, 14, 18), 1.0f - fade), hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

// 道具过场：图标 + 道具名 + 谁使用了它，由 [RT_ITEMFX] 驱动
static void rt_draw_itemfx(HDC dc, int W, int H, HFONT ht, HFONT hs) {
    if (!g_rt_item_active) return;
    float p = g_rt_item_p;
    float ease = rt_fx_ease(p), fade = rt_fx_fade(p);
    int rise = (int)((1.0f - ease) * SC(18));
    int cx = W / 2, cy = H / 2 + rise;
    string sn = (g_rt_item_idx >= 0 && g_rt_item_idx < (int)g_rt_players.size()) ? g_rt_players[g_rt_item_idx].nick : "?";
    string tn = (g_rt_item_tgt >= 0 && g_rt_item_tgt < (int)g_rt_players.size()) ? g_rt_players[g_rt_item_tgt].nick : "";
    string name = (g_rt_item_id >= 1 && g_rt_item_id <= 9) ? rt_item_name(g_rt_item_id) : "?";
    string sub = tn.empty() ? (sn + " 使用了「" + name + "」") : (sn + " 对 " + tn + " 使用了「" + name + "」");
    RECT band = { cx - SC(170), cy - SC(64), cx + SC(170), cy + SC(64) };
    gg_round_r(dc, band, SC(12), RGB(20, 17, 22), RGB(98, 76, 55));
    RECT ir = { cx - SC(34), cy - SC(44), cx + SC(34), cy + SC(2) };
    rt_draw_item_icon(dc, g_rt_item_id, ir, 1, true, hs);
    RECT nr = { band.left, cy + SC(6), band.right, cy + SC(28) };
    gg_txt(dc, name, nr, rt_fx_blend(RGB(228, 194, 124), RGB(20, 17, 22), 1.0f - fade), ht, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    RECT sr = { band.left, cy + SC(30), band.right, cy + SC(54) };
    gg_txt(dc, sub, sr, rt_fx_blend(RGB(234, 228, 217), RGB(20, 17, 22), 1.0f - fade), hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

// 昵称对比：去掉首尾空白/不可见字符。服务端 game_clean 会 trim，本地昵称若带空白就会对不上，
// 导致「房主按钮整排消失」（开始游戏 / 加人机都不见了）
static string rt_trim_ws(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static void rt_paint(HDC dc, int W, int H, const ThemeFull& t, HFONT hf, HFONT ht, HFONT hs) {
    rt_assets_load();
    g_rt_btnn = 0; g_rt_seatn = 0; g_rt_item_btnn = 0;
    for (int i = 0; i < 8; i++) g_rt_btn_act[i].clear();
    if (g_game_edit) ShowWindow(g_game_edit, SW_HIDE);

    // 暗黑赌场背景（AI 素材 cover 铺满）+ 压暗遮罩：按窗口尺寸预渲染缓存，重绘只位块拷贝
    rt_draw_bg_cached(dc, W, H);

    const int pad = SC(18), hd = SC(46);
    const COLORREF C_GOLD = RGB(228, 194, 124), C_TXT = RGB(234, 228, 217), C_SUB = RGB(172, 162, 152),
                   C_PANEL = RGB(20, 17, 21), C_BD = RGB(98, 76, 55), C_RED = RGB(198, 50, 50),
                   C_LIVE = RGB(228, 76, 66), C_BLANK = RGB(94, 148, 218);

    bool started = (g_rt_phase == 5), ended = (g_rt_phase == 3);
    // 房主判定：忽略首尾空白；房主字段为空（房间信息还没到）时按房主处理，避免底部按钮整排消失
    string owner_t = rt_trim_ws(g_game_owner);
    bool is_owner = owner_t.empty() || (owner_t == rt_trim_ws(my_nickname));
    // 人数上限：优先用服务端下发值（轮盘赌 2 或 4），字段异常时回落到 4
    int rt_cap = (g_game_max == 2 || g_game_max == 4) ? g_game_max : 4;
    bool my_turn = started && g_rt_turn == g_rt_my_idx && g_rt_my_idx >= 0;
    bool waiting_sign = (g_rt_phase == 5 && !g_rt_action_started);  // 待签阶段：全员签齐前不行动
    int opp = -1;
    for (int i = 0; i < (int)g_rt_players.size(); i++) if (g_rt_players[i].nick != my_nickname) { opp = i; break; }
    int opp_alive = (opp >= 0 && opp < (int)g_rt_players.size() && g_rt_players[opp].alive) ? 1 : 0;

    // 第二行标题 + 阶段胶囊（右上角给关闭 X 留位）
    RECT ib = { pad, hd + SC(2), W - pad - SC(54), hd + SC(30) };
    gg_txt(dc, "恶魔轮盘赌  #" + to_string(g_game_room_id), ib, C_GOLD, ht, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    string ph = started ? ("对局中 · 第 " + to_string(g_rt_round) + " 回合") : (ended ? "已结束" : "等待开始");
    // 胶囊按文字实际宽度自适应，避免高缩放下文字被截断
    int pillW = SC(104);
    { SIZE phs = { 0, 0 }; HGDIOBJ of = SelectObject(dc, hs); GetTextExtentPoint32A(dc, ph.data(), (int)ph.size(), &phs); SelectObject(dc, of); if (phs.cx > 0) pillW = max(pillW, (int)phs.cx + SC(30)); }
    RECT stt = { W - pad - SC(54) - pillW, hd + SC(3), W - pad - SC(54), hd + SC(29) };
    gg_round_r(dc, stt, SC(13), RGB(34, 22, 24), started ? C_RED : C_BD);
    gg_txt(dc, ph, stt, started ? RGB(255, 216, 202) : C_GOLD, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // 自己回合的 30s 行动倒计时（紧贴阶段胶囊左侧），胶囊底部带线性进度条
    if (my_turn && g_rt_signed && g_rt_action_started) {
        int cd = g_rt_cd_left < 0 ? 0 : g_rt_cd_left;
        COLORREF cdCol = cd <= 10 ? RGB(232, 84, 72) : C_GOLD;
        RECT cr = { stt.left - SC(108), stt.top, stt.left - SC(10), stt.bottom };
        gg_round_r(dc, cr, SC(13), RGB(40, 24, 24), cdCol);
        gg_txt(dc, "倒计时 " + to_string(cd) + "s", cr, cdCol, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        // 进度条：轨道贴胶囊底边，按剩余秒数缩减；≤10s 变红
        RECT tb = { cr.left + SC(10), cr.bottom - SC(5), cr.right - SC(10), cr.bottom - SC(3) };
        gg_round_r(dc, tb, SC(1), RGB(70, 44, 44), RGB(70, 44, 44));
        int fillW = (tb.right - tb.left) * cd / 30;
        if (fillW > SC(2)) {
            RECT fb = { tb.left, tb.top, tb.left + fillW, tb.bottom };
            gg_round_r(dc, fb, SC(1), cdCol, cdCol);
        }
    }

    // 底部按钮统一走 g_rt_btn[8]（道具图标走独立热区，不占这里）
    // 改为「先登记、最后统一排版」：按实测文字宽度分行、贴底堆叠，窄窗/大字号下会自动换行而不会掉到屏幕外
    struct RtBtnDef { string label; bool primary; string act; int w0; };
    vector<RtBtnDef> btns;
    auto addBtn = [&](const string& label, bool primary, const string& act, int bw0 = 128) {
        RtBtnDef d; d.label = label; d.primary = primary; d.act = act; d.w0 = bw0;
        btns.push_back(d);
    };
    // topLimit：按钮区最高只能到这里（避免压住上方面板）。放不下多行时自动回退单行等宽 + 省略号
    auto emitBtns = [&](int topLimit) {
        g_rt_btnn = 0;
        int n = (int)btns.size();
        if (n > 8) n = 8;
        if (n <= 0) return;
        const int gap = SC(10);
        int avail = W - pad * 2;
        if (avail < SC(120)) avail = SC(120);
        vector<int> bw(n, 0);
        HGDIOBJ oldF = SelectObject(dc, hs);
        for (int i = 0; i < n; i++) {
            SIZE tsz = { 0, 0 };
            GetTextExtentPoint32A(dc, btns[i].label.data(), (int)btns[i].label.size(), &tsz);
            int need = (int)tsz.cx + SC(28);
            int want = SC(btns[i].w0);
            bw[i] = need > want ? need : want;
        }
        SelectObject(dc, oldF);
        vector<vector<int>> rows;
        {
            vector<int> cur; int cw = 0;
            for (int i = 0; i < n; i++) {
                int addw = (cur.empty() ? 0 : gap) + bw[i];
                if (!cur.empty() && cw + addw > avail) { rows.push_back(cur); cur.clear(); cw = 0; addw = bw[i]; }
                cur.push_back(i); cw += addw;
            }
            if (!cur.empty()) rows.push_back(cur);
        }
        int bottom = H - SC(20), bh = SC(38), rg = SC(8);
        int space = bottom - topLimit;
        int rn = (int)rows.size();
        if (rn > 1 && rn * SC(24) + (rn - 1) * rg > space) {   // 竖向放不下多行：回退单行等宽
            rows.clear();
            vector<int> all;
            for (int i = 0; i < n; i++) all.push_back(i);
            rows.push_back(all);
            rn = 1;
            int uni = (avail - gap * (n - 1)) / n;
            if (uni < SC(42)) uni = SC(42);
            for (int i = 0; i < n; i++) bw[i] = uni;
        }
        if (rn * bh + (rn - 1) * rg > space) {
            bh = (space - (rn - 1) * rg) / rn;
            if (bh < SC(22)) bh = SC(22);
        }
        int top = bottom - (rn * bh + (rn - 1) * rg);
        if (top < topLimit) top = topLimit;
        int idx = 0;
        for (int r = 0; r < rn && idx < n; r++) {
            int cnt = (int)rows[r].size();
            int sumw = 0;
            for (int k = 0; k < cnt; k++) sumw += bw[rows[r][k]];
            int rowW = sumw + gap * (cnt - 1);
            bool shrink = (cnt > 0 && rowW > avail);
            int uniW = (avail - gap * (cnt - 1)) / cnt;
            if (uniW < SC(42)) uniW = SC(42);
            if (shrink) rowW = uniW * cnt + gap * (cnt - 1);
            int x = pad + (avail - rowW) / 2;
            if (x < pad) x = pad;
            int y = top + r * (bh + rg);
            for (int k = 0; k < cnt && idx < 8; k++) {
                int i = rows[r][k];
                int w = shrink ? uniW : bw[i];
                RECT b = { x, y, x + w, y + bh };
                g_rt_btn[idx] = b; g_rt_btn_act[idx] = btns[i].act;
                bool hv = (g_game_hover == 500 + idx);
                COLORREF f, bdc, tx;
                if (btns[i].primary) { f = hv ? RGB(214, 60, 60) : RGB(158, 34, 34); bdc = f; tx = RGB(255, 255, 255); }
                else { f = hv ? RGB(58, 50, 54) : RGB(34, 29, 33); bdc = C_BD; tx = C_TXT; }
                gg_round_r(dc, b, SC(8), f, bdc);
                gg_txt(dc, btns[i].label, b, tx, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                x += w + gap;
                idx++;
            }
        }
        g_rt_btnn = idx;
    };

    if (!started && !ended) {
        // ===== 等待大厅 =====
        RECT wait = { pad, hd + SC(38), W - pad, H - SC(150) };
        gg_round_r(dc, wait, SC(12), C_PANEL, C_BD);
        RECT wt = { wait.left + SC(20), wait.top + SC(16), wait.right - SC(20), wait.top + SC(44) };
        gg_txt(dc, "恶魔轮盘赌 · 生死状已备（" + to_string((int)g_game_rows.size()) + "/" + to_string(rt_cap) + " 人）", wt, C_GOLD, ht, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT wd = { wait.left + SC(20), wait.top + SC(48), wait.right - SC(20), wait.top + SC(88) };
        gg_txt(dc, "支持 2 或 4 人对局：房主开始，或先加简单 / 困难人机补位；也可邀请在线好友。\n开局后需手写签下生死状（不能打字）；道具每装填随机补发、库存上限 8 件。",
               wd, C_SUB, hs, DT_LEFT | DT_WORDBREAK);
        int ry = wait.top + SC(98);
        RECT mh = { wait.left + SC(20), ry, wait.right - SC(20), ry + SC(24) };
        gg_txt(dc, "当前房间", mh, C_TXT, hf, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        ry += SC(28);
        int nrow = (int)g_game_rows.size();
        if (nrow == 0) {
            RECT e = { wait.left + SC(20), ry, wait.right - SC(20), ry + SC(28) };
            gg_txt(dc, "还没有人，点下方「加简单人机 / 加困难人机」，或「邀请」好友。", e, C_SUB, hs, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        } else {
            for (int i = 0; i < nrow && i < 4; i++) {
                const GameRow& p = g_game_rows[i];
                RECT rr = { wait.left + SC(20), ry, wait.right - SC(20), ry + SC(30) };
                gg_round_r(dc, rr, SC(7), RGB(30, 25, 29), C_BD);
                string nm = p.nick;
                if (p.nick == g_game_owner) nm = "★ " + nm;
                if (p.ai) nm += p.ai_level == 1 ? " · 困难AI" : " · 简单AI";
                if (p.nick == my_nickname) nm += " · 我";
                gg_txt(dc, nm, { rr.left + SC(12), rr.top, rr.right - SC(12), rr.bottom }, C_TXT, hs, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                ry += SC(34);
            }
        }
        if (is_owner) {
            addBtn("开始游戏", true, LC_TAG_GAME_START);
            if ((int)g_game_rows.size() < rt_cap) {
                addBtn("加简单人机", false, "[GAME_ADD_AI]easy");
                addBtn("加困难人机", false, "[GAME_ADD_AI]hard");
            }
        } else {
            addBtn("等待房主开局", false, "", 132);   // 非房主：占位提示，点了不会有动作
        }
        addBtn("道具帮助", false, "rt_help", 96);
        addBtn("邀请", false, "invite", 96);
        addBtn("离开房间", false, "quit", 96);
        emitBtns(H - SC(150) + SC(4));
        rt_paint_who_panel(dc, W, H, t, ht, hs);
        return;
    }

    if (ended) {
        // ===== 结算 =====
        RECT endp = { pad, hd + SC(40), W - pad, H - SC(150) };
        gg_round_r(dc, endp, SC(12), C_PANEL, C_RED);
        string win = "（无人存活）";
        for (int i = 0; i < (int)g_rt_players.size(); i++) if (g_rt_players[i].alive) { win = g_rt_players[i].nick; break; }
        RECT et = { endp.left + SC(20), endp.top + SC(30), endp.right - SC(20), endp.top + SC(70) };
        gg_txt(dc, "本局结束", et, C_RED, ht, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RECT ew = { endp.left + SC(20), endp.top + SC(82), endp.right - SC(20), endp.top + SC(122) };
        gg_txt(dc, "幸存者：" + win, ew, C_GOLD, hf, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (is_owner) addBtn("再来一局", true, LC_TAG_GAME_START);
        addBtn("道具帮助", false, "rt_help", 96);
        addBtn("离开房间", false, "quit", 96);
        emitBtns(H - SC(150) + SC(4));
        rt_paint_who_panel(dc, W, H, t, ht, hs);
        return;
    }

    // ===== 对局中：其他玩家面板（顶部，2 人局 1 个 / 4 人局 3 个） =====
    vector<int> opps;
    for (int i = 0; i < (int)g_rt_players.size(); i++) if (i != g_rt_my_idx) opps.push_back(i);
    int m = (int)opps.size();
    g_rt_sign_view_btn = { 0, 0, 0, 0 };
    int bandTop = hd + SC(36), bandH = SC(86), bandGap = SC(10);
    int bandW = W - 2 * pad;
    int panelW = (m <= 1) ? bandW : (bandW - bandGap * (m - 1)) / m;
    int bandBottom = bandTop + bandH;
    for (int k = 0; k < m; k++) {
        int opp = opps[k];
        if (opp < 0 || opp >= (int)g_rt_players.size()) continue;
        const RtPlayer& p = g_rt_players[opp];
        RECT op = { pad + k * (panelW + bandGap), bandTop, pad + k * (panelW + bandGap) + panelW, bandBottom };
        bool p_cur = my_turn && p.alive;
        bool p_turn = started && g_rt_turn == opp && p.alive;   // 当前行动者（含 AI 思考中）
        bool p_ai_think = p_turn && p.is_ai && g_rt_action_started && !waiting_sign;
        COLORREF edgeCol = p_cur ? C_RED : (p_ai_think ? C_GOLD : C_BD);
        gg_round_r(dc, op, SC(12), C_PANEL, edgeCol);
        if (p_cur || p_ai_think) {
            HPEN pen = CreatePen(PS_SOLID, SC(2), edgeCol);
            HGDIOBJ o = SelectObject(dc, pen); HBRUSH ob = (HBRUSH)SelectObject(dc, GetStockObject(NULL_BRUSH));
            RoundRect(dc, op.left, op.top, op.right, op.bottom, SC(12), SC(12));
            SelectObject(dc, o); SelectObject(dc, ob); DeleteObject(pen);
        }
        string nm = p.nick;
        if (p.nick == g_game_owner) nm = "★ " + nm;
        if (p.is_ai) nm += p.ai_level == 1 ? " · 困难AI" : " · 简单AI";
        RECT nr = { op.left + SC(16), op.top + SC(8), op.right - SC(16), op.top + SC(32) };
        gg_txt(dc, nm, nr, p.alive ? C_TXT : RGB(120, 114, 110), hf, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        rt_draw_hp(dc, op.left + SC(18), op.top + SC(38), p.hp, 4, SC(20));
        if (!p.is_ai && p.signed_) {
            RECT vb = { op.left + SC(120), op.top + SC(40), op.left + SC(224), op.top + SC(62) };
            bool vhv = (g_game_hover == 700);
            gg_round_r(dc, vb, SC(5), vhv ? RGB(96, 68, 42) : RGB(48, 38, 30), C_GOLD);
            gg_txt(dc, "查看生死状", vb, C_GOLD, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            g_rt_sign_view_btn = vb; g_rt_sign_view_nick = p.nick;
        }
        int cnt[10] = { 0 };
        for (size_t q = 0; q < p.items.size(); q++) { int id = p.items[q]; if (id >= 1 && id <= 9) cnt[id]++; }
        int ix = op.right - SC(150);
        for (int id = 1; id <= 9; id++) if (cnt[id] > 0 && ix + SC(56) < op.right - SC(10)) {
            RECT ir = { ix + SC(11), op.top + SC(28), ix + SC(45), op.top + SC(62) };
            rt_draw_item_icon(dc, id, ir, cnt[id], true, hs);
            RECT nr2 = { ix - SC(2), op.top + SC(62), ix + SC(58), op.top + SC(78) };
            gg_txt(dc, rt_item_short(id), nr2, C_SUB, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            ix += SC(56);
        }
        int thinkDots = 1 + (int)(GetTickCount() / 350) % 3;
        string dotStr; for (int z = 0; z < thinkDots; z++) dotStr += ".";
        string st;
        if (!p.alive) st = "已淘汰";
        else if (p_ai_think) st = "思考中" + dotStr;
        else if (p.is_ai) st = waiting_sign ? "人机待命 · 等待签名" : "等待行动";
        else if (p_cur) st = "行动中 · 点击开枪";
        else if (waiting_sign) st = p.signed_ ? "已签名 · 等待全员" : "待签名";
        else st = p.signed_ ? "等待行动" : "待签名";
        RECT sr = { op.right - SC(150), op.top + SC(10), op.right - SC(14), op.top + SC(34) };
        COLORREF stCol = p_cur ? C_RED : (p_ai_think ? C_GOLD : C_SUB);
        gg_txt(dc, st, sr, stCol, hs, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (p.alive && my_turn) { g_rt_seat[g_rt_seatn] = op; g_rt_seat_idx[g_rt_seatn] = opp; g_rt_seatn++; }
    }

    // 中央枪区（左）+ 战斗日志（右）
    int midTop = bandBottom + SC(10), midBot = H - SC(150);
    RECT mid = { pad, midTop, W - pad - SC(258), midBot };
    g_rt_mid_rect = mid;
    RECT logp = { W - pad - SC(248), midTop, W - pad, midBot };
    gg_round_r(dc, mid, SC(12), RGB(15, 13, 16), C_BD);
    gg_round_r(dc, logp, SC(12), RGB(15, 13, 16), C_BD);

    int gunW = (int)((mid.right - mid.left) * 0.66), gunH = gunW * 9 / 16;
    int gunX = mid.left + ((mid.right - mid.left) - gunW) / 2;
    int gunY = mid.top + SC(52);  // 顶部预留枪膛位置条
    if (gunY + gunH > mid.bottom - SC(70)) { gunH = mid.bottom - SC(70) - gunY; gunW = gunH * 16 / 9; gunX = mid.left + ((mid.right - mid.left) - gunW) / 2; }
    int gunCX = gunX + gunW / 2, gunCY = gunY + gunH / 2;
    g_rt_gun_rect = { gunX - SC(12), gunY - SC(12), gunX + gunW + SC(12), gunY + gunH + SC(12) };
    // 枪膛位置条：按剩余发数画槽位（未揭示=问号，不泄露顺序）；手机/放大镜揭示的槽位高亮实/空并标序号
    {
        int n = g_rt_shells;
        if (n > 0 && n <= 8) {
            int sw = SC(30), sh = SC(38), gap = SC(6);
            int totalW = n * sw + (n - 1) * gap;
            int sx = mid.left + ((mid.right - mid.left) - totalW) / 2;
            int sy = mid.top + SC(8);
            for (int s = 1; s <= n; s++) {
                RECT sr = { sx + (s - 1) * (sw + gap), sy, sx + (s - 1) * (sw + gap) + sw, sy + sh };
                int typ = -1;
                for (size_t k = 0; k < g_rt_revealed.size(); k++) if (g_rt_revealed[k].first == s) { typ = g_rt_revealed[k].second; break; }
                COLORREF fill = typ == 1 ? RGB(120, 30, 30) : (typ == 0 ? RGB(28, 50, 92) : RGB(26, 23, 28));
                COLORREF bd = typ == 1 ? C_LIVE : (typ == 0 ? C_BLANK : C_BD);
                gg_round_r(dc, sr, SC(5), fill, s == 1 ? C_GOLD : bd);
                RECT nr = { sr.left, sr.top + SC(1), sr.right, sr.top + SC(13) };
                gg_txt(dc, to_string(s), nr, s == 1 ? C_GOLD : C_SUB, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                RECT tr2 = { sr.left, sr.top + SC(13), sr.right, sr.bottom - SC(2) };
                gg_txt(dc, typ == 1 ? "实" : (typ == 0 ? "空" : "?"), tr2, typ == 1 ? RGB(255, 226, 220) : (typ == 0 ? RGB(220, 234, 255) : C_SUB), hf, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }
    }
    g_rt_gun_cx = gunCX; g_rt_gun_cy = gunCY; g_rt_gun_w = gunW; g_rt_gun_h = gunH;
    float effAng = g_rt_gun_angle;
    int recX = 0, recY = 0;
    if (g_rt_shot_active) {
        float k = g_rt_shot_p;
        float sweep = sinf(k * 3.14159265f) * 24.0f;   // 开枪瞬间枪身扫动，随后回正
        effAng += sweep;
        float kick = sinf(k * 3.14159265f) * SC(10);    // 后坐位移
        recY -= (int)kick;
    }
    if (!g_rt_skip_gun) rt_draw_img_rot(dc, rt_gun_source(gunW, gunH) ? rt_gun_source(gunW, gunH) : g_rt_img_gun, gunCX + recX, gunCY + recY, gunW, gunH, effAng);  // 用预缩放源图，旋转不再重采样原图

    int cy = gunY + gunH + SC(8);
    // 枪膛剩余实/空徽章（服务器开枪后实时递减；只显示数量，不揭示顺序）
    RECT lb1 = { mid.left + SC(18), cy, mid.left + SC(122), cy + SC(24) };
    gg_round_r(dc, lb1, SC(6), RGB(110, 28, 28), C_LIVE);
    gg_txt(dc, "实弹 ×" + to_string(g_rt_live), lb1, RGB(255, 226, 220), hf, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    RECT lb2 = { mid.left + SC(130), cy, mid.left + SC(234), cy + SC(24) };
    gg_round_r(dc, lb2, SC(6), RGB(28, 48, 88), C_BLANK);
    gg_txt(dc, "空包 ×" + to_string(g_rt_blank), lb2, RGB(220, 234, 255), hf, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    gg_txt(dc, "枪膛剩余 " + to_string(g_rt_live + g_rt_blank) + " 发 · 槽位即距下一发的位置，手机/放大镜揭示仅本人可见",
        { mid.left + SC(244), cy, mid.right - SC(14), cy + SC(24) }, C_SUB, hs, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    string tip;
    if (waiting_sign) tip = g_rt_signed ? "你已签署，等待对手签署生死状，全部签完后正式开始…" : "请先点下方「签生死状」手写签名，所有玩家签完后才会开始行动";
    else if (!g_rt_signed) tip = "请先点下方「签生死状」手写签名，签完即可开枪 / 使用道具";
    else if (my_turn) tip = (m > 1) ? "轮到你了：点「朝自己开枪」，或点击上方要瞄准的对手面板；也可使用下方道具" : "轮到你了：点「朝自己开枪」「朝对手开枪」，或使用下方道具";
    else {
        string tw = (g_rt_turn >= 0 && g_rt_turn < (int)g_rt_players.size()) ? g_rt_players[g_rt_turn].nick : string("?");
        bool ai_turn = (g_rt_turn >= 0 && g_rt_turn < (int)g_rt_players.size() && g_rt_players[g_rt_turn].is_ai);
        if (ai_turn) {
            int td = 1 + (int)(GetTickCount() / 350) % 3;
            string dd; for (int z = 0; z < td; z++) dd += ".";
            tip = "等待 " + tw + " 思考中" + dd + "（动画结束后行动）";
        } else {
            tip = "等待 " + tw + " 行动…";
        }
    }
    if (g_game_hover >= 600 && g_game_hover < 610) {
        int hi = g_game_hover - 600;
        if (hi >= 0 && hi < g_rt_item_btnn) { int hid = g_rt_item_btn_id[hi]; if (hid >= 1 && hid <= 9) tip = rt_item_tip(hid); }
    }
    if (!g_rt_local_msg.empty() && GetTickCount() - g_rt_local_msg_tick < 2200) tip = g_rt_local_msg;
    RECT tr = { mid.left + SC(16), mid.bottom - SC(34), mid.right - SC(16), mid.bottom - SC(10) };
    gg_txt(dc, tip, tr, (my_turn && g_rt_signed) ? C_GOLD : C_SUB, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT lgh = { logp.left + SC(14), logp.top + SC(8), logp.right - SC(14), logp.top + SC(30) };
    gg_txt(dc, "战斗记录", lgh, C_GOLD, hf, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    g_rt_log_rect = logp;
    {
        int lx = logp.left + SC(12), lw = logp.right - logp.left - SC(24) - SC(10);  // 右侧预留滚动条
        int topLimit = logp.top + SC(38), bottomLimit = logp.bottom - SC(10), viewH = bottomLimit - topLimit;
        vector<int> lh; int totalH = 0;
        for (size_t i = 0; i < g_game_logs.size(); i++) {
            RECT mr = { lx, 0, lx + lw, 0 };
            if (hs) { HGDIOBJ of = SelectObject(dc, hs); DrawTextA(dc, g_game_logs[i].c_str(), -1, &mr, DT_CALCRECT | DT_WORDBREAK); SelectObject(dc, of); }
            int h = (mr.bottom - mr.top) + SC(6);
            lh.push_back(h); totalH += h;
        }
        int maxScroll = totalH - viewH; if (maxScroll < 0) maxScroll = 0;
        if (g_rt_log_scroll < 0) g_rt_log_scroll = 0;
        if (g_rt_log_scroll > maxScroll) g_rt_log_scroll = maxScroll;
        int off = g_rt_log_scroll;
        int save = SaveDC(dc);
        IntersectClipRect(dc, lx - SC(4), topLimit - SC(2), lx + lw + SC(4), bottomLimit + SC(2));
        int y = bottomLimit + off;   // off=0 最新一行贴底；off 增大整体下移以翻看更早历史
        for (int i = (int)g_game_logs.size() - 1; i >= 0; i--) {
            int h = lh[i], yTop = y - h;
            if (yTop > bottomLimit) { y -= h; continue; }
            if (y < topLimit) break;
            RECT tr3 = { lx, yTop, lx + lw, y };
            bool sysline = (g_game_logs[i].size() > 2 && g_game_logs[i].find("——") == 0) || g_game_logs[i].find("★") == 0;
            gg_txt(dc, g_game_logs[i], tr3, sysline ? C_GOLD : C_TXT, hs, DT_WORDBREAK);
            y -= h;
        }
        RestoreDC(dc, save);
        // 滚动条（仅内容超出时显示）
        if (maxScroll > 0) {
            int sbX = logp.right - SC(7), sbW = SC(4), sbTop = topLimit, sbH = viewH;
            g_rt_log_sb = { sbX - SC(6), sbTop, sbX + sbW + SC(6), sbTop + sbH };
            HBRUSH trb = CreateSolidBrush(RGB(34, 30, 34)); RECT trk = { sbX, sbTop, sbX + sbW, sbTop + sbH }; FillRect(dc, &trk, trb); DeleteObject(trb);
            int thumbH = max(SC(22), (int)(viewH * (double)viewH / totalH));
            int thumbY = sbTop + (int)((viewH - thumbH) * (1.0 - (double)off / maxScroll));  // off=0 滑块在底（最新）
            HBRUSH thb = CreateSolidBrush(off > 0 ? C_GOLD : RGB(120, 92, 64)); RECT th = { sbX, thumbY, sbX + sbW, thumbY + thumbH }; FillRect(dc, &th, thb); DeleteObject(thb);
        } else {
            g_rt_log_sb = { 0, 0, 0, 0 };
        }
        if (off > 0) {
            RECT up = { logp.left + SC(10), topLimit + SC(2), logp.right - SC(14), topLimit + SC(20) };
            gg_round_r(dc, up, SC(4), RGB(40, 30, 20), C_GOLD);
            gg_txt(dc, "▲ 历史记录（滚轮上翻，点此回最新）", up, C_GOLD, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }

    // ===== 自己面板（底部） =====
    RECT me = { pad, H - SC(142), W - pad, H - SC(74) };
    gg_round_r(dc, me, SC(12), C_PANEL, my_turn ? C_RED : C_BD);
    RECT mn = { me.left + SC(16), me.top + SC(8), me.left + SC(200), me.top + SC(30) };
    string mnm = my_nickname;
    if (g_game_owner == my_nickname) mnm = "★ " + mnm;
    mnm += " ·我";
    gg_txt(dc, mnm, mn, C_TXT, hf, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    int myhp = (g_rt_my_idx >= 0 && g_rt_my_idx < (int)g_rt_players.size()) ? g_rt_players[g_rt_my_idx].hp : 4;
    rt_draw_hp(dc, me.left + SC(18), me.top + SC(38), myhp, 4, SC(20));

    int mcnt[10] = { 0 };
    for (size_t k = 0; k < g_rt_my_items.size(); k++) { int id = g_rt_my_items[k]; if (id >= 1 && id <= 9) mcnt[id]++; }
    int ix = me.left + SC(212);
    for (int id = 1; id <= 9; id++) if (mcnt[id] > 0) {
        RECT slot = { ix, me.top + SC(5), ix + SC(74), me.top + SC(66) };
        RECT ir = { slot.left + SC(15), slot.top + SC(2), slot.left + SC(59), slot.top + SC(46) };
        bool en = my_turn && g_rt_signed && g_rt_action_started;
        bool hv = (g_game_hover == 600 + g_rt_item_btnn);
        rt_draw_item_icon(dc, id, ir, mcnt[id], en, hs);
        RECT nr = { slot.left - SC(2), slot.top + SC(46), slot.right + SC(2), slot.bottom - SC(2) };
        gg_txt(dc, rt_item_short(id), nr, en ? C_TXT : C_SUB, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (hv) {
            HPEN pen = CreatePen(PS_SOLID, 2, en ? C_GOLD : RGB(110, 104, 100));
            HGDIOBJ o = SelectObject(dc, pen); HBRUSH ob = (HBRUSH)SelectObject(dc, GetStockObject(NULL_BRUSH));
            RoundRect(dc, slot.left, slot.top, slot.right, slot.bottom, SC(7), SC(7));
            SelectObject(dc, o); SelectObject(dc, ob); DeleteObject(pen);
        }
        if (g_rt_item_btnn < 10) { g_rt_item_btn[g_rt_item_btnn] = slot; g_rt_item_btn_id[g_rt_item_btnn] = id; g_rt_item_btnn++; }
        ix += SC(78);
        if (ix + SC(74) > me.right - SC(12)) break;
    }
    if (g_rt_my_items.empty())
        gg_txt(dc, "暂无道具（每次重新装填补给 2 件，库存上限 8）", { me.left + SC(212), me.top + SC(20), me.right - SC(16), me.top + SC(46) }, C_SUB, hs, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // 底部按钮（对局中；等待/结算已在前面 return）
    if (!g_rt_signed) {
        addBtn("✍ 签生死状（开局后补签）", true, "sign_ui", 210);
    } else {
        addBtn("查看我的生死状", false, "sign_view_self", 150);
    }
    if (my_turn) {
        addBtn("朝自己开枪", true, "[RT_ACT]self", 132);
        if (m == 1 && opp >= 0 && opp_alive) addBtn("朝对手开枪", true, "[RT_ACT]enemy:" + to_string(opp), 132);
    }
    addBtn("道具帮助", false, "rt_help", 96);
    addBtn("离开房间", false, "quit", 96);
    emitBtns(H - SC(142) + SC(4));

    // 邀请浮层（轮盘赌独立绘制，复用通用几何与点击路由）
    rt_paint_who_panel(dc, W, H, t, ht, hs);
    // 开枪过场（最上层）
    rt_draw_shot_cutscene(dc, W, H, ht, hs);
    // 道具过场（最上层）
    rt_draw_itemfx(dc, W, H, ht, hs);
}

// 游戏窗离屏缓冲：跨帧复用，仅在窗口尺寸变化时重建，避免每帧分配/释放整屏 DDB 造成顿帧
static HDC g_gg_off_dc = NULL;
static HBITMAP g_gg_off_bmp = NULL;
static int g_gg_off_w = 0, g_gg_off_h = 0;

static void gg_paint(HWND hwnd, HDC hdc0) {
    RECT rc; GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    if (W < 10 || H < 10) return;
    gg_layout(W, H);
    if (!g_gg_off_dc) g_gg_off_dc = CreateCompatibleDC(hdc0);
    if (!g_gg_off_bmp || g_gg_off_w != W || g_gg_off_h != H) {
        HBITMAP nb = CreateCompatibleBitmap(hdc0, W, H);
        HGDIOBJ prev = SelectObject(g_gg_off_dc, nb);  // 先换入新位图，旧的移出后再删
        if (g_gg_off_bmp) DeleteObject(prev);
        g_gg_off_bmp = nb; g_gg_off_w = W; g_gg_off_h = H;
    }
    HDC dc = g_gg_off_dc;
    ThemeFull& t = g_themes_full[current_theme];
    HBRUSH bgb = CreateSolidBrush(t.bg); FillRect(dc, &rc, bgb); DeleteObject(bgb);
    int hd = SC(46), pad = SC(22);
    HFONT hf = g_font, ht = (g_title_font ? g_title_font : g_font), hs = (g_small_font ? g_small_font : g_font);

    float open_e = gg_ease_out_cubic(g_game_open_p);
    int barW = (int)(W * open_e), barX = (W - barW) / 2, seg = barW / 4;
    for (int i = 0; i < 4; i++) {
        RECT s = { barX + i * seg, 0, barX + (i == 3 ? barW : (i + 1) * seg), SC(3) };
        HBRUSH b = CreateSolidBrush(gg_accent(i + 1)); FillRect(dc, &s, b); DeleteObject(b);
    }
    RECT trc = { pad - (int)((1.0f - open_e) * SC(12)), 0, g_gg_close.left - SC(8), hd };
    gg_txt(dc, "游戏空间", trc, t.normal_fg, ht, DT_LEFT | DT_VCENTER | DT_SINGLELINE);  // 不用 titlebar_fg：浅色主题它是白字，画在浅底上看不清
    if (g_game_hover == 1) { HBRUSH b = CreateSolidBrush(RGB(196, 62, 62)); FillRect(dc, &g_gg_close, b); DeleteObject(b); }
    gg_txt(dc, "X", g_gg_close, (g_game_hover == 1 ? RGB(255, 255, 255) : t.status_fg), hf,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    if (g_game_view == 0) {
        int hallDy = (int)((1.0f - open_e) * SC(18));
        g_gg_hall.top += hallDy; g_gg_hall.bottom += hallDy;
        RECT sub = { pad, hd + SC(8), W - pad, hd + SC(40) };
        gg_txt(dc, "挑一个玩法，拉服务器里的人一起玩，也可以塞几个 AI 玩家进去", sub, t.status_fg, hs,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        for (int i = 0; i < 4; i++) {
            // 四张卡片在幕布掀开后依次弹入：延迟 + 缩放 + 上滑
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
            string tip = (i == 0) ? "狼人夜战 · 5~16 人 · 11 种角色" : ((i == 1) ? "AI 编剧 · 多人搜证" : ((i == 2) ? "AI 出词 · 3~8 人" : "霰弹轮盘 · 2/4 人 · 双档人机"));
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
            for (int i = 0; i < 4; i++) {
                RECT cs = { i * (W / 4), curtainTop, (i == 3 ? W : (i + 1) * (W / 4)), curtainTop + SC(4) };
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
            gg_txt(dc, "局域网联机 · 狼人杀 / 剧本杀 / 谁是卧底 / 恶魔轮盘赌", str, t.status_fg, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            if (g_game_open_p > 0.08f && g_game_open_p < 0.52f) {
                float swp = (g_game_open_p - 0.08f) / 0.44f;
                int bx = (int)(-SC(120) + swp * (W + SC(240)));
                COLORREF glow = RGB((GetRValue(acc) + 255) / 2, (GetGValue(acc) + 255) / 2, (GetBValue(acc) + 255) / 2);
                RECT band = { bx, curtainTop, bx + SC(70), H + curtainTop };
                HBRUSH bb = CreateSolidBrush(glow); FillRect(dc, &band, bb); DeleteObject(bb);
            }
        }
    } else {
        if (g_game_type == 4) { rt_paint(dc, W, H, t, hf, ht, hs); }
        else {
        // 进房转场：左玩家列表从左滑入、右日志从右滑入、底部按钮上滑
        gg_layout_room_buttons(W, H);   // 阶段/房主变化后同步按钮显隐与几何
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
        } else if (g_game_type == 1 && g_game_phase == 6) {
            int rd = 0; for (size_t i = 0; i < g_game_rows.size(); i++)
                for (size_t j = 0; j < g_game_ready.size(); j++) if (g_game_ready[j] == g_game_rows[i].nick) { rd++; break; }
            tip = "全员确认中 " + to_string(rd) + "/" + to_string(g_game_rows.size()) + "：点底部「确认开局」";
            tipc = gg_accent(g_game_type);
        } else if (g_game_type == 1 && g_wolf_skill_mode == 1) {
            tip = "骑士决斗：点左边一名玩家发动（再点一次按钮取消）"; tipc = RGB(230, 170, 60);
        } else if (g_game_type == 1 && g_wolf_skill_mode == 2) {
            tip = "白狼王自爆：点左边一名玩家带走他（再点一次按钮取消）"; tipc = RGB(230, 90, 90);
        } else if (g_game_type == 1 && g_wolf_skill_mode == 3) {
            tip = "丘比特：依次点两名玩家结为情侣（已选 " + to_string(g_wolf_cupid_pick.size()) + "/2）"; tipc = RGB(230, 120, 170);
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

        // 狼人杀板子摘要条（可点角色图鉴；确认阶段房主可取消）
        g_wolf_book_rect = { 0, 0, 0, 0 };
        g_wolf_cancel_rect = { 0, 0, 0, 0 };
        if (g_game_type == 1) {
            RECT br = { pad, hd + SC(66), W - pad, hd + SC(92) };
            gg_round_r(dc, br, SC(7), t.chat_bg, gg_accent(g_game_type));
            string btxt = g_game_board.empty()
                ? "板子未生成：房主点「开始」设置角色数量，全员确认后发牌"
                : ("本局板子：" + g_game_board);
            int rightReserve = SC(96);
            if (g_game_phase == 6 && g_game_owner == my_nickname) rightReserve += SC(80);
            RECT btr = { br.left + SC(10), br.top, br.right - rightReserve, br.bottom };
            gg_txt(dc, btxt, btr, t.status_fg, hs, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            g_wolf_book_rect = { br.right - SC(88), br.top + SC(3), br.right - SC(6), br.bottom - SC(3) };
            bool bhv = (g_game_hover == 410);
            gg_round_r(dc, g_wolf_book_rect, SC(6), bhv ? gg_accent(g_game_type) : t.status_bg,
                       bhv ? gg_accent(g_game_type) : t.status_bg);
            gg_txt(dc, "角色图鉴", g_wolf_book_rect, bhv ? RGB(255,255,255) : gg_accent(g_game_type),
                   hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            if (g_game_phase == 6 && g_game_owner == my_nickname) {
                g_wolf_cancel_rect = { g_wolf_book_rect.left - SC(80), br.top + SC(3),
                                       g_wolf_book_rect.left - SC(6), br.bottom - SC(3) };
                bool chv = (g_game_hover == 411);
                gg_round_r(dc, g_wolf_cancel_rect, SC(6), chv ? t.edit_bg : t.status_bg, t.status_bg);
                gg_txt(dc, "取消开局", g_wolf_cancel_rect, t.normal_fg, hs,
                       DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }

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
            int nameRight = row.right - SC(46);
            if (g_game_type == 1 && g_game_phase == 6) nameRight = row.right - SC(76);
            RECT nr = { row.left + SC(26), row.top, nameRight, row.bottom };
            gg_txt(dc, nm, nr, p.alive ? t.normal_fg : RGB(120, 120, 128), hs,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (g_game_type == 1 && g_game_phase == 6) {
                bool rd = false;
                for (size_t ri = 0; ri < g_game_ready.size(); ri++) if (g_game_ready[ri] == p.nick) { rd = true; break; }
                RECT rr2 = { row.right - SC(72), row.top + SC(4), row.right - SC(8), row.bottom - SC(4) };
                gg_txt(dc, rd ? "✓ 已确认" : "… 待确认", rr2,
                       rd ? RGB(70, 170, 100) : t.status_fg, hs, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }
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
        vector<GgBtnDef> btndefs = gg_room_btn_defs();
        for (int i = 0; i < g_gg_btnn && i < (int)btndefs.size(); i++) {
            const GgBtnDef& bd = btndefs[i];
            bool hv = (g_game_hover == 300 + i);
            bool pri = (bd.id == GG_BTN_PRIMARY);
            bool disabled = !bd.enabled;
            COLORREF f, bdc, tx;
            if (disabled) { f = t.status_bg; bdc = t.status_bg; tx = t.status_fg; }
            else if (pri) { f = hv ? gg_accent(g_game_type) : t.bubble_self; bdc = f; tx = RGB(255, 255, 255); }
            else { f = hv ? t.edit_bg : t.status_bg; bdc = t.status_bg; tx = t.normal_fg; }
            gg_round_r(dc, g_gg_btn[i], SC(7), f, bdc);
            gg_txt(dc, bd.label, g_gg_btn[i], tx, hs, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        bool wolf_room = (g_game_type == 1);
        RECT hint = { pad, H - SC(96), g_gg_btn[0].left - SC(12), H - SC(66) };
        string htxt;
        if (wolf_room && g_game_phase == 6) htxt = "全员确认后自动发牌开局；房主可点摘要条右侧取消";
        else if (wolf_room && g_wolf_skill_mode == 1) htxt = "决斗模式：点一名玩家作为目标";
        else if (wolf_room && g_wolf_skill_mode == 2) htxt = "自爆模式：点一名玩家带走";
        else if (wolf_room && g_wolf_skill_mode == 3) htxt = "连线模式：依次点两名玩家";
        else if (g_game_phase == 1) htxt = "★ 是房主 · 输入后按回车发言";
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
        } // end 非轮盘赌通用房间
    }

    BitBlt(hdc0, 0, 0, W, H, dc, 0, 0, SRCCOPY);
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
                game_send(LC_TAG_GAME_INVITE + txt);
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
        game_send(LC_TAG_GAME_SAY + txt);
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
            game_send(LC_TAG_GAME_INVITE + who);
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
    g_game_board.clear();
    g_game_ready.clear();
    g_wolf_skill_mode = 0;
    g_wolf_cupid_pick.clear();
    g_wolf_board_popup = false;
    if (g_game_wnd) KillTimer(g_game_wnd, 2);
    g_wolf_book_rect = { 0, 0, 0, 0 };
    g_wolf_cancel_rect = { 0, 0, 0, 0 };
    g_game_who_on = 0;
    g_game_who_hover = -1;
    g_game_invite_hover = 0;
    g_game_who.clear();
    g_game_priv_queue.clear();
    g_rt_players.clear(); g_rt_phase = 0; g_rt_turn = -1; g_rt_round = 0;
    g_rt_live = 0; g_rt_blank = 0; g_rt_shells = 0; g_rt_my_idx = -1;
    g_rt_revealed.clear(); g_rt_log_scroll = 0; g_rt_action_started = false;
    g_rt_signs.clear(); g_rt_sign_view_btn = { 0, 0, 0, 0 }; g_rt_sign_view_nick.clear();
    g_rt_btnn = 0; g_rt_seatn = 0; g_rt_item_btnn = 0;
    g_rt_my_items.clear(); g_rt_signed = false; g_rt_action_started = false; g_sign_after_start = false;
    g_rt_shot_active = false; g_rt_shot_p = 1.0f; g_rt_item_active = false; g_rt_item_p = 1.0f;
    if (g_sign_wnd) { DestroyWindow(g_sign_wnd); g_sign_wnd = NULL; }
    if (g_sign_view_wnd) { DestroyWindow(g_sign_view_wnd); g_sign_view_wnd = NULL; }
    if (g_rt_help_wnd) { DestroyWindow(g_rt_help_wnd); g_rt_help_wnd = NULL; }
    for (int i = 0; i < 8; i++) g_rt_btn_act[i].clear();
    if (g_game_invite_edit) ShowWindow(g_game_invite_edit, SW_HIDE);
}

// 进房间统一入口：已在别的房间先退，再发 JOIN。邀请条点击、大厅点行、接受邀请都走这里。
void game_join_room(int id) {
    if (id <= 0) return;
    if (!connected) { notice(g_hwnd, "游戏空间", "还没连上服务器，先连接再进游戏空间。", NOTICE_INFO); return; }
    if (g_game_room_id > 0 && g_game_room_id != id) {
        game_send(LC_TAG_GAME_QUIT);
        game_reset_room_state();
    }
    g_game_logs.clear();
    game_send(LC_TAG_GAME_JOIN + to_string(id));
    if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
}

void game_close() {
    if (!g_game_wnd) return;
    // 关窗 = 退房。以前只 DestroyWindow 不通知服务端，服务端一直以为人还在房里，
    // 大厅就会挂着一个「房主 1/8 等待中」的空房子，别人也进不去。
    if (g_game_room_id > 0 || g_game_view == 1 || g_game_type == 4) {
        game_send(LC_TAG_GAME_QUIT);
        game_reset_room_state();
    }
    g_game_view = 0;
    KillTimer(g_game_wnd, 1);
    if (g_gg_off_bmp) { DeleteObject(g_gg_off_bmp); g_gg_off_bmp = NULL; }
    if (g_gg_off_dc) { DeleteDC(g_gg_off_dc); g_gg_off_dc = NULL; }
    g_gg_off_w = g_gg_off_h = 0;
    if (g_game_edit) { DestroyWindow(g_game_edit); g_game_edit = NULL; }
    if (g_game_invite_edit) { DestroyWindow(g_game_invite_edit); g_game_invite_edit = NULL; }
    DestroyWindow(g_game_wnd);
    g_game_wnd = NULL;
}

static LRESULT CALLBACK GameSpaceProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_game_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 10, 10, hwnd,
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
        if (g_rt_gun_drag) rt_drag_snapshot(hwnd);  // 拖枪期间画面被服务器消息等重绘：刷新快照，避免拖动时拷回旧画面
        return 0;
    }
    case WM_TIMER: {
        if (wp == 2) {
            KillTimer(hwnd, 2);
            if (g_wolf_board_popup && g_game_type == 1 && g_game_phase == 6) {
                g_wolf_board_popup = false;
                bool already = false;
                for (size_t ri = 0; ri < g_game_ready.size(); ri++)
                    if (g_game_ready[ri] == my_nickname) { already = true; break; }
                int rr = wolf_board_confirm_dialog(hwnd, g_game_board, already);
                if (rr == IDOK && !already) game_send(LC_TAG_GAME_READY);
            } else {
                g_wolf_board_popup = false;
            }
            return 0;
        }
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
        // 自己回合 30s 倒计时：过场动画/输入锁期间暂停，避免动画吃掉决策时间
        if (g_game_type == 4 && g_rt_phase == 5 && g_rt_action_started &&
            g_rt_turn == g_rt_my_idx && g_rt_my_idx >= 0 && g_rt_signed) {
            bool cd_locked = g_rt_shot_active || g_rt_item_active || GetTickCount() < g_rt_fx_lock_until;
            if (!cd_locked) {
                g_rt_cd_acc += 16;
                if (g_rt_cd_acc >= 1000) { g_rt_cd_acc -= 1000; if (g_rt_cd_left > 0) g_rt_cd_left--; }
            }
            need = true;
        }
        // AI 思考中：持续刷新省略号与座位高亮
        if (g_game_type == 4 && g_rt_phase == 5 && g_rt_action_started &&
            g_rt_turn >= 0 && g_rt_turn < (int)g_rt_players.size() && g_rt_players[g_rt_turn].is_ai) {
            need = true;
        }
        if (g_rt_shot_active) {
            g_rt_shot_p += 0.032f;   // 约 0.5 秒播完
            if (g_rt_shot_p >= 1.0f) { g_rt_shot_p = 1.0f; g_rt_shot_active = false; }
            need = true;
        }
        if (g_rt_item_active) {
            g_rt_item_p += 0.035f;    // 约 0.47 秒播完
            if (g_rt_item_p >= 1.0f) { g_rt_item_p = 1.0f; g_rt_item_active = false; }
            need = true;
        }
        if (need) InvalidateRect(hwnd, NULL, FALSE);
        else KillTimer(hwnd, 1);
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (g_rt_gun_drag) {
            POINT gc = { (g_rt_gun_rect.left + g_rt_gun_rect.right) / 2, (g_rt_gun_rect.top + g_rt_gun_rect.bottom) / 2 };
            float a = atan2f((float)(pt.y - gc.y), (float)(pt.x - gc.x));
            float da = a - g_rt_gun_last_ang;
            while (da > 3.14159265f) da -= 6.2831853f;
            while (da < -3.14159265f) da += 6.2831853f;
            g_rt_gun_last_ang = a;
            float na = g_rt_gun_angle + da * 180.0f / 3.14159265f;
            if (fabsf(na - g_rt_gun_angle) >= 0.5f) {
                RECT d1, d2, dr;
                rt_gun_bbox(g_rt_gun_angle, d1);      // 旧位置
                g_rt_gun_angle = na;
                rt_gun_bbox(g_rt_gun_angle, d2);      // 新位置
                UnionRect(&dr, &d1, &d2);
                rt_drag_render(hwnd, dr);             // 只重画枪的新旧位置，不整窗重绘
            }
            g_rt_gun_last = pt;
            return 0;
        }
        int hv = -1;
        if (PtInRect(&g_gg_close, pt)) hv = 1;
        for (int i = 0; i < 4; i++) if (g_game_view == 0 && g_gg_card[i].right > 0 && PtInRect(&g_gg_card[i], pt)) hv = 10 + i;
        if (g_game_view == 0 && g_gg_hall.right > 0 && PtInRect(&g_gg_hall, pt)) {
            int rh = SC(34), ry = g_gg_hall.top + (g_gg_inv_on ? SC(46) : SC(10));
            for (size_t i = 0; i < g_game_hall.size(); i++) {
                RECT row = { g_gg_hall.left, ry, g_gg_hall.right, ry + rh };
                if (PtInRect(&row, pt)) { hv = 100 + (int)i; break; }
                ry += rh;
            }
        }
        for (int i = 0; i < g_gg_btnn; i++) if (PtInRect(&g_gg_btn[i], pt)) hv = 300 + i;
        if (g_game_view == 1 && g_game_type == 4) {
            for (int i = 0; i < g_rt_btnn; i++) if (PtInRect(&g_rt_btn[i], pt)) hv = 500 + i;
            for (int i = 0; i < g_rt_seatn; i++) if (PtInRect(&g_rt_seat[i], pt)) hv = 400 + i;
            for (int i = 0; i < g_rt_item_btnn; i++) if (PtInRect(&g_rt_item_btn[i], pt)) hv = 600 + i;
            if (g_rt_sign_view_btn.right > g_rt_sign_view_btn.left && PtInRect(&g_rt_sign_view_btn, pt)) hv = 700;
        }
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
    case WM_LBUTTONUP: {
        if (g_rt_gun_drag) { g_rt_gun_drag = false; ReleaseCapture(); InvalidateRect(hwnd, NULL, FALSE); return 0; }
        return DefWindowProcA(hwnd, msg, wp, lp);
    }
    case WM_MOUSEWHEEL: {
        if (g_game_view == 1 && g_game_type == 4 && !g_game_who_on && g_rt_log_rect.right > g_rt_log_rect.left) {
            POINT wpt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            ScreenToClient(hwnd, &wpt);
            if (PtInRect(&g_rt_log_rect, wpt)) {
                int delta = GET_WHEEL_DELTA_WPARAM(wp);
                g_rt_log_scroll += (delta > 0 ? 1 : -1) * SC(48);  // 滚轮向上(delta>0)翻看更早记录
                if (g_rt_log_scroll < 0) g_rt_log_scroll = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
        }
        return DefWindowProcA(hwnd, msg, wp, lp);
    }
    case WM_LBUTTONDOWN: {
        POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (PtInRect(&g_gg_close, pt)) { game_close(); return 0; }
        if (g_game_view == 1 && g_game_type == 4 && !g_game_who_on) { rt_click(hwnd, pt); InvalidateRect(hwnd, NULL, FALSE); return 0; }  // 邀请浮层打开时放行给通用浮层点击处理
        if (g_game_view == 0) {
            if (g_gg_inv_on) {
                RECT iv = { g_gg_hall.left + SC(12), g_gg_hall.top + SC(8), g_gg_hall.right - SC(12), g_gg_hall.top + SC(38) };
                if (PtInRect(&iv, pt)) { g_gg_inv_on = false; game_join_room(g_gg_inv_id); return 0; }
            }
            for (int i = 0; i < 4; i++) {
                if (g_gg_card[i].right > 0 && PtInRect(&g_gg_card[i], pt)) {
                    if (g_game_room_id != 0) break;
                    // 与服务端建房校验一致：狼人 16、剧本杀 8、谁是卧底 12、轮盘固定 4
                    int cap = (i == 0) ? 16 : (i == 3) ? 4 : (i == 1) ? 8 : 12;
                    game_send(LC_TAG_GAME_NEW + to_string(i + 1) + "|" + to_string(cap));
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
                        game_send(LC_TAG_GAME_INVITE + who);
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
                        game_send(LC_TAG_GAME_INVITE + g_game_who[i]);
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
        if (g_game_type == 1 && PtInRect(&g_wolf_book_rect, pt)) {
            wolf_book_dialog(g_game_wnd);
            return 0;
        }
        if (g_game_type == 1 && PtInRect(&g_wolf_cancel_rect, pt)) {
            game_send(LC_TAG_GAME_RDY_CAN);
            return 0;
        }
        bool btn_owner = (g_game_owner == my_nickname);
        for (int i = 0; i < g_gg_btnn; i++) {
            if (!PtInRect(&g_gg_btn[i], pt)) continue;
            int btn_id = g_gg_btn_id[i];
            if (btn_id == GG_BTN_PRIMARY) {
                // 狼人杀：设置板子 / 确认开局 / 再来一局 / 骑士决斗 / 白狼自爆 / 丘比特连线
                if (g_game_type == 1) {
                    if (g_game_phase == 0 && btn_owner) {
                        int n = (int)g_game_rows.size();
                        if (n < 5) {
                            MessageBoxA(g_game_wnd, "狼人杀至少需要 5 名玩家（含 AI）。\n请先点「加 AI」补到 5 人以上，再点开始。", "无法开始狼人杀", MB_OK | MB_ICONINFORMATION);
                            return 0;
                        }
                        int cfg[12];
                        wolf_recommend_cfg(n, cfg);
                        if (wolf_role_dialog(g_game_wnd, n, cfg) == IDOK) {
                            for (int k = 0; k < 12; k++) g_game_wolf_cfg[k] = cfg[k];
                            char buf[256];
                            sprintf_s(buf, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d",
                                      cfg[0], cfg[1], cfg[2], cfg[3], cfg[4], cfg[5],
                                      cfg[6], cfg[7], cfg[8], cfg[9], cfg[10], cfg[11]);
                            game_send(string(LC_TAG_GAME_START) + buf);
                        }
                    } else if (g_game_phase == 6) {
                        bool already = false;
                        for (size_t ri = 0; ri < g_game_ready.size(); ri++)
                            if (g_game_ready[ri] == my_nickname) { already = true; break; }
                        int rr = wolf_board_confirm_dialog(g_game_wnd, g_game_board, already);
                        if (rr == IDOK && !already) game_send(LC_TAG_GAME_READY);
                    } else if (g_game_phase == 3 && btn_owner) {
                        char buf[256];
                        sprintf_s(buf, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d",
                                  g_game_wolf_cfg[0], g_game_wolf_cfg[1], g_game_wolf_cfg[2], g_game_wolf_cfg[3],
                                  g_game_wolf_cfg[4], g_game_wolf_cfg[5], g_game_wolf_cfg[6], g_game_wolf_cfg[7],
                                  g_game_wolf_cfg[8], g_game_wolf_cfg[9], g_game_wolf_cfg[10], g_game_wolf_cfg[11]);
                        game_send(string(LC_TAG_GAME_START) + buf);
                    } else if (g_game_phase == 1) {
                        if (g_game_myrole.find("骑士") != string::npos) {
                            g_wolf_skill_mode = (g_wolf_skill_mode == 1) ? 0 : 1;
                            g_wolf_cupid_pick.clear();
                        } else if (g_game_myrole.find("白狼王") != string::npos) {
                            g_wolf_skill_mode = (g_wolf_skill_mode == 2) ? 0 : 2;
                            g_wolf_cupid_pick.clear();
                        }
                        InvalidateRect(hwnd, NULL, FALSE);
                    } else if (g_game_phase == 4 && g_game_round == 1 &&
                               g_game_myrole.find("丘比特") != string::npos) {
                        g_wolf_skill_mode = (g_wolf_skill_mode == 3) ? 0 : 3;
                        g_wolf_cupid_pick.clear();
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                } else if (btn_owner && (g_game_phase == 0 || g_game_phase == 3)) {
                    game_send(LC_TAG_GAME_START);
                }
            }
            else if (btn_id == GG_BTN_ADD_AI) {
                if (btn_owner && g_game_phase == 0) game_send(LC_TAG_GAME_ADD_AI);
            }
            else if (btn_id == GG_BTN_BOOK) {
                wolf_book_dialog(g_game_wnd);
            }
            else if (btn_id == GG_BTN_INVITE) {
                char buf[256] = { 0 };
                if (g_game_edit) GetWindowTextA(g_game_edit, buf, 200);
                string who = buf;
                while (!who.empty() && (who.back() == ' ' || who.back() == '\r' || who.back() == '\n')) who.pop_back();
                // 输入框里写了昵称就直接邀请；没写就弹出服务器上可邀请的人
                if (!who.empty()) { game_send(LC_TAG_GAME_INVITE + who); if (g_game_edit) SetWindowTextA(g_game_edit, ""); }
                else game_send(LC_TAG_GAME_WHO);
            }
            else if (btn_id == GG_BTN_QUIT) {
            game_send(LC_TAG_GAME_QUIT);
            game_reset_room_state();
            g_game_view = 0; g_game_vfade = 0.0f; g_game_room_p = 1.0f;
            if (g_game_edit) ShowWindow(g_game_edit, SW_HIDE);
            game_send(LC_TAG_GAME_HALL);
            SetTimer(hwnd, 1, 16, NULL);
        }
            return 0;
        }
        bool row_clickable = (g_game_phase == 2 || g_game_phase == 4 ||
                              (g_game_phase == 1 && g_wolf_skill_mode != 0) ||
                              (!g_game_shot_for.empty() && g_game_shot_for == my_nickname));
        if (PtInRect(&g_gg_players, pt) && row_clickable) {
            int phh = SC(32), py = g_gg_players.top + SC(8);
            for (size_t i = 0; i < g_game_rows.size(); i++) {
                RECT row = { g_gg_players.left, py, g_gg_players.right, py + phh };
                if (PtInRect(&row, pt)) {
                    string target = g_game_rows[i].nick;
                    if (!g_game_shot_for.empty() && g_game_shot_for == my_nickname) {
                        // 开枪阶段：点存活玩家开枪，点自己（已出局）=放弃
                        if (g_game_rows[i].alive || target == my_nickname)
                            game_send(LC_TAG_GAME_SHOT + target);
                    } else if (g_game_phase == 2) {
                        if (g_game_rows[i].alive && target != my_nickname) game_send(LC_TAG_GAME_VOTE + target);
                    } else if (g_game_phase == 1 && g_wolf_skill_mode == 1) {
                        if (g_game_rows[i].alive && target != my_nickname) {
                            game_send(LC_TAG_GAME_DUEL + target);
                            g_wolf_skill_mode = 0;
                        }
                    } else if (g_game_phase == 1 && g_wolf_skill_mode == 2) {
                        if (g_game_rows[i].alive && target != my_nickname) {
                            game_send(LC_TAG_GAME_EXPLODE + target);
                            g_wolf_skill_mode = 0;
                        }
                    } else if (g_game_phase == 4 && g_wolf_skill_mode == 3) {
                        if (g_game_rows[i].alive) {
                            bool already = false;
                            for (size_t k = 0; k < g_wolf_cupid_pick.size(); k++)
                                if (g_wolf_cupid_pick[k] == target) already = true;
                            if (!already) g_wolf_cupid_pick.push_back(target);
                            if (g_wolf_cupid_pick.size() >= 2) {
                                game_send(LC_TAG_GAME_CUPID + g_wolf_cupid_pick[0] + "," + g_wolf_cupid_pick[1]);
                                g_wolf_cupid_pick.clear();
                                g_wolf_skill_mode = 0;
                            }
                            InvalidateRect(hwnd, NULL, FALSE);
                        }
                    } else if (g_game_phase == 4) {
                        game_send(LC_TAG_GAME_ACT + target);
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
    lc_log("game", "打开游戏空间");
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
    game_send(LC_TAG_GAME_HALL);
    g_game_logs.clear();
}

void game_on_server_msg(const string& msg) {
    if (msg.find(LC_TAG_RT_STATE) == 0) {
        vector<string> lines = gg_lines(msg.substr(10));   // LC_TAG_RT_STATE 前缀长 10
        if (!lines.empty()) {
            vector<string> h = gg_split(lines[0], '|');
            int prev_rt_turn = g_rt_turn;
            bool prev_rt_started = g_rt_action_started;
            int prev_rt_phase = g_rt_phase;   // 必须在下面覆盖 g_rt_phase 之前取，否则“开局自动弹生死状”永远不触发
            if (h.size() >= 7) {
                g_game_room_id = atoi(h[0].c_str());
                g_rt_phase = atoi(h[1].c_str());
                g_rt_turn = atoi(h[2].c_str());
                g_rt_round = atoi(h[3].c_str());
                g_rt_live = atoi(h[4].c_str());
                g_rt_blank = atoi(h[5].c_str());
                g_rt_shells = atoi(h[6].c_str());
                g_rt_action_started = (h.size() >= 8 && h[7] == "1");
                g_game_phase = g_rt_phase; g_game_turn = g_rt_turn; g_game_round = g_rt_round;
                // 换回合（含开局首次分配）：重置 30s 倒计时；同一人空包续动不重置
                if (g_rt_action_started && g_rt_phase == 5 &&
                    (g_rt_turn != prev_rt_turn || !prev_rt_started)) {
                    g_rt_cd_left = 30; g_rt_cd_acc = 0;
                }
            }
            g_rt_players.clear(); g_rt_my_idx = -1;
            for (size_t i = 1; i < lines.size(); i++) {
                vector<string> f = gg_split(lines[i], '|');
                if (f.size() < 5) continue;
                RtPlayer p;
                p.nick = f[0]; p.hp = atoi(f[1].c_str()); p.alive = (f[2] == "1");
                p.ai_level = atoi(f[3].c_str()); p.is_ai = (f[4] == "1");
                p.signed_ = (f.size() >= 6 && f[5] == "1");
                p.items.clear();
                if (f.size() >= 7) {
                    vector<string> iids = gg_split(f[6], ',');
                    for (size_t k = 0; k < iids.size(); k++) { int v = atoi(iids[k].c_str()); if (v >= 1 && v <= 9) p.items.push_back(v); }
                }
                g_rt_players.push_back(p);
                if (p.nick == my_nickname) g_rt_my_idx = (int)g_rt_players.size() - 1;
            }
            // 开局瞬间（等待/结束 -> 对局中）：以服务器签名状态为准（再来一局会重置签名），未签则自动弹手写生死状
            if (prev_rt_phase != 5 && g_rt_phase == 5) {
                if (g_rt_my_idx >= 0 && g_rt_my_idx < (int)g_rt_players.size()) g_rt_signed = g_rt_players[g_rt_my_idx].signed_;
                if (!g_rt_signed) rt_open_sign();
            }
            if (g_game_wnd) {
                if (g_game_view != 1) {
                    g_game_view = 1; g_game_vfade = 0.0f; g_game_room_p = 0.0f;
                    SetLayeredWindowAttributes(g_game_wnd, 0, 255, LWA_ALPHA);
                    SetTimer(g_game_wnd, 1, 16, NULL);
                }
                InvalidateRect(g_game_wnd, NULL, FALSE);
            }
        }
        return;
    }
    if (msg.find(LC_TAG_RT_SIGN_IMG) == 0) {
        vector<string> f = gg_split(msg.substr(13), '|');   // LC_TAG_RT_SIGN_IMG 前缀长 13
        if (f.size() >= 3) {
            string sn = f[1], sd = f[2];
            bool found_sd = false;
            for (size_t k = 0; k < g_rt_signs.size(); k++)
                if (g_rt_signs[k].first == sn) { g_rt_signs[k].second = sd; found_sd = true; break; }
            if (!found_sd) g_rt_signs.push_back({ sn, sd });
            if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        }
        return;
    }
    if (msg.find(LC_TAG_RT_SIGN_STATE) == 0) {
        vector<string> f = gg_split(msg.substr(15), '|');   // LC_TAG_RT_SIGN_STATE 前缀长 15
        if (f.size() >= 3) {
            string sn = f[1]; bool on = (f[2] == "1");
            for (size_t i = 0; i < g_rt_players.size(); i++) if (g_rt_players[i].nick == sn) g_rt_players[i].signed_ = on;
            if (sn == my_nickname) g_rt_signed = on;
            if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        }
        return;
    }
    if (msg.find(LC_TAG_RT_SHOT) == 0) {
        vector<string> f = gg_split(msg.substr(9), '|');   // LC_TAG_RT_SHOT 长 9
        if (f.size() >= 4) {
            g_rt_shot_shooter = atoi(f[0].c_str());
            g_rt_shot_target = atoi(f[1].c_str());
            g_rt_shot_shell = atoi(f[2].c_str());
            g_rt_shot_dmg = atoi(f[3].c_str());
            g_rt_shot_active = true;
            g_rt_shot_p = 0.0f;
            g_rt_fx_lock_until = GetTickCount() + 1700;   // 与服务端开枪锁对齐
            if (g_game_wnd) { SetTimer(g_game_wnd, 1, 16, NULL); InvalidateRect(g_game_wnd, NULL, FALSE); }
        }
        return;
    }
    if (msg.find(LC_TAG_RT_ITEMFX) == 0) {
        vector<string> f = gg_split(msg.substr(11), '|');   // LC_TAG_RT_ITEMFX 长 11
        if (f.size() >= 3) {
            g_rt_item_idx = atoi(f[0].c_str());
            g_rt_item_id = atoi(f[1].c_str());
            g_rt_item_tgt = atoi(f[2].c_str());
            g_rt_item_active = true;
            g_rt_item_p = 0.0f;
            g_rt_fx_lock_until = GetTickCount() + 1150;   // 与服务端道具锁对齐
            if (g_game_wnd) { SetTimer(g_game_wnd, 1, 16, NULL); InvalidateRect(g_game_wnd, NULL, FALSE); }
        }
        return;
    }
    if (msg.find(LC_TAG_RT_ITEMS) == 0) {
        vector<string> f = gg_split(msg.substr(10), '|');   // LC_TAG_RT_ITEMS 长 10
        if (f.size() >= 3) {
            g_rt_my_items.clear();
            vector<string> ids = gg_split(f[2], ',');
            for (size_t i = 0; i < ids.size(); i++) { int v = atoi(ids[i].c_str()); if (v >= 1 && v <= 9 && (int)g_rt_my_items.size() < 8) g_rt_my_items.push_back(v); }
            if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        }
        return;
    }
    if (msg.find(LC_TAG_RT_REVEAL) == 0) {
        g_rt_revealed.clear();
        string body = msg.substr(11);   // LC_TAG_RT_REVEAL 长 11
        if (!body.empty()) {
            vector<string> items = gg_split(body, ',');
            for (size_t i = 0; i < items.size(); i++) {
                vector<string> kv = gg_split(items[i], ':');
                if (kv.size() >= 2) { int s = atoi(kv[0].c_str()), t = atoi(kv[1].c_str()); if (s >= 1 && s <= 8) g_rt_revealed.push_back({ s, t }); }
            }
        }
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        return;
    }
    if (msg.find(LC_TAG_RT_PRIV) == 0) {
        g_game_logs.push_back(msg.substr(9));   // LC_TAG_RT_PRIV 长 9
        if (g_game_logs.size() > 400) g_game_logs.erase(g_game_logs.begin(), g_game_logs.begin() + 200);
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        return;
    }
    if (msg.find(LC_TAG_GAME_HALL) == 0) {
        g_game_hall = gg_lines(msg.substr(11));
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        return;
    }
    if (msg.find(LC_TAG_GAME_ROOM) == 0) {
        vector<string> lines = gg_lines(msg.substr(11));
        if (lines.empty()) return;
        vector<string> h = gg_split(lines[0], '|');
        int old_phase = g_game_phase;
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
            g_game_board = (h.size() >= 11) ? h[10] : string("");
            g_game_ready.clear();
            if (h.size() >= 12 && !h[11].empty()) {
                vector<string> rd = gg_split(h[11], ';');
                for (size_t ri = 0; ri < rd.size(); ri++) if (!rd[ri].empty()) g_game_ready.push_back(rd[ri]);
            }
            if (g_game_type == 4 && !g_game_started) { g_rt_signed = false; g_rt_my_items.clear(); }
            if (old_phase != g_game_phase) {
                g_wolf_skill_mode = 0; g_wolf_cupid_pick.clear();
                if (g_game_type == 1 && g_game_phase == 6) {
                    g_wolf_board_popup = true;
                    if (g_game_wnd) SetTimer(g_game_wnd, 2, 450, NULL);
                } else {
                    g_wolf_board_popup = false;
                    if (g_game_wnd) KillTimer(g_game_wnd, 2);
                }
            }
        }
        g_game_rows.clear();
        for (size_t i = 1; i < lines.size(); i++) {
            vector<string> f = gg_split(lines[i], '|');
            if (f.size() < 6) continue;
            GameRow r;
            r.nick = f[0]; r.ai = (f[1] == "1"); r.alive = (f[2] == "1");
            r.votes = atoi(f[3].c_str()); r.say = f[4]; r.voted = (f[5] == "1");
            r.ai_level = (f.size() >= 7) ? atoi(f[6].c_str()) : 0;
            g_game_rows.push_back(r);
        }
        if (g_game_wnd) {
            if (g_game_view != 1) {
                g_game_view = 1; g_game_vfade = 0.0f; g_game_room_p = 0.0f;
                SetLayeredWindowAttributes(g_game_wnd, 0, 255, LWA_ALPHA);
                SetTimer(g_game_wnd, 1, 16, NULL);
            }
            // 输入框常驻：不再按阶段隐藏，避免"看不见输入框"。阶段变化只改框里的灰色提示。
            // 恶魔轮盘赌（type=4）的输入框由 rt_paint 自行布局/显隐，这里跳过避免通用几何覆盖。
            if (g_game_edit && g_game_type != 4) {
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
    if (msg.find(LC_TAG_GAME_LOG) == 0) {
        g_game_logs.push_back(msg.substr(10));
        if (g_game_logs.size() > 400) g_game_logs.erase(g_game_logs.begin(), g_game_logs.begin() + 200);
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        return;
    }
    if (msg.find(LC_TAG_GAME_WORD) == 0) { g_game_myword = msg.substr(11); if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE); return; }
    if (msg.find(LC_TAG_GAME_PRIV) == 0) {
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
    if (msg.find(LC_TAG_GAME_WHO) == 0) {
        g_game_who.clear();
        {
            vector<string> wh = gg_split(msg.substr(10), '|');   // 服务器用 | 分隔在线候选
            for (size_t wi = 0; wi < wh.size(); wi++) {
                string nm = wh[wi];
                while (!nm.empty() && (nm.back() == ' ' || nm.back() == '\r' || nm.back() == '\n')) nm.pop_back();
                if (!nm.empty()) g_game_who.push_back(nm);
            }
        }
        g_game_who_on = 1;
        g_game_who_hover = -1;
        g_game_invite_hover = 0;
        if (g_game_invite_edit) { ShowWindow(g_game_invite_edit, SW_SHOW); SetFocus(g_game_invite_edit); }
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        return;
    }
    if (msg.find(LC_TAG_GAME_ENTER) == 0) {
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
    if (msg.find(LC_TAG_GAME_EXIT) == 0) {
        g_game_room_id = 0; g_game_rows.clear(); g_game_started = false; g_game_phase = 0;
        g_game_myword.clear(); g_game_myrole.clear(); g_game_shot_for.clear(); g_game_who_on = 0; g_game_who.clear();
        g_rt_players.clear(); g_rt_phase = 0; g_rt_turn = -1; g_rt_round = 0; g_rt_my_idx = -1;
        g_rt_btnn = 0; g_rt_seatn = 0; g_rt_item_btnn = 0;
        g_rt_shot_active = false; g_rt_shot_p = 1.0f; g_rt_item_active = false; g_rt_item_p = 1.0f;
        if (g_game_invite_edit) ShowWindow(g_game_invite_edit, SW_HIDE);
        if (g_game_wnd) {
            g_game_view = 0; g_game_vfade = 0.0f; g_game_room_p = 1.0f; SetTimer(g_game_wnd, 1, 16, NULL);
            if (g_game_edit) ShowWindow(g_game_edit, SW_HIDE);
            InvalidateRect(g_game_wnd, NULL, FALSE);
            game_send(LC_TAG_GAME_HALL);
        }
        return;
    }
    if (msg.find(LC_TAG_GAME_ERR) == 0) {
        g_game_logs.push_back("[!] " + msg.substr(10));
        if (g_game_wnd) InvalidateRect(g_game_wnd, NULL, FALSE);
        return;
    }
    if (msg.find(LC_TAG_GAME_INV) == 0) {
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
            g_nick_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
            g_lbl_ip = CreateWindowExA(0, "STATIC", "IP:", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, (HMENU)5002, NULL, NULL);
            g_ip_edit = CreateWindowExA(0, "EDIT", "127.0.0.1", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd, NULL, NULL, NULL);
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
            // v9.0.6 起改为启动前置静默增量更新（见 WinMain 的 lcu::run_startup_update），
            // 不再在主窗口里弹“立即下载/稍后再说”的旧确认框；旧函数保留备查。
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
            layout_client(win_w, win_h); if (g_emoji_show && g_emoji_panel) emoji_panel_toggle(win_w, win_h);
            // v9.0.6 游戏空间是铺满主窗的分层窗（刻意不做拖拽缩放以防逐帧改大小卡顿），
            // 主窗尺寸变化时让它跟随铺满，避免游戏窗停留在旧尺寸。
            if (g_game_wnd && IsWindow(g_game_wnd) && IsWindowVisible(g_game_wnd)) {
                RECT gr;
                if (GetWindowRect(hwnd, &gr) && gr.right - gr.left > SC(400) && gr.bottom - gr.top > SC(300))
                    MoveWindow(g_game_wnd, gr.left, gr.top, gr.right - gr.left, gr.bottom - gr.top, TRUE);
            }
            break;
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
        case WM_ACTIVATE: { if (LOWORD(wp) == WA_INACTIVE) { if (g_emoji_show) emoji_panel_hide(); if (g_at_show) at_panel_hide(); } else { stop_tray_blink(); if (g_unread > 0) { g_unread = 0; InvalidateRect(hwnd, NULL, TRUE); } if (connected) send_msg(LC_TAG_READ); } break; }
        case WM_CLIPBOARD_IMAGE: { check_clipboard_image(); break; }
        case WM_UPDATE_FOUND: {
            UpdateInfo* info = (UpdateInfo*)lp;
            int ur = open_update_dialog(hwnd, info);
            if (ur == IDYES) {
                if (!info->url.empty()) {
                    if (!g_update_dl_busy) {
                        g_update_dl_busy = true;
                        SetWindowTextA(g_status_label, "  正在下载新版本，请稍候...");
                        thread([=]() { update_download_worker(info->url, info->version); }).detach();
                    }
                } else notice(hwnd, "错误", "未找到下载地址", NOTICE_ERROR);
            }
            delete info; break;
        }
        case WM_UPDATE_DONE: {
            UpdateDlResult* r = (UpdateDlResult*)lp;
            if (!r->ok) {
                SetWindowTextA(g_status_label, "  更新包下载失败");
                notice(hwnd, "错误", r->error.c_str(), NOTICE_ERROR);
            } else {
                string ask = "新版本已下载并通过校验：\n" + r->target + "\n\n点「是」立即启动新版本并关闭当前客户端（昵称 / 服务器已记住）；\n点「否」则打开所在文件夹，稍后手动双击新版本。";
                if (notice(hwnd, "更新完成", ask.c_str(), NOTICE_CONFIRM) == IDYES) {
                    ShellExecuteA(NULL, "open", r->target.c_str(), NULL, NULL, SW_SHOWNORMAL);
                    ExitProcess(0);
                } else {
                    string folder = r->target; size_t fp = folder.find_last_of("\\/");
                    if (fp != string::npos) folder = folder.substr(0, fp);
                    ShellExecuteA(NULL, "open", folder.c_str(), NULL, NULL, SW_SHOWNORMAL);
                }
            }
            delete r; break;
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
        case WM_HOTKEY: {
            // v9.0.6 全局热键 Ctrl+Alt+L：显示 / 隐藏主窗（托盘常驻时快速呼出）
            if (wp == 0x4C01) {
                if (IsWindowVisible(hwnd) && !IsIconic(hwnd)) {
                    ShowWindow(hwnd, SW_HIDE);
                } else {
                    ShowWindow(hwnd, SW_SHOW);
                    SetForegroundWindow(hwnd);
                    stop_tray_blink();
                }
            }
            return 0;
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
        case WM_WATCH_OPEN: { watch_open_for_join(); break; }
        case WM_SERVER_CLOSED: { game_close(); start_reconnect(); break; }
case WM_UPLOAD_PROGRESS: {
    UploadProgressMsg* up = (UploadProgressMsg*)lp;
    if (up) { update_upload_bubble(up->file_id, up->pct, up->done, up->name, up->size); delete up; }
    break;
}
case WM_DOWNLOAD_PROGRESS: {
    UploadProgressMsg* up = (UploadProgressMsg*)lp;
    if (up) { update_download_bubble(up->file_id, up->pct, up->done, up->name, up->size, up->failed); delete up; }
    break;
}
        case WM_USER + 100: { EnableWindow(g_conn_btn, TRUE); SetWindowTextA(g_status_label, "  连接失败"); notice(g_hwnd, "连接失败", "无法连接到服务器，请依次检查：\n1. 服务器端是否已启动；\n2. 地址和端口是否正确（默认 8888）；\n3. 两台设备是否在同一局域网，系统防火墙是否放行；\n4. Windows 7 若需云端/更新功能，应安装 KB3140245 并启用 TLS 1.2。", NOTICE_ERROR); break; }
        case WM_USER + 101: {
            connected = true; g_account_bound = false; g_last_online = true;
            SetWindowTextA(g_status_label, ("  已连接 - " + my_nickname).c_str());
            EnableWindow(g_conn_btn, FALSE); EnableWindow(g_nick_edit, FALSE); EnableWindow(g_pwd_edit, FALSE); EnableWindow(g_ip_edit, FALSE);
            if (g_wake_port > 0) send_msg(LC_TAG_UDP + to_string(g_wake_port));
            if (!g_last_room.empty() && g_last_room != "大厅") { current_room = g_last_room; send_msg(LC_TAG_JOINROOM + current_room); }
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
            stop_tray_blink();
            thread(recv_thread, sock).detach(); thread(heartbeat_thread, sock).detach();
            g_last_online = true;
            EnableWindow(g_conn_btn, FALSE);
            EnableWindow(g_nick_edit, FALSE); EnableWindow(g_pwd_edit, FALSE); EnableWindow(g_ip_edit, FALSE);
            SetWindowTextA(g_status_label, ("  已连接 - " + my_nickname).c_str());
            if (!g_acct_email.empty()) send_msg(LC_TAG_BIND + g_acct_email + "|" + g_acct_pwd);
            if (GetForegroundWindow() == g_hwnd) { g_unread = 0; InvalidateRect(g_hwnd, NULL, TRUE); send_msg(LC_TAG_READ); }
            flush_send_outbox();   // v8.9.8 #56: 补发断线期间缓存的聊天消息
            download_resume_all(); // v9.0.2 M3: 重连后对未完成的下行分片发 DL_QUERY 续传
            remember_session();
            break;
        }
        case WM_USER + 106: {
            EnableWindow(g_conn_btn, TRUE);
            EnableWindow(g_nick_edit, TRUE); EnableWindow(g_pwd_edit, TRUE); EnableWindow(g_ip_edit, TRUE);
            SetWindowTextA(g_status_label, "  重连失败，请手动连接");
            notice(g_hwnd, "自动重连失败", "多次自动重连未成功，请检查网络或服务器后手动点击「连接」。", NOTICE_WARN);
            // v9.0.6 托盘闪烁 + 气泡 + 任务栏闪烁，确保用户注意到断线
            start_tray_blink();
            if (g_tray_added) show_balloon("自动重连失败", "多次重连未成功，请检查网络或服务器后手动连接。");
            FlashWindow(g_hwnd, TRUE);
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
                        current_room = new_room; send_msg(LC_TAG_JOINROOM + current_room); g_hist_last_id.clear(); g_hist_busy = false;
                        inline_voice_stop();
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
                apply_font_change(2);
            }
            else if (id == 2032) {
                apply_font_change(-2);
            }
            else if (id == 2033) { inline_voice_stop(); g_group_messages.clear(); recalc_group_layout(); update_group_scrollbar(); InvalidateRect(g_group_canvas, NULL, TRUE); }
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
// ==================== v9.0.6 首次启动连接向导（复用主窗口连接控件与扫描结果窗） ====================
static HWND g_wiz_hwnd = NULL;
static HWND g_wiz_nick = NULL, g_wiz_addr = NULL, g_wiz_status = NULL;
static HFONT g_wiz_f = NULL, g_wiz_ft = NULL;
#define WIZ_ID_NICK 9201
#define WIZ_ID_ADDR 9202
#define WIZ_ID_SCAN 9203
#define WIZ_ID_CONN 9204
#define WIZ_ID_SKIP 9205
#define WIZ_ID_STATUS 9206

static LRESULT CALLBACK WizProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_wiz_f = CreateFontA(-SC(10), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Microsoft YaHei UI");
        g_wiz_ft = CreateFontA(-SC(14), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Microsoft YaHei UI");
        auto addLbl = [&](const char* txt, int x, int y, int w, int hh, bool title) {
            HWND c = CreateWindowExA(0, "STATIC", txt, WS_CHILD | WS_VISIBLE,
                                     SC(x), SC(y), SC(w), SC(hh), h, NULL, GetModuleHandleA(NULL), NULL);
            SendMessageA(c, WM_SETFONT, (WPARAM)(title ? g_wiz_ft : g_wiz_f), TRUE);
            return c;
        };
        addLbl("欢迎使用局域网聊天", 20, 14, 400, 24, true);
        addLbl("三步完成连接：填写昵称 → 选择服务器 → 连接", 20, 40, 400, 18, false);
        addLbl("昵称", 20, 74, 48, 22, false);
        g_wiz_nick = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                     SC(76), SC(70), SC(344), SC(26), h, (HMENU)(INT_PTR)WIZ_ID_NICK,
                                     GetModuleHandleA(NULL), NULL);
        SendMessageA(g_wiz_nick, WM_SETFONT, (WPARAM)g_wiz_f, TRUE);
        addLbl("服务器", 20, 112, 48, 22, false);
        g_wiz_addr = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                     SC(76), SC(108), SC(232), SC(26), h, (HMENU)(INT_PTR)WIZ_ID_ADDR,
                                     GetModuleHandleA(NULL), NULL);
        SendMessageA(g_wiz_addr, WM_SETFONT, (WPARAM)g_wiz_f, TRUE);
        HWND bScan = CreateWindowExA(0, "BUTTON", "扫描局域网",
                                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                      SC(316), SC(107), SC(104), SC(28), h, (HMENU)(INT_PTR)WIZ_ID_SCAN,
                                      GetModuleHandleA(NULL), NULL);
        SendMessageA(bScan, WM_SETFONT, (WPARAM)g_wiz_f, TRUE);
        addLbl("不知道服务器地址？点“扫描局域网”，在弹出的列表中选择服务器；本机测试可填 127.0.0.1:8888。",
               76, 140, 344, 42, false);
        g_wiz_status = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                       SC(20), SC(192), SC(400), SC(22), h, (HMENU)(INT_PTR)WIZ_ID_STATUS,
                                       GetModuleHandleA(NULL), NULL);
        SendMessageA(g_wiz_status, WM_SETFONT, (WPARAM)g_wiz_f, TRUE);
        HWND bSkip = CreateWindowExA(0, "BUTTON", "稍后手动设置",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                     SC(20), SC(246), SC(120), SC(36), h, (HMENU)(INT_PTR)WIZ_ID_SKIP,
                                     GetModuleHandleA(NULL), NULL);
        SendMessageA(bSkip, WM_SETFONT, (WPARAM)g_wiz_f, TRUE);
        HWND bConn = CreateWindowExA(0, "BUTTON", "连接并进入",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                     SC(290), SC(246), SC(130), SC(36), h, (HMENU)(INT_PTR)WIZ_ID_CONN,
                                     GetModuleHandleA(NULL), NULL);
        SendMessageA(bConn, WM_SETFONT, (WPARAM)g_wiz_f, TRUE);
        if (!g_last_nick.empty()) SetWindowTextA(g_wiz_nick, g_last_nick.c_str());
        string addr0 = g_last_addr.empty() ? string("127.0.0.1:8888") : g_last_addr;
        SetWindowTextA(g_wiz_addr, addr0.c_str());
        SetTimer(h, 1, 500, NULL);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(31, 41, 55));
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp;
        if (!d || d->CtlType != ODT_BUTTON) break;
        bool primary = (d->CtlID == WIZ_ID_CONN);
        COLORREF fill = primary ? RGB(37, 99, 235) : RGB(245, 247, 250);
        if (d->itemState & ODS_SELECTED) fill = primary ? RGB(29, 78, 216) : RGB(226, 231, 239);
        HBRUSH br = CreateSolidBrush(fill);
        FillRect(d->hDC, &d->rcItem, br);
        DeleteObject(br);
        if (!primary) {
            HPEN pn = CreatePen(PS_SOLID, 1, RGB(209, 213, 219));
            HGDIOBJ op = SelectObject(d->hDC, pn);
            HBRUSH ob = (HBRUSH)SelectObject(d->hDC, GetStockObject(NULL_BRUSH));
            Rectangle(d->hDC, d->rcItem.left, d->rcItem.top, d->rcItem.right, d->rcItem.bottom);
            SelectObject(d->hDC, op); SelectObject(d->hDC, ob); DeleteObject(pn);
        }
        char txt[64] = { 0 };
        GetWindowTextA(d->hwndItem, txt, 64);
        SetBkMode(d->hDC, TRANSPARENT);
        SetTextColor(d->hDC, primary ? RGB(255, 255, 255) : RGB(55, 65, 81));
        HGDIOBJ of = SelectObject(d->hDC, g_wiz_f);
        DrawTextA(d->hDC, txt, -1, &d->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(d->hDC, of);
        if (GetFocus() == d->hwndItem) {
            RECT fr = d->rcItem; InflateRect(&fr, -4, -4);
            DrawFocusRect(d->hDC, &fr);
        }
        return TRUE;
    }
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(h, NULL, TRUE);
        return 0;
    case WM_COMMAND: {
        if (HIWORD(wp) != BN_CLICKED) break;
        int id = LOWORD(wp);
        if (id == WIZ_ID_SCAN) {
            SetWindowTextA(g_wiz_status, "正在扫描局域网…请在弹出的列表中选择服务器。");
            scan_lan_servers(true);
        } else if (id == WIZ_ID_CONN) {
            char nick[128] = { 0 }, addr[256] = { 0 };
            GetWindowTextA(g_wiz_nick, nick, 128);
            GetWindowTextA(g_wiz_addr, addr, 256);
            if (!nick[0]) { SetWindowTextA(g_wiz_status, "请先输入昵称。"); SetFocus(g_wiz_nick); break; }
            if (!addr[0]) strcpy(addr, "127.0.0.1:8888");
            SetWindowTextA(g_nick_edit, nick);
            SetWindowTextA(g_ip_edit, addr);
            SetWindowTextA(g_wiz_status, "正在连接…若失败请检查服务器启动、地址端口与防火墙。");
            do_connect();
        } else if (id == WIZ_ID_SKIP) {
            DestroyWindow(h);
        }
        return 0;
    }
    case WM_TIMER: {
        if (wp != 1) break;
        // 扫描结果窗选中服务器后会写入主窗口 g_ip_edit，同步回向导输入框
        if (g_ip_edit && IsWindow(g_ip_edit) && g_wiz_addr) {
            char a[256] = { 0 }, c[256] = { 0 };
            GetWindowTextA(g_ip_edit, a, 256);
            GetWindowTextA(g_wiz_addr, c, 256);
            if (strcmp(a, c) != 0) SetWindowTextA(g_wiz_addr, a);
        }
        if (connected) DestroyWindow(h);
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        KillTimer(h, 1);
        if (g_wiz_f) { DeleteObject(g_wiz_f); g_wiz_f = NULL; }
        if (g_wiz_ft) { DeleteObject(g_wiz_ft); g_wiz_ft = NULL; }
        g_wiz_hwnd = NULL; g_wiz_nick = g_wiz_addr = g_wiz_status = NULL;
        return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

void show_connect_wizard(HWND owner) {
    if (g_wiz_hwnd && IsWindow(g_wiz_hwnd)) {
        SetForegroundWindow(g_wiz_hwnd);
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSA wc = {};
        wc.lpfnWndProc = WizProc;
        wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = "LanChatWizV906";
        RegisterClassA(&wc);
        registered = true;
    }
    int W = SC(440), H = SC(300);
    int x = (GetSystemMetrics(SM_CXSCREEN) - W) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - H) / 2;
    HWND own = owner ? owner : g_hwnd;
    g_wiz_hwnd = CreateWindowExA(WS_EX_TOOLWINDOW, "LanChatWizV906", "连接向导",
                                 WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
                                 x, y, W, H, own, NULL, GetModuleHandleA(NULL), NULL);
    if (g_wiz_hwnd) {
        ShowWindow(g_wiz_hwnd, SW_SHOW);
        UpdateWindow(g_wiz_hwnd);
        SetForegroundWindow(g_wiz_hwnd);
    }
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR lpCmdLine, int nS) {
    // 增量更新引擎命令行自测：client_vX.exe --lcu-test <manifestUrl> <root> client [--apply] [--out f]
    {
        int lcuArgc = 0;
        LPWSTR* lcuArgv = CommandLineToArgvW(GetCommandLineW(), &lcuArgc);
        if (lcuArgv) {
            int lcuRc = lcu::maybe_cli_test(lcuArgc, lcuArgv);
            LocalFree(lcuArgv);
            if (lcuRc >= 0) return lcuRc;
        }
    }
    load_winhttp_cli(); load_clipboard_api(); EnableDPIAware();
    // v9.0.6 Win7 兼容：TLS1.2 不可用时在更新前给出明确引导（局域网功能不受影响）。
    if (lc_win7_tls12_missing()) {
        MessageBoxA(NULL, lc_tls_guidance_text(), "LAN CHAT 兼容性提示",
                    MB_OK | MB_ICONWARNING | MB_TOPMOST);
    }
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    { HDC dc0 = GetDC(NULL); int dpi0 = GetDeviceCaps(dc0, LOGPIXELSY); ReleaseDC(NULL, dc0); if (dpi0 < 96) dpi0 = 96; g_scale100 = dpi0 * 100 / 96; g_titlebar_h = SC(40); }
    SetConsoleOutputCP(936); SetConsoleCP(936);
    INITCOMMONCONTROLSEX icex; icex.dwSize = sizeof(icex); icex.dwICC = ICC_STANDARD_CLASSES; InitCommonControlsEx(&icex);
    WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
    char path[MAX_PATH]; GetModuleFileNameA(NULL, path, MAX_PATH);
    string dir = path; size_t ps = dir.find_last_of("\\/"); if (ps != string::npos) dir = dir.substr(0, ps + 1);
    config_path = dir + "client_config.ini";
    load_config();
    SetUnhandledExceptionFilter(lc_crash_filter);
    set_terminate(lc_terminate_handler);
    lc_log("start", "客户端启动 v" MY_VERSION);
    // v9.0.6 Steam 式启动前置增量更新：先更新，再播入场动画；无确认、带进度、失败放行；
    // 返回 RESTART 时助手已接管重启
    {
        lcu::LcuResult lr = lcu::run_startup_update(hi, "client", MY_VERSION, g_auto_update,
                                                   GITEE_OWNER, GITEE_REPO);
        if (lr == lcu::LCU_RESTART) ExitProcess(0);
    }
    ShowStartupSplash(hi);
    WNDCLASSA wc = {}; wc.lpfnWndProc = WndProc; wc.hInstance = hi; wc.lpszClassName = "ClientV883";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hIcon = LoadIconA(hi, MAKEINTRESOURCEA(1)); wc.hbrBackground = NULL; RegisterClassA(&wc);
    int cpx = win_x, cpy = win_y;
    if (cpx != CW_USEDEFAULT) cpx = SC(cpx);
    if (cpy != CW_USEDEFAULT) cpy = SC(cpy);
    g_hwnd = CreateWindowExA(0, "ClientV883", ("局域网聊天客户端 v" MY_VERSION), WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_CLIPCHILDREN, cpx, cpy, SC(win_w), SC(win_h), NULL, NULL, hi, NULL);
    kill_gray_frame(g_hwnd);   // v8.9.6: 去掉选中时那圈灰边
    if (!g_hwnd) { notice(NULL, "错误", "创建窗口失败！", NOTICE_ERROR); return 1; }
    MARGINS margins = { 1, 1, 1, 1 }; DwmExtendFrameIntoClientArea(g_hwnd, &margins);
    ShowWindow(g_hwnd, SW_SHOWNORMAL); UpdateWindow(g_hwnd); ensure_window_on_screen(g_hwnd); force_main_foreground(g_hwnd);
    // v9.0.6 全局呼出热键（被其他程序占用时静默跳过，不影响启动）
    if (!RegisterHotKey(g_hwnd, 0x4C01, MOD_CONTROL | MOD_ALT, 'L'))
        lc_log("hotkey", "Ctrl+Alt+L 注册失败（可能已被其他程序占用）");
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
    // v9.0.6 首次启动（无昵称记录）且非 --relink 恢复时，弹出连接向导；可跳过，设置窗可重开。
    if (g_last_nick.empty() && cmd.find("--relink") == string::npos) {
        show_connect_wizard(g_hwnd);
    }
    MSG m;
    while (running && GetMessage(&m, NULL, 0, 0)) {
        // v9.0.6 主窗全局 Ctrl+F 打开消息搜索（焦点在输入框也生效）
        if (m.message == WM_KEYDOWN && m.wParam == 'F' &&
            (GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) {
            show_search_dialog();
            continue;
        }
        // 全局字号缩放：Ctrl+滚轮 / Ctrl+= / Ctrl+- / Ctrl+0，派发前拦截，焦点在输入框也生效
        if (m.message == WM_MOUSEWHEEL && (GetKeyState(VK_CONTROL) & 0x8000)) {
            apply_font_change(GET_WHEEL_DELTA_WPARAM(m.wParam) > 0 ? 2 : -2);
            continue;
        }
        if (m.message == WM_KEYDOWN && (GetKeyState(VK_CONTROL) & 0x8000)) {
            if (m.wParam == VK_OEM_PLUS || m.wParam == '=' || m.wParam == VK_ADD) { apply_font_change(2); continue; }
            if (m.wParam == VK_OEM_MINUS || m.wParam == VK_SUBTRACT) { apply_font_change(-2); continue; }
            if (m.wParam == '0') { apply_font_size(20); continue; }
        }
        TranslateMessage(&m); DispatchMessage(&m);
    }
    ExitProcess(0);
    return 0;
}