// v9.0.4 M5：纯逻辑自动测试（无界面、无网络、无 Win32 依赖）。
// 编译为控制台程序，全部断言通过返回 0，任一失败返回 1。
#include "lc_util.h"
#include <cstdio>

static int g_fail = 0;
static int g_total = 0;

#define CHECK(cond, msg) do { \
    ++g_total; \
    if (cond) { printf("  [PASS] %s\n", msg); } \
    else { ++g_fail; printf("  [FAIL] %s\n", msg); } \
} while (0)

static void test_version() {
    printf("[版本号比较 compare_version]\n");
    CHECK(compare_version("9.0.3", "9.0.4") < 0, "9.0.3 < 9.0.4");
    CHECK(compare_version("9.0.4", "9.0.4") == 0, "9.0.4 == 9.0.4");
    CHECK(compare_version("9.0.4", "9.0.3") > 0, "9.0.4 > 9.0.3");
    CHECK(compare_version("10.0", "9.9.9") > 0, "10.0 > 9.9.9（大版本优先）");
    CHECK(compare_version("1.2", "1.2.0") == 0, "1.2 == 1.2.0（短段补 0）");
    CHECK(compare_version("2.0.1", "2.0") > 0, "2.0.1 > 2.0");
    CHECK(compare_version("0.9", "0.10") < 0, "0.9 < 0.10（按数值非字典序）");
}

static void test_size() {
    printf("[文件大小 format_file_size]\n");
    CHECK(format_file_size(-1) == "", "负数返回空串");
    CHECK(format_file_size(0) == "0 B", "0 字节 -> 0 B");
    CHECK(format_file_size(512) == "512 B", "512 字节 -> B");
    CHECK(format_file_size(2048) == "2 KB", "2048 字节 -> 2 KB");
    CHECK(format_file_size(1048576) == "1.0 MB", "1 MiB -> 1.0 MB");
    CHECK(format_file_size(1073741824).find("GB") != std::string::npos, "1 GiB -> GB");
}

int main() {
    test_version();
    test_size();
    printf("\n测试合计 %d 条，失败 %d 条\n", g_total, g_fail);
    if (g_fail > 0) { printf("结果：失败\n"); return 1; }
    printf("结果：全部通过\n");
    return 0;
}
