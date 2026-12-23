# v9.0.4 M3（第四步）：把 Supabase 桥接从 server.cpp 拆到 server_supabase.cpp。
# WinHTTP 动态指针、编码/JSON 辅助提升共享 extern；SB_* 密钥回退移到内部头。只移动代码，不改逻辑。
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$server = Join-Path $root 'src\server\server.cpp'
$internal = Join-Path $root 'src\server\server_internal.h'
$utf8 = New-Object System.Text.UTF8Encoding($false)
$t = [IO.File]::ReadAllText($server, [Text.Encoding]::UTF8)
$h = [IO.File]::ReadAllText($internal, [Text.Encoding]::UTF8)
$nl = if ($t.Contains("`r`n")) { "`r`n" } else { "`n" }

# 1) 抽出 WinHTTP 类型/宏/动态指针块
$rxA = [regex]'typedef PVOID HINTERNET;[\s\S]*?static pWinHttpQueryHeaders _WinHttpQueryHeaders = NULL;'
$mA = $rxA.Match($t)
if (-not $mA.Success) { throw '找不到 WinHTTP 动态加载块' }
$winhttp = $mA.Value
$t = $t.Remove($mA.Index, $mA.Length)
# 指针定义转 extern 声明（类型别名与宏保留）
$winhttpExt = [regex]::Replace($winhttp, 'static\s+(pWinHttp\w+)\s+(_WinHttp\w+)\s*=\s*NULL;', 'extern $1 $2;')

# 2) 抽出 secrets_local.h 条件包含块
$rxB1 = [regex]'#if defined\(__has_include\)[\s\S]*?#endif'
$mB1 = $rxB1.Match($t)
if (-not $mB1.Success) { throw '找不到 secrets 条件包含块' }
$secretsInclude = $mB1.Value
$t = $t.Remove($mB1.Index, $mB1.Length)

# 3) 主文件移除 SB_* 回退值（AI_KEY_ENC/LEN 保留在主文件）
foreach ($line in @(
    'static const unsigned char SB_KEY_ENC[] = {0};',
    'static const int SB_KEY_LEN = 0;',
    'static const unsigned char SB_CT_ENC[] = {0};',
    'static const int SB_CT_LEN = 0;',
    'static const char* SB_URL_2 = "";'
)) {
    $t = $t.Replace($line + $nl, '').Replace($line, '')
}

# 4) 抽出 Supabase 整段
$rxC = [regex]'// ={20,} Supabase bridge[\s\S]*?// ={20,} end Supabase bridge[^\r\n]*'
$mC = $rxC.Match($t)
if (-not $mC.Success) { throw '找不到 Supabase 区段' }
$sbBlock = $mC.Value
$t = $t.Remove($mC.Index, $mC.Length)

# 5) json_get_string 定义处去掉默认参数（默认值只留头文件）
$t = [regex]::Replace($t,
    'string json_get_string\(const string& json, const string& key, size_t start = 0\)',
    'string json_get_string(const string& json, const string& key, size_t start)')

# 6) 段内对外入口去 static
$entries = @('sb_init','sb_auth','sb_bind_account','sb_unbind_account','sb_token_of','sb_history','sb_hist_lines','sb_enqueue_message')
$g = $sbBlock
foreach ($fn in $entries) {
    $g = [regex]::Replace($g, "static\s+(void|bool|string)\s+($fn\s*\()", '$1 $2')
}

# 7) 内部头文件追加：WinHTTP、密钥回退、共享辅助、sb 入口原型
$proto = @(
    '',
    '// ===== WinHTTP 动态加载（类型/宏/指针，定义在 server.cpp）=====',
    $winhttpExt,
    '',
    '// ===== Supabase 密钥回退（真实值见 gitignored secrets_local.h）=====',
    $secretsInclude,
    '#ifndef LC_SECRETS_LOCAL',
    'static const unsigned char SB_KEY_ENC[] = {0};',
    'static const int SB_KEY_LEN = 0;',
    'static const unsigned char SB_CT_ENC[] = {0};',
    'static const int SB_CT_LEN = 0;',
    'static const char* SB_URL_2 = "";',
    '#endif',
    '',
    '// 编码 / JSON / WinHTTP 辅助（定义在 server.cpp）',
    'string utf8_to_gbk(const string& utf8);',
    'string gbk_to_utf8(const string& gbk);',
    'string url_encode(const string& s);',
    'string json_escape(const string& s);',
    'string json_get_string(const string& json, const string& key, size_t start = 0);',
    'bool load_winhttp_srv();',
    '',
    '// Supabase 桥接入口（定义在 server_supabase.cpp）',
    'void sb_init();',
    'bool sb_auth(const string& mode, const string& email, const string& pwd, const string& wantNick, string* out_nick, string* out_token, string* out_uid, string* out_err);',
    'void sb_bind_account(const string& nick, const string& uid, const string& token);',
    'void sb_unbind_account(const string& nick);',
    'string sb_token_of(const string& nick);',
    'string sb_history(const string& room, const string& beforeId, const string& bearer);',
    'string sb_hist_lines(const string& js);',
    'void sb_enqueue_message(const string& nick, const string& room, const string& text);',
    ''
) -join $nl
if (-not $h.Contains('void sb_init();')) {
    $h = $h.TrimEnd() + $nl + $proto
}
[IO.File]::WriteAllText($internal, $h, $utf8)

# 8) 生成 Supabase 文件
$sbCpp = @(
    '// Supabase 桥接（v9.0.4 M3 从 server.cpp 拆出）：登录/绑定/历史/离线补发/心跳。',
    '#include "server_internal.h"',
    '#include "protocol.h"',
    '#include <windows.h>',
    '#include <thread>',
    '#include <fstream>',
    '#include <sstream>',
    '#include <ctime>',
    '#include <cctype>',
    '#include <cstdlib>',
    '#include <memory>',
    '',
    $g.TrimEnd(),
    ''
) -join $nl
[IO.File]::WriteAllText((Join-Path $root 'src\server\server_supabase.cpp'), $sbCpp, $utf8)
[IO.File]::WriteAllText($server, $t, $utf8)

"server.cpp 剩余行数：" + ($t -split "`n").Count
"server_supabase.cpp 行数：" + ($sbCpp -split "`n").Count
