// stress_test.cpp — LanChat 8.9.8 长稳/并发压测器（P0-2 增强）
// 帧格式与服务端一致：4 字节小端长度 + UTF-8 消息体（server send_msg/recv_msg）。
// 握手：服务端先推 [WELCOME] -> 客户端发 0|nick|pass -> 收 [AUTH_OK] -> 发 [HELLO]8.9.8。
// 用法：
//   stress_test.exe [conn|msg|reconnect|soak|all] [host] [port] [n] [messages_or_sec]
//   conn      n 个并发连接登录并保持 hold_sec 秒（默认 n=200, hold=15），hold 期接收线程消费广播，断开后探测恢复时间
//   msg       clients 个接收端 + 1 发送端，发 messages 条 [EMOTE]stress-<seq>-<ts>（默认 10 / 5000），按序号统计丢失/乱序/延迟
//   reconnect 单连接反复强制断开后重连 times 次（默认 20）
//   soak      clients 个长连接持续心跳+周期消息 duration_sec 秒（默认 8 / 3600），配合 压测_8h采样.ps1
//   all       依次跑 conn 200 / msg 10 5000 / reconnect 20（不含 soak）
// 编译：g++ stress_test.cpp -o stress_test.exe -std=c++11 -O2 -lws2_32 -static -finput-charset=UTF-8 -fexec-charset=UTF-8
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <chrono>
#include <mutex>
#include <algorithm>
#include <numeric>
#include <cstdlib>
#include <cctype>
#include <unordered_map>
#include <unordered_set>
#pragma comment(lib, "ws2_32.lib")
using namespace std;

static string g_host = "127.0.0.1";
static int   g_port = 8888;
static atomic<int> g_ok{0}, g_fail{0}, g_reject{0};
static mutex g_mtx;
static vector<long long> g_login_ms;

static long long now_ms() {
    return chrono::duration_cast<chrono::milliseconds>(
        chrono::steady_clock::now().time_since_epoch()).count();
}

static bool send_all(SOCKET s, const char* d, int n) {
    int sent = 0;
    while (sent < n) { int r = send(s, d + sent, n - sent, 0); if (r <= 0) return false; sent += r; }
    return true;
}
static bool send_frame(SOCKET s, const string& m) {
    int len = (int)m.size();
    return send_all(s, (const char*)&len, 4) && send_all(s, m.data(), len);
}
static bool recv_n(SOCKET s, char* d, int n) {
    int got = 0;
    while (got < n) { int r = recv(s, d + got, n - got, 0); if (r <= 0) return false; got += r; }
    return true;
}
static bool recv_frame(SOCKET s, string& out, int timeout_ms = 5000) {
    DWORD to = (DWORD)timeout_ms;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof(to));
    int len = 0;
    if (!recv_n(s, (char*)&len, 4)) return false;
    if (len <= 0 || len > 64 * 1024 * 1024) return false;
    out.resize(len);
    if (!recv_n(s, &out[0], len)) return false;
    return true;
}

// 服务端三类拒绝帧：accept 线程满 / accept 阶段满员 / 登录认证满员。
static bool is_busy_frame(const string& f) {
    return f.find("繁忙") != string::npos || f.find("稍后重试") != string::npos ||
           f.find("已满") != string::npos || f.find("AUTH_FAIL") != string::npos;
}

static bool wait_prefix(SOCKET s, const string& pref, int timeout_ms, string* last) {
    auto t0 = chrono::steady_clock::now();
    string f;
    while (chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - t0).count() < timeout_ms) {
        if (!recv_frame(s, f, 1500)) return false;
        if (last) *last = f;
        if (f.compare(0, pref.size(), pref) == 0) return true;
        if (is_busy_frame(f)) { g_reject++; return false; }
    }
    return false;
}

// 完成一次登录握手；成功返回 socket，失败返回 INVALID_SOCKET（err 带回原因）。
static SOCKET connect_one(const string& nick, long long& login_ms, string& err) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) { err = "socket"; return INVALID_SOCKET; }
    sockaddr_in a; memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET; a.sin_port = htons((u_short)g_port);
    a.sin_addr.s_addr = inet_addr(g_host.c_str());
    auto t0 = chrono::steady_clock::now();
    if (connect(s, (sockaddr*)&a, sizeof(a)) != 0) { err = "connect fail"; closesocket(s); return INVALID_SOCKET; }
    string f;
    if (!recv_frame(s, f, 5000)) { err = "closed before welcome"; closesocket(s); return INVALID_SOCKET; }
    if (is_busy_frame(f)) { g_reject++; err = "reject: " + f; closesocket(s); return INVALID_SOCKET; }
    if (f.find("[WELCOME]") == string::npos) { err = "no welcome: " + f; closesocket(s); return INVALID_SOCKET; }
    if (!send_frame(s, "0|" + nick + "|stresspass")) { err = "send login"; closesocket(s); return INVALID_SOCKET; }
    if (!wait_prefix(s, "[AUTH_OK]", 6000, &f)) { err = "no auth_ok: " + f; closesocket(s); return INVALID_SOCKET; }
    send_frame(s, "[HELLO]8.9.8");
    string h; recv_frame(s, h, 1500); // [HELLO_OK] 可选，不强制
    login_ms = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - t0).count();
    return s;
}

// 通用接收排空线程：消费 PONG / 广播，避免客户端接收缓冲满导致 server send 阻塞。
static atomic<long long> g_recv_frames{0};
static void drain_loop(SOCKET s, atomic<bool>& run) {
    string f;
    while (run.load()) {
        if (!recv_frame(s, f, 1000)) {
            if (WSAGetLastError() == WSAETIMEDOUT) continue;
            break;
        }
        g_recv_frames++;
    }
}

// 场景一：n 个并发连接同时在线，hold 期接收线程消费；断开后探测服务恢复时间。
static int scene_conn(int n, int hold_sec) {
    g_ok = 0; g_fail = 0; g_reject = 0; g_login_ms.clear(); g_recv_frames = 0;
    vector<SOCKET> socks(n, INVALID_SOCKET);
    vector<thread> ts;
    vector<thread> readers;
    vector<atomic<bool>*> runs;
    mutex rmtx;
    for (int i = 0; i < n; i++) {
        ts.emplace_back([&, i]() {
            string nick = "stressC" + to_string(i) + "_" + to_string(now_ms() % 100000);
            long long ms = 0; string err;
            SOCKET s = connect_one(nick, ms, err);
            if (s != INVALID_SOCKET) {
                g_ok++;
                { lock_guard<mutex> lk(g_mtx); g_login_ms.push_back(ms); }
                socks[i] = s;
                auto* run = new atomic<bool>(true);
                lock_guard<mutex> lk(rmtx);
                runs.push_back(run);
                readers.emplace_back(drain_loop, s, ref(*run));
            } else { g_fail++; }
        });
    }
    for (auto& t : ts) t.join();
    cout << "[conn] total=" << n << " login_ok=" << g_ok << " fail=" << g_fail
         << " capacity_reject=" << g_reject << "\n";
    if (!g_login_ms.empty()) {
        sort(g_login_ms.begin(), g_login_ms.end());
        long long sum = accumulate(g_login_ms.begin(), g_login_ms.end(), 0LL);
        cout << "[conn] login_ms min=" << g_login_ms.front()
             << " avg=" << sum / (long long)g_login_ms.size()
             << " max=" << g_login_ms.back() << "\n";
    }
    cout << "[conn] hold " << hold_sec << "s with [PING] every 5s (reader consuming) ...\n";
    auto t0 = chrono::steady_clock::now();
    while (chrono::duration_cast<chrono::seconds>(chrono::steady_clock::now() - t0).count() < hold_sec) {
        for (SOCKET s : socks) if (s != INVALID_SOCKET) send_frame(s, "[PING]");
        this_thread::sleep_for(chrono::seconds(5));
    }
    for (auto* r : runs) r->store(false);
    for (SOCKET s : socks) if (s != INVALID_SOCKET) closesocket(s);
    for (auto& t : readers) if (t.joinable()) t.join();
    for (auto* r : runs) delete r;
    cout << "[conn] drained frames=" << g_recv_frames << "\n";

    // 断开后恢复探测：每秒新建一次握手，记录首次成功耗时（g_conn_threads/容量回落的客户端代理指标）。
    auto rec0 = chrono::steady_clock::now();
    long long recover_ms = -1; int probe_ok = 0;
    for (int attempt = 0; attempt < 60; attempt++) {
        long long lm = 0; string err;
        SOCKET ps = connect_one("stressProbe" + to_string(attempt), lm, err);
        if (ps != INVALID_SOCKET) {
            probe_ok++;
            if (recover_ms < 0)
                recover_ms = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - rec0).count();
            closesocket(ps);
            break;
        }
        this_thread::sleep_for(chrono::seconds(1));
    }
    cout << "[conn] recovery_probe first_ok_ms=" << recover_ms << " probe_ok=" << probe_ok << "\n";
    return g_ok;
}

// 解析广播帧 [EMOTE]<nick>|stress-<seq>-<send_ms>。
static bool parse_emote_seq(const string& f, int& seq, long long& send_ms) {
    size_t p = f.find("stress-");
    if (p == string::npos) return false;
    p += 7;
    size_t q = p;
    while (q < f.size() && isdigit((unsigned char)f[q])) q++;
    if (q == p || q >= f.size() || f[q] != '-') return false;
    seq = atoi(f.substr(p, q - p).c_str());
    size_t r = q + 1, e = r;
    while (e < f.size() && isdigit((unsigned char)f[e])) e++;
    if (e == r) return false;
    send_ms = atoll(f.substr(r, e - r).c_str());
    return true;
}

struct RecvStat {
    vector<int> order;                          // 到达顺序（含重复）
    unordered_set<int> seen;                    // 去重序号
    unordered_map<int, long long> recvMs;       // seq -> 接收时刻 ms
    unordered_map<int, long long> sendMs;       // seq -> 发送时刻 ms（帧内自带）
    atomic<long long> frames{0};
};
static void receiver_loop(SOCKET s, atomic<bool>& run, RecvStat& st) {
    string f;
    while (run.load()) {
        if (!recv_frame(s, f, 1000)) {
            if (WSAGetLastError() == WSAETIMEDOUT) continue;
            break;
        }
        st.frames++;
        int seq; long long ts;
        if (parse_emote_seq(f, seq, ts)) {
            st.order.push_back(seq);
            st.seen.insert(seq);
            st.recvMs[seq] = now_ms();
            st.sendMs[seq] = ts;
        }
    }
}

// 场景二：clients 个接收端在大厅，1 个发送端发 messages 条 [EMOTE]，按序号统计丢失/乱序/延迟。
static int scene_msg(int clients, int messages) {
    g_recv_frames = 0;
    vector<SOCKET> cs;
    vector<thread> rt;
    vector<atomic<bool>*> runs;
    vector<RecvStat*> stats;
    for (int i = 0; i < clients; i++) {
        long long ms = 0; string err;
        SOCKET s = connect_one("stressR" + to_string(i), ms, err);
        if (s == INVALID_SOCKET) { cout << "[msg] receiver " << i << " login fail: " << err << "\n"; continue; }
        cs.push_back(s);
        auto* run = new atomic<bool>(true); runs.push_back(run);
        auto* st = new RecvStat(); stats.push_back(st);
        rt.emplace_back(receiver_loop, s, ref(*run), ref(*st));
    }
    this_thread::sleep_for(chrono::seconds(2));
    long long ms = 0; string err;
    SOCKET sender = connect_one("stressSender", ms, err);
    if (sender == INVALID_SOCKET) {
        cout << "[msg] sender login fail: " << err << "\n";
        for (auto* r : runs) r->store(false);
        for (auto& t : rt) t.join();
        for (auto* r : runs) delete r;
        for (auto* st : stats) delete st;
        return 1;
    }
    // 发送端也起排空线程，避免 server 回发填满其接收缓冲。
    atomic<bool> srun{true};
    thread sreader(drain_loop, sender, ref(srun));

    auto t0 = chrono::steady_clock::now();
    int sent = 0;
    for (int i = 0; i < messages; i++) {
        string body = "stress-" + to_string(i) + "-" + to_string(now_ms());
        if (!send_frame(sender, "[EMOTE]" + body)) { cout << "[msg] send broken at " << i << "\n"; break; }
        sent++;
    }
    long long send_ms = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - t0).count();
    cout << "[msg] sent=" << sent << " in " << send_ms << "ms rate="
         << (send_ms > 0 ? sent * 1000.0 / send_ms : 0.0) << " msg/s\n";

    // 等待所有接收端收满目标条数（最多 30s），超时则按实际收到统计丢失。
    auto deadline = chrono::steady_clock::now() + chrono::seconds(30);
    while (chrono::steady_clock::now() < deadline) {
        bool all = true;
        for (auto* st : stats) if ((int)st->seen.size() < messages) { all = false; break; }
        if (all) break;
        this_thread::sleep_for(chrono::milliseconds(200));
    }
    for (auto* r : runs) r->store(false);
    srun.store(false);
    for (auto& t : rt) t.join();
    if (sreader.joinable()) sreader.join();

    long long totalLost = 0, totalDup = 0, totalOoO = 0, totalFrames = 0;
    vector<long long> allLat;
    for (auto* st : stats) {
        int uniq = (int)st->seen.size();
        int lost = messages - uniq; if (lost < 0) lost = 0;
        int dup = (int)st->order.size() - uniq; if (dup < 0) dup = 0;
        int ooo = 0, mx = -1;
        for (int seq : st->order) { if (seq < mx) ooo++; else mx = seq; }
        totalLost += lost; totalDup += dup; totalOoO += ooo; totalFrames += st->frames.load();
        for (auto& kv : st->recvMs) {
            auto it = st->sendMs.find(kv.first);
            if (it != st->sendMs.end()) allLat.push_back(kv.second - it->second);
        }
    }
    sort(allLat.begin(), allLat.end());
    long long latMin = 0, latAvg = 0, latMax = 0, latP95 = 0;
    if (!allLat.empty()) {
        latMin = allLat.front(); latMax = allLat.back();
        latAvg = accumulate(allLat.begin(), allLat.end(), 0LL) / (long long)allLat.size();
        latP95 = allLat[(size_t)(allLat.size() * 0.95)];
    }
    cout << "[msg] receivers=" << cs.size() << " recv_frames=" << totalFrames
         << " lost=" << totalLost << " out_of_order=" << totalOoO << " duplicate=" << totalDup << "\n";
    cout << "[msg] latency_ms min=" << latMin << " avg=" << latAvg << " p95=" << latP95
         << " max=" << latMax << " samples=" << allLat.size() << "\n";

    closesocket(sender);
    for (SOCKET s : cs) closesocket(s);
    for (auto* r : runs) delete r;
    for (auto* st : stats) delete st;
    return (totalLost == 0 && totalOoO == 0) ? 0 : 2;
}

// 场景三：单连接反复强制断开（不发优雅退出）后重连，验证旧连接回收与成功率。
static int scene_reconnect(int times) {
    int ok = 0; vector<long long> ms;
    for (int i = 0; i < times; i++) {
        long long lm = 0; string err;
        SOCKET s = connect_one("stressReconn" + to_string(i), lm, err);
        if (s != INVALID_SOCKET) {
            ok++; ms.push_back(lm);
            send_frame(s, "[PING]"); string p; recv_frame(s, p, 2000);
            closesocket(s); // 模拟断网：直接关闭，不发退出报文
        } else {
            cout << "[reconn] #" << (i + 1) << " fail: " << err << "\n";
        }
        this_thread::sleep_for(chrono::milliseconds(800));
    }
    sort(ms.begin(), ms.end());
    cout << "[reconn] success=" << ok << "/" << times;
    if (!ms.empty()) {
        long long sum = accumulate(ms.begin(), ms.end(), 0LL);
        cout << " login_ms min=" << ms.front() << " avg=" << sum / (long long)ms.size() << " max=" << ms.back();
    }
    cout << "\n";
    return (ok == times) ? 0 : 1;
}

// 场景四：少量长连接持续心跳 + 周期消息，配合 压测_8h采样.ps1 做长稳挂机。
static int scene_soak(int clients, int duration_sec) {
    g_ok = 0; g_fail = 0; g_reject = 0; g_recv_frames = 0;
    vector<SOCKET> socks;
    vector<thread> readers;
    vector<atomic<bool>*> runs;
    mutex rmtx;
    for (int i = 0; i < clients; i++) {
        long long ms = 0; string err;
        SOCKET s = connect_one("soakC" + to_string(i), ms, err);
        if (s != INVALID_SOCKET) {
            g_ok++; socks.push_back(s);
            auto* run = new atomic<bool>(true);
            lock_guard<mutex> lk(rmtx);
            runs.push_back(run);
            readers.emplace_back(drain_loop, s, ref(*run));
        } else { g_fail++; cout << "[soak] client " << i << " fail: " << err << "\n"; }
    }
    cout << "[soak] online=" << g_ok << "/" << clients << " duration=" << duration_sec << "s\n";
    auto start = chrono::steady_clock::now();
    long long last_report = 0; int tick = 0;
    while (chrono::duration_cast<chrono::seconds>(chrono::steady_clock::now() - start).count() < duration_sec) {
        for (SOCKET s : socks) if (s != INVALID_SOCKET) send_frame(s, "[PING]");
        if (tick % 2 == 0) { // 每 10s 一条 EMOTE
            for (int i = 0; i < (int)socks.size(); i++) {
                string body = "stress-soak-" + to_string(tick) + "-" + to_string(i) + "-" + to_string(now_ms());
                send_frame(socks[i], "[EMOTE]" + body);
            }
        }
        this_thread::sleep_for(chrono::seconds(5));
        tick++;
        long long el = chrono::duration_cast<chrono::seconds>(chrono::steady_clock::now() - start).count();
        if (el - last_report >= 60) {
            cout << "[soak] t=" << el << "s recv_frames=" << g_recv_frames << "\n";
            last_report = el;
        }
    }
    for (auto* r : runs) r->store(false);
    for (SOCKET s : socks) if (s != INVALID_SOCKET) closesocket(s);
    for (auto& t : readers) if (t.joinable()) t.join();
    for (auto* r : runs) delete r;
    cout << "[soak] done recv_frames=" << g_recv_frames << "\n";
    return g_ok;
}

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    WSADATA wd;
    if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) { cout << "WSAStartup fail\n"; return 1; }
    string mode = (argc > 1) ? argv[1] : "all";
    if (argc > 2) g_host = argv[2];
    if (argc > 3) g_port = atoi(argv[3]);
    cout << "LanChat stress test target=" << g_host << ":" << g_port << "\n";
    int rc = 0;
    if (mode == "conn") {
        int n = argc > 4 ? atoi(argv[4]) : 200;
        int hold = argc > 5 ? atoi(argv[5]) : 15;
        rc = scene_conn(n, hold);
    } else if (mode == "msg") {
        rc = scene_msg(argc > 4 ? atoi(argv[4]) : 10, argc > 5 ? atoi(argv[5]) : 5000);
    } else if (mode == "reconnect") {
        rc = scene_reconnect(argc > 4 ? atoi(argv[4]) : 20);
    } else if (mode == "soak") {
        rc = scene_soak(argc > 4 ? atoi(argv[4]) : 8, argc > 5 ? atoi(argv[5]) : 3600);
    } else {
        scene_conn(200, 15);
        scene_msg(10, 5000);
        scene_reconnect(20);
    }
    WSACleanup();
    return rc;
}
