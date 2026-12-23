// 谁是卧底 / 狼人杀 / 剧本杀规则（v9.0.4 M3 从 server.cpp 拆出）。
#include "server_internal.h"
#include "protocol.h"
#include <windows.h>
#include <thread>
#include <cctype>
#include <cstdlib>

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

void uc_next(int gid);
static void uc_enter_vote(int gid);
void uc_settle(int gid);
void uc_check_votes(int gid);
static const char* wolf_role_name(int role);
static bool wolf_is_wolf(int role);
static bool wolf_is_god(int role);
void wolf_start(int gid, const string& cfg);
void wolf_settle(int gid);
static void wolf_night(int gid);
void wolf_tick_force(int gid);
void murder_start(int gid);
void murder_settle(int gid);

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

void uc_next(int gid) {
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

void uc_settle(int gid) {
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

void uc_check_votes(int gid) {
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

void uc_start(int gid) {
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
void wolf_submit(int gid, int idx, int target);
static void wolf_dawn(int gid);
static void wolf_dawn_finish(int gid);
static void wolf_settle_finish(int gid);
static bool wolf_on_death_locked(GRoom& r, int idx, int cause);
void wolf_do_shoot(int gid, int shooter, int target);
static void wolf_ai_shoot(int gid, int idx);
void wolf_shot_timeout(int gid);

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
void wolf_submit(int gid, int idx, int target) {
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

void wolf_do_shoot(int gid, int shooter, int target) {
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
void wolf_shot_timeout(int gid) {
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

void wolf_start(int gid, const string& cfg) {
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

void wolf_settle(int gid) {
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
void wolf_tick_force(int gid) {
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

void murder_start(int gid) {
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

void murder_settle(int gid) {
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
