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
