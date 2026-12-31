// v9.0.4 M5：纯逻辑自动测试（无界面、无网络、无 Win32 依赖）。
// 编译为控制台程序，全部断言通过返回 0，任一失败返回 1。
#include "lc_util.h"
#include "lc_update.h"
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

static void test_update_manifest() {
    printf("[增量更新：路径安全 / 端过滤 / 清单解析]\n");
    std::string safe;
    CHECK(lcu::safe_rel_path("rt/a.png", safe) && safe == "rt/a.png", "普通相对路径通过");
    CHECK(lcu::safe_rel_path("帮助/使用说明.txt", safe) && safe == "帮助/使用说明.txt", "中文相对路径通过");
    CHECK(!lcu::safe_rel_path("../x.exe", safe), "拒绝 ../ 穿越");
    CHECK(!lcu::safe_rel_path("a/../../b", safe), "拒绝中段 ..");
    CHECK(!lcu::safe_rel_path("/abs/x", safe), "拒绝绝对路径");
    CHECK(!lcu::safe_rel_path("C:\\x.exe", safe), "拒绝盘符路径");
    CHECK(lcu::targets_match("client", "client"), "client 条目匹配 client");
    CHECK(lcu::targets_match("both", "server"), "both 条目匹配 server");
    CHECK(!lcu::targets_match("server", "client"), "server 条目不匹配 client");
    CHECK(lcu::targets_match("", "client"), "空 targets 默认 client");
    CHECK(lcu::targets_match("client,server", "server"), "逗号多端匹配 server");

    std::string json = R"({
      "version":"9.0.6","tag":"v9.0.6","note":"test",
      "files":[
        {"path":"client_v9.0.6.exe","size":2236500,"sha256":"abc","targets":"client","url":"https://x/c.exe"},
        {"path":"server_v9.0.6.exe","size":2189500,"sha256":"def","targets":"both","url":"https://x/s.exe"},
        {"path":"rt/gun.png","size":123,"sha256":"0123","targets":"client"}
      ]
    })";
    lcu::Manifest m = lcu::parse_manifest(json);
    CHECK(m.ok && m.version == "9.0.6", "清单版本解析");
    CHECK(m.files.size() == 3, "清单文件数=3");
    CHECK(m.files[0].path == "client_v9.0.6.exe" && m.files[0].url == "https://x/c.exe", "首个文件字段");
    CHECK(m.files[1].targets == "both", "server 条目 targets=both");
    CHECK(m.files[2].path == "rt/gun.png" && m.files[2].url.empty(), "缺省 url 为空");
    CHECK(compare_version("9.0.6", "9.0.5") > 0, "清单版本高于当前");
}

int main() {
    test_version();
    test_size();
    test_update_manifest();
    printf("\n测试合计 %d 条，失败 %d 条\n", g_total, g_fail);
    if (g_fail > 0) { printf("结果：失败\n"); return 1; }
    printf("结果：全部通过\n");
    return 0;
}
