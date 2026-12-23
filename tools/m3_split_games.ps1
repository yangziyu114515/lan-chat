# v9.0.4 M3（第二步）：把谁是卧底(uc_)/狼人杀(wolf_)/剧本杀(murder_)规则从 server.cpp
# 拆到 server_games.cpp；共享辅助 game_clean/game_state 提升为 extern。只移动代码，不改逻辑。
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$server = Join-Path $root 'src\server\server.cpp'
$internal = Join-Path $root 'src\server\server_internal.h'
$utf8 = New-Object System.Text.UTF8Encoding($false)
$t = [IO.File]::ReadAllText($server, [Text.Encoding]::UTF8)
$h = [IO.File]::ReadAllText($internal, [Text.Encoding]::UTF8)
$nl = if ($t.Contains("`r`n")) { "`r`n" } else { "`n" }

# 1) 抽出游戏规则整段：g_uc_pairs 常量数组 到 game_leave 定义之前
$rxBlock = [regex]'static const char\* g_uc_pairs\[\][\s\S]*?(?=static void game_leave\()'
$m = $rxBlock.Match($t)
if (-not $m.Success) { throw '找不到 uc/wolf/murder 规则区段' }
$block = $m.Value

# 2) 主文件移除该段
$t = $t.Remove($m.Index, $m.Length)

# 3) 主文件共享辅助函数去掉 static（声明进内部头文件）
$t = [regex]::Replace($t, 'static string game_clean\(', 'string game_clean(')
$t = [regex]::Replace($t, 'static void game_state\(', 'void game_state(')

# 4) 段内对外入口去掉 static（其余内部函数保持 static）
$entries = @(
    'uc_start','uc_next','uc_settle','uc_check_votes',
    'wolf_start','wolf_settle','wolf_tick_force','wolf_shot_timeout','wolf_submit','wolf_do_shoot',
    'murder_start','murder_settle'
)
$g = $block
foreach ($fn in $entries) {
    $g = [regex]::Replace($g, "static\s+(void|bool|const char\*|string)\s+($fn\s*\()", '$1 $2')
}

# 5) 内部头文件追加共享辅助与入口原型
$proto = @(
    '',
    '// 游戏共享辅助（定义在 server.cpp）',
    'string game_clean(const string& s, size_t maxlen);',
    'void game_state(GRoom& r);',
    '',
    '// 谁是卧底 / 狼人杀 / 剧本杀入口（定义在 server_games.cpp）',
    'void uc_start(int gid);',
    'void uc_next(int gid);',
    'void uc_settle(int gid);',
    'void uc_check_votes(int gid);',
    'void wolf_start(int gid, const string& cfg);',
    'void wolf_settle(int gid);',
    'void wolf_tick_force(int gid);',
    'void wolf_shot_timeout(int gid);',
    'void wolf_submit(int gid, int idx, int target);',
    'void wolf_do_shoot(int gid, int shooter, int target);',
    'void murder_start(int gid);',
    'void murder_settle(int gid);',
    ''
) -join $nl
if (-not $h.Contains('void uc_start(int gid);')) {
    $h = $h.TrimEnd() + $nl + $proto
}
[IO.File]::WriteAllText($internal, $h, $utf8)

# 6) 生成多人游戏规则文件
$gamesCpp = @(
    '// 谁是卧底 / 狼人杀 / 剧本杀规则（v9.0.4 M3 从 server.cpp 拆出）。',
    '#include "server_internal.h"',
    '#include "protocol.h"',
    '#include <windows.h>',
    '#include <thread>',
    '#include <cctype>',
    '#include <cstdlib>',
    '',
    $g.TrimEnd(),
    ''
) -join $nl
[IO.File]::WriteAllText((Join-Path $root 'src\server\server_games.cpp'), $gamesCpp, $utf8)
[IO.File]::WriteAllText($server, $t, $utf8)

"server.cpp 剩余行数：" + ($t -split "`n").Count
"server_games.cpp 行数：" + ($gamesCpp -split "`n").Count
