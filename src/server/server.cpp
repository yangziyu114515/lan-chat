#define _WINSOCKAPI_
#define _WIN32_WINNT 0x0600
#define WINVER 0x0600

#include <winsock2.h>
#include <windows.h>
#include <commctrl.h>
#include <richedit.h>
#include <commdlg.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <gdiplus.h>
#include <string>
#include <thread>
#include <mutex>
#include <algorithm>
#include <map>
#include <set>
#include <vector>
#include <deque>
#include <fstream>
#include <iterator>
#include <sstream>
#include <ctime>
#include <math.h>
#include <functional>
#include <memory>
#include <atomic>
#include <cstdio>
#include <cstdarg>

// v9.0.2 S3 服务器内置播放器前向声明（定义在媒体区之后）
static std::string srv_media_kind(const std::string& fn);
static void srv_open_media_player(const std::string& path, const std::string& name);
static void srv_gdip_init();
static std::wstring srv_gbk_w(const std::string& s);
static void srv_ensure_video_thumb(size_t idx);
static void srv_thumb_notify();
struct SrvVoiceInline;
static void srv_voice_toggle(size_t idx);
static void srv_voice_seek_ratio(float r);
static void srv_voice_cycle_rate();
static void srv_voice_stop();
static int srv_voice_poll();
static void srv_voice_dbg(const char* fmt, ...);

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")

using namespace std;

// ============ WinHTTP 动态加载 ============
typedef PVOID HINTERNET;
typedef unsigned short INTERNET_PORT;
#define INTERNET_DEFAULT_HTTP_PORT      80
#define INTERNET_DEFAULT_HTTPS_PORT     443
#define WINHTTP_ACCESS_TYPE_DEFAULT_PROXY 0
#define WINHTTP_NO_PROXY_NAME           NULL
#define WINHTTP_NO_PROXY_BYPASS         NULL
#define WINHTTP_NO_REFERER              NULL
#define WINHTTP_DEFAULT_ACCEPT_TYPES    NULL
#define WINHTTP_NO_ADDITIONAL_HEADERS   NULL
#define WINHTTP_NO_REQUEST_DATA         NULL
#define WINHTTP_FLAG_SECURE             0x00800000
#define WINHTTP_ADDREQ_FLAG_ADD         0x20000000
#define WINHTTP_OPTION_SECURE_PROTOCOLS 84
#define WINHTTP_OPTION_REDIRECT_POLICY  110
#define WINHTTP_OPTION_SECURITY_FLAGS   31
#define SECURITY_FLAG_IGNORE_UNKNOWN_CA         0x00000100
#define SECURITY_FLAG_IGNORE_CERT_DATE_INVALID  0x00002000
#define SECURITY_FLAG_IGNORE_CERT_CN_INVALID    0x00001000
#define SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE   0x00000200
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
typedef BOOL (WINAPI *pWinHttpQueryHeaders)(HINTERNET, DWORD, LPCWSTR, LPVOID, LPDWORD, LPVOID);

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
static pWinHttpQueryHeaders _WinHttpQueryHeaders = NULL;

bool load_winhttp_srv() {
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
    _WinHttpQueryHeaders = (pWinHttpQueryHeaders)GetProcAddress(h, "WinHttpQueryHeaders");
    return _WinHttpOpen != NULL;
}

// ============ 配置与全局变量 ============
#include "protocol.h"
#define MY_VERSION "9.0.4"
#define GITEE_OWNER "yangziyu114515"
#define GITEE_REPO  "lan-chat"
#define WM_UPDATE_FOUND (WM_USER + 500)
#define WM_TRAYICON (WM_USER + 300)
// 认证后在线用户上限（权威闸门）：登录时在 clients_mutex 内原子检查并 push 入表，高并发也不会突破。
const int MAX_CLIENTS = 100;
const int PORT = 8888;
int g_port = PORT;      // 实际监听端口
int g_pref_port = PORT; // v8.9.2: 上次成功监听的端口，写进 server_config.ini
long long g_max_upload_mb = 20480; // v9.0.2 M3: 单文件上传上限 MB，0=不限（流式落盘，受磁盘约束）

struct RoomInfo { string name; bool is_private; string password; };
struct UserInfo { string nickname, room, ip; bool muted; time_t join_time, last_active; int message_count; int udp_port; };

// ===== v8.9.6: 每连接的协议版本 =====
// 老客户端不会发 [HELLO]，就一直是默认的 "0"，所有新报文对它降级成纯文本。
map<SOCKET, string> g_conn_ver;
mutex g_ver_mutex;

// 解析 "8.9.6" 这类版本号并比较：a 是否 >= b
static bool ver_ge(const string& a, int b1, int b2, int b3) {
    int x1 = 0, x2 = 0, x3 = 0;
    if (sscanf(a.c_str(), "%d.%d.%d", &x1, &x2, &x3) < 1) return false;
    if (x1 != b1) return x1 > b1;
    if (x2 != b2) return x2 > b2;
    return x3 >= b3;
}

static string conn_ver(SOCKET s) {
    lock_guard<mutex> lk(g_ver_mutex);
    auto it = g_conn_ver.find(s);
    return (it == g_conn_ver.end()) ? string("0") : it->second;
}

static void conn_ver_set(SOCKET s, const string& v) {
    lock_guard<mutex> lk(g_ver_mutex);
    g_conn_ver[s] = v;
}

static void conn_ver_del(SOCKET s) {
    lock_guard<mutex> lk(g_ver_mutex);
    g_conn_ver.erase(s);
}

// 这个连接支持 8.9.5 之后的新报文吗
static bool conn_is_new(SOCKET s) { return ver_ge(conn_ver(s), 8, 9, 5); }

// v9.0.2 P0-c: 支持下行分片 [DL_*]（≥9.0.2）
static bool conn_is_dl(SOCKET s) { return ver_ge(conn_ver(s), 9, 0, 2); }

// v9.0.3 P1: 一起看 [WATCH_*] 信令（≥9.0.3 才收发，旧端直接收不到原文）
static bool conn_is_watch(SOCKET s) { return ver_ge(conn_ver(s), 9, 0, 3); }

// 连接结束时清掉版本记录（异常退出也能落到）
struct VerGuard { SOCKET s; VerGuard(SOCKET x) : s(x) {} ~VerGuard() { conn_ver_del(s); } };

vector<SOCKET> clients;

map<SOCKET, UserInfo> users;
mutex clients_mutex, god_mutex, g_banned_mutex, g_words_mutex, g_msg_mutex, g_uploads_mutex;
recursive_mutex log_mutex;
map<string, RoomInfo> rooms_map;
set<string> g_banned_ips;
vector<SOCKET> god_subscribers;
atomic<bool> server_running(true);   // v8.9.5: 跨线程读写，改成原子量
SOCKET g_listen_sock = INVALID_SOCKET;

// 客户端更新 / 掉线召回：记住昵称与其原房间，等它自动回来
struct PendingReturn { string room; time_t when; };
map<string, PendingReturn> g_pending_return;
mutex g_pending_mutex;

// 本地账号（昵称 + 密码，不依赖邮箱）
map<string, string> g_accounts;
mutex g_acc_mutex;
string g_accounts_path;

void accounts_load() {
    ifstream f(g_accounts_path.c_str());
    if (!f) return;
    string line;
    while (getline(f, line)) {
        size_t p = line.find('|');
        if (p == string::npos) continue;
        string n = line.substr(0, p), pw = line.substr(p + 1);
        if (!n.empty()) g_accounts[n] = pw;
    }
    f.close();
}
void accounts_save() {
    // v8.9.5: 先写 .tmp 再原子改名，写一半崩溃也不会把原文件写坏
    string tmp = g_accounts_path + ".tmp";
    {
        ofstream f(tmp.c_str(), ios::trunc);
        if (!f) return;
        for (auto& kv : g_accounts) f << kv.first << "|" << kv.second << "\n";
        f.flush(); f.close();
    }
    MoveFileExA(tmp.c_str(), g_accounts_path.c_str(), MOVEFILE_REPLACE_EXISTING);
}
// 账号设置（随账号迁移，登录后拉取/保存）
map<string, string> g_acc_settings;
mutex g_set_mutex;
string g_acc_set_path;

void acc_settings_load() {
    ifstream f(g_acc_set_path.c_str());
    if (!f) return;
    string line;
    while (getline(f, line)) {
        size_t p = line.find('|');
        if (p == string::npos) continue;
        string n = line.substr(0, p), v = line.substr(p + 1);
        if (!n.empty()) g_acc_settings[n] = v;
    }
    f.close();
}
void acc_settings_save() {
    string tmp = g_acc_set_path + ".tmp";
    {
        ofstream f(tmp.c_str(), ios::trunc);
        if (!f) return;
        for (auto& kv : g_acc_settings) f << kv.first << "|" << kv.second << "\n";
        f.flush(); f.close();
    }
    MoveFileExA(tmp.c_str(), g_acc_set_path.c_str(), MOVEFILE_REPLACE_EXISTING);
}


string server_ip = "127.0.0.1";
string server_password = "";
bool password_enabled = false;
string g_server_tag = "局域网聊天服务器";
ofstream chat_log;

struct MessageRecord { string msg_id; SOCKET sender; string sender_nick, room; time_t send_time; string content; };
map<string, MessageRecord> g_msg_records;

// v9.0.2 M3: 上行会话改为流式落盘（ofstream 按块偏移写），不再全量 vector<char> 缓存
struct UploadSession { string file_id, filename, save_path, part_path; long long total_size, received; int next_pct; string room, sender_nick; time_t last_active; unique_ptr<ofstream> out; set<int> received_chunks; };
map<string, UploadSession> g_uploads;

// ===== v9.0.2 P0-c: 服务器→客户端下行分片 [DL_*] 发送侧数据源（断线 QUERY 续传用） =====
const int DL_CHUNK_SIZE = 256 * 1024;   // 下行块 256KB（局域网可调）
struct DlFile { string file_id, filename, path, room, sender; long long total; time_t last_active; };
map<string, DlFile> g_dl_files;
mutex g_dl_mutex;

map<string, bool> g_ai_stop;
mutex g_ai_stop_mutex;

// ===== v9.0.4 M1：内嵌密钥不再写在本文件 =====
// 真实密钥放在同目录的 secrets_local.h（已加入 .gitignore，不进版本库，发布源码包也不带它）。
// 找不到该文件时下面各项为 0：AI 按“未配置密钥”处理，可改用 server_config.ini；Supabase 同理回退 ini。
#if defined(__has_include)
#  if __has_include("secrets_local.h")
#    include "secrets_local.h"
#    define LC_SECRETS_LOCAL 1
#  endif
#endif
#ifndef LC_SECRETS_LOCAL
const unsigned char AI_KEY_ENC[] = {0};
const int AI_KEY_LEN = 0;
static const unsigned char SB_KEY_ENC[] = {0};
static const int SB_KEY_LEN = 0;
static const unsigned char SB_CT_ENC[] = {0};
static const int SB_CT_LEN = 0;
static const char* SB_URL_2 = "";
#endif
const unsigned char AI_KEY_XOR = 0x5A;
string g_ai_api_key = "";
string g_ai_model = "deepseek-chat";
string g_ai_hard_model = "deepseek-v4.1-pro";   // 恶魔轮盘赌困难人机默认模型；ini 的 ai_hard_model 可覆盖（显式留空则回退 g_ai_model）
string g_admin_nick = "123";

string g_ai_system =
    "You are a helpful assistant. "
    "You have these tools: get_current_time, get_online_users, get_room_list, calculate, web_search. "
    "IMPORTANT RULES: "
    "1. For news or current events, MUST use web_search. "
    "2. Use plain text for explanations. When you show code, wrap it in a ``` fenced block with the language tag (for example ```cpp). Do not use bold, italic, headings or other markdown outside code blocks; no emojis. "
    "3. Reply in the same language as the user.";

void decrypt_ai_key() {
    g_ai_api_key.clear();
    for (int i = 0; i < AI_KEY_LEN; i++) g_ai_api_key += (char)(AI_KEY_ENC[i] ^ AI_KEY_XOR);
}

struct AIContext { vector<pair<string, string>> history; time_t last_active; };
map<string, AIContext> g_ai_contexts;
mutex g_ai_ctx_mutex;

HWND g_hwnd = NULL, g_log, g_users, g_rooms, g_notice_edit, g_status, g_room_edit, g_ip_label;
HWND g_tb_min = NULL, g_tb_close = NULL, g_tb_quit = NULL;
int g_tb_h = 0;
HWND g_chat_edit = NULL, g_chat_btn = NULL, g_emoji_btn = NULL, g_file_btn = NULL, g_mic_btn = NULL;
HWND g_room_pwd_edit, g_room_private_check, g_pwd_edit, g_pwd_check, g_pwd_status;
HWND g_kick_btn, g_mute_btn, g_unmute_btn, g_refresh_btn, g_del_room_btn, g_add_room_btn, g_help_btn, g_settings_btn;
HWND g_send_notice_btn, g_log_title, g_users_title, g_rooms_title, g_notice_label, g_room_label;
HWND g_font_up_btn, g_font_down_btn, g_line1, g_line2, g_ban_ip_edit, g_ban_ip_btn, g_unban_ip_btn, g_banlist_btn;
HFONT g_font, g_title_font, g_small_font, g_section_font;
HBRUSH g_bg, g_panel_bg, g_edit_bg, g_status_bg;
int current_font_size = 15, win_w = 1210, win_h = 840;
NOTIFYICONDATAA g_nid;
bool g_tray_added = false;

COLORREF g_c_bg = RGB(243, 245, 249), g_c_panel = RGB(255, 255, 255), g_c_section = RGB(28, 39, 56);
COLORREF g_c_edit = RGB(252, 252, 254), g_c_status_bg = RGB(225, 228, 235), g_c_status_fg = RGB(70, 80, 95);
COLORREF g_c_text = RGB(36, 46, 62);
#define COLOR_BG           g_c_bg
#define COLOR_PANEL_BG     g_c_panel
#define COLOR_SECTION_FG   g_c_section
#define COLOR_EDIT_BG      g_c_edit
#define COLOR_STATUS_BG    g_c_status_bg
#define COLOR_STATUS_FG    g_c_status_fg
bool g_dark_theme = false;
HWND g_dark_check = NULL;

// ============ 基础工具 ============
string get_time_str() {
    time_t n = time(0); char b[20];
    strftime(b, sizeof(b), "%H:%M:%S", localtime(&n));
    return b;
}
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
        int eidx = -1; int tlen = 0; (void)eidx; (void)emoji_token_len;  // 服务器端不渲染彩色表情，:code: 按纯文本显示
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

// ===== v8.9.3 服务端聊天记录：自绘视图（支持彩色表情，取代原来的 EDIT） =====
#define WM_SRV_LOG_REFRESH (WM_APP + 30)
#define WM_SRV_THUMB_DONE  (WM_APP + 32)
static const int SRV_LOG_PAD = 12;
static vector<string> g_srv_logs;
static vector<COLORREF> g_srv_log_colors;
static vector<int> g_srv_log_h;
static vector<int> g_srv_log_kind;       // 0普通日志 1管理员气泡 2媒体卡片
static vector<string> g_srv_log_open;    // 双击打开的本地路径（空=不可点）
static size_t g_srv_log_measured = 0;
static int g_srv_log_wrap = 0;
static int g_srv_log_scroll = 0;
static int g_srv_log_total = 0;
static bool g_srv_log_bottom = true;
static vector<string> g_srv_log_room;     // 每条日志所属房间（""=全局系统日志，所有房间视图都显示）
static string g_srv_chat_room = "大厅";   // 当前聊天视图选中的房间
static vector<string> g_srv_log_sender;   // 聊天消息昵称（空=系统日志）
static vector<string> g_srv_log_time;     // 聊天消息时间 HH:MM:SS
static vector<int> g_srv_log_self;         // 1=管理员自己发的气泡
static vector<int> g_srv_log_bw;          // 气泡实际宽度（kind=1/3）
static vector<string> g_srv_log_thumb;    // 视频缩略图 jpg 路径（kind=2 视频）
static vector<int> g_srv_log_thumb_state; // 0待生成 1生成中 2完成 3失败

// v9.0.2 #122 服务器聊天区语音条（内联 VLC 音频播放，不弹窗）
#define SRV_VI_TIMER (WM_APP + 31)
static const int SRV_VOICE_BAR_H = 40;
struct SrvVoiceGeom { RECT btn, bar, rate; int bar_x, bar_w, bar_y; };
struct SrvVoiceInline {
    void* inst; void* media; void* player;
    string path; int state; long long pos_ms, dur_ms; float rate;
    bool dragging; int drag_idx; RECT drag_bar;
    SrvVoiceInline() : inst(NULL), media(NULL), player(NULL), state(0), pos_ms(0), dur_ms(0), rate(1.0f), dragging(false), drag_idx(-1) { drag_bar = { 0, 0, 0, 0 }; }
};
static SrvVoiceInline g_srv_vi;
static bool srv_is_voice_log(size_t i);
static int srv_voice_sec_of(size_t i);
static int srv_voice_bubble_w(int wrap, int sec);
static void srv_voice_bar_layout(int x, int y, int w, int h, SrvVoiceGeom& g);

static bool srv_log_visible(size_t i) {
    if (i >= g_srv_log_room.size()) return true;
    const string& r = g_srv_log_room[i];
    return r.empty() || r == g_srv_chat_room;
}
static int srv_log_bubble_w(int kind, int wrap) {
    if (kind == 2) return wrap + 16;
    if (kind == 1 || kind == 3) {
        int w = (int)(wrap * 0.74);
        if (w < 180) w = 180;
        if (w > wrap - 8) w = wrap - 8;
        return w;
    }
    return wrap;
}
// 聊天气泡（kind=1/3）几何：自适应宽度 + 昵称/时间头部 + 正文，返回整条消息高度
static int srv_chat_geom(HDC dc, size_t i, int wrap, int& bw) {
    int kind = (i < g_srv_log_kind.size()) ? g_srv_log_kind[i] : 0;
    if (kind != 1 && kind != 3) { bw = wrap; return g_srv_log_h[i]; }
    if (srv_is_voice_log(i)) {
        int sec = srv_voice_sec_of(i);
        int cw = srv_voice_bubble_w(wrap, sec);
        bw = cw + 2 * SRV_LOG_PAD;
        int vheader = (current_font_size - 4) + 8;
        int vbh = vheader + SRV_VOICE_BAR_H + SRV_LOG_PAD;
        g_srv_log_bw[i] = bw;
        return vbh;
    }
    int maxw = wrap - 2 * SRV_LOG_PAD - 44;
    if (maxw < 160) maxw = 160;
    string txt = g_srv_logs[i];
    int natural = 0;
    if (dc && !txt.empty()) { SIZE sz; if (GetTextExtentPoint32A(dc, txt.c_str(), (int)txt.size(), &sz)) natural = sz.cx; }
    int cw = natural + 6;
    if (cw > maxw) cw = maxw;
    if (cw < 120) cw = 120;
    bw = cw + 2 * SRV_LOG_PAD;
    int text_h = rich_text_layout(dc, txt, 0, 0, cw, false, 0);
    int header_h = (current_font_size - 4) + 8;
    int bh = header_h + text_h + SRV_LOG_PAD;
    g_srv_log_bw[i] = bw;
    return bh;
}
// v9.0.2 #121 服务器聊天区视频卡片几何
static bool srv_is_video_log(size_t i) {
    if (i >= g_srv_log_kind.size() || g_srv_log_kind[i] != 2) return false;
    if (i >= g_srv_log_open.size() || g_srv_log_open[i].empty()) return false;
    return srv_media_kind(g_srv_log_open[i]) == "视频";
}
static int srv_media_card_w(int wrap) {
    int cw = 220;
    int avail = wrap - 2 * SRV_LOG_PAD - 8;
    if (avail < cw) cw = avail;
    if (cw < 150) cw = 150;
    return cw;
}
static int srv_media_card_h(int wrap) {
    int cw = srv_media_card_w(wrap);
    return cw * 9 / 16 + 30;
}
static RECT srv_media_card_rect_at(int wrap, int top_y) {
    int cw = srv_media_card_w(wrap);
    return { SRV_LOG_PAD, top_y, SRV_LOG_PAD + cw, top_y + srv_media_card_h(wrap) };
}
static void srv_log_layout(HWND h) {
    RECT rc; GetClientRect(h, &rc);
    int wrap = rc.right - SRV_LOG_PAD * 2;
    if (wrap < 60) wrap = 60;
    if (wrap != g_srv_log_wrap) {
        g_srv_log_wrap = wrap; g_srv_log_h.assign(g_srv_logs.size(), 0); g_srv_log_measured = 0;
    }
    if (g_srv_log_h.size() > g_srv_logs.size()) g_srv_log_h.resize(g_srv_logs.size());
    if (g_srv_log_measured > g_srv_logs.size()) g_srv_log_measured = g_srv_logs.size();
    if (g_srv_log_measured < g_srv_logs.size()) {
        if (g_srv_log_h.size() != g_srv_logs.size()) g_srv_log_h.resize(g_srv_logs.size(), 0);
        HDC dc = GetDC(h);
        HFONT of = (HFONT)SelectObject(dc, g_font);
        for (size_t i = g_srv_log_measured; i < g_srv_logs.size(); i++) {
            int kind = (i < g_srv_log_kind.size()) ? g_srv_log_kind[i] : 0;
            if (kind == 1 || kind == 3) {
                int bw = 0;
                g_srv_log_h[i] = srv_chat_geom(dc, i, wrap, bw);
            } else if (kind == 2 && srv_is_video_log(i)) {
                g_srv_log_h[i] = srv_media_card_h(wrap);
            } else {
                g_srv_log_h[i] = rich_text_layout(dc, g_srv_logs[i], 0, 0, wrap, false, 0);
            }
        }
        SelectObject(dc, of); ReleaseDC(h, dc);
        g_srv_log_measured = g_srv_logs.size();
    }
    g_srv_log_total = SRV_LOG_PAD;
    for (size_t i = 0; i < g_srv_log_h.size(); i++)
        if (srv_log_visible(i)) g_srv_log_total += g_srv_log_h[i] + 4;
    int page = rc.bottom;
    int maxpos = g_srv_log_total - page; if (maxpos < 0) maxpos = 0;
    if (g_srv_log_bottom) g_srv_log_scroll = maxpos;
    if (g_srv_log_scroll > maxpos) g_srv_log_scroll = maxpos;
    if (g_srv_log_scroll < 0) g_srv_log_scroll = 0;
    SCROLLINFO si = { sizeof(si) };
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0; si.nMax = g_srv_log_total > 0 ? g_srv_log_total - 1 : 0;
    si.nPage = page > 0 ? page : 1; si.nPos = g_srv_log_scroll;
    SetScrollInfo(h, SB_VERT, &si, TRUE);
}

// v9.0.2 #121 服务器聊天区视频卡片绘制（缩略图 + 播放钮 + 文件名/大小）
static void srv_draw_media_card(HDC mem, size_t i, int x, int y, int w, int h) {
    srv_gdip_init();
    srv_ensure_video_thumb(i);
    string path = (i < g_srv_log_open.size()) ? g_srv_log_open[i] : "";
    string thumb = (i < g_srv_log_thumb.size()) ? g_srv_log_thumb[i] : "";
    int tstate = (i < g_srv_log_thumb_state.size()) ? g_srv_log_thumb_state[i] : 0;
    bool has_thumb = (tstate == 2 && !thumb.empty() && GetFileAttributesA(thumb.c_str()) != INVALID_FILE_ATTRIBUTES);
    COLORREF card_bg = g_dark_theme ? RGB(34, 44, 66) : RGB(255, 255, 255);
    COLORREF card_bd = g_dark_theme ? RGB(58, 70, 96) : RGB(222, 228, 238);
    HBRUSH cb = CreateSolidBrush(card_bg); HPEN cp = CreatePen(PS_SOLID, 1, card_bd);
    HBRUSH ocb = (HBRUSH)SelectObject(mem, cb); HPEN ocp = (HPEN)SelectObject(mem, cp);
    RoundRect(mem, x, y, x + w, y + h, 10, 10);
    SelectObject(mem, ocb); SelectObject(mem, ocp); DeleteObject(cb); DeleteObject(cp);
    int tx = x + 6, ty = y + 6, tw = w - 12, th = tw * 9 / 16;
    HBRUSH tb = CreateSolidBrush(RGB(22, 26, 34));
    HBRUSH otb = (HBRUSH)SelectObject(mem, tb);
    HPEN np = (HPEN)GetStockObject(NULL_PEN); HPEN onp = (HPEN)SelectObject(mem, np);
    RoundRect(mem, tx, ty, tx + tw, ty + th, 8, 8);
    SelectObject(mem, otb); SelectObject(mem, onp); DeleteObject(tb);
    if (has_thumb) {
        Gdiplus::Graphics g(mem);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        Gdiplus::Image* im = Gdiplus::Image::FromFile(srv_gbk_w(thumb).c_str());
        if (im && im->GetLastStatus() == Gdiplus::Ok && im->GetWidth() > 0) {
            Gdiplus::GraphicsPath gp; int r = 8;
            gp.AddArc(tx, ty, r * 2, r * 2, 180, 90);
            gp.AddArc(tx + tw - r * 2, ty, r * 2, r * 2, 270, 90);
            gp.AddArc(tx + tw - r * 2, ty + th - r * 2, r * 2, r * 2, 0, 90);
            gp.AddArc(tx, ty + th - r * 2, r * 2, r * 2, 90, 90);
            gp.CloseFigure();
            g.SetClip(&gp); g.DrawImage(im, tx, ty, tw, th); g.ResetClip();
        }
        if (im) delete im;
    } else {
        HFONT sf = CreateFontA(-(current_font_size - 5), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
        HFONT osf = (HFONT)SelectObject(mem, sf);
        SetBkMode(mem, TRANSPARENT); SetTextColor(mem, RGB(150, 160, 178));
        string lbl = (tstate == 1) ? "缩略图生成中…" : "视频";
        RECT lr = { tx, ty + th - 22, tx + tw, ty + th - 4 };
        DrawTextA(mem, lbl.c_str(), -1, &lr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(mem, osf); DeleteObject(sf);
    }
    int br = tw < 180 ? 18 : 22, bcx = tx + tw / 2, bcy = ty + th / 2;
    {
        Gdiplus::Graphics g(mem);
        Gdiplus::SolidBrush ov(Gdiplus::Color(150, 0, 0, 0));
        g.FillEllipse(&ov, (float)(bcx - br), (float)(bcy - br), (float)(br * 2), (float)(br * 2));
        Gdiplus::SolidBrush wb(Gdiplus::Color(235, 255, 255, 255));
        Gdiplus::PointF tri[3] = { Gdiplus::PointF((float)(bcx - br * 0.32f), (float)(bcy - br * 0.42f)), Gdiplus::PointF((float)(bcx - br * 0.32f), (float)(bcy + br * 0.42f)), Gdiplus::PointF((float)(bcx + br * 0.42f), (float)bcy) };
        g.FillPolygon(&wb, tri, 3);
    }
    string fn = path; size_t ps = fn.find_last_of("\\/"); if (ps != string::npos) fn = fn.substr(ps + 1);
    long long fsize = 0;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &fad)) {
        LARGE_INTEGER li; li.HighPart = fad.nFileSizeHigh; li.LowPart = fad.nFileSizeLow; fsize = li.QuadPart;
    }
    char szb[32]; string szs;
    if (fsize >= 1024LL * 1024) snprintf(szb, sizeof(szb), "%.1f MB", fsize / 1048576.0);
    else if (fsize >= 1024) snprintf(szb, sizeof(szb), "%.0f KB", fsize / 1024.0);
    else snprintf(szb, sizeof(szb), "%lld B", fsize);
    szs = szb;
    int info_y = ty + th + 2;
    HFONT nf = CreateFontA(-(current_font_size - 5), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT onf = (HFONT)SelectObject(mem, nf);
    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem, g_c_text);
    RECT nr = { x + 8, info_y, x + w - 72, info_y + 20 };
    DrawTextA(mem, fn.c_str(), -1, &nr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SetTextColor(mem, g_c_section);
    RECT sr = { x + w - 66, info_y, x + w - 8, info_y + 20 };
    DrawTextA(mem, szs.c_str(), -1, &sr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(mem, onf); DeleteObject(nf);
}

// ===== v9.0.2 #122 服务器聊天区语音条（内联播放）=====
static void srv_fill_round(HDC mem, int x, int y, int w, int h, int radius, COLORREF c) {
    if (w <= 0 || h <= 0) return;
    HBRUSH b = CreateSolidBrush(c); HPEN np = (HPEN)GetStockObject(NULL_PEN);
    HBRUSH ob = (HBRUSH)SelectObject(mem, b); HPEN op = (HPEN)SelectObject(mem, np);
    RoundRect(mem, x, y, x + w, y + h, radius, radius);
    SelectObject(mem, ob); SelectObject(mem, op); DeleteObject(b);
}
static bool srv_is_voice_log(size_t i) {
    if (i >= g_srv_log_kind.size() || g_srv_log_kind[i] != 1) return false;
    if (i >= g_srv_log_open.size() || g_srv_log_open[i].empty()) return false;
    return srv_media_kind(g_srv_log_open[i]) == "音频";
}
static int srv_voice_sec_of(size_t i) {
    if (i >= g_srv_logs.size()) return 0;
    string t = g_srv_logs[i];
    size_t p = t.find("语音");
    if (p == string::npos) return 0;
    string s = t.substr(p + 2);
    size_t a = s.find_first_of("0123456789");
    if (a == string::npos) return 0;
    size_t b = s.find_first_not_of("0123456789:", a);
    string num = s.substr(a, b == string::npos ? string::npos : b - a);
    size_t colon = num.find(':');
    if (colon != string::npos) {
        int m = atoi(num.substr(0, colon).c_str());
        int sec = atoi(num.substr(colon + 1).c_str());
        return m * 60 + sec;
    }
    return atoi(num.c_str());
}
static int srv_voice_bubble_w(int wrap, int sec) {
    int w = 176 + (sec < 60 ? sec : 60) * 3;
    int avail = wrap - 2 * SRV_LOG_PAD - 44;
    if (avail < 150) avail = 150;
    if (w > avail) w = avail;
    if (w < 176) w = 176;
    return w;
}
static void srv_voice_bar_layout(int x, int y, int w, int h, SrvVoiceGeom& g) {
    int bs = 28;
    int by = y + (h - bs) / 2;
    g.btn = { x + 2, by, x + 2 + bs, by + bs };
    int rate_w = 34, time_w = 32;
    int right = x + w;
    int ry = y + (h - 22) / 2;
    g.rate = { right - rate_w - 2, ry, right - 2, ry + 22 };
    int time_x = g.rate.left - time_w - 4;
    g.bar_x = g.btn.right + 8;
    g.bar_w = time_x - 6 - g.bar_x;
    if (g.bar_w < 24) g.bar_w = 24;
    g.bar_y = y + h / 2 - 2;
    g.bar = { g.bar_x, g.bar_y, g.bar_x + g.bar_w, g.bar_y + 4 };
}
static void srv_voice_bubble_rect_at(size_t i, int wrap, int top_y, int hh, RECT& br) {
    int sec = srv_voice_sec_of(i);
    int cw = srv_voice_bubble_w(wrap, sec);
    int bw = cw + 2 * SRV_LOG_PAD;   // 气泡总宽，须与 srv_chat_geom/paint 一致（内容宽 + 左右内边距）
    bool self = (i < g_srv_log_self.size()) && g_srv_log_self[i] == 1;
    const int AV = 32, GAP = 10;
    int ax = self ? (wrap + SRV_LOG_PAD - AV) : SRV_LOG_PAD;
    int bx = self ? (ax - GAP - bw) : (ax + AV + GAP);
    if (bx < SRV_LOG_PAD + AV + GAP) bx = SRV_LOG_PAD + AV + GAP;
    br = { bx, top_y, bx + bw, top_y + hh };
}
static void srv_draw_voice_bar(HDC mem, size_t i, int x, int y, int w, int h, bool self) {
    string path = (i < g_srv_log_open.size()) ? g_srv_log_open[i] : "";
    bool active = (!g_srv_vi.path.empty() && g_srv_vi.path == path && g_srv_vi.player);
    int st = active ? g_srv_vi.state : 0;
    int secs = srv_voice_sec_of(i);
    COLORREF sub = self ? RGB(222, 236, 250) : (g_dark_theme ? RGB(178, 188, 208) : RGB(120, 130, 145));
    COLORREF track = self ? RGB(214, 234, 250) : (g_dark_theme ? RGB(70, 82, 104) : RGB(205, 212, 222));
    COLORREF fill = self ? RGB(255, 255, 255) : RGB(60, 150, 240);
    COLORREF btn_bg = self ? RGB(255, 255, 255) : RGB(60, 150, 240);
    COLORREF btn_fg = self ? RGB(0, 110, 210) : RGB(255, 255, 255);
    SrvVoiceGeom g;
    srv_voice_bar_layout(x, y, w, h, g);
    HBRUSH bb = CreateSolidBrush(btn_bg); HPEN np = (HPEN)GetStockObject(NULL_PEN);
    HBRUSH ob = (HBRUSH)SelectObject(mem, bb); HPEN op = (HPEN)SelectObject(mem, np);
    Ellipse(mem, g.btn.left, g.btn.top, g.btn.right, g.btn.bottom);
    SelectObject(mem, ob); SelectObject(mem, op); DeleteObject(bb);
    HBRUSH ib = CreateSolidBrush(btn_fg); HPEN ip = CreatePen(PS_SOLID, 1, btn_fg);
    HBRUSH oib = (HBRUSH)SelectObject(mem, ib); HPEN oip = (HPEN)SelectObject(mem, ip);
    int cx = (g.btn.left + g.btn.right) / 2, cy = (g.btn.top + g.btn.bottom) / 2;
    if (st == 1) {
        RECT r1 = { cx - 4, cy - 6, cx - 1, cy + 6 }; FillRect(mem, &r1, ib);
        RECT r2 = { cx + 1, cy - 6, cx + 4, cy + 6 }; FillRect(mem, &r2, ib);
    } else {
        POINT tri[3] = { { cx - 4, cy - 6 }, { cx - 4, cy + 6 }, { cx + 6, cy } }; Polygon(mem, tri, 3);
    }
    SelectObject(mem, oib); SelectObject(mem, oip); DeleteObject(ib); DeleteObject(ip);
    int ratio = 0;
    if (active && g_srv_vi.dur_ms > 0) ratio = (int)(g_srv_vi.pos_ms * 100 / g_srv_vi.dur_ms);
    if (ratio < 0) ratio = 0; if (ratio > 100) ratio = 100;
    srv_fill_round(mem, g.bar.left, g.bar.top, g.bar_w, 4, 4, track);
    int fw = g.bar_w * ratio / 100;
    if (fw > 2) srv_fill_round(mem, g.bar.left, g.bar.top, fw, 4, 4, fill);
    long long show_ms = (active && g_srv_vi.dur_ms > 0) ? g_srv_vi.pos_ms : (long long)secs * 1000;
    int show_s = (int)(show_ms / 1000);
    char tb[16]; snprintf(tb, sizeof(tb), "%d:%02d", show_s / 60, show_s % 60);
    HFONT hf = CreateFontA(-(current_font_size - 5), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    HFONT of = (HFONT)SelectObject(mem, hf); SetTextColor(mem, sub); SetBkMode(mem, TRANSPARENT);
    RECT tr = { g.rate.left - 38, y, g.rate.left - 4, y + h }; DrawTextA(mem, tb, -1, &tr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    float rate = active ? g_srv_vi.rate : 1.0f;
    char rb[12];
    if (rate < 1.1f) snprintf(rb, sizeof(rb), "1.0x");
    else if (rate < 1.4f) snprintf(rb, sizeof(rb), "1.25x");
    else if (rate < 1.8f) snprintf(rb, sizeof(rb), "1.5x");
    else snprintf(rb, sizeof(rb), "2.0x");
    COLORREF rate_bg = self ? RGB(235, 245, 255) : (g_dark_theme ? RGB(58, 70, 96) : RGB(235, 238, 244));
    COLORREF rate_fg = self ? RGB(0, 90, 180) : (g_dark_theme ? RGB(190, 205, 230) : RGB(80, 90, 105));
    srv_fill_round(mem, g.rate.left, g.rate.top, g.rate.right - g.rate.left, g.rate.bottom - g.rate.top, 12, rate_bg);
    SetTextColor(mem, rate_fg);
    DrawTextA(mem, rb, -1, &g.rate, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(mem, of); DeleteObject(hf);
}
// 命中：-1=气泡外 0=气泡内空白(播放/暂停) 1=播放钮 2=进度条 3=倍速
static int srv_voice_hit(size_t i, int wrap, int top_y, int hh, int cx, int cy, RECT& bar_out) {
    if (!srv_is_voice_log(i)) return -1;
    RECT br; srv_voice_bubble_rect_at(i, wrap, top_y, hh, br);
    if (cx < br.left || cx > br.right || cy < br.top || cy > br.bottom) return -1;
    int header_h = (current_font_size - 4) + 8;
    int vx = br.left + SRV_LOG_PAD, vy = br.top + header_h, vw = (br.right - br.left) - 2 * SRV_LOG_PAD;
    SrvVoiceGeom g; srv_voice_bar_layout(vx, vy, vw, SRV_VOICE_BAR_H, g);
    bar_out = g.bar;
    if (cx >= g.btn.left && cx <= g.btn.right && cy >= g.btn.top && cy <= g.btn.bottom) return 1;
    if (cx >= g.bar.left - 4 && cx <= g.bar.right + 4 && cy >= g.bar.top - 6 && cy <= g.bar.bottom + 6) return 2;
    if (cx >= g.rate.left && cx <= g.rate.right && cy >= g.rate.top && cy <= g.rate.bottom) return 3;
    return 0;
}

static void srv_log_paint(HWND h) {
    PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
    RECT rc; GetClientRect(h, &rc);
    if (rc.right <= 0 || rc.bottom <= 0) { EndPaint(h, &ps); return; }
    srv_log_layout(h);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HBITMAP ob = (HBITMAP)SelectObject(mem, bmp);
    HBRUSH bgb = CreateSolidBrush(COLOR_EDIT_BG); FillRect(mem, &rc, bgb); DeleteObject(bgb);
    HFONT of = (HFONT)SelectObject(mem, g_font);
    SetBkMode(mem, TRANSPARENT);
    int y = SRV_LOG_PAD - g_srv_log_scroll;
    for (size_t i = 0; i < g_srv_logs.size(); i++) {
        if (!srv_log_visible(i)) continue;
        int hh = (i < g_srv_log_h.size()) ? g_srv_log_h[i] : 0;
        if (y + hh >= 0 && y < rc.bottom) {
            int kind = (i < g_srv_log_kind.size()) ? g_srv_log_kind[i] : 0;
            if (kind == 1 || kind == 3) {
                int bw = (i < g_srv_log_bw.size()) ? g_srv_log_bw[i] : 0;
                if (bw <= 0) { int tmp = 0; bw = srv_chat_geom(mem, i, g_srv_log_wrap, tmp); }
                bool self = (i < g_srv_log_self.size()) && g_srv_log_self[i] == 1;
                string sender = (i < g_srv_log_sender.size()) ? g_srv_log_sender[i] : "";
                string tm = (i < g_srv_log_time.size()) ? g_srv_log_time[i] : "";
                const int AV = 32, GAP = 10;
                int ax = self ? (rc.right - SRV_LOG_PAD - AV) : SRV_LOG_PAD;
                int bx = self ? (ax - GAP - bw) : (ax + AV + GAP);
                if (bx < SRV_LOG_PAD + AV + GAP) bx = SRV_LOG_PAD + AV + GAP;
                int by = y, bh = hh;
                COLORREF av_bg = self ? RGB(45, 104, 235) : RGB(120, 150, 220);
                HBRUSH ab = CreateSolidBrush(av_bg);
                HPEN np = (HPEN)GetStockObject(NULL_PEN);
                HBRUSH oab = (HBRUSH)SelectObject(mem, ab); HPEN op = (HPEN)SelectObject(mem, np);
                RoundRect(mem, ax, by, ax + AV, by + AV, 8, 8);
                SelectObject(mem, oab); SelectObject(mem, op); DeleteObject(ab);
                string av_ch = sender.empty() ? (self ? "管" : "?") : sender.substr(0, 2);
                if (!av_ch.empty() && (unsigned char)av_ch[0] < 0x80) av_ch = sender.substr(0, 1);
                HFONT af = CreateFontA(-(current_font_size - 2), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
                HFONT oaf = (HFONT)SelectObject(mem, af); SetTextColor(mem, RGB(255, 255, 255)); SetBkMode(mem, TRANSPARENT);
                RECT avr = { ax, by, ax + AV, by + AV }; DrawTextA(mem, av_ch.c_str(), -1, &avr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(mem, oaf); DeleteObject(af);
                COLORREF bubble_bg = self ? RGB(45, 104, 235) : (g_dark_theme ? RGB(40, 50, 70) : RGB(255, 255, 255));
                COLORREF bubble_bd = self ? RGB(45, 104, 235) : (g_dark_theme ? RGB(58, 70, 96) : RGB(222, 228, 238));
                HBRUSH bb = CreateSolidBrush(bubble_bg); HPEN bp = CreatePen(PS_SOLID, 1, bubble_bd);
                HBRUSH ob2 = (HBRUSH)SelectObject(mem, bb); HPEN op2 = (HPEN)SelectObject(mem, bp);
                RoundRect(mem, bx, by, bx + bw, by + bh, 10, 10);
                SelectObject(mem, ob2); SelectObject(mem, op2); DeleteObject(bb); DeleteObject(bp);
                int fs = current_font_size - 4;
                HFONT hf = CreateFontA(-(fs - 1), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
                HFONT ohf = (HFONT)SelectObject(mem, hf);
                SetTextColor(mem, self ? RGB(220, 232, 255) : (g_dark_theme ? RGB(150, 200, 255) : RGB(30, 110, 200)));
                RECT nr = { bx + SRV_LOG_PAD, by + 3, bx + bw - SRV_LOG_PAD - 58, by + 3 + fs + 4 };
                string name_label = sender.empty() ? (self ? "管理员" : "用户") : sender;
                DrawTextA(mem, name_label.c_str(), -1, &nr, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
                SelectObject(mem, ohf); DeleteObject(hf);
                HFONT tf = CreateFontA(-(fs - 2), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
                HFONT otf = (HFONT)SelectObject(mem, tf);
                SetTextColor(mem, self ? RGB(200, 214, 245) : RGB(150, 155, 165));
                RECT tr = { bx + bw - SRV_LOG_PAD - 56, by + 4, bx + bw - SRV_LOG_PAD, by + 4 + fs + 4 };
                DrawTextA(mem, tm.c_str(), -1, &tr, DT_RIGHT | DT_TOP | DT_SINGLELINE);
                SelectObject(mem, otf); DeleteObject(tf);
                int header_h = fs + 8;
                if (srv_is_voice_log(i)) {
                    int vx = bx + SRV_LOG_PAD, vy = by + header_h, vw = bw - 2 * SRV_LOG_PAD;
                    srv_draw_voice_bar(mem, i, vx, vy, vw, SRV_VOICE_BAR_H, self);
                } else {
                    COLORREF body_c = self ? RGB(255, 255, 255) : g_c_text;
                    rich_text_layout(mem, g_srv_logs[i], bx + SRV_LOG_PAD, by + header_h, bw - 2 * SRV_LOG_PAD, true, body_c);
                }
            } else if (kind == 2) {
                if (srv_is_video_log(i)) {
                    int cw = srv_media_card_w(g_srv_log_wrap);
                    int ch = srv_media_card_h(g_srv_log_wrap);
                    srv_draw_media_card(mem, i, SRV_LOG_PAD, y, cw, ch);
                } else {
                    int bw = srv_log_bubble_w(kind, g_srv_log_wrap);
                    int bx = SRV_LOG_PAD - 8;
                    int by = y - 3, bh = hh + 6;
                    COLORREF bg = g_dark_theme ? RGB(34, 44, 66) : RGB(235, 242, 255);
                    HBRUSH bb = CreateSolidBrush(bg);
                    HPEN np = (HPEN)GetStockObject(NULL_PEN);
                    HBRUSH ob2 = (HBRUSH)SelectObject(mem, bb); HPEN op = (HPEN)SelectObject(mem, np);
                    RoundRect(mem, bx, by, bx + bw, by + bh, 8, 8);
                    SelectObject(mem, ob2); SelectObject(mem, op); DeleteObject(bb);
                    HBRUSH ab = CreateSolidBrush(RGB(45, 104, 235));
                    RECT bar = { bx, by + 6, bx + 3, by + bh - 6 }; FillRect(mem, &bar, ab); DeleteObject(ab);
                    rich_text_layout(mem, g_srv_logs[i], SRV_LOG_PAD, y, g_srv_log_wrap, true, g_c_section);
                }
            } else {
                rich_text_layout(mem, g_srv_logs[i], SRV_LOG_PAD, y, g_srv_log_wrap, true, g_srv_log_colors[i]);
            }
        }
        y += hh + 4;
    }
    SelectObject(mem, of);
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, ob); DeleteObject(bmp); DeleteDC(mem);
    EndPaint(h, &ps);
}

LRESULT CALLBACK SrvLogProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_PAINT: { lock_guard<recursive_mutex> lk(log_mutex); srv_log_paint(h); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: { lock_guard<recursive_mutex> lk(log_mutex); srv_log_layout(h); InvalidateRect(h, NULL, FALSE); return 0; }
    case WM_SRV_LOG_REFRESH: { lock_guard<recursive_mutex> lk(log_mutex); srv_log_layout(h); InvalidateRect(h, NULL, FALSE); return 0; }
    case WM_SRV_THUMB_DONE: { lock_guard<recursive_mutex> lk(log_mutex); srv_thumb_notify(); srv_log_layout(h); InvalidateRect(h, NULL, FALSE); return 0; }
    case WM_MOUSEWHEEL: {
        lock_guard<recursive_mutex> lk(log_mutex);
        RECT rc; GetClientRect(h, &rc);
        g_srv_log_bottom = false;
        g_srv_log_scroll -= (GET_WHEEL_DELTA_WPARAM(wp) / 120) * 60;
        int maxpos = g_srv_log_total - rc.bottom; if (maxpos < 0) maxpos = 0;
        if (g_srv_log_scroll > maxpos) { g_srv_log_scroll = maxpos; g_srv_log_bottom = true; }
        if (g_srv_log_scroll < 0) g_srv_log_scroll = 0;
        srv_log_layout(h); InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_VSCROLL: {
        lock_guard<recursive_mutex> lk(log_mutex);
        RECT rc; GetClientRect(h, &rc);
        int page = rc.bottom;
        int maxpos = g_srv_log_total - page; if (maxpos < 0) maxpos = 0;
        int pos = g_srv_log_scroll;
        switch (LOWORD(wp)) {
        case SB_LINEUP: pos -= 40; break;
        case SB_LINEDOWN: pos += 40; break;
        case SB_PAGEUP: pos -= page; break;
        case SB_PAGEDOWN: pos += page; break;
        case SB_THUMBTRACK: case SB_THUMBPOSITION: pos = HIWORD(wp); break;
        case SB_TOP: pos = 0; break;
        case SB_BOTTOM: pos = maxpos; break;
        }
        if (pos > maxpos) pos = maxpos;
        if (pos < 0) pos = 0;
        g_srv_log_scroll = pos;
        g_srv_log_bottom = (pos >= maxpos - 2);
        SCROLLINFO si = { sizeof(si) }; si.fMask = SIF_POS; si.nPos = g_srv_log_scroll;
        SetScrollInfo(h, SB_VERT, &si, TRUE);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        lock_guard<recursive_mutex> lk(log_mutex);
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        int yy = SRV_LOG_PAD - g_srv_log_scroll;
        for (size_t i = 0; i < g_srv_logs.size(); i++) {
            if (!srv_log_visible(i)) continue;
            int hh = (i < g_srv_log_h.size()) ? g_srv_log_h[i] : 0;
            if (pt.y >= yy && pt.y <= yy + hh) {
                int kind = (i < g_srv_log_kind.size()) ? g_srv_log_kind[i] : 0;
                if (kind == 1 && srv_is_voice_log(i)) {
                    RECT bar; int act = srv_voice_hit(i, g_srv_log_wrap, yy, hh, pt.x, pt.y, bar);
                    if (act == 2) {
                        g_srv_vi.dragging = true; g_srv_vi.drag_idx = (int)i; g_srv_vi.drag_bar = bar;
                        SetCapture(h);
                        float span = (float)(bar.right - bar.left);
                        float r = span > 0 ? (float)(pt.x - bar.left) / span : 0.0f;
                        srv_voice_seek_ratio(r);
                    }
                }
                break;
            }
            yy += hh + 4;
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (g_srv_vi.dragging) {
            lock_guard<recursive_mutex> lk(log_mutex);
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
            RECT bar = g_srv_vi.drag_bar;
            float span = (float)(bar.right - bar.left);
            float r = span > 0 ? (float)(pt.x - bar.left) / span : 0.0f;
            srv_voice_seek_ratio(r);
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        lock_guard<recursive_mutex> lk(log_mutex);
        if (g_srv_vi.dragging) {
            g_srv_vi.dragging = false; g_srv_vi.drag_idx = -1;
            ReleaseCapture(); InvalidateRect(h, NULL, FALSE); return 0;
        }
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        int yy = SRV_LOG_PAD - g_srv_log_scroll;
        for (size_t i = 0; i < g_srv_logs.size(); i++) {
            if (!srv_log_visible(i)) continue;
            int hh = (i < g_srv_log_h.size()) ? g_srv_log_h[i] : 0;
            if (pt.y >= yy && pt.y <= yy + hh) {
                int kind = (i < g_srv_log_kind.size()) ? g_srv_log_kind[i] : 0;
                if (kind == 1 && srv_is_voice_log(i)) {
                    RECT bar; int act = srv_voice_hit(i, g_srv_log_wrap, yy, hh, pt.x, pt.y, bar);
                    if (act == 1 || act == 0 || act == -1) srv_voice_toggle(i);
                    else if (act == 3) srv_voice_cycle_rate();
                    else if (act == 2) {
                        float span = (float)(bar.right - bar.left);
                        float r = span > 0 ? (float)(pt.x - bar.left) / span : 0.0f;
                        srv_voice_seek_ratio(r);
                    }
                    if (g_srv_vi.player) SetTimer(h, SRV_VI_TIMER, 100, NULL);
                    InvalidateRect(h, NULL, FALSE);
                } else if (kind == 2 && srv_is_video_log(i)) {
                    RECT cr = srv_media_card_rect_at(g_srv_log_wrap, yy);
                    if (pt.x >= cr.left && pt.x <= cr.right && pt.y >= cr.top && pt.y <= cr.bottom)
                        srv_open_media_player(g_srv_log_open[i], g_srv_log_open[i]);
                }
                break;
            }
            yy += hh + 4;
        }
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        lock_guard<recursive_mutex> lk(log_mutex);
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        int yy = SRV_LOG_PAD - g_srv_log_scroll;
        for (size_t i = 0; i < g_srv_logs.size(); i++) {
            if (!srv_log_visible(i)) continue;
            int hh = (i < g_srv_log_h.size()) ? g_srv_log_h[i] : 0;
            if (pt.y >= yy && pt.y <= yy + hh) {
                int kind = (i < g_srv_log_kind.size()) ? g_srv_log_kind[i] : 0;
                if (i < g_srv_log_open.size() && !g_srv_log_open[i].empty()) {
                    string mp = g_srv_log_open[i];
                    string mk = srv_media_kind(mp);
                    if (kind == 1 || (kind == 2 && srv_is_video_log(i))) { /* 语音/视频卡片由单击播放，跳过双击重复开窗 */ }
                    else if (mk == "音频" || mk == "视频") srv_open_media_player(mp, mp);
                    else ShellExecuteA(h, "open", mp.c_str(), NULL, NULL, SW_SHOWNORMAL);
                }
                break;
            }
            yy += hh + 4;
        }
        return 0;
    }
    case WM_TIMER: {
        // v9.0.2 #125: SRV_VI_TIMER 是 SetTimer 的定时器 ID（wParam），不是窗口消息；
        // 必须在 WM_TIMER 内按 wp 过滤，否则 poll 永不执行、播完不复位、进度不刷新。
        if (wp != SRV_VI_TIMER) break;
        lock_guard<recursive_mutex> lk(log_mutex);
        static int s_vi_tick = 0;
        if ((++s_vi_tick % 25) == 1) srv_voice_dbg("timer tick player=%p", (void*)g_srv_vi.player);
        if (srv_voice_poll()) { KillTimer(h, SRV_VI_TIMER); InvalidateRect(h, NULL, FALSE); return 0; }
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_DESTROY:
        srv_voice_stop();
        return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}

static WNDPROC g_chat_oldproc = NULL;
LRESULT CALLBACK ChatEditProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_KEYDOWN && wp == VK_RETURN) { PostMessageA(g_hwnd, WM_COMMAND, 1071, 0); return 0; }
    return CallWindowProcA(g_chat_oldproc, h, m, wp, lp);
}

string get_date_str() {
    time_t n = time(0); char b[20];
    strftime(b, sizeof(b), "%Y-%m-%d", localtime(&n));
    return b;
}

void add_log(const string& msg, COLORREF clr = RGB(0, 0, 0), int kind = 0, const string& open_path = "", const string& room = "", const string& sender = "", const string& tm = "", int self = 0) {
    lock_guard<recursive_mutex> lock(log_mutex);
    bool chat_bubble = (kind == 1 || kind == 3);
    string tms = tm.empty() ? get_time_str() : tm;
    string line = chat_bubble ? msg : ("[" + tms + "] " + msg);
    g_srv_logs.push_back(line);
    g_srv_log_colors.push_back(clr);
    g_srv_log_kind.push_back(kind);
    g_srv_log_open.push_back(open_path);
    g_srv_log_room.push_back(room);
    g_srv_log_sender.push_back(sender);
    g_srv_log_time.push_back(tms);
    g_srv_log_self.push_back(self);
    g_srv_log_bw.push_back(0);
    g_srv_log_thumb.push_back("");
    g_srv_log_thumb_state.push_back(0);
    if (g_srv_logs.size() > 1500) {
        size_t cut = 300;
        g_srv_logs.erase(g_srv_logs.begin(), g_srv_logs.begin() + cut);
        g_srv_log_colors.erase(g_srv_log_colors.begin(), g_srv_log_colors.begin() + cut);
        g_srv_log_kind.erase(g_srv_log_kind.begin(), g_srv_log_kind.begin() + cut);
        g_srv_log_open.erase(g_srv_log_open.begin(), g_srv_log_open.begin() + cut);
        g_srv_log_room.erase(g_srv_log_room.begin(), g_srv_log_room.begin() + cut);
        g_srv_log_sender.erase(g_srv_log_sender.begin(), g_srv_log_sender.begin() + cut);
        g_srv_log_time.erase(g_srv_log_time.begin(), g_srv_log_time.begin() + cut);
        g_srv_log_self.erase(g_srv_log_self.begin(), g_srv_log_self.begin() + cut);
        g_srv_log_bw.erase(g_srv_log_bw.begin(), g_srv_log_bw.begin() + cut);
        g_srv_log_thumb.erase(g_srv_log_thumb.begin(), g_srv_log_thumb.begin() + cut);
        g_srv_log_thumb_state.erase(g_srv_log_thumb_state.begin(), g_srv_log_thumb_state.begin() + cut);
        if (g_srv_log_h.size() >= cut) g_srv_log_h.erase(g_srv_log_h.begin(), g_srv_log_h.begin() + cut);
        else g_srv_log_h.clear();
        g_srv_log_measured = g_srv_log_h.size();
        if (g_srv_log_measured > g_srv_logs.size()) g_srv_log_measured = g_srv_logs.size();
    }
    g_srv_log_bottom = true;
    if (g_log) PostMessageA(g_log, WM_SRV_LOG_REFRESH, 0, 0);
    static string current_date = "";
    string today = get_date_str();
    if (today != current_date) {
        if (chat_log.is_open()) chat_log.close();
        current_date = today;
        chat_log.open("chat_" + today + ".log", ios::app);
    }
    if (chat_log.is_open()) { chat_log << (chat_bubble ? ("[" + tms + "] " + line) : line) << endl; chat_log.flush(); }
}

bool send_all(SOCKET s, const char* data, int len) {
    int sent = 0;
    while (sent < len) {
        int r = send(s, data + sent, len - sent, 0);
        if (r <= 0) return false;
        sent += r;
    }
    return true;
}

// v8.9.5: 发送锁由“全局一把”改为 per-socket 一把。
// 旧实现里任何一个不读数据的客户端都会卡住 send_all，进而锁住全局，
// 全服广播（包括心跳、用户列表）跟着停摆。现在一个卡死的客户端只影响它自己。
static mutex g_send_locks_mu;
static map<SOCKET, shared_ptr<mutex> > g_send_locks;
static shared_ptr<mutex> send_lock_of(SOCKET s) {
    lock_guard<mutex> lk(g_send_locks_mu);
    shared_ptr<mutex>& p = g_send_locks[s];
    if (!p) p.reset(new mutex());
    return p;
}
static void send_lock_drop(SOCKET s) {
    lock_guard<mutex> lk(g_send_locks_mu);
    g_send_locks.erase(s);
}
void send_msg(SOCKET s, const string& msg) {
    if (s == INVALID_SOCKET) return;
    shared_ptr<mutex> m = send_lock_of(s);
    lock_guard<mutex> lk(*m);
    int len = (int)msg.length();
    if (!send_all(s, (char*)&len, 4)) return;
    send_all(s, msg.c_str(), len);
}

// v8.9.5: 连接线程计数 + 清理守卫。
// 旧版 accept 后直接 detach，端口扫描器连几百次就能把线程数堆爆；
// 认证前不占用 clients 名额，所以 MAX_CLIENTS 那道检查挡不住它。
static atomic<int> g_conn_threads(0);
// 认证前并发连接工作线程硬顶（accept 后、登录前），防端口扫描/突发连接堆爆线程；超限在起线程前回“服务器繁忙”帧。
static const int MAX_CONN_THREADS = 160;
struct ConnGuard {
    SOCKET s_;
    ConnGuard(SOCKET s) : s_(s) { g_conn_threads++; }
    ~ConnGuard() { g_conn_threads--; send_lock_drop(s_); }
};

// v8.9.8: 返回 1=完整帧; 0=对端关闭/错误(应退出); -1=帧间空闲超时(可继续等)。
// 仅在“一个字节都还没收到”时的超时才算 -1；已收到半帧/帧体后超时连接状态不可靠，按错误处理。
int recv_msg(SOCKET s, string& out) {
    out.clear();
    int len = 0, received = 0;
    bool got_any = false;
    while (received < 4) {
        int r = recv(s, (char*)&len + received, 4 - received, 0);
        if (r <= 0) {
            if (r == SOCKET_ERROR && WSAGetLastError() == WSAETIMEDOUT && !got_any) return -1;
            return 0;
        }
        got_any = true;
        received += r;
    }
    // v8.9.5: 单条消息上限 200MB -> 64MB。文件传输按 64KB 分块走，聊天消息远小于此，
    // 旧上限只是给恶意客户端一个“一次 resize 吃满内存”的机会。
    if (len <= 0 || len > 64 * 1024 * 1024) return 0;
    string result;
    result.resize(len);
    int total = 0;
    while (total < len) {
        int br = recv(s, &result[total], len - total, 0);
        if (br <= 0) return 0;
        total += br;
    }
    out = result;
    return 1;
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
    string result(abuf);
    delete[] wbuf; delete[] abuf;
    return result;
}

string gbk_to_utf8(const string& gbk) {
    if (gbk.empty()) return "";
    int wlen = MultiByteToWideChar(CP_ACP, 0, gbk.c_str(), -1, NULL, 0);
    if (wlen <= 0) return gbk;
    wchar_t* wbuf = new wchar_t[wlen];
    MultiByteToWideChar(CP_ACP, 0, gbk.c_str(), -1, wbuf, wlen);
    int alen = WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, NULL, 0, NULL, NULL);
    if (alen <= 0) { delete[] wbuf; return gbk; }
    char* abuf = new char[alen];
    WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, abuf, alen, NULL, NULL);
    string result(abuf);
    delete[] wbuf; delete[] abuf;
    return result;
}

string url_encode(const string& s) {
    string result;
    for (size_t i = 0; i < s.length(); i++) {
        unsigned char c = (unsigned char)s[i];
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') result += c;
        else { char buf[10]; sprintf(buf, "%%%02X", c); result += buf; }
    }
    return result;
}

string json_escape(const string& s) {
    string r;
    for (char c : s) {
        switch (c) {
            case '"': r += "\\\""; break;
            case '\\': r += "\\\\"; break;
            case '\n': r += "\\n"; break;
            case '\r': r += "\\r"; break;
            case '\t': r += "\\t"; break;
            default:
                if ((unsigned char)c < 0x20) { char buf[10]; sprintf(buf, "\\u%04x", c); r += buf; }
                else r += c;
        }
    }
    return r;
}

string json_get_string(const string& json, const string& key, size_t start = 0) {
    string needle = "\"" + key + "\"";
    size_t p = json.find(needle, start);
    if (p == string::npos) return "";
    p += needle.length();
    while (p < json.length() && (json[p] == ' ' || json[p] == '\t')) p++;
    if (p >= json.length() || json[p] != ':') return "";
    p++;
    while (p < json.length() && (json[p] == ' ' || json[p] == '\t')) p++;
    if (p >= json.length() || json[p] != '"') return "";
    p++;
    string result;
    while (p < json.length()) {
        char c = json[p];
        if (c == '\\') {
            p++;
            if (p >= json.length()) break;
            char e = json[p];
            switch (e) {
                case 'n': result += '\n'; break;
                case 'r': result += '\r'; break;
                case 't': result += '\t'; break;
                case '"': result += '"'; break;
                case '\\': result += '\\'; break;
                case '/': result += '/'; break;
                default: result += e;
            }
        } else if (c == '"') break;
        else result += c;
        p++;
    }
    return result;
}

int json_get_int(const string& json, const string& key, size_t start = 0) {
    string needle = "\"" + key + "\"";
    size_t p = json.find(needle, start);
    if (p == string::npos) return 0;
    p += needle.length();
    while (p < json.length() && (json[p] == ' ' || json[p] == '\t')) p++;
    if (p >= json.length() || json[p] != ':') return 0;
    p++;
    while (p < json.length() && (json[p] == ' ' || json[p] == '\t')) p++;
    return atoi(json.c_str() + p);
}

string http_post(const string& host, const string& path, const string& body, const string& content_type, const string& auth_header = "") {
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

// ==================== v9.0-alpha 游戏空间 ====================
// 服务端权威；AI 玩家真实调用大模型。锁一律用作用域，不在持锁期间调 AI。
#define GT_WOLF   1
#define GT_MURDER 2
#define GT_UC     3
#define GT_ROULETTE 4

#define GP_WAIT  0
#define GP_SPEAK 1
#define GP_VOTE  2
#define GP_OVER  3
#define GP_NIGHT 4
#define GP_RT    5   // 恶魔轮盘赌进行中

// 角色（狼人杀 + 剧本杀共用一张表）
#define GR_CIVIL    0
#define GR_WOLF     1
#define GR_SEER     2
#define GR_WITCH    3
#define GR_MURDERER 4
#define GR_INNOCENT 5
// 狼人杀扩展角色（仅 GT_WOLF 房间的 r.roles 使用；4/5 数值与剧本杀复用但语义独立，不同房间不混用）
#define WR_HUNTER   4
#define WR_GUARD    5
#define WR_IDIOT    6
#define WR_KNIGHT   7
#define WR_CUPID    8
#define WR_WOLFKING 9

struct GPlayer {
    string nick;
    SOCKET sock;
    bool is_ai;
    bool alive;
    bool voted;
    int votes;
    string word;
    string say;
    int ai_level;   // 恶魔轮盘赌人机难度：0=简单(本地智能) 1=困难(DeepSeek)
    bool rt_signed; // 恶魔轮盘赌：是否已手写签下生死状（真人）
    vector<int> rt_items; // 恶魔轮盘赌：道具库存（1放大镜 2啤酒 3香烟 4手铐 5手锯）
};

struct GRoom {
    int id;
    int type;
    int max_players;
    string owner;
    vector<GPlayer> ps;
    int phase;
    int round;
    int turn;
    bool started;
    string word_a, word_b;
    int under;
    time_t turn_at;
    // ===== 狼人杀 / 剧本杀状态 =====
    vector<int> roles;              // 每人的角色号
    vector<int> night_act;          // 每人在本夜的行动目标（-1 未定）
    set<int> night_pending;         // 本夜还没行动完的人
    set<int> seer_seen;             // 预言家已经验过的人
    int wolf_kill;                  // 本夜狼刀的目标
    int wolf_saved;                 // 女巫是否救了
    int witch_poison;               // 女巫毒的人
    int heal_left, poison_left;     // 女巫药量
    string m_title, m_story;        // 剧本杀：标题、背景
    vector<string> m_rname;         // 剧本杀：角色名
    vector<string> m_rdesc;         // 剧本杀：身份与秘密
    vector<string> m_clues;         // 剧本杀：线索
    int m_criminal;                 // 剧本杀：凶手下标
    int clue_stage;                 // 剧本杀：已发布的线索数
    int wstage;                     // 狼人杀夜晚：0 等狼人，1 等神职
    int idiot_revealed;             // 白痴是否已翻牌（翻牌免死但失去投票权）
    vector<int> shot_queue;         // 待开枪的出局者下标（猎人/狼王）
    set<int> shot_done;             // 已进入开枪流程的人，防重复
    int shot_context;               // 开枪完成后续跑：0=夜间天亮，1=白天放逐
    time_t shot_deadline;           // 开枪等待超时时间戳
    // ===== 恶魔轮盘赌（GT_ROULETTE）=====
    vector<int> rt_hp;              // 与 ps 对齐的血量
    vector<int> rt_shells;          // 枪膛序列：1=实弹 0=空包
    int rt_pos;                     // 当前膛位
    int rt_live;                    // 剩余实弹数（只广播数量，不暴露顺序）
    int rt_blank;                   // 剩余空包数
    int rt_busy;                    // AI 思考中的座位，-1=空闲
    int rt_cuffed;                  // 手铐：下回合被跳过的座位，-1=无
    int rt_sawed;                   // 手锯：下一发实弹双倍伤害的座位，-1=无
    vector<vector<pair<int,int>>> rt_reveal;  // 每个玩家私密揭示的膛位：(槽位序号1-based, 1=实弹/0=空包)，仅本人可见
    bool rt_action_started = false;  // 生死状是否全部签署、行动是否正式开始（待签阶段为 false：不设回合、不调度 AI）
    vector<pair<string,string>> rt_sign_data;  // 真人玩家手写生死状笔迹（nick -> 点序列编码），供对手查看
};

// 协议字段清洗：\r \n | \t 一律变空格，否则会把 [GAME_ROOM] 的行/列拆错位
static string game_clean(const string& s, size_t maxlen) {
    string o;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (c == '\r' || c == '\n' || c == '|' || c == '\t') o += ' ';
        else o += c;
    }
    if (o.size() > maxlen) {
        size_t n = maxlen;
        while (n > 0 && ((unsigned char)o[n] & 0xC0) == 0x80) n--;   // 别把一个汉字切成半个
        o = o.substr(0, n);
    }
    size_t a = o.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = o.find_last_not_of(" \t\r\n");
    return o.substr(a, b - a + 1);
}

static map<int, GRoom> g_grooms;
static int g_gnext = 1;
static recursive_mutex g_gmx;

static string g_trim(string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) i++;
    return s.substr(i);
}

// 同步问一次大模型；入参出参都是 GBK，失败返回空串
static string game_ai(const string& sys_gbk, const string& user_gbk, int max_tokens, const string& use_model = "") {
    if (g_ai_api_key.empty()) return "";
    string model = use_model.empty() ? g_ai_model : use_model;
    string body = "{";
    body += "\"model\":\"" + model + "\",";
    body += "\"messages\":[";
    body += "{\"role\":\"system\",\"content\":\"" + json_escape(gbk_to_utf8(sys_gbk)) + "\"},";
    body += "{\"role\":\"user\",\"content\":\"" + json_escape(gbk_to_utf8(user_gbk)) + "\"}";
    body += "],\"max_tokens\":" + to_string(max_tokens) + ",\"temperature\":0.85}";
    string resp = http_post("api.deepseek.com", "/chat/completions", body, "application/json", "Bearer " + g_ai_api_key);
    if (resp.empty() || resp.find("\"error\"") != string::npos) return "";
    size_t p = resp.find("\"content\"");
    if (p == string::npos) return "";
    string c = g_trim(json_get_string(resp, "content", p));
    if (c.size() >= 2 && c.front() == '"' && c.back() == '"') c = c.substr(1, c.size() - 2);
    return utf8_to_gbk(c);
}

static GRoom* game_room_of(int gid) {
    auto it = g_grooms.find(gid);
    return (it == g_grooms.end()) ? NULL : &it->second;
}

static void game_to_room(GRoom& r, const string& msg) {
    lock_guard<recursive_mutex> lk(g_gmx);
    vector<SOCKET> tg;
    for (size_t i = 0; i < r.ps.size(); i++)
        if (!r.ps[i].is_ai && r.ps[i].sock != INVALID_SOCKET) tg.push_back(r.ps[i].sock);
    for (size_t i = 0; i < tg.size(); i++) send_msg(tg[i], msg);
}

static void game_log(GRoom& r, const string& text) { game_to_room(r, LC_TAG_GAME_LOG + text); }

// 只发给某一个真人玩家（身份牌、验人结果这类不能广播的东西）
// 正文保留换行：整帧是长度前缀，客户端会完整收到，多行不会被拆
static void game_priv(GRoom& r, int idx, const string& title, const string& text) {
    if (idx < 0 || idx >= (int)r.ps.size()) return;
    if (r.ps[idx].is_ai || r.ps[idx].sock == INVALID_SOCKET) return;
    string body;
    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];
        if (c == '\r') continue;
        if (c == '\t') { body += ' '; continue; }
        body += c;
    }
    if (body.size() > 600) {
        size_t n = 600;
        while (n > 0 && ((unsigned char)body[n] & 0xC0) == 0x80) n--;
        body = body.substr(0, n);
    }
    send_msg(r.ps[idx].sock, LC_TAG_GAME_PRIV + game_clean(title, 60) + "|" + body);
}

static void game_state(GRoom& r) {
    string shot_for;
    for (int si : r.shot_queue) {
        if (si >= 0 && si < (int)r.ps.size() && !r.ps[si].is_ai) { shot_for = r.ps[si].nick; break; }
    }
    string out = LC_TAG_GAME_ROOM + to_string(r.id) + "|" + to_string(r.type) + "|" + to_string(r.phase) + "|"
               + to_string(r.round) + "|" + to_string(r.turn) + "|" + to_string(r.max_players) + "|"
               + r.owner + "|" + (r.started ? "1" : "0") + "|" + shot_for + "|";
    for (size_t i = 0; i < r.ps.size(); i++) {
        GPlayer& p = r.ps[i];
        out += "\n";   // 每个玩家都另起一行：首行已占用，少写这个换行会把第一个人拼进表头
        out += p.nick + "|" + (p.is_ai ? "1" : "0") + "|" + (p.alive ? "1" : "0") + "|"
             + to_string(p.votes) + "|" + (p.say.empty() ? "-" : p.say) + "|" + (p.voted ? "1" : "0")
             + "|" + to_string(p.ai_level);
    }
    game_to_room(r, out);
}

static const char* g_uc_pairs[] = {
    "可乐|雪碧", "蛋糕|面包", "医生|护士", "火车|地铁", "手机|平板",
    "豆浆|牛奶", "汉堡|三明治", "篮球|排球", "雨伞|阳伞", "铅笔|钢笔",
    "火锅|麻辣烫", "电影院|剧院", "冰箱|冰柜", "羽绒服|棉袄", "咖啡|奶茶"
};

static void uc_make_words(string& a, string& b) {
    string sys = "你是桌游出题官。只输出一行，严格格式：词A|词B。两词同类、相近、容易混淆，各 2 到 4 个汉字，"
                 "不带解释、不带引号、不带序号。";
    string r = game_ai(sys, "随机出一道《谁是卧底》的题目。", 40);
    if (!r.empty()) {
        size_t p = r.find('|');
        if (p == string::npos) p = r.find('\n');
        if (p != string::npos) {
            string x = game_clean(r.substr(0, p), 24);
            string y = game_clean(r.substr(p + 1), 24);
            size_t sp = y.find(' ');
            if (sp != string::npos && sp >= 2) y = game_clean(y.substr(0, sp), 24);
            if (x.size() >= 2 && y.size() >= 2 && x != y) { a = x; b = y; return; }
        }
    }
    int cnt = (int)(sizeof(g_uc_pairs) / sizeof(g_uc_pairs[0]));
    string pick = g_uc_pairs[rand() % cnt];
    size_t p = pick.find('|');
    a = pick.substr(0, p); b = pick.substr(p + 1);
}

static void uc_next(int gid);
static void uc_enter_vote(int gid);
static void uc_settle(int gid);
static void uc_check_votes(int gid);
static const char* wolf_role_name(int role);
static bool wolf_is_wolf(int role);
static bool wolf_is_god(int role);
static void wolf_start(int gid, const string& cfg);
static void wolf_settle(int gid);
static void wolf_night(int gid);
static void wolf_tick_force(int gid);
static void murder_start(int gid);
static void murder_settle(int gid);

static void uc_ai_speak(int gid, int idx, int rs, int ts) {
    string word, nick, others, roleline, story;
    int type = 0, role = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_SPEAK || r->round != rs || r->turn != ts) return;
        if (idx < 0 || idx >= (int)r->ps.size()) return;
        type = r->type;
        word = r->ps[idx].word;
        nick = r->ps[idx].nick;
        role = r->roles.empty() ? GR_CIVIL : r->roles[idx];
        story = r->m_story;
        if (idx < (int)r->m_rdesc.size()) roleline = r->m_rname[idx] + "，" + r->m_rdesc[idx];
        for (size_t i = 0; i < r->ps.size(); i++) {
            if ((int)i == idx || r->ps[i].say.empty()) continue;
            others += r->ps[i].nick + "：" + r->ps[i].say + "\n";
        }
    }
    string sys, usr;
    if (type == GT_UC) {
        sys = "你在玩《谁是卧底》。用一句话描述你拿到的词，不能出现这个词本身，也不能给同义词，"
              "要像普通玩家那样自然、含糊。只输出这一句话，不要引号。";
        usr = "你的词是「" + word + "」，请说一句话。";
    } else if (type == GT_WOLF) {
        sys = "你在玩狼人杀，现在是白天发言。用一两句话说说你的怀疑或辩解，"
              "语气要像真人，绝不能说自己是狼。只输出这一句话，不要引号。";
        usr = "你的身份是【" + string(wolf_role_name(role)) + "】。前面的人说：\n" +
              (others.empty() ? "（还没人说话）" : others) + "轮到你说了。";
    } else {
        sys = "你在玩剧本杀。用一两句话介绍自己的角色或者表达怀疑，别把隐藏的秘密全说出来。只输出这一句话。";
        usr = "剧本背景：" + story + "\n你的角色：" + (roleline.empty() ? string("路人") : roleline) +
              (role == GR_MURDERER ? "\n（你其实是凶手，想办法把嫌疑引开）" : "") +
              "\n前面的人说：\n" + (others.empty() ? "（还没人说话）" : others);
    }
    string say = game_ai(sys, usr, 90);
    say = game_clean(say, 160);
    if (say.empty()) {
        if (type == GT_UC) say = "这个词挺常见的，我先听大家怎么说。";
        else if (type == GT_WOLF) say = "我暂时还看不出谁有问题，先听听后面几位。";
        else say = "我这边的线索不多，说说你们的看法？";
    }
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_SPEAK || r->round != rs || r->turn != ts) return;
        if (idx < 0 || idx >= (int)r->ps.size()) return;
        r->ps[idx].say = say;
        game_log(*r, nick + "：" + say);
        r->turn++;
    }
    uc_next(gid);
}

static void uc_next(int gid) {
    int idx = -1, rs = 0, ts = 0;
    bool to_vote = false, isai = false, need_clue = false;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_SPEAK) return;
        while (r->turn < (int)r->ps.size() && !r->ps[r->turn].alive) r->turn++;
        if (r->turn >= (int)r->ps.size()) {
            // 剧本杀第一幕说完先放线索，再进第二幕，不直接投票
            if (r->type == GT_MURDER && r->round == 1) need_clue = true;
            else to_vote = true;
        }
        else {
            idx = r->turn; rs = r->round; ts = r->turn; isai = r->ps[idx].is_ai;
            r->turn_at = time(0);
            game_log(*r, "轮到 " + r->ps[idx].nick + " 发言");
        }
        game_state(*r);
    }
    if (need_clue) {
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (!r || r->phase != GP_SPEAK) return;
            r->round = 2;
            r->turn = 0;
            for (auto& p : r->ps) p.say.clear();
            game_log(*r, "—— 第一幕结束，开始现场搜证 ——");
            int pub = 0;
            for (size_t i = 0; i < r->m_clues.size() && pub < 3; i++, pub++)
                game_log(*r, "线索 " + to_string(pub + 1) + "：" + r->m_clues[i]);
            r->clue_stage = pub;
            game_log(*r, "第二幕：结合线索说说你怀疑谁，说完就投票指认凶手。");
            game_state(*r);
        }
        uc_next(gid);
        return;
    }
    if (to_vote) { uc_enter_vote(gid); return; }
    if (isai) thread([=]() { uc_ai_speak(gid, idx, rs, ts); }).detach();
}

static void uc_ai_vote(int gid, int idx) {
    string table, self, myrole;
    int type = 0, role = GR_CIVIL;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_VOTE) return;
        if (idx < 0 || idx >= (int)r->ps.size() || !r->ps[idx].alive) return;
        type = r->type;
        role = r->roles.empty() ? GR_CIVIL : r->roles[idx];
        self = r->ps[idx].nick;
        for (auto& q : r->ps) {
            if (!q.alive || q.nick == self) continue;
            table += q.nick + "：" + (q.say.empty() ? "（没说话）" : q.say) + "\n";
        }
    }
    string sys, usr;
    if (type == GT_UC) {
        sys = "你在玩《谁是卧底》，现在投票。只输出一个玩家昵称，不要任何解释和标点。";
        usr = "场上描述：\n" + table + "替「" + self + "」选出最像卧底的人，只输出昵称。";
    } else if (type == GT_WOLF) {
        sys = "你在玩狼人杀，现在是白天投票。只输出一个玩家昵称，不要解释。";
        myrole = wolf_role_name(role);
        usr = "你是【" + myrole + "】。场上发言：\n" + table +
              (wolf_is_wolf(role) ? "你是狼人阵营（含狼王），尽量把票带到一个好人身上，别投队友。只输出昵称。"
                                  : "找出最像狼人的人，把票投给他。只输出昵称。");
    } else {
        sys = "你在玩剧本杀，现在投票指认凶手。只输出一个玩家昵称，不要解释。";
        usr = "大家的陈述：\n" + table +
              (role == GR_MURDERER ? "你就是凶手，尽量把票引到别人身上。只输出昵称。"
                                   : "结合线索和陈述，指认你认为的凶手。只输出昵称。");
    }
    string pick = game_ai(sys, usr, 24);
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_VOTE) return;
        int hit = -1;
        if (!pick.empty()) for (int k = 0; k < (int)r->ps.size(); k++)
            if (r->ps[k].alive && (r->ps[k].nick == pick || pick.find(r->ps[k].nick) != string::npos)) { hit = k; break; }
        if (hit < 0 || hit == idx) {
            vector<int> cand;
            for (int k = 0; k < (int)r->ps.size(); k++) if (r->ps[k].alive && k != idx) cand.push_back(k);
            if (cand.empty()) return;
            hit = cand[rand() % (int)cand.size()];
        }
        r->ps[hit].votes++;
        r->ps[idx].voted = true;
        game_log(*r, r->ps[idx].nick + " 投给了 " + r->ps[hit].nick);
        game_state(*r);
    }
    uc_check_votes(gid);
}

static void uc_enter_vote(int gid) {
    vector<int> ais;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_SPEAK) return;
        r->phase = GP_VOTE;
        r->turn_at = time(0);
        for (auto& p : r->ps) { p.votes = 0; p.voted = false; }
        game_log(*r, "—— 第 " + to_string(r->round) + " 轮发言结束，开始投票（点左边玩家） ——");
        game_state(*r);
        for (int i = 0; i < (int)r->ps.size(); i++)
            if (r->ps[i].alive && r->ps[i].is_ai &&
                !(r->roles[i] == WR_IDIOT && r->idiot_revealed)) ais.push_back(i);
    }
    for (int i : ais) thread([=]() { uc_ai_vote(gid, i); }).detach();
}

static void uc_settle(int gid) {
    bool again = false;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_VOTE) return;
        int best = -1, bestc = -1, alive = 0, civ = 0, spy = 0;
        for (int i = 0; i < (int)r->ps.size(); i++) {
            if (!r->ps[i].alive) continue;
            alive++;
            if (i == r->under) spy++; else civ++;
            if (r->ps[i].votes > bestc) { bestc = r->ps[i].votes; best = i; }
        }
        if (best < 0) return;
        r->ps[best].alive = false;
        bool is_spy = (best == r->under);
        if (is_spy) spy--; else civ--;
        game_log(*r, r->ps[best].nick + " 被投出，身份是 " + (is_spy ? "【卧底】" : "【平民】"));
        if (is_spy) {
            r->phase = GP_OVER;
            game_log(*r, "平民阵营获胜！两个词分别是：" + r->word_a + " / " + r->word_b);
            game_state(*r);
            return;
        }
        if (spy >= 1 && civ <= 1) {
            r->phase = GP_OVER;
            game_log(*r, "卧底 " + r->ps[r->under].nick + " 获胜！两个词分别是：" + r->word_a + " / " + r->word_b);
            game_state(*r);
            return;
        }
        r->phase = GP_SPEAK;
        r->round++;
        r->turn = 0;
        for (auto& p : r->ps) { p.votes = 0; p.voted = false; p.say.clear(); }
        game_log(*r, "—— 第 " + to_string(r->round) + " 轮开始，剩 " + to_string(alive - 1) + " 人 ——");
        game_state(*r);
        again = true;
    }
    if (again) uc_next(gid);
}

static void uc_check_votes(int gid) {
    bool ready = false;
    int type = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_VOTE) return;
        type = r->type;
        ready = true;
        for (int i = 0; i < (int)r->ps.size(); i++) {
            auto& p = r->ps[i];
            if (p.alive && !p.voted && !(r->roles[i] == WR_IDIOT && r->idiot_revealed)) ready = false;
        }
    }
    if (!ready) return;
    if (type == GT_WOLF) wolf_settle(gid);
    else if (type == GT_MURDER) murder_settle(gid);
    else uc_settle(gid);
}

static void uc_start(int gid) {
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r) return;
        if (r->ps.size() < 3) { game_log(*r, "至少 3 个人才能开局，现在 " + to_string(r->ps.size()) + " 个"); return; }
        game_log(*r, "AI 正在出题……");
    }
    string a, b;
    uc_make_words(a, b);
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->started) return;
        r->word_a = a; r->word_b = b;
        r->started = true; r->phase = GP_SPEAK; r->round = 1; r->turn = 0;
        r->turn_at = time(0);
        r->under = rand() % (int)r->ps.size();
        for (int i = 0; i < (int)r->ps.size(); i++) {
            r->ps[i].alive = true; r->ps[i].votes = 0; r->ps[i].voted = false; r->ps[i].say.clear();
            r->ps[i].word = (i == r->under) ? b : a;
        }
        game_log(*r, "游戏开始！共 " + to_string(r->ps.size()) + " 人，其中 1 名卧底。");
        for (auto& p : r->ps) if (!p.is_ai && p.sock != INVALID_SOCKET) send_msg(p.sock, LC_TAG_GAME_WORD + p.word);
        game_state(*r);
    }
    uc_next(gid);
}

// ==================== 狼人杀（服务端权威，AI 真实调模型） ====================
static const char* wolf_role_name(int role) {
    switch (role) {
    case GR_WOLF:     return "狼人";
    case WR_WOLFKING: return "狼王";
    case GR_SEER:     return "预言家";
    case GR_WITCH:    return "女巫";
    case WR_HUNTER:   return "猎人";
    case WR_GUARD:    return "守卫";
    case WR_IDIOT:    return "白痴";
    case WR_KNIGHT:   return "骑士";
    case WR_CUPID:    return "丘比特";
    default:          return "平民";
    }
}

// 狼人阵营：普通狼 + 狼王
static bool wolf_is_wolf(int role) { return role == GR_WOLF || role == WR_WOLFKING; }
// 好人神职（屠边判定用）
static bool wolf_is_god(int role) {
    return role == GR_SEER || role == GR_WITCH || role == WR_HUNTER ||
           role == WR_GUARD || role == WR_IDIOT || role == WR_KNIGHT || role == WR_CUPID;
}

static string gg_cat(const vector<string>& v, const string& sep) {
    string o;
    for (size_t i = 0; i < v.size(); i++) { if (i) o += sep; o += v[i]; }
    return o;
}

static bool wolf_end_check(GRoom& r) {
    int wolf = 0, god = 0, civil = 0, total_god = 0, total_civil = 0;
    for (size_t i = 0; i < r.ps.size(); i++) {
        int role = r.roles.empty() ? GR_CIVIL : r.roles[i];
        if (wolf_is_god(role)) total_god++;
        else if (!wolf_is_wolf(role)) total_civil++;
        if (!r.ps[i].alive) continue;
        if (wolf_is_wolf(role)) wolf++;
        else if (wolf_is_god(role)) god++;
        else civil++;
    }
    if (wolf == 0) { r.phase = GP_OVER; game_log(r, "—— 狼人全部出局，好人阵营获胜 ——"); return true; }
    // 严格屠边：本局配置过神职且神职全灭→屠神；配置过平民且平民全灭→屠民。无平民板子不判屠民。
    if (total_god > 0 && god == 0) { r.phase = GP_OVER; game_log(r, "—— 神职全部出局，狼人屠神获胜 ——"); return true; }
    if (total_civil > 0 && civil == 0) { r.phase = GP_OVER; game_log(r, "—— 平民全部出局，狼人屠民获胜 ——"); return true; }
    return false;
}

static void wolf_ai_act(int gid, int idx, int rs);
static void wolf_submit(int gid, int idx, int target);
static void wolf_dawn(int gid);
static void wolf_dawn_finish(int gid);
static void wolf_settle_finish(int gid);
static bool wolf_on_death_locked(GRoom& r, int idx, int cause);
static void wolf_do_shoot(int gid, int shooter, int target);
static void wolf_ai_shoot(int gid, int idx);
static void wolf_shot_timeout(int gid);

// AI 的夜间行动：狼人挑目标、预言家挑查验、女巫看刀口决定
static void wolf_ai_act(int gid, int idx, int rs) {
    int role = -1, kill = -1;
    string nick;
    vector<int> cand;
    vector<string> names;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_NIGHT || r->round != rs) return;
        if (idx < 0 || idx >= (int)r->ps.size() || !r->ps[idx].alive) return;
        if (r->night_act[idx] != -1) return;
        role = r->roles[idx];
        nick = r->ps[idx].nick;
        kill = r->wolf_kill;
        for (int k = 0; k < (int)r->ps.size(); k++) {
            if (!r->ps[k].alive) continue;
            if (role == WR_GUARD) { cand.push_back(k); names.push_back(r->ps[k].nick); continue; }  // 守卫可以守自己
            if (k == idx) continue;
            if (wolf_is_wolf(role) && wolf_is_wolf(r->roles[k])) continue;
            if (role == GR_SEER && r->seer_seen.count(k)) continue;
            cand.push_back(k);
            names.push_back(r->ps[k].nick);
        }
    }
    if (cand.empty()) { wolf_submit(gid, idx, -1); return; }
    string sys, usr;
    if (wolf_is_wolf(role)) {
        sys = "你在玩狼人杀，身份是狼人" + string(role == WR_WOLFKING ? "（狼王）" : "") + "。只输出一个玩家昵称，不要解释、不要标点。";
        usr = "可下手的目标：" + gg_cat(names, "、") + "。今晚刀谁？只输出昵称。";
    } else if (role == GR_SEER) {
        sys = "你在玩狼人杀，身份是预言家。只输出一个玩家昵称，不要解释。";
        usr = "可查验的目标：" + gg_cat(names, "、") + "。你想查谁？只输出昵称。";
    } else if (role == WR_GUARD) {
        sys = "你在玩狼人杀，身份是守卫。只输出一个玩家昵称（可以是你自己），不要解释、不要标点。";
        usr = "今晚你要守护谁？可选目标：" + gg_cat(names, "、") + "。只输出昵称。";
    } else {
        sys = "你在玩狼人杀，身份是女巫。只输出一个玩家昵称，或者输出两个字「不动」。";
        string kn;
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (r && kill >= 0 && kill < (int)r->ps.size()) kn = r->ps[kill].nick;
        }
        usr = (kn.empty() ? "今晚没人被刀。" : "今晚 " + kn + " 被狼人刀了。") +
              "可选目标：" + gg_cat(names, "、") +
              "。想救就输出被刀者的昵称，想毒就输出别人的昵称，不行动输出「不动」。";
    }
    string pick = game_ai(sys, usr, 24);
    int t = -1;
    if (!pick.empty() && pick.find("不动") == string::npos)
        for (size_t i = 0; i < names.size(); i++)
            if (pick == names[i] || pick.find(names[i]) != string::npos) { t = cand[i]; break; }
    wolf_submit(gid, idx, t);
}

// 一次夜间行动落地；收齐后推进到天亮
static void wolf_submit(int gid, int idx, int target) {
    bool dawn = false;
    vector<int> aiw;
    int rs = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_NIGHT) return;
        if (idx < 0 || idx >= (int)r->ps.size() || !r->ps[idx].alive) return;
        if (r->night_act[idx] != -1) return;
        rs = r->round;
        int role = r->roles[idx];
        // 狼在 wstage=0 行动；预言家/守卫/女巫等狼刀确定（wstage=1）后才能行动，防止提前提交导致待办残留卡死
        if (wolf_is_wolf(role) ? r->wstage != 0 : r->wstage != 1) return;
        if (wolf_is_wolf(role)) {
            if (target >= 0 && (wolf_is_wolf(r->roles[target]) || !r->ps[target].alive)) target = -1;
            r->night_act[idx] = target;
            r->night_pending.erase(idx);
            // 所有狼都定了才算刀口
            bool all = true;
            for (size_t k = 0; k < r->ps.size(); k++)
                if (r->ps[k].alive && wolf_is_wolf(r->roles[k]) && r->night_act[k] == -1) all = false;
            if (all && r->wstage == 0) {
                map<int, int> cnt;
                for (size_t k = 0; k < r->ps.size(); k++)
                    if (r->ps[k].alive && wolf_is_wolf(r->roles[k]) && r->night_act[k] >= 0) cnt[r->night_act[k]]++;
                int best = -1, bestc = 0;
                for (auto& kv : cnt) if (kv.second > bestc) { bestc = kv.second; best = kv.first; }
                r->wolf_kill = best;
                r->wstage = 1;
                // 神职接棒
                for (size_t k = 0; k < r->ps.size(); k++) {
                    if (!r->ps[k].alive) continue;
                    if (r->roles[k] == GR_SEER) r->night_pending.insert((int)k);
                    if (r->roles[k] == WR_GUARD) r->night_pending.insert((int)k);
                    if (r->roles[k] == GR_WITCH && (r->heal_left > 0 || r->poison_left > 0)) r->night_pending.insert((int)k);
                }
                // 告诉女巫刀口
                for (size_t k = 0; k < r->ps.size(); k++) {
                    if (r->ps[k].alive && r->roles[k] == GR_WITCH && (r->heal_left > 0 || r->poison_left > 0)) {
                        string kn = (best >= 0) ? r->ps[best].nick : string("没有人");
                        game_priv(*r, (int)k, "女巫：今晚的刀口", (best >= 0 ? kn + " 被狼人刀了。" : "今晚没人被刀。") +
                                  "\n点被刀的人=用解药救，点别人=下毒，点自己=这夜不动。");
                    }
                }
                for (int k : r->night_pending) if (r->ps[k].is_ai && k != idx) aiw.push_back(k);
            }
        } else if (role == GR_SEER) {
            if (target >= 0 && target < (int)r->ps.size()) {
                r->seer_seen.insert(target);
                game_priv(*r, idx, "验人结果", r->ps[target].nick + " 的身份是【" +
                          (wolf_is_wolf(r->roles[target]) ? "狼人" : "好人") + "】");
            }
            r->night_act[idx] = target;
            r->night_pending.erase(idx);
        } else if (role == WR_GUARD) {
            // 守卫：target 为守护目标（点自己=守自己）；-1 表示放弃
            if (target >= 0 && target < (int)r->ps.size() && r->ps[target].alive) r->night_act[idx] = target;
            else r->night_act[idx] = -1;
            r->night_pending.erase(idx);
        } else if (role == GR_WITCH) {
            if (target >= 0 && target == r->wolf_kill && r->heal_left > 0) {
                r->wolf_saved = 1; r->heal_left--;
                game_log(*r, "—— 夜里有淡淡的药味飘过 ——");
            } else if (target >= 0 && target != idx && r->poison_left > 0 && target < (int)r->ps.size() && r->ps[target].alive) {
                r->witch_poison = target; r->poison_left--;
            }
            r->night_act[idx] = (target == idx) ? -2 : target;
            r->night_pending.erase(idx);
        } else {
            r->night_pending.erase(idx);
        }
        game_state(*r);
        if (r->wstage == 1 && r->night_pending.empty()) dawn = true;
    }
    for (int k : aiw) thread([=]() { wolf_ai_act(gid, k, rs); }).detach();
    if (dawn) wolf_dawn(gid);
}

// 死者是否具备开枪资格（猎人/狼王，且非被毒）。假定调用方持 g_gmx。
static bool wolf_on_death_locked(GRoom& r, int idx, int cause) {
    if (idx < 0 || idx >= (int)r.ps.size()) return false;
    int role = r.roles.empty() ? GR_CIVIL : r.roles[idx];
    if ((role == WR_HUNTER || role == WR_WOLFKING) && cause != 1 && !r.shot_done.count(idx)) {
        r.shot_done.insert(idx);
        r.shot_queue.push_back(idx);
        if (!r.ps[idx].is_ai) {
            game_priv(r, idx, "你已出局，可以开枪",
                      "你是【" + string(wolf_role_name(role)) + "】，现在可以开枪带走一名玩家。\n"
                      "点左边任意存活玩家开枪；点自己=放弃开枪。");
        }
        return true;
    }
    return false;
}

// 开枪完成后若队列已空，按上下文续跑：0=夜间天亮，1=白天放逐
static void wolf_resume_after_shot(int gid, int ctx) {
    if (ctx == 0) wolf_dawn_finish(gid);
    else wolf_settle_finish(gid);
}

static void wolf_do_shoot(int gid, int shooter, int target) {
    bool resume = false; int ctx = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r) return;
        auto it = find(r->shot_queue.begin(), r->shot_queue.end(), shooter);
        if (it == r->shot_queue.end()) return;
        r->shot_queue.erase(it);
        if (target >= 0 && target < (int)r->ps.size() && r->ps[target].alive && target != shooter) {
            r->ps[target].alive = false;
            game_log(*r, r->ps[shooter].nick + " 开枪带走了 " + r->ps[target].nick +
                     "（身份【" + wolf_role_name(r->roles[target]) + "】）");
            wolf_on_death_locked(*r, target, 3);  // 被开枪带走，猎人/狼王可连锁开枪
        } else {
            game_log(*r, r->ps[shooter].nick + " 放弃了开枪");
        }
        game_state(*r);
        if (r->shot_queue.empty()) { resume = true; ctx = r->shot_context; }
    }
    if (resume) wolf_resume_after_shot(gid, ctx);
}

static void wolf_ai_shoot(int gid, int idx) {
    int role = 0; vector<int> cand; vector<string> names;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || idx < 0 || idx >= (int)r->ps.size()) return;
        role = r->roles[idx];
        for (int k = 0; k < (int)r->ps.size(); k++)
            if (r->ps[k].alive && k != idx) { cand.push_back(k); names.push_back(r->ps[k].nick); }
    }
    if (cand.empty()) { wolf_do_shoot(gid, idx, -1); return; }
    string sys = "你在玩狼人杀，你出局了，现在要开枪带走一名玩家。只输出一个玩家昵称，不要解释。";
    string usr = "你是【" + string(wolf_role_name(role)) + "】。场上存活玩家：" + gg_cat(names, "、") +
                 "。" + (wolf_is_wolf(role) ? "优先带走最像神职/好人的玩家。" : "优先带走最像狼人的玩家。") + "只输出昵称。";
    string pick = game_ai(sys, usr, 24);
    int t = -1;
    if (!pick.empty()) for (size_t i = 0; i < names.size(); i++)
        if (pick == names[i] || pick.find(names[i]) != string::npos) { t = cand[i]; break; }
    wolf_do_shoot(gid, idx, t);
}

// 开枪等待超时：剩余等待者一律视为放弃，直接续跑
static void wolf_shot_timeout(int gid) {
    bool resume = false; int ctx = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->shot_queue.empty()) return;
        if (time(0) < r->shot_deadline) return;
        game_log(*r, "—— 开枪超时，未开枪的人按放弃处理 ——");
        r->shot_queue.clear();
        ctx = r->shot_context; resume = true;
        game_state(*r);
    }
    if (resume) wolf_resume_after_shot(gid, ctx);
}

// 夜间死亡结算后进入白天发言（假定持锁）
static void wolf_enter_speak(GRoom& r) {
    r.phase = GP_SPEAK;
    r.turn = 0;
    for (auto& p : r.ps) { p.votes = 0; p.voted = false; p.say.clear(); }
    while (r.turn < (int)r.ps.size() && !r.ps[r.turn].alive) r.turn++;
    r.turn_at = time(0);
}

static void wolf_dawn_finish(int gid) {
    bool speak = false;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_NIGHT || !r->shot_queue.empty()) return;
        if (wolf_end_check(*r)) { game_state(*r); return; }
        wolf_enter_speak(*r);
        game_state(*r);
        speak = true;
    }
    if (speak) uc_next(gid);
}

static void wolf_dawn(int gid) {
    bool need_shoot = false;
    vector<int> ai_shoot;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_NIGHT) return;
        string dead;
        int guard_idx = -1;
        for (size_t i = 0; i < r->ps.size(); i++)
            if (r->roles[i] == WR_GUARD) guard_idx = (int)i;  // 守卫本夜行动已记录，即使其本人被刀，守护仍生效
        int guard_save = (guard_idx >= 0 && r->night_act[guard_idx] >= 0 &&
                          r->night_act[guard_idx] == r->wolf_kill);
        if (r->wolf_kill >= 0 && r->wolf_kill < (int)r->ps.size() && r->ps[r->wolf_kill].alive &&
            !r->wolf_saved && !guard_save) {
            int v = r->wolf_kill;
            r->ps[v].alive = false;
            dead += r->ps[v].nick;
            if (wolf_on_death_locked(*r, v, 0)) need_shoot = true;
        }
        if (r->witch_poison >= 0 && r->witch_poison < (int)r->ps.size() && r->ps[r->witch_poison].alive) {
            int v = r->witch_poison;
            r->ps[v].alive = false;
            dead += (dead.empty() ? "" : "、") + r->ps[v].nick;
            if (wolf_on_death_locked(*r, v, 1)) need_shoot = true;  // 被毒不能开枪
        }
        if (dead.empty()) game_log(*r, "—— 天亮了，昨晚是个平安夜 ——");
        else game_log(*r, "—— 天亮了，昨晚 " + dead + " 出局 ——");
        if (wolf_end_check(*r)) { game_state(*r); return; }
        if (need_shoot) {
            r->shot_context = 0;
            r->shot_deadline = time(0) + 30; r->turn_at = time(0);
            game_state(*r);
            for (int s : r->shot_queue) if (r->ps[s].is_ai) ai_shoot.push_back(s);
        } else {
            wolf_enter_speak(*r);
            game_state(*r);
        }
    }
    for (int s : ai_shoot) thread([=]() { wolf_ai_shoot(gid, s); }).detach();
    if (need_shoot) return;  // 等开枪完成，wolf_do_shoot 会续跑 wolf_dawn_finish
    uc_next(gid);
}

static void wolf_night(int gid) {
    vector<int> aiw;
    int rs = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase == GP_OVER) return;
        r->phase = GP_NIGHT;
        r->round++;
        r->wstage = 0;
        r->wolf_kill = -1; r->wolf_saved = 0; r->witch_poison = -1;
        r->shot_queue.clear(); r->shot_context = 0;  // shot_done 整局保留，防止同一人重复开枪
        r->night_act.assign(r->ps.size(), -1);
        r->night_pending.clear();
        for (size_t i = 0; i < r->ps.size(); i++)
            if (r->ps[i].alive && wolf_is_wolf(r->roles[i])) r->night_pending.insert((int)i);
        rs = r->round;
        game_log(*r, "—— 第 " + to_string(r->round) + " 夜，天黑请闭眼 ——");
        for (size_t i = 0; i < r->ps.size(); i++) {
            if (!r->ps[i].alive) continue;
            int ro = r->roles[i];
            if (wolf_is_wolf(ro)) {
                string mates;
                for (size_t k = 0; k < r->ps.size(); k++)
                    if (k != i && wolf_is_wolf(r->roles[k])) mates += (mates.empty() ? "" : "、") + r->ps[k].nick;
                game_priv(*r, (int)i, string("你的身份：") + (ro == WR_WOLFKING ? "狼王" : "狼人"),
                          "队友 " + (mates.empty() ? string("（只剩你）") : mates) +
                          "\n点左边一个玩家，今晚刀掉他。" +
                          (ro == WR_WOLFKING ? "\n你是狼王，出局时可开枪带走一人（被毒除外）。" : ""));
            } else if (ro == GR_SEER) {
                game_priv(*r, (int)i, "你的身份：预言家", "等狼人行动完，点左边一个玩家查验身份，结果只发给你。");
            } else if (ro == WR_GUARD) {
                game_priv(*r, (int)i, "你的身份：守卫", "等狼人行动完，点左边一个玩家守护（可点自己守自己）。被守护的人当夜不会被狼刀死。");
            } else if (ro == GR_WITCH && (r->heal_left > 0 || r->poison_left > 0)) {
                game_priv(*r, (int)i, "你的身份：女巫", "解药 " + to_string(r->heal_left) + " 瓶，毒药 " +
                          to_string(r->poison_left) + " 瓶。\n刀口出来后会单独通知你：点被刀的人=救，点别人=毒，点自己=这夜不动。");
            } else {
                game_priv(*r, (int)i, "你的身份：平民", "你没有夜间行动，天亮后靠发言和投票找出狼人。");
            }
        }
        game_state(*r);
        for (int k : r->night_pending) if (r->ps[k].is_ai) aiw.push_back(k);
    }
    for (int k : aiw) thread([=]() { wolf_ai_act(gid, k, rs); }).detach();
}

static void wolf_start(int gid, const string& cfg) {
    int n = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->started) return;
        n = (int)r->ps.size();
        if (n < 5) { game_log(*r, "狼人杀至少 5 人才好开局，现在 " + to_string(n) + " 个，点「加 AI」补人"); return; }
    }
    // 7 位配置：狼,狼王,预,女,猎,守,白；缺省（旧客户端/再来一局未带）按人数自动
    int en[7] = { 1, (n >= 7) ? 1 : 0, 1, 1, (n >= 6) ? 1 : 0, (n >= 7) ? 1 : 0, (n >= 9) ? 1 : 0 };
    if (!cfg.empty()) {
        vector<string> parts; string cur;
        for (size_t i = 0; i < cfg.size(); i++) {
            char c = cfg[i];
            if (c == ',') { parts.push_back(cur); cur.clear(); }
            else if (c >= '0' && c <= '9') cur.push_back(c);
        }
        if (!cur.empty()) parts.push_back(cur);
        for (int i = 0; i < 7 && i < (int)parts.size(); i++) en[i] = (atoi(parts[i].c_str()) != 0) ? 1 : 0;
    }
    int godCount = en[2] + en[3] + en[4] + en[5] + en[6];
    if (godCount >= n) {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (r) game_log(*r, "神职共 " + to_string(godCount) + " 个，已达到或超过人数 " + to_string(n) + "，至少要留 1 个狼人，请减少神职或加 AI");
        return;
    }
    int wolfCount = n - godCount;  // 剩余玩家全部作为狼人，不设平民
    vector<int> order;
    for (int i = 0; i < n; i++) order.push_back(i);
    for (int i = n - 1; i > 0; i--) { int j = rand() % (i + 1); int t = order[i]; order[i] = order[j]; order[j] = t; }
    vector<int> roles(n, GR_WOLF);  // 默认全狼，神职覆盖前 godCount 个位置
    int p = 0;
    if (en[2]) roles[order[p++]] = GR_SEER;
    if (en[3]) roles[order[p++]] = GR_WITCH;
    if (en[4]) roles[order[p++]] = WR_HUNTER;
    if (en[5]) roles[order[p++]] = WR_GUARD;
    if (en[6]) roles[order[p++]] = WR_IDIOT;
    if (en[1]) {  // 狼王：在剩余狼位中随机 1 个
        vector<int> wpos;
        for (int i = p; i < n; i++) wpos.push_back(order[i]);
        if (!wpos.empty()) roles[wpos[rand() % wpos.size()]] = WR_WOLFKING;
    }
    string godNames;
    if (en[2]) godNames += "预言家 ";
    if (en[3]) godNames += "女巫 ";
    if (en[4]) godNames += "猎人 ";
    if (en[5]) godNames += "守卫 ";
    if (en[6]) godNames += "白痴 ";
    if (godNames.empty()) godNames = "无";
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->started) return;
        r->roles = roles;
        r->started = true;
        r->round = 0;
        r->turn = 0;
        r->heal_left = 1; r->poison_left = 1;
        r->seer_seen.clear();
        r->wolf_kill = -1; r->wolf_saved = 0; r->witch_poison = -1;
        r->idiot_revealed = 0;
        r->shot_queue.clear(); r->shot_done.clear(); r->shot_context = 0; r->shot_deadline = 0;
        for (auto& q : r->ps) { q.alive = true; q.votes = 0; q.voted = false; q.say.clear(); }
        game_log(*r, "狼人杀开局：" + to_string(n) + " 人，" + to_string(wolfCount) +
                  " 狼（含" + string(en[1] ? "狼王" : "普通狼") + "），神职：" + godNames + "，不设平民。");
        for (int i = 0; i < n; i++) {
            string tip = "本局你的身份是【" + string(wolf_role_name(r->roles[i])) + "】。" +
                         (wolf_is_wolf(r->roles[i]) ? "夜晚和队友一起刀人，白天伪装成好人。" : "白天发言投票，找出所有狼人。");
            if (r->roles[i] == WR_WOLFKING) tip += "\n你是狼王：被放逐或被刀出局时可开枪带走一人（被女巫毒死不能开枪）。";
            if (r->roles[i] == WR_HUNTER) tip += "\n你是猎人：被放逐或被刀出局时可开枪带走一人（被女巫毒死不能开枪）。";
            if (r->roles[i] == WR_GUARD) tip += "\n你是守卫：每晚守护一人（可守自己），被守护者当夜不会被狼刀死。";
            if (r->roles[i] == WR_IDIOT) tip += "\n你是白痴：被放逐时翻牌免死，但从此失去投票权。";
            game_priv(*r, i, "你的身份：" + string(wolf_role_name(r->roles[i])), tip);
        }
        game_state(*r);
    }
    wolf_night(gid);
}

static void wolf_settle_finish(int gid) {
    bool next = false;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_VOTE || !r->shot_queue.empty()) return;
        if (wolf_end_check(*r)) { game_state(*r); return; }
        game_state(*r);
        next = true;
    }
    if (next) wolf_night(gid);
}

static void wolf_settle(int gid) {
    bool need_shoot = false, next = false;
    vector<int> ai_shoot;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_VOTE) return;
        int best = -1, bestc = -1, tie = 0;
        for (size_t i = 0; i < r->ps.size(); i++) {
            if (!r->ps[i].alive) continue;
            if (r->ps[i].votes > bestc) { bestc = r->ps[i].votes; best = (int)i; tie = 1; }
            else if (r->ps[i].votes == bestc && bestc > 0) tie++;
        }
        if (best < 0 || bestc <= 0) {
            game_log(*r, "本轮无人得票，无人被放逐，进入夜晚");
            game_state(*r); next = true;
        } else if (tie > 1) {
            game_log(*r, "平票（" + to_string(bestc) + " 票并列），本轮无人被放逐，进入夜晚");
            game_state(*r); next = true;
        } else if (r->roles[best] == WR_IDIOT && !r->idiot_revealed) {
            r->idiot_revealed = 1;
            game_log(*r, r->ps[best].nick + " 翻牌为【白痴】，免死，但从此失去投票权");
            game_state(*r); next = true;
        } else {
            r->ps[best].alive = false;
            game_log(*r, r->ps[best].nick + " 被放逐，身份是【" + wolf_role_name(r->roles[best]) + "】");
            if (wolf_end_check(*r)) { game_state(*r); return; }
            if (wolf_on_death_locked(*r, best, 2)) {
                need_shoot = true;
                r->shot_context = 1;
                r->shot_deadline = time(0) + 30; r->turn_at = time(0);
                game_state(*r);
                for (int s : r->shot_queue) if (r->ps[s].is_ai) ai_shoot.push_back(s);
            } else {
                game_state(*r);
                next = true;
            }
        }
    }
    for (int s : ai_shoot) thread([=]() { wolf_ai_shoot(gid, s); }).detach();
    if (need_shoot) return;  // 等开枪回调 wolf_settle_finish
    if (next) wolf_settle_finish(gid);
}

// 夜晚卡住时（有人不点）由 game_tick 强制推进：AI 或未动作的人一律放弃/随机
static void wolf_tick_force(int gid) {
    vector<int> pend;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_NIGHT) return;
        for (int i : r->night_pending) pend.push_back(i);
        if (pend.empty()) return;
        game_log(*r, "—— 夜间行动超时，未行动的人按放弃处理 ——");
    }
    for (int i : pend) wolf_submit(gid, i, -1);
}

// ==================== 剧本杀（AI 现场写本） ====================
static void murder_send_cards(GRoom& r) {
    for (size_t i = 0; i < r.ps.size(); i++) {
        bool mur = ((int)i == r.m_criminal);
        string body = "剧本：" + r.m_title + "\n背景：" + r.m_story + "\n\n你是【" + r.m_rname[i] + "】\n" +
                      r.m_rdesc[i] + "\n\n" + (mur ? "你就是凶手，别说漏嘴，把嫌疑引到别人身上。"
                                                    : "你不是凶手，帮大家把真凶找出来。");
        game_priv(r, (int)i, "你的角色：" + r.m_rname[i], body);
    }
}

static void murder_start(int gid) {
    int n = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->started) return;
        n = (int)r->ps.size();
        if (n < 3) { game_log(*r, "剧本杀至少 3 人，现在 " + to_string(n) + " 个，点「加 AI」补人"); return; }
        game_log(*r, "AI 正在写这一本……");
    }
    string sys = "你是剧本杀作者。写一个封闭空间里的凶案剧本，严格按下面 5 类行输出，不要任何多余说明、不要 Markdown、不要编号：\n"
                 "标题：<10字以内>\n"
                 "背景：<50字以内>\n"
                 "角色：<姓名>|<一句话身份>|<这个角色隐藏的秘密，25字以内>\n"
                 "凶手：<凶手姓名，必须出现在角色里>\n"
                 "线索：<线索1>|<线索2>|<线索3>|<线索4>|<线索5>\n"
                 "角色行要写满指定人数，每人一行。";
    string usr = "人数 " + to_string(n) + "。写 " + to_string(n) + " 个角色，其中恰好 1 个是凶手。全部用简体中文。";
    string raw = game_ai(sys, usr, 900);

    string title, story, clue_line, killer_name;
    vector<string> rname, rdesc;
    if (!raw.empty()) {
        vector<string> lines;
        {
            string cur;
            for (size_t i = 0; i < raw.size(); i++) {
                if (raw[i] == '\n' || raw[i] == '\r') { if (!cur.empty()) lines.push_back(cur); cur.clear(); }
                else cur += raw[i];
            }
            if (!cur.empty()) lines.push_back(cur);
        }
        for (size_t i = 0; i < lines.size(); i++) {
            string L = lines[i];
            size_t c = L.find('：');
            if (c == string::npos || c > 8) c = L.find(':');
            if (c == string::npos || c > 8) continue;
            string key = L.substr(0, c), val = L.substr(c + 1);
            if (key.find("标题") != string::npos) { if (title.empty()) title = game_clean(val, 40); }
            else if (key.find("背景") != string::npos) { if (story.empty()) story = game_clean(val, 120); }
            else if (key.find("凶手") != string::npos) { killer_name = game_clean(val, 20); }
            else if (key.find("线索") != string::npos) { clue_line = val; }
            else if (key.find("角色") != string::npos) {
                vector<string> f;
                string cur2;
                for (size_t k = 0; k < val.size(); k++) {
                    if (val[k] == '|' || val[k] == '｜') { f.push_back(cur2); cur2.clear(); }
                    else cur2 += val[k];
                }
                f.push_back(cur2);
                if (f.size() >= 2) {
                    rname.push_back(game_clean(f[0], 16));
                    rdesc.push_back(game_clean((f.size() >= 3 ? f[1] + "：" + f[2] : f[1]), 90));
                }
            }
        }
    }
    if (title.empty()) title = "雨夜山庄";
    if (story.empty()) story = "暴雨封山，山庄里的主人死在了书房，所有人都有不在场证明。";
    if ((int)rname.size() < n) {
        const char* fb_name[] = { "管家", "医生", "记者", "学生", "商人", "画家", "司机", "厨师" };
        const char* fb_desc[] = {
            "山庄管家|在这干了二十年，最近被主人扣了工钱|你在账本上动过手脚",
            "家庭医生|主人的私人医生，每周来一次|主人知道了你的一件旧事",
            "外派记者|来采访山庄的传闻|你其实是为了一封匿名信而来",
            "借宿的学生|暴雨把你们困在了这里|你偷看过主人的抽屉",
            "来访的商人|和主人有一笔没谈成的生意|你带了不该带的东西",
            "常驻画家|给山庄画壁画|你半夜去过书房",
            "开车的老司机|送主人上山十年|你知道主人的秘密通道",
            "掌勺厨师|负责今晚的宴席|你的汤里少了一味药"
        };
        while ((int)rname.size() < n) {
            int k = (int)rname.size() % 8;
            vector<string> f;
            string s = fb_desc[k], cur3;
            for (size_t i = 0; i < s.size(); i++) {
                if (s[i] == '|') { f.push_back(cur3); cur3.clear(); }
                else cur3 += s[i];
            }
            f.push_back(cur3);
            rname.push_back(fb_name[k]);
            rdesc.push_back(f.size() >= 3 ? f[0] + "：" + f[1] : f[0]);
        }
    }
    if (rname.size() > (size_t)n) { rname.resize(n); rdesc.resize(n); }
    vector<string> clues;
    if (!clue_line.empty()) {
        string cur4;
        for (size_t i = 0; i <= clue_line.size(); i++) {
            if (i == clue_line.size() || clue_line[i] == '|' || clue_line[i] == '｜') {
                string c = game_clean(cur4, 80);
                if (!c.empty()) clues.push_back(c);
                cur4.clear();
            } else cur4 += clue_line[i];
        }
    }
    if (clues.empty()) {
        clues.push_back("书房的门是从里面反锁的，窗户却开了一条缝。");
        clues.push_back("地毯上有一串湿脚印，尺码比死者小一号。");
        clues.push_back("死者手里攥着半张被撕掉的收据。");
    }
    int criminal = rand() % n;
    for (int i = 0; i < (int)rname.size(); i++) if (!killer_name.empty() && rname[i] == killer_name) { criminal = i; break; }

    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->started) return;
        r->m_title = game_clean(title, 40);
        r->m_story = game_clean(story, 120);
        r->m_rname = rname;
        r->m_rdesc = rdesc;
        r->m_clues = clues;
        r->m_criminal = criminal;
        r->clue_stage = 0;
        r->roles.assign(r->ps.size(), GR_INNOCENT);
        r->roles[criminal] = GR_MURDERER;
        r->started = true;
        r->phase = GP_SPEAK;
        r->round = 1;
        r->turn = 0;
        r->turn_at = time(0);
        for (auto& q : r->ps) { q.alive = true; q.votes = 0; q.voted = false; q.say.clear(); q.word = ""; }
        game_log(*r, "《" + r->m_title + "》开本了：" + r->m_story);
        game_log(*r, "第一幕：每人用一句话介绍自己的角色，别把秘密全说了。");
        murder_send_cards(*r);
        game_state(*r);
    }
    uc_next(gid);
}

static void murder_settle(int gid) {
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_VOTE) return;
        int best = -1, bestc = -1;
        for (size_t i = 0; i < r->ps.size(); i++) {
            if (!r->ps[i].alive) continue;
            if (r->ps[i].votes > bestc) { bestc = r->ps[i].votes; best = (int)i; }
        }
        if (best < 0) return;
        r->phase = GP_OVER;
        string who = r->ps[best].nick;
        if (best == r->m_criminal) {
            game_log(*r, "大家指认 " + who + "（" + r->m_rname[best] + "），他就是凶手！好人阵营获胜。");
        } else {
            game_log(*r, "大家指认 " + who + "（" + r->m_rname[best] + "），可惜他不是凶手。");
            game_log(*r, "真凶是 " + r->ps[r->m_criminal].nick + "（" + r->m_rname[r->m_criminal] + "），凶手获胜。");
        }
        string all;
        for (size_t i = 0; i < r->ps.size() && i < r->m_rname.size(); i++)
            all += (all.empty() ? "" : "、") + r->ps[i].nick + "=" + r->m_rname[i];
        if (!all.empty()) game_log(*r, "角色对照：" + all);
        game_state(*r);
    }
}

// ==================== 恶魔轮盘赌（GT_ROULETTE）====================
// 复用游戏房间/玩家/日志/广播框架；枪膛、血量、回合等专属状态挂在 GRoom.rt_* 上。
static void rt_schedule_ai(int gid, int idx);
static void rt_do_action(int gid, int idx, const string& action);

static void rt_broadcast(GRoom& r) {
    string out = LC_TAG_RT_STATE + to_string(r.id) + "|" + to_string(r.phase) + "|"
               + to_string(r.turn) + "|" + to_string(r.round) + "|"
               + to_string(r.rt_live) + "|" + to_string(r.rt_blank) + "|"
               + to_string((int)r.rt_shells.size() - r.rt_pos) + "|"
               + to_string(r.rt_action_started ? 1 : 0) + "|";
    for (size_t i = 0; i < r.ps.size(); i++) {
        const GPlayer& p = r.ps[i];
        int hp = (i < r.rt_hp.size()) ? r.rt_hp[i] : 4;
        out += "\n" + p.nick + "|" + to_string(hp) + "|" + (p.alive ? "1" : "0") + "|"
             + to_string(p.ai_level) + "|" + (p.is_ai ? "1" : "0")
             + "|" + (p.rt_signed ? "1" : "0") + "|";   // 第6字段：是否已签生死状
        for (size_t k = 0; k < p.rt_items.size(); k++) { if (k) out += ","; out += to_string(p.rt_items[k]); }  // 第7字段：道具 id 列表（对手可见）
    }
    game_to_room(r, out);
    // 私密下发每个玩家自己的膛位揭示（手机/放大镜），对手不可见
    for (size_t i = 0; i < r.ps.size() && i < r.rt_reveal.size(); i++) {
        if (r.ps[i].is_ai || !r.ps[i].sock) continue;
        string rv = LC_TAG_RT_REVEAL;
        for (size_t k = 0; k < r.rt_reveal[i].size(); k++) { if (k) rv += ","; rv += to_string(r.rt_reveal[i][k].first) + ":" + to_string(r.rt_reveal[i][k].second); }
        send_msg(r.ps[i].sock, rv);
    }
}

// 膛位前移（开枪/啤酒退弹）：所有玩家揭示序号 -1，被发射的第 1 发移除
static void rt_reveal_shift(GRoom& r) {
    for (auto& rv : r.rt_reveal) {
        vector<pair<int,int>> nv;
        for (auto& pr : rv) { int s = pr.first - 1; if (s >= 1) nv.push_back({ s, pr.second }); }
        rv.swap(nv);
    }
}
// 逆转器翻转当前膛位后：更新所有玩家揭示中第 1 发的类型
static void rt_reveal_flip_current(GRoom& r) {
    int t = (r.rt_pos >= 0 && r.rt_pos < (int)r.rt_shells.size()) ? r.rt_shells[r.rt_pos] : 0;
    for (auto& rv : r.rt_reveal) for (auto& pr : rv) if (pr.first == 1) pr.second = t;
}

static void rt_reset(GRoom& r) {
    r.rt_hp.clear(); r.rt_shells.clear(); r.rt_pos = 0;
    r.rt_live = 0; r.rt_blank = 0; r.rt_busy = -1;
    r.rt_reveal.clear();
    r.rt_sign_data.clear();
}

// 前向声明：道具发放/私密下发定义在后面（rt_reload 重新装填时要补给）
static void rt_give_item(GRoom& r, int idx, int id);
static void rt_send_items(int gid, int idx);

static void rt_reload(GRoom& r) {
    int n = 2 + rand() % 7;                    // 原版：2~8 发
    int live = 1 + rand() % (n - 1);           // 至少 1 实弹、1 空包
    r.rt_shells.assign(n, 0);
    for (int i = 0; i < live; i++) r.rt_shells[i] = 1;
    for (int i = n - 1; i > 0; i--) { int j = rand() % (i + 1); swap(r.rt_shells[i], r.rt_shells[j]); }
    r.rt_pos = 0; r.rt_live = live; r.rt_blank = n - live;
    for (auto& rv : r.rt_reveal) rv.clear();   // 新弹仓，旧揭示全部失效
    game_log(r, "—— 重新装填：枪膛已上膛（实弹 " + to_string(live) + " / 空包 " + to_string(n - live) + "）——");
    // 实弹打完重新装填 = 一个回合：给所有存活真人各随机补给 2 件（库存硬上限 8）
    if (r.phase == GP_RT) {
        for (size_t i = 0; i < r.ps.size(); i++) {
            if (!r.ps[i].is_ai && r.ps[i].alive) {
                for (int k = 0; k < 2; k++) rt_give_item(r, (int)i, 1 + rand() % 9);
                rt_send_items(r.id, (int)i);
            }
        }
    }
}

static int rt_next_alive(GRoom& r, int from) {
    int n = (int)r.ps.size();
    for (int step = 1; step <= n; step++) {
        int i = (from + step) % n;
        if (r.ps[i].alive) return i;
    }
    return -1;
}

static int rt_alive_count(GRoom& r) {
    int c = 0; for (size_t i = 0; i < r.ps.size(); i++) if (r.ps[i].alive) c++; return c;
}

// 推进到下一存活座位；只剩一人则结束。返回 true=本局已结束。
static bool rt_advance(GRoom& r, int from) {
    if (rt_alive_count(r) <= 1) {
        r.phase = GP_OVER;
        string win = "（无人存活）";
        for (size_t i = 0; i < r.ps.size(); i++) if (r.ps[i].alive) { win = r.ps[i].nick; break; }
        game_log(r, "★ 恶魔轮盘赌结束，幸存者：" + win + " ★");
        rt_broadcast(r);
        return true;
    }
    int nx = rt_next_alive(r, from);
    if (nx < 0) { r.phase = GP_OVER; rt_broadcast(r); return true; }
    if (r.rt_cuffed == nx) {
        game_log(r, r.ps[nx].nick + " 被手铐锁住，无法行动，跳过本回合");
        r.rt_cuffed = -1;
        int nx2 = rt_next_alive(r, nx);
        if (nx2 < 0) { r.phase = GP_OVER; rt_broadcast(r); return true; }
        nx = nx2;
    }
    r.turn = nx; r.turn_at = time(0);
    rt_broadcast(r);
    if (r.ps[nx].is_ai) rt_schedule_ai(r.id, nx);
    return false;
}

// 简单人机：纯本地启发式，不调云端。按剩余实弹概率决定朝己/朝敌，带少量失误。
static string rt_ai_easy(GRoom& r, int idx) {
    int live = 0, blank = 0;
    for (int i = r.rt_pos; i < (int)r.rt_shells.size(); i++) { if (r.rt_shells[i]) live++; else blank++; }
    int tot = live + blank;
    double p = tot > 0 ? (double)live / tot : 0.5;
    int myhp = (idx < (int)r.rt_hp.size()) ? r.rt_hp[idx] : 4;
    int tgt = -1, best = 99;
    for (size_t i = 0; i < r.ps.size(); i++) {
        if ((int)i == idx || !r.ps[i].alive) continue;
        int h = (i < r.rt_hp.size()) ? r.rt_hp[i] : 4;
        if (h < best) { best = h; tgt = (int)i; }
    }
    int roll = rand() % 100;
    bool shoot_self;
    if (myhp <= 1 && p > 0.30) shoot_self = false;       // 残血且实弹概率不低：绝不朝自己
    else if (p >= 0.55) shoot_self = false;              // 实弹多：打对手
    else if (p <= 0.35) shoot_self = true;               // 空包多：朝自己赌继续
    else shoot_self = (myhp >= 2 && roll < 55);          // 中间档偏保守
    if (roll < 15) shoot_self = true;                    // 简单 AI 偶尔失误
    if (shoot_self || tgt < 0) return "self";
    return "enemy:" + to_string(tgt);
}

// 困难人机：把局面发给 DeepSeek（复用 g_ai_model / g_ai_hard_model），只取 self / enemy:座位号。
static string rt_ai_hard(int gid, int idx) {
    string state;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_RT || r->turn != idx || idx >= (int)r->ps.size() || !r->ps[idx].alive) return "";
        int live = 0, blank = 0;
        for (int i = r->rt_pos; i < (int)r->rt_shells.size(); i++) { if (r->rt_shells[i]) live++; else blank++; }
        state = "你的座位号(从0开始)=" + to_string(idx) + "，你的HP=" + to_string(idx < (int)r->rt_hp.size() ? r->rt_hp[idx] : 4) + "。\n";
        state += "剩余枪膛：实弹 " + to_string(live) + " 发，空包 " + to_string(blank) + " 发（顺序未知）。\n存活玩家：\n";
        for (size_t i = 0; i < r->ps.size(); i++) if (r->ps[i].alive) {
            state += "  座位" + to_string(i) + " " + r->ps[i].nick + " HP=" + to_string(i < r->rt_hp.size() ? r->rt_hp[i] : 4)
                   + ((int)i == idx ? "（你）" : "") + "\n";
        }
    }
    string sys = "你是恶魔轮盘赌里的困难 AI 玩家。规则：枪膛随机装实弹/空包、顺序未知，只知道剩余数量；"
        "朝自己开枪若为空包可继续行动，若为实弹掉1血并换边；朝对手开枪若为实弹对手掉1血，无论空实都换边；"
        "每人 4 点生命，血量归零淘汰，最后存活者胜。只输出一个动作，不要解释、不要引号：朝自己输出 self；朝某对手输出 enemy:座位号（例如 enemy:1）。";
    string model = g_ai_hard_model.empty() ? g_ai_model : g_ai_hard_model;
    string ans = game_ai(sys, state + "\n请给出下一步动作（self 或 enemy:座位号）：", 80, model);
    if (ans.empty()) return "";
    for (size_t i = 0; i < ans.size(); i++) ans[i] = (char)tolower((unsigned char)ans[i]);
    size_t p = ans.find("enemy");
    if (p != string::npos) {
        size_t colon = ans.find(':', p);
        if (colon != string::npos) {
            string num;
            for (size_t i = colon + 1; i < ans.size() && isdigit((unsigned char)ans[i]); i++) num += ans[i];
            if (!num.empty()) return "enemy:" + num;
        }
    }
    if (ans.find("self") != string::npos) return "self";
    return "";
}

static void rt_schedule_ai(int gid, int idx) {
    int level = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_RT || !r->rt_action_started || idx < 0 || idx >= (int)r->ps.size() || !r->ps[idx].is_ai || !r->ps[idx].alive) return;
        if (r->rt_busy == idx) return;
        r->rt_busy = idx;
        level = r->ps[idx].ai_level;
    }
    thread([gid, idx, level]() {
        Sleep(level == 1 ? 600 : 850);
        string act;
        if (level == 1) {
            act = rt_ai_hard(gid, idx);
            if (act.empty()) {   // 云端失败/超时/非法：回退本地简单智能
                lock_guard<recursive_mutex> lk(g_gmx);
                GRoom* r = game_room_of(gid);
                if (r) act = rt_ai_easy(*r, idx);
            }
        } else {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (r) act = rt_ai_easy(*r, idx);
        }
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (r) {
            r->rt_busy = -1;
            if (r->phase == GP_RT && r->turn == idx && idx < (int)r->ps.size() && r->ps[idx].alive && !act.empty())
                rt_do_action(gid, idx, act);
        }
    }).detach();
}

// 所有存活真人是否都已手写签署生死状（AI 无需签名）
static bool rt_all_humans_signed(GRoom& r) {
    for (size_t i = 0; i < r.ps.size(); i++)
        if (!r.ps[i].is_ai && r.ps[i].alive && !r.ps[i].rt_signed) return false;
    return true;
}

// 签齐后正式开局：随机先手、广播、若先手是 AI 则调度
static void rt_begin_action(GRoom& r) {
    if (r.rt_action_started) return;
    r.rt_action_started = true;
    vector<int> alive;
    for (size_t i = 0; i < r.ps.size(); i++) if (r.ps[i].alive) alive.push_back((int)i);
    if (alive.empty()) return;
    r.turn = alive[rand() % alive.size()];
    r.turn_at = time(0);
    game_log(r, "★ 生死状已全部签署，对局正式开始！" + r.ps[r.turn].nick + " 先手 ★");
    rt_broadcast(r);
    if (r.ps[r.turn].is_ai) rt_schedule_ai(r.id, r.turn);
}

// 执行一次开枪动作（真人 [RT_ACT] 与 AI 线程都走这里）。
static void rt_do_action(int gid, int idx, const string& action) {
    lock_guard<recursive_mutex> lk(g_gmx);
    GRoom* r = game_room_of(gid);
    if (!r || r->type != GT_ROULETTE || r->phase != GP_RT) return;
    if (!r->rt_action_started) { if (idx >= 0 && idx < (int)r->ps.size() && !r->ps[idx].is_ai) send_msg(r->ps[idx].sock, "[RT_PRIV]生死状尚未全部签署，签完后才能行动"); return; }
    if (idx < 0 || idx >= (int)r->ps.size() || !r->ps[idx].alive || idx != r->turn) return;
    if (!r->ps[idx].is_ai && !r->ps[idx].rt_signed) {  // 先开局后签：未签真人禁止开枪
        send_msg(r->ps[idx].sock, "[RT_PRIV]请先在对局中手写签署生死状，再开枪");
        return;
    }
    if (action.empty()) return;
    int target = -1;
    if (action.rfind("enemy:", 0) == 0) {
        string t = action.substr(6);
        bool allnum = !t.empty();
        for (size_t i = 0; i < t.size(); i++) if (!isdigit((unsigned char)t[i])) allnum = false;
        if (allnum) { int v = atoi(t.c_str()); if (v >= 0 && v < (int)r->ps.size()) target = v; }
        if (target < 0) for (size_t i = 0; i < r->ps.size(); i++) if (r->ps[i].nick == t) { target = (int)i; break; }
        if (target < 0 || target == idx || !r->ps[target].alive) { game_log(*r, "目标无效，行动取消"); return; }
    } else if (action != "self") {
        return;
    }
    if (r->rt_pos >= (int)r->rt_shells.size()) rt_reload(*r);
    int shell = r->rt_shells[r->rt_pos++];
    if (shell) { if (r->rt_live > 0) r->rt_live--; } else { if (r->rt_blank > 0) r->rt_blank--; }  // 开枪消耗一发，实时递减剩余实/空计数
    rt_reveal_shift(*r);  // 膛位前移，私密揭示的槽位序号同步 -1
    r->round++;
    string me = r->ps[idx].nick;
    if (action == "self") {
        if (shell == 1) {
            int dmg = (r->rt_sawed == idx) ? 2 : 1;
            if (idx < (int)r->rt_hp.size()) r->rt_hp[idx] -= dmg;
            int hp = (idx < (int)r->rt_hp.size()) ? r->rt_hp[idx] : 0;
            game_log(*r, me + " 朝自己扣下扳机——砰！实弹！HP -" + to_string(dmg) + "（剩 " + to_string(hp) + "）");
            if (r->rt_hp[idx] <= 0) { r->ps[idx].alive = false; game_log(*r, me + " 倒下了，被淘汰！"); }
            r->rt_sawed = -1;
            rt_advance(*r, idx);
        } else {
            game_log(*r, me + " 朝自己开枪——咔哒……空包弹，安然无恙，继续行动");
            rt_broadcast(*r);
            if (r->ps[idx].is_ai) rt_schedule_ai(gid, idx);
        }
    } else {
        string tn = r->ps[target].nick;
        if (shell == 1) {
            int dmg = (r->rt_sawed == idx) ? 2 : 1;
            if (target < (int)r->rt_hp.size()) r->rt_hp[target] -= dmg;
            int hp = (target < (int)r->rt_hp.size()) ? r->rt_hp[target] : 0;
            game_log(*r, me + " 朝 " + tn + " 开枪——砰！实弹！" + tn + " HP -" + to_string(dmg) + "（剩 " + to_string(hp) + "）");
            if (r->rt_hp[target] <= 0) { r->ps[target].alive = false; game_log(*r, tn + " 倒下了，被淘汰！"); }
            r->rt_sawed = -1;
            rt_advance(*r, idx);
        } else {
            game_log(*r, me + " 朝 " + tn + " 开枪——咔哒……空包弹，" + tn + " 躲过一劫");
            rt_advance(*r, idx);
        }
    }
    if (r->phase == GP_RT && r->rt_pos >= (int)r->rt_shells.size()) rt_reload(*r);
    rt_broadcast(*r);
}

// 发放道具：库存硬上限 8，超出不再添加（装填回合随机发放，种类可重复，id 1~9）
static void rt_give_item(GRoom& r, int idx, int id) {
    if (idx < 0 || idx >= (int)r.ps.size() || r.ps[idx].is_ai) return;
    if (id < 1 || id > 9) return;
    if ((int)r.ps[idx].rt_items.size() >= 8) return;
    r.ps[idx].rt_items.push_back(id);
}

// 私密下发某真人的道具库存（自己的详细库存；对手摘要由 RT_STATE 群播）
static void rt_send_items(int gid, int idx) {
    GRoom* r = game_room_of(gid);
    if (!r || idx < 0 || idx >= (int)r->ps.size() || r->ps[idx].is_ai) return;
    string out = LC_TAG_RT_ITEMS + to_string(gid) + "|" + to_string(idx) + "|";
    for (size_t i = 0; i < r->ps[idx].rt_items.size(); i++) { if (i) out += ","; out += to_string(r->ps[idx].rt_items[i]); }
    send_msg(r->ps[idx].sock, out);
}

// 使用道具（仅自己回合、库存足够）。道具不消耗回合，可连续使用直到开枪。
static void rt_do_item(int gid, int idx, int id) {
    lock_guard<recursive_mutex> lk(g_gmx);
    GRoom* r = game_room_of(gid);
    if (!r || r->type != GT_ROULETTE || r->phase != GP_RT) return;
    if (!r->rt_action_started) { if (idx >= 0 && idx < (int)r->ps.size() && !r->ps[idx].is_ai) send_msg(r->ps[idx].sock, "[RT_PRIV]生死状尚未全部签署，签完后才能使用道具"); return; }
    if (idx < 0 || idx >= (int)r->ps.size() || !r->ps[idx].alive || idx != r->turn) {
        if (idx >= 0 && idx < (int)r->ps.size() && !r->ps[idx].is_ai)
            send_msg(r->ps[idx].sock, "[RT_PRIV]还没轮到你行动，暂时不能使用道具");
        return;
    }
    if (!r->ps[idx].is_ai && !r->ps[idx].rt_signed) {  // 未签真人禁止使用道具
        send_msg(r->ps[idx].sock, "[RT_PRIV]请先签署生死状，再使用道具");
        return;
    }
    if (id < 1 || id > 9) return;
    vector<int>& inv = r->ps[idx].rt_items;
    size_t pos = inv.size();
    for (size_t i = 0; i < inv.size(); i++) if (inv[i] == id) { pos = i; break; }
    if (pos == inv.size()) { send_msg(r->ps[idx].sock, "[RT_PRIV]这件道具已经用完了"); return; }
    string me = r->ps[idx].nick;
    if (r->rt_pos >= (int)r->rt_shells.size()) rt_reload(*r);
    int shell = r->rt_shells[r->rt_pos];
    if (id == 1) {
        inv.erase(inv.begin() + pos);
        if (idx < (int)r->rt_reveal.size()) {
            bool found = false;
            for (auto& pr : r->rt_reveal[idx]) if (pr.first == 1) { pr.second = shell ? 1 : 0; found = true; break; }
            if (!found) r->rt_reveal[idx].push_back({ 1, shell ? 1 : 0 });
        }
        send_msg(r->ps[idx].sock, string("[RT_PRIV]放大镜：下一发是") + (shell ? "实弹（危险！）" : "空包弹（安全）"));
        game_log(*r, me + " 使用了放大镜查看当前枪膛（结果仅本人可见）");
    } else if (id == 2) {
        inv.erase(inv.begin() + pos);
        r->rt_shells.erase(r->rt_shells.begin() + r->rt_pos);
        r->rt_live = 0; r->rt_blank = 0;
        for (int i = r->rt_pos; i < (int)r->rt_shells.size(); i++) { if (r->rt_shells[i]) r->rt_live++; else r->rt_blank++; }
        rt_reveal_shift(*r);  // 啤酒退掉当前膛位，后续揭示槽位前移
        game_log(*r, me + " 喝啤酒退出一发子弹（" + string(shell ? "实弹" : "空包") + "）");
        send_msg(r->ps[idx].sock, string("[RT_PRIV]啤酒退出的是") + (shell ? "实弹" : "空包弹"));
    } else if (id == 3) {
        if (idx < (int)r->rt_hp.size() && r->rt_hp[idx] >= 4) { send_msg(r->ps[idx].sock, "[RT_PRIV]血量已满，香烟留着吧"); return; }
        inv.erase(inv.begin() + pos);
        if (idx < (int)r->rt_hp.size()) r->rt_hp[idx]++;
        game_log(*r, me + " 抽了根烟，回复 1 点血（剩 " + to_string(r->rt_hp[idx]) + "）");
    } else if (id == 4) {
        int tgt = rt_next_alive(*r, idx);
        if (tgt < 0) return;
        inv.erase(inv.begin() + pos);
        r->rt_cuffed = tgt;
        game_log(*r, me + " 给 " + r->ps[tgt].nick + " 戴上手铐，其下回合将被跳过");
    } else if (id == 5) {
        inv.erase(inv.begin() + pos);
        r->rt_sawed = idx;
        game_log(*r, me + " 锯短了枪管，下一发实弹造成双倍伤害");
    } else if (id == 6) {  // 肾上腺素：随机偷取对手一件道具并立即使用（原版机制）
        int tgt = rt_next_alive(*r, idx);
        if (tgt < 0) return;
        vector<int>& tinv = r->ps[tgt].rt_items;
        vector<int> cand;
        for (size_t k = 0; k < tinv.size(); k++) { if (tinv[k] != 6) cand.push_back((int)k); }  // 肾上腺素本身不可被偷
        if (cand.empty()) { send_msg(r->ps[idx].sock, "[RT_PRIV]对手身上没有可偷的道具（肾上腺素不可被偷），未消耗"); return; }
        int stealPos = cand[rand() % cand.size()];
        int stolen = tinv[stealPos];
        inv.erase(inv.begin() + pos);
        tinv.erase(tinv.begin() + stealPos);
        inv.push_back(stolen);  // 临时放入自己库存，递归调用立即使用
        game_log(*r, me + " 用肾上腺素偷取了 " + r->ps[tgt].nick + " 的一件道具");
        rt_send_items(gid, tgt);
        rt_do_item(gid, idx, stolen);
        rt_send_items(gid, idx);  // 递归若提前返回（如香烟满血），外层兜底刷新自己库存
        return;  // 递归内部已广播，外层不再重复收尾
    } else if (id == 7) {  // 逆转器：翻转当前膛位实弹/空包
        inv.erase(inv.begin() + pos);
        r->rt_shells[r->rt_pos] = 1 - r->rt_shells[r->rt_pos];
        r->rt_live = 0; r->rt_blank = 0;
        for (int i = r->rt_pos; i < (int)r->rt_shells.size(); i++) { if (r->rt_shells[i]) r->rt_live++; else r->rt_blank++; }
        rt_reveal_flip_current(*r);  // 当前膛位实空翻转，同步更新第 1 槽揭示
        send_msg(r->ps[idx].sock, string("[RT_PRIV]逆转器：当前膛位已翻转为") + (r->rt_shells[r->rt_pos] ? "实弹（危险！）" : "空包弹（安全）"));
        game_log(*r, me + " 使用逆转器翻转了当前膛位（结果仅本人可见）");
    } else if (id == 8) {  // 过期药品：40% 回复 2 点，60% 损失 1 点（可能致命）
        inv.erase(inv.begin() + pos);
        if (idx < (int)r->rt_hp.size()) {
            if (rand() % 100 < 40) {
                r->rt_hp[idx] = min(4, r->rt_hp[idx] + 2);
                send_msg(r->ps[idx].sock, "[RT_PRIV]过期药品：药效意外地好，回复 2 点生命");
                game_log(*r, me + " 使用过期药品，回复 2 点血（剩 " + to_string(r->rt_hp[idx]) + "）");
            } else {
                r->rt_hp[idx] = max(0, r->rt_hp[idx] - 1);
                send_msg(r->ps[idx].sock, "[RT_PRIV]过期药品：药物失效反受其害，损失 1 点生命");
                game_log(*r, me + " 使用过期药品，损失 1 点血（剩 " + to_string(r->rt_hp[idx]) + "）");
                if (r->rt_hp[idx] <= 0) { r->ps[idx].alive = false; game_log(*r, me + " 倒下了，被淘汰！"); rt_advance(*r, idx); }
            }
        }
    } else if (id == 9) {  // 一次性手机：随机揭示当前膛位之后某一发子弹，并在枪上标出位置
        int from = r->rt_pos + 1;
        if (from >= (int)r->rt_shells.size()) { send_msg(r->ps[idx].sock, "[RT_PRIV]手机里没有后续子弹可查，未消耗"); return; }
        inv.erase(inv.begin() + pos);
        int p = from + rand() % ((int)r->rt_shells.size() - from);
        int slot = p - r->rt_pos + 1;   // 客户端槽位序号：1=下一发（当前膛位），手机从第 2 发起
        int typ = r->rt_shells[p] ? 1 : 0;
        if (idx < (int)r->rt_reveal.size()) {
            bool found = false;
            for (auto& pr : r->rt_reveal[idx]) if (pr.first == slot) { pr.second = typ; found = true; break; }
            if (!found) r->rt_reveal[idx].push_back({ slot, typ });
        }
        send_msg(r->ps[idx].sock, string("[RT_PRIV]一次性手机：枪膛第 ") + to_string(slot) + " 发（从下一发算起）是" + (typ ? "实弹（危险！）" : "空包弹（安全）") + "，已在枪上标出位置");
        game_log(*r, me + " 使用一次性手机查到枪膛第 " + to_string(slot) + " 发（结果仅本人可见）");
    }
    if (r->rt_pos >= (int)r->rt_shells.size()) rt_reload(*r);  // 啤酒退掉最后一发后弹仓为空，立即装填
    rt_broadcast(*r);
    rt_send_items(gid, idx);
}

static void rt_start(int gid) {
    lock_guard<recursive_mutex> lk(g_gmx);
    GRoom* r = game_room_of(gid);
    if (!r || r->type != GT_ROULETTE) return;
    int humans = 0;
    for (size_t i = 0; i < r->ps.size(); i++) if (!r->ps[i].is_ai) humans++;
    if (r->ps.size() != 2) { send_msg(r->ps[0].sock, "[GAME_ERR]恶魔轮盘赌为两人对决，需要恰好 2 名玩家（可加 1 个人机）"); return; }
    if (humans < 1) { send_msg(r->ps[0].sock, "[GAME_ERR]至少要有 1 名真人玩家"); return; }
    // 先开局后签：不再强制开局前签名；未签真人在对局内由 rt_do_action/rt_do_item 拦截
    r->started = true; r->phase = GP_RT; r->round = 0; r->turn = -1; r->turn_at = time(0);
    r->rt_action_started = false;   // 待签阶段：签齐前不设先手、不调度 AI
    r->rt_hp.assign(r->ps.size(), 4);
    r->rt_busy = -1; r->rt_cuffed = -1; r->rt_sawed = -1;
    r->rt_reveal.assign(r->ps.size(), {});
    for (size_t i = 0; i < r->ps.size(); i++) { r->ps[i].rt_items.clear(); r->ps[i].rt_signed = false; }  // 清空道具与签名，首次 rt_reload 按装填回合补给
    r->rt_sign_data.clear();  // 清空上一局手写生死状笔迹
    rt_reload(*r);  // 开局首次装填：内部给所有存活真人各发 2 件（第一回合）
    game_log(*r, "★ 恶魔轮盘赌开始！每人 4 点血；每次实弹打完重新装填（一回合）时，双方各随机获得 2 件道具（库存上限 8）；请所有真人玩家手写签署生死状，全部签署后正式开始行动 ★");
    rt_broadcast(*r);
    for (size_t i = 0; i < r->ps.size(); i++) if (!r->ps[i].is_ai) rt_send_items(r->id, (int)i);
    // 待签阶段不设先手、不调度 AI；全部真人签齐后由 [RT_SIGN] 调 rt_begin_action
}

// 每秒兜底：AI 调度丢失重发；真人 30s 不动由简单 AI 代打，避免卡死。
static void rt_tick(int gid) {
    int turn = -1, busy = -1, isai = 0; long long idle = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->type != GT_ROULETTE || r->phase != GP_RT) return;
        turn = r->turn; busy = r->rt_busy;
        idle = (long long)time(0) - (long long)r->turn_at;
        if (turn >= 0 && turn < (int)r->ps.size()) isai = r->ps[turn].is_ai ? 1 : 0;
    }
    if (turn < 0) return;
    if (isai && busy == -1 && idle >= 2) rt_schedule_ai(gid, turn);
    else if (!isai && idle >= 30) {
        bool unsigned_human = false;
        { lock_guard<recursive_mutex> lk(g_gmx); GRoom* r = game_room_of(gid); if (r && turn >= 0 && turn < (int)r->ps.size() && !r->ps[turn].is_ai && !r->ps[turn].rt_signed) unsigned_human = true; }
        if (unsigned_human) return;  // 等待真人手写签署生死状，不被简单 AI 代打
        string act;
        { lock_guard<recursive_mutex> lk(g_gmx); GRoom* r = game_room_of(gid); if (r) act = rt_ai_easy(*r, turn); }
        if (!act.empty()) rt_do_action(gid, turn, act);
    }
}

// 进行中有人退出：同步血量、必要时结束或推进。
static void rt_after_leave(GRoom& r) {
    if (r.phase != GP_RT) return;
    if (rt_alive_count(r) <= 1) {
        r.phase = GP_OVER;
        game_log(r, "有玩家退出，恶魔轮盘赌结束");
        rt_broadcast(r);
        return;
    }
    if (r.turn >= (int)r.ps.size() || !r.ps[r.turn].alive) {
        int nx = rt_next_alive(r, r.turn);
        if (nx >= 0) { r.turn = nx; r.turn_at = time(0); }
    }
    rt_broadcast(r);
    if (r.turn >= 0 && r.turn < (int)r.ps.size() && r.ps[r.turn].is_ai) rt_schedule_ai(r.id, r.turn);
}

static void game_leave(GRoom& r, int idx) {
    string nick = r.ps[idx].nick;
    r.ps.erase(r.ps.begin() + idx);
    if (r.owner == nick && !r.ps.empty()) r.owner = r.ps[0].nick;
    if (r.under == idx) r.under = 0; else if (r.under > idx) r.under--;
    if (r.turn > idx) r.turn--;
    if (r.type == GT_ROULETTE && idx < (int)r.rt_hp.size()) r.rt_hp.erase(r.rt_hp.begin() + idx);
    if (r.type == GT_ROULETTE) { if (r.rt_cuffed == idx) r.rt_cuffed = -1; if (r.rt_sawed == idx) r.rt_sawed = -1; }
    game_log(r, nick + " 离开了房间");
    if (r.type == GT_ROULETTE) rt_after_leave(r);
}

// 一局结束后房主点「再来一局」：房间复位到等待态，玩家列表保留，随后走对应玩法的 start。
// 三个 start 开头都有 r->started 检查，所以这里必须把 started 清回 false。
static void game_reset_round(GRoom& r) {
    r.started = false;
    r.phase = GP_WAIT;
    r.round = 0;
    r.turn = 0;
    r.under = -1;
    r.turn_at = time(0);
    r.word_a.clear(); r.word_b.clear();
    r.roles.clear();
    r.night_act.clear();
    r.night_pending.clear();
    r.seer_seen.clear();
    r.wolf_kill = -1; r.wolf_saved = 0; r.witch_poison = -1;
    r.heal_left = 0; r.poison_left = 0;
    r.idiot_revealed = 0;
    r.shot_queue.clear(); r.shot_done.clear(); r.shot_context = 0; r.shot_deadline = 0;
    r.m_title.clear(); r.m_story.clear();
    r.m_rname.clear(); r.m_rdesc.clear(); r.m_clues.clear();
    r.m_criminal = -1; r.clue_stage = 0; r.wstage = 0;
    rt_reset(r);
    if (r.type == GT_ROULETTE) {
        r.rt_cuffed = -1; r.rt_sawed = -1;
        for (size_t i = 0; i < r.ps.size(); i++) { r.ps[i].rt_signed = false; r.ps[i].rt_items.clear(); }
    }
    for (size_t i = 0; i < r.ps.size(); i++) {
        r.ps[i].alive = true;
        r.ps[i].voted = false;
        r.ps[i].votes = 0;
        r.ps[i].word.clear();
        r.ps[i].say.clear();
    }
}

// 超时兜底：一个人 AFK 不该把整局卡死。发言 90s、投票 60s 没进展就自动往前走。
static void game_tick() {
    vector<int> ids;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        for (auto& kv : g_grooms) ids.push_back(kv.first);
    }
    for (size_t i = 0; i < ids.size(); i++) {
        int gid = ids[i];
        int act = 0;
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (!r || !r->started || r->phase == GP_OVER) continue;
            long long idle = (long long)time(0) - (long long)r->turn_at;
            if (r->phase == GP_SPEAK && idle >= 90) act = 1;
            else if (r->phase == GP_VOTE && idle >= 60) act = 2;
            else if (r->phase == GP_NIGHT && idle >= 45) act = 3;
            if (!r->shot_queue.empty() && idle >= 30) act = 4;  // 开枪等待优先兜底，覆盖上面的阶段超时
            if (r->type == GT_ROULETTE && r->phase == GP_RT) act = 5;  // 恶魔轮盘赌 AI/真人超时兜底
        }
        if (act == 5) { rt_tick(gid); continue; }
        if (act == 1) {
            {
                lock_guard<recursive_mutex> lk(g_gmx);
                GRoom* r = game_room_of(gid);
                if (!r || r->phase != GP_SPEAK) continue;
                while (r->turn < (int)r->ps.size() && !r->ps[r->turn].alive) r->turn++;
                if (r->turn < (int)r->ps.size()) {
                    r->ps[r->turn].say = "（超时未发言）";
                    game_log(*r, r->ps[r->turn].nick + " 超时未发言，跳过");
                    r->turn++;
                    r->turn_at = time(0);
                }
            }
            uc_next(gid);
        } else if (act == 2) {
            int type = 0;
            {
                lock_guard<recursive_mutex> lk(g_gmx);
                GRoom* r = game_room_of(gid);
                if (!r || r->phase != GP_VOTE) continue;
                type = r->type;
                for (size_t k = 0; k < r->ps.size(); k++) if (r->ps[k].alive && !r->ps[k].voted) r->ps[k].voted = true;
                game_log(*r, "投票超时，没投的按弃票算");
            }
            if (type == GT_WOLF) wolf_settle(gid);
            else if (type == GT_MURDER) murder_settle(gid);
            else uc_settle(gid);
        } else if (act == 3) {
            wolf_tick_force(gid);
        } else if (act == 4) {
            wolf_shot_timeout(gid);
        }
    }
}

// v9.0.1: 游戏超时兜底必须由独立线程周期驱动。原来 game_tick 只在收到 [GAME_] 消息时
// （game_handle 入口）调用，玩家中途不操作、只发 [PING] 或不发消息时，发言/投票/夜晚/开枪
// 的超时永远不触发，状态机卡死。这里每秒驱动一次，game_tick 内部自带 g_gmx 锁，可与连接线程并发。
static void game_tick_thread_func() {
    while (server_running) {
        Sleep(1000);
        if (server_running) game_tick();
    }
}

static void game_handle(SOCKET s, const string& nick, const string& msg) {
    game_tick();
    int gid = -1;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        for (auto& kv : g_grooms) {
            for (auto& p : kv.second.ps) if (!p.is_ai && p.nick == nick) { gid = kv.first; break; }
            if (gid >= 0) break;
        }
    }

    if (msg.find(LC_TAG_GAME_HALL) == 0) {
        lock_guard<recursive_mutex> lk(g_gmx);
        string out = LC_TAG_GAME_HALL;
        bool first = true;
        for (auto& kv : g_grooms) {
            GRoom& r = kv.second;
            if (!first) out += "\n";
            first = false;
            out += to_string(r.id) + "|" + to_string(r.type) + "|" + r.owner + "|"
                 + to_string((int)r.ps.size()) + "|" + to_string(r.max_players) + "|" + (r.started ? "1" : "0");
        }
        send_msg(s, out);
        return;
    }

    if (msg.find(LC_TAG_GAME_NEW) == 0) {
        string rest = msg.substr(10);
        size_t bar = rest.find('|');
        int type = atoi(rest.c_str());
        int cap = (bar == string::npos) ? 8 : atoi(rest.substr(bar + 1).c_str());
        if (type == GT_ROULETTE) { cap = 2; }   // v9.0.3 先只做两人对决（1真人+1人机 或 2真人）
        else { if (cap < 3) cap = 3; if (cap > 12) cap = 12; }
        if (type != GT_WOLF && type != GT_MURDER && type != GT_UC && type != GT_ROULETTE) { send_msg(s, "[GAME_ERR]未知玩法"); return; }
        // 角色表按人数生成，所以各玩法有人数上限
        if (type == GT_WOLF && cap > 10) cap = 10;
        if (type == GT_MURDER && cap > 8) cap = 8;
        if (gid >= 0) { send_msg(s, "[GAME_ERR]你已经在房间里了"); return; }
        lock_guard<recursive_mutex> lk(g_gmx);
        string me = game_clean(nick, 40);
        GRoom r;
        r.id = g_gnext++;
        r.type = type; r.owner = me; r.max_players = cap;
        r.phase = GP_WAIT; r.round = 0; r.turn = 0; r.started = false; r.under = -1;
        r.turn_at = time(0);
        r.rt_pos = 0; r.rt_live = 0; r.rt_blank = 0; r.rt_busy = -1; r.rt_cuffed = -1; r.rt_sawed = -1;
        GPlayer p; p.nick = me; p.sock = s; p.is_ai = false; p.alive = true; p.voted = false; p.votes = 0; p.ai_level = 0; p.rt_signed = false;
        r.ps.push_back(p);
        g_grooms[r.id] = r;
        send_msg(s, LC_TAG_GAME_ENTER + to_string(r.id));
        game_log(g_grooms[r.id], "房间已创建，等待玩家……（房主 " + nick + "）");
        game_state(g_grooms[r.id]);
        return;
    }

    if (msg.find(LC_TAG_GAME_JOIN) == 0) {
        int want = atoi(msg.substr(11).c_str());
        if (gid >= 0) { send_msg(s, "[GAME_ERR]你已经在房间里了"); return; }
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(want);
        if (!r) { send_msg(s, "[GAME_ERR]房间不存在"); return; }
        if (r->started) { send_msg(s, "[GAME_ERR]这局已经开始了"); return; }
        if ((int)r->ps.size() >= r->max_players) { send_msg(s, "[GAME_ERR]房间满了"); return; }
        string me = game_clean(nick, 40);
        for (size_t k = 0; k < r->ps.size(); k++) if (r->ps[k].nick == me) { send_msg(s, "[GAME_ERR]你已经在这个房间里"); return; }
        GPlayer p; p.nick = me; p.sock = s; p.is_ai = false; p.alive = true; p.voted = false; p.votes = 0; p.ai_level = 0; p.rt_signed = false;
        r->ps.push_back(p);
        send_msg(s, LC_TAG_GAME_ENTER + to_string(r->id));
        game_log(*r, nick + " 加入了房间");
        game_state(*r);
        return;
    }

    if (msg.find(LC_TAG_GAME_QUIT) == 0) {
        string me = game_clean(nick, 40);
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            int qid = gid;
            // gid 是按原始昵称找的，昵称一旦被 clean 过就对不上，这里用清洗名再兜一次
            if (qid < 0) {
                for (auto& kv : g_grooms) {
                    for (size_t k = 0; k < kv.second.ps.size(); k++)
                        if (!kv.second.ps[k].is_ai && kv.second.ps[k].nick == me) { qid = kv.first; break; }
                    if (qid >= 0) break;
                }
            }
            GRoom* r = game_room_of(qid);
            if (r) {
                for (int i = 0; i < (int)r->ps.size(); i++) {
                    if (!r->ps[i].is_ai && r->ps[i].nick == me) { game_leave(*r, i); break; }
                }
                // 只剩 AI 的房间留在大厅没有任何人能开，直接收掉
                bool has_human = false;
                for (size_t k = 0; k < r->ps.size(); k++) if (!r->ps[k].is_ai) has_human = true;
                if (!has_human) g_grooms.erase(qid);
                else game_state(*r);
            }
        }
        send_msg(s, LC_TAG_GAME_EXIT);
        return;
    }

    if (msg.find(LC_TAG_GAME_ADD_AI) == 0) {
        if (gid < 0) { send_msg(s, "[GAME_ERR]先建个房间"); return; }
        string ai_arg = msg.substr(13);   // [GAME_ADD_AI] 后可选 easy/hard
        int ai_level = (ai_arg.find("hard") != string::npos) ? 1 : 0;
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r) return;
        if (r->owner != nick) { send_msg(s, "[GAME_ERR]只有房主能加 AI"); return; }
        if (r->started) { send_msg(s, "[GAME_ERR]已经开始了"); return; }
        if ((int)r->ps.size() >= r->max_players) { send_msg(s, "[GAME_ERR]房间满了"); return; }
        static const char* names[] = {"小豆", "阿布", "老K", "木木", "灯灯", "七七", "阿栈"};
        string nm = names[(int)r->ps.size() % 7];
        for (auto& q : r->ps) if (q.nick == nm) { nm += "2"; break; }
        GPlayer p; p.nick = nm; p.sock = INVALID_SOCKET; p.is_ai = true;
        p.alive = true; p.voted = false; p.votes = 0; p.ai_level = ai_level; p.rt_signed = false;
        r->ps.push_back(p);
        game_log(*r, string("AI 玩家「") + nm + "」加入了房间（" + (ai_level ? "困难" : "简单") + "）");
        game_state(*r);
        return;
    }

    if (msg.find(LC_TAG_GAME_START) == 0) {
        if (gid < 0) return;
        string start_cfg;
        size_t brk = msg.find(']');
        if (brk != string::npos && brk + 1 < msg.size()) start_cfg = g_trim(msg.substr(brk + 1));
        int type = 0;
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (!r) return;
            if (r->owner != nick) { send_msg(s, "[GAME_ERR]只有房主能开始"); return; }
            if (r->started && r->phase != GP_OVER) { send_msg(s, "[GAME_ERR]已经开始了"); return; }
            if (r->phase == GP_OVER) {
                game_reset_round(*r);
                game_log(*r, "—— 再来一局，房主重新开局 ——");
            }
            type = r->type;
        }
        if (type == GT_UC) uc_start(gid);
        else if (type == GT_WOLF) wolf_start(gid, start_cfg);
        else if (type == GT_MURDER) murder_start(gid);
        else if (type == GT_ROULETTE) rt_start(gid);
        else send_msg(s, "[GAME_ERR]未知玩法");
        return;
    }

    // 夜间行动：狼人刀人 / 预言家查验 / 女巫用药，点谁就是谁
    if (msg.find(LC_TAG_GAME_ACT) == 0) {
        string target = g_trim(msg.substr(10));
        if (gid < 0) return;
        int idx = -1, hit = -1;
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (!r || r->phase != GP_NIGHT) { send_msg(s, "[GAME_ERR]现在不是夜间行动阶段"); return; }
            for (int i = 0; i < (int)r->ps.size(); i++) {
                if (!r->ps[i].is_ai && r->ps[i].nick == nick) idx = i;
                if (r->ps[i].nick == target && r->ps[i].alive) hit = i;
            }
            if (idx < 0) return;
            if (r->night_act[idx] != -1) { send_msg(s, "[GAME_ERR]这一夜你已经行动过了"); return; }
            if (hit == idx || target == "-" || target == "不动") hit = idx;   // 点自己=本夜不动
            else if (hit < 0) { send_msg(s, "[GAME_ERR]找不到这个玩家"); return; }
        }
        wolf_submit(gid, idx, hit);
        return;
    }

    // 出局开枪（猎人/狼王）：target 为目标昵称，"-" 或自己=放弃
    if (msg.find(LC_TAG_GAME_SHOT) == 0) {
        string target = g_trim(msg.substr(11));
        if (gid < 0) return;
        int shooter = -1, hit = -1;
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (!r) return;
            for (int i = 0; i < (int)r->ps.size(); i++) {
                if (!r->ps[i].is_ai && r->ps[i].nick == nick) shooter = i;
                if (r->ps[i].nick == target && r->ps[i].alive) hit = i;
            }
            if (shooter < 0) return;
            bool inq = false;
            for (int q : r->shot_queue) if (q == shooter) inq = true;
            if (!inq) { send_msg(s, "[GAME_ERR]现在不是你开枪的时候"); return; }
            if (target == "-" || target == "不动" || target == nick) hit = -1;  // 放弃（含点自己；开枪者已出局，匹配不到 alive）
            else if (hit < 0) { send_msg(s, "[GAME_ERR]找不到这个玩家"); return; }
        }
        wolf_do_shoot(gid, shooter, hit);
        return;
    }

    // 邀请候选：列出服务器上还没进游戏房间的人
    if (msg.find(LC_TAG_GAME_WHO) == 0) {
        set<string> ingame;
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            for (auto& kv : g_grooms)
                for (auto& p : kv.second.ps) if (!p.is_ai) ingame.insert(p.nick);
        }
        vector<string> names;
        {
            lock_guard<mutex> lk(clients_mutex);
            for (size_t i = 0; i < clients.size(); i++) {
                auto it = users.find(clients[i]);
                if (it == users.end()) continue;
                string nm = it->second.nickname;
                if (nm.empty() || nm == nick || ingame.count(nm)) continue;
                bool dup = false;
                for (size_t k = 0; k < names.size(); k++) if (names[k] == nm) dup = true;
                if (!dup) names.push_back(nm);
            }
        }
        string out = LC_TAG_GAME_WHO;
        for (size_t i = 0; i < names.size(); i++) out += (i ? "|" : "") + names[i];
        send_msg(s, out);
        return;
    }

    if (msg.find(LC_TAG_GAME_SAY) == 0) {
        string text = game_clean(msg.substr(10), 200);
        if (gid < 0 || text.empty()) return;
        int idx = -1;
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (!r || r->phase != GP_SPEAK) { send_msg(s, "[GAME_ERR]现在不是发言阶段"); return; }
            for (int i = 0; i < (int)r->ps.size(); i++) if (!r->ps[i].is_ai && r->ps[i].nick == nick) { idx = i; break; }
            if (idx < 0) { send_msg(s, "[GAME_ERR]你不在这个房间里"); return; }
            if (!r->ps[idx].alive) { send_msg(s, "[GAME_ERR]你已经出局了，只能看不能说"); return; }
            if (idx != r->turn) {
                string cur = (r->turn < (int)r->ps.size()) ? r->ps[r->turn].nick : string("别人");
                send_msg(s, "[GAME_ERR]还没轮到你，现在轮到 " + cur);
                return;
            }
            r->ps[idx].say = text;
            game_log(*r, nick + "：" + text);
            r->turn++;
            r->turn_at = time(0);
        }
        uc_next(gid);
        return;
    }

    if (msg.find(LC_TAG_GAME_VOTE) == 0) {
        string target = g_trim(msg.substr(11));
        if (gid < 0 || target.empty()) return;
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (!r || r->phase != GP_VOTE) { send_msg(s, "[GAME_ERR]现在不是投票阶段"); return; }
            int idx = -1, hit = -1;
            for (int i = 0; i < (int)r->ps.size(); i++) {
                if (!r->ps[i].is_ai && r->ps[i].nick == nick) idx = i;
                if (r->ps[i].nick == target && r->ps[i].alive) hit = i;
            }
            if (idx < 0 || !r->ps[idx].alive) { send_msg(s, "[GAME_ERR]你已出局"); return; }
            if (r->roles[idx] == WR_IDIOT && r->idiot_revealed) { send_msg(s, "[GAME_ERR]白痴已翻牌，失去投票权"); return; }
            if (r->ps[idx].voted) { send_msg(s, "[GAME_ERR]你已经投过了"); return; }
            if (hit < 0 || hit == idx) { send_msg(s, "[GAME_ERR]不能投这个目标"); return; }
            r->ps[hit].votes++;
            r->ps[idx].voted = true;
            game_log(*r, nick + " 投给了 " + target);
            game_state(*r);
        }
        uc_check_votes(gid);
        return;
    }

    if (msg.find(LC_TAG_GAME_INVITE) == 0) {
        string who = g_trim(msg.substr(13));
        if (gid < 0) { send_msg(s, "[GAME_ERR]先建个房间再邀请"); return; }
        if (who.empty()) { send_msg(s, "[GAME_ERR]要邀请谁？先在输入框写昵称"); return; }
        if (who == nick) { send_msg(s, "[GAME_ERR]不用邀请自己"); return; }
        int type = 0;
        vector<SOCKET> room_tg;
        string room_msg;
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (!r) { send_msg(s, "[GAME_ERR]房间已经不在了"); return; }
            type = r->type;
            room_msg = "[GAME_LOG]已邀请 " + who;
            for (size_t i = 0; i < r->ps.size(); i++)
                if (!r->ps[i].is_ai && r->ps[i].sock != INVALID_SOCKET) room_tg.push_back(r->ps[i].sock);
        }
        SOCKET to = INVALID_SOCKET;
        {
            lock_guard<mutex> lk(clients_mutex);
            for (size_t i = 0; i < clients.size(); i++) {
                auto it = users.find(clients[i]);
                if (it != users.end() && it->second.nickname == who) { to = clients[i]; break; }
            }
        }
        if (to == INVALID_SOCKET) { send_msg(s, "[GAME_ERR]找不到「" + who + "」，昵称要和在线列表完全一致"); return; }
        send_msg(to, LC_TAG_GAME_INV + nick + "|" + to_string(gid) + "|" + to_string(type));
        for (size_t i = 0; i < room_tg.size(); i++) send_msg(room_tg[i], room_msg);
        return;
    }
    if (msg.find(LC_TAG_RT_ACT) == 0) {
        string act = g_trim(msg.substr(8));   // [RT_ACT] 前缀长 8：self 或 enemy:<座位>
        if (gid < 0 || act.empty()) return;
        int idx = -1;
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (!r || r->type != GT_ROULETTE) return;
            for (int i = 0; i < (int)r->ps.size(); i++)
                if (!r->ps[i].is_ai && r->ps[i].nick == nick) { idx = i; break; }
        }
        if (idx >= 0) rt_do_action(gid, idx, act);
        return;
    }
    if (msg.find(LC_TAG_RT_SIGN) == 0) {
        if (gid < 0) return;
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->type != GT_ROULETTE) return;
        int idx = -1;
        for (int i = 0; i < (int)r->ps.size(); i++)
            if (!r->ps[i].is_ai && r->ps[i].nick == nick) { idx = i; break; }
        if (idx < 0) return;
        if (r->phase != GP_RT) return;  // 必须开局后（对局中）才能签生死状，等待房/结束阶段不接受签名
        r->ps[idx].rt_signed = true;
        string sdata = msg.size() > 9 ? msg.substr(9) : "";   // LC_TAG_RT_SIGN 前缀长 9，其后附手写笔迹点序列
        if (!sdata.empty()) {
            bool found_sd = false;
            for (size_t k = 0; k < r->rt_sign_data.size(); k++)
                if (r->rt_sign_data[k].first == r->ps[idx].nick) { r->rt_sign_data[k].second = sdata; found_sd = true; break; }
            if (!found_sd) r->rt_sign_data.push_back({ r->ps[idx].nick, sdata });
            game_to_room(*r, LC_TAG_RT_SIGN_IMG + to_string(r->id) + "|" + r->ps[idx].nick + "|" + sdata);  // 转发笔迹给房间内对手查看
        }
        game_to_room(*r, LC_TAG_RT_SIGN_STATE + to_string(r->id) + "|" + r->ps[idx].nick + "|1");
        game_log(*r, r->ps[idx].nick + " 已手写签下生死状");
        if (!r->rt_action_started && rt_all_humans_signed(*r)) {
            rt_begin_action(*r);   // 所有真人签齐：正式开局（内部广播并调度 AI）
        } else {
            rt_broadcast(*r);       // 尚未签齐：刷新对手面板签名状态，回合仍为 -1
        }
        return;
    }
    if (msg.find(LC_TAG_RT_ITEM) == 0) {
        int id = atoi(g_trim(msg.substr(9)).c_str());   // [RT_ITEM] 前缀长 9
        if (gid < 0 || id < 1 || id > 9) return;
        int idx = -1;
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (!r || r->type != GT_ROULETTE) return;
            for (int i = 0; i < (int)r->ps.size(); i++)
                if (!r->ps[i].is_ai && r->ps[i].nick == nick) { idx = i; break; }
        }
        if (idx >= 0) rt_do_item(gid, idx, id);
        return;
    }
}

static void game_on_disconnect(SOCKET s) {
    lock_guard<recursive_mutex> lk(g_gmx);
    vector<int> dead;
    for (auto& kv : g_grooms) {
        GRoom& r = kv.second;
        for (int i = 0; i < (int)r.ps.size(); i++) {
            if (!r.ps[i].is_ai && r.ps[i].sock == s) {
                game_leave(r, i);
                if (r.ps.empty()) { dead.push_back(kv.first); break; }
                bool has_human = false;
                for (size_t k = 0; k < r.ps.size(); k++) if (!r.ps[k].is_ai) has_human = true;
                if (!has_human) dead.push_back(kv.first);
                else game_state(r);
                break;
            }
        }
    }
    for (int d : dead) g_grooms.erase(d);
}

// ============ 广播与房间 ============
void broadcast_room(const string& msg, const string& room, SOCKET except = INVALID_SOCKET) {
    vector<SOCKET> targets;
    { lock_guard<mutex> lock(clients_mutex); for (SOCKET c : clients) { auto it = users.find(c); if (it != users.end() && c != except && it->second.room == room) targets.push_back(c); } }
    for (SOCKET c : targets) send_msg(c, msg);
}

// v8.9.6: 按对端版本二选一广播。新客户端收到新报文，老客户端收到纯文本，
// 这样老版本连上来不会看到 [ACK]xxx 这种原始标签。
void broadcast_room_mixed(const string& room, const string& msg_new, const string& msg_old, SOCKET except = INVALID_SOCKET) {
    vector<SOCKET> targets;
    { lock_guard<mutex> lock(clients_mutex); for (SOCKET c : clients) { auto it = users.find(c); if (it != users.end() && c != except && it->second.room == room) targets.push_back(c); } }
    for (SOCKET c : targets) { const string& m = conn_is_new(c) ? msg_new : msg_old; if (!m.empty()) send_msg(c, m); }
}

// ==================== 一起看 Watch Party（P1，v9.0.3）====================
struct WatchSession {
    string room, host, file_id, name, media_hash;
    long long size = 0, duration = 0;
    bool playing = false;
    long long pos_ms = 0;
    float rate = 1.0f, volume = 1.0f;
    int seq = 0;
    time_t last_heartbeat = 0;
    set<string> members;
};
static map<string, WatchSession> g_watch_sessions;   // key = 聊天房间名
static mutex g_watch_mutex;

static string watch_clean(const string& s) {
    string o;
    for (char c : s) { if (c == '|' || c == '\n' || c == '\r') o += '_'; else o += c; }
    return o;
}
static vector<string> watch_split(const string& s, char d) {
    vector<string> o; size_t st = 0;
    while (true) { size_t p = s.find(d, st); if (p == string::npos) { o.push_back(s.substr(st)); break; } o.push_back(s.substr(st, p - st)); st = p + 1; }
    return o;
}
static string watch_room_of(SOCKET s) {
    lock_guard<mutex> lk(clients_mutex);
    auto it = users.find(s);
    return (it == users.end()) ? string("") : it->second.room;
}
// 只向房间内 ≥9.0.3 客户端广播，旧端收不到 [WATCH_] 原文（天然忽略，不崩）
static void watch_broadcast(const string& room, const string& msg, SOCKET except = INVALID_SOCKET) {
    vector<SOCKET> targets;
    {
        lock_guard<mutex> lock(clients_mutex);
        for (SOCKET c : clients) {
            if (c == except) continue;
            auto it = users.find(c);
            if (it != users.end() && it->second.room == room && conn_is_watch(c)) targets.push_back(c);
        }
    }
    for (SOCKET c : targets) send_msg(c, msg);
}
static void watch_end_session(const string& room, const string& host, const string& reason) {
    string out = LC_TAG_WATCH_END + room + "|" + host + (reason.empty() ? "" : ("|" + reason));
    watch_broadcast(room, out);
    add_log("[一起看] 房间 " + room + " 会话结束（房主 " + host + (reason.empty() ? "" : "，" + reason) + "）", RGB(200, 80, 80));
}
static void watch_handle(SOCKET s, const string& nick, const string& msg) {
    string room = watch_room_of(s);
    if (room.empty()) return;
    if (msg.find(LC_TAG_WATCH_START) == 0) {
        vector<string> f = watch_split(msg.substr(12), '|');   // [WATCH_START] 共 12 字符
        if (f.size() < 7) return;
        string host = watch_clean(f[1]);
        if (host != nick) { send_msg(s, "[WATCH_ERR]只有房主能发起一起看"); return; }
        string file_id = watch_clean(f[2]), name = watch_clean(f[3]);
        long long size = _atoi64(f[4].c_str());
        long long dur = _atoi64(f[5].c_str());
        string hash = watch_clean(f[6]);
        lock_guard<mutex> lk(g_watch_mutex);
        if (g_watch_sessions.count(room)) { send_msg(s, "[WATCH_ERR]本房间已有一起看进行中"); return; }
        WatchSession ws;
        ws.room = room; ws.host = nick; ws.file_id = file_id; ws.name = name; ws.media_hash = hash;
        ws.size = size; ws.duration = dur; ws.playing = false; ws.pos_ms = 0; ws.rate = 1.0f; ws.volume = 1.0f;
        ws.seq = 0; ws.last_heartbeat = time(0); ws.members.insert(nick);
        g_watch_sessions[room] = ws;
        string out = LC_TAG_WATCH_START + room + "|" + nick + "|" + file_id + "|" + name + "|"
                   + to_string(size) + "|" + to_string(dur) + "|" + hash;
        watch_broadcast(room, out, s);   // 房主本地已建会话，不回环
        add_log("[一起看] " + nick + " 在房间 " + room + " 发起《" + name + "》", RGB(0, 140, 0));
        return;
    }
    if (msg.find(LC_TAG_WATCH_JOIN) == 0) {
        lock_guard<mutex> lk(g_watch_mutex);
        auto it = g_watch_sessions.find(room);
        if (it == g_watch_sessions.end()) { send_msg(s, "[WATCH_ERR]一起看不存在或已结束"); return; }
        WatchSession& ws = it->second;
        ws.members.insert(nick);
        string state = LC_TAG_WATCH_STATE + room + "|" + ws.host + "|" + (ws.playing ? "1" : "0") + "|"
                     + to_string(ws.pos_ms) + "|" + to_string(ws.rate) + "|" + to_string(ws.volume) + "|"
                     + to_string(ws.seq) + "|" + to_string((long long)time(0));
        send_msg(s, state);   // 晚加入者先拿当前状态对齐
        watch_broadcast(room, LC_TAG_WATCH_JOIN + room + "|" + nick, s);
        return;
    }
    if (msg.find(LC_TAG_WATCH_STATE) == 0) {
        // 房主周期心跳：更新会话并广播（除房主回环）
        vector<string> f = watch_split(msg.substr(12), '|');
        if (f.size() < 8) return;
        lock_guard<mutex> lk(g_watch_mutex);
        auto it = g_watch_sessions.find(room);
        if (it == g_watch_sessions.end() || it->second.host != nick) return;
        WatchSession& ws = it->second;
        ws.playing = (f[2] == "1");
        ws.pos_ms = _atoi64(f[3].c_str());
        ws.rate = (float)atof(f[4].c_str());
        ws.volume = (float)atof(f[5].c_str());
        ws.seq = atoi(f[6].c_str());
        ws.last_heartbeat = time(0);
        watch_broadcast(room, msg, s);
        return;
    }
    if (msg.find(LC_TAG_WATCH_CTRL) == 0) {
        vector<string> f = watch_split(msg.substr(11), '|');   // [WATCH_CTRL] 共 11 字符
        if (f.size() < 8) return;
        lock_guard<mutex> lk(g_watch_mutex);
        auto it = g_watch_sessions.find(room);
        if (it == g_watch_sessions.end() || it->second.host != nick) return;
        WatchSession& ws = it->second;
        string action = f[3];
        long long pos = _atoi64(f[4].c_str());
        float rate = (float)atof(f[5].c_str());
        float vol = (float)atof(f[6].c_str());
        ws.seq = atoi(f[2].c_str());
        ws.last_heartbeat = time(0);
        if (action == "play") ws.playing = true;
        else if (action == "pause") ws.playing = false;
        else if (action == "seek") ws.pos_ms = pos;
        else if (action == "rate") ws.rate = rate;
        else if (action == "volume") ws.volume = vol;
        watch_broadcast(room, msg, s);
        return;
    }
    if (msg.find(LC_TAG_WATCH_LEAVE) == 0) {
        lock_guard<mutex> lk(g_watch_mutex);
        auto it = g_watch_sessions.find(room);
        if (it == g_watch_sessions.end()) return;
        if (it->second.host == nick) {
            string host = it->second.host;
            g_watch_sessions.erase(it);
            watch_end_session(room, host, "host_leave");
        } else {
            it->second.members.erase(nick);
            watch_broadcast(room, LC_TAG_WATCH_LEAVE + room + "|" + nick, s);
        }
        return;
    }
    if (msg.find(LC_TAG_WATCH_END) == 0) {
        lock_guard<mutex> lk(g_watch_mutex);
        auto it = g_watch_sessions.find(room);
        if (it == g_watch_sessions.end() || it->second.host != nick) return;
        string host = it->second.host;
        g_watch_sessions.erase(it);
        watch_end_session(room, host, "host_end");
        return;
    }
}

// 连接断开：房主掉线 → 结束会话；普通成员 → 移除
static void watch_on_disconnect(SOCKET s) {
    string nick, room;
    { lock_guard<mutex> lk(clients_mutex); auto it = users.find(s); if (it != users.end()) { nick = it->second.nickname; room = it->second.room; } }
    if (room.empty() || nick.empty()) return;
    lock_guard<mutex> lk(g_watch_mutex);
    auto it = g_watch_sessions.find(room);
    if (it == g_watch_sessions.end()) return;
    if (it->second.host == nick) {
        string host = it->second.host;
        g_watch_sessions.erase(it);
        watch_end_session(room, host, "host_offline");
    } else {
        it->second.members.erase(nick);
    }
}

// 房主心跳超时兜底（15s），防止房主异常退出没发 END
static void watch_cleanup_thread() {
    while (server_running) {
        Sleep(5000);
        vector<pair<string, string>> dead;
        {
            lock_guard<mutex> lk(g_watch_mutex);
            time_t now = time(0);
            for (auto& kv : g_watch_sessions)
                if (now - kv.second.last_heartbeat > 15) dead.push_back({kv.first, kv.second.host});
            for (auto& d : dead) g_watch_sessions.erase(d.first);
        }
        for (auto& d : dead) watch_end_session(d.first, d.second, "host_timeout");
    }
}

// ===== v9.0.2 P0-c: 下行分片发送器（服务器→单个客户端，流式 ifstream，块 256KB） =====
// resume_offset>0 表示断线续传：不重发 DL_START，直接从该偏移发 DL_CHUNK，最后 DL_END。
static bool send_dl_to_socket(SOCKET s, const string& path, const string& name, long long total, const string& file_id, long long resume_offset, const string& sender) {
    if (s == INVALID_SOCKET) return false;
    ifstream f(path.c_str(), ios::binary);
    if (!f.is_open()) { send_msg(s, LC_TAG_DL_NACK + file_id + "|source_missing"); return false; }
    if (resume_offset > 0) f.seekg((streamoff)resume_offset, ios::beg);
    else {
        string snd = sender; for (char& c : snd) if (c == '|' || c == '\n' || c == '\r') c = '_';
        if (snd.empty()) snd = "管理员";
        send_msg(s, LC_TAG_DL_START + file_id + "|" + name + "|" + to_string(total) + "|" + snd);
    }
    char buf[DL_CHUNK_SIZE];
    int idx = (int)(resume_offset / DL_CHUNK_SIZE);
    while (f) {
        f.read(buf, DL_CHUNK_SIZE);
        streamsize got = f.gcount();
        if (got <= 0) break;
        string chunk(buf, (size_t)got);
        send_msg(s, LC_TAG_DL_CHUNK + file_id + "|" + to_string(idx) + "|" + to_string((long long)got) + "\n" + chunk);
        idx++;
    }
    f.close();
    send_msg(s, LC_TAG_DL_END + file_id + "|" + to_string(total));
    return true;
}

// 房间文件分发：≥9.0.2 客户端走 [DL_*] 分片（每目标独立线程）；旧端 ≤2GB 回退单条 [FILE]，>2GB 提示升级。
// 调用方负责在后台线程调用（管理员线程 / UPLOAD_END 起线程），避免阻塞连接接收线程。
static void dispatch_room_file(const string& room, const string& name, long long total, const string& path, SOCKET except, const string& sender) {
    vector<SOCKET> dl_targets, legacy_targets;
    {
        lock_guard<mutex> lk(clients_mutex);
        for (SOCKET c : clients) {
            auto it = users.find(c);
            if (it == users.end() || c == except || it->second.room != room) continue;
            if (conn_is_dl(c)) dl_targets.push_back(c); else legacy_targets.push_back(c);
        }
    }
    // 旧客户端兼容回退：单条 [FILE] 帧（受协议 int 长度约 2GB 限制）
    if (!legacy_targets.empty()) {
        if (total <= 2LL * 1024 * 1024 * 1024) {
            ifstream f(path.c_str(), ios::binary);
            if (f) {
                string data((istreambuf_iterator<char>(f)), istreambuf_iterator<char>());
                f.close();
                string snd = sender; for (char& c : snd) if (c == '|' || c == '\n' || c == '\r') c = '_'; if (snd.empty()) snd = "管理员";
                string frame = LC_TAG_FILE + name + "|" + to_string(total) + "|" + snd + "\n" + data;
                for (SOCKET c : legacy_targets) send_msg(c, frame);
            }
        } else {
            for (SOCKET c : legacy_targets) send_msg(c, "[SYSTEM] 文件过大（>2GB），请升级客户端到 v9.0.2 后接收: " + name);
        }
    }
    // 新客户端：登记数据源（供 DL_QUERY 续传）+ 每目标独立发送线程
    for (SOCKET c : dl_targets) {
        string fid = "dl_" + name + "_" + to_string(total) + "_" + to_string((long long)time(0)) + "_" + to_string((long long)c) + "_" + to_string(rand() % 1000000);
        for (size_t i = 0; i < fid.size(); i++) { char& ch = fid[i]; if (ch == '|' || ch == '\n' || ch == '\r' || ch == '[' || ch == ']' || ch == '\\' || ch == '/') ch = '_'; }
        { lock_guard<mutex> lk(g_dl_mutex); DlFile df; df.file_id = fid; df.filename = name; df.path = path; df.room = room; df.total = total; df.last_active = time(0); g_dl_files[fid] = df; }
        thread([c, path, name, total, fid, sender]() { send_dl_to_socket(c, path, name, total, fid, 0, sender); }).detach();
    }
}

void broadcast_all(const string& msg) {
    vector<SOCKET> targets;
    { lock_guard<mutex> lock(clients_mutex); targets = clients; }
    for (SOCKET c : targets) send_msg(c, msg);
}

void broadcast_user_list() {
    string list = LC_TAG_USERS; string list2 = LC_TAG_USERS2;
    vector<SOCKET> snapshot;
    {
        lock_guard<mutex> lock(clients_mutex);
        for (SOCKET c : clients) {
            auto it = users.find(c); if (it == users.end()) continue;
            list += it->second.nickname + ",";
            list2 += it->second.nickname + "|" + it->second.ip + "|" + (it->second.muted ? "1" : "0") + ",";
        }
        snapshot = clients;
    }
    for (SOCKET c : snapshot) { send_msg(c, list); send_msg(c, list2); }
}

void broadcast_room_list() {
    string rl = LC_TAG_ROOMS;
    for (auto& r : rooms_map) { rl += r.first; if (r.second.is_private) rl += "[私密]"; rl += ","; }
    broadcast_all(rl);
}

void kick_user(const string& t) {
    string room; bool found = false; SOCKET victim = INVALID_SOCKET;
    {
        lock_guard<mutex> lock(clients_mutex);
        for (auto it = clients.begin(); it != clients.end(); ++it) {
            auto uit = users.find(*it);
            if (uit != users.end() && uit->second.nickname == t) { victim = *it; room = uit->second.room; users.erase(uit); clients.erase(it); found = true; break; }
        }
    }
    if (found) {
        send_msg(victim, "[系统] 你被踢出"); Sleep(100); closesocket(victim);
        broadcast_room("[系统] " + t + " 被踢出", room); add_log("踢出: " + t, RGB(200, 50, 50));
        PostMessageA(g_hwnd, WM_COMMAND, 1008, 0); broadcast_user_list();
    }
}

void mute_user(const string& t, bool mute) {
    bool found = false; SOCKET target = INVALID_SOCKET;
    {
        lock_guard<mutex> lock(clients_mutex);
        for (SOCKET c : clients) { auto it = users.find(c); if (it != users.end() && it->second.nickname == t) { it->second.muted = mute; target = c; found = true; break; } }
    }
    if (found) {
        send_msg(target, mute ? "[系统] 你被禁言" : "[系统] 解除禁言");
        add_log(mute ? "禁言: " : "解禁: " + t, mute ? RGB(200, 150, 0) : RGB(0, 150, 0));
        PostMessageA(g_hwnd, WM_COMMAND, 1008, 0); broadcast_user_list();
    }
}

void ban_ip(const string& ip, bool ban) {
    if (ip.empty()) return;
    lock_guard<mutex> lock(g_banned_mutex);
    if (ban) g_banned_ips.insert(ip); else g_banned_ips.erase(ip);
    add_log(ban ? "封禁 IP: " : "解封 IP: " + ip, ban ? RGB(200, 50, 50) : RGB(0, 150, 0));
}

void reminder_thread_func() { while (server_running) Sleep(5000); }
void upload_cleanup_thread() { while (server_running) { Sleep(60000); time_t now = time(0); lock_guard<mutex> lock(g_uploads_mutex); auto it = g_uploads.begin(); while (it != g_uploads.end()) { if (now - it->second.last_active > 600) { if (it->second.out) { it->second.out->close(); it->second.out.reset(); } it = g_uploads.erase(it); } else ++it; } } }

// v9.0.2 M3: 下行数据源会话 24h 后只清内存索引（文件仍保留在「收到的文件」），不删磁盘文件
void download_cleanup_thread() { while (server_running) { Sleep(60000); time_t now = time(0); lock_guard<mutex> lock(g_dl_mutex); auto it = g_dl_files.begin(); while (it != g_dl_files.end()) { if (now - it->second.last_active > 86400) it = g_dl_files.erase(it); else ++it; } } }

// ===== v9.0.1 服务器端媒体落盘：把客户端上传的 MP3/MP4/图片保存到 exe 目录「收到的文件」 =====
static string g_srv_exe_dir;
static string srv_exe_dir() {
    if (!g_srv_exe_dir.empty()) return g_srv_exe_dir;
    char path[MAX_PATH]; GetModuleFileNameA(NULL, path, MAX_PATH);
    string p = path; size_t pos = p.find_last_of("\\/");
    g_srv_exe_dir = (pos == string::npos) ? "." : p.substr(0, pos + 1);
    return g_srv_exe_dir;
}
// v9.0.2 M3: 清洗文件名并在「收到的文件」目录返回唯一完整路径（重名自动加 (1)），不写文件
static string srv_unique_media_path(const string& filename) {
    string dir = srv_exe_dir() + "收到的文件";
    CreateDirectoryA(dir.c_str(), NULL);
    string fn = filename;
    size_t slash = fn.find_last_of("\\/"); if (slash != string::npos) fn = fn.substr(slash + 1);
    for (size_t i = 0; i < fn.size(); i++) { char c = fn[i]; if (c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') fn[i] = '_'; }
    if (fn.empty()) fn = "media.bin";
    string full = dir + "\\" + fn;
    if (GetFileAttributesA(full.c_str()) != INVALID_FILE_ATTRIBUTES) {
        size_t dot = fn.find_last_of('.'); string base = (dot == string::npos) ? fn : fn.substr(0, dot);
        string ext = (dot == string::npos) ? "" : fn.substr(dot);
        for (int n = 1; n < 1000; n++) {
            string cand = dir + "\\" + base + "(" + to_string(n) + ")" + ext;
            if (GetFileAttributesA(cand.c_str()) == INVALID_FILE_ATTRIBUTES) { full = cand; break; }
        }
    }
    return full;
}
static string srv_save_media(const string& filename, const string& data) {
    if (filename.empty() || data.empty()) return "";
    string full = srv_unique_media_path(filename);
    ofstream ofs(full.c_str(), ios::binary | ios::trunc);
    if (!ofs.is_open()) return "";
    ofs.write(data.data(), (streamsize)data.size());
    ofs.close();
    return full;
}
// v9.0.2 M3: 流式拷贝服务器本机文件到「收到的文件」（64KB 缓冲，不一次性读入内存），返回存档路径；失败返回空
static string srv_copy_media(const string& src, const string& filename) {
    ifstream in(src.c_str(), ios::binary);
    if (!in.is_open()) return "";
    string full = srv_unique_media_path(filename);
    ofstream out(full.c_str(), ios::binary | ios::trunc);
    if (!out.is_open()) { in.close(); return ""; }
    char buf[65536];
    while (in) { in.read(buf, sizeof(buf)); streamsize g = in.gcount(); if (g > 0) out.write(buf, g); }
    out.close(); in.close();
    return full;
}
static string srv_media_kind(const string& fn) {
    string ext; size_t dot = fn.find_last_of('.'); if (dot != string::npos) ext = fn.substr(dot + 1);
    for (size_t i = 0; i < ext.size(); i++) if (ext[i] >= 'A' && ext[i] <= 'Z') ext[i] = (char)(ext[i] - 'A' + 'a');
    if (ext == "mp3" || ext == "wav" || ext == "m4a" || ext == "aac" || ext == "flac" || ext == "ogg" || ext == "wma") return "音频";
    if (ext == "mp4" || ext == "mkv" || ext == "avi" || ext == "mov" || ext == "wmv" || ext == "flv" || ext == "webm" || ext == "m4v") return "视频";
    if (ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "gif" || ext == "bmp" || ext == "webp") return "图片";
    return "文件";
}
static void add_log_media(const string& sender, const string& fn, long long size, const string& path, const string& room = "") {
    string kind = srv_media_kind(fn);
    char sz[32]; double mb = (double)size / 1048576.0;
    if (mb >= 1.0) snprintf(sz, sizeof(sz), "%.2f MB", mb);
    else snprintf(sz, sizeof(sz), "%lld KB", (long long)(size / 1024));
    string msg = "[" + kind + "] " + sender + " 上传了 " + fn + "（" + sz + "），已保存到「收到的文件」，双击打开";
    add_log(msg, RGB(45, 104, 235), 2, path, room);
    if (kind == "视频") srv_ensure_video_thumb(g_srv_logs.size() - 1);
}

// ===== v9.0.2 S2: 服务器端语音录制与发送（waveIn + [VOICE] 协议，与客户端互通）=====
static HWAVEIN g_srv_wavein = NULL;
static vector<WAVEHDR*> g_srv_voice_hdrs;
static vector<char> g_srv_voice_pcm;
static mutex g_srv_voice_cs;
static bool g_srv_voice_rec = false;
static bool g_srv_voice_closing = false;   // 主动 ReleaseCapture 提交，抑制 WM_CAPTURECHANGED 误取消
static DWORD g_srv_voice_start = 0;
static int g_srv_voice_rate = 8000;
static WNDPROC g_srv_mic_oldproc = NULL;
#define SRV_VOICE_TIMER 3021
#define SRV_VOICE_PREWARM 3022
#define SRV_VOICE_CHUNK 8000

static void srv_voice_on_wim_data(WPARAM wp, LPARAM lp) {
    WAVEHDR* wh = (WAVEHDR*)lp;
    if (!wh) return;
    if (wh->dwBytesRecorded > 0) {
        lock_guard<mutex> lk(g_srv_voice_cs);
        g_srv_voice_pcm.insert(g_srv_voice_pcm.end(), wh->lpData, wh->lpData + wh->dwBytesRecorded);
    }
    if (g_srv_voice_rec && g_srv_wavein) waveInAddBuffer(g_srv_wavein, wh, sizeof(WAVEHDR));
}
static string srv_wav_build(const vector<char>& pcm) {
    string out; char hdr[44];
    int data_len = (int)pcm.size(), byte_rate = g_srv_voice_rate * 2, riff = 36 + data_len;
    memcpy(hdr, "RIFF", 4); memcpy(hdr + 4, &riff, 4); memcpy(hdr + 8, "WAVEfmt ", 8);
    int sz = 16; memcpy(hdr + 16, &sz, 4);
    short fmt = 1; memcpy(hdr + 20, &fmt, 2); short chs = 1; memcpy(hdr + 22, &chs, 2);
    int rate = g_srv_voice_rate; memcpy(hdr + 24, &rate, 4); memcpy(hdr + 28, &byte_rate, 4);
    short ba = 2; memcpy(hdr + 32, &ba, 2); short bs = 16; memcpy(hdr + 34, &bs, 2);
    memcpy(hdr + 36, "data", 4); memcpy(hdr + 40, &data_len, 4);
    out.assign(hdr, 44);
    if (data_len > 0) out.append(&pcm[0], data_len);
    return out;
}
static string srv_voice_fmt(int sec) {
    if (sec < 0) sec = 0;
    int m = sec / 60, s = sec % 60;
    string r = to_string(m) + ":";
    if (s < 10) r += "0";
    r += to_string(s);
    return r;
}
static string srv_current_room() {
    string room = g_srv_chat_room;
    int ridx = SendMessageA(g_rooms, LB_GETCURSEL, 0, 0);
    if (ridx >= 0) {
        char rb[256]; SendMessageA(g_rooms, LB_GETTEXT, ridx, (LPARAM)rb);
        string rn(rb);
        while (!rn.empty() && rn[0] == ' ') rn = rn.substr(1);
        if (rn.length() > 2 && (unsigned char)rn[0] == 0xA1 && (unsigned char)rn[1] == 0xF4) rn = rn.substr(2);
        size_t rp = rn.find("  ("); if (rp != string::npos) rn = rn.substr(0, rp);
        while (!rn.empty() && rn.back() == ' ') rn.pop_back();
        if (!rn.empty()) room = rn;
    }
    return room;
}
// 启动后预热：提前打开麦克风设备并保持句柄，按下录音时跳过 waveInOpen，消除启动延迟
static void srv_voice_prewarm() {
    if (g_srv_wavein) return;
    WAVEFORMATEX wf; ZeroMemory(&wf, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM; wf.nChannels = 1; wf.nSamplesPerSec = g_srv_voice_rate; wf.wBitsPerSample = 16;
    wf.nBlockAlign = 2; wf.nAvgBytesPerSec = g_srv_voice_rate * 2; wf.cbSize = 0;
    MMRESULT r = waveInOpen(&g_srv_wavein, WAVE_MAPPER, &wf, (DWORD_PTR)g_hwnd, 0, CALLBACK_WINDOW);
    if (r != MMSYSERR_NOERROR) g_srv_wavein = NULL;   // 预热失败静默，真正按下时再弹提示
}
static void srv_voice_start() {
    if (g_srv_voice_rec) return;
    // 按下瞬间先给视觉反馈，避免 waveInOpen/准备缓冲阻塞造成“按了没反应”的延迟感
    if (g_mic_btn) { SetWindowTextA(g_mic_btn, "● 0s"); InvalidateRect(g_mic_btn, NULL, TRUE); UpdateWindow(g_mic_btn); }
    if (!g_srv_wavein) {
        WAVEFORMATEX wf; ZeroMemory(&wf, sizeof(wf));
        wf.wFormatTag = WAVE_FORMAT_PCM; wf.nChannels = 1; wf.nSamplesPerSec = g_srv_voice_rate; wf.wBitsPerSample = 16;
        wf.nBlockAlign = 2; wf.nAvgBytesPerSec = g_srv_voice_rate * 2; wf.cbSize = 0;
        MMRESULT r = waveInOpen(&g_srv_wavein, WAVE_MAPPER, &wf, (DWORD_PTR)g_hwnd, 0, CALLBACK_WINDOW);
        if (r != MMSYSERR_NOERROR) {
            g_srv_wavein = NULL;
            if (g_mic_btn) SetWindowTextA(g_mic_btn, "语音");
            MessageBoxA(g_hwnd, "没有找到可用的麦克风，无法录制语音。", "语音消息", MB_OK | MB_ICONWARNING);
            return;
        }
    }
    { lock_guard<mutex> lk(g_srv_voice_cs); g_srv_voice_pcm.clear(); }
    for (int i = 0; i < 4; i++) {
        WAVEHDR* wh = new WAVEHDR(); ZeroMemory(wh, sizeof(WAVEHDR));
        wh->lpData = new char[SRV_VOICE_CHUNK]; wh->dwBufferLength = SRV_VOICE_CHUNK;
        waveInPrepareHeader(g_srv_wavein, wh, sizeof(WAVEHDR));
        waveInAddBuffer(g_srv_wavein, wh, sizeof(WAVEHDR));
        g_srv_voice_hdrs.push_back(wh);
    }
    g_srv_voice_rec = true; g_srv_voice_start = GetTickCount();
    waveInStart(g_srv_wavein);
    SetTimer(g_hwnd, SRV_VOICE_TIMER, 500, NULL);
}
static void srv_voice_stop(bool send_it) {
    if (!g_srv_voice_rec) { if (g_mic_btn) SetWindowTextA(g_mic_btn, "语音"); return; }
    g_srv_voice_rec = false;
    KillTimer(g_hwnd, SRV_VOICE_TIMER);
    if (g_srv_wavein) {
        waveInStop(g_srv_wavein); waveInReset(g_srv_wavein);
        DWORD t0 = GetTickCount(); MSG vm;
        while (GetTickCount() - t0 < 100) {
            while (PeekMessageA(&vm, NULL, MM_WIM_DATA, MM_WIM_DATA, PM_REMOVE)) { TranslateMessage(&vm); DispatchMessageA(&vm); }
            Sleep(5);
        }
    }
    for (size_t i = 0; i < g_srv_voice_hdrs.size(); i++) {
        WAVEHDR* wh = g_srv_voice_hdrs[i];
        if (g_srv_wavein) waveInUnprepareHeader(g_srv_wavein, wh, sizeof(WAVEHDR));
        delete[] wh->lpData; delete wh;
    }
    g_srv_voice_hdrs.clear();
    // 保留 waveIn 句柄供下次录音复用（预热），进程退出时由系统回收
    vector<char> pcm;
    { lock_guard<mutex> lk(g_srv_voice_cs); pcm = g_srv_voice_pcm; }
    if (g_mic_btn) SetWindowTextA(g_mic_btn, "语音");
    if (pcm.size() < (size_t)(g_srv_voice_rate * 2)) { if (send_it) add_log("录音太短，已取消", RGB(200, 160, 60), 0, "", g_srv_chat_room); return; }
    if (!send_it) return;
    int secs = (int)((pcm.size() + g_srv_voice_rate) / (g_srv_voice_rate * 2));
    string wav = srv_wav_build(pcm);
    string fn = "voice_admin_" + to_string((long long)time(0)) + "_" + to_string(rand() % 1000) + ".wav";
    string saved = srv_save_media(fn, wav);
    string room = g_srv_chat_room;   // 与管理员发言/文件一致，避免房间名解析差异导致气泡被当前视图过滤
    string head = "[VOICE]管理员|" + to_string(secs) + "|" + to_string((long long)wav.size()) + "\n";
    broadcast_room(head + wav, room, INVALID_SOCKET);
    add_log("[语音] " + srv_voice_fmt(secs) + "（双击播放）", RGB(80, 160, 220), 1, saved, room, "管理员", "", 1);
}
static LRESULT CALLBACK SrvMicBtnProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_LBUTTONDOWN) {
        if (!g_srv_voice_rec) { SetCapture(h); srv_voice_start(); InvalidateRect(h, NULL, TRUE); }
        return 0;
    }
    if (msg == WM_LBUTTONUP) {
        if (g_srv_voice_rec) {
            g_srv_voice_closing = true;   // 主动释放捕获，抑制随后 WM_CAPTURECHANGED 被误判为取消
            ReleaseCapture();
            srv_voice_stop(true);
            InvalidateRect(h, NULL, TRUE);
        }
        return 0;
    }
    if (msg == WM_CAPTURECHANGED) {
        if (g_srv_voice_closing) { g_srv_voice_closing = false; return 0; }
        if (g_srv_voice_rec) srv_voice_stop(false);
        return 0;
    }
    return CallWindowProcA(g_srv_mic_oldproc, h, msg, wp, lp);
}

// ===== v9.0.2 S3: 服务器端内置播放器（libVLC 统一音视频 + 纯 GDI 视频容器 + 标准控件）=====
typedef void* SRV_VLC_INST;
typedef void* SRV_VLC_MEDIA;
typedef void* SRV_VLC_PLAYER;
typedef SRV_VLC_INST (*PFN_srv_vlc_new)(int, const char* const*);
typedef void (*PFN_srv_vlc_release)(SRV_VLC_INST);
typedef SRV_VLC_MEDIA (*PFN_srv_vlc_media_new_path)(SRV_VLC_INST, const char*);
typedef void (*PFN_srv_vlc_media_release)(SRV_VLC_MEDIA);
typedef SRV_VLC_PLAYER (*PFN_srv_vlc_player_new)(SRV_VLC_INST);
typedef void (*PFN_srv_vlc_player_release)(SRV_VLC_PLAYER);
typedef void (*PFN_srv_vlc_player_set_media)(SRV_VLC_PLAYER, SRV_VLC_MEDIA);
typedef void (*PFN_srv_vlc_player_set_hwnd)(SRV_VLC_PLAYER, void*);
typedef int (*PFN_srv_vlc_player_play)(SRV_VLC_PLAYER);
typedef void (*PFN_srv_vlc_player_stop)(SRV_VLC_PLAYER);
typedef void (*PFN_srv_vlc_player_set_pause)(SRV_VLC_PLAYER, int);
typedef long long (*PFN_srv_vlc_player_get_time)(SRV_VLC_PLAYER);
typedef long long (*PFN_srv_vlc_player_get_length)(SRV_VLC_PLAYER);
typedef int (*PFN_srv_vlc_player_set_time)(SRV_VLC_PLAYER, long long);
typedef int (*PFN_srv_vlc_player_get_state)(SRV_VLC_PLAYER);
typedef int (*PFN_srv_vlc_player_set_rate)(SRV_VLC_PLAYER, float);
typedef int (*PFN_srv_vlc_audio_set_volume)(SRV_VLC_PLAYER, int);
typedef int (*PFN_srv_vlc_audio_set_mute)(SRV_VLC_PLAYER, int);

struct SrvVlcApi {
    HMODULE mod;
    PFN_srv_vlc_new new_inst; PFN_srv_vlc_release release_inst;
    PFN_srv_vlc_media_new_path media_new; PFN_srv_vlc_media_release media_release;
    PFN_srv_vlc_player_new player_new; PFN_srv_vlc_player_release player_release;
    PFN_srv_vlc_player_set_media set_media; PFN_srv_vlc_player_set_hwnd set_hwnd;
    PFN_srv_vlc_player_play play; PFN_srv_vlc_player_stop stop; PFN_srv_vlc_player_set_pause set_pause;
    PFN_srv_vlc_player_get_time get_time; PFN_srv_vlc_player_get_length get_length;
    PFN_srv_vlc_player_set_time set_time; PFN_srv_vlc_player_get_state get_state;
    PFN_srv_vlc_player_set_rate set_rate; PFN_srv_vlc_audio_set_volume set_volume; PFN_srv_vlc_audio_set_mute set_mute;
    bool inited;
    SrvVlcApi() : mod(NULL), inited(false) {}
};
static SrvVlcApi g_srv_vlc;

static bool srv_vlc_ensure() {
    if (g_srv_vlc.inited) return g_srv_vlc.mod != NULL;
    g_srv_vlc.inited = true;
    string dir = srv_exe_dir() + "vlc";
    string dll = dir + "\\libvlc.dll";
    if (GetFileAttributesA(dll.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    SetEnvironmentVariableA("VLC_PLUGIN_PATH", (dir + "\\plugins").c_str());
    g_srv_vlc.mod = LoadLibraryExA(dll.c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!g_srv_vlc.mod) return false;
    g_srv_vlc.new_inst = (PFN_srv_vlc_new)GetProcAddress(g_srv_vlc.mod, "libvlc_new");
    g_srv_vlc.release_inst = (PFN_srv_vlc_release)GetProcAddress(g_srv_vlc.mod, "libvlc_release");
    g_srv_vlc.media_new = (PFN_srv_vlc_media_new_path)GetProcAddress(g_srv_vlc.mod, "libvlc_media_new_path");
    g_srv_vlc.media_release = (PFN_srv_vlc_media_release)GetProcAddress(g_srv_vlc.mod, "libvlc_media_release");
    g_srv_vlc.player_new = (PFN_srv_vlc_player_new)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_new");
    g_srv_vlc.player_release = (PFN_srv_vlc_player_release)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_release");
    g_srv_vlc.set_media = (PFN_srv_vlc_player_set_media)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_set_media");
    g_srv_vlc.set_hwnd = (PFN_srv_vlc_player_set_hwnd)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_set_hwnd");
    g_srv_vlc.play = (PFN_srv_vlc_player_play)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_play");
    g_srv_vlc.stop = (PFN_srv_vlc_player_stop)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_stop");
    g_srv_vlc.set_pause = (PFN_srv_vlc_player_set_pause)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_set_pause");
    g_srv_vlc.get_time = (PFN_srv_vlc_player_get_time)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_get_time");
    g_srv_vlc.get_length = (PFN_srv_vlc_player_get_length)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_get_length");
    g_srv_vlc.set_time = (PFN_srv_vlc_player_set_time)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_set_time");
    g_srv_vlc.get_state = (PFN_srv_vlc_player_get_state)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_get_state");
    g_srv_vlc.set_rate = (PFN_srv_vlc_player_set_rate)GetProcAddress(g_srv_vlc.mod, "libvlc_media_player_set_rate");
    g_srv_vlc.set_volume = (PFN_srv_vlc_audio_set_volume)GetProcAddress(g_srv_vlc.mod, "libvlc_audio_set_volume");
    g_srv_vlc.set_mute = (PFN_srv_vlc_audio_set_mute)GetProcAddress(g_srv_vlc.mod, "libvlc_audio_set_mute");
    if (!g_srv_vlc.new_inst || !g_srv_vlc.release_inst || !g_srv_vlc.media_new || !g_srv_vlc.media_release ||
        !g_srv_vlc.player_new || !g_srv_vlc.player_release || !g_srv_vlc.set_media || !g_srv_vlc.set_hwnd ||
        !g_srv_vlc.play || !g_srv_vlc.stop || !g_srv_vlc.set_pause || !g_srv_vlc.get_time || !g_srv_vlc.get_length ||
        !g_srv_vlc.set_time || !g_srv_vlc.get_state || !g_srv_vlc.set_rate || !g_srv_vlc.set_volume || !g_srv_vlc.set_mute) {
        FreeLibrary(g_srv_vlc.mod); g_srv_vlc.mod = NULL; return false;
    }
    return true;
}

// ==================== v9.0.2 #121 服务器聊天视频首帧缩略图 ====================
static string srv_thumb_dir() { return srv_exe_dir() + "收到的文件\\thumbs\\"; }
static string srv_thumb_path_for(const string& video_path) {
    unsigned int h = 2166136261u;
    for (size_t i = 0; i < video_path.size(); ++i) { h ^= (unsigned char)video_path[i]; h *= 16777619u; }
    char name[40]; snprintf(name, sizeof(name), "%08x.jpg", h);
    return srv_thumb_dir() + name;
}
static bool srv_thumb_save_jpg(HBITMAP bmp, int w, int h, const string& out) {
    if (!bmp || w <= 0 || h <= 0) return false;
    srv_gdip_init();
    Gdiplus::Bitmap* bm = Gdiplus::Bitmap::FromHBITMAP(bmp, NULL);
    if (!bm) return false;
    CLSID clsid; ZeroMemory(&clsid, sizeof(clsid));
    UINT n = 0, sz = 0;
    if (Gdiplus::GetImageEncodersSize(&n, &sz) == Gdiplus::Ok && sz > 0) {
        BYTE* buf = new BYTE[sz];
        if (Gdiplus::GetImageEncoders(n, sz, (Gdiplus::ImageCodecInfo*)buf) == Gdiplus::Ok) {
            for (UINT i = 0; i < n; ++i) {
                Gdiplus::ImageCodecInfo* ci = &((Gdiplus::ImageCodecInfo*)buf)[i];
                if (wcscmp(ci->MimeType, L"image/jpeg") == 0) { clsid = ci->Clsid; break; }
            }
        }
        delete[] buf;
    }
    bool ok = false;
    if (clsid.Data1) {
        wstring wout = srv_gbk_w(out);
        ok = (bm->Save(wout.c_str(), &clsid, NULL) == Gdiplus::Ok);
    }
    delete bm;
    return ok;
}
struct SrvThumbTask { string video_path, out_path; };
static CRITICAL_SECTION g_srv_thumb_cs;
static bool g_srv_thumb_cs_init = false;
static deque<SrvThumbTask> g_srv_thumb_queue;
static HANDLE g_srv_thumb_wake = NULL;
static bool g_srv_thumb_worker_started = false;
static void srv_thumb_ensure_cs() { if (!g_srv_thumb_cs_init) { InitializeCriticalSection(&g_srv_thumb_cs); g_srv_thumb_cs_init = true; } }
static LRESULT CALLBACK SrvThumbHostProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) { return DefWindowProcA(h, msg, wp, lp); }
static bool srv_generate_video_thumb(const string& video_path, const string& out_path) {
    if (GetFileAttributesA(video_path.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    if (!g_srv_vlc.inited && !srv_vlc_ensure()) return false;
    CreateDirectoryA(srv_thumb_dir().c_str(), NULL);
    const int TW = 320, TH = 180;
    static bool reg = false;
    if (!reg) {
        WNDCLASSA wc = {}; wc.lpfnWndProc = SrvThumbHostProc; wc.hInstance = GetModuleHandleA(NULL);
        wc.lpszClassName = "SrvThumbHostV902"; RegisterClassA(&wc); reg = true;
    }
    HWND host = CreateWindowExA(0, "SrvThumbHostV902", "", WS_POPUP, -32000, -32000, TW, TH, NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (!host) return false;
    ShowWindow(host, SW_SHOWNOACTIVATE); UpdateWindow(host);
    bool ok = false;
    SRV_VLC_INST inst = NULL; SRV_VLC_MEDIA media = NULL; SRV_VLC_PLAYER player = NULL;
    HDC hdc = NULL; HBITMAP bmp = NULL; HDC memdc = NULL;
    try {
        const char* args[4] = { "--no-audio", "--no-video-title-show", "--no-osd", "--no-spu" };
        inst = g_srv_vlc.new_inst(4, args);
        if (!inst) goto done;
        media = g_srv_vlc.media_new(inst, gbk_to_utf8(video_path).c_str());
        if (!media) goto done;
        player = g_srv_vlc.player_new(inst);
        if (!player) goto done;
        g_srv_vlc.set_hwnd(player, (void*)host);
        g_srv_vlc.set_media(player, media);
        if (g_srv_vlc.play(player) != 0) goto done;
        DWORD t0 = GetTickCount(); bool framed = false;
        while (GetTickCount() - t0 < 7000) {
            Sleep(120);
            int st = g_srv_vlc.get_state(player);
            if (st == 7) break;
            if (st == 3 && GetTickCount() - t0 > 1300) { framed = true; break; }
        }
        if (!framed) goto done;
        RECT rc; GetClientRect(host, &rc);
        int w = rc.right - rc.left, h = rc.bottom - rc.top;
        if (w <= 0 || h <= 0) { w = TW; h = TH; }
        hdc = GetDC(host); memdc = CreateCompatibleDC(hdc); bmp = CreateCompatibleBitmap(hdc, w, h);
        HGDIOBJ old = SelectObject(memdc, bmp);
        BOOL pw = PrintWindow(host, memdc, 2);
        SelectObject(memdc, old);
        if (pw) ok = srv_thumb_save_jpg(bmp, w, h, out_path);
    } catch (...) { ok = false; }
done:
    if (bmp) DeleteObject(bmp);
    if (memdc) DeleteDC(memdc);
    if (hdc) ReleaseDC(host, hdc);
    if (player) { g_srv_vlc.stop(player); g_srv_vlc.player_release(player); }
    if (media) g_srv_vlc.media_release(media);
    if (inst) g_srv_vlc.release_inst(inst);
    DestroyWindow(host);
    return ok;
}
static DWORD WINAPI srv_thumb_worker(LPVOID) {
    for (;;) {
        WaitForSingleObject(g_srv_thumb_wake, INFINITE);
        for (;;) {
            SrvThumbTask t;
            srv_thumb_ensure_cs();
            EnterCriticalSection(&g_srv_thumb_cs);
            if (g_srv_thumb_queue.empty()) { LeaveCriticalSection(&g_srv_thumb_cs); break; }
            t = g_srv_thumb_queue.front(); g_srv_thumb_queue.pop_front();
            LeaveCriticalSection(&g_srv_thumb_cs);
            bool ok = srv_generate_video_thumb(t.video_path, t.out_path);
            {
                lock_guard<recursive_mutex> lk(log_mutex);
                for (size_t i = 0; i < g_srv_logs.size(); ++i) {
                    if (i >= g_srv_log_kind.size() || g_srv_log_kind[i] != 2) continue;
                    if (i >= g_srv_log_open.size() || g_srv_log_open[i].empty()) continue;
                    if (srv_thumb_path_for(g_srv_log_open[i]) != t.out_path) continue;
                    bool got = ok && GetFileAttributesA(t.out_path.c_str()) != INVALID_FILE_ATTRIBUTES;
                    if (got) { if (i < g_srv_log_thumb.size()) g_srv_log_thumb[i] = t.out_path; g_srv_log_thumb_state[i] = 2; }
                    else g_srv_log_thumb_state[i] = 3;
                    break;
                }
            }
            if (g_log && IsWindow(g_log)) PostMessageA(g_log, WM_SRV_THUMB_DONE, 0, 0);
        }
    }
    return 0;
}
static void srv_ensure_video_thumb(size_t idx) {
    lock_guard<recursive_mutex> lk(log_mutex);
    if (idx >= g_srv_log_kind.size() || g_srv_log_kind[idx] != 2) return;
    if (idx >= g_srv_log_open.size() || g_srv_log_open[idx].empty()) return;
    if (idx >= g_srv_log_thumb_state.size()) return;
    string p = g_srv_log_open[idx];
    if (srv_media_kind(p) != "视频") { g_srv_log_thumb_state[idx] = 3; return; }
    string out = srv_thumb_path_for(p);
    if (g_srv_log_thumb_state[idx] == 2) return;
    if (g_srv_log_thumb_state[idx] == 3) return;   // 已判定失败占位，本会话不反复入队
    if (g_srv_log_thumb_state[idx] == 1) {
        if (GetFileAttributesA(out.c_str()) != INVALID_FILE_ATTRIBUTES) {
            if (idx < g_srv_log_thumb.size()) g_srv_log_thumb[idx] = out;
            g_srv_log_thumb_state[idx] = 2;
        }
        return;
    }
    if (GetFileAttributesA(out.c_str()) != INVALID_FILE_ATTRIBUTES) {
        if (idx < g_srv_log_thumb.size()) g_srv_log_thumb[idx] = out;
        g_srv_log_thumb_state[idx] = 2; return;
    }
    g_srv_log_thumb_state[idx] = 1;
    srv_thumb_ensure_cs();
    if (!g_srv_thumb_wake) g_srv_thumb_wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!g_srv_thumb_worker_started) {
        g_srv_thumb_worker_started = true;
        HANDLE ht = CreateThread(NULL, 0, srv_thumb_worker, NULL, 0, NULL);
        if (ht) CloseHandle(ht);
    }
    SrvThumbTask t; t.video_path = p; t.out_path = out;
    EnterCriticalSection(&g_srv_thumb_cs);
    g_srv_thumb_queue.push_back(t);
    LeaveCriticalSection(&g_srv_thumb_cs);
    SetEvent(g_srv_thumb_wake);
}
// UI 线程兜底：worker 已完成但回写遗漏时，磁盘有 jpg 则置 2；无文件保持 1（可能仍在队列/生成中，不能误判失败）
static void srv_thumb_notify() {
    for (size_t i = 0; i < g_srv_logs.size(); ++i) {
        if (i >= g_srv_log_thumb_state.size() || g_srv_log_thumb_state[i] != 1) continue;
        if (i >= g_srv_log_open.size() || g_srv_log_open[i].empty()) continue;
        string p = g_srv_log_open[i];
        if (srv_media_kind(p) != "视频") continue;
        string out = srv_thumb_path_for(p);
        if (GetFileAttributesA(out.c_str()) != INVALID_FILE_ATTRIBUTES) {
            if (i < g_srv_log_thumb.size()) g_srv_log_thumb[i] = out;
            g_srv_log_thumb_state[i] = 2;
        }
    }
}

// v9.0.2 #124 服务器内置播放器诊断日志（exe 同目录 srv_mp_debug.log）
static void srv_mp_dbg(const char* fmt, ...) {
    char mod[MAX_PATH]; GetModuleFileNameA(NULL, mod, MAX_PATH);
    string p = mod; size_t sl = p.find_last_of("\\/"); if (sl != string::npos) p = p.substr(0, sl + 1); p += "srv_mp_debug.log";
    FILE* f = fopen(p.c_str(), "a"); if (!f) return;
    SYSTEMTIME st; GetLocalTime(&st);
    fprintf(f, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f); fclose(f);
}

struct SrvMp {
    HWND hwnd, video;
    SRV_VLC_INST inst; SRV_VLC_MEDIA media; SRV_VLC_PLAYER player;
    string path, name;
    int volume, rate_idx;
    bool muted, is_video;
    int hot, pressed;
    bool seeking, vol_drag;
    double seek_ratio;
    long long pos, dur;
    bool playing, paused, ended, err_done;
    SrvMp() : hwnd(NULL), video(NULL), inst(NULL), media(NULL), player(NULL),
              volume(100), rate_idx(0), muted(false), is_video(true),
              hot(-1), pressed(-1), seeking(false), vol_drag(false), seek_ratio(0),
              pos(0), dur(0), playing(false), paused(false), ended(false), err_done(false) {}
};
static const float k_srv_mp_rates[5] = { 1.0f, 1.25f, 1.5f, 2.0f, 0.5f };
static const char* k_srv_mp_rate_lbl[5] = { "1.0x", "1.25x", "1.5x", "2.0x", "0.5x" };
static int g_srv_mp_vol = 100;      // 进程内记忆音量
static int g_srv_mp_rate_idx = 0;   // 进程内记忆倍速

static string srv_mp_fmt(long long ms) {
    if (ms < 0) ms = 0;
    long long s = ms / 1000; int h = (int)(s / 3600), m = (int)((s % 3600) / 60), sec = (int)(s % 60);
    char b[32];
    if (h > 0) snprintf(b, sizeof(b), "%d:%02d:%02d", h, m, sec);
    else snprintf(b, sizeof(b), "%02d:%02d", m, sec);
    return string(b);
}

// ==================== v9.0.2 S3 服务器播放器 GDI+ 深色皮肤 ====================
static ULONG_PTR g_srv_gdip_token = 0;
static void srv_gdip_init() {
    if (g_srv_gdip_token) return;
    Gdiplus::GdiplusStartupInput in;
    Gdiplus::GdiplusStartup(&g_srv_gdip_token, &in, NULL);
}
static Gdiplus::Color srv_gc(COLORREF c, BYTE a = 255) { return Gdiplus::Color(a, GetRValue(c), GetGValue(c), GetBValue(c)); }
static wstring srv_gbk_w(const string& s) {
    if (s.empty()) return wstring();
    int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), NULL, 0);
    wstring w(n, 0);
    if (n > 0) MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}
static void srv_gp_round(Gdiplus::Graphics& g, Gdiplus::RectF r, float rad, Gdiplus::Color fill, Gdiplus::Color line, bool has_line) {
    Gdiplus::GraphicsPath p; float d = rad * 2;
    if (d > r.Width) d = r.Width; if (d > r.Height) d = r.Height;
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    p.CloseFigure();
    Gdiplus::SolidBrush br(fill); g.FillPath(&br, &p);
    if (has_line) { Gdiplus::Pen pen(line, 1.0f); g.DrawPath(&pen, &p); }
}
static void srv_gp_text(Gdiplus::Graphics& g, const wstring& s, Gdiplus::RectF r, float px, Gdiplus::Color col, bool bold, int align) {
    if (s.empty()) return;
    Gdiplus::FontFamily fam(L"Microsoft YaHei");
    Gdiplus::Font font(&fam, px, bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::StringFormat fmt;
    fmt.SetAlignment(align == 1 ? Gdiplus::StringAlignmentCenter : (align == 2 ? Gdiplus::StringAlignmentFar : Gdiplus::StringAlignmentNear));
    fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    Gdiplus::SolidBrush br(col);
    g.DrawString(s.c_str(), -1, &font, r, &fmt, &br);
}
static void srv_icon_play(Gdiplus::Graphics& g, Gdiplus::RectF r, Gdiplus::Color c) {
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2, s = r.Height * 0.30f;
    Gdiplus::PointF pts[3] = { Gdiplus::PointF(cx - s * 0.75f, cy - s), Gdiplus::PointF(cx + s * 0.95f, cy), Gdiplus::PointF(cx - s * 0.75f, cy + s) };
    Gdiplus::SolidBrush b(c); g.FillPolygon(&b, pts, 3);
}
static void srv_icon_pause(Gdiplus::Graphics& g, Gdiplus::RectF r, Gdiplus::Color c) {
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2, w = r.Width * 0.15f, h = r.Height * 0.56f;
    Gdiplus::SolidBrush b(c);
    g.FillRectangle(&b, cx - w - 2, cy - h / 2, w, h);
    g.FillRectangle(&b, cx + 2, cy - h / 2, w, h);
}
static void srv_icon_stop(Gdiplus::Graphics& g, Gdiplus::RectF r, Gdiplus::Color c) {
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2, s = r.Height * 0.40f;
    Gdiplus::SolidBrush b(c); g.FillRectangle(&b, cx - s / 2, cy - s / 2, s, s);
}
static void srv_icon_speaker(Gdiplus::Graphics& g, Gdiplus::RectF r, Gdiplus::Color c) {
    float cx = r.X + r.Width / 2 - 1, cy = r.Y + r.Height / 2;
    Gdiplus::PointF sp[6] = { Gdiplus::PointF(cx - 7, cy - 3), Gdiplus::PointF(cx - 3, cy - 3), Gdiplus::PointF(cx + 2, cy - 7), Gdiplus::PointF(cx + 2, cy + 7), Gdiplus::PointF(cx - 3, cy + 3), Gdiplus::PointF(cx - 7, cy + 3) };
    Gdiplus::SolidBrush b(c); g.FillPolygon(&b, sp, 6);
    Gdiplus::Pen pen(c, 1.5f);
    g.DrawArc(&pen, cx + 1, cy - 6, 9.0f, 12.0f, -52.0f, 104.0f);
}
static void srv_icon_mute(Gdiplus::Graphics& g, Gdiplus::RectF r, Gdiplus::Color c) {
    float cx = r.X + r.Width / 2 - 2, cy = r.Y + r.Height / 2;
    Gdiplus::PointF sp[6] = { Gdiplus::PointF(cx - 7, cy - 3), Gdiplus::PointF(cx - 3, cy - 3), Gdiplus::PointF(cx + 1, cy - 6), Gdiplus::PointF(cx + 1, cy + 6), Gdiplus::PointF(cx - 3, cy + 3), Gdiplus::PointF(cx - 7, cy + 3) };
    Gdiplus::SolidBrush b(c); g.FillPolygon(&b, sp, 6);
    Gdiplus::Pen pen(c, 1.6f);
    g.DrawLine(&pen, cx + 4, cy - 5, cx + 11, cy + 5);
    g.DrawLine(&pen, cx + 11, cy - 5, cx + 4, cy + 5);
}

struct SrvMpGeom { RECT video, track, vol, btn[5]; };
static void srv_mp_geom(SrvMp* st, int W, int H, SrvMpGeom& gm) {
    (void)st;
    int cb = 78;
    gm.video.left = 8; gm.video.top = 8; gm.video.right = W - 8; gm.video.bottom = H - cb - 10;
    int y0 = H - cb;
    gm.track.left = 18; gm.track.top = y0 + 14; gm.track.right = W - 18; gm.track.bottom = y0 + 20;
    int by = y0 + 44, bh = 26, x = 18, gap = 8;
    gm.btn[0] = { x, by, x + 40, by + bh }; x += 40 + gap;
    gm.btn[1] = { x, by, x + 40, by + bh }; x += 40 + gap;
    gm.btn[2] = { x, by, x + 64, by + bh }; x += 64 + gap;
    gm.btn[3] = { x, by, x + 40, by + bh }; x += 40 + gap;
    gm.vol = { x, by, x + 120, by + bh }; x += 120 + gap;
    gm.btn[4] = { x, by, x + 84, by + bh };
}
static int srv_mp_hit(SrvMp* st, int W, int H, POINT pt) {
    SrvMpGeom gm; srv_mp_geom(st, W, H, gm);
    if (pt.y >= gm.track.top - 8 && pt.y <= gm.track.bottom + 8 && pt.x >= gm.track.left && pt.x <= gm.track.right) return 5;
    if (pt.x >= gm.vol.left - 4 && pt.x <= gm.vol.right + 4 && pt.y >= gm.vol.top - 4 && pt.y <= gm.vol.bottom + 4) return 6;
    for (int i = 0; i < 5; i++)
        if (pt.x >= gm.btn[i].left && pt.x <= gm.btn[i].right && pt.y >= gm.btn[i].top && pt.y <= gm.btn[i].bottom) return i;
    return -1;
}
static double srv_mp_bar_ratio(SrvMp* st, int W, int H, int x) {
    SrvMpGeom gm; srv_mp_geom(st, W, H, gm);
    int tw = gm.track.right - gm.track.left;
    double r = tw > 0 ? (double)(x - gm.track.left) / tw : 0;
    if (r < 0) r = 0; if (r > 1) r = 1; return r;
}
static int srv_mp_vol_from_x(SrvMp* st, int W, int H, int x) {
    SrvMpGeom gm; srv_mp_geom(st, W, H, gm);
    int vw = gm.vol.right - gm.vol.left;
    int v = vw > 0 ? (int)((double)(x - gm.vol.left) / vw * 100 + 0.5) : 0;
    if (v < 0) v = 0; if (v > 100) v = 100; return v;
}
static void srv_mp_apply_vol(SrvMp* st, int v) {
    st->volume = v; st->muted = false; g_srv_mp_vol = v;
    if (st->player) { g_srv_vlc.set_volume(st->player, v); g_srv_vlc.set_mute(st->player, 0); }
}
static void srv_mp_action(SrvMp* st, int id) {
    if (!st->player) return;
    if (id == 0) {
        int s = g_srv_vlc.get_state(st->player);
        if (s == 3) g_srv_vlc.set_pause(st->player, 1);
        else if (s == 6 || s == 5) g_srv_vlc.play(st->player);
        else g_srv_vlc.set_pause(st->player, 0);
    } else if (id == 1) {
        g_srv_vlc.stop(st->player);
    } else if (id == 2) {
        st->rate_idx = (st->rate_idx + 1) % 5; g_srv_mp_rate_idx = st->rate_idx;
        g_srv_vlc.set_rate(st->player, k_srv_mp_rates[st->rate_idx]);
    } else if (id == 3) {
        st->muted = !st->muted;
        g_srv_vlc.set_mute(st->player, st->muted ? 1 : 0);
    } else if (id == 4) {
        ShellExecuteA(st->hwnd, "open", st->path.c_str(), NULL, NULL, SW_SHOWNORMAL);
    }
}
static void srv_mp_paint(HWND h, SrvMp* st) {
    PAINTSTRUCT ps; HDC hdc = BeginPaint(h, &ps);
    RECT rc; GetClientRect(h, &rc); int W = rc.right, H = rc.bottom;
    if (W <= 0 || H <= 0) { EndPaint(h, &ps); return; }
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, W, H);
    HBITMAP ob = (HBITMAP)SelectObject(mem, bmp);
    {
        Gdiplus::Graphics g(mem);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        SrvMpGeom gm; srv_mp_geom(st, W, H, gm);
        Gdiplus::SolidBrush bg(srv_gc(RGB(20, 22, 27))); g.FillRectangle(&bg, 0, 0, W, H);
        int y0 = H - 78;
        Gdiplus::SolidBrush cbb(srv_gc(RGB(33, 36, 43))); g.FillRectangle(&cbb, 0, y0, W, 78);
        Gdiplus::Pen topLn(srv_gc(RGB(56, 61, 72)), 1.0f); g.DrawLine(&topLn, 0, y0, W, y0);
        int trH = gm.track.bottom - gm.track.top;
        srv_gp_round(g, Gdiplus::RectF((float)gm.track.left, (float)gm.track.top, (float)(gm.track.right - gm.track.left), (float)trH), 3.0f, srv_gc(RGB(56, 61, 72)), srv_gc(0, 0), false);
        double ratio = st->seeking ? st->seek_ratio : (st->dur > 0 ? (double)st->pos / st->dur : 0.0);
        if (ratio < 0) ratio = 0; if (ratio > 1) ratio = 1;
        int tw = gm.track.right - gm.track.left;
        if (ratio > 0.001)
            srv_gp_round(g, Gdiplus::RectF((float)gm.track.left, (float)gm.track.top, (float)(tw * ratio), (float)trH), 3.0f, srv_gc(RGB(59, 130, 246)), srv_gc(0, 0), false);
        float kx = (float)gm.track.left + (float)(tw * ratio), kcy = (float)((gm.track.top + gm.track.bottom) / 2);
        Gdiplus::SolidBrush kb(srv_gc((st->hot == 5 || st->seeking) ? RGB(59, 130, 246) : RGB(150, 158, 172)));
        g.FillEllipse(&kb, kx - 6, kcy - 6, 12.0f, 12.0f);
        srv_gp_text(g, srv_gbk_w(srv_mp_fmt(st->pos)), Gdiplus::RectF(18, (float)y0 + 23, 140, 15), 11.0f, srv_gc(RGB(150, 158, 172)), false, 0);
        srv_gp_text(g, srv_gbk_w(srv_mp_fmt(st->dur)), Gdiplus::RectF((float)W - 158, (float)y0 + 23, 140, 15), 11.0f, srv_gc(RGB(150, 158, 172)), false, 2);
        for (int i = 0; i < 5; i++) {
            Gdiplus::RectF br((float)gm.btn[i].left, (float)gm.btn[i].top, (float)(gm.btn[i].right - gm.btn[i].left), (float)(gm.btn[i].bottom - gm.btn[i].top));
            bool hot = (st->hot == i), press = (st->pressed == i);
            if (hot || press) srv_gp_round(g, br, 6.0f, srv_gc(press ? RGB(28, 31, 38) : RGB(52, 57, 68)), srv_gc(0, 0), false);
            Gdiplus::Color ic = srv_gc(RGB(232, 236, 243));
            if (i == 0) { if (st->playing) srv_icon_pause(g, br, ic); else srv_icon_play(g, br, ic); }
            else if (i == 1) srv_icon_stop(g, br, ic);
            else if (i == 2) srv_gp_text(g, srv_gbk_w(k_srv_mp_rate_lbl[st->rate_idx]), br, 11.0f, ic, false, 1);
            else if (i == 3) { if (st->muted || st->volume == 0) srv_icon_mute(g, br, ic); else srv_icon_speaker(g, br, ic); }
            else if (i == 4) srv_gp_text(g, srv_gbk_w("外部打开"), br, 11.0f, ic, false, 1);
        }
        int vy = gm.vol.top + (gm.vol.bottom - gm.vol.top) / 2 - 2;
        int vw = gm.vol.right - gm.vol.left;
        srv_gp_round(g, Gdiplus::RectF((float)gm.vol.left, (float)vy, (float)vw, 4.0f), 2.0f, srv_gc(RGB(56, 61, 72)), srv_gc(0, 0), false);
        double vr = st->muted ? 0.0 : st->volume / 100.0;
        if (vr > 0.001) srv_gp_round(g, Gdiplus::RectF((float)gm.vol.left, (float)vy, (float)(vw * vr), 4.0f), 2.0f, srv_gc(RGB(59, 130, 246)), srv_gc(0, 0), false);
        float vx = (float)gm.vol.left + (float)(vw * vr);
        Gdiplus::SolidBrush vb(srv_gc((st->hot == 6 || st->vol_drag) ? RGB(59, 130, 246) : RGB(150, 158, 172)));
        g.FillEllipse(&vb, vx - 6, (float)(vy - 4), 12.0f, 12.0f);
    }
    BitBlt(hdc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
    SelectObject(mem, ob); DeleteObject(bmp); DeleteDC(mem);
    EndPaint(h, &ps);
}

static LRESULT CALLBACK SrvMpVideoProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_ERASEBKGND) { HDC dc = (HDC)wp; RECT rc; GetClientRect(h, &rc); HBRUSH b = CreateSolidBrush(RGB(12, 14, 20)); FillRect(dc, &rc, b); DeleteObject(b); return 1; }
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT rc; GetClientRect(h, &rc);
        SrvMp* st = (SrvMp*)GetWindowLongPtrA(GetParent(h), GWLP_USERDATA);
        bool audio = (st && !st->is_video);
        HBRUSH bg = CreateSolidBrush(audio ? RGB(18, 22, 32) : RGB(12, 14, 20));
        FillRect(dc, &rc, bg); DeleteObject(bg);
        if (audio) {
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(150, 160, 180));
            HFONT f = CreateFontA(20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, GB2312_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
            HFONT of = (HFONT)SelectObject(dc, f);
            RECT tr = rc; DrawTextA(dc, "音频播放中", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dc, of); DeleteObject(f);
        }
        EndPaint(h, &ps); return 0;
    }
    if (msg == WM_KEYDOWN) { SendMessageA(GetParent(h), WM_KEYDOWN, wp, lp); return 0; }
    return DefWindowProcA(h, msg, wp, lp);
}
static void srv_mp_layout(SrvMp* st, int W, int H) {
    SrvMpGeom gm; srv_mp_geom(st, W, H, gm);
    MoveWindow(st->video, gm.video.left, gm.video.top, gm.video.right - gm.video.left, gm.video.bottom - gm.video.top, TRUE);
}
static LRESULT CALLBACK SrvMpProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    SrvMp* st = (SrvMp*)GetWindowLongPtrA(h, GWLP_USERDATA);
    if (msg == WM_CREATE) {
        CREATESTRUCTA* cs = (CREATESTRUCTA*)lp;
        st = (SrvMp*)cs->lpCreateParams;
        SetWindowLongPtrA(h, GWLP_USERDATA, (LONG_PTR)st);
        st->hwnd = h;
        HINSTANCE hi = GetModuleHandleA(NULL);
        st->video = CreateWindowExA(0, "SrvMpVideoV902", "", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 100, 100, h, NULL, hi, NULL);
        st->is_video = (srv_media_kind(st->path) == "视频");
        st->volume = g_srv_mp_vol; st->rate_idx = g_srv_mp_rate_idx; st->muted = false;
        if (!srv_vlc_ensure()) { MessageBoxA(h, "内置播放器组件缺失（vlc 目录），将改用系统播放器。", "提示", MB_OK | MB_ICONINFORMATION); PostMessageA(h, WM_CLOSE, 0, 0); return 0; }
        const char* args[3] = { "--no-video-title-show", "--no-osd", "--no-spu" };
        st->inst = g_srv_vlc.new_inst(3, args);
        if (st->inst) st->media = g_srv_vlc.media_new(st->inst, gbk_to_utf8(st->path).c_str());
        if (st->inst && st->media) st->player = g_srv_vlc.player_new(st->inst);
        srv_mp_dbg("open path=%s is_video=%d vol=%d inst=%p media=%p player=%p", st->path.c_str(), st->is_video ? 1 : 0, st->volume, st->inst, st->media, st->player);
        if (!st->inst || !st->media || !st->player) {
            srv_mp_dbg("create failed, fallback shell");
            MessageBoxA(h, "内置播放器无法打开该媒体，将改用系统播放器。", "提示", MB_OK | MB_ICONWARNING);
            PostMessageA(h, WM_CLOSE, 0, 0);
            ShellExecuteA(NULL, "open", st->path.c_str(), NULL, NULL, SW_SHOWNORMAL);
            return 0;
        }
        g_srv_vlc.set_hwnd(st->player, (void*)st->video);
        g_srv_vlc.set_media(st->player, st->media);
        g_srv_vlc.set_volume(st->player, st->volume);
        g_srv_vlc.set_mute(st->player, 0);
        g_srv_vlc.set_rate(st->player, k_srv_mp_rates[st->rate_idx]);
        int pr = g_srv_vlc.play(st->player);
        srv_mp_dbg("play ret=%d", pr);
        if (pr != 0) {
            srv_mp_dbg("play failed, fallback shell");
            PostMessageA(h, WM_CLOSE, 0, 0);
            ShellExecuteA(NULL, "open", st->path.c_str(), NULL, NULL, SW_SHOWNORMAL);
            return 0;
        }
        SetTimer(h, 1, 200, NULL);
        RECT cr0; GetClientRect(h, &cr0); srv_mp_layout(st, cr0.right, cr0.bottom);
        return 0;
    }
    if (!st) return DefWindowProcA(h, msg, wp, lp);
    if (msg == WM_GETMINMAXINFO) { MINMAXINFO* mmi = (MINMAXINFO*)lp; mmi->ptMinTrackSize.x = 620; mmi->ptMinTrackSize.y = 420; return 0; }
    if (msg == WM_SIZE) { RECT rc; GetClientRect(h, &rc); srv_mp_layout(st, rc.right, rc.bottom); InvalidateRect(h, NULL, FALSE); return 0; }
    if (msg == WM_PAINT) { srv_mp_paint(h, st); return 0; }
    if (msg == WM_TIMER && wp == 1) {
        if (st->player) {
            st->pos = g_srv_vlc.get_time(st->player);
            st->dur = g_srv_vlc.get_length(st->player);
            int state = g_srv_vlc.get_state(st->player);
            static int s_mp_last = -1;
            if (state != s_mp_last) { srv_mp_dbg("state=%d pos=%lld dur=%lld vol=%d mute=%d", state, st->pos, st->dur, st->volume, st->muted ? 1 : 0); s_mp_last = state; }
            st->playing = (state == 3); st->paused = (state == 4); st->ended = (state == 6);
            if (state == 7 && !st->err_done) {
                st->err_done = true;
                srv_mp_dbg("VLC error state=7, fallback external: %s", st->path.c_str());
                ShellExecuteA(NULL, "open", st->path.c_str(), NULL, NULL, SW_SHOWNORMAL);
                PostMessageA(h, WM_CLOSE, 0, 0);
            }
            RECT cr; GetClientRect(h, &cr); RECT ctrl = { 0, cr.bottom - 78, cr.right, cr.bottom };
            InvalidateRect(h, &ctrl, FALSE);
        }
        return 0;
    }
    if (msg == WM_LBUTTONDOWN) {
        RECT rc; GetClientRect(h, &rc); POINT pt = { LOWORD(lp), HIWORD(lp) };
        int hit = srv_mp_hit(st, rc.right, rc.bottom, pt);
        st->hot = hit;
        if (hit == 5) {
            st->seeking = true; st->seek_ratio = srv_mp_bar_ratio(st, rc.right, rc.bottom, pt.x);
            SetCapture(h);
            if (st->player && st->dur > 0) g_srv_vlc.set_time(st->player, (long long)(st->dur * st->seek_ratio));
        } else if (hit == 6) {
            st->vol_drag = true; srv_mp_apply_vol(st, srv_mp_vol_from_x(st, rc.right, rc.bottom, pt.x)); SetCapture(h);
        } else if (hit >= 0) {
            st->pressed = hit; SetCapture(h);
        }
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    if (msg == WM_MOUSEMOVE) {
        RECT rc; GetClientRect(h, &rc); POINT pt = { LOWORD(lp), HIWORD(lp) };
        if (st->seeking) {
            st->seek_ratio = srv_mp_bar_ratio(st, rc.right, rc.bottom, pt.x);
            if (st->player && st->dur > 0) g_srv_vlc.set_time(st->player, (long long)(st->dur * st->seek_ratio));
            InvalidateRect(h, NULL, FALSE);
        } else if (st->vol_drag) {
            srv_mp_apply_vol(st, srv_mp_vol_from_x(st, rc.right, rc.bottom, pt.x));
            InvalidateRect(h, NULL, FALSE);
        } else {
            int hit = srv_mp_hit(st, rc.right, rc.bottom, pt);
            if (hit != st->hot) { st->hot = hit; InvalidateRect(h, NULL, FALSE); }
            SetCursor(LoadCursor(NULL, hit >= 0 ? IDC_HAND : IDC_ARROW));
        }
        return 0;
    }
    if (msg == WM_LBUTTONUP) {
        RECT rc; GetClientRect(h, &rc); POINT pt = { LOWORD(lp), HIWORD(lp) };
        if (GetCapture() == h) ReleaseCapture();
        if (st->seeking) {
            st->seeking = false;
            if (st->player && st->dur > 0) g_srv_vlc.set_time(st->player, (long long)(st->dur * st->seek_ratio));
        } else if (st->vol_drag) {
            st->vol_drag = false;
        } else {
            int p = st->pressed; st->pressed = -1;
            if (p >= 0 && srv_mp_hit(st, rc.right, rc.bottom, pt) == p) srv_mp_action(st, p);
        }
        st->hot = srv_mp_hit(st, rc.right, rc.bottom, pt);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    if (msg == WM_MOUSEWHEEL) {
        int d = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 5 : -5;
        int v = st->volume + d; if (v < 0) v = 0; if (v > 100) v = 100;
        srv_mp_apply_vol(st, v);
        RECT cr; GetClientRect(h, &cr); RECT ctrl = { 0, cr.bottom - 78, cr.right, cr.bottom };
        InvalidateRect(h, &ctrl, FALSE);
        return 0;
    }
    if (msg == WM_KEYDOWN) {
        if (wp == VK_ESCAPE) { DestroyWindow(h); return 0; }
        if (wp == VK_SPACE) { srv_mp_action(st, 0); return 0; }
        if (wp == 'S') { srv_mp_action(st, 1); return 0; }
        if (wp == 'M') { srv_mp_action(st, 3); return 0; }
        if ((wp == VK_LEFT || wp == VK_RIGHT) && st->player) {
            long long pos = g_srv_vlc.get_time(st->player), dur = g_srv_vlc.get_length(st->player);
            long long np = pos + (wp == VK_RIGHT ? 5000 : -5000);
            if (np < 0) np = 0; if (dur > 0 && np > dur) np = dur;
            g_srv_vlc.set_time(st->player, np); return 0;
        }
        if (wp == VK_UP || wp == VK_DOWN) {
            int v = st->volume + (wp == VK_UP ? 5 : -5); if (v < 0) v = 0; if (v > 100) v = 100;
            srv_mp_apply_vol(st, v);
            RECT cr; GetClientRect(h, &cr); RECT ctrl = { 0, cr.bottom - 78, cr.right, cr.bottom };
            InvalidateRect(h, &ctrl, FALSE);
            return 0;
        }
        return 0;
    }
    if (msg == WM_CLOSE) { DestroyWindow(h); return 0; }
    if (msg == WM_DESTROY) {
        KillTimer(h, 1);
        if (st->player) { g_srv_vlc.stop(st->player); g_srv_vlc.player_release(st->player); }
        if (st->media) g_srv_vlc.media_release(st->media);
        if (st->inst) g_srv_vlc.release_inst(st->inst);
        delete st;
        SetWindowLongPtrA(h, GWLP_USERDATA, 0);
        return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}
static void srv_open_media_player(const string& path, const string& name) {
    srv_gdip_init();
    if (!srv_vlc_ensure()) { ShellExecuteA(NULL, "open", path.c_str(), NULL, NULL, SW_SHOWNORMAL); return; }
    static bool s_reg = false;
    if (!s_reg) {
        INITCOMMONCONTROLSEX icc; icc.dwSize = sizeof(icc); icc.dwICC = ICC_BAR_CLASSES; InitCommonControlsEx(&icc);
        HINSTANCE hi = GetModuleHandleA(NULL);
        WNDCLASSA wc = {}; wc.lpfnWndProc = SrvMpProc; wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hbrBackground = CreateSolidBrush(RGB(20, 22, 27)); wc.lpszClassName = "SrvMpWndV902"; RegisterClassA(&wc);
        WNDCLASSA vc = {}; vc.lpfnWndProc = SrvMpVideoProc; vc.hInstance = hi; vc.hCursor = LoadCursor(NULL, IDC_ARROW);
        vc.hbrBackground = CreateSolidBrush(RGB(12, 14, 20)); vc.lpszClassName = "SrvMpVideoV902"; RegisterClassA(&vc);
        s_reg = true;
    }
    SrvMp* st = new SrvMp();
    st->path = path; st->name = name;
    RECT orc; GetWindowRect(g_hwnd ? g_hwnd : GetDesktopWindow(), &orc);
    int ww = 880, wh = 560;
    int x = orc.left + ((orc.right - orc.left) - ww) / 2;
    int y = orc.top + ((orc.bottom - orc.top) - wh) / 2;
    if (x < 20) x = 20; if (y < 20) y = 20;
    HWND h = CreateWindowExA(WS_EX_APPWINDOW, "SrvMpWndV902", ("播放 - " + name).c_str(),
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, ww, wh, g_hwnd, NULL, GetModuleHandleA(NULL), st);
    if (!h) { delete st; ShellExecuteA(NULL, "open", path.c_str(), NULL, NULL, SW_SHOWNORMAL); return; }
    ShowWindow(h, SW_SHOW); UpdateWindow(h); SetForegroundWindow(h);
}

// v9.0.2 #123 服务器语音播放诊断日志（exe 同目录 srv_voice_debug.log），便于定位无声/点不动
static void srv_voice_dbg(const char* fmt, ...) {
    char mod[MAX_PATH]; GetModuleFileNameA(NULL, mod, MAX_PATH);
    string p = mod; size_t sl = p.find_last_of("\\/"); if (sl != string::npos) p = p.substr(0, sl + 1); p += "srv_voice_debug.log";
    FILE* f = fopen(p.c_str(), "a"); if (!f) return;
    SYSTEMTIME st; GetLocalTime(&st);
    fprintf(f, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f); fclose(f);
}

// ===== v9.0.2 #122 服务器语音内联播放内核（VLC 纯音频，无窗口；定时器由日志窗驱动）=====
static void srv_voice_stop() {
    if (g_srv_vi.player) { g_srv_vlc.stop(g_srv_vi.player); g_srv_vlc.player_release(g_srv_vi.player); }
    if (g_srv_vi.media) g_srv_vlc.media_release(g_srv_vi.media);
    if (g_srv_vi.inst) g_srv_vlc.release_inst(g_srv_vi.inst);
    g_srv_vi.player = NULL; g_srv_vi.media = NULL; g_srv_vi.inst = NULL;
    g_srv_vi.state = 0; g_srv_vi.pos_ms = 0; g_srv_vi.dur_ms = 0; g_srv_vi.rate = 1.0f;
    g_srv_vi.path.clear(); g_srv_vi.dragging = false; g_srv_vi.drag_idx = -1;
}
static int srv_voice_poll() {
    if (!g_srv_vi.player) return 1;
    if (g_srv_vi.dragging) return 0;
    g_srv_vi.pos_ms = g_srv_vlc.get_time(g_srv_vi.player);
    long long d = g_srv_vlc.get_length(g_srv_vi.player); if (d > 0) g_srv_vi.dur_ms = d;
    int st = g_srv_vlc.get_state(g_srv_vi.player);
    static int s_last_st = -1;
    if (st != s_last_st) { srv_voice_dbg("poll state=%d pos=%lld dur=%lld", st, g_srv_vi.pos_ms, g_srv_vi.dur_ms); s_last_st = st; }
    if (st == 6) { srv_voice_dbg("ended, stop inline"); srv_voice_stop(); s_last_st = -1; return 1; }
    if (st == 7) {  // Error：回退内置播放器，保证至少能出声
        string fp = g_srv_vi.path;
        srv_voice_dbg("VLC error state=7, fallback player: %s", fp.c_str());
        srv_voice_stop(); s_last_st = -1;
        if (!fp.empty()) srv_open_media_player(fp, fp);
        return 1;
    }
    if (st == 5) { srv_voice_dbg("stopped state=5, cleanup"); srv_voice_stop(); s_last_st = -1; return 1; }
    g_srv_vi.state = (st == 3) ? 1 : (st == 4) ? 2 : g_srv_vi.state;
    return 0;
}
static void srv_voice_toggle(size_t idx) {
    if (idx >= g_srv_logs.size()) return;
    string path = (idx < g_srv_log_open.size()) ? g_srv_log_open[idx] : "";
    srv_voice_dbg("toggle idx=%zu path=%s", idx, path.c_str());
    if (path.empty()) { srv_voice_dbg("empty path, abort"); return; }
    if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        srv_voice_dbg("file missing, ShellExecute: %s", path.c_str());
        ShellExecuteA(NULL, "open", path.c_str(), NULL, NULL, SW_SHOWNORMAL); return;
    }
    if (!srv_vlc_ensure()) { srv_voice_dbg("vlc ensure failed, fallback player"); srv_open_media_player(path, path); return; }
    if (!g_srv_vi.path.empty() && g_srv_vi.path == path && g_srv_vi.player) {
        if (g_srv_vi.state == 1) { g_srv_vlc.set_pause(g_srv_vi.player, 1); g_srv_vi.state = 2; srv_voice_dbg("pause"); }
        else { g_srv_vlc.set_pause(g_srv_vi.player, 0); g_srv_vi.state = 1; srv_voice_dbg("resume"); }
        if (g_log) SetTimer(g_log, SRV_VI_TIMER, 100, NULL);
        return;
    }
    srv_voice_stop();
    const char* args[4] = { "--no-video", "--no-video-title-show", "--no-osd", "--no-spu" };
    void* inst = g_srv_vlc.new_inst(4, args);
    void* media = inst ? g_srv_vlc.media_new(inst, gbk_to_utf8(path).c_str()) : NULL;
    void* player = (inst && media) ? g_srv_vlc.player_new(inst) : NULL;
    srv_voice_dbg("new inst=%p media=%p player=%p", inst, media, player);
    if (!inst || !media || !player) {
        if (player) g_srv_vlc.player_release(player);
        if (media) g_srv_vlc.media_release(media);
        if (inst) g_srv_vlc.release_inst(inst);
        srv_open_media_player(path, path);
        return;
    }
    g_srv_vlc.set_media(player, media);
    g_srv_vlc.set_volume(player, 80);
    g_srv_vi.inst = inst; g_srv_vi.media = media; g_srv_vi.player = player;
    g_srv_vi.path = path; g_srv_vi.state = 1; g_srv_vi.rate = 1.0f;
    g_srv_vi.dur_ms = g_srv_vlc.get_length(player);
    int pr = g_srv_vlc.play(player);
    srv_voice_dbg("play ret=%d dur=%lld", pr, g_srv_vi.dur_ms);
    if (pr != 0) {
        string fp = path;
        srv_voice_stop();
        srv_open_media_player(fp, fp);
        return;
    }
    if (g_log) SetTimer(g_log, SRV_VI_TIMER, 100, NULL);
}
static void srv_voice_seek_ratio(float r) {
    if (!g_srv_vi.player || g_srv_vi.dur_ms <= 0) return;
    if (r < 0) r = 0; if (r > 1) r = 1;
    long long ms = (long long)(r * (float)g_srv_vi.dur_ms);
    g_srv_vlc.set_time(g_srv_vi.player, ms);
    g_srv_vi.pos_ms = ms;
}
static void srv_voice_cycle_rate() {
    if (!g_srv_vi.player) return;
    float r = g_srv_vi.rate;
    if (r < 1.1f) r = 1.25f; else if (r < 1.4f) r = 1.5f; else if (r < 1.8f) r = 2.0f; else r = 1.0f;
    g_srv_vi.rate = r;
    g_srv_vlc.set_rate(g_srv_vi.player, r);
}

// v8.9.2: 90 秒没有任何数据（含 PING）就断开，避免在线列表留幽灵用户
void presence_cleanup_thread() {
    while (server_running) {
        Sleep(30000);
        vector<pair<SOCKET, string> > dead;
        time_t now = time(0);
        { lock_guard<mutex> lock(clients_mutex);
          for (map<SOCKET, UserInfo>::iterator it = users.begin(); it != users.end(); ++it)
              if (now - it->second.last_active > 90) dead.push_back(make_pair(it->first, it->second.nickname));
        }
        if (dead.empty()) continue;
        for (size_t i = 0; i < dead.size(); i++) {
            SOCKET s = dead[i].first;
            { lock_guard<mutex> lock(clients_mutex);
              users.erase(s);
              clients.erase(remove(clients.begin(), clients.end(), s), clients.end()); }
            closesocket(s);
            add_log("心跳超时，已断开: " + dead[i].second, RGB(200, 130, 0));
        }
        broadcast_user_list();
        if (g_hwnd) PostMessageA(g_hwnd, WM_COMMAND, 1008, 0);
    }
}

// v8.9.8: 批量断开时每个连接退出都 broadcast_user_list + PostMessage(1008) 会形成发送风暴，
// 并拖慢 g_conn_threads 回落。高频“离开”只置脏标记，由本线程 400ms 合并刷一次；
// 登录/踢人/禁言/切房等低频主动操作仍立即广播。
static atomic<bool> g_user_list_dirty(false);
static void mark_user_list_dirty() { g_user_list_dirty.store(true); }
void user_list_refresh_thread() {
    while (server_running) {
        Sleep(400);
        if (g_user_list_dirty.exchange(false)) {
            broadcast_user_list();
            if (g_hwnd) PostMessageA(g_hwnd, WM_COMMAND, 1008, 0);
        }
    }
}
void msg_cleanup_thread() { while (server_running) { Sleep(30000); time_t now = time(0); lock_guard<mutex> lock(g_msg_mutex); auto it = g_msg_records.begin(); while (it != g_msg_records.end()) { if (now - it->second.send_time > 300) it = g_msg_records.erase(it); else ++it; } } }

void udp_scan_thread() {
    WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
    SOCKET udp = socket(AF_INET, SOCK_DGRAM, 0);
    if (udp == INVALID_SOCKET) { add_log("UDP 发现启动失败：socket 创建失败", RGB(200, 50, 50)); return; }
    sockaddr_in addr = {0}; addr.sin_family = AF_INET; addr.sin_addr.s_addr = INADDR_ANY; addr.sin_port = htons(PORT);
    int udp_port = 0;
    for (int p = PORT; p < PORT + 10; p++) {
        addr.sin_port = htons((unsigned short)p);
        if (bind(udp, (sockaddr*)&addr, sizeof(addr)) != SOCKET_ERROR) { udp_port = p; break; }
    }
    if (!udp_port) { add_log("UDP 发现端口 8888-8897 全部被占用，局域网自动发现不可用（客户端可手动填 IP）", RGB(200, 50, 50)); closesocket(udp); return; }
    if (udp_port != PORT) add_log("UDP 发现端口 " + to_string(PORT) + " 被占用，已改用 " + to_string(udp_port), RGB(200, 130, 0));
    add_log("UDP 发现已监听端口 " + to_string(udp_port), RGB(0, 150, 80));
    char buf[128]; sockaddr_in client;
    DWORD rtmo = 800;
    setsockopt(udp, SOL_SOCKET, SO_RCVTIMEO, (const char*)&rtmo, sizeof(rtmo));
    // v8.9.5: 原来固定 while(true)，点“停止服务”后这个线程仍在应答，
    // 客户端会扫到一台根本连不上的服务器。改为带超时的轮询 + 检查服务状态。
    while (server_running) {
        int len = sizeof(client); buf[0] = 0;
        int r = recvfrom(udp, buf, 127, 0, (sockaddr*)&client, &len);
        if (r <= 0) continue;   // 空闲超时，回到循环检查 server_running
        buf[(r < 127) ? r : 127] = 0;
        if (strstr(buf, "LAN_CHAT_DISCOVER")) {
            string reply = "LAN_CHAT_SERVER_V1|" + to_string(g_port) + "|" + (password_enabled ? "1" : "0") + "|" + g_server_tag;
            sendto(udp, reply.c_str(), (int)reply.length(), 0, (sockaddr*)&client, len);
        }
    }
    closesocket(udp);
}

// ★ 补上缺失的函数
void add_group_message(const string& sender, const string& content, bool is_self, bool is_system, bool is_file, COLORREF sys_color, const string& msg_id) {
    // 服务端只需要在日志中打印消息内容即可，不需要渲染成气泡
    if (is_system) {
        add_log("[系统] " + content, sys_color);
    } else {
        add_log("[" + sender + "] " + content, RGB(0, 0, 0));
    }
}

// ==================== Supabase bridge (v8.9.1, single-file) ====================
// Everything lives in this .cpp on purpose: no extra translation unit.
// Reuses the dynamic WinHTTP pointers loaded by load_winhttp_srv().
// Config file: server_config.ini next to the exe.
//   supabase_url_1 = https://novel-site-lo5.pages.dev/api/supabase/chat
//   supabase_url_2 = https://your-project.supabase.co
//   supabase_apikey = sb_publishable_...
//   supabase_client_token = <x-client token>
// Remember: the client machine cannot reach *.supabase.co, so url_1 (proxy) matters.

struct SbEndpoint { wstring host; wstring prefix; int port; bool secure; };
struct SbAccount  { string uid, token, nick; };

static bool                    g_sb_enabled = false;
static vector<SbEndpoint>      g_sb_eps;
static string                  g_sb_apikey, g_sb_token;
static mutex                   g_sb_http_mu;
static HINTERNET               g_sb_session = NULL;
static map<wstring, HINTERNET> g_sb_conns;

static map<string, SbAccount>  g_sb_accounts;        // key = nickname (unique while online)
static mutex                   g_sb_acc_mu;

static map<string, vector<string> > g_sb_pending;    // uid -> queued JSON objects
static mutex                   g_sb_pending_mu;
static volatile bool           g_sb_run = true;
static volatile bool           g_sb_threads = false;
static long long               g_sb_seq_counter = 0;

// v9.0.1: Supabase 凭据像 AI key 一样 XOR 内嵌（0x5A），exe 开箱即用；
// server_config.ini 的 supabase_* 优先，缺失时回退内嵌值（见文件顶部 secrets_local.h 的说明）。
// v9.0.4 M1：SB_KEY_ENC / SB_KEY_LEN / SB_CT_ENC / SB_CT_LEN 已移到 secrets_local.h（或文件顶部的“未配置”回退值）。
static const unsigned char SB_XOR = 0x5A;
static string sb_decrypt_enc(const unsigned char* enc, int len) {
    string out;
    for (int i = 0; i < len; i++) out += (char)(enc[i] ^ SB_XOR);
    return out;
}
// 非密端点常量：国内走 Cloudflare 反代（url_1），直连兜底（url_2）
static const char* SB_URL_1 = "https://novel-site-lo5.pages.dev/api/supabase/chat";
// v9.0.4 M1：Supabase 直连地址 SB_URL_2 已移到 secrets_local.h（或文件顶部的“未配置”回退值）。

static string sb_trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n\"");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n\"");
    return s.substr(a, b - a + 1);
}

static bool sb_to_wide(const string& in, wstring* out) {
    out->clear();
    if (in.empty()) return true;
    int n = MultiByteToWideChar(CP_UTF8, 0, in.c_str(), (int)in.size(), NULL, 0);
    if (n <= 0) return false;
    out->assign((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, in.c_str(), (int)in.size(), (LPWSTR)out->data(), n);
    return true;
}

static bool sb_parse_url(const string& raw, SbEndpoint* out) {
    string u = sb_trim(raw);
    if (u.empty()) return false;
    string scheme = "https";
    size_t sp = u.find("://");
    if (sp != string::npos) { scheme = u.substr(0, sp); u = u.substr(sp + 3); }
    bool secure = (scheme != "http");
    int port = secure ? 443 : 80;
    size_t slash = u.find('/');
    string hostport = (slash == string::npos) ? u : u.substr(0, slash);
    string prefix = (slash == string::npos) ? "" : u.substr(slash);
    string host = hostport;
    size_t colon = hostport.rfind(':');
    if (colon != string::npos) { host = hostport.substr(0, colon); port = atoi(hostport.substr(colon + 1).c_str()); }
    if (host.empty()) return false;
    while (!prefix.empty() && prefix[prefix.size() - 1] == '/') prefix.erase(prefix.size() - 1);
    if (!sb_to_wide(host, &out->host)) return false;
    if (!sb_to_wide(prefix, &out->prefix)) return false;
    out->port = port; out->secure = secure;
    return true;
}

static void sb_load_config() {
    g_sb_enabled = false; g_sb_eps.clear(); g_sb_apikey.clear(); g_sb_token.clear();
    string urls[4];
    ifstream ifs("server_config.ini");
    string line;
    // ini 不存在时不 return：继续走下面的内嵌回退，保证单 exe 拷到空目录也能开箱即用。
    if (ifs.is_open()) {
        while (getline(ifs, line)) {
            string s = sb_trim(line);
            if (s.empty() || s[0] == ';' || s[0] == '#' || s[0] == '[') continue;
            size_t eq = s.find('=');
            if (eq == string::npos) continue;
            string k = sb_trim(s.substr(0, eq));
            string v = sb_trim(s.substr(eq + 1));
            if      (k == "supabase_url_1") urls[1] = v;
            else if (k == "supabase_url_2") urls[2] = v;
            else if (k == "supabase_url_3") urls[3] = v;
            else if (k == "supabase_apikey") g_sb_apikey = v;
            else if (k == "supabase_client_token") g_sb_token = v;
        }
    }
    // ini 未配置时回退内嵌值（像 AI key 一样开箱即用）；ini 显式配置优先，便于轮换不改源码。
    bool used_embedded = false;
    if (urls[1].empty()) urls[1] = SB_URL_1;
    if (urls[2].empty()) urls[2] = SB_URL_2;
    if (g_sb_apikey.empty() && SB_KEY_LEN > 0) { g_sb_apikey = sb_decrypt_enc(SB_KEY_ENC, SB_KEY_LEN); used_embedded = true; }
    if (g_sb_token.empty() && SB_CT_LEN > 0) g_sb_token = sb_decrypt_enc(SB_CT_ENC, SB_CT_LEN);
    for (int i = 1; i <= 3; ++i) {
        SbEndpoint ep;
        if (sb_parse_url(urls[i], &ep)) g_sb_eps.push_back(ep);
    }
    g_sb_enabled = !g_sb_eps.empty() && !g_sb_apikey.empty();
    if (g_sb_enabled)
        add_log(string("[Supabase] enabled, lines=") + to_string((int)g_sb_eps.size()) +
                (used_embedded ? " (内嵌密钥)" : " (server_config.ini)"), RGB(0, 140, 0));
    else
        add_log("[Supabase] disabled (server_config.ini missing supabase_* and no embedded key)", RGB(160, 60, 60));
}

// One HTTP call on one endpoint. Returns false only on transport failure.
static bool sb_http_one(int idx, const string& method, const string& path, const string& body,
                        const string& bearer, const string& prefer, int* status, string* out) {
    *status = 0; out->clear();
    if (!g_sb_session || idx < 0 || idx >= (int)g_sb_eps.size()) return false;
    SbEndpoint ep = g_sb_eps[(size_t)idx];

    HINTERNET conn = NULL;
    { lock_guard<mutex> g(g_sb_http_mu);
      auto it = g_sb_conns.find(ep.host); if (it != g_sb_conns.end()) conn = it->second; }
    if (!conn) {
        conn = _WinHttpConnect(g_sb_session, ep.host.c_str(), (INTERNET_PORT)ep.port, 0);
        if (!conn) return false;
        lock_guard<mutex> g(g_sb_http_mu);
        auto it2 = g_sb_conns.find(ep.host);
        if (it2 == g_sb_conns.end()) g_sb_conns[ep.host] = conn; else conn = it2->second;
    }

    wstring wpath, wmethod;
    if (!sb_to_wide(path, &wpath) || !sb_to_wide(method, &wmethod)) return false;
    wstring fullPath = ep.prefix;
    if (wpath.empty() || wpath[0] != L'/') fullPath += L"/";
    fullPath += wpath;

    HINTERNET req = _WinHttpOpenRequest(conn, wmethod.c_str(), fullPath.c_str(), NULL,
                                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                        ep.secure ? WINHTTP_FLAG_SECURE : 0);
    if (!req) return false;
    _WinHttpSetTimeouts(req, 5000, 5000, 10000, 10000);


    wstring headers = L"Content-Type: application/json\r\n";
    wstring wapikey; sb_to_wide(g_sb_apikey, &wapikey);
    headers += L"apikey: " + wapikey + L"\r\n";
    if (!g_sb_token.empty()) { wstring ct; sb_to_wide(g_sb_token, &ct); headers += L"x-client: " + ct + L"\r\n"; }
    if (!bearer.empty())     { wstring ab; sb_to_wide(bearer, &ab);    headers += L"Authorization: Bearer " + ab + L"\r\n"; }
    bool hasBody = (method == "POST" || method == "PATCH" || method == "PUT");
    if (hasBody) {
        wstring pref; sb_to_wide(prefer.empty() ? "return=minimal" : prefer, &pref);
        headers += L"Prefer: " + pref + L"\r\n";
    }

    BOOL sent = _WinHttpSendRequest(req, headers.c_str(), (DWORD)-1L,
                                   hasBody ? (LPVOID)const_cast<char*>(body.c_str()) : NULL,
                                   hasBody ? (DWORD)body.size() : 0,
                                   hasBody ? (DWORD)body.size() : 0,   // dwTotalLength
                                   (DWORD_PTR)0);
    if (!sent) { _WinHttpCloseHandle(req); return false; }

    if (!_WinHttpReceiveResponse(req, NULL)) { _WinHttpCloseHandle(req); return false; }

    WCHAR stbuf[16] = {0}; DWORD slen = sizeof(stbuf);
    int st = 0;
    if (_WinHttpQueryHeaders(req, 19, (LPCWSTR)NULL, stbuf, &slen, (LPVOID)NULL)) {
        const wchar_t* q = stbuf; while (*q >= L'0' && *q <= L'9') { st = st * 10 + (int)(*q - L'0'); ++q; }
    }
    DWORD avail = 0;
    while (_WinHttpQueryDataAvailable(req, &avail) && avail > 0) {
        string chunk((size_t)avail, '\0');
        DWORD got = 0;
        if (!_WinHttpReadData(req, (LPVOID)chunk.data(), avail, &got)) break;
        chunk.resize((size_t)got);
        *out += chunk;
        if (out->size() > 4u * 1024u * 1024u) break;
    }
    _WinHttpCloseHandle(req);
    *status = st;
    return true;
}

// Fire every configured line at once; first 2xx/4xx wins. Never retries serially.
static bool sb_request(const string& method, const string& path, const string& body,
                       const string& bearer, const string& prefer, int* status, string* out) {
    *status = 0; out->clear();
    if (!g_sb_enabled) return false;
    int n = (int)g_sb_eps.size(); if (n > 3) n = 3;

    struct RS { mutex mu; int st[3]; string bd[3]; bool dn[3]; int win; int fin; };
    shared_ptr<RS> rs = make_shared<RS>();
    for (int i = 0; i < 3; ++i) { rs->st[i] = 0; rs->dn[i] = false; rs->win = -1; rs->fin = 0; }

    for (int i = 0; i < n; ++i) {
        int idx = i;
        thread([=]() {
            int st = 0; string bd;
            bool ok = sb_http_one(idx, method, path, body, bearer, prefer, &st, &bd);
            lock_guard<mutex> g(rs->mu);
            rs->st[idx] = st; rs->bd[idx] = bd; rs->dn[idx] = true; ++rs->fin;
            if (ok && st >= 200 && st < 500 && rs->win < 0) rs->win = idx;
        }).detach();
    }

    for (int t = 0; t < 1200; ++t) {
        { lock_guard<mutex> g(rs->mu); if (rs->win >= 0 || rs->fin >= n) break; }
        Sleep(10);
    }
    lock_guard<mutex> g(rs->mu);
    if (rs->win >= 0) { *status = rs->st[rs->win]; *out = rs->bd[rs->win]; return true; }
    for (int i = 0; i < n; ++i) if (rs->dn[i] && rs->st[i] > 0) { *status = rs->st[i]; *out = rs->bd[i]; return true; }
    return false;
}

// login / signup. Returns true when an access_token was obtained.
static bool sb_auth(const string& mode, const string& email, const string& pwd,
                    const string& wantNick, string* out_nick, string* out_token,
                    string* out_uid, string* out_err) {
    out_token->clear(); out_uid->clear(); out_nick->clear(); out_err->clear();
    if (!g_sb_enabled) { *out_err = "server has no supabase config"; return false; }

    string path, body;
    if (mode == "signup") {
        path = "auth/v1/signup";
        body = "{\"email\":\"" + json_escape(email) + "\",\"password\":\"" + json_escape(pwd) + "\"";
        if (!wantNick.empty()) body += ",\"data\":{\"display_name\":\"" + json_escape(gbk_to_utf8(wantNick)) + "\"}";
        body += "}";
    } else {
        path = "auth/v1/token?grant_type=password";
        body = "{\"email\":\"" + json_escape(email) + "\",\"password\":\"" + json_escape(pwd) + "\"";
        if (!wantNick.empty()) body += ",\"data\":{\"display_name\":\"" + json_escape(gbk_to_utf8(wantNick)) + "\"}";
        body += "}";
    }

    int st = 0; string resp;
    if (!sb_request("POST", path, body, "", "", &st, &resp)) { *out_err = "network unreachable"; return false; }
    if (st != 200) {
        string m = json_get_string(resp, "msg");
        if (m.empty()) m = json_get_string(resp, "message");
        if (m.empty()) m = json_get_string(resp, "error_description");
        if (m.empty()) m = "HTTP " + to_string(st);
        *out_err = m;
        return false;
    }
    string tok = json_get_string(resp, "access_token");
    if (tok.empty()) { *out_err = "no access_token (check Auth settings)"; return false; }

    size_t up = resp.find("\"user\"");
    string uid = (up == string::npos) ? "" : json_get_string(resp, "id", up);
    if (uid.empty()) { *out_err = "no user id in response"; return false; }

    string nick = wantNick;
    string dn = json_get_string(resp, "display_name");
    if (!dn.empty()) nick = utf8_to_gbk(dn);
    if (nick.empty()) { size_t at = email.find('@'); nick = (at == string::npos) ? email : email.substr(0, at); }

    *out_nick = nick; *out_token = tok; *out_uid = uid;
    return true;
}

static void sb_bind_account(const string& nick, const string& uid, const string& token) {
    lock_guard<mutex> g(g_sb_acc_mu);
    SbAccount a; a.uid = uid; a.token = token; a.nick = nick;
    g_sb_accounts[nick] = a;
    add_log("[Supabase] account bound: " + nick + " (" + uid + ")", RGB(0, 120, 200));
}

static void sb_unbind_account(const string& nick) {
    lock_guard<mutex> g(g_sb_acc_mu);
    g_sb_accounts.erase(nick);
}

static string sb_token_of(const string& nick) {
    lock_guard<mutex> g(g_sb_acc_mu);
    auto it = g_sb_accounts.find(nick);
    return (it == g_sb_accounts.end()) ? "" : it->second.token;
}

static string sb_json_message(const string& room, const string& clientId, long long seq,
                             const string& uid, const string& nick, const string& text) {
    return string("{\"room_id\":\"") + json_escape(room) + "\",\"client_id\":\"" + json_escape(clientId) +
           "\",\"seq\":" + to_string(seq) + ",\"sender_id\":\"" + uid + "\",\"nickname\":\"" +
           json_escape(nick) + "\",\"body\":\"" + json_escape(text) + "\",\"kind\":\"text\"}";
}

// Queue one chat message for the background writer. Silent no-op for local-only users.
static void sb_enqueue_message(const string& nick, const string& room, const string& text) {
    if (!g_sb_enabled) return;
    SbAccount acc; bool has = false;
    { lock_guard<mutex> g(g_sb_acc_mu);
      auto it = g_sb_accounts.find(nick); if (it != g_sb_accounts.end()) { acc = it->second; has = true; } }
    if (!has) return;
    long long seq = (long long)time(0) * 1000 + ((++g_sb_seq_counter) % 1000);
    string j = sb_json_message(gbk_to_utf8(room), acc.uid, seq, acc.uid, gbk_to_utf8(nick), gbk_to_utf8(text));
    { lock_guard<mutex> g(g_sb_pending_mu); g_sb_pending[acc.uid].push_back(j); }

}

static void sb_persist_pending() {
    ofstream ofs("pending_msgs.dat", ios::trunc);
    if (!ofs.is_open()) return;
    lock_guard<mutex> g(g_sb_pending_mu);
    for (auto& kv : g_sb_pending)
        for (size_t i = 0; i < kv.second.size(); ++i)
            ofs << kv.first << "\t" << kv.second[i] << "\n";
}

static void sb_load_pending() {
    ifstream ifs("pending_msgs.dat");
    if (!ifs.is_open()) return;
    string line;
    lock_guard<mutex> g(g_sb_pending_mu);
    while (getline(ifs, line)) {
        if (line.size() < 3) continue;
        size_t tab = line.find('\t');
        if (tab == string::npos) continue;
        string uid = line.substr(0, tab);
        string j = line.substr(tab + 1);
        if (uid.empty() || j.empty()) continue;
        g_sb_pending[uid].push_back(j);
    }
}

static void sb_flush_once() {
    if (!g_sb_enabled) return;
    string uid, bearer; vector<string> batch;
    {
        lock_guard<mutex> g(g_sb_pending_mu);
        for (auto& kv : g_sb_pending) {
            if (kv.second.empty()) continue;
            uid = kv.first;
            int n = (int)kv.second.size(); if (n > 50) n = 50;
            batch.assign(kv.second.begin(), kv.second.begin() + n);
            break;
        }
    }
    if (batch.empty()) return;
    { lock_guard<mutex> g(g_sb_acc_mu);
      for (auto& kv : g_sb_accounts) if (kv.second.uid == uid) { bearer = kv.second.token; break; } }
    if (bearer.empty()) { return; }   // account gone; keep the queue

    string arr = "[";
    for (size_t i = 0; i < batch.size(); ++i) { if (i) arr += ","; arr += batch[i]; }
    arr += "]";

    int st = 0; string resp;
    bool ok = sb_request("POST", "rest/v1/messages?on_conflict=client_id,seq", arr, bearer,
                         "resolution=ignore-duplicates,return=minimal", &st, &resp);
    if (!(ok && st >= 200 && st < 300)) {
        string r = resp; if (r.size() > 160) r = r.substr(0, 160);
        add_log("[Supabase] flush failed st=" + to_string(st) + " ok=" + (ok ? "1" : "0") + " resp=" + r, RGB(200, 120, 0));
    }
    if (ok && st >= 200 && st < 300) {
        lock_guard<mutex> g(g_sb_pending_mu);
        auto it = g_sb_pending.find(uid);
        if (it != g_sb_pending.end()) {
            it->second.erase(it->second.begin(), it->second.begin() + (int)batch.size());
            if (it->second.empty()) g_sb_pending.erase(it);
        }
    } else {
        static DWORD last_dump = 0; DWORD now = GetTickCount();
        if (now - last_dump > 5000) { last_dump = now; sb_persist_pending(); }
    }
}

static void sb_flush_loop() {
    while (g_sb_run) { Sleep(200); sb_flush_once(); }
}

static void sb_keepalive_loop() {
    int last_state = -1;   // -1 还未知 / 0 异常 / 1 正常
    while (g_sb_run) {
        if (!g_sb_enabled) { Sleep(300000); continue; }
        DWORD t0 = GetTickCount();
        int st = 0; string bd;
        bool ok = sb_request("GET", "rest/v1/messages?select=id&limit=1", "", "", "", &st, &bd);
        int ms = (int)(GetTickCount() - t0);
        int state = (ok && st >= 200 && st < 300) ? 1 : 0;
        // v8.9.6: 云端健康只在“状态变化”时记一行，不每 5 分钟刷屏
        if (state != last_state) {
            last_state = state;
            if (state == 1) add_log("[云端] 正常 · HTTP 200 / " + to_string(ms) + "ms", RGB(0, 140, 0));
            else add_log("[云端] 异常 · " + (ok ? ("HTTP " + to_string(st) + "，检查 apikey 或表权限")
                                               : string("连不上，检查网络，或在 Supabase 控制台看项目是否被暂停")),
                         RGB(220, 120, 0));
        }
        Sleep(300000);   // 5 min
    }
}

static void sb_init() {
    sb_load_config();
    if (!g_sb_enabled) return;
    g_sb_session = _WinHttpOpen(L"lanchat-server/9.0.2", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!g_sb_session) { add_log("[Supabase] WinHttpOpen failed", RGB(180, 0, 0)); g_sb_enabled = false; return; }
    DWORD dwProtocols = 0x00000800 | 0x00000200 | 0x00000080;
    _WinHttpSetOption(g_sb_session, WINHTTP_OPTION_SECURE_PROTOCOLS, &dwProtocols, sizeof(dwProtocols));
    _WinHttpSetTimeouts(g_sb_session, 2000, 2000, 10000, 10000);
    sb_load_pending();
    if (!g_sb_threads) {
        g_sb_threads = true;
        thread(sb_flush_loop).detach();
        thread(sb_keepalive_loop).detach();
    }
}

// Last N messages of a room, as PostgREST JSON (caller converts to GBK).
static string sb_history(const string& room, const string& beforeId, const string& bearer) {
    if (!g_sb_enabled || bearer.empty()) return "[]";
    string path = "rest/v1/messages?room_id=eq." + url_encode(gbk_to_utf8(room)) +
                  "&select=id,client_id,seq,nickname,body,kind,created_at&order=id.desc&limit=50";
    if (!beforeId.empty()) path += "&id=lt." + beforeId;
    int st = 0; string bd;
    if (!sb_request("GET", path, "", bearer, "", &st, &bd)) return "[]";
    if (st < 200 || st >= 300) return "[]";
    return bd;
}
static string sb_hist_lines(const string& js) {
    string out; size_t pos = 0;
    while (true) {
        size_t np = js.find("\"nickname\"", pos);
        if (np == string::npos) break;
        string nick = json_get_string(js, "nickname", np);
        string body = json_get_string(js, "body", np);
        string id;
        size_t idp = js.rfind("\"id\"", np);
        if (idp != string::npos) {
            size_t c = js.find(':', idp);
            if (c != string::npos) {
                size_t d = c + 1;
                while (d < js.size() && (js[d] < '0' || js[d] > '9')) ++d;
                size_t e = d;
                while (e < js.size() && js[e] >= '0' && js[e] <= '9') ++e;
                id = js.substr(d, e - d);
            }
        }
        out += id; out += '\x1F'; out += nick; out += '\x1F'; out += body; out += '\x1E';
        pos = np + 10;
    }
    return out;
}
// ==================== end Supabase bridge ====================
// ==================== v8.9.2 配置持久化（server_config.ini） ====================
static string cfg_path() { return "server_config.ini"; }

static string cfg_read(const string& key) {
    ifstream ifs(cfg_path().c_str());
    if (!ifs.is_open()) return "";
    string line;
    while (getline(ifs, line)) {
        if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
        size_t eq = line.find('=');
        if (eq == string::npos) continue;
        string k = line.substr(0, eq);
        size_t a = k.find_first_not_of(" \t"); if (a == string::npos) continue; k = k.substr(a);
        size_t b = k.find_last_not_of(" \t"); if (b != string::npos) k = k.substr(0, b + 1);
        if (k != key) continue;
        string v = line.substr(eq + 1);
        size_t va = v.find_first_not_of(" \t");
        return (va == string::npos) ? "" : v.substr(va);
    }
    return "";
}

static void cfg_write(const string& key, const string& val) {
    vector<string> lines; bool done = false;
    ifstream ifs(cfg_path().c_str());
    if (ifs.is_open()) {
        string line;
        while (getline(ifs, line)) {
            if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
            size_t eq = line.find('=');
            string k = (eq == string::npos) ? "" : line.substr(0, eq);
            size_t a = k.find_first_not_of(" \t");
            string kk = (a == string::npos) ? "" : k.substr(a);
            size_t b = kk.find_last_not_of(" \t"); if (b != string::npos) kk = kk.substr(0, b + 1);
            if (eq != string::npos && kk == key) { lines.push_back(key + "=" + val); done = true; }
            else lines.push_back(line);
        }
    }
    if (!done) lines.push_back(key + "=" + val);
    ofstream ofs(cfg_path().c_str(), ios::trunc);
    for (size_t i = 0; i < lines.size(); i++) ofs << lines[i] << "\n";
}

static string rooms_to_str() {
    string s;
    for (map<string, RoomInfo>::iterator it = rooms_map.begin(); it != rooms_map.end(); ++it) {
        if (it->first == "大厅") continue;
        if (!s.empty()) s += "|";
        s += it->second.name + ":" + (it->second.is_private ? "1" : "0") + ":" + it->second.password;
    }
    return s;
}

static void rooms_from_str(const string& s) {
    if (s.empty()) return;
    size_t p = 0;
    while (p < s.size()) {
        size_t q = s.find('|', p); if (q == string::npos) q = s.size();
        string item = s.substr(p, q - p); p = q + 1;
        size_t c1 = item.find(':'), c2 = (c1 == string::npos) ? string::npos : item.find(':', c1 + 1);
        if (c1 == string::npos || c2 == string::npos) continue;
        string n = item.substr(0, c1), pv = item.substr(c1 + 1, c2 - c1 - 1), pw = item.substr(c2 + 1);
        if (n.empty() || rooms_map.find(n) != rooms_map.end()) continue;
        rooms_map[n] = {n, pv == "1", pw};
    }
}

static void load_server_config() {
    string p = cfg_read("srv_port");
    if (!p.empty()) { int v = atoi(p.c_str()); if (v >= 1024 && v <= 65535) g_pref_port = v; }
    string pe = cfg_read("srv_pwd_enabled");
    string pw = cfg_read("srv_password");
    if (pe == "1" && !pw.empty()) { password_enabled = true; server_password = pw; }
    rooms_from_str(cfg_read("srv_rooms"));
    string srv_name = cfg_read("srv_name");
    if (!srv_name.empty()) g_server_tag = srv_name;
    string mu = cfg_read("max_upload_mb");
    if (!mu.empty()) { long long v = _atoi64(mu.c_str()); if (v >= 0) g_max_upload_mb = v; }
    string hm = cfg_read("ai_hard_model");
    if (!hm.empty()) g_ai_hard_model = hm;   // 恶魔轮盘赌困难人机模型；空则复用 g_ai_model
}

static void save_server_config() {
    cfg_write("srv_port", to_string(g_pref_port));
    cfg_write("srv_pwd_enabled", password_enabled ? "1" : "0");
    cfg_write("srv_password", password_enabled ? server_password : "");
    cfg_write("srv_rooms", rooms_to_str());
    cfg_write("max_upload_mb", to_string(g_max_upload_mb));
}

// v8.9.8: AI key 三级回退：server_config.ini 的 ai_key= > 内嵌 XOR 密文解密 > 空。
// 去敏源码编译出的 exe（AI_KEY_LEN=0）也能通过 ini 配置 key；轮换 key 不改源码、不重编。
// 注意：save_server_config 只写 srv_* 键，不会把解密后的 key 明文回写 ini。
static void ai_key_load() {
    string ini_key = cfg_read("ai_key");
    size_t a = ini_key.find_first_not_of(" \t\r\n\"'");
    if (a != string::npos) {
        size_t b = ini_key.find_last_not_of(" \t\r\n\"'");
        ini_key = ini_key.substr(a, b - a + 1);
    }
    if (!ini_key.empty()) {
        g_ai_api_key = ini_key;
        add_log("[AI] 已从 server_config.ini 加载 ai_key", RGB(0, 140, 0));
        return;
    }
    decrypt_ai_key();   // 回退内嵌 XOR 密文；去敏构建 AI_KEY_LEN=0 时解密结果为空
    if (!g_ai_api_key.empty()) add_log("[AI] 未配置 ini ai_key，使用内嵌密钥(XOR)", RGB(0, 140, 0));
}
void handle_client(SOCKET s) {
    ConnGuard cg(s);   // v8.9.5: 线程计数 + 返回时清理该 socket 的发送锁
    VerGuard vg_ver(s); // v8.9.6: 连接结束时清掉协议版本记录
    int snd_tmo = 2000;
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char*)&snd_tmo, sizeof(snd_tmo));
    int rcv_tmo = 30000;   // v8.9.8: 帧间空闲 30s 唤醒一次，避免半开连接/关服时工作线程永久阻塞
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&rcv_tmo, sizeof(rcv_tmo));
    sockaddr_in client_addr; int addr_len = sizeof(client_addr);
    getpeername(s, (sockaddr*)&client_addr, &addr_len);
    string client_ip = inet_ntoa(client_addr.sin_addr);
    
    { lock_guard<mutex> lock(g_banned_mutex); if (g_banned_ips.find(client_ip) != g_banned_ips.end()) { send_msg(s, "[BANNED]你的IP已被服务器封禁"); Sleep(100); closesocket(s); return; } }
    send_msg(s, LC_TAG_WELCOME);
    string info;
    int info_r = recv_msg(s, info);
    if (info_r <= 0) { closesocket(s); return; }   // 认证前超时/关闭都清理（30s 不发登录即断开）
    
    string nick, password, sb_tok, sb_uid;
    bool acc_mode = false, reg_mode = false;

    if (info.find(LC_TAG_SET_GET) == 0 || info.find(LC_TAG_SET_PUT) == 0) {
        bool put = (info.find(LC_TAG_SET_PUT) == 0);
        string rest = info.substr(9);
        size_t b1 = rest.find('|');
        if (b1 == string::npos) { send_msg(s, "[SET_FAIL]参数不完整"); closesocket(s); return; }
        string rn = rest.substr(0, b1);
        string tail = rest.substr(b1 + 1);
        string rp, payload;
        size_t b2 = tail.find('|');
        if (put) {
            if (b2 == string::npos) { send_msg(s, "[SET_FAIL]参数不完整"); closesocket(s); return; }
            rp = tail.substr(0, b2); payload = tail.substr(b2 + 1);
        } else rp = tail;
        bool ok = false;
        { lock_guard<mutex> lk(g_acc_mutex); auto it = g_accounts.find(rn); if (it != g_accounts.end() && it->second == rp) ok = true; }
        if (!ok) { send_msg(s, "[SET_FAIL]昵称或密码不对"); closesocket(s); return; }
        if (put) {
            // v8.9.5: 设个上限，避免客户端塞一段超长 payload 把 account_settings.dat 和内存撑大
            if (payload.size() > 1024) { send_msg(s, "[SET_FAIL]设置数据超长"); closesocket(s); return; }
            { lock_guard<mutex> lk(g_set_mutex); g_acc_settings[rn] = payload; acc_settings_save(); }
            send_msg(s, LC_TAG_SET_OK);
        } else {
            string v;
            { lock_guard<mutex> lk(g_set_mutex); auto it = g_acc_settings.find(rn); if (it != g_acc_settings.end()) v = it->second; }
            send_msg(s, LC_TAG_SET_DATA + v);
        }
        closesocket(s); return;
    }

    if (info.find(LC_TAG_ACC_REG) == 0 || info.find(LC_TAG_ACC_LOGIN) == 0) {
        reg_mode = (info.find(LC_TAG_ACC_REG) == 0);
        string rest = reg_mode ? info.substr(9) : info.substr(11);
        size_t p = rest.find("|");
        nick = (p == string::npos) ? rest : rest.substr(0, p);
        password = (p == string::npos) ? "" : rest.substr(p + 1);
        acc_mode = true;
    } else if (info.find(LC_TAG_LOGIN) == 0) {
        string rest = info.substr(7);
        size_t sep = rest.find("|");
        size_t sep2 = (sep == string::npos) ? string::npos : rest.find("|", sep + 1);
        string email = (sep == string::npos) ? rest : rest.substr(0, sep);
        string pwd   = (sep == string::npos) ? ""   : rest.substr(sep + 1, (sep2 == string::npos) ? string::npos : sep2 - sep - 1);
        if (sep2 != string::npos) password = rest.substr(sep2 + 1);
        string err;
        if (!sb_auth("login", email, pwd, "", &nick, &sb_tok, &sb_uid, &err)) {
            send_msg(s, LC_TAG_AUTH_FAIL + utf8_to_gbk(err)); closesocket(s); return;
        }
    } else if (info.find(LC_TAG_REGISTER) == 0) {
        string rest = info.substr(10);
        size_t s1 = rest.find("|");
        size_t s2 = (s1 == string::npos) ? string::npos : rest.find("|", s1 + 1);
        string email = (s1 == string::npos) ? rest : rest.substr(0, s1);
        string pwd = (s1 == string::npos) ? "" : rest.substr(s1 + 1, (s2 == string::npos) ? string::npos : s2 - s1 - 1);
        size_t s3 = (s2 == string::npos) ? string::npos : rest.find("|", s2 + 1);
        string wantNick = (s2 == string::npos) ? "" : rest.substr(s2 + 1, (s3 == string::npos) ? string::npos : s3 - s2 - 1);
        if (s3 != string::npos) password = rest.substr(s3 + 1);
        string err;
        if (!sb_auth("signup", email, pwd, wantNick, &nick, &sb_tok, &sb_uid, &err)) {
            send_msg(s, LC_TAG_AUTH_FAIL + utf8_to_gbk(err)); closesocket(s); return;
        }
    } else {
        size_t p1 = info.find("|");
        if (p1 != string::npos) { size_t p2 = info.find("|", p1 + 1); if (p2 != string::npos) { nick = info.substr(p1 + 1, p2 - p1 - 1); password = info.substr(p2 + 1); } else nick = info.substr(p1 + 1); } else nick = info;
    }
    
    if (nick.empty()) { send_msg(s, "[AUTH_FAIL]昵称不能为空"); closesocket(s); return; }
    if (sb_tok.empty() && password_enabled && password != server_password) { send_msg(s, "[AUTH_FAIL]服务器密码错误"); closesocket(s); return; }

    // 账号注册 / 登录（本地账号，不需要邮箱）
    if (acc_mode) {
        bool exists = false; string stored;
        { lock_guard<mutex> lock(g_acc_mutex); auto it = g_accounts.find(nick); if (it != g_accounts.end()) { exists = true; stored = it->second; } }
        if (reg_mode) {
            if (exists) { send_msg(s, "[AUTH_FAIL]这个昵称已经注册过了，直接登录就行"); closesocket(s); return; }
            if (nick.length() < 2 || nick.length() > 20) { send_msg(s, "[AUTH_FAIL]昵称需要 2 - 20 个字"); closesocket(s); return; }
            if (password.length() < 3) { send_msg(s, "[AUTH_FAIL]密码至少 3 位"); closesocket(s); return; }
            { lock_guard<mutex> lock(g_acc_mutex); g_accounts[nick] = password; accounts_save(); }
            add_log("新账号注册: " + nick, RGB(0, 150, 0));
        } else {
            if (!exists || stored != password) { send_msg(s, "[AUTH_FAIL]昵称或密码不对"); closesocket(s); return; }
        }
    } else {
        bool exists = false; string stored;
        { lock_guard<mutex> lock(g_acc_mutex); auto it = g_accounts.find(nick); if (it != g_accounts.end()) { exists = true; stored = it->second; } }
        if (exists && stored != password) { send_msg(s, "[AUTH_FAIL]这个昵称已注册，请用注册密码登录"); closesocket(s); return; }
    }
    if (acc_mode) {
        // 主界面的登录 / 注册只校验账号，不占用昵称，随后由客户端正式进入
        send_msg(s, LC_TAG_AUTH_OK + nick);
        Sleep(60);
        closesocket(s);
        return;
    }
    // v8.9.8: 容量检查与 clients/users 入表必须在同一 clients_mutex 临界区原子完成。
    // 旧实现锁内只判定、锁外(sb_bind/send AUTH_OK 之后)才 push，中间 TOCTOU 窗口在高并发下会突破 MAX_CLIENTS。
    // 锁内只做内存判定与入表；send/closesocket/add_log/broadcast 一律移到锁外，避免锁内网络阻塞拖垮退出清理与 UI 刷新。
    int login_action = 0;   // 0=放行 1=满员 2=同名拒绝 3=接管旧连接
    SOCKET takeover_sock = INVALID_SOCKET;
    {
        lock_guard<mutex> lock(clients_mutex);
        if ((int)clients.size() >= MAX_CLIENTS) {
            login_action = 1;
        } else {
            for (SOCKET c : clients) {
                auto it = users.find(c);
                if (it != users.end() && it->second.nickname == nick) {
                    bool takeover = false;
                    { lock_guard<mutex> lk(g_pending_mutex); takeover = (g_pending_return.find(nick) != g_pending_return.end()); }
                    if (takeover) {
                        takeover_sock = c; login_action = 3;
                        // 接管：锁内先把旧连接从在线表摘除（旧 handle_client 退出清理 erase 幂等），再入新连接，净计数不变
                        clients.erase(remove(clients.begin(), clients.end(), c), clients.end());
                        users.erase(c);
                    } else { login_action = 2; }
                    break;
                }
            }
        }
        // 放行（含接管）：原子预留名额并入表，杜绝检查/入表窗口
        if (login_action == 0 || login_action == 3) {
            clients.push_back(s);
            users[s] = {nick, "大厅", client_ip, false, time(0), time(0), 0, 0};
        }
    }
    if (login_action == 1) { send_msg(s, "[AUTH_FAIL]服务器在线人数已满，请稍后再试"); closesocket(s); return; }
    if (login_action == 2) { send_msg(s, "[AUTH_FAIL]该昵称已在线"); closesocket(s); return; }
    if (login_action == 3 && takeover_sock != INVALID_SOCKET) closesocket(takeover_sock);   // 更新重连：掐掉旧连接让新连接接管

    if (!sb_tok.empty()) sb_bind_account(nick, sb_uid, sb_tok);
    send_msg(s, LC_TAG_AUTH_OK + nick);
    add_log("用户登录: " + nick + " (" + client_ip + ")", RGB(0, 150, 0));
    {
        bool back = false; string oldroom;
        { lock_guard<mutex> lock(g_pending_mutex); auto it = g_pending_return.find(nick);
          if (it != g_pending_return.end()) { if (time(0) - it->second.when < 300) { back = true; oldroom = it->second.room; } g_pending_return.erase(it); } }
        if (back) {
            if (!oldroom.empty() && oldroom != "大厅") { lock_guard<mutex> lock(clients_mutex); users[s].room = oldroom; }
            send_msg(s, "[系统] 更新完成，已恢复到上次的房间");
            broadcast_all("[系统] " + nick + " 更新完成，已回来");
        }
    }
    broadcast_room_list(); broadcast_user_list();
    send_msg(s, "[系统] 欢迎 " + nick + "！");
    broadcast_room("[系统] " + nick + " 加入大厅", "大厅", s);
    PostMessageA(g_hwnd, WM_COMMAND, 1008, 0);
    
    while (server_running) {
        string msg;
        int msg_r = recv_msg(s, msg);
        if (msg_r == 0) break;      // 对端关闭/连接错误：走退出清理
        if (msg_r < 0) continue;     // 帧间空闲超时：继续等，while(server_running) 兜底关服退出

        // v8.9.6: 版本握手，客户端登录成功后立刻发一行 [HELLO]8.9.6
        // 放在计数之前，免得把握手算进“发言数”。
        // 老服务端没有这个分支，会把它当未知标签吞进自己的日志，不会广播出去。
        if (msg.find(LC_TAG_HELLO) == 0) {
            string v = msg.substr(7);
            size_t sp = v.find_first_of(" \t\r\n");
            if (sp != string::npos) v = v.substr(0, sp);
            if (!v.empty()) conn_ver_set(s, v);
            send_msg(s, LC_TAG_HELLO_OK + string(MY_VERSION) + "|" + to_string(LC_PROTOCOL_VERSION));
            continue;
        }

        { lock_guard<mutex> lock(clients_mutex); auto it = users.find(s); if (it != users.end()) { it->second.last_active = time(0); it->second.message_count++; } }
        
        if (msg == LC_TAG_PING) { { lock_guard<mutex> lock(clients_mutex); auto pit = users.find(s); if (pit != users.end()) pit->second.last_active = time(0); } send_msg(s, LC_TAG_PONG); continue; }
        if (msg == LC_TAG_PONG) continue;

        // 客户端上报自己的 UDP 召回端口
        if (msg.find(LC_TAG_UDP) == 0) {
            int up = atoi(msg.substr(5).c_str());
            lock_guard<mutex> lock(clients_mutex);
            auto it = users.find(s);
            if (it != users.end()) it->second.udp_port = up;
            continue;
        }
        // 客户端告知：我要重启更新了
        if (msg.find(LC_TAG_UPDATE_RESTART) == 0) {
            string rm;
            { lock_guard<mutex> lock(clients_mutex); auto it = users.find(s); if (it != users.end()) rm = it->second.room; }
            { lock_guard<mutex> lock(g_pending_mutex); g_pending_return[nick] = {rm, time(0)}; }
            broadcast_all("[系统] " + nick + " 正在更新客户端，马上自动回来");
            continue;
        }

        if (msg.find(LC_TAG_UNBIND) == 0) {
            sb_unbind_account(nick);
            send_msg(s, LC_TAG_UNBIND_OK);
            continue;
        }

        if (msg.find(LC_TAG_BIND) == 0 || msg.find(LC_TAG_BINDREG) == 0) {
            bool isReg = (msg.find(LC_TAG_BINDREG) == 0);
            string rest = msg.substr(isReg ? 9 : 6);
            size_t s1 = rest.find("|");
            size_t s2 = (s1 == string::npos) ? string::npos : rest.find("|", s1 + 1);
            string email = (s1 == string::npos) ? rest : rest.substr(0, s1);
            string pwd = (s1 == string::npos) ? "" : rest.substr(s1 + 1, (s2 == string::npos) ? string::npos : s2 - s1 - 1);
            string want = (s2 == string::npos) ? "" : rest.substr(s2 + 1);
            string dn, tok, uid, err;
            bool ok = isReg ? sb_auth("signup", email, pwd, want, &dn, &tok, &uid, &err)
                            : sb_auth("login", email, pwd, "", &dn, &tok, &uid, &err);
            if (ok) { sb_bind_account(nick, uid, tok); send_msg(s, LC_TAG_BIND_OK + (dn.empty() ? nick : dn)); }
            else send_msg(s, LC_TAG_BIND_FAIL + utf8_to_gbk(err));
            continue;
        }

        if (msg.find(LC_TAG_HIST_REQ) == 0) {
            string rest = msg.substr(10);
            size_t sep = rest.find("|");
            string hroom = (sep == string::npos) ? rest : rest.substr(0, sep);
            string beforeId = (sep == string::npos) ? "" : rest.substr(sep + 1);
            string tok = sb_token_of(nick);
            string data = sb_history(hroom.empty() ? "大厅" : hroom, beforeId, tok);
            send_msg(s, LC_TAG_HIST_DATA + utf8_to_gbk(sb_hist_lines(data)));
            continue;
        }
        
        if (msg.find("[GAME_") == 0 || msg.find("[RT_") == 0) { game_handle(s, nick, msg); continue; }

        if (msg.find("[WATCH_") == 0) { watch_handle(s, nick, msg); continue; }

        if (msg.find(LC_TAG_AI_STOP) == 0) { lock_guard<mutex> lock(g_ai_stop_mutex); g_ai_stop[nick] = true; continue; }
        if (msg.find(LC_TAG_AI_REQ) == 0) {
            string question = msg.substr(8); string nick_copy = nick; SOCKET s_copy = s;
            thread([s_copy, question, nick_copy]() { ask_ai_with_context(question, nick_copy, s_copy); }).detach(); continue;
        }
        if (msg == LC_TAG_AI_CLEAR) { lock_guard<mutex> lock(g_ai_ctx_mutex); g_ai_contexts[nick].history.clear(); send_msg(s, "[AI_RESP][对话已清空]"); continue; }
        
        if (msg.find(LC_TAG_RECALL) == 0) {
            string msg_id = msg.substr(8); lock_guard<mutex> lock(g_msg_mutex); auto it = g_msg_records.find(msg_id);
            if (it != g_msg_records.end()) {
                if (it->second.sender == s) { broadcast_room(LC_TAG_RECALLED + msg_id, it->second.room); broadcast_room("[系统] " + nick + " 撤回了一条消息", it->second.room); g_msg_records.erase(it); }
                else send_msg(s, "[系统] 不能撤回别人的消息");
            } else send_msg(s, "[系统] 消息不存在或已过期");
            continue;
        }
        
        // v8.9.9 消息编辑：[EDIT]msg_id|新内容，仅本人、2 分钟内；广播 [EDITED]
        if (msg.find(LC_TAG_EDIT) == 0) {
            string rest = msg.substr(6);
            size_t bar = rest.find('|');
            if (bar == string::npos) { send_msg(s, "[系统] 编辑格式错误"); continue; }
            string edit_id = rest.substr(0, bar);
            string edit_text = rest.substr(bar + 1);
            if (edit_text.empty() || edit_text.size() > 4000) { send_msg(s, "[系统] 编辑内容为空或过长"); continue; }
            lock_guard<mutex> lock(g_msg_mutex);
            auto eit = g_msg_records.find(edit_id);
            if (eit == g_msg_records.end()) { send_msg(s, "[系统] 消息不存在或已过期"); continue; }
            if (eit->second.sender != s) { send_msg(s, "[系统] 只能编辑自己发送的消息"); continue; }
            if (time(0) - eit->second.send_time > 120) { send_msg(s, "[系统] 超过 2 分钟，不能编辑"); continue; }
            eit->second.content = edit_text;
            broadcast_room(LC_TAG_EDITED + edit_id + "|" + edit_text, eit->second.room);
            continue;
        }

        if (msg.find(LC_TAG_JOINROOM) == 0) {
            size_t p = msg.find("|"); string room, pwd;
            if (p != string::npos) { room = msg.substr(10, p - 10); pwd = msg.substr(p + 1); } else room = msg.substr(10);
            auto rit = rooms_map.find(room);
            if (rit != rooms_map.end()) {
                if (rit->second.is_private && rit->second.password != pwd) { send_msg(s, "[JOIN_FAIL]密码错误"); continue; }
                string old;
                { lock_guard<mutex> lock(clients_mutex); auto it = users.find(s); if (it == users.end()) break; old = it->second.room; it->second.room = room; }
                broadcast_room("[系统] " + nick + " 离开", old); broadcast_room("[系统] " + nick + " 加入", room); send_msg(s, "[SYSTEM] 已切换: " + room);
                PostMessageA(g_hwnd, WM_COMMAND, 1008, 0); broadcast_user_list();
            } else send_msg(s, "[JOIN_FAIL]房间不存在");
            continue;
        }
        
        if (msg.find(LC_TAG_UPLOAD_START) == 0) {
            string rest = msg.substr(14); size_t p1 = rest.find("|"), p2 = rest.find("|", p1 + 1);
            if (p1 != string::npos && p2 != string::npos) {
                string file_id = rest.substr(0, p1); string filename = rest.substr(p1 + 1, p2 - p1 - 1); long long total = _atoi64(rest.substr(p2 + 1).c_str());
                if (g_max_upload_mb > 0 && total > g_max_upload_mb * 1024LL * 1024LL) { send_msg(s, LC_TAG_UPLOAD_NACK + file_id + "|too_large"); continue; }
                string save_path = srv_unique_media_path(filename);
                string part_path = save_path + ".part";
                unique_ptr<ofstream> out(new ofstream(part_path.c_str(), ios::binary | ios::trunc));
                if (!out->is_open()) { send_msg(s, LC_TAG_UPLOAD_NACK + file_id + "|disk_error"); continue; }
                UploadSession sess;
                sess.file_id = file_id; sess.filename = filename; sess.total_size = total; sess.received = 0; sess.next_pct = 5; sess.room = "大厅"; { lock_guard<mutex> ulock(clients_mutex); auto uit = users.find(s); if (uit != users.end()) sess.room = uit->second.room; } sess.sender_nick = nick; sess.last_active = time(0); sess.save_path = save_path; sess.part_path = part_path; sess.out = move(out);
                { lock_guard<mutex> lock(g_uploads_mutex); g_uploads[file_id] = move(sess); }
                send_msg(s, LC_TAG_UPLOAD_ACK + file_id + "|0");
            }
            continue;
        }
        if (msg.find(LC_TAG_UPLOAD_QUERY) == 0) {
            string file_id = msg.substr(14);
            lock_guard<mutex> lock(g_uploads_mutex);
            auto it = g_uploads.find(file_id);
            if (it != g_uploads.end()) send_msg(s, LC_TAG_UPLOAD_ACK + file_id + "|" + to_string(it->second.received));
            else send_msg(s, LC_TAG_UPLOAD_NACK + file_id);
            continue;
        }
        if (msg.find(LC_TAG_UPLOAD_CHUNK) == 0) {
            size_t nl = msg.find("\n");
            if (nl != string::npos) {
                string header = msg.substr(0, nl); string data = msg.substr(nl + 1);
                size_t p1 = header.find("|", 14), p2 = header.find("|", p1 + 1);
                if (p1 != string::npos && p2 != string::npos) {
                    string file_id = header.substr(14, p1 - 14); int chunk_idx = atoi(header.substr(p1 + 1, p2 - p1 - 1).c_str()); long long data_len = _atoi64(header.substr(p2 + 1).c_str());
                    lock_guard<mutex> lock(g_uploads_mutex); auto it = g_uploads.find(file_id);
                    if (it != g_uploads.end() && data.length() == (size_t)data_len && it->second.out) {
                        long long offset = (long long)chunk_idx * 65536;
                        if (offset + data_len <= it->second.total_size) {
                            bool dup = it->second.received_chunks.count(chunk_idx) > 0;
                            it->second.out->seekp(offset);
                            it->second.out->write(data.c_str(), data_len);
                            if (!dup) { it->second.received_chunks.insert(chunk_idx); it->second.received += data_len; }
                            it->second.last_active = time(0);
                            int pct = (int)(it->second.received * 100 / (it->second.total_size ? it->second.total_size : 1));
                            if (pct >= it->second.next_pct) { it->second.next_pct = ((pct / 5) + 1) * 5; send_msg(s, LC_TAG_UPLOAD_PROGRESS + file_id + "|" + to_string(it->second.received)); }
                        }
                    }
                }
            }
            continue;
        }
        if (msg.find(LC_TAG_UPLOAD_END) == 0) {
            string file_id = msg.substr(12);
            string fn, room, sender, save_path, part_path; long long total = 0; bool complete = false;
            {
                lock_guard<mutex> lock(g_uploads_mutex); auto it = g_uploads.find(file_id);
                if (it != g_uploads.end()) {
                    fn = it->second.filename; room = it->second.room; sender = it->second.sender_nick;
                    total = it->second.total_size; save_path = it->second.save_path; part_path = it->second.part_path;
                    if (it->second.out) { it->second.out->close(); it->second.out.reset(); }
                    ifstream chk(part_path.c_str(), ios::binary | ios::ate); streamoff psz = chk.tellg(); chk.close();
                    if (psz == (streamoff)total) complete = true;
                    g_uploads.erase(it);
                }
            }
            if (!fn.empty() && complete) {
                if (rename(part_path.c_str(), save_path.c_str()) != 0) {
                    add_log("上传完成但重命名失败，保留临时文件: " + fn, RGB(200, 120, 0));
                    send_msg(s, "[系统] 文件上传完成但落盘异常: " + fn);
                } else {
                    thread([=]() { dispatch_room_file(room, fn, total, save_path, s, sender); }).detach();
                    send_msg(s, "[系统] 文件上传完成: " + fn);
                    add_log_media(sender, fn, total, save_path, room);
                }
            } else if (!fn.empty()) {
                send_msg(s, "[系统] 文件上传不完整，已保留临时文件: " + fn);
                add_log("上传不完整: " + fn, RGB(200, 120, 0));
            }
            continue;
        }
        // v9.0.2 M3: 客户端断线重连后查询下行续传偏移，服务器按上报 offset 定向续发
        if (msg.find(LC_TAG_DL_QUERY) == 0) {
            string rest = msg.substr(10); size_t p = rest.find("|");
            string fid = (p == string::npos) ? rest : rest.substr(0, p);
            long long off = (p == string::npos) ? 0 : _atoi64(rest.substr(p + 1).c_str());
            DlFile df; bool found = false;
            { lock_guard<mutex> lk(g_dl_mutex); auto it = g_dl_files.find(fid); if (it != g_dl_files.end()) { df = it->second; it->second.last_active = time(0); found = true; } }
            if (found) {
                send_msg(s, LC_TAG_DL_ACK + fid + "|" + to_string(off));
                thread([s, df, off]() { send_dl_to_socket(s, df.path, df.filename, df.total, df.file_id, off, ""); }).detach();
            } else {
                send_msg(s, LC_TAG_DL_NACK + fid + "|session_expired");
            }
            continue;
        }
        
        bool muted = false; string cr;
        { lock_guard<mutex> lock(clients_mutex); auto it = users.find(s); if (it == users.end()) break; muted = it->second.muted; cr = it->second.room; }
        if (muted) { send_msg(s, "[系统] 你已被禁言！"); continue; }
        
        if (msg.find(LC_TAG_FILE) == 0 || msg.find(LC_TAG_IMAGE) == 0) {
            broadcast_room("[文件] " + nick + " 发送了文件", cr, s);
            broadcast_room(msg, cr, s);
            send_msg(s, "[系统] 文件已发送");
            size_t nl = msg.find('\n');
            if (nl != string::npos) {
                string head = msg.substr(0, nl); string body = msg.substr(nl + 1);
                size_t br = head.find(']'); string h = (br == string::npos) ? head : head.substr(br + 1);
                size_t p1 = h.find('|'); string fn = (p1 == string::npos) ? h : h.substr(0, p1);
                while (!fn.empty() && (fn[0] == ' ' || fn[0] == '\t')) fn.erase(fn.begin());
                if (!fn.empty() && !body.empty()) {
                    string saved = srv_save_media(fn, body);
                    if (!saved.empty()) add_log_media(nick, fn, (long long)body.size(), saved, cr);
                }
            }
            continue;
        }
        
        // ===== v8.9.5 新协议 =====

        // 语音消息：[VOICE]秒|字节\n<wav>，透传时把昵称写进头部
        if (msg.find(LC_TAG_VOICE) == 0) {

            size_t nl = msg.find('\n');
            if (nl != string::npos) {

                string head = msg.substr(7, nl - 7);
                string secs = head.substr(0, head.find('|'));
                string body = msg.substr(nl + 1);
                string out_new = LC_TAG_VOICE + nick + "|" + head + "\n" + body;
                string out_old = "[系统] " + nick + " 发了一条语音（" + secs + " 秒），你的客户端版本不支持播放";
                broadcast_room_mixed(cr, out_new, out_old, s);
                // v9.0.2 S2: 服务器端落盘并在聊天区显示语音气泡（双击播放，S3 内置播放器）
                if (!body.empty()) {
                    string vfn = "voice_" + nick + "_" + to_string((long long)time(0)) + "_" + to_string(rand() % 1000) + ".wav";
                    string vpath = srv_save_media(vfn, body);
                    if (!vpath.empty()) add_log("[语音] " + secs + " 秒", RGB(80, 160, 220), 1, vpath, cr, nick, "", 0);
                }

            }
            continue;

        }

        // 动作消息 /me /roll
        if (msg.find(LC_TAG_EMOTE) == 0) {

            string act = msg.substr(7);
            if (!act.empty()) broadcast_room_mixed(cr, LC_TAG_EMOTE + nick + "|" + act, "* " + nick + " " + act, s);
            continue;

        }

        // 引用回复：[QUOTE]qid|qsender|excerpt|正文
        if (msg.find(LC_TAG_QUOTE) == 0) {

            string rest = msg.substr(7);
            size_t p1 = rest.find('|'); if (p1 == string::npos) continue;
            size_t p2 = rest.find('|', p1 + 1); if (p2 == string::npos) continue;
            size_t p3 = rest.find('|', p2 + 1); if (p3 == string::npos) continue;

            string qid = rest.substr(0, p1), qs = rest.substr(p1 + 1, p2 - p1 - 1), qe = rest.substr(p2 + 1, p3 - p2 - 1), rp = rest.substr(p3 + 1);
            if (rp.empty()) continue;

            string msg_id = to_string(time(0)) + to_string(rand() % 1000);
            { lock_guard<mutex> lock(g_msg_mutex); g_msg_records[msg_id] = {msg_id, s, nick, cr, time(0), rp}; }

            broadcast_room_mixed(cr, LC_TAG_Q + msg_id + "|" + qid + "|" + qs + "|" + qe + "|" + nick + "|" + rp,
                                 "[" + msg_id + "]" + nick + ": 「引用 " + qs + "：" + qe + "」" + rp, s);
            if (conn_is_new(s)) send_msg(s, LC_TAG_ACK + msg_id);
            add_log("[" + cr + "] " + nick + ": " + rp);
            sb_enqueue_message(nick, cr, rp);
            continue;

        }

        // 已读回执：只发给支持 8.9.5 新协议的连接
        if (msg.find(LC_TAG_READ) == 0) {
            vector<SOCKET> rts;
            { lock_guard<mutex> lk(clients_mutex); for (SOCKET c : clients) { auto it = users.find(c); if (it != users.end() && c != s && it->second.room == cr) rts.push_back(c); } }
            for (SOCKET c : rts) if (conn_is_new(c)) send_msg(c, LC_TAG_READ + nick);
            continue;
        }

        // v8.9.6: @所有人，整行高亮；老客户端收到的是普通消息
        if (msg.find("@所有人") == 0) {
            size_t sp3 = msg.find(' ');
            string body = (sp3 == string::npos) ? string("") : msg.substr(sp3 + 1);
            if (body.empty()) { send_msg(s, "[系统] 用法: @所有人 内容"); continue; }
            string all_id = to_string(time(0)) + to_string(rand() % 1000);
            { lock_guard<mutex> lock(g_msg_mutex); g_msg_records[all_id] = {all_id, s, nick, cr, time(0), body}; }
            broadcast_room_mixed(cr, LC_TAG_ATALL + all_id + "|" + nick + "|" + body,
                                 "[" + all_id + "]" + nick + ": @所有人 " + body, s);
            if (conn_is_new(s)) send_msg(s, LC_TAG_ACK + all_id);
            add_log("[" + cr + "] " + nick + " @所有人: " + body);
            sb_enqueue_message(nick, cr, "@所有人 " + body);
            continue;
        }

        if (msg.find("[SYSTEM] 已切换: ") == 0) continue;
        if (msg.find("[") == 0) { add_group_message("系统", msg, false, true, false, RGB(80, 180, 80), ""); continue; }
        
        if (msg.find("/w ") == 0) {
            size_t sp = msg.find(" ", 3);
            if (sp != string::npos) {
                string t = msg.substr(3, sp - 3);
                string ct = msg.substr(sp + 1);
                SOCKET target = INVALID_SOCKET;
                { lock_guard<mutex> plock(clients_mutex); for (SOCKET c : clients) { auto pit = users.find(c); if (pit != users.end() && pit->second.nickname == t) { target = c; break; } } }
                if (target != INVALID_SOCKET) send_msg(target, "[私聊] " + nick + ": " + ct);
                else send_msg(s, "[系统] 用户不在线: " + t);
                send_msg(s, "[Private] 我 -> " + t + ": " + ct);
            } else {
                send_msg(s, "[系统] 用法: /w 昵称 内容");
            }
            continue;
        }
        if (msg.find("@") != string::npos) {
            size_t ap = msg.find("@");
            size_t sp2 = msg.find(" ", ap);
            if (sp2 == string::npos) sp2 = msg.length();
            string t = msg.substr(ap + 1, sp2 - ap - 1);
            if (!t.empty() && t != nick) {
                SOCKET target = INVALID_SOCKET;
                { lock_guard<mutex> alock(clients_mutex); for (SOCKET c : clients) { auto ait = users.find(c); if (ait != users.end() && ait->second.nickname == t) { target = c; break; } } }
                if (target != INVALID_SOCKET) send_msg(target, "[@提醒] " + nick + " 在 " + cr + " @了你: " + msg);
            }
        }        string msg_id = to_string(time(0)) + to_string(rand() % 1000);
        { lock_guard<mutex> lock(g_msg_mutex); g_msg_records[msg_id] = {msg_id, s, nick, cr, time(0), msg}; }
        string display = "[" + msg_id + "]" + nick + ": " + msg;
        broadcast_room(display, cr, s);
        if (conn_is_new(s)) send_msg(s, LC_TAG_ACK + msg_id);
        add_log(msg, g_c_text, 3, "", cr, nick, "", 0);
        sb_enqueue_message(nick, cr, msg);
    }
    
    string ln = nick;
    int left_udp = 0; bool is_update_exit = false;
    { lock_guard<mutex> lock(clients_mutex); auto it = users.find(s); if (it != users.end()) left_udp = it->second.udp_port; }
    { lock_guard<mutex> lock(g_pending_mutex); auto it = g_pending_return.find(ln); if (it != g_pending_return.end() && time(0) - it->second.when < 20) is_update_exit = true; }
    closesocket(s);
    game_on_disconnect(s);
    watch_on_disconnect(s);
    { lock_guard<mutex> lock(clients_mutex); clients.erase(remove(clients.begin(), clients.end(), s), clients.end()); users.erase(s); }
    add_log("用户离开: " + ln, RGB(200, 50, 50));
    if (left_udp > 0 && server_running && !is_update_exit) {
        SOCKET w = socket(AF_INET, SOCK_DGRAM, 0);
        if (w != INVALID_SOCKET) {
            sockaddr_in wa; ZeroMemory(&wa, sizeof(wa));
            wa.sin_family = AF_INET; wa.sin_port = htons((unsigned short)left_udp); wa.sin_addr.s_addr = inet_addr(client_ip.c_str());
            string pk = "LAN_CHAT_RELINK";
            for (int i = 0; i < 3; i++) { sendto(w, pk.c_str(), (int)pk.length(), 0, (sockaddr*)&wa, sizeof(wa)); Sleep(150); }
            closesocket(w);
            add_log("已向 " + ln + " 发送重连召回", RGB(120, 120, 120));
        }
    }
    sb_unbind_account(ln);
    // v8.9.8: 离开不再每个线程同步全量广播，置脏由合并线程统一刷新，避免批量断开风暴
    mark_user_list_dirty();
}

void update_lists() {
    int room_sel = SendMessageA(g_rooms, LB_GETCURSEL, 0, 0);
    int user_sel = SendMessageA(g_users, LB_GETCURSEL, 0, 0);
    SendMessageA(g_users, LB_RESETCONTENT, 0, 0); SendMessageA(g_rooms, LB_RESETCONTENT, 0, 0);
    int user_cnt = 0;
    vector<string> user_rows;
    vector<string> room_rows;
    {
        lock_guard<mutex> lock(clients_mutex);
        for (SOCKET c : clients) {
            auto it = users.find(c);
            if (it == users.end() || it->second.nickname.empty()) continue;
            user_cnt++;
            if (it->second.room != g_srv_chat_room) continue;
            int m = (time(0) - it->second.join_time) / 60; string ts = m < 60 ? to_string(m) + "m" : to_string(m / 60) + "h";
            string marker = it->second.muted ? " [禁言]" : "";
            user_rows.push_back(it->second.nickname + "  [" + it->second.room + "]  " + ts + marker + "  " + it->second.ip);
        }
        for (auto& r : rooms_map) {
            int cnt = 0;
            for (SOCKET c : clients) { auto it = users.find(c); if (it != users.end() && it->second.room == r.first) cnt++; }
            string display = r.first + "  (" + to_string(cnt) + ")";
            if (r.second.is_private) display += " [私密]";
            room_rows.push_back(display);
        }
    }
    for (size_t i = 0; i < user_rows.size(); i++) SendMessageA(g_users, LB_ADDSTRING, 0, (LPARAM)user_rows[i].c_str());
    for (size_t i = 0; i < room_rows.size(); i++) SendMessageA(g_rooms, LB_ADDSTRING, 0, (LPARAM)room_rows[i].c_str());
    if (room_sel >= 0) SendMessageA(g_rooms, LB_SETCURSEL, room_sel, 0);
    if (user_sel >= 0) SendMessageA(g_users, LB_SETCURSEL, user_sel, 0);
    string status = "运行中      在线: " + to_string(user_cnt) + "    房间: " + to_string(room_rows.size()) + "    端口: " + to_string(g_port) + "    IP: " + server_ip;
    SetWindowTextA(g_status, status.c_str());
}

void create_fonts() {
    if (g_font) DeleteObject(g_font);
    if (g_title_font) DeleteObject(g_title_font);
    if (g_small_font) DeleteObject(g_small_font);
    if (g_section_font) DeleteObject(g_section_font);
    int base = current_font_size;
    g_font = CreateFontA(-base, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    g_title_font = CreateFontA(-(base + 2), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    g_small_font = CreateFontA(-(base - 2), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
    g_section_font = CreateFontA(-(base + 1), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑");
}

BOOL CALLBACK SetFontCallback(HWND hChild, LPARAM lp) { SendMessageA(hChild, WM_SETFONT, (WPARAM)g_font, TRUE); return TRUE; }
void refresh_all_fonts() { create_fonts(); if (g_hwnd) EnumChildWindows(g_hwnd, SetFontCallback, 0); InvalidateRect(g_hwnd, NULL, TRUE); }

#define COLOR_ACCENT RGB(45, 104, 235)

static void draw_srv_round(HDC hdc, int x, int y, int w, int h, int r, COLORREF fill, COLORREF border) {
    if (r > w / 2) r = w / 2; if (r > h / 2) r = h / 2;
    HRGN rgn = CreateRoundRectRgn(x, y, x + w + 1, y + h + 1, r * 2, r * 2);
    HBRUSH br = CreateSolidBrush(fill); FillRgn(hdc, rgn, br); DeleteObject(br);
    if (border != CLR_INVALID) {
        HPEN pen = CreatePen(PS_SOLID, 1, border); HPEN op = (HPEN)SelectObject(hdc, pen);
        HBRUSH ob = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        RoundRect(hdc, x, y, x + w, y + h, r * 2, r * 2);
        SelectObject(hdc, op); SelectObject(hdc, ob); DeleteObject(pen);
    }
    DeleteObject(rgn);
}

void draw_srv_button(DRAWITEMSTRUCT* d) {
    int id = d->CtlID;
    bool primary = (id == 1021 || id == 1006 || id == 1007 || id == 1071 || id == 2100 || id == 2120);
    bool danger = (id == 1010);
    bool pressed = (d->itemState & ODS_SELECTED) != 0;
    bool disabled = (d->itemState & ODS_DISABLED) != 0;
    COLORREF bg = primary ? COLOR_ACCENT : RGB(255, 255, 255);
    COLORREF bd = primary ? COLOR_ACCENT : RGB(220, 226, 237);
    COLORREF tx = primary ? RGB(255, 255, 255) : RGB(52, 63, 82);
    if (primary && pressed) bg = RGB(30, 82, 205);
    if (!primary && pressed) { bg = RGB(242, 245, 250); bd = RGB(206, 214, 227); }
    if (danger) { bg = RGB(255, 255, 255); bd = RGB(233, 199, 199); tx = RGB(190, 60, 60); }
    if (disabled) { bg = RGB(246, 248, 251); bd = RGB(228, 232, 240); tx = RGB(160, 168, 180); }
    if (id == 1074 && g_srv_voice_rec) { bg = RGB(214, 64, 64); bd = RGB(214, 64, 64); tx = RGB(255, 255, 255); }
    RECT r = d->rcItem; int bw = r.right - r.left, bh = r.bottom - r.top;
    if (bw <= 0 || bh <= 0) return;
    HBRUSH bgb = CreateSolidBrush(COLOR_PANEL_BG); FillRect(d->hDC, &r, bgb); DeleteObject(bgb);
    draw_srv_round(d->hDC, r.left, r.top, bw, bh, 6, bg, bd);
    char label[128] = {0}; GetWindowTextA(d->hwndItem, label, 128);
    HFONT old = (HFONT)SelectObject(d->hDC, primary ? g_section_font : g_font);
    SetTextColor(d->hDC, tx); SetBkMode(d->hDC, TRANSPARENT);
    RECT tr = r; if (pressed) tr.top += 1;
    DrawTextA(d->hDC, label, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(d->hDC, old);
}

struct SrvRects {
    RECT topBar, logCard, rightCard, bottomCard, logTitle, log, usersTitle, users, roomsTitle, rooms, delRoom, status, chatInput, chatSend, chatEmoji, chatFile, chatMic;
};

static void srv_rects(int w, int h, SrvRects& r) {
    r.topBar = { 12, g_tb_h + 10, w - 12, g_tb_h + 64 };
    int bottom_top = h - 34 - 10 - 178;
    if (bottom_top < 300) bottom_top = 300;
    r.bottomCard = { 12, bottom_top, w - 12, bottom_top + 178 };
    int card_top = r.topBar.bottom + 8;
    int card_bottom = bottom_top - 12;
    int left_w = (w - 36) * 56 / 100;
    r.logCard = { 12, card_top, 12 + left_w, card_bottom };
    r.rightCard = { 12 + left_w + 12, card_top, w - 12, card_bottom };
    r.logTitle = { r.logCard.left + 14, card_top + 10, r.logCard.right - 14, card_top + 36 };
    r.log = { r.logCard.left + 12, card_top + 40, r.logCard.right - 12, card_bottom - 54 };
    r.chatSend = { r.logCard.right - 12 - 100, card_bottom - 44, r.logCard.right - 12, card_bottom - 10 };
    r.chatFile = { r.chatSend.left - 8 - 64, card_bottom - 44, r.chatSend.left - 8, card_bottom - 10 };
    r.chatEmoji = { r.chatFile.left - 8 - 64, card_bottom - 44, r.chatFile.left - 8, card_bottom - 10 };
    r.chatMic = { r.chatEmoji.left - 8 - 64, card_bottom - 44, r.chatEmoji.left - 8, card_bottom - 10 };
    r.chatInput = { r.logCard.left + 12, card_bottom - 44, r.chatMic.left - 10, card_bottom - 10 };
    int rh = card_bottom - card_top;
    int uh = rh * 42 / 100; if (uh < 80) uh = 80;
    r.usersTitle = { r.rightCard.left + 14, card_top + 10, r.rightCard.right - 14, card_top + 36 };
    r.users = { r.rightCard.left + 12, card_top + 40, r.rightCard.right - 12, card_top + 40 + uh };
    r.roomsTitle = { r.rightCard.left + 14, r.users.bottom + 12, r.rightCard.right - 128, r.users.bottom + 40 };
    r.delRoom = { r.rightCard.right - 118, r.users.bottom + 12, r.rightCard.right - 26, r.users.bottom + 40 };
    r.rooms = { r.rightCard.left + 12, r.users.bottom + 42, r.rightCard.right - 12, card_bottom - 12 };
    r.status = { 0, h - 32, w, h };
}

void draw_srv_input_frames(HDC hdc) {
    if (!g_hwnd) return;
    for (HWND ch = GetWindow(g_hwnd, GW_CHILD); ch; ch = GetWindow(ch, GW_HWNDNEXT)) {
        if (GetDlgCtrlID(ch) == 1081 || GetDlgCtrlID(ch) == 1082 || GetDlgCtrlID(ch) == 1083) continue;
        char cls[64] = ""; GetClassNameA(ch, cls, 64);
        if (strcmp(cls, "Edit") != 0 && strcmp(cls, "ListBox") != 0) continue;
        RECT rc; GetWindowRect(ch, &rc); MapWindowPoints(NULL, g_hwnd, (POINT*)&rc, 2);
        int iw = rc.right - rc.left, ih = rc.bottom - rc.top;
        if (iw <= 2 || ih <= 2) continue;
        draw_srv_round(hdc, rc.left - 1, rc.top - 1, iw + 2, ih + 2, 6, RGB(255, 255, 255), RGB(216, 223, 235));
    }
}

void draw_server_cards(HDC hdc, int w, int h) {
    SrvRects r; srv_rects(w, h, r);
    COLORREF border = RGB(228, 232, 241);
    draw_srv_round(hdc, r.topBar.left, r.topBar.top, r.topBar.right - r.topBar.left, r.topBar.bottom - r.topBar.top, 10, COLOR_PANEL_BG, border);
    draw_srv_round(hdc, r.logCard.left, r.logCard.top, r.logCard.right - r.logCard.left, r.logCard.bottom - r.logCard.top, 10, COLOR_PANEL_BG, border);
    draw_srv_round(hdc, r.rightCard.left, r.rightCard.top, r.rightCard.right - r.rightCard.left, r.rightCard.bottom - r.rightCard.top, 10, COLOR_PANEL_BG, border);
    draw_srv_round(hdc, r.bottomCard.left, r.bottomCard.top, r.bottomCard.right - r.bottomCard.left, r.bottomCard.bottom - r.bottomCard.top, 10, COLOR_PANEL_BG, border);
    HBRUSH ab = CreateSolidBrush(COLOR_ACCENT);
    RECT bars[3] = { { r.logTitle.left - 9, r.logTitle.top + 1, r.logTitle.left - 6, r.logTitle.top + 15 },
                     { r.usersTitle.left - 9, r.usersTitle.top + 1, r.usersTitle.left - 6, r.usersTitle.top + 15 },
                     { r.roomsTitle.left - 9, r.roomsTitle.top + 1, r.roomsTitle.left - 6, r.roomsTitle.top + 15 } };
    for (int i = 0; i < 3; i++) FillRect(hdc, &bars[i], ab);
    DeleteObject(ab);
    draw_srv_input_frames(hdc);
}

void apply_server_theme(bool dark) {
    g_dark_theme = dark;
    if (dark) {
        g_c_bg = RGB(24, 27, 34); g_c_panel = RGB(34, 38, 47); g_c_section = RGB(126, 176, 255);
        g_c_edit = RGB(30, 34, 42); g_c_status_bg = RGB(30, 34, 42); g_c_status_fg = RGB(178, 186, 198);
        g_c_text = RGB(214, 219, 227);
    } else {
        g_c_bg = RGB(243, 245, 249); g_c_panel = RGB(255, 255, 255); g_c_section = RGB(28, 39, 56);
        g_c_edit = RGB(255, 255, 255); g_c_status_bg = RGB(248, 250, 253); g_c_status_fg = RGB(112, 122, 138);
        g_c_text = RGB(36, 46, 62);
    }
    if (g_bg) DeleteObject(g_bg); if (g_panel_bg) DeleteObject(g_panel_bg);
    if (g_edit_bg) DeleteObject(g_edit_bg); if (g_status_bg) DeleteObject(g_status_bg);
    g_bg = CreateSolidBrush(g_c_bg); g_panel_bg = CreateSolidBrush(g_c_panel);
    g_edit_bg = CreateSolidBrush(g_c_edit); g_status_bg = CreateSolidBrush(g_c_status_bg);
    if (g_hwnd) { InvalidateRect(g_hwnd, NULL, TRUE); }
}
// 输入框的灰色占位提示（自己画，兼容旧版 comctl32）
static WNDPROC g_edit_oldproc = NULL;
static LRESULT CALLBACK EditCueProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    LRESULT r = CallWindowProcA(g_edit_oldproc, h, m, wp, lp);
    if (m == WM_PAINT) {
        const char* cue = (const char*)GetWindowLongPtrA(h, GWLP_USERDATA);
        char cur[8] = { 0 }; GetWindowTextA(h, cur, 8);
        if (cue && cue[0] && cur[0] == 0 && GetFocus() != h) {
            HDC dc = GetDC(h); RECT rc; GetClientRect(h, &rc);
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(158, 164, 176));
            HFONT f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0); HFONT of = NULL;
            if (f) of = (HFONT)SelectObject(dc, f);
            RECT tr = { 6, 0, rc.right - 4, rc.bottom };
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

// v8.9.7 服务端在线用户列表：去原生滚动条后自绘 4px 细滑块 + 手动滚轮
static void draw_srv_list_thumb(HWND h) {
    if (!h) return;
    int count = (int)SendMessageA(h, LB_GETCOUNT, 0, 0);
    if (count <= 0) return;
    RECT rc; GetClientRect(h, &rc);
    int ch = rc.bottom - rc.top;
    int itemH = (int)SendMessageA(h, LB_GETITEMHEIGHT, 0, 0);
    if (itemH <= 0) itemH = 20;
    int vis = ch / itemH;
    if (count <= vis || vis <= 0) return;
    int top = (int)SendMessageA(h, LB_GETTOPINDEX, 0, 0);
    int thumbH = 22; int th2 = ch * vis / count; if (th2 > thumbH) thumbH = th2;
    int range = count - vis;
    int thumbY = range > 0 ? (ch - thumbH) * top / range : 0;
    int tw = 4, tx = rc.right - tw - 2;
    HDC dc = GetDC(h);
    COLORREF tc = g_c_section ? g_c_section : RGB(190, 198, 210);
    HBRUSH br = CreateSolidBrush(tc);
    HPEN pen = (HPEN)GetStockObject(NULL_PEN);
    HBRUSH ob = (HBRUSH)SelectObject(dc, br); HPEN op = (HPEN)SelectObject(dc, pen);
    RoundRect(dc, tx, thumbY, tx + tw, thumbY + thumbH, tw, tw);
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(br);
    ReleaseDC(h, dc);
}
static void srv_list_wheel(HWND h, WPARAM wp) {
    int delta = (int)(short)HIWORD(wp);
    int count = (int)SendMessageA(h, LB_GETCOUNT, 0, 0);
    RECT rc; GetClientRect(h, &rc);
    int itemH = (int)SendMessageA(h, LB_GETITEMHEIGHT, 0, 0);
    if (itemH <= 0) itemH = 20;
    int vis = rc.bottom / itemH;
    int top = (int)SendMessageA(h, LB_GETTOPINDEX, 0, 0);
    int step = vis / 4; if (step < 1) step = 1;
    top -= (delta > 0 ? step : -step);
    int mx = count - vis; if (mx < 0) mx = 0;
    if (top < 0) top = 0; if (top > mx) top = mx;
    SendMessageA(h, LB_SETTOPINDEX, top, 0);
    InvalidateRect(h, NULL, FALSE);
}
// 在线用户为空时补一行灰字提示，避免一大块空白
static WNDPROC g_users_oldproc = NULL;
static LRESULT CALLBACK SrvUsersProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_MOUSEWHEEL) { srv_list_wheel(h, wp); return 0; }
    if (m == WM_SIZE) {
        RECT rc; GetClientRect(h, &rc);
        HRGN rgn = CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1, 8, 8);
        SetWindowRgn(h, rgn, TRUE);
    }
    LRESULT r = CallWindowProcA(g_users_oldproc, h, m, wp, lp);
    if (m == WM_PAINT) {
        int cnt = (int)SendMessageA(h, LB_GETCOUNT, 0, 0);
        if (cnt > 0) draw_srv_list_thumb(h);
        else {
            HDC dc = GetDC(h); RECT rc; GetClientRect(h, &rc);
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(158, 164, 176));
            RECT tr = { 10, 8, (rc.right > 20 ? rc.right - 10 : rc.right), 38 };
            DrawTextA(dc, "还没有用户连接", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            ReleaseDC(h, dc);
        }
    }
    return r;
}

void layout_server_core(int w, int h) {
    if (!g_hwnd) return; if (w < 1100) w = 1100; if (h < 820) h = 820;
    SrvRects r; srv_rects(w, h, r);
    if (g_line1) ShowWindow(g_line1, SW_HIDE);
    if (g_line2) ShowWindow(g_line2, SW_HIDE);
    SetWindowPos(g_ip_label, NULL, 24, g_tb_h + 12, w - 660, 32, SWP_NOZORDER);
    SetWindowPos(g_pwd_check, NULL, w - 640, g_tb_h + 12, 150, 32, SWP_NOZORDER);
    SetWindowPos(g_pwd_edit, NULL, w - 486, g_tb_h + 12, 150, 32, SWP_NOZORDER);
    SetWindowPos(GetDlgItem(g_hwnd, 1021), NULL, w - 332, g_tb_h + 12, 84, 32, SWP_NOZORDER);
    SetWindowPos(g_pwd_status, NULL, w - 244, g_tb_h + 12, 180, 32, SWP_NOZORDER);
    SetWindowPos(g_log_title, NULL, r.logTitle.left, r.logTitle.top, r.logTitle.right - r.logTitle.left, 26, SWP_NOZORDER);
    SetWindowPos(g_log, NULL, r.log.left, r.log.top, r.log.right - r.log.left, r.log.bottom - r.log.top, SWP_NOZORDER);
    SetWindowPos(g_users_title, NULL, r.usersTitle.left, r.usersTitle.top, r.usersTitle.right - r.usersTitle.left, 26, SWP_NOZORDER);
    SetWindowPos(g_users, NULL, r.users.left, r.users.top, r.users.right - r.users.left, r.users.bottom - r.users.top, SWP_NOZORDER);
    SetWindowPos(g_rooms_title, NULL, r.roomsTitle.left, r.roomsTitle.top, r.roomsTitle.right - r.roomsTitle.left, 26, SWP_NOZORDER);
    SetWindowPos(g_del_room_btn, NULL, r.delRoom.left, r.delRoom.top, r.delRoom.right - r.delRoom.left, r.delRoom.bottom - r.delRoom.top, SWP_NOZORDER);
    SetWindowPos(g_rooms, NULL, r.rooms.left, r.rooms.top, r.rooms.right - r.rooms.left, r.rooms.bottom - r.rooms.top, SWP_NOZORDER);

    int x0 = 26, y1 = r.bottomCard.top + 12, pitch = 38, bh = 32;
    int bw = (w - 2 * x0 - 124 - 40) / 4; if (bw > 150) bw = 150; if (bw < 90) bw = 90;
    SetWindowPos(g_kick_btn, NULL, x0, y1, bw, bh, SWP_NOZORDER);
    SetWindowPos(g_mute_btn, NULL, x0 + bw + 10, y1, bw, bh, SWP_NOZORDER);
    SetWindowPos(g_unmute_btn, NULL, x0 + (bw + 10) * 2, y1, bw, bh, SWP_NOZORDER);
    SetWindowPos(g_refresh_btn, NULL, x0 + (bw + 10) * 3, y1, bw, bh, SWP_NOZORDER);
    if (g_settings_btn) SetWindowPos(g_settings_btn, NULL, x0 + (bw + 10) * 4, y1, bw, bh, SWP_NOZORDER);
    if (g_dark_check) SetWindowPos(g_dark_check, NULL, w - 26 - 114 - 100, y1 + 3, 92, bh - 6, SWP_NOZORDER);
    SetWindowPos(g_font_up_btn, NULL, w - 26 - 114, y1, 52, bh, SWP_NOZORDER);
    SetWindowPos(g_font_down_btn, NULL, w - 26 - 52, y1, 52, bh, SWP_NOZORDER);

    int y2 = y1 + pitch;
    // 第二行按钮和第一行同一列对齐，宽度也一致
    SetWindowPos(g_ban_ip_edit, NULL, x0, y2, bw, bh, SWP_NOZORDER);
    SetWindowPos(g_ban_ip_btn, NULL, x0 + bw + 10, y2, bw, bh, SWP_NOZORDER);
    SetWindowPos(g_unban_ip_btn, NULL, x0 + (bw + 10) * 2, y2, bw, bh, SWP_NOZORDER);
    SetWindowPos(g_banlist_btn, NULL, x0 + (bw + 10) * 3, y2, bw, bh, SWP_NOZORDER);

    int y3 = y2 + pitch;
    SetWindowPos(g_room_label, NULL, x0, y3, 80, bh, SWP_NOZORDER);
    SetWindowPos(g_room_edit, NULL, x0 + 84, y3, 200, bh, SWP_NOZORDER);
    SetWindowPos(g_room_private_check, NULL, x0 + 294, y3, 84, bh, SWP_NOZORDER);
    SetWindowPos(g_room_pwd_edit, NULL, x0 + 384, y3, 150, bh, SWP_NOZORDER);
    SetWindowPos(g_help_btn, NULL, w - 16 - bw, y3, bw, bh, SWP_NOZORDER);
    SetWindowPos(g_add_room_btn, NULL, w - 16 - bw - 10 - bw, y3, bw, bh, SWP_NOZORDER);

    int y4 = y3 + pitch;
    SetWindowPos(g_notice_label, NULL, x0, y4, 80, bh, SWP_NOZORDER);
    int nw = w - x0 - 84 - 150 - 10 - 16; if (nw < 200) nw = 200;
    SetWindowPos(g_notice_edit, NULL, x0 + 84, y4, nw, bh, SWP_NOZORDER);
    SetWindowPos(g_send_notice_btn, NULL, w - 16 - 150, y4, 150, bh, SWP_NOZORDER);
    if (g_chat_edit) {
        SetWindowPos(g_chat_edit, NULL, r.chatInput.left, r.chatInput.top, r.chatInput.right - r.chatInput.left, r.chatInput.bottom - r.chatInput.top, SWP_NOZORDER);
        SetWindowPos(g_chat_btn, NULL, r.chatSend.left, r.chatSend.top, r.chatSend.right - r.chatSend.left, r.chatSend.bottom - r.chatSend.top, SWP_NOZORDER);
        SetWindowPos(g_emoji_btn, NULL, r.chatEmoji.left, r.chatEmoji.top, r.chatEmoji.right - r.chatEmoji.left, r.chatEmoji.bottom - r.chatEmoji.top, SWP_NOZORDER);
        SetWindowPos(g_file_btn, NULL, r.chatFile.left, r.chatFile.top, r.chatFile.right - r.chatFile.left, r.chatFile.bottom - r.chatFile.top, SWP_NOZORDER);
        if (g_mic_btn) SetWindowPos(g_mic_btn, NULL, r.chatMic.left, r.chatMic.top, r.chatMic.right - r.chatMic.left, r.chatMic.bottom - r.chatMic.top, SWP_NOZORDER);
    }
    if (g_status) SetWindowPos(g_status, NULL, 12, h - 30, w - 24, 26, SWP_NOZORDER);
    InvalidateRect(g_hwnd, NULL, TRUE);
}
void remove_tray_icon();
static void srv_shift_children(int dy) {
    for (HWND c = GetWindow(g_hwnd, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        int id = GetDlgCtrlID(c);
        if (id == 1081 || id == 1082 || id == 1083) continue;
        RECT r; GetWindowRect(c, &r); MapWindowPoints(NULL, g_hwnd, (POINT*)&r, 2);
        SetWindowPos(c, NULL, r.left, r.top + dy, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    }
}
void layout_server(int w, int h) {
    if (!g_hwnd) return;
    g_tb_h = 46;
    layout_server_core(w, h);
    if (g_tb_quit) SetWindowPos(g_tb_quit, NULL, w - 192, 2, 88, g_tb_h - 5, SWP_NOZORDER);
    if (g_tb_min) SetWindowPos(g_tb_min, NULL, w - 98, 2, 46, g_tb_h - 5, SWP_NOZORDER);
    if (g_tb_close) SetWindowPos(g_tb_close, NULL, w - 48, 2, 46, g_tb_h - 5, SWP_NOZORDER);
}
void srv_quit(HWND hwnd) {
    server_running = false;
    { lock_guard<mutex> lock(clients_mutex); for (SOCKET c : clients) send_msg(c, LC_TAG_SERVER_SHUTDOWN); }
    Sleep(180);
    { lock_guard<mutex> lock(clients_mutex); for (SOCKET c : clients) closesocket(c); clients.clear(); }
    if (g_listen_sock != INVALID_SOCKET) { closesocket(g_listen_sock); g_listen_sock = INVALID_SOCKET; }
    remove_tray_icon();
    DestroyWindow(hwnd);
    ExitProcess(0);
}
void draw_srv_tb_button(DRAWITEMSTRUCT* d) {
    RECT r = d->rcItem; bool pressed = (d->itemState & ODS_SELECTED) != 0;
    HBRUSH bb = CreateSolidBrush(pressed ? RGB(238, 242, 249) : COLOR_PANEL_BG); FillRect(d->hDC, &r, bb); DeleteObject(bb);
    HDC dc = d->hDC; int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
    if (d->CtlID == 1083) {
        SetTextColor(dc, pressed ? RGB(28, 78, 200) : RGB(45, 104, 235)); SetBkMode(dc, TRANSPARENT);
        HFONT of = (HFONT)SelectObject(dc, g_font);
        RECT tr = r; tr.bottom += 1;
        DrawTextA(dc, "退出程序", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, of);
        return;
    }
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(126, 136, 152)); HPEN op = (HPEN)SelectObject(dc, pen);
    if (d->CtlID == 1081) { MoveToEx(dc, cx - 8, cy, NULL); LineTo(dc, cx + 8, cy); }
    else {
        MoveToEx(dc, cx - 6, cy - 6, NULL); LineTo(dc, cx + 6, cy + 6);
        MoveToEx(dc, cx + 6, cy - 6, NULL); LineTo(dc, cx - 6, cy + 6);
    }
    SelectObject(dc, op); DeleteObject(pen);
}
void draw_title_strip(HDC hdc, int w) {
    RECT r = { 0, 0, w, g_tb_h };
    HBRUSH bb = CreateSolidBrush(COLOR_PANEL_BG); FillRect(hdc, &r, bb); DeleteObject(bb);
    HBRUSH lb = CreateSolidBrush(RGB(228, 232, 241));
    RECT lr = { 0, g_tb_h - 1, w, g_tb_h }; FillRect(hdc, &lr, lb); DeleteObject(lb);
    HFONT of = (HFONT)SelectObject(hdc, g_title_font);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, g_c_section);
    RECT tr = { 24, 0, 24 + 10 * current_font_size, g_tb_h };
    DrawTextA(hdc, "局域网聊天", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    SIZE sz; sz.cx = 0; sz.cy = 0; GetTextExtentPoint32A(hdc, "局域网聊天", 10, &sz);
    SelectObject(hdc, g_font);
    SetTextColor(hdc, RGB(138, 148, 164));
    RECT tr2 = { 30 + sz.cx, 0, 130 + sz.cx, g_tb_h };
    DrawTextA(hdc, "服务器", -1, &tr2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    SelectObject(hdc, g_small_font);
    SetTextColor(hdc, RGB(160, 169, 183));
    RECT tr3 = { 106 + sz.cx, 0, 210 + sz.cx, g_tb_h };
    DrawTextA(hdc, "v" MY_VERSION, -1, &tr3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    SelectObject(hdc, of);
}
void add_tray_icon() {
    if (g_tray_added || !g_hwnd) return;
    ZeroMemory(&g_nid, sizeof(g_nid)); g_nid.cbSize = sizeof(g_nid); g_nid.hWnd = g_hwnd; g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; g_nid.uCallbackMessage = WM_TRAYICON; g_nid.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    strcpy(g_nid.szTip, ("局域网聊天服务器 v" MY_VERSION));
    if (Shell_NotifyIconA(NIM_ADD, &g_nid)) g_tray_added = true;
}

void remove_tray_icon() { if (g_tray_added) { Shell_NotifyIconA(NIM_DELETE, &g_nid); g_tray_added = false; } }
void show_balloon(const string& title, const string& msg) {
    if (!g_tray_added) return;
    g_nid.uFlags |= NIF_INFO; strncpy(g_nid.szInfoTitle, title.c_str(), sizeof(g_nid.szInfoTitle) - 1); strncpy(g_nid.szInfo, msg.c_str(), sizeof(g_nid.szInfo) - 1);
    g_nid.dwInfoFlags = NIIF_INFO; Shell_NotifyIconA(NIM_MODIFY, &g_nid); g_nid.uFlags &= ~NIF_INFO;
}

// v8.9.6: 去掉 Win11 给无标题栏窗口画的那圈系统边框色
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

// ==================== v9.0.1 服务器集中设置窗（网络 / AI·Supabase / 外观） ====================
static HWND g_srv_set_hwnd = NULL;
static HWND g_set_port = NULL, g_set_name = NULL, g_set_ai_key = NULL, g_set_ai_model = NULL;
static HWND g_set_sb1 = NULL, g_set_sb2 = NULL, g_set_sb3 = NULL, g_set_sb_key = NULL, g_set_sb_tok = NULL;
static HWND g_set_dark = NULL, g_set_round = NULL, g_set_save = NULL, g_set_cancel = NULL, g_set_files = NULL;
static bool g_srv_round_corner = true;

static void apply_srv_round(HWND h, bool on) {
    if (!h) return;
    typedef HRESULT (WINAPI *FnDwmSet)(HWND, DWORD, LPCVOID, DWORD);
    static FnDwmSet fn = NULL; static bool resolved = false;
    if (!resolved) { HMODULE d = LoadLibraryA("dwmapi.dll"); if (d) fn = (FnDwmSet)GetProcAddress(d, "DwmSetWindowAttribute"); resolved = true; }
    if (!fn) return;
    DWORD pref = on ? 2 : 1;   // DWMWCP_ROUND=2 / DONOTROUND=1
    fn(h, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &pref, sizeof(pref));
}

static void srv_set_add_label(HWND parent, const char* text, int x, int y, int w, int h) {
    CreateWindowExA(0, "STATIC", text, WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, x, y, w, h, parent, NULL, GetModuleHandleA(NULL), NULL);
}
static HWND srv_set_add_edit(HWND parent, int id, int x, int y, int w, int h, bool pwd) {
    DWORD style = WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | (pwd ? ES_PASSWORD : 0);
    HWND e = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", style, x, y, w, h, parent, (HMENU)id, GetModuleHandleA(NULL), NULL);
    SendMessageA(e, EM_SETLIMITTEXT, 512, 0);
    return e;
}
static BOOL CALLBACK SrvSetInvalidateProc(HWND c, LPARAM) { InvalidateRect(c, NULL, TRUE); return TRUE; }

static LRESULT CALLBACK SrvSettingsProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
        case WM_CREATE: {
            HINSTANCE hi = GetModuleHandleA(NULL);
            // v9.0.2 #125 统一网格：分组框 x=20/w=604，内容左缘 36、标签列宽 124、输入框 x=164 右缘 608；
            // 组内首行下移到 group top+26，避免分组标题压住输入框上沿。
            CreateWindowExA(0, "BUTTON", "网络（端口重启后生效）", WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 20, 12, 604, 112, h, NULL, hi, NULL);
            srv_set_add_label(h, "监听端口", 36, 40, 124, 26);
            g_set_port = srv_set_add_edit(h, 2101, 164, 38, 140, 30, false);
            srv_set_add_label(h, "服务器名称", 36, 78, 124, 26);
            g_set_name = srv_set_add_edit(h, 2102, 164, 76, 444, 30, false);

            CreateWindowExA(0, "BUTTON", "AI 与云端（AI 即时生效；Supabase 重启生效）", WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 20, 136, 604, 332, h, NULL, hi, NULL);
            srv_set_add_label(h, "AI Key", 36, 164, 124, 26);
            g_set_ai_key = srv_set_add_edit(h, 2103, 164, 162, 444, 30, false);
            srv_set_add_label(h, "AI 模型", 36, 200, 124, 26);
            g_set_ai_model = srv_set_add_edit(h, 2104, 164, 198, 240, 30, false);
            srv_set_add_label(h, "Supabase 地址1", 36, 236, 124, 26);
            g_set_sb1 = srv_set_add_edit(h, 2105, 164, 234, 444, 30, false);
            srv_set_add_label(h, "Supabase 地址2", 36, 272, 124, 26);
            g_set_sb2 = srv_set_add_edit(h, 2106, 164, 270, 444, 30, false);
            srv_set_add_label(h, "Supabase 地址3", 36, 308, 124, 26);
            g_set_sb3 = srv_set_add_edit(h, 2107, 164, 306, 444, 30, false);
            srv_set_add_label(h, "API Key", 36, 344, 124, 26);
            g_set_sb_key = srv_set_add_edit(h, 2108, 164, 342, 444, 30, true);
            srv_set_add_label(h, "Client Token", 36, 380, 124, 26);
            g_set_sb_tok = srv_set_add_edit(h, 2109, 164, 378, 444, 30, true);
            // 说明用左对齐自动换行静态文本，修复原先 SS_CENTERIMAGE 单行被右缘裁切
            CreateWindowExA(0, "STATIC", "说明：AI Key 与模型保存后立即用于新请求；Supabase 地址/密钥在下次启动服务器时加载。密钥留空时，若程序内置了密钥则继续使用内置值。",
                WS_CHILD | WS_VISIBLE | SS_LEFT, 36, 414, 572, 46, h, NULL, hi, NULL);

            CreateWindowExA(0, "BUTTON", "外观", WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 20, 480, 604, 96, h, NULL, hi, NULL);
            g_set_dark = CreateWindowExA(0, "BUTTON", "深色主题", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_FLAT, 36, 504, 130, 28, h, (HMENU)2110, hi, NULL);
            g_set_round = CreateWindowExA(0, "BUTTON", "窗口圆角", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_FLAT, 172, 504, 130, 28, h, (HMENU)2113, hi, NULL);
            srv_set_add_label(h, "字号", 36, 542, 44, 26);
            CreateWindowExA(0, "BUTTON", "A-", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 84, 540, 64, 30, h, (HMENU)2111, hi, NULL);
            CreateWindowExA(0, "BUTTON", "A+", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 156, 540, 64, 30, h, (HMENU)2112, hi, NULL);

            g_set_files = CreateWindowExA(0, "BUTTON", "收到的文件", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 20, 592, 132, 38, h, (HMENU)2122, hi, NULL);
            g_set_save = CreateWindowExA(0, "BUTTON", "保存", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 470, 592, 82, 38, h, (HMENU)2120, hi, NULL);
            g_set_cancel = CreateWindowExA(0, "BUTTON", "取消", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 560, 592, 64, 38, h, (HMENU)2121, hi, NULL);

            char buf[1024];
            SetWindowTextA(g_set_port, to_string(g_pref_port).c_str());
            SetWindowTextA(g_set_name, g_server_tag.c_str());
            SetWindowTextA(g_set_ai_key, cfg_read("ai_key").c_str());
            string mdl = cfg_read("ai_model"); if (mdl.empty()) mdl = g_ai_model;
            SetWindowTextA(g_set_ai_model, mdl.c_str());
            SetWindowTextA(g_set_sb1, cfg_read("supabase_url_1").c_str());
            SetWindowTextA(g_set_sb2, cfg_read("supabase_url_2").c_str());
            SetWindowTextA(g_set_sb3, cfg_read("supabase_url_3").c_str());
            SetWindowTextA(g_set_sb_key, cfg_read("supabase_apikey").c_str());
            SetWindowTextA(g_set_sb_tok, cfg_read("supabase_client_token").c_str());
            SendMessageA(g_set_dark, BM_SETCHECK, g_dark_theme ? BST_CHECKED : BST_UNCHECKED, 0);
            SendMessageA(g_set_round, BM_SETCHECK, g_srv_round_corner ? BST_CHECKED : BST_UNCHECKED, 0);
            EnumChildWindows(h, SetFontCallback, 0);
            return 0;
        }
        case WM_SIZE: {
            RECT rc; GetClientRect(h, &rc); int by = rc.bottom - 53; int cx = rc.right;
            if (g_set_files) SetWindowPos(g_set_files, NULL, 20, by, 132, 38, SWP_NOZORDER);
            if (g_set_save) SetWindowPos(g_set_save, NULL, cx - 174, by, 82, 38, SWP_NOZORDER);
            if (g_set_cancel) SetWindowPos(g_set_cancel, NULL, cx - 84, by, 64, 38, SWP_NOZORDER);
            return 0;
        }
        case WM_GETMINMAXINFO: { MINMAXINFO* mm = (MINMAXINFO*)lp; mm->ptMinTrackSize.x = 660; mm->ptMinTrackSize.y = 692; mm->ptMaxTrackSize.x = 660; mm->ptMaxTrackSize.y = 692; return 0; }
        case WM_ERASEBKGND: { RECT rc; GetClientRect(h, &rc); FillRect((HDC)wp, &rc, g_bg); return 1; }
        case WM_CTLCOLORSTATIC: { HDC dc = (HDC)wp; SetTextColor(dc, g_c_text); SetBkColor(dc, g_c_panel); return (LRESULT)g_panel_bg; }
        case WM_CTLCOLORBTN: { HDC dc = (HDC)wp; SetTextColor(dc, g_c_text); SetBkColor(dc, g_c_panel); return (LRESULT)g_panel_bg; }
        case WM_CTLCOLOREDIT: { HDC dc = (HDC)wp; SetTextColor(dc, g_c_text); SetBkColor(dc, g_c_edit); return (LRESULT)g_edit_bg; }
        case WM_DRAWITEM: { DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp; if (d->CtlType == ODT_BUTTON) draw_srv_button(d); return TRUE; }
        case WM_COMMAND: {
            int id = LOWORD(wp);
            if (id == 2121) { DestroyWindow(h); return 0; }
            if (id == 2122) {
                string dir = srv_exe_dir() + "收到的文件";
                CreateDirectoryA(dir.c_str(), NULL);
                ShellExecuteA(h, "explore", dir.c_str(), NULL, NULL, SW_SHOWNORMAL);
                return 0;
            }
            if (id == 2110) { bool d = (SendMessageA(g_set_dark, BM_GETCHECK, 0, 0) == BST_CHECKED); apply_server_theme(d); InvalidateRect(h, NULL, TRUE); EnumChildWindows(h, SrvSetInvalidateProc, 0); return 0; }
            if (id == 2113) { bool r = (SendMessageA(g_set_round, BM_GETCHECK, 0, 0) == BST_CHECKED); g_srv_round_corner = r; apply_srv_round(g_hwnd, r); return 0; }
            if (id == 2111) { if (current_font_size > 10) { current_font_size -= 2; refresh_all_fonts(); layout_server(win_w, win_h); EnumChildWindows(h, SetFontCallback, 0); InvalidateRect(h, NULL, TRUE); } return 0; }
            if (id == 2112) { if (current_font_size < 40) { current_font_size += 2; refresh_all_fonts(); layout_server(win_w, win_h); EnumChildWindows(h, SetFontCallback, 0); InvalidateRect(h, NULL, TRUE); } return 0; }
            if (id == 2120) {
                char buf[1024];
                GetWindowTextA(g_set_port, buf, sizeof(buf)); int port = atoi(buf);
                if (port < 1024 || port > 65535) { MessageBoxA(h, "端口需在 1024-65535 之间。", "提示", MB_OK | MB_ICONWARNING); return 0; }
                g_pref_port = port; cfg_write("srv_port", to_string(port));
                GetWindowTextA(g_set_name, buf, sizeof(buf)); string nm = buf;
                size_t a = nm.find_first_not_of(" \t\r\n");
                if (a != string::npos) { size_t b = nm.find_last_not_of(" \t\r\n"); nm = nm.substr(a, b - a + 1); } else nm = "";
                if (!nm.empty()) { g_server_tag = nm; cfg_write("srv_name", nm); }
                GetWindowTextA(g_set_ai_key, buf, sizeof(buf)); cfg_write("ai_key", buf); g_ai_api_key = buf;
                if (g_ai_api_key.empty()) decrypt_ai_key();
                GetWindowTextA(g_set_ai_model, buf, sizeof(buf)); string model = buf;
                size_t ma = model.find_first_not_of(" \t\r\n");
                if (ma != string::npos) { size_t mb = model.find_last_not_of(" \t\r\n"); model = model.substr(ma, mb - ma + 1); } else model = "";
                if (model.empty()) model = "deepseek-chat"; g_ai_model = model; cfg_write("ai_model", model);
                GetWindowTextA(g_set_sb1, buf, sizeof(buf)); cfg_write("supabase_url_1", buf);
                GetWindowTextA(g_set_sb2, buf, sizeof(buf)); cfg_write("supabase_url_2", buf);
                GetWindowTextA(g_set_sb3, buf, sizeof(buf)); cfg_write("supabase_url_3", buf);
                GetWindowTextA(g_set_sb_key, buf, sizeof(buf)); cfg_write("supabase_apikey", buf);
                GetWindowTextA(g_set_sb_tok, buf, sizeof(buf)); cfg_write("supabase_client_token", buf);
                bool dark = (SendMessageA(g_set_dark, BM_GETCHECK, 0, 0) == BST_CHECKED); apply_server_theme(dark);
                bool round = (SendMessageA(g_set_round, BM_GETCHECK, 0, 0) == BST_CHECKED); g_srv_round_corner = round; cfg_write("srv_round", round ? "1" : "0"); apply_srv_round(g_hwnd, round);
                save_server_config();
                add_log("[设置] 已保存：端口/Supabase 重启后生效，AI 与外观即时生效", RGB(0, 140, 0));
                MessageBoxA(h, "设置已保存。\n\nAI Key、模型与外观主题即时生效；\n监听端口、Supabase 地址与密钥需重启服务器后生效。", "服务器设置", MB_OK | MB_ICONINFORMATION);
                DestroyWindow(h);
                return 0;
            }
            return 0;
        }
        case WM_CLOSE: DestroyWindow(h); return 0;
        case WM_DESTROY:
            g_srv_set_hwnd = NULL;
            if (g_hwnd && IsWindow(g_hwnd)) { EnableWindow(g_hwnd, TRUE); SetForegroundWindow(g_hwnd); }
            return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}

static void open_server_settings() {
    if (g_srv_set_hwnd && IsWindow(g_srv_set_hwnd)) { SetForegroundWindow(g_srv_set_hwnd); return; }
    static bool s_reg = false;
    if (!s_reg) {
        WNDCLASSEXA wc = {}; wc.cbSize = sizeof(wc); wc.lpfnWndProc = SrvSettingsProc; wc.hInstance = GetModuleHandleA(NULL);
        wc.hCursor = LoadCursorA(NULL, IDC_ARROW); wc.lpszClassName = "SrvSet901"; wc.hbrBackground = NULL;
        RegisterClassExA(&wc); s_reg = true;
    }
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int W = 660, H = 692, x = (sw - W) / 2, y = (sh - H) / 2; if (y < 0) y = 0;
    g_srv_set_hwnd = CreateWindowExA(WS_EX_DLGMODALFRAME, "SrvSet901", "服务器设置",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_VISIBLE, x, y, W, H, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
    if (g_srv_set_hwnd) EnableWindow(g_hwnd, FALSE);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            g_hwnd = hwnd; LoadLibraryA("msftedit.dll"); create_fonts();
            g_tb_h = 46;
            g_tb_min = CreateWindowExA(0, "BUTTON", "", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 10, 10, hwnd, (HMENU)1081, NULL, NULL);
            g_tb_close = CreateWindowExA(0, "BUTTON", "", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 10, 10, hwnd, (HMENU)1082, NULL, NULL);
            g_tb_quit = CreateWindowExA(0, "BUTTON", "", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 10, 10, hwnd, (HMENU)1083, NULL, NULL);
            g_bg = CreateSolidBrush(COLOR_BG); g_panel_bg = CreateSolidBrush(COLOR_PANEL_BG); g_edit_bg = CreateSolidBrush(COLOR_EDIT_BG); g_status_bg = CreateSolidBrush(COLOR_STATUS_BG);
            g_ip_label = CreateWindowExA(0, "STATIC", "正在获取服务器信息...", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 8, 10, 620, 36, hwnd, NULL, NULL, NULL);
            g_pwd_check = CreateWindowExA(0, "BUTTON", "启用密码", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_FLAT, 640, 10, 160, 36, hwnd, (HMENU)1020, NULL, NULL);
            g_pwd_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_PASSWORD | ES_AUTOHSCROLL, 805, 10, 160, 36, hwnd, NULL, NULL, NULL);
            SendMessageA(g_pwd_edit, EM_SETLIMITTEXT, 32, 0); CreateWindowExA(0, "BUTTON", "应用", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 970, 10, 90, 36, hwnd, (HMENU)1021, NULL, NULL);
            g_pwd_status = CreateWindowExA(0, "STATIC", "密码: 未启用", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 1065, 10, 120, 36, hwnd, NULL, NULL, NULL);
            g_dark_check = CreateWindowExA(0, "BUTTON", "深色", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_FLAT, 1160, 622, 84, 32, hwnd, (HMENU)1022, NULL, NULL);
            g_line1 = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ, 8, 54, 1180, 2, hwnd, NULL, NULL, NULL);
            g_log_title = CreateWindowExA(0, "STATIC", "聊天记录", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 8, 64, 660, 32, hwnd, NULL, NULL, NULL);
            { WNDCLASSEXA wlc = {}; wlc.cbSize = sizeof(wlc); wlc.lpfnWndProc = SrvLogProc; wlc.hInstance = GetModuleHandleA(NULL); wlc.hCursor = LoadCursorA(NULL, IDC_ARROW); wlc.lpszClassName = "SrvLog893"; RegisterClassExA(&wlc); }
            g_log = CreateWindowExA(0, "SrvLog893", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL, 8, 100, 660, 456, hwnd, NULL, NULL, NULL);
             g_users_title = CreateWindowExA(0, "STATIC", "在线用户", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 680, 64, 508, 32, hwnd, NULL, NULL, NULL);
            g_users = CreateWindowExA(0, "LISTBOX", "", WS_CHILD | WS_VISIBLE | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 680, 100, 508, 180, hwnd, (HMENU)100, NULL, NULL);

            g_users_oldproc = (WNDPROC)SetWindowLongPtrA(g_users, GWLP_WNDPROC, (LONG_PTR)SrvUsersProc);
            g_rooms_title = CreateWindowExA(0, "STATIC", "房间列表", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 680, 290, 508, 32, hwnd, NULL, NULL, NULL);
            g_rooms = CreateWindowExA(0, "LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 680, 326, 360, 180, hwnd, (HMENU)1011, NULL, NULL);
            g_del_room_btn = CreateWindowExA(0, "BUTTON", "删除房间", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 1050, 326, 138, 44, hwnd, (HMENU)1010, NULL, NULL);
            g_line2 = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ, 8, 610, 1180, 2, hwnd, NULL, NULL, NULL);
            g_kick_btn = CreateWindowExA(0, "BUTTON", "踢出用户", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 8, 622, 170, 44, hwnd, (HMENU)1003, NULL, NULL);
            g_mute_btn = CreateWindowExA(0, "BUTTON", "禁言用户", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 186, 622, 170, 44, hwnd, (HMENU)1004, NULL, NULL);
            g_unmute_btn = CreateWindowExA(0, "BUTTON", "解除禁言", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 364, 622, 170, 44, hwnd, (HMENU)1005, NULL, NULL);
            g_refresh_btn = CreateWindowExA(0, "BUTTON", "刷新列表", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 542, 622, 170, 44, hwnd, (HMENU)1008, NULL, NULL);
            g_font_up_btn = CreateWindowExA(0, "BUTTON", "A+", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 1080, 622, 60, 44, hwnd, (HMENU)2031, NULL, NULL);
            g_font_down_btn = CreateWindowExA(0, "BUTTON", "A-", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 1148, 622, 60, 44, hwnd, (HMENU)2032, NULL, NULL);
            g_ban_ip_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 8, 672, 200, 36, hwnd, NULL, NULL, NULL);
            g_ban_ip_btn = CreateWindowExA(0, "BUTTON", "封禁 IP", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 216, 672, 90, 36, hwnd, (HMENU)1100, NULL, NULL);
            g_unban_ip_btn = CreateWindowExA(0, "BUTTON", "解封 IP", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 314, 672, 100, 36, hwnd, (HMENU)1101, NULL, NULL);
            g_banlist_btn = CreateWindowExA(0, "BUTTON", "黑名单", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 422, 672, 110, 36, hwnd, (HMENU)1102, NULL, NULL);
            g_room_label = CreateWindowExA(0, "STATIC", "新房间", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 8, 718, 95, 36, hwnd, NULL, NULL, NULL);
            g_room_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 100, 718, 150, 36, hwnd, NULL, NULL, NULL);
            g_room_private_check = CreateWindowExA(0, "BUTTON", "私密", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_FLAT, 258, 718, 90, 36, hwnd, (HMENU)1103, NULL, NULL);
            g_room_pwd_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_PASSWORD | ES_AUTOHSCROLL, 354, 718, 130, 36, hwnd, NULL, NULL, NULL);
            g_add_room_btn = CreateWindowExA(0, "BUTTON", "添加", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 492, 718, 74, 36, hwnd, (HMENU)1007, NULL, NULL);
            g_help_btn = CreateWindowExA(0, "BUTTON", "帮助", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 574, 718, 74, 36, hwnd, (HMENU)1009, NULL, NULL);
            g_settings_btn = CreateWindowExA(0, "BUTTON", "设置", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 10, 10, hwnd, (HMENU)2100, NULL, NULL);
            g_notice_label = CreateWindowExA(0, "STATIC", "公告", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 8, 762, 90, 40, hwnd, NULL, NULL, NULL);
            g_notice_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 102, 762, 900, 40, hwnd, NULL, NULL, NULL);
    g_chat_edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 102, 808, 800, 40, hwnd, (HMENU)1070, NULL, NULL);
    g_chat_btn = CreateWindowExA(0, "BUTTON", "发言", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 910, 808, 150, 40, hwnd, (HMENU)1071, NULL, NULL);
    g_emoji_btn = CreateWindowExA(0, "BUTTON", "表情", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 740, 808, 64, 40, hwnd, (HMENU)1072, NULL, NULL);
    g_file_btn = CreateWindowExA(0, "BUTTON", "文件", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 812, 808, 64, 40, hwnd, (HMENU)1073, NULL, NULL);
    g_mic_btn = CreateWindowExA(0, "BUTTON", "语音", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 668, 808, 64, 40, hwnd, (HMENU)1074, NULL, NULL);
    g_srv_mic_oldproc = (WNDPROC)SetWindowLongPtrA(g_mic_btn, GWLP_WNDPROC, (LONG_PTR)SrvMicBtnProc);
    g_chat_oldproc = (WNDPROC)SetWindowLongPtrA(g_chat_edit, GWLP_WNDPROC, (LONG_PTR)ChatEditProc);
    SetTimer(hwnd, SRV_VOICE_PREWARM, 600, NULL);   // 启动后延迟预热麦克风，不拖慢主窗创建
            g_send_notice_btn = CreateWindowExA(0, "BUTTON", "发送公告", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 1010, 762, 178, 40, hwnd, (HMENU)1006, NULL, NULL);
            g_status = CreateWindowExA(0, "STATIC", "服务器启动中...", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 790, 1200, 32, hwnd, NULL, NULL, NULL);
            refresh_all_fonts();
            edit_cue(g_pwd_edit, "服务器密码");
            edit_cue(g_ban_ip_edit, "要封禁的 IP");
            edit_cue(g_room_edit, "房间名");
            edit_cue(g_room_pwd_edit, "房间密码");
            edit_cue(g_notice_edit, "公告内容");
            edit_cue(g_chat_edit, "在这里输入发言，回车发送");
            SendMessageA(g_users, LB_SETITEMHEIGHT, 0, 26);
            SendMessageA(g_rooms, LB_SETITEMHEIGHT, 0, 26);
            for (HWND ch = GetWindow(hwnd, GW_CHILD); ch; ch = GetWindow(ch, GW_HWNDNEXT)) {
                char cls[64] = ""; GetClassNameA(ch, cls, 64);
                if (strcmp(cls, "Edit") == 0) SendMessageA(ch, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(10, 10));
            }
            rooms_map["大厅"] = {"大厅", false, ""}; rooms_map["技术"] = {"技术", false, ""}; rooms_map["闲聊"] = {"闲聊", false, ""}; rooms_map["游戏"] = {"游戏", false, ""}; rooms_map["音乐"] = {"音乐", false, ""};
            load_server_config();
            if (password_enabled) { SetWindowTextA(g_pwd_edit, server_password.c_str()); SendMessageA(g_pwd_check, BM_SETCHECK, BST_CHECKED, 0); SetWindowTextA(g_pwd_status, "密码: 已启用"); }
            update_lists();
            for (int ri = 0; ri < SendMessageA(g_rooms, LB_GETCOUNT, 0, 0); ri++) {
                char rb[256]; SendMessageA(g_rooms, LB_GETTEXT, ri, (LPARAM)rb); string rs(rb);
                if (rs.find("大厅") != string::npos) { SendMessageA(g_rooms, LB_SETCURSEL, ri, 0); break; }
            }
            if (g_log_title) SetWindowTextA(g_log_title, "聊天记录 - 大厅");

            thread([](){
                WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
                SOCKET ss = socket(AF_INET, SOCK_STREAM, 0);
                struct sockaddr_in addr; addr.sin_family = AF_INET; addr.sin_addr.s_addr = INADDR_ANY;
                BOOL reuse = TRUE;
                setsockopt(ss, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char*)&reuse, sizeof(reuse));
                bool bound = false;
                int start_port = g_pref_port;
                for (int p = start_port; p < start_port + 10; p++) {
                    addr.sin_port = htons((unsigned short)p);
                    if (bind(ss, (struct sockaddr*)&addr, sizeof(addr)) != SOCKET_ERROR) { g_port = p; g_listen_sock = ss; bound = true; break; }
                }
                if (!bound) {
                    add_log("端口 " + to_string(start_port) + "-" + to_string(start_port + 9) + " 全部被占用，请结束旧的服务器进程后重试", RGB(200, 50, 50));
                    server_running = false; return;
                }
                if (g_port != start_port) add_log("端口 " + to_string(start_port) + " 被占用，已自动改用 " + to_string(g_port), RGB(200, 130, 0));
                g_pref_port = g_port; save_server_config();
                listen(ss, MAX_CLIENTS + 10);
                char hostname[256]; gethostname(hostname, sizeof(hostname)); hostent* host = gethostbyname(hostname);
                if (host) { for (int i = 0; host->h_addr_list[i]; i++) { in_addr ip; memcpy(&ip, host->h_addr_list[i], sizeof(ip)); string ip_str = inet_ntoa(ip); if (ip_str != "127.0.0.1" && ip_str.find("169.254") != 0) { server_ip = ip_str; break; } } }
                SetWindowTextA(g_ip_label, ("服务器 IP: " + server_ip + "    端口: " + to_string(g_port)).c_str()); add_log("服务器已启动 IP: " + server_ip, RGB(0, 150, 0));
                while (server_running) {
                    SOCKET cs = accept(ss, nullptr, nullptr);
                    if (cs == INVALID_SOCKET) {
                        if (!server_running) break;
                        Sleep(10);
                        continue;
                    }
                    // v8.9.5: 认证之前就要挡住，否则扫描器每次连接都留一条线程
                    if (g_conn_threads.load() >= MAX_CONN_THREADS) {
                        DWORD busy_tmo = 1000;
                        setsockopt(cs, SOL_SOCKET, SO_SNDTIMEO, (const char*)&busy_tmo, sizeof(busy_tmo));
                        send_msg(cs, "[系统] 服务器繁忙，请稍后重试");
                        send_lock_drop(cs);
                        closesocket(cs);
                        continue;
                    }
                    bool full; { lock_guard<mutex> lock(clients_mutex); full = clients.size() >= MAX_CLIENTS; }
                    if (full) { send_msg(cs, "[系统] 已满！"); closesocket(cs); continue; }
                    thread(handle_client, cs).detach();
                }
            }).detach();
            
            thread(reminder_thread_func).detach(); thread(upload_cleanup_thread).detach(); thread(download_cleanup_thread).detach(); thread(msg_cleanup_thread).detach(); thread(udp_scan_thread).detach(); thread(presence_cleanup_thread).detach(); thread(user_list_refresh_thread).detach(); thread(game_tick_thread_func).detach(); thread(watch_cleanup_thread).detach();
            
            RECT rc; GetClientRect(hwnd, &rc); win_w = rc.right; win_h = rc.bottom; layout_server(win_w, win_h); SetTimer(hwnd, 2, 500, NULL);
            break;
        }
        case WM_ERASEBKGND: { return 1; }
        case WM_PAINT: {
            PAINTSTRUCT ps; HDC hdcp = BeginPaint(hwnd, &ps);
            RECT rcp; GetClientRect(hwnd, &rcp);
            FillRect(hdcp, &rcp, g_bg);
            draw_server_cards(hdcp, rcp.right, rcp.bottom);
            draw_title_strip(hdcp, rcp.right);
            { HBRUSH sb = CreateSolidBrush(COLOR_STATUS_BG); RECT sr = { 0, rcp.bottom - 32, rcp.right, rcp.bottom - 31 }; FillRect(hdcp, &sr, sb); DeleteObject(sb); }
            { int dy = rcp.bottom - 16; HBRUSH db = CreateSolidBrush(RGB(64, 196, 120)); HPEN dp = (HPEN)GetStockObject(NULL_PEN); HBRUSH dob = (HBRUSH)SelectObject(hdcp, db); HPEN dop = (HPEN)SelectObject(hdcp, dp); Ellipse(hdcp, 4, dy - 4, 12, dy + 4); SelectObject(hdcp, dob); SelectObject(hdcp, dop); DeleteObject(db); }
            EndPaint(hwnd, &ps);
            break;
        }
        case WM_DRAWITEM: {
            DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)lp;
            if (d->CtlType == ODT_BUTTON) { if (d->CtlID == 1081 || d->CtlID == 1082 || d->CtlID == 1083) draw_srv_tb_button(d); else draw_srv_button(d); }
            return TRUE;
        }
        case WM_SIZE: { win_w = LOWORD(lp); win_h = HIWORD(lp); layout_server(win_w, win_h); break; }
        case WM_TRAYICON: {
            if (lp == WM_LBUTTONDBLCLK) { ShowWindow(hwnd, SW_SHOW); SetForegroundWindow(hwnd); }
            else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
                POINT pt; GetCursorPos(&pt); HMENU hMenu = CreatePopupMenu();
                AppendMenuA(hMenu, MF_STRING, 4001, "显示窗口"); AppendMenuA(hMenu, MF_SEPARATOR, 0, NULL); AppendMenuA(hMenu, MF_STRING, 4002, "退出");
                SetForegroundWindow(hwnd); int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, NULL);
                DestroyMenu(hMenu); PostMessageA(hwnd, WM_NULL, 0, 0);
                if (cmd == 4001) { ShowWindow(hwnd, SW_SHOW); SetForegroundWindow(hwnd); }
                else if (cmd == 4002) { srv_quit(hwnd); }
            }
            break;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wp; HWND hCtrl = (HWND)lp;
            if (hCtrl == g_status) { SetTextColor(hdc, COLOR_STATUS_FG); SetBkColor(hdc, COLOR_STATUS_BG); return (LRESULT)g_status_bg; }
            char cls[64] = ""; GetClassNameA(hCtrl, cls, 64);
            if (strcmp(cls, "Static") == 0) {
                char txt[128] = ""; GetWindowTextA(hCtrl, txt, 128);
                if (strstr(txt, "在线用户") || strstr(txt, "房间列表") || strstr(txt, "聊天记录") || strstr(txt, "公告")) { SetTextColor(hdc, COLOR_SECTION_FG); SetBkColor(hdc, COLOR_PANEL_BG); return (LRESULT)g_panel_bg; }
            }
            SetTextColor(hdc, g_c_text); SetBkColor(hdc, COLOR_PANEL_BG); return (LRESULT)g_panel_bg;
        }
        case WM_CTLCOLORLISTBOX: { HDC hdc = (HDC)wp; SetTextColor(hdc, g_c_text); SetBkColor(hdc, COLOR_PANEL_BG); return (LRESULT)g_panel_bg; }
        case WM_CTLCOLOREDIT: { HDC hdc = (HDC)wp; SetTextColor(hdc, g_c_text); SetBkColor(hdc, COLOR_EDIT_BG); return (LRESULT)g_edit_bg; }
        case WM_TIMER: {
            if (wp == 2) { KillTimer(hwnd, 2); add_tray_icon(); }
            else if (wp == SRV_VOICE_PREWARM) { KillTimer(hwnd, SRV_VOICE_PREWARM); srv_voice_prewarm(); }
            else if (wp == SRV_VOICE_TIMER && g_srv_voice_rec) {
                DWORD el = GetTickCount() - g_srv_voice_start; int sec = (int)(el / 1000);
                if (sec >= 60) srv_voice_stop(true);
                else if (g_mic_btn) { char vb[32]; sprintf(vb, "● %ds", sec); SetWindowTextA(g_mic_btn, vb); }
            }
            break;
        }
        case MM_WIM_DATA: srv_voice_on_wim_data(wp, lp); return 0;
        case WM_COMMAND: {
            int id = LOWORD(wp);
            if (id == 1081) { ShowWindow(hwnd, SW_MINIMIZE); return 0; }
            if (id == 1082) { PostMessageA(hwnd, WM_CLOSE, 0, 0); return 0; }
            if (id == 1083) { save_server_config(); srv_quit(hwnd); return 0; }
            if (id == 2100) { open_server_settings(); return 0; }
            if (id == 1011 && HIWORD(wp) == LBN_SELCHANGE) {
                int ridx = SendMessageA(g_rooms, LB_GETCURSEL, 0, 0);
                if (ridx >= 0) {
                    char rb[256]; SendMessageA(g_rooms, LB_GETTEXT, ridx, (LPARAM)rb);
                    string rn(rb);
                    while (!rn.empty() && rn[0] == ' ') rn = rn.substr(1);
                    if (rn.length() > 2 && (unsigned char)rn[0] == 0xA1 && (unsigned char)rn[1] == 0xF4) rn = rn.substr(2);
                    size_t rp = rn.find("  ("); if (rp != string::npos) rn = rn.substr(0, rp);
                    while (!rn.empty() && rn.back() == ' ') rn.pop_back();
                    if (!rn.empty()) {
                        g_srv_chat_room = rn; g_srv_log_bottom = true;
                        if (g_log_title) SetWindowTextA(g_log_title, ("聊天记录 - " + rn).c_str());
                        if (g_log) { srv_log_layout(g_log); InvalidateRect(g_log, NULL, FALSE); }
                        update_lists();
                    }
                }
                return 0;
            }
            if (id == 1009) { MessageBoxA(hwnd, "服务器操作说明：\n\n• 顶部：设置访问密码、查看服务器 IP 与端口。\n• 在线用户：踢出、禁言、解禁、刷新列表。\n• 房间列表：新建房间（可设私密与密码）、删除房间。\n• 底部：封禁/解封 IP、查看黑名单、发布公告、管理员发言。\n• 「设置」：配置监听端口、服务器名称、AI 与 Supabase、外观主题。\n• 关闭窗口会最小化到系统托盘，右键托盘图标可退出服务器。", "服务器帮助", MB_OK | MB_ICONINFORMATION); return 0; }
            if (id == 1022) { bool d = (SendMessageA(g_dark_check, BM_GETCHECK, 0, 0) == BST_CHECKED); apply_server_theme(d); SetWindowTextA(g_dark_check, d ? "[√] 深色" : "深色"); return 0; }
            if (id == 1021) {
                bool checked = (SendMessageA(g_pwd_check, BM_GETCHECK, 0, 0) == BST_CHECKED); char pwd[256]; GetWindowTextA(g_pwd_edit, pwd, 256);
                if (checked) { if (strlen(pwd) == 0) { MessageBoxA(hwnd, "请输入密码", "提示", MB_OK); return 0; } server_password = pwd; password_enabled = true; SetWindowTextA(g_pwd_status, "密码: 已启用"); }
                else { password_enabled = false; server_password = ""; SetWindowTextA(g_pwd_edit, ""); SetWindowTextA(g_pwd_status, "密码: 未启用"); }
                save_server_config();
            }
            else if (id == 1006) { char n[512]; GetWindowTextA(g_notice_edit, n, 512); if (strlen(n) > 0) { broadcast_all("[公告] " + string(n)); SetWindowTextA(g_notice_edit, ""); } }
    else if (id == 1071) {
        char n[512]; GetWindowTextA(g_chat_edit, n, 512);
        string m = n;
        size_t a = m.find_first_not_of(" \t"); if (a != string::npos) m = m.substr(a); else m = "";
        size_t b = m.find_last_not_of(" \t"); if (b != string::npos) m = m.substr(0, b + 1);
        if (!m.empty()) {
            string room = g_srv_chat_room;
            int ridx = SendMessageA(g_rooms, LB_GETCURSEL, 0, 0);
            if (ridx >= 0) {
                char rb[256]; SendMessageA(g_rooms, LB_GETTEXT, ridx, (LPARAM)rb);
                string rn(rb);
                while (!rn.empty() && rn[0] == ' ') rn = rn.substr(1);
                if (rn.length() > 2 && (unsigned char)rn[0] == 0xA1 && (unsigned char)rn[1] == 0xF4) rn = rn.substr(2);
                size_t rp = rn.find("  ("); if (rp != string::npos) rn = rn.substr(0, rp);
                while (!rn.empty() && rn.back() == ' ') rn.pop_back();
                if (!rn.empty()) room = rn;
            }
            string mid = to_string(time(0)) + to_string(rand() % 1000);
            string display = "[" + mid + "]管理员: " + m;
            broadcast_room(display, room, INVALID_SOCKET);
            add_log(m, RGB(255, 255, 255), 1, "", room, "管理员", "", 1);
            SetWindowTextA(g_chat_edit, "");
        }
    }
    else if (id == 1072) {
        static const char* ec[] = {":)",":D","XD",";)",":3",":(",">:(",":O",":?",";P",":P","B)",":'(" ,"^_^","T_T",">_<"};
        static const char* el[] = {"微笑","大笑","笑哭","眨眼","卖萌","难过","生气","震惊","疑惑","调皮","吐舌","酷","哭泣","开心","大哭","害羞"};
        HMENU pop = CreatePopupMenu();
        for (int k = 0; k < 16; k++) AppendMenuA(pop, MF_STRING, 2000 + k, el[k]);
        POINT pt; GetCursorPos(&pt);
        int sel = TrackPopupMenu(pop, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
        DestroyMenu(pop);
        if (sel >= 2000 && sel < 2016) {
            string ins = ec[sel - 2000];
            SetFocus(g_chat_edit);
            SendMessageA(g_chat_edit, EM_REPLACESEL, TRUE, (LPARAM)ins.c_str());
        }
    }
    else if (id == 1073) {
        char fpath[MAX_PATH] = {0};
        OPENFILENAMEA ofn; ZeroMemory(&ofn, sizeof(ofn));
        ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd;
        ofn.lpstrFilter = "所有文件 (*.*)\0*.*\0"; ofn.lpstrFile = fpath; ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
        if (GetOpenFileNameA(&ofn)) {
            string fpath_s = fpath;
            string base_s = fpath; size_t sl0 = base_s.find_last_of("\\/"); if (sl0 != string::npos) base_s = base_s.substr(sl0 + 1);
            string room_s = g_srv_chat_room;
            int ridx = SendMessageA(g_rooms, LB_GETCURSEL, 0, 0);
            if (ridx >= 0) {
                char rb[256]; SendMessageA(g_rooms, LB_GETTEXT, ridx, (LPARAM)rb);
                string rn(rb);
                while (!rn.empty() && rn[0] == ' ') rn = rn.substr(1);
                if (rn.length() > 2 && (unsigned char)rn[0] == 0xA1 && (unsigned char)rn[1] == 0xF4) rn = rn.substr(2);
                size_t rp = rn.find("  ("); if (rp != string::npos) rn = rn.substr(0, rp);
                while (!rn.empty() && rn.back() == ' ') rn.pop_back();
                if (!rn.empty()) room_s = rn;
            }
            add_log("管理员正在发送文件: " + base_s + " ...", RGB(120, 120, 120), 0, "", room_s);
            thread([fpath_s, base_s, room_s]() {
                ifstream f(fpath_s, ios::binary | ios::ate);
                if (!f.is_open()) { add_log("发送文件失败，无法打开: " + base_s, RGB(200, 50, 50), 0, "", room_s); return; }
                streamoff fsz = f.tellg(); f.close();
                if (fsz < 0) fsz = 0;
                // 流式复制到「收到的文件」存档（64KB 缓冲，不一次性读入内存）；失败则直接用源路径发送
                string saved = srv_copy_media(fpath_s, base_s);
                string use_path = saved.empty() ? fpath_s : saved;
                dispatch_room_file(room_s, base_s, (long long)fsz, use_path, INVALID_SOCKET, "管理员");
                add_log_media("管理员", base_s, (long long)fsz, use_path, room_s);
            }).detach();
        }
    }
            else if (id == 1007) {
                char n[256], pwd[256]; GetWindowTextA(g_room_edit, n, 256); GetWindowTextA(g_room_pwd_edit, pwd, 256); bool priv = (SendMessageA(g_room_private_check, BM_GETCHECK, 0, 0) == BST_CHECKED);
                if (strlen(n) > 0) {
                    if (rooms_map.find(string(n)) == rooms_map.end()) {
                        rooms_map[string(n)] = {n, priv, priv ? string(pwd) : ""}; update_lists(); broadcast_room_list(); save_server_config();
                        SetWindowTextA(g_room_edit, ""); SetWindowTextA(g_room_pwd_edit, ""); add_log("创建房间: " + string(n), RGB(0, 150, 0));
                    } else MessageBoxA(hwnd, "房间已存在", "提示", MB_OK);
                }
            }
            else if (id == 1008) update_lists();
            else if (id == 1010) {
                int idx = SendMessageA(g_rooms, LB_GETCURSEL, 0, 0);
                if (idx >= 0) {
                    char b[256]; SendMessageA(g_rooms, LB_GETTEXT, idx, (LPARAM)b); string n(b);
                    while (!n.empty() && n[0] == ' ') n = n.substr(1);
                    if (n.length() > 2 && (unsigned char)n[0] == 0xA1 && (unsigned char)n[1] == 0xF4) n = n.substr(2);
                    size_t p1 = n.find("  ("); if (p1 != string::npos) n = n.substr(0, p1);
                    while (!n.empty() && n.back() == ' ') n.pop_back();
                    if (n == "大厅") { MessageBoxA(hwnd, "不能删除默认房间'大厅'！", "错误", MB_OK | MB_ICONERROR); return 0; }
                    if (MessageBoxA(hwnd, ("确定删除房间 '" + n + "'？").c_str(), "确认", MB_YESNO | MB_ICONWARNING) == IDYES) {
                        vector<SOCKET> moved; { lock_guard<mutex> lock(clients_mutex); for (SOCKET c : clients) if (users[c].room == n) moved.push_back(c); }
                        for (SOCKET c : moved) send_msg(c, "[SYSTEM] 房间已删除，你已移至大厅");
                        rooms_map.erase(n); broadcast_all(LC_TAG_ROOMDEL + n); broadcast_room_list(); update_lists(); broadcast_user_list();
                    }
                }
            }
            else if (id == 1003 || id == 1004 || id == 1005) {
                int idx = SendMessageA(g_users, LB_GETCURSEL, 0, 0);
                if (idx < 0) { MessageBoxA(hwnd, "请先选择用户！", "提示", MB_OK); break; }
                char b[256]; SendMessageA(g_users, LB_GETTEXT, idx, (LPARAM)b); string n(b);
                while (!n.empty() && n[0] == ' ') n = n.substr(1);
                if (n.length() > 2 && (unsigned char)n[0] == 0xA1 && (unsigned char)n[1] == 0xF1) n = n.substr(2);
                while (!n.empty() && n[0] == ' ') n = n.substr(1);
                size_t p1 = n.find("  ["); if (p1 != string::npos) n = n.substr(0, p1);
                while (!n.empty() && n.back() == ' ') n.pop_back();
                if (id == 1003) kick_user(n); else if (id == 1004) mute_user(n, true); else mute_user(n, false);
            }
            else if (id == 1100) { char ip[64]; GetWindowTextA(g_ban_ip_edit, ip, 64); if (strlen(ip) > 0) { ban_ip(ip, true); SetWindowTextA(g_ban_ip_edit, ""); } }
            else if (id == 1101) { char ip[64]; GetWindowTextA(g_ban_ip_edit, ip, 64); if (strlen(ip) > 0) { ban_ip(ip, false); SetWindowTextA(g_ban_ip_edit, ""); } }
            else if (id == 1102) { string list = "黑名单:\n"; { lock_guard<mutex> lock(g_banned_mutex); for (auto& ip : g_banned_ips) list += ip + "\n"; if (g_banned_ips.empty()) list += "(空)"; } MessageBoxA(hwnd, list.c_str(), "IP 黑名单", MB_OK); }
            else if (id == 2031) { if (current_font_size < 40) { current_font_size += 2; refresh_all_fonts(); layout_server(win_w, win_h); } }
            else if (id == 2032) { if (current_font_size > 10) { current_font_size -= 2; refresh_all_fonts(); layout_server(win_w, win_h); } }
            break;
        }
        case WM_NCCALCSIZE: { if (wp) return 0; break; }

        // v8.9.6: 限制最小尺寸，避免拖小后右侧房间/用户面板与底部按钮被整块裁掉
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mm = (MINMAXINFO*)lp;
            mm->ptMinTrackSize.x = 1100; mm->ptMinTrackSize.y = 820;
            return 0;
        }
        case WM_NCHITTEST: {
            POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) }; ScreenToClient(hwnd, &pt);
            RECT rc; GetClientRect(hwnd, &rc);
            int b = 8;
            bool L = pt.x < b, R = pt.x >= rc.right - b, T = pt.y < b, B = pt.y >= rc.bottom - b;
            if (T && L) return HTTOPLEFT; if (T && R) return HTTOPRIGHT;
            if (B && L) return HTBOTTOMLEFT; if (B && R) return HTBOTTOMRIGHT;
            if (L) return HTLEFT; if (R) return HTRIGHT;
            if (T) return HTTOP; if (B) return HTBOTTOM;
            if (pt.y < 42) return HTCAPTION;
            break;
        }
        case WM_CLOSE: { ShowWindow(hwnd, SW_HIDE); show_balloon(("局域网聊天服务器 v" MY_VERSION), "服务器已最小化到托盘"); return 0; }
        case WM_DESTROY: {
            remove_tray_icon(); if (g_listen_sock != INVALID_SOCKET) { closesocket(g_listen_sock); g_listen_sock = INVALID_SOCKET; }
            { lock_guard<mutex> lock(clients_mutex); for (SOCKET c : clients) closesocket(c); clients.clear(); }
            { lock_guard<recursive_mutex> lock(log_mutex); chat_log.close(); }
            DeleteObject(g_font); DeleteObject(g_title_font); DeleteObject(g_small_font); DeleteObject(g_section_font);
            DeleteObject(g_bg); DeleteObject(g_panel_bg); DeleteObject(g_edit_bg); DeleteObject(g_status_bg);
            PostQuitMessage(0); break;
        }
    }
    return DefWindowProc(hwnd, msg, wp, lp);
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

// ===== 服务器启动闪屏（v9.0.2 纯 GDI 自绘：先弹窗动画，再创建主窗）=====
static HWND g_ss_hwnd = NULL;
static DWORD g_ss_t0 = 0;
static bool g_ss_done = false;
static HICON g_ss_icon = NULL;
static int g_ss_dpi = 96;
#define SS_TIMER_ID 9101
static int ss_sc(int v) { return MulDiv(v, g_ss_dpi, 96); }
static float ss_ease_out_cubic(float t) { if (t < 0) t = 0; if (t > 1) t = 1; float u = 1.0f - t; return 1.0f - u * u * u; }
static float ss_ease_out_back(float t) { if (t < 0) t = 0; if (t > 1) t = 1; float c1 = 1.70158f, c3 = c1 + 1.0f, u = t - 1.0f; return 1.0f + c3 * u * u * u + c1 * u * u; }
static float ss_ease_in_out(float t) { if (t < 0) t = 0; if (t > 1) t = 1; return t < 0.5f ? 4.0f * t * t * t : 1.0f - powf(-2.0f * t + 2.0f, 3) / 2.0f; }
static HFONT ss_font(int px, int weight) { return CreateFontA(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, "微软雅黑"); }

static LRESULT CALLBACK SrvSplashProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_TIMER && wp == SS_TIMER_ID) {
        DWORD el = GetTickCount() - g_ss_t0;
        int alpha = 255;
        if (el < 280) alpha = (int)(255 * ss_ease_out_cubic(el / 280.0f));
        else if (el > 1750) { float k = (el - 1750) / 350.0f; if (k > 1) k = 1; alpha = (int)(255 * (1.0f - ss_ease_out_cubic(k))); }
        SetLayeredWindowAttributes(h, 0, (BYTE)alpha, LWA_ALPHA);
        InvalidateRect(h, NULL, FALSE);
        if (el >= 2150) { g_ss_done = true; DestroyWindow(h); }
        return 0;
    }
    if (msg == WM_LBUTTONDOWN) { g_ss_done = true; DestroyWindow(h); return 0; }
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
        HBRUSH glow1 = CreateSolidBrush(RGB(40, 84, 190)); HPEN np = (HPEN)GetStockObject(NULL_PEN);
        HBRUSH og1 = (HBRUSH)SelectObject(mem, glow1); HPEN op1 = (HPEN)SelectObject(mem, np);
        Ellipse(mem, -ss_sc(90), -ss_sc(110), ss_sc(150), ss_sc(130));
        Ellipse(mem, W - ss_sc(120), H - ss_sc(120), W + ss_sc(120), H + ss_sc(120));
        SelectObject(mem, og1); SelectObject(mem, op1); DeleteObject(glow1);
        DWORD el = GetTickCount() - g_ss_t0;
        float logoP = ss_ease_out_back(el / 620.0f); if (logoP < 0) logoP = 0; if (logoP > 1.15f) logoP = 1.15f;
        float ringP = ss_ease_out_cubic(el / 900.0f); if (ringP > 1) ringP = 1;
        int ccx = W / 2, ccy = ss_sc(106);
        for (int ri = 0; ri < 2; ri++) {
            int rr = (int)(ss_sc(72) * ringP) - ri * ss_sc(14);
            if (rr > ss_sc(4)) {
                HPEN pen = CreatePen(PS_SOLID, ss_sc(3), RGB(120, 172, 255));
                HPEN oldPen = (HPEN)SelectObject(mem, pen);
                HBRUSH oldBr = (HBRUSH)SelectObject(mem, GetStockObject(NULL_BRUSH));
                Ellipse(mem, ccx - rr, ccy - rr, ccx + rr, ccy + rr);
                SelectObject(mem, oldPen); SelectObject(mem, oldBr); DeleteObject(pen);
            }
        }
        int ls = (int)(ss_sc(72) * (0.6f + 0.4f * logoP));
        if (ls > 4) {
            HBRUSH wb = CreateSolidBrush(RGB(255, 255, 255));
            HBRUSH ow = (HBRUSH)SelectObject(mem, wb); HPEN op = (HPEN)SelectObject(mem, np);
            Ellipse(mem, ccx - ls / 2 - ss_sc(9), ccy - ls / 2 - ss_sc(9), ccx + ls / 2 + ss_sc(9), ccy + ls / 2 + ss_sc(9));
            SelectObject(mem, ow); SelectObject(mem, op); DeleteObject(wb);
            if (g_ss_icon) DrawIconEx(mem, ccx - ls / 2, ccy - ls / 2, g_ss_icon, ls, ls, 0, NULL, DI_NORMAL);
        }
        SetBkMode(mem, TRANSPARENT);
        HFONT fTitle = ss_font(ss_sc(23), FW_BOLD), fSub = ss_font(ss_sc(11), FW_NORMAL);
        HFONT fTip = ss_font(ss_sc(10), FW_NORMAL), fCopy = ss_font(ss_sc(9), FW_NORMAL);
        HFONT oldF = (HFONT)SelectObject(mem, fTitle); SetTextColor(mem, RGB(255, 255, 255));
        RECT tr = { 0, ss_sc(166), W, ss_sc(198) }; DrawTextA(mem, "局域网聊天服务器", -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(mem, fSub); SetTextColor(mem, RGB(196, 214, 255));
        RECT sr = { 0, ss_sc(200), W, ss_sc(220) }; DrawTextA(mem, "LAN CHAT SERVER · v" MY_VERSION, -1, &sr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(mem, fTip); SetTextColor(mem, RGB(206, 220, 248));
        float prog = ss_ease_in_out(el / 1500.0f); if (prog > 1) prog = 1;
        int bw = ss_sc(240), bh = ss_sc(6), bx = (W - bw) / 2, by = H - ss_sc(66);
        HBRUSH track = CreateSolidBrush(RGB(72, 94, 150)); HPEN np2 = (HPEN)GetStockObject(NULL_PEN);
        HBRUSH ot = (HBRUSH)SelectObject(mem, track); HPEN op2 = (HPEN)SelectObject(mem, np2);
        RoundRect(mem, bx, by, bx + bw, by + bh, bh / 2, bh / 2);
        SelectObject(mem, ot); SelectObject(mem, op2); DeleteObject(track);
        int fillw = (int)(bw * prog); if (fillw < bh) fillw = bh;
        HBRUSH fill = CreateSolidBrush(RGB(132, 192, 255));
        HBRUSH of = (HBRUSH)SelectObject(mem, fill); HPEN op3 = (HPEN)SelectObject(mem, np2);
        RoundRect(mem, bx, by, bx + fillw, by + bh, bh / 2, bh / 2);
        SelectObject(mem, of); SelectObject(mem, op3); DeleteObject(fill);
        RECT tipr = { 0, H - ss_sc(52), W, H - ss_sc(36) }; DrawTextA(mem, "正在启动服务器，请稍候…", -1, &tipr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(mem, fCopy); SetTextColor(mem, RGB(150, 170, 210));
        RECT cr = { 0, H - ss_sc(28), W, H - ss_sc(12) }; DrawTextA(mem, "2026 杨子 出品", -1, &cr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(mem, oldF);
        DeleteObject(fTitle); DeleteObject(fSub); DeleteObject(fTip); DeleteObject(fCopy);
        BitBlt(hdc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps); return 0;
    }
    if (msg == WM_DESTROY) { g_ss_hwnd = NULL; return 0; }
    return DefWindowProcA(h, msg, wp, lp);
}
static void ShowSrvSplash(HINSTANCE hi) {
    HDC dc0 = GetDC(NULL); g_ss_dpi = GetDeviceCaps(dc0, LOGPIXELSY); ReleaseDC(NULL, dc0);
    if (g_ss_dpi < 96) g_ss_dpi = 96;
    WNDCLASSA wc = {}; wc.lpfnWndProc = SrvSplashProc; wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "SrvStartupSplashV902"; wc.hbrBackground = NULL;
    RegisterClassA(&wc);
    int sw = ss_sc(460), sh = ss_sc(300);
    int sx = (GetSystemMetrics(SM_CXSCREEN) - sw) / 2, sy = (GetSystemMetrics(SM_CYSCREEN) - sh) / 2;
    g_ss_done = false; g_ss_t0 = GetTickCount();
    g_ss_icon = (HICON)LoadImageA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(1), IMAGE_ICON, ss_sc(96), ss_sc(96), LR_DEFAULTCOLOR);
    HWND hw = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, "SrvStartupSplashV902", "", WS_POPUP, sx, sy, sw, sh, NULL, NULL, hi, NULL);
    g_ss_hwnd = hw;
    HRGN rgn = CreateRoundRectRgn(0, 0, sw + 1, sh + 1, ss_sc(18), ss_sc(18)); SetWindowRgn(hw, rgn, TRUE);
    SetLayeredWindowAttributes(hw, 0, 0, LWA_ALPHA);
    ShowWindow(hw, SW_SHOW); UpdateWindow(hw);
    SetTimer(hw, SS_TIMER_ID, 16, NULL);
    MSG m;
    while (!g_ss_done) { if (GetMessage(&m, NULL, 0, 0) <= 0) break; TranslateMessage(&m); DispatchMessage(&m); }
    KillTimer(hw, SS_TIMER_ID);
    if (hw && IsWindow(hw)) DestroyWindow(hw);
    if (g_ss_icon) { DestroyIcon(g_ss_icon); g_ss_icon = NULL; }
}

// v9.0.2 #124: 启动后强制主窗到前台，避免被已打开的其他窗口压在底层；Windows 前台锁定时用 AttachThreadInput 绕过
static void force_main_foreground(HWND h) {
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
int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR, int nS) {
    HANDLE hOnce = CreateMutexA(NULL, TRUE, "LanChatServer_Single_v890");
    if (hOnce && GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxA(NULL, "服务器已经在运行了。\n请到系统托盘右键「退出」旧的那个，或直接使用已打开的服务器窗口。", "局域网聊天服务器", MB_OK | MB_ICONINFORMATION);
        return 0;
    }
    {
        char spath[MAX_PATH]; GetModuleFileNameA(NULL, spath, MAX_PATH);
        string sdir = spath; size_t sps = sdir.find_last_of("\\/");
        if (sps != string::npos) sdir = sdir.substr(0, sps + 1); else sdir = "";
        g_accounts_path = sdir + "accounts.dat";
        g_acc_set_path = sdir + "account_settings.dat";
        accounts_load();
        acc_settings_load();
    }
    load_winhttp_srv(); sb_init(); EnableDPIAware(); SetConsoleOutputCP(936); SetConsoleCP(936);
    INITCOMMONCONTROLSEX icex; icex.dwSize = sizeof(icex); icex.dwICC = ICC_STANDARD_CLASSES; InitCommonControlsEx(&icex);
    srand((unsigned int)time(0)); ai_key_load();
    ShowSrvSplash(hi);
    WNDCLASSA wc = {}; wc.lpfnWndProc = WndProc; wc.hInstance = hi; wc.lpszClassName = "SrvV883";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hbrBackground = CreateSolidBrush(COLOR_BG); RegisterClassA(&wc);
    g_hwnd = CreateWindowExA(0, "SrvV883", ("局域网聊天服务器 v" MY_VERSION), WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 1280, 900, NULL, NULL, hi, NULL);
    if (!g_hwnd) { MessageBoxA(NULL, "创建窗口失败！", "错误", MB_OK | MB_ICONERROR); return 1; }
    kill_gray_frame(g_hwnd);   // v8.9.6: 去掉选中时那圈灰边
    g_srv_round_corner = (cfg_read("srv_round") != "0");
    apply_srv_round(g_hwnd, g_srv_round_corner);
    ShowWindow(g_hwnd, nS); UpdateWindow(g_hwnd); force_main_foreground(g_hwnd); SetTimer(g_hwnd, 1, 3000, NULL);
    MSG m; while (GetMessage(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessage(&m); }
    if (g_listen_sock != INVALID_SOCKET) closesocket(g_listen_sock);
    ExitProcess(0);
    return 0;
}
