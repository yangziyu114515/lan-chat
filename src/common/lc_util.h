// 公共纯逻辑工具（v9.0.4 M5）：无界面、无网络、无 Win32 依赖，应用与自动测试共同包含。
#ifndef LC_COMMON_UTIL_H
#define LC_COMMON_UTIL_H

#include <string>
#include <vector>
#include <sstream>
#include <cstdio>
#include <cstdlib>

// 版本号比较：a>b 返回 1，a<b 返回 -1，相等返回 0。
// 按 '.' 分段做数值比较，段数不足时补 0；非数字段按 0 处理。
inline int compare_version(const std::string& a, const std::string& b) {
    std::vector<int> va, vb;
    std::stringstream sa(a), sb(b);
    std::string t;
    while (getline(sa, t, '.')) va.push_back(atoi(t.c_str()));
    while (getline(sb, t, '.')) vb.push_back(atoi(t.c_str()));
    while (va.size() < vb.size()) va.push_back(0);
    while (vb.size() < va.size()) vb.push_back(0);
    for (size_t i = 0; i < va.size(); i++) {
        if (va[i] > vb[i]) return 1;
        if (va[i] < vb[i]) return -1;
    }
    return 0;
}

// 文件大小人类可读格式；负数返回空串。
inline std::string format_file_size(long long bytes) {
    if (bytes < 0) return "";
    char b[32];
    if (bytes >= 1024LL * 1024 * 1024) snprintf(b, sizeof(b), "%.2f GB", bytes / 1024.0 / 1024 / 1024);
    else if (bytes >= 1024LL * 1024)   snprintf(b, sizeof(b), "%.1f MB", bytes / 1024.0 / 1024);
    else if (bytes >= 1024)             snprintf(b, sizeof(b), "%.0f KB", bytes / 1024.0);
    else                                snprintf(b, sizeof(b), "%lld B", bytes);
    return std::string(b);
}

#endif // LC_COMMON_UTIL_H
