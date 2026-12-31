// 恶魔轮盘赌规则（v9.0.4 M3 从 server.cpp 拆出）：弹仓、血量、道具、回合与 AI 调度。
#include "server_internal.h"
#include "protocol.h"
#include <windows.h>
#include <thread>
#include <cctype>
#include <cstdlib>

// ==================== 恶魔轮盘赌（GT_ROULETTE）====================
// 复用游戏房间/玩家/日志/广播框架；枪膛、血量、回合等专属状态挂在 GRoom.rt_* 上。
static void rt_schedule_ai(int gid, int idx);
void rt_do_action(int gid, int idx, const string& action);

// 客户端开枪过场（转枪+闪光+结果字幕）与道具过场的保守服务端锁时长，
// 必须 >= 客户端动画时长，确保“动画没播完 AI 不会行动、真人也不能连点”。
static const DWORD RT_SHOT_ANIM_MS = 1700;
static const DWORD RT_ITEM_ANIM_MS = 1150;

static bool rt_anim_locked(const GRoom& r) {
    return (LONG)(GetTickCount() - r.rt_anim_until) < 0;
}
static void rt_lock_anim(GRoom& r, DWORD ms) {
    r.rt_anim_until = GetTickCount() + ms;
}
// AI 工作线程在不持锁状态下等待过场结束；房间失效/换人返回 false。
static bool rt_wait_anim(int gid, int idx, DWORD maxWaitMs) {
    DWORD start = GetTickCount();
    for (;;) {
        {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r = game_room_of(gid);
            if (!r || r->phase != GP_RT || r->turn != idx ||
                idx < 0 || idx >= (int)r->ps.size() || !r->ps[idx].alive) return false;
            if (!rt_anim_locked(*r)) return true;
        }
        if (GetTickCount() - start > maxWaitMs) return true;  // 兜底，避免异常卡死 AI
        Sleep(50);
    }
}

void rt_broadcast(GRoom& r) {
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

// 开枪过场信令：shooter=开枪者，target=目标（-1 视为朝自己），shell=1实弹/0空包，dmg=本次伤害
static void rt_broadcast_shot(GRoom& r, int shooter, int target, int shell, int dmg) {
    game_to_room(r, LC_TAG_RT_SHOT + to_string(shooter) + "|" + to_string(target) + "|" + to_string(shell) + "|" + to_string(dmg));
}

// 道具过场信令：使用者|道具id|目标座位（-1 无目标）
static void rt_broadcast_itemfx(GRoom& r, int idx, int id, int tgt) {
    game_to_room(r, LC_TAG_RT_ITEMFX + to_string(idx) + "|" + to_string(id) + "|" + to_string(tgt));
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

void rt_reset(GRoom& r) {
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
    // 实弹打完重新装填 = 一个回合：给所有存活玩家（含 AI）各随机补给 2 件（库存硬上限 8）
    if (r.phase == GP_RT) {
        for (size_t i = 0; i < r.ps.size(); i++) {
            if (r.ps[i].alive) {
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

// 查询自己是否已揭示当前膛位：1=实弹 0=空包 -1=未知
static int rt_known_current(GRoom& r, int idx) {
    if (idx < 0 || idx >= (int)r.rt_reveal.size()) return -1;
    for (size_t k = 0; k < r.rt_reveal[idx].size(); k++)
        if (r.rt_reveal[idx][k].first == 1) return r.rt_reveal[idx][k].second;
    return -1;
}

static bool rt_has_item(GRoom& r, int idx, int id) {
    if (idx < 0 || idx >= (int)r.ps.size()) return false;
    for (int v : r.ps[idx].rt_items) if (v == id) return true;
    return false;
}

// AI 选攻击/道具目标：优先真人玩家（保证对局交互，避免多人局 AI 互打、无视真人），
// 真人中选血量最低者；没有存活真人时才在 AI 之间选残血目标。
static int rt_pick_ai_target(GRoom& r, int idx) {
    int human = -1, humanBest = 99;
    int ai = -1, aiBest = 99;
    for (size_t i = 0; i < r.ps.size(); i++) {
        if ((int)i == idx || !r.ps[i].alive) continue;
        int h = (i < r.rt_hp.size()) ? r.rt_hp[i] : 4;
        if (!r.ps[i].is_ai) { if (h < humanBest) { humanBest = h; human = (int)i; } }
        else { if (h < aiBest) { aiBest = h; ai = (int)i; } }
    }
    return human >= 0 ? human : ai;
}

// AI 开枪前的道具使用：优先回血、看清膛位、化解已知实弹、控制对手。道具不占回合。
static void rt_ai_use_items(GRoom& r, int idx) {
    if (idx < 0 || idx >= (int)r.ps.size()) return;
    int myhp = (idx < (int)r.rt_hp.size()) ? r.rt_hp[idx] : 4;
    int opp = rt_pick_ai_target(r, idx);
    int opphp = (opp >= 0 && opp < (int)r.rt_hp.size()) ? r.rt_hp[opp] : 4;
    int shells = (int)r.rt_shells.size() - r.rt_pos;
    if (myhp < 4 && rt_has_item(r, idx, 3)) rt_do_item(r.id, idx, 3);            // 香烟：先把血抬起来
    if (rt_has_item(r, idx, 1)) rt_do_item(r.id, idx, 1);                        // 放大镜：看清当前膛位
    int known = rt_known_current(r, idx);
    if (known == 1) {                                                             // 已知实弹：先翻空，翻不了就退掉
        if (rt_has_item(r, idx, 7)) rt_do_item(r.id, idx, 7);
        else if (rt_has_item(r, idx, 2) && shells > 1) rt_do_item(r.id, idx, 2);
    }
    if (opp >= 0 && rt_has_item(r, idx, 4)) rt_do_item(r.id, idx, 4);            // 手铐：锁住对手下回合
    // 肾上腺素：对手身上有可偷道具时，偷过来立即使用
    if (rt_has_item(r, idx, 6) && opp >= 0 && !r.ps[opp].rt_items.empty())
        rt_do_item(r.id, idx, 6);
}

// 简单人机：纯本地启发式，结合已揭示膛位、血量对比与道具策略决定朝己/朝敌，保留少量随机失误。
static string rt_ai_easy(GRoom& r, int idx) {
    int live = 0, blank = 0;
    for (int i = r.rt_pos; i < (int)r.rt_shells.size(); i++) { if (r.rt_shells[i]) live++; else blank++; }
    int tot = live + blank;
    double p = tot > 0 ? (double)live / tot : 0.5;
    int myhp = (idx < (int)r.rt_hp.size()) ? r.rt_hp[idx] : 4;
    int opp = rt_pick_ai_target(r, idx);
    int opphp = (opp >= 0 && opp < (int)r.rt_hp.size()) ? r.rt_hp[opp] : 4;
    int known = rt_known_current(r, idx);
    bool saw_ready = (r.rt_sawed == idx);                 // 已锯枪管：下一发实弹双倍，优先打对手
    bool shoot_self;
    if (known == 1) shoot_self = false;                 // 已知实弹：绝不朝自己
    else if (known == 0) shoot_self = true;             // 已知空包：朝自己赌继续行动
    else if (saw_ready) shoot_self = false;              // 双倍在手：优先把这一发打到对手身上
    else if (opp >= 0 && opphp <= 1) shoot_self = false; // 对手濒死：优先集火收掉
    else if (myhp <= 1) shoot_self = (p <= 0.12);       // 残血：极保守，只有空包占绝对多数才赌自己
    else if (p >= 0.50) shoot_self = false;             // 实弹偏多：打对手（阈值由 .55 下调，更主动攻击）
    else if (p <= 0.20) shoot_self = true;              // 空包明显占优：才朝自己
    else shoot_self = (myhp >= opphp + 2 && p < 0.42);  // 中间区默认打对手；仅血量大幅领先且空包略多时赌自己
    if (!shoot_self && opp >= 0 && opphp <= 2 && rt_has_item(r, idx, 5))
        rt_do_item(r.id, idx, 5);                       // 打残血对手前先锯枪管，双倍伤害
    if (rand() % 100 < 3) shoot_self = true;            // 保留少量随机失误（由 6% 下调）
    if (shoot_self || opp < 0) return "self";
    return "enemy:" + to_string(opp);
}

static string rt_item_name(int id) {
    switch (id) {
        case 1: return "放大镜"; case 2: return "啤酒"; case 3: return "香烟";
        case 4: return "手铐";   case 5: return "手锯"; case 6: return "肾上腺素";
        case 7: return "逆转器"; case 8: return "过期药品"; case 9: return "手机";
        default: return "?";
    }
}

static string rt_items_desc(const vector<int>& inv) {
    string s;
    for (size_t k = 0; k < inv.size(); k++) { if (k) s += ","; s += rt_item_name(inv[k]); }
    return s.empty() ? "无" : s;
}

// 困难人机：把局面发给 DeepSeek（复用 g_ai_model / g_ai_hard_model），只取 self / enemy:座位号。
static string rt_ai_hard(int gid, int idx) {
    string state;
    vector<int> alive_seats;
    int prefer_human = -1;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_RT || r->turn != idx || idx >= (int)r->ps.size() || !r->ps[idx].alive) return "";
        int live = 0, blank = 0;
        for (int i = r->rt_pos; i < (int)r->rt_shells.size(); i++) { if (r->rt_shells[i]) live++; else blank++; }
        rt_ai_use_items(*r, idx);  // 云端决策前先做安全的道具预用（回血/看膛/控场）
        prefer_human = rt_pick_ai_target(*r, idx);  // 多人局优先真人
        int myhp = idx < (int)r->rt_hp.size() ? r->rt_hp[idx] : 4;
        state = "你的座位号(从0开始)=" + to_string(idx) + "，你的HP=" + to_string(myhp) + "。\n";
        state += "你持有道具：" + rt_items_desc(r->ps[idx].rt_items) + "。\n";
        int known = rt_known_current(*r, idx);
        state += "当前膛位你已知：" + string(known < 0 ? "未知" : (known == 1 ? "实弹（危险）" : "空包（安全）")) + "。\n";
        state += "剩余枪膛：实弹 " + to_string(live) + " 发，空包 " + to_string(blank) + " 发（顺序未知）。\n";
        state += (r->rt_sawed >= 0 ? "已锯短枪管：下一发实弹对" + r->ps[r->rt_sawed].nick + "造成双倍伤害。\n" : "");
        state += (r->rt_cuffed >= 0 ? "手铐已给" + r->ps[r->rt_cuffed].nick + "，其下回合将被跳过。\n" : "");
        state += "存活玩家：\n";
        for (size_t i = 0; i < r->ps.size(); i++) if (r->ps[i].alive) {
            alive_seats.push_back((int)i);
            state += "  座位" + to_string(i) + " " + r->ps[i].nick
                   + (r->ps[i].is_ai ? "（AI 机器人）" : "（真人玩家）")
                   + " HP=" + to_string(i < r->rt_hp.size() ? r->rt_hp[i] : 4)
                   + " 道具[" + rt_items_desc(r->ps[i].rt_items) + "]" + ((int)i == idx ? "（你）" : "") + "\n";
        }
    }
    string sys = "你是恶魔轮盘赌里的困难 AI 玩家，决策要稳健且有攻击性。规则：枪膛随机装实弹/空包、顺序未知，只知道剩余数量；"
        "朝自己开枪若为空包可继续行动，若为实弹掉1血并换边；朝对手开枪若为实弹对手掉1血，无论空实都换边；"
        "每人 4 点生命，血量归零淘汰，最后存活者胜。"
        "攻击优先级：场上有真人玩家时，必须优先朝真人玩家开枪（除非你已知当前膛位是空包，或空包占绝对多数需要朝自己续动），"
        "不要把火力浪费在其他 AI 机器人身上，也不要反复朝自己开枪。"
        "策略提示：残血不要轻易朝自己；实弹偏多时优先打对手；已知当前是实弹绝不朝自己，已知空包可朝自己继续行动；"
        "对手残血时优先集火；若已锯短枪管（双倍伤害），优先把这一发打到对手身上；你血量落后于对手时不要盲目赌自己。"
        "只输出一个动作，不要解释、不要引号：朝自己输出 self；朝某对手输出 enemy:座位号（例如 enemy:1）。";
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
            if (!num.empty()) {
                int v = atoi(num.c_str());
                bool ok = (v != idx);
                for (int s : alive_seats) if (s == v) { ok = true; break; }
                if (ok) {
                    // 多人局：模型若选了其他 AI，改判为优先真人目标（2 人局目标本来就唯一，不受影响）
                    if (prefer_human >= 0 && prefer_human != idx && v != prefer_human)
                        return "enemy:" + to_string(prefer_human);
                    return "enemy:" + num;
                }
            }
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
        // 1) 等上一段开枪/道具过场播完，避免 AI 抢跑
        if (!rt_wait_anim(gid, idx, 4000)) {
            lock_guard<recursive_mutex> lk(g_gmx);
            GRoom* r0 = game_room_of(gid);
            if (r0 && r0->rt_busy == idx) r0->rt_busy = -1;
            return;
        }
        // 2) 伪思考时间：简单 AI 短一些，困难 AI 更久（云端决策耗时另计）
        DWORD thinkMs = (level == 1) ? (1300 + rand() % 1400) : (800 + rand() % 900);
        Sleep(thinkMs);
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
            if (r) { rt_ai_use_items(*r, idx); act = rt_ai_easy(*r, idx); }
        }
        // 3) AI 预用道具的过场也要播完，再开枪
        rt_wait_anim(gid, idx, 4000);
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (r) {
            r->rt_busy = -1;
            if (r->phase == GP_RT && r->turn == idx && idx < (int)r->ps.size() && r->ps[idx].alive && !act.empty()) {
                string desc = "朝自己开枪";
                if (act.rfind("enemy:", 0) == 0) {
                    int tv = atoi(act.c_str() + 6);
                    if (tv >= 0 && tv < (int)r->ps.size()) desc = "朝「" + r->ps[tv].nick + "」开枪";
                }
                game_log(*r, "AI「" + r->ps[idx].nick + "」决策：" + desc);
                rt_do_action(gid, idx, act);
            }
        }
    }).detach();
}

// 所有存活真人是否都已手写签署生死状（AI 无需签名）
bool rt_all_humans_signed(GRoom& r) {
    for (size_t i = 0; i < r.ps.size(); i++)
        if (!r.ps[i].is_ai && r.ps[i].alive && !r.ps[i].rt_signed) return false;
    return true;
}

// 签齐后正式开局：随机先手、广播、若先手是 AI 则调度
void rt_begin_action(GRoom& r) {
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
void rt_do_action(int gid, int idx, const string& action) {
    lock_guard<recursive_mutex> lk(g_gmx);
    GRoom* r = game_room_of(gid);
    if (!r || r->type != GT_ROULETTE || r->phase != GP_RT) return;
    if (!r->rt_action_started) { if (idx >= 0 && idx < (int)r->ps.size() && !r->ps[idx].is_ai) send_msg(r->ps[idx].sock, "[RT_PRIV]生死状尚未全部签署，签完后才能行动"); return; }
    if (idx < 0 || idx >= (int)r->ps.size() || !r->ps[idx].alive || idx != r->turn) return;
    if (!r->ps[idx].is_ai && !r->ps[idx].rt_signed) {  // 先开局后签：未签真人禁止开枪
        send_msg(r->ps[idx].sock, "[RT_PRIV]请先在对局中手写签署生死状，再开枪");
        return;
    }
    if (!r->ps[idx].is_ai && rt_anim_locked(*r)) {
        send_msg(r->ps[idx].sock, "[RT_PRIV]开枪动画播放中，请稍候…");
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
    rt_lock_anim(*r, RT_SHOT_ANIM_MS);   // 锁到客户端开枪过场播完，AI 调度会等待此时间
    int shell = r->rt_shells[r->rt_pos++];
    if (shell) { if (r->rt_live > 0) r->rt_live--; } else { if (r->rt_blank > 0) r->rt_blank--; }  // 开枪消耗一发，实时递减剩余实/空计数
    rt_reveal_shift(*r);  // 膛位前移，私密揭示的槽位序号同步 -1
    r->round++;
    string me = r->ps[idx].nick;
    int dmg = 0;
    int eff_target = (action == "self") ? idx : target;
    if (action == "self") {
        if (shell == 1) {
            dmg = (r->rt_sawed == idx) ? 2 : 1;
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
            dmg = (r->rt_sawed == idx) ? 2 : 1;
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
    rt_broadcast_shot(*r, idx, eff_target, shell, dmg);
    if (r->phase == GP_RT && r->rt_pos >= (int)r->rt_shells.size()) rt_reload(*r);
    rt_broadcast(*r);
}

// 发放道具：库存硬上限 8，超出不再添加（装填回合随机发放，种类可重复，id 1~9）
static void rt_give_item(GRoom& r, int idx, int id) {
    if (idx < 0 || idx >= (int)r.ps.size()) return;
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
void rt_do_item(int gid, int idx, int id) {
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
    if (!r->ps[idx].is_ai && rt_anim_locked(*r)) {
        send_msg(r->ps[idx].sock, "[RT_PRIV]道具动画播放中，请稍候…");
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
        rt_broadcast_itemfx(*r, idx, id, tgt);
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
        rt_broadcast_itemfx(*r, idx, 6, tgt);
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
    if (id != 4 && id != 6) rt_broadcast_itemfx(*r, idx, id, -1);
    rt_lock_anim(*r, RT_ITEM_ANIM_MS);   // 道具过场锁（id=6 递归调用会再刷一次）
    if (r->rt_pos >= (int)r->rt_shells.size()) rt_reload(*r);  // 啤酒退掉最后一发后弹仓为空，立即装填
    rt_broadcast(*r);
    rt_send_items(gid, idx);
}

void rt_start(int gid) {
    lock_guard<recursive_mutex> lk(g_gmx);
    GRoom* r = game_room_of(gid);
    if (!r || r->type != GT_ROULETTE) return;
    int humans = 0;
    for (size_t i = 0; i < r->ps.size(); i++) if (!r->ps[i].is_ai) humans++;
    if (r->ps.size() != 2 && r->ps.size() != 4) { send_msg(r->ps[0].sock, "[GAME_ERR]恶魔轮盘赌需要 2 或 4 名玩家（可加人机补位）"); return; }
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
    game_log(*r, "★ 恶魔轮盘赌开始！每人 4 点血；每次实弹打完重新装填（一回合）时，存活者各随机获得 2 件道具（库存上限 8）；请所有真人玩家手写签署生死状，全部签署后正式开始行动 ★");
    rt_broadcast(*r);
    for (size_t i = 0; i < r->ps.size(); i++) if (!r->ps[i].is_ai) rt_send_items(r->id, (int)i);
    // 待签阶段不设先手、不调度 AI；全部真人签齐后由 [RT_SIGN] 调 rt_begin_action
}

// 每秒兜底：AI 调度丢失重发；真人 30s 不动由简单 AI 代打，避免卡死。
void rt_tick(int gid) {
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
        bool unsigned_human = false, anim_busy = false;
        { lock_guard<recursive_mutex> lk(g_gmx); GRoom* r = game_room_of(gid);
          if (r && turn >= 0 && turn < (int)r->ps.size() && !r->ps[turn].is_ai && !r->ps[turn].rt_signed) unsigned_human = true;
          if (r) anim_busy = rt_anim_locked(*r);
        }
        if (unsigned_human) return;  // 等待真人手写签署生死状，不被简单 AI 代打
        if (anim_busy) return;      // 上一段过场未播完，本秒不超时，下一秒再判
        string act;
        { lock_guard<recursive_mutex> lk(g_gmx); GRoom* r = game_room_of(gid); if (r) act = rt_ai_easy(*r, turn); }
        if (!act.empty()) rt_do_action(gid, turn, act);
    }
}

// 进行中有人退出：同步血量、必要时结束或推进。
void rt_after_leave(GRoom& r) {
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
