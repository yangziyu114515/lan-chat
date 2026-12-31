// 服务器内部共享声明：结构体、游戏常量、跨模块函数与全局状态（v9.0.4 M3 拆分）。
#pragma once
#include <string>
#include <vector>
#include <map>
#include <set>
#include <utility>
#include <mutex>
#include <algorithm>
#include <deque>
#include <iterator>
#include <ctime>
#include <atomic>
#include <winsock2.h>
using namespace std;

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
#define GP_READY 6   // 狼人杀：房主已发起开局，等待全员确认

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
#define WR_WOLFWHITE 10  // 白狼王：白天可自爆带走一人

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
    bool m_starting = false;        // 剧本杀：AI 正在写本（防重复开局 / 阻塞连接线程）
    int wstage;                     // 狼人杀夜晚：0 等狼人，1 等神职
    int idiot_revealed;             // 白痴是否已翻牌（翻牌免死但失去投票权）
    vector<int> shot_queue;         // 待开枪的出局者下标（猎人/狼王）
    set<int> shot_done;             // 已进入开枪流程的人，防重复
    int shot_context;               // 开枪完成后续跑：0=夜间天亮，1=白天放逐，2=白狼王自爆后入夜
    time_t shot_deadline;           // 开枪等待超时时间戳
    // ===== 狼人杀 v9.0.7：确认门 / 板子 / 新角色 =====
    string wolf_cfg;                // 房主提交的原始板子配置（12 字段）
    string wolf_board;              // 广播用板子摘要（角色名+数量）
    set<string> ready_nicks;        // GP_READY 阶段已确认的玩家昵称（AI 开局即确认）
    vector<int> lovers;             // 丘比特情侣下标（2 个，-1=无）
    int knight_used;                // 骑士本局是否已决斗
    int white_used;                 // 白狼王本局是否已自爆
    vector<int> cupid_pick;         // 丘比特首夜已选的两个目标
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
    DWORD rt_anim_until = 0;         // 开枪/道具过场动画锁截止 tick（GetTickCount），在此之前 AI 不得行动、真人操作被拒
    vector<pair<string,string>> rt_sign_data;  // 真人玩家手写生死状笔迹（nick -> 点序列编码），供对手查看
};

// 跨模块共享全局状态（定义在 server.cpp）
extern map<int, GRoom> g_grooms;
extern recursive_mutex g_gmx;
extern string g_ai_model;
extern string g_ai_hard_model;

// 跨模块函数（定义在 server.cpp）
GRoom* game_room_of(int gid);
void send_msg(SOCKET, const string&);
void game_to_room(GRoom&, const string&);
void game_log(GRoom&, const string&);
void game_priv(GRoom&, int, const string&, const string&);
string game_ai(const string&, const string&, int, const string& use_model = "");

// 恶魔轮盘赌入口（定义在 server_roulette.cpp）
void rt_start(int gid);
void rt_tick(int gid);
void rt_after_leave(GRoom& r);
void rt_reset(GRoom& r);
void rt_do_action(int gid, int idx, const string& action);
void rt_do_item(int gid, int idx, int id);
void rt_begin_action(GRoom& r);
bool rt_all_humans_signed(GRoom& r);
void rt_broadcast(GRoom& r);

// 游戏共享辅助（定义在 server.cpp）
string game_clean(const string& s, size_t maxlen);
void game_state(GRoom& r);

// 谁是卧底 / 狼人杀 / 剧本杀入口（定义在 server_games.cpp）
void uc_start(int gid);
void uc_next(int gid);
void uc_settle(int gid);
void uc_check_votes(int gid);
void wolf_start(int gid, const string& cfg);
void wolf_ready(int gid, int idx);
void wolf_ready_cancel(int gid);
void wolf_duel(int gid, int idx, int target);
void wolf_explode(int gid, int idx, int target);
void wolf_cupid_submit(int gid, int idx, int a, int b);
void wolf_settle(int gid);
void wolf_tick_force(int gid);
void wolf_shot_timeout(int gid);
void wolf_submit(int gid, int idx, int target);
void wolf_do_shoot(int gid, int shooter, int target);
void murder_start(int gid);
void murder_settle(int gid);

struct RoomInfo { string name; bool is_private; string password; };
struct UserInfo { string nickname, room, ip; bool muted; time_t join_time, last_active; int message_count; int udp_port; };

// 连接表与辅助（定义在 server.cpp）
extern vector<SOCKET> clients;
extern map<SOCKET, UserInfo> users;
extern mutex clients_mutex;
extern atomic<bool> server_running;
bool conn_is_watch(SOCKET s);
void add_log(const string& msg, COLORREF clr = RGB(0, 0, 0), int kind = 0, const string& open_path = "", const string& room = "", const string& sender = "", const string& tm = "", int self = 0);

// 一起看信令入口（定义在 server_watch.cpp）
void watch_handle(SOCKET s, const string& nick, const string& msg);
void watch_on_disconnect(SOCKET s);
void watch_cleanup_thread();

// ===== WinHTTP 动态加载（类型/宏/指针，定义在 server.cpp）=====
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

extern pWinHttpOpen _WinHttpOpen;
extern pWinHttpConnect _WinHttpConnect;
extern pWinHttpOpenRequest _WinHttpOpenRequest;
extern pWinHttpSetOption _WinHttpSetOption;
extern pWinHttpSetTimeouts _WinHttpSetTimeouts;
extern pWinHttpSendRequest _WinHttpSendRequest;
extern pWinHttpReceiveResponse _WinHttpReceiveResponse;
extern pWinHttpQueryDataAvailable _WinHttpQueryDataAvailable;
extern pWinHttpReadData _WinHttpReadData;
extern pWinHttpCloseHandle _WinHttpCloseHandle;
extern pWinHttpAddRequestHeaders _WinHttpAddRequestHeaders;
extern pWinHttpQueryHeaders _WinHttpQueryHeaders;

// ===== Supabase 密钥回退（真实值见 gitignored secrets_local.h）=====
#if defined(__has_include)
#  if __has_include("secrets_local.h")
#    include "secrets_local.h"
#    define LC_SECRETS_LOCAL 1
#  endif
#endif
#ifndef LC_SECRETS_LOCAL
static const unsigned char SB_KEY_ENC[] = {0};
static const int SB_KEY_LEN = 0;
static const unsigned char SB_CT_ENC[] = {0};
static const int SB_CT_LEN = 0;
static const char* SB_URL_2 = "";
#endif

// 编码 / JSON / WinHTTP 辅助（定义在 server.cpp）
string utf8_to_gbk(const string& utf8);
string gbk_to_utf8(const string& gbk);
string url_encode(const string& s);
string json_escape(const string& s);
string json_get_string(const string& json, const string& key, size_t start = 0);
bool load_winhttp_srv();

// Supabase 桥接入口（定义在 server_supabase.cpp）
void sb_init();
bool sb_auth(const string& mode, const string& email, const string& pwd, const string& wantNick, string* out_nick, string* out_token, string* out_uid, string* out_err);
void sb_bind_account(const string& nick, const string& uid, const string& token);
void sb_unbind_account(const string& nick);
string sb_token_of(const string& nick);
string sb_history(const string& room, const string& beforeId, const string& bearer);
string sb_hist_lines(const string& js);
void sb_enqueue_message(const string& nick, const string& room, const string& text);

// ===== AI 调用段共享全局（定义在 server.cpp）=====
extern string g_ai_api_key;
extern string g_ai_system;
struct AIContext { vector<pair<string, string>> history; time_t last_active; };
extern map<string, AIContext> g_ai_contexts;
extern mutex g_ai_ctx_mutex;
extern map<string, bool> g_ai_stop;
extern mutex g_ai_stop_mutex;
extern map<string, RoomInfo> rooms_map;

// ===== AI 调用段入口（定义在 server_ai.cpp）=====
string http_post(const string& host, const string& path, const string& body, const string& content_type, const string& auth_header = "");
string ask_ai_with_context(const string& question, const string& nick, SOCKET requester);
