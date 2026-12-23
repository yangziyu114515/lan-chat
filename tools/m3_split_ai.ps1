# v9.0.4 M3（第五步）：把 AI 调用段从 server.cpp 拆到 server_ai.cpp。只移动代码，不改逻辑。
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$server = Join-Path $root 'src\server\server.cpp'
$internal = Join-Path $root 'src\server\server_internal.h'
$utf8 = New-Object System.Text.UTF8Encoding($false)

$t = [IO.File]::ReadAllText($server, [Text.Encoding]::UTF8)
$h = [IO.File]::ReadAllText($internal, [Text.Encoding]::UTF8)
$nl = if ($t.Contains("`r`n")) { "`r`n" } else { "`n" }
$lines = [System.Collections.Generic.List[string]]($t -split "`r?`n")

# 1) 定位 AI 段边界：http_post 定义起，到“游戏空间”注释前
$startIdx = -1; $endIdx = -1
for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($startIdx -lt 0 -and $lines[$i] -match '^string http_post\(const string& host') { $startIdx = $i }
    if ($lines[$i] -match 'v9\.0-alpha 游戏空间') { $endIdx = $i; break }
}
if ($startIdx -lt 0 -or $endIdx -lt 0) { throw "找不到 AI 段边界 start=$startIdx end=$endIdx" }

$block = $lines.GetRange($startIdx, $endIdx - $startIdx)
$lines.RemoveRange($startIdx, $endIdx - $startIdx)
$t = ($lines -join $nl)

# 2) http_post 定义处去掉默认参数（默认值只留头文件）
for ($i = 0; $i -lt $block.Count; $i++) {
    if ($block[$i] -match '^string http_post\(') {
        $block[$i] = $block[$i] -replace 'const string& auth_header = ""', 'const string& auth_header'
    }
}

# 3) 主文件移除 AIContext 结构体定义（移到内部头）
$t = [regex]::Replace($t, 'struct AIContext \{ vector<pair<string, string>> history; time_t last_active; \};\r?\n', '')

# 4) 内部头追加共享全局与入口原型
if (-not $h.Contains('string ask_ai_with_context(')) {
    $proto = @(
        '',
        '// ===== AI 调用段共享全局（定义在 server.cpp）=====',
        'extern string g_ai_api_key;',
        'extern string g_ai_system;',
        'struct AIContext { vector<pair<string, string>> history; time_t last_active; };',
        'extern map<string, AIContext> g_ai_contexts;',
        'extern mutex g_ai_ctx_mutex;',
        'extern map<string, bool> g_ai_stop;',
        'extern mutex g_ai_stop_mutex;',
        'extern map<string, RoomInfo> rooms_map;',
        '',
        '// ===== AI 调用段入口（定义在 server_ai.cpp）=====',
        'string http_post(const string& host, const string& path, const string& body, const string& content_type, const string& auth_header = "");',
        'string ask_ai_with_context(const string& question, const string& nick, SOCKET requester);',
        ''
    ) -join $nl
    $h = $h.TrimEnd() + $nl + $proto
}

# 5) 生成 server_ai.cpp
$aiCpp = @(
    '// AI 调用段（v9.0.4 M3 从 server.cpp 拆出）：大模型对话、联网检索、工具调用。',
    '#include "server_internal.h"',
    '#include "protocol.h"',
    '#include <windows.h>',
    '#include <functional>',
    '#include <map>',
    '#include <vector>',
    '#include <ctime>',
    '#include <cstdlib>',
    '#include <cstring>',
    '#include <mutex>',
    '',
    ($block -join $nl).TrimEnd(),
    ''
) -join $nl

[IO.File]::WriteAllText($internal, $h, $utf8)
[IO.File]::WriteAllText((Join-Path $root 'src\server\server_ai.cpp'), $aiCpp, $utf8)
[IO.File]::WriteAllText($server, $t, $utf8)

"server.cpp 剩余行数：" + ($t -split "`n").Count
"server_ai.cpp 行数：" + ($aiCpp -split "`n").Count
