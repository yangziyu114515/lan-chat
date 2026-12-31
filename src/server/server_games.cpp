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
static void wolf_begin(int gid);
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
    case WR_WOLFWHITE:return "白狼王";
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

// 狼人阵营：普通狼 + 狼王 + 白狼王
static bool wolf_is_wolf(int role) { return role == GR_WOLF || role == WR_WOLFKING || role == WR_WOLFWHITE; }
// 好人神职（屠边判定用）
static bool wolf_is_god(int role) {
    return role == GR_SEER || role == GR_WITCH || role == WR_HUNTER ||
           role == WR_GUARD || role == WR_IDIOT || role == WR_KNIGHT || role == WR_CUPID;
}

// 本局板子：特殊角色各至多 1 个；wolf=普通狼数量（不含狼王/白狼王），civil=平民数量
struct WolfBoard {
    int wk = 0, seer = 0, witch = 0, hunter = 0, guard = 0;
    int idiot = 0, knight = 0, cupid = 0, wwhite = 0;
    int civil = 0, wolf = 0;
};

// 按人数给一套平衡推荐板（客户端也有同构默认值，服务端兜底）
static WolfBoard wolf_recommend(int n) {
    WolfBoard b;
    b.seer = 1; b.witch = 1;
    if (n >= 6) b.hunter = 1;
    if (n >= 7) b.guard = 1;
    if (n >= 8) b.idiot = 1;
    if (n >= 9) b.knight = 1;
    if (n >= 10) b.cupid = 1;
    int wolf_total = (n <= 6) ? 2 : (n <= 9 ? 3 : (n <= 12 ? 4 : 5));
    int gods = b.seer + b.witch + b.hunter + b.guard + b.idiot + b.knight + b.cupid;
    b.civil = n - wolf_total - gods;
    // 人数太紧时从最可选的神开始砍，保证平民数非负
    int* optGods[] = { &b.cupid, &b.knight, &b.idiot, &b.guard, &b.hunter };
    for (int k = 0; k < 5 && b.civil < 0; k++) { if (*optGods[k]) { *optGods[k] = 0; b.civil++; } }
    if (b.civil < 0) b.civil = 0;
    if (wolf_total >= 3 && n >= 7) b.wk = 1;
    if (wolf_total >= 4 && n >= 11) b.wwhite = 1;
    b.wolf = wolf_total - b.wk - b.wwhite;
    if (b.wolf < 1) b.wolf = 1;
    return b;
}

// 解析开局 cfg。新格式 12 字段：
// 狼王,预言家,女巫,猎人,守卫,白痴,骑士,丘比特,白狼王,平民数,普通狼数,版本=1
// 旧格式 7 字段：狼(固定),狼王,预言家,女巫,猎人,守卫,白痴（剩余全狼、无平民）
static bool wolf_parse_cfg(const string& cfg, int n, WolfBoard& b, string& err) {
    vector<int> v;
    {
        string cur;
        for (size_t i = 0; i <= cfg.size(); i++) {
            char c = (i < cfg.size()) ? cfg[i] : ',';
            if (c == ',') { if (!cur.empty()) v.push_back(atoi(cur.c_str())); cur.clear(); }
            else if (c >= '0' && c <= '9') cur.push_back(c);
        }
    }
    if (v.empty()) { b = wolf_recommend(n); return true; }
    if ((int)v.size() >= 12) {
        b.wk = v[0]; b.seer = v[1]; b.witch = v[2]; b.hunter = v[3]; b.guard = v[4];
        b.idiot = v[5]; b.knight = v[6]; b.cupid = v[7]; b.wwhite = v[8];
        b.civil = v[9]; b.wolf = v[10];
    } else if ((int)v.size() >= 7) {
        b.wk = v[1]; b.seer = v[2]; b.witch = v[3]; b.hunter = v[4]; b.guard = v[5]; b.idiot = v[6];
        int gods = b.seer + b.witch + b.hunter + b.guard + b.idiot;
        int wolf_total = n - gods;
        b.wolf = wolf_total - b.wk;
        b.civil = 0;
        if (b.wolf < 1) b.wolf = 1;
    } else {
        b = wolf_recommend(n);
        return true;
    }
    int toggles[] = { b.wk, b.seer, b.witch, b.hunter, b.guard, b.idiot, b.knight, b.cupid, b.wwhite };
    for (int t : toggles) if (t != 0 && t != 1) { err = "角色开关参数不合法"; return false; }
    if (b.civil < 0 || b.wolf < 0) { err = "人数配置不能为负数"; return false; }
    int gods = b.seer + b.witch + b.hunter + b.guard + b.idiot + b.knight + b.cupid;
    int total = b.wolf + b.wk + b.wwhite + gods + b.civil;
    if (total != n) { err = "板子人数合计 " + to_string(total) + " 与房间人数 " + to_string(n) + " 不一致"; return false; }
    if (b.wolf + b.wk + b.wwhite < 1) { err = "至少要有 1 个狼人阵营玩家"; return false; }
    return true;
}

static string wolf_board_text(const WolfBoard& b) {
    string s = "狼×" + to_string(b.wolf);
    if (b.wk) s += " 狼王";
    if (b.wwhite) s += " 白狼王";
    if (b.seer) s += " 预言家";
    if (b.witch) s += " 女巫";
    if (b.hunter) s += " 猎人";
    if (b.guard) s += " 守卫";
    if (b.idiot) s += " 白痴";
    if (b.knight) s += " 骑士";
    if (b.cupid) s += " 丘比特";
    if (b.civil) s += " 平民×" + to_string(b.civil);
    return s;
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
void wolf_cupid_submit(int gid, int idx, int a, int b);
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
    } else if (role == WR_CUPID) {
        if (cand.size() >= 2) {
            int a = cand[rand() % (int)cand.size()];
            int b = cand[rand() % (int)cand.size()];
            while (b == a) b = cand[rand() % (int)cand.size()];
            wolf_cupid_submit(gid, idx, a, b);
        } else wolf_submit(gid, idx, -1);
        return;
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
                    if (r->roles[k] == WR_CUPID && r->round == 1 && r->cupid_pick.empty()) r->night_pending.insert((int)k);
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

// 丘比特首夜连情侣：a、b 为两个不同的存活玩家（可含丘比特自己）
void wolf_cupid_submit(int gid, int idx, int a, int b) {
    bool dawn = false;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_NIGHT || r->wstage != 1) return;
        if (idx < 0 || idx >= (int)r->ps.size() || !r->ps[idx].alive) return;
        if (r->roles[idx] != WR_CUPID || r->night_act[idx] != -1) return;
        if (a < 0 || b < 0 || a >= (int)r->ps.size() || b >= (int)r->ps.size() ||
            a == b || !r->ps[a].alive || !r->ps[b].alive) return;
        r->lovers = { a, b };
        r->cupid_pick = { a, b };
        r->night_act[idx] = a;
        r->night_pending.erase(idx);
        game_priv(*r, idx, "丘比特：姻缘已牵",
                  "你让 " + r->ps[a].nick + " 与 " + r->ps[b].nick + " 成为情侣。\n"
                  "情侣中一人出局，另一人会殉情（殉情不能开枪）。");
        game_log(*r, "—— 丘比特在夜色中牵起了红线 ——");
        game_state(*r);
        if (r->night_pending.empty()) dawn = true;
    }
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

// 情侣殉情：dead 出局后若其情侣仍存活，一并带走（殉情死亡不再触发开枪）。假定持锁。
static void wolf_lover_chain_locked(GRoom& r, int dead) {
    if (r.lovers.size() != 2 || dead < 0) return;
    int other = -1;
    if (r.lovers[0] == dead) other = r.lovers[1];
    else if (r.lovers[1] == dead) other = r.lovers[0];
    if (other >= 0 && other < (int)r.ps.size() && r.ps[other].alive && other != dead) {
        r.ps[other].alive = false;
        game_log(r, r.ps[dead].nick + " 出局，情侣 " + r.ps[other].nick + " 选择殉情");
        wolf_on_death_locked(r, other, 4);
    }
}

// 开枪完成后若队列已空，按上下文续跑：0=夜间天亮，1=白天放逐，2=白狼王自爆后入夜
static void wolf_resume_after_shot(int gid, int ctx) {
    if (ctx == 0) wolf_dawn_finish(gid);
    else if (ctx == 2) wolf_night(gid);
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
            wolf_lover_chain_locked(*r, target);   // 情侣殉情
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
            wolf_lover_chain_locked(*r, v);
            if (!r->shot_queue.empty()) need_shoot = true;
        }
        if (r->witch_poison >= 0 && r->witch_poison < (int)r->ps.size() && r->ps[r->witch_poison].alive) {
            int v = r->witch_poison;
            r->ps[v].alive = false;
            dead += (dead.empty() ? "" : "、") + r->ps[v].nick;
            if (wolf_on_death_locked(*r, v, 1)) need_shoot = true;  // 被毒不能开枪
            wolf_lover_chain_locked(*r, v);
            if (!r->shot_queue.empty()) need_shoot = true;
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
            } else if (ro == WR_CUPID && r->round == 1) {
                game_priv(*r, (int)i, "你的身份：丘比特", "首夜请依次点两名玩家，把他们结为情侣（可包含你自己）。");
            } else if (ro == GR_WITCH && (r->heal_left > 0 || r->poison_left > 0)) {
                game_priv(*r, (int)i, "你的身份：女巫", "解药 " + to_string(r->heal_left) + " 瓶，毒药 " +
                          to_string(r->poison_left) + " 瓶。\n刀口出来后会单独通知你：点被刀的人=救，点别人=毒，点自己=这夜不动。");
            } else {
                game_priv(*r, (int)i, "你的身份：" + string(wolf_role_name(ro)),
                          "你没有夜间行动，天亮后靠发言和投票找出狼人。" +
                          string(ro == WR_KNIGHT ? "\n你是骑士：白天发言阶段可用「骑士决斗」。" : "") +
                          string(ro == WR_HUNTER ? "\n你是猎人：出局时可开枪带走一人。" : "") +
                          string(ro == WR_IDIOT ? "\n你是白痴：被放逐时翻牌免死，但失去投票权。" : ""));
            }
        }
        game_state(*r);
        for (int k : r->night_pending) if (r->ps[k].is_ai) aiw.push_back(k);
    }
    for (int k : aiw) thread([=]() { wolf_ai_act(gid, k, rs); }).detach();
}

// 房主点开始：校验板子并进入 GP_READY，所有玩家确认后才由 wolf_begin 发牌开局
void wolf_start(int gid, const string& cfg) {
    int n = 0;
    WolfBoard board;
    string err;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->started) return;
        if (r->phase == GP_READY) { game_log(*r, "正在等待玩家确认开局，请勿重复发起"); return; }
        n = (int)r->ps.size();
        if (n < 5) { game_log(*r, "狼人杀至少 5 人才好开局，现在 " + to_string(n) + " 个，点「加 AI」补人"); return; }
        if (n > 16) { game_log(*r, "狼人杀最多 16 人，当前 " + to_string(n) + " 人"); return; }
        if (!wolf_parse_cfg(cfg, n, board, err)) { game_log(*r, "开局配置无效：" + err); return; }
        r->wolf_cfg = cfg;
        r->wolf_board = wolf_board_text(board);
        r->phase = GP_READY;
        r->ready_nicks.clear();
        for (auto& p : r->ps) if (p.is_ai) r->ready_nicks.insert(p.nick);  // AI 自动确认
        game_log(*r, "房主发起开局，本局板子：" + r->wolf_board + "。请所有玩家点「确认开局」。");
        game_state(*r);
    }
}

void wolf_ready(int gid, int idx) {
    bool begin = false;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_READY) return;
        if (idx < 0 || idx >= (int)r->ps.size()) return;
        r->ready_nicks.insert(r->ps[idx].nick);
        bool all = true;
        for (auto& p : r->ps) if (!r->ready_nicks.count(p.nick)) { all = false; break; }
        game_state(*r);
        if (all) begin = true;
    }
    if (begin) wolf_begin(gid);
}

void wolf_ready_cancel(int gid) {
    lock_guard<recursive_mutex> lk(g_gmx);
    GRoom* r = game_room_of(gid);
    if (!r || r->phase != GP_READY) return;
    r->phase = GP_WAIT;
    r->ready_nicks.clear();
    r->wolf_board.clear();
    game_log(*r, "房主取消了开局确认，可调整角色后重新发起");
    game_state(*r);
}

static string wolf_role_tip(int role) {
    switch (role) {
    case GR_WOLF: return "夜晚和队友一起刀人，白天伪装成好人。";
    case WR_WOLFKING: return "你是狼王：被放逐或被刀出局时可开枪带走一人（被女巫毒死不能开枪）。";
    case WR_WOLFWHITE: return "你是白狼王：白天发言阶段可点「白狼自爆」，立即出局并带走一名玩家。";
    case GR_SEER: return "每晚可查验一名玩家是好人还是狼人，结果只发给你。";
    case GR_WITCH: return "解药、毒药各一瓶：解药救当夜被刀者，毒药毒杀一人，同一夜只能用一瓶。";
    case WR_HUNTER: return "被放逐或被刀出局时可开枪带走一人（被女巫毒死不能开枪）。";
    case WR_GUARD: return "每晚守护一人（可守自己），被守护者当夜不会被狼刀死；不能连续两晚守同一人。";
    case WR_IDIOT: return "被放逐时翻牌免死，但从此失去投票权。";
    case WR_KNIGHT: return "白天发言阶段可决斗一次：点「骑士决斗」再点一名玩家；对方是狼则狼死，是好人则你死。";
    case WR_CUPID: return "首夜先选择两名玩家结为情侣；情侣一人出局，另一人会殉情（殉情不能开枪）。";
    default: return "你没有夜间行动，白天靠发言和投票找出所有狼人。";
    }
}

// 全员确认后正式发牌开局（由 wolf_ready 调用）
static void wolf_begin(int gid) {
    WolfBoard board;
    string err;
    int n = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_READY) return;
        n = (int)r->ps.size();
        if (!wolf_parse_cfg(r->wolf_cfg, n, board, err)) {
            game_log(*r, "开局配置无效：" + err);
            r->phase = GP_WAIT; r->ready_nicks.clear();
            game_state(*r);
            return;
        }
        vector<int> deck;
        auto add_role = [&](int role, int cnt) { for (int i = 0; i < cnt; i++) deck.push_back(role); };
        add_role(GR_WOLF, board.wolf);
        add_role(WR_WOLFKING, board.wk);
        add_role(WR_WOLFWHITE, board.wwhite);
        add_role(GR_SEER, board.seer);
        add_role(GR_WITCH, board.witch);
        add_role(WR_HUNTER, board.hunter);
        add_role(WR_GUARD, board.guard);
        add_role(WR_IDIOT, board.idiot);
        add_role(WR_KNIGHT, board.knight);
        add_role(WR_CUPID, board.cupid);
        add_role(GR_CIVIL, board.civil);
        for (int i = (int)deck.size() - 1; i > 0; i--) { int j = rand() % (i + 1); int t = deck[i]; deck[i] = deck[j]; deck[j] = t; }

        r->roles = deck;
        r->started = true;
        r->phase = GP_NIGHT;
        r->round = 0;
        r->turn = 0;
        r->heal_left = 1; r->poison_left = 1;
        r->seer_seen.clear();
        r->wolf_kill = -1; r->wolf_saved = 0; r->witch_poison = -1;
        r->idiot_revealed = 0;
        r->knight_used = 0; r->white_used = 0;
        r->lovers = { -1, -1 }; r->cupid_pick.clear();
        r->ready_nicks.clear();
        r->shot_queue.clear(); r->shot_done.clear(); r->shot_context = 0; r->shot_deadline = 0;
        for (auto& q : r->ps) { q.alive = true; q.votes = 0; q.voted = false; q.say.clear(); }
        game_log(*r, "狼人杀开局：" + to_string(n) + " 人，板子：" + r->wolf_board);
        for (int i = 0; i < n; i++) {
            string tip = "本局你的身份是【" + string(wolf_role_name(r->roles[i])) + "】。" + wolf_role_tip(r->roles[i]);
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
            wolf_on_death_locked(*r, best, 2);
            wolf_lover_chain_locked(*r, best);
            if (!r->shot_queue.empty()) {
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

// 骑士白天决斗：对方是狼则狼死，是好人则骑士死；每局一次
void wolf_duel(int gid, int idx, int target) {
    bool advance = false, over = false;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_SPEAK) return;
        if (idx < 0 || idx >= (int)r->ps.size() || !r->ps[idx].alive) return;
        if (r->roles[idx] != WR_KNIGHT || r->knight_used) return;
        if (target < 0 || target >= (int)r->ps.size() || target == idx || !r->ps[target].alive) return;
        r->knight_used = 1;
        bool target_wolf = wolf_is_wolf(r->roles[target]);
        int dead = target_wolf ? target : idx;
        r->ps[dead].alive = false;
        if (target_wolf)
            game_log(*r, r->ps[idx].nick + "（骑士）发动决斗，" + r->ps[target].nick + " 是狼人，被处决");
        else
            game_log(*r, r->ps[idx].nick + "（骑士）决斗失败，" + r->ps[target].nick + " 是好人，骑士出局");
        wolf_lover_chain_locked(*r, dead);
        if (wolf_end_check(*r)) { over = true; game_state(*r); }
        else {
            if (r->turn >= 0 && r->turn < (int)r->ps.size() && !r->ps[r->turn].alive) advance = true;
            game_state(*r);
        }
    }
    if (over) return;
    if (advance) uc_next(gid);
}

// 白狼王白天自爆：立即出局并带走一名玩家，随后进入夜晚（被带走的猎人/狼王可先开枪）
void wolf_explode(int gid, int idx, int target) {
    bool need_shoot = false, to_night = false;
    vector<int> ai_shoot;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r || r->phase != GP_SPEAK) return;
        if (idx < 0 || idx >= (int)r->ps.size() || !r->ps[idx].alive) return;
        if (r->roles[idx] != WR_WOLFWHITE || r->white_used) return;
        if (target < 0 || target >= (int)r->ps.size() || target == idx || !r->ps[target].alive) return;
        r->white_used = 1;
        r->ps[idx].alive = false;
        r->ps[target].alive = false;
        game_log(*r, r->ps[idx].nick + "（白狼王）自爆，带走了 " + r->ps[target].nick +
                 "（身份【" + wolf_role_name(r->roles[target]) + "】），直接进入夜晚");
        wolf_on_death_locked(*r, target, 3);  // 被带走者若为猎人/狼王可开枪
        wolf_lover_chain_locked(*r, idx);
        wolf_lover_chain_locked(*r, target);
        if (wolf_end_check(*r)) { game_state(*r); return; }
        if (!r->shot_queue.empty()) {
            need_shoot = true;
            r->shot_context = 2;
            r->shot_deadline = time(0) + 30; r->turn_at = time(0);
            game_state(*r);
            for (int s : r->shot_queue) if (r->ps[s].is_ai) ai_shoot.push_back(s);
        } else {
            to_night = true;
            game_state(*r);
        }
    }
    for (int s : ai_shoot) thread([=]() { wolf_ai_shoot(gid, s); }).detach();
    if (need_shoot) return;
    if (to_night) wolf_night(gid);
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

// 剧本杀随机场景 / 题材池，每局抽一组，避免地名剧情雷同
static const char* g_murder_scenes[] = {
    "暴雨封山的山庄古宅", "深夜靠岸的豪华游轮", "大雪封路的山间温泉旅馆", "孤立无人的海岛别墅",
    "打烊后的老城区酒馆", "老宅四合院里的寿宴", "午夜的火车站候车室", "正在布展的私人美术馆",
    "渔港边的冷藏仓库", "放假后的大学宿舍楼", "山中寺庙的客厢", "围着火炉的林间木屋"
};
static const char* g_murder_genres[] = {
    "密室毒杀", "反锁房间里的命案", "遗产纠纷引发的行凶", "失窃名画背后的谋杀", "雨夜意外伪装成的他杀",
    "宴席上的突发命案", "旧怨未了的复仇", "多人各怀秘密的局"
};

static void murder_generate(int gid) {
    int n = 0;
    {
        lock_guard<recursive_mutex> lk(g_gmx);
        GRoom* r = game_room_of(gid);
        if (!r) return;
        n = (int)r->ps.size();
    }
    const char* scene = g_murder_scenes[rand() % (sizeof(g_murder_scenes) / sizeof(g_murder_scenes[0]))];
    const char* genre = g_murder_genres[rand() % (sizeof(g_murder_genres) / sizeof(g_murder_genres[0]))];
    string sys = "你是剧本杀作者。写一个封闭空间里的凶案剧本，严格按下面 5 类行输出，不要任何多余说明、不要 Markdown、不要编号：\n"
                 "标题：<10字以内>\n"
                 "背景：<50字以内>\n"
                 "角色：<姓名>|<一句话身份>|<这个角色隐藏的秘密，25字以内>\n"
                 "凶手：<凶手姓名，必须出现在角色里>\n"
                 "线索：<线索1>|<线索2>|<线索3>|<线索4>|<线索5>\n"
                 "角色行要写满指定人数，每人一行。\n"
                 "本次场景：" + string(scene) + "，案件类型：" + genre + "。\n"
                 "要求：人物姓名、职业、秘密都要新鲜具体，避免管家/医生/记者这类泛称堆砌，不要重复常见侦探套路；角色名彼此不同。";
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
            // 去掉开头的 Markdown / 序号前缀，如 "1. " "2、" "3）"
            size_t s = 0;
            while (s < L.size() && (isdigit((unsigned char)L[s]) || L[s] == ' ' || L[s] == '.' || L[s] == '、' || L[s] == '．' || L[s] == ')' || L[s] == '）')) s++;
            if (s < L.size()) L = L.substr(s);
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
    if (title.empty()) title = string(scene) + "命案";
    if (story.empty()) story = string(scene) + "发生了一起" + string(genre) + "，在场每个人都有自己的秘密和说辞。";
    if ((int)rname.size() < n) {
        const char* fb_name[] = { "管家", "医生", "记者", "学生", "商人", "画家", "司机", "厨师",
                                 "秘书", "古董商", "旅行作家", "调酒师", "养犬人", "门卫", "远房亲戚" };
        const char* fb_desc[] = {
            "山庄管家|在这干了二十年，最近被主人扣了工钱|你在账本上动过手脚",
            "家庭医生|主人的私人医生，每周来一次|主人知道了你的一件旧事",
            "外派记者|来采访这里的传闻|你其实是为了一封匿名信而来",
            "借宿的学生|暴雨把你们困在了这里|你偷看过主人的抽屉",
            "来访的商人|和主人有一笔没谈成的生意|你带了不该带的东西",
            "常驻画家|给宅子画壁画|你半夜去过案发房间",
            "开车的老司机|送主人上山十年|你知道一条秘密通道",
            "掌勺厨师|负责今晚的宴席|你的汤里少了一味药",
            "随身秘书|替主人打理信件往来|你删过一封关键邮件",
            "古董商|前来收购一件旧物|你和死者在估价上有争执",
            "旅行作家|沿路采风住店|你认出了死者的旧身份",
            "调酒师|在后厨调配今晚的酒|你调换过两只杯子",
            "养犬人|负责照看宅子的狗|你案发前后听到过动静",
            "门卫|守着大门进出|你隐瞒了自己见过的访客",
            "远房亲戚|分遗产而来|你不满遗嘱里的安排"
        };
        const int fb_cnt = (int)(sizeof(fb_name) / sizeof(fb_name[0]));
        int off = rand() % fb_cnt;
        while ((int)rname.size() < n) {
            int k = (off + (int)rname.size()) % fb_cnt;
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
        if (!r) { return; }
        if (r->started) { r->m_starting = false; return; }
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
        r->m_starting = false;
        for (auto& q : r->ps) { q.alive = true; q.votes = 0; q.voted = false; q.say.clear(); q.word = ""; }
        game_log(*r, "《" + r->m_title + "》开本了：" + r->m_story);
        game_log(*r, "第一幕：每人用一句话介绍自己的角色，别把秘密全说了。");
        murder_send_cards(*r);
        game_state(*r);
    }
    uc_next(gid);
}

void murder_start(int gid) {
    lock_guard<recursive_mutex> lk(g_gmx);
    GRoom* r = game_room_of(gid);
    if (!r || r->started || r->m_starting) return;
    int n = (int)r->ps.size();
    if (n < 3) { game_log(*r, "剧本杀至少 3 人，现在 " + to_string(n) + " 个，点「加 AI」补人"); return; }
    r->m_starting = true;
    game_log(*r, "AI 正在写这一本……");
    thread([gid]() { murder_generate(gid); }).detach();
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
