// 一起看 Watch Party 信令（v9.0.4 M3 从 server.cpp 拆出）。
#include "server_internal.h"
#include "protocol.h"
#include <windows.h>
#include <thread>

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
void watch_handle(SOCKET s, const string& nick, const string& msg) {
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
void watch_on_disconnect(SOCKET s) {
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
void watch_cleanup_thread() {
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
