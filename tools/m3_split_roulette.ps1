# v9.0.4 M3（第一步）：把恶魔轮盘赌规则从 server.cpp 拆到 server_roulette.cpp，
# 共用结构体/常量/跨模块函数声明放 server_internal.h。只移动代码，不改逻辑。
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$server = Join-Path $root 'src\server\server.cpp'
$utf8 = New-Object System.Text.UTF8Encoding($false)
$t = [IO.File]::ReadAllText($server, [Text.Encoding]::UTF8)
$nl = if ($t.Contains("`r`n")) { "`r`n" } else { "`n" }

# 1) 抽出常量块（GT_/GP_/GR_/WR_）
$rxConst = [regex]'#define GT_WOLF\s+1[\s\S]*?WR_WOLFKING\s+9'
$mConst = $rxConst.Match($t)
if (-not $mConst.Success) { throw '找不到游戏类型/阶段常量块' }
$constBlock = $mConst.Value

# 2) 抽出 GPlayer / GRoom 两个结构体
$rxGPlayer = [regex]'struct GPlayer \{[\s\S]*?\n\};'
$rxGRoom   = [regex]'struct GRoom \{[\s\S]*?\n\};'
$mP = $rxGPlayer.Match($t); $mR = $rxGRoom.Match($t)
if (-not $mP.Success -or -not $mR.Success) { throw '找不到 GPlayer/GRoom 结构体' }
$structBlock = $mP.Value + $nl + $nl + $mR.Value

# 3) 抽出轮盘赌整段（到 game_leave 定义之前）
$rxRt = [regex]'// ={20,} 恶魔轮盘赌（GT_ROULETTE）[\s\S]*?(?=static void game_leave\()'
$mRt = $rxRt.Match($t)
if (-not $mRt.Success) { throw '找不到轮盘赌区段' }
$rtBlock = $mRt.Value

# 4) 从主文件移除这些区块
$t = $t.Remove($mRt.Index, $mRt.Length)
$t = $t.Remove($mR.Index, $mR.Length)
$t = $t.Remove($mP.Index, $mP.Length)
$t = $t.Remove($mConst.Index, $mConst.Length)

# 5) 跨模块函数去掉 static（声明在头文件，供轮盘赌文件调用）
foreach ($fn in 'game_room_of','game_to_room','game_log','game_priv','game_ai') {
    $t = [regex]::Replace($t, "static\s+(GRoom\*\s+|void\s+|string\s+)($fn\s*\()", '$1$2')
}
# 全局共享状态去掉 static（头文件 extern 声明）
foreach ($gv in 'g_grooms','g_gmx') {
    $t = [regex]::Replace($t, "static\s+(map<int, GRoom>\s+|recursive_mutex\s+)($gv\b)", '$1$2')
}
# 头文件已带默认参数，定义处去掉
$t = $t.Replace('const string& use_model = ""', 'const string& use_model')

# 6) 主文件引入内部头文件（放在 protocol.h 之后）
if (-not $t.Contains('"server_internal.h"')) {
    $t = [regex]::Replace($t, '#include "protocol\.h"', "#include `"protocol.h`"$nl#include `"server_internal.h`"", 1)
}

# 7) 生成内部头文件
$header = @(
    '// 服务器内部共享声明：结构体、游戏常量、跨模块函数与全局状态（v9.0.4 M3 拆分）。',
    '#pragma once',
    '#include <string>',
    '#include <vector>',
    '#include <map>',
    '#include <set>',
    '#include <utility>',
    '#include <mutex>',
    '#include <winsock2.h>',
    'using namespace std;',
    '',
    $constBlock,
    '',
    $structBlock,
    '',
    '// 跨模块共享全局状态（定义在 server.cpp）',
    'extern map<int, GRoom> g_grooms;',
    'extern recursive_mutex g_gmx;',
    'extern string g_ai_model;',
    'extern string g_ai_hard_model;',
    '',
    '// 跨模块函数（定义在 server.cpp）',
    'GRoom* game_room_of(int gid);',
    'void send_msg(SOCKET, const string&);',
    'void game_to_room(GRoom&, const string&);',
    'void game_log(GRoom&, const string&);',
    'void game_priv(GRoom&, int, const string&, const string&);',
    'string game_ai(const string&, const string&, int, const string& use_model = "");',
    '',
    '// 恶魔轮盘赌入口（定义在 server_roulette.cpp）',
    'void rt_start(int gid);',
    'void rt_tick(int gid);',
    'void rt_after_leave(GRoom& r);',
    'void rt_reset(GRoom& r);',
    'void rt_do_action(int gid, int idx, const string& action);',
    'void rt_do_item(int gid, int idx, int id);',
    'void rt_begin_action(GRoom& r);',
    'bool rt_all_humans_signed(GRoom& r);',
    'void rt_broadcast(GRoom& r);',
    ''
) -join $nl
[IO.File]::WriteAllText((Join-Path $root 'src\server\server_internal.h'), $header, $utf8)

# 8) 生成轮盘赌文件：内部函数保持 static，对外入口去掉 static
$rt = $rtBlock
$entryFns = 'rt_start','rt_tick','rt_after_leave','rt_reset','rt_do_action','rt_do_item','rt_begin_action','rt_all_humans_signed','rt_broadcast'
foreach ($fn in $entryFns) {
    $rt = [regex]::Replace($rt, "static\s+(void|bool)\s+($fn\s*\()", '$1 $2')
}
$rtCpp = @(
    '// 恶魔轮盘赌规则（v9.0.4 M3 从 server.cpp 拆出）：弹仓、血量、道具、回合与 AI 调度。',
    '#include "server_internal.h"',
    '#include "protocol.h"',
    '#include <windows.h>',
    '#include <thread>',
    '#include <cctype>',
    '#include <cstdlib>',
    '',
    $rt.TrimEnd(),
    ''
) -join $nl
[IO.File]::WriteAllText((Join-Path $root 'src\server\server_roulette.cpp'), $rtCpp, $utf8)
[IO.File]::WriteAllText($server, $t, $utf8)

"server.cpp 剩余行数：" + ($t -split "`n").Count
"server_roulette.cpp 行数：" + ($rtCpp -split "`n").Count
"server_internal.h 行数：" + ($header -split "`n").Count
