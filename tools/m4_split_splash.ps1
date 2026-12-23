# v9.0.4 M4（第一步）：把启动闪屏 + 前台置顶从 client.cpp 拆到 client_splash.cpp。只移动代码，不改逻辑。
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$cli = Join-Path $root 'src\client\client.cpp'
$utf8 = New-Object System.Text.UTF8Encoding($false)

$t = [IO.File]::ReadAllText($cli, [Text.Encoding]::UTF8)
$nl = if ($t.Contains("`r`n")) { "`r`n" } else { "`n" }
$lines = [System.Collections.Generic.List[string]]($t -split "`r?`n")

$startIdx = -1; $wmIdx = -1
for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($startIdx -lt 0 -and $lines[$i] -match 'v9\.0\.1 客户端启动入场闪屏') { $startIdx = $i }
    if ($lines[$i] -match 'int WINAPI WinMain') { $wmIdx = $i; break }
}
if ($startIdx -lt 0 -or $wmIdx -lt 0) { throw "找不到闪屏段边界 start=$startIdx wm=$wmIdx" }

$block = $lines.GetRange($startIdx, $wmIdx - $startIdx)
$lines.RemoveRange($startIdx, $wmIdx - $startIdx)
$t = ($lines -join $nl)

# 两个对外入口去掉 static
for ($i = 0; $i -lt $block.Count; $i++) {
    if ($block[$i] -match '^static void (ShowStartupSplash|force_main_foreground)\(') {
        $block[$i] = $block[$i] -replace '^static void ', 'void '
    }
}

$cpp = @(
    '// 启动闪屏与前台置顶（v9.0.4 M4 从 client.cpp 拆出）',
    '#include "client_internal.h"',
    '#include <windows.h>',
    '',
    ($block -join $nl).TrimEnd(),
    ''
) -join $nl

[IO.File]::WriteAllText((Join-Path $root 'src\client\client_splash.cpp'), $cpp, $utf8)
[IO.File]::WriteAllText($cli, $t, $utf8)

"client.cpp 剩余行数：" + ($t -split "`n").Count
"client_splash.cpp 行数：" + ($cpp -split "`n").Count
