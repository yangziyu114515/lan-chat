# v9.0.4 M2：消息标签集中到 src\common\protocol.h，两端源码中的字面量替换为宏。
# 只替换完整的字符串字面量 "[TAG]"；前缀写法（如 "[GAME_"、"[DL_"）保持原样。
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$utf8 = New-Object System.Text.UTF8Encoding($false)
$commonDir = Join-Path $root 'src\common'
New-Item -ItemType Directory -Path $commonDir -Force | Out-Null
$cpp = @{
    client = Join-Path $root 'src\client\client.cpp'
    server = Join-Path $root 'src\server\server.cpp'
}

$texts = @{}
foreach ($k in $cpp.Keys) { $texts[$k] = [IO.File]::ReadAllText($cpp[$k], [Text.Encoding]::UTF8) }

$tagSet = @{}
foreach ($k in $texts.Keys) {
    foreach ($m in [regex]::Matches($texts[$k], '"(\[[A-Z][A-Z0-9_]*\])"')) { $tagSet[$m.Groups[1].Value] = $true }
}
$tags = $tagSet.Keys | Sort-Object
"共登记标签 $($tags.Count) 种"

# 生成 protocol.h（CRLF，UTF-8 无 BOM）
$lines = @(
    '// 客户端与服务器共用的消息标签（v9.0.4 M2 起为单一来源）。',
    '// 约定：新增消息先在这里登记宏，再在两端使用宏；不要在两端分别手写字面量。',
    '#pragma once',
    '',
    '// 协议版本：握手时随 [HELLO_OK] 一并发给客户端；不兼容的改动要加 1。',
    '#define LC_PROTOCOL_VERSION 1',
    ''
)
foreach ($tag in $tags) {
    $name = $tag.Trim('[', ']')
    $lines += "#define LC_TAG_$name `"$tag`""
}
$lines += ''
$h = ($lines -join "`r`n")
[IO.File]::WriteAllText((Join-Path $commonDir 'protocol.h'), $h, $utf8)

# 替换两端源码中的完整字面量
foreach ($k in $cpp.Keys) {
    $t = $texts[$k]
    foreach ($tag in $tags) {
        $name = $tag.Trim('[', ']')
        $t = $t.Replace('"' + $tag + '"', "LC_TAG_$name")
    }
    # 引入公共头文件（放在 MY_VERSION 定义之前）
    if (-not $t.Contains('"protocol.h"')) {
        $t = [regex]::Replace($t, '(?m)^#define MY_VERSION\b', "#include `"protocol.h`"`r`n#define MY_VERSION", 1)
    }
    [IO.File]::WriteAllText($cpp[$k], $t, $utf8)
    "$k 已更新"
}

# 校验：两端源码中不应再出现完整字面量标签（前缀写法除外）
foreach ($k in $cpp.Keys) {
    $t = [IO.File]::ReadAllText($cpp[$k], [Text.Encoding]::UTF8)
    $left = [regex]::Matches($t, '"\[[A-Z][A-Z0-9_]*\]"').Count
    "$k 残留完整字面量标签：$left"
}
