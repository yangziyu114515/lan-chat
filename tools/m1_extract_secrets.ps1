# v9.0.4 M1：把服务器源码里的内嵌密钥移到不入库的 secrets_local.h（一次性迁移脚本）
# 只在“源码里还写着密钥”的旧工程上运行一次；已迁移过的工程再次运行会因找不到密钥块而报错退出。
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$p = Join-Path $root 'src\server\server.cpp'
$out = Join-Path $root 'src\server\secrets_local.h'
if (Test-Path -LiteralPath $out) { throw "已存在 $out，不重复迁移" }
$utf8 = New-Object System.Text.UTF8Encoding($false)
$t = [IO.File]::ReadAllText($p, [Text.Encoding]::UTF8)
$nl = if ($t.Contains("`r`n")) { "`r`n" } else { "`n" }

function Grab([string]$pattern, [string]$label) {
    $rx = New-Object System.Text.RegularExpressions.Regex($pattern)
    $m = $rx.Matches($script:t)
    if ($m.Count -ne 1) { throw "预期恰好 1 处，实际 $($m.Count) 处：$label" }
    return $m[0].Value
}
function Swap([string]$old, [string]$new, [string]$label) {
    if (-not $script:t.Contains($old)) { throw "找不到待替换内容：$label" }
    $script:t = $script:t.Replace($old, $new)
}

$ai  = Grab 'const unsigned char AI_KEY_ENC\[\] = \{[^}]*\};\r?\nconst int AI_KEY_LEN = \d+;' 'AI 密钥块'
$sb  = Grab 'static const unsigned char SB_KEY_ENC\[\] = \{[^}]*\};\r?\nstatic const int SB_KEY_LEN = \d+;\r?\nstatic const unsigned char SB_CT_ENC\[\] = \{[^}]*\};\r?\nstatic const int SB_CT_LEN = \d+;' 'Supabase 密钥块'
$url = Grab 'static const char\* SB_URL_2 = "[^"]*";' 'Supabase 直连地址'

$aiNew = @(
    '// ===== v9.0.4 M1：内嵌密钥不再写在本文件 =====',
    '// 真实密钥放在同目录的 secrets_local.h（已加入 .gitignore，不进版本库，发布源码包也不带它）。',
    '// 找不到该文件时下面各项为 0：AI 按“未配置密钥”处理，可改用 server_config.ini；Supabase 同理回退 ini。',
    '#if defined(__has_include)',
    '#  if __has_include("secrets_local.h")',
    '#    include "secrets_local.h"',
    '#    define LC_SECRETS_LOCAL 1',
    '#  endif',
    '#endif',
    '#ifndef LC_SECRETS_LOCAL',
    'const unsigned char AI_KEY_ENC[] = {0};',
    'const int AI_KEY_LEN = 0;',
    'static const unsigned char SB_KEY_ENC[] = {0};',
    'static const int SB_KEY_LEN = 0;',
    'static const unsigned char SB_CT_ENC[] = {0};',
    'static const int SB_CT_LEN = 0;',
    'static const char* SB_URL_2 = "";',
    '#endif'
) -join $nl
Swap $ai $aiNew 'AI 密钥块'
Swap $sb '// v9.0.4 M1：SB_KEY_ENC / SB_KEY_LEN / SB_CT_ENC / SB_CT_LEN 已移到 secrets_local.h（或文件顶部的“未配置”回退值）。' 'Supabase 密钥块'
Swap $url '// v9.0.4 M1：Supabase 直连地址 SB_URL_2 已移到 secrets_local.h（或文件顶部的“未配置”回退值）。' 'Supabase 直连地址'
Swap '回退这里的内嵌值。发布源码去敏时把这两段置 0/长度 0。' '回退内嵌值（见文件顶部 secrets_local.h 的说明）。' '内嵌值注释'

# 注释里残留的真实项目域名改为占位地址
$domRx = New-Object System.Text.RegularExpressions.Regex('https://[a-z0-9]{20}\.supabase\.co')
$domN = $domRx.Matches($t).Count
$t = $domRx.Replace($t, 'https://your-project.supabase.co')

# 校验：源码里不应再有密文和真实域名
$leftEnc = [regex]::Matches($t, '_ENC\[\] = \{[^}]*0x').Count
$leftDom = $domRx.Matches($t).Count
if ($leftEnc -gt 0 -or $leftDom -gt 0) { throw "校验失败：残留密文 $leftEnc 处、真实域名 $leftDom 处" }

$hdr = @(
    '// 本机私有密钥文件（LanChat v9.0.4 起）。已被 .gitignore 忽略：不要提交、不要外发。',
    '// 缺少本文件时服务器仍可编译，只是没有内嵌密钥，需要改用 server_config.ini 配置。',
    ''
) -join $nl
[IO.File]::WriteAllText($out, $hdr + $ai + $nl + $nl + $sb + $nl + $nl + $url + $nl, $utf8)
[IO.File]::WriteAllText($p, $t, $utf8)

"已生成 src\server\secrets_local.h：定义 " + [regex]::Matches($ai + $sb + $url, '(?m)^(static )?const ').Count + " 项"
"server.cpp：注释中替换项目域名 $domN 处；残留密文 $leftEnc 处、真实域名 $leftDom 处"
"server.cpp 行数：" + ($t -split "`n").Count
