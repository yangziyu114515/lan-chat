# v9.0.4 M3（第三步）：把一起看 [WATCH_*] 信令从 server.cpp 拆到 server_watch.cpp。
# 共享连接表 users/clients 与 add_log/conn_is_watch 提升为 extern。只移动代码，不改逻辑。
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$server = Join-Path $root 'src\server\server.cpp'
$internal = Join-Path $root 'src\server\server_internal.h'
$utf8 = New-Object System.Text.UTF8Encoding($false)
$t = [IO.File]::ReadAllText($server, [Text.Encoding]::UTF8)
$h = [IO.File]::ReadAllText($internal, [Text.Encoding]::UTF8)
$nl = if ($t.Contains("`r`n")) { "`r`n" } else { "`n" }

# 1) 抽出 RoomInfo / UserInfo 结构（移到内部头文件共享）
$rxRoom = [regex]'struct RoomInfo \{[^\r\n]*\};'
$rxUser = [regex]'struct UserInfo \{[^\r\n]*\};'
$mRoom = $rxRoom.Match($t); $mUser = $rxUser.Match($t)
if (-not $mRoom.Success -or -not $mUser.Success) { throw '找不到 RoomInfo/UserInfo 结构' }
$structs = $mRoom.Value + $nl + $mUser.Value
$t = $t.Remove($mUser.Index, $mUser.Length)
$t = $t.Remove($mRoom.Index, $mRoom.Length)

# 2) 抽出一起看信令整段（到下行分片注释之前）
$rxBlock = [regex]'// ={20,} 一起看 Watch Party[\s\S]*?(?=// =+ v9\.0\.2 P0-c: 下行分片发送器)'
$m = $rxBlock.Match($t)
if (-not $m.Success) { throw '找不到一起看区段' }
$block = $m.Value
$t = $t.Remove($m.Index, $m.Length)

# 3) 主文件：conn_is_watch 去 static；add_log 定义处去掉默认参数（默认值只留头文件）
$t = [regex]::Replace($t, 'static bool conn_is_watch\(', 'bool conn_is_watch(')
$t = [regex]::Replace($t,
    'void add_log\(const string& msg, COLORREF clr = RGB\(0, 0, 0\), int kind = 0, const string& open_path = "", const string& room = "", const string& sender = "", const string& tm = "", int self = 0\) \{',
    'void add_log(const string& msg, COLORREF clr, int kind, const string& open_path, const string& room, const string& sender, const string& tm, int self) {')

# 4) 段内对外入口去 static
$g = $block
foreach ($fn in 'watch_handle','watch_on_disconnect','watch_cleanup_thread') {
    $g = [regex]::Replace($g, "static\s+(void|bool)\s+($fn\s*\()", '$1 $2')
}

# 5) 内部头文件：补共享结构、全局与原型
$proto = @(
    '',
    $structs,
    '',
    '// 连接表与辅助（定义在 server.cpp）',
    'extern vector<SOCKET> clients;',
    'extern map<SOCKET, UserInfo> users;',
    'extern mutex clients_mutex;',
    'extern atomic<bool> server_running;',
    'bool conn_is_watch(SOCKET s);',
    'void add_log(const string& msg, COLORREF clr = RGB(0, 0, 0), int kind = 0, const string& open_path = "", const string& room = "", const string& sender = "", const string& tm = "", int self = 0);',
    '',
    '// 一起看信令入口（定义在 server_watch.cpp）',
    'void watch_handle(SOCKET s, const string& nick, const string& msg);',
    'void watch_on_disconnect(SOCKET s);',
    'void watch_cleanup_thread();',
    ''
) -join $nl
if (-not $h.Contains('void watch_handle(')) {
    $h = $h.TrimEnd() + $nl + $proto
}
[IO.File]::WriteAllText($internal, $h, $utf8)

# 6) 生成一起看文件
$watchCpp = @(
    '// 一起看 Watch Party 信令（v9.0.4 M3 从 server.cpp 拆出）。',
    '#include "server_internal.h"',
    '#include "protocol.h"',
    '#include <windows.h>',
    '#include <thread>',
    '',
    $g.TrimEnd(),
    ''
) -join $nl
[IO.File]::WriteAllText((Join-Path $root 'src\server\server_watch.cpp'), $watchCpp, $utf8)
[IO.File]::WriteAllText($server, $t, $utf8)

"server.cpp 剩余行数：" + ($t -split "`n").Count
"server_watch.cpp 行数：" + ($watchCpp -split "`n").Count
