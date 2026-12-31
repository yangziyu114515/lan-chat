<#
LanChat 统一构建脚本（MinGW-w64 GCC 16.2 / MSYS2）
用法：
  .\build.ps1                  # 编译双端到 dist\
  .\build.ps1 -Version 8.9.9.0 # 指定版本号（同步 rc + 产物名）
  .\build.ps1 -Clean           # 先清空 build\
说明：
  * 源码统一用 UTF-8 存放（src\），编译前自动转 GBK 副本到 build\。
  * 资源编译必须在 build\ 内用相对路径：windres/ld 处理含中文的绝对路径会编码失败。
  * 工具链：D:\msys64\mingw64\bin（GCC 16.2.0 + binutils 2.47）
#>
[CmdletBinding()]
param(
    [string]$Version = '8.9.9.0',
    [switch]$Clean,
    [switch]$SkipTests
)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = $PSCommandPath | Split-Path -Parent
if ([string]::IsNullOrWhiteSpace($Root) -or -not [IO.Path]::IsPathRooted($Root) -or -not (Test-Path -LiteralPath $Root)) {
    throw "工程根目录无效：$Root"
}
$Root  = [IO.Path]::GetFullPath($Root).TrimEnd('\')
$Build = Join-Path $Root 'build'
$Dist  = Join-Path $Root 'dist'
$Res   = Join-Path $Root 'resources'
$ToolDir = 'D:\msys64\mingw64\bin'

$Gpp     = Join-Path $ToolDir 'g++.exe'
$Gcc     = Join-Path $ToolDir 'gcc.exe'
$Windres = Join-Path $ToolDir 'windres.exe'
foreach ($t in @($Gpp, $Gcc, $Windres)) {
    if (-not (Test-Path -LiteralPath $t)) { throw "找不到工具链：$t" }
}
$env:PATH = "$ToolDir;" + $env:PATH

function Assert-SafeDir([string]$path, [string]$mustEndWith) {
    $p = [IO.Path]::GetFullPath($path).TrimEnd('\')
    if ([string]::IsNullOrWhiteSpace($p)) { throw "拒绝操作：路径为空" }
    if (-not [IO.Path]::IsPathRooted($p)) { throw "拒绝操作：不是绝对路径 $p" }
    if ($p -match '^[A-Za-z]:$' -or $p -eq '\' -or $p -eq '') { throw "拒绝操作：路径落在盘符根 $p" }
    if ($p.Split('\').Count -lt 4) { throw "拒绝操作：层级过浅 $p" }
    if ($mustEndWith -and $p -notlike "*\$mustEndWith") { throw "拒绝操作：路径不是预期目录 $p（应位于 *\$mustEndWith）" }
    return $p
}

function Log([string]$m) { Write-Host ("[{0}] {1}" -f (Get-Date -Format 'HH:mm:ss'), $m) }
function Run([string]$exe, [string[]]$argList, [string]$tag) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath $exe -ArgumentList $argList -NoNewWindow -Wait -PassThru `
        -RedirectStandardOutput (Join-Path $Build '_o.log') -RedirectStandardError (Join-Path $Build '_e.log')
    $sw.Stop()
    $err = @()
    $ef = Join-Path $Build '_e.log'
    if (Test-Path $ef) { $err = Get-Content $ef }
    $real = @($err | Where-Object { $_ -match ': error' })
    Log ("{0}  EXIT={1} {2:N1}s" -f $tag, $p.ExitCode, $sw.Elapsed.TotalSeconds)
    if ($real.Count -gt 0) { $real | Select-Object -First 20 | ForEach-Object { Write-Host "    $_" } }
    if ($p.ExitCode -ne 0) { throw "$tag 失败（exit=$($p.ExitCode)）" }
}
function Sync-RcVersion([string]$rcPath, [string]$ver) {
    $parts = $ver.Split('.') | ForEach-Object { [int]$_ }
    while ($parts.Count -lt 4) { $parts += 0 }
    # rc 源文件是 UTF-8（含中文公司名/文件说明），必须用 UTF-8 读写；旧逻辑用 ASCII 会把中文写成 ?
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    $raw = [IO.File]::ReadAllText($rcPath, [Text.Encoding]::UTF8)
    $raw = [regex]::Replace($raw, 'FILEVERSION\s+[\d,]+',    "FILEVERSION "    + ($parts -join ','))
    $raw = [regex]::Replace($raw, 'PRODUCTVERSION\s+[\d,]+', "PRODUCTVERSION " + ($parts -join ','))
    $raw = [regex]::Replace($raw, '(VALUE\s+"FileVersion"\s*,\s*")[^"]*(")',    "`${1}$ver`${2}")
    $raw = [regex]::Replace($raw, '(VALUE\s+"ProductVersion"\s*,\s*")[^"]*(")', "`${1}$ver`${2}")
    [IO.File]::WriteAllText($rcPath, $raw, $utf8NoBom)
}

Log "==== LanChat build  Version=$Version  Root=$Root ===="
if ($Clean) {
    $safeBuild = Assert-SafeDir $Build 'LanChat\build'
    if (Test-Path -LiteralPath $safeBuild) {
        Get-ChildItem -LiteralPath $safeBuild -Force | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue
        Log "已清空 $safeBuild"
    }
}
foreach ($p in @($Build, $Dist)) { if (-not (Test-Path $p)) { New-Item -ItemType Directory -Path $p -Force | Out-Null } }

# 1) UTF-8 -> GBK 编译副本（源码保持 UTF-8，编译副本不进版本库）
$gbk = [Text.Encoding]::GetEncoding(936)
foreach ($name in @('client','server')) {
    $src = Join-Path $Root ("src\{0}\{0}.cpp" -f $name)
    if (-not (Test-Path -LiteralPath $src)) { throw "缺少源码：$src" }
    $dst = Join-Path $Build ("{0}_gbk.cpp" -f $name)
    [IO.File]::WriteAllText($dst, [IO.File]::ReadAllText($src, [Text.Encoding]::UTF8), $gbk)
    Log "转码 $name.cpp -> build\$($name)_gbk.cpp"
}
# v9.0.4 M3：服务器拆分出的轮盘赌规则文件同样转码到 build\
$rtSrc = Join-Path $Root 'src\server\server_roulette.cpp'
if (Test-Path -LiteralPath $rtSrc) {
    [IO.File]::WriteAllText((Join-Path $Build 'server_roulette_gbk.cpp'), [IO.File]::ReadAllText($rtSrc, [Text.Encoding]::UTF8), $gbk)
    Log '转码 server_roulette.cpp -> build\server_roulette_gbk.cpp'
}
# v9.0.4 M3：多人游戏（卧底/狼人杀/剧本杀）规则文件同样转码
$gmSrc = Join-Path $Root 'src\server\server_games.cpp'
if (Test-Path -LiteralPath $gmSrc) {
    [IO.File]::WriteAllText((Join-Path $Build 'server_games_gbk.cpp'), [IO.File]::ReadAllText($gmSrc, [Text.Encoding]::UTF8), $gbk)
    Log '转码 server_games.cpp -> build\server_games_gbk.cpp'
}
# v9.0.4 M3：一起看信令文件同样转码
$wtSrc = Join-Path $Root 'src\server\server_watch.cpp'
if (Test-Path -LiteralPath $wtSrc) {
    [IO.File]::WriteAllText((Join-Path $Build 'server_watch_gbk.cpp'), [IO.File]::ReadAllText($wtSrc, [Text.Encoding]::UTF8), $gbk)
    Log '转码 server_watch.cpp -> build\server_watch_gbk.cpp'
}
# v9.0.4 M3：Supabase 桥接文件同样转码
$sbSrc = Join-Path $Root 'src\server\server_supabase.cpp'
if (Test-Path -LiteralPath $sbSrc) {
    [IO.File]::WriteAllText((Join-Path $Build 'server_supabase_gbk.cpp'), [IO.File]::ReadAllText($sbSrc, [Text.Encoding]::UTF8), $gbk)
    Log '转码 server_supabase.cpp -> build\server_supabase_gbk.cpp'
}
# v9.0.4 M3：AI 调用段文件同样转码
$aiSrc = Join-Path $Root 'src\server\server_ai.cpp'
if (Test-Path -LiteralPath $aiSrc) {
    [IO.File]::WriteAllText((Join-Path $Build 'server_ai_gbk.cpp'), [IO.File]::ReadAllText($aiSrc, [Text.Encoding]::UTF8), $gbk)
    Log '转码 server_ai.cpp -> build\server_ai_gbk.cpp'
}
# v9.0.4 M4：客户端拆分出的闪屏文件同样转码
$clSpSrc = Join-Path $Root 'src\client\client_splash.cpp'
if (Test-Path -LiteralPath $clSpSrc) {
    [IO.File]::WriteAllText((Join-Path $Build 'client_splash_gbk.cpp'), [IO.File]::ReadAllText($clSpSrc, [Text.Encoding]::UTF8), $gbk)
    Log '转码 client_splash.cpp -> build\client_splash_gbk.cpp'
}
# v9.0.4：头文件（公共协议 protocol.h、本机私有密钥 secrets_local.h）同样转成 GBK 副本放到 build\。
# 先清掉上一次的副本，避免源文件已删除时 build\ 里还残留旧副本而被误编进去。
$common = Join-Path $Root 'src\common'
$headers = @()
if (Test-Path -LiteralPath $common) { $headers += @(Get-ChildItem -LiteralPath $common -Filter *.h -File) }
$srvHdr = Join-Path $Root 'src\server'
if (Test-Path -LiteralPath $srvHdr) { $headers += @(Get-ChildItem -LiteralPath $srvHdr -Filter *.h -File | Where-Object { $_.Name -ne 'secrets_local.h' }) }
$cliHdr = Join-Path $Root 'src\client'
if (Test-Path -LiteralPath $cliHdr) { $headers += @(Get-ChildItem -LiteralPath $cliHdr -Filter *.h -File) }
foreach ($h in $headers) { $old = Join-Path $Build $h.Name; if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Force } }
$slName = 'secrets_local.h'
$slSrc = Join-Path $Root "src\server\$slName"
$slOld = Join-Path $Build $slName
if (Test-Path -LiteralPath $slOld) { Remove-Item -LiteralPath $slOld -Force }
if (Test-Path -LiteralPath $slSrc) { $headers += Get-Item -LiteralPath $slSrc }
else { Log "未找到 src\server\secrets_local.h：本次按“未配置内嵌密钥”编译（AI 与 Supabase 需用 ini 配置）" }
foreach ($h in $headers) {
    $dst = Join-Path $Build $h.Name
    [IO.File]::WriteAllText($dst, [IO.File]::ReadAllText($h.FullName, [Text.Encoding]::UTF8), $gbk)
    Log "转码 $($h.Name) -> build\"
}

# M7 门禁：打包前先跑纯逻辑自动测试，任一失败则停止（-SkipTests 可跳过）。
if (-not $SkipTests) {
    Log '运行纯逻辑自动测试...'
    & (Join-Path $Root 'tools\run_tests.ps1')
    if ($LASTEXITCODE -ne 0) { throw "纯逻辑测试未通过，停止打包（exit=$LASTEXITCODE）" }
} else {
    Log '已按 -SkipTests 跳过纯逻辑测试'
}

# 2) 资源（rc + ico 复制到 build，相对路径处理）
Copy-Item (Join-Path $Res '*.rc') $Build -Force
Copy-Item (Join-Path $Res '*.ico') $Build -Force
Copy-Item (Join-Path $Res '*.manifest') $Build -Force
Sync-RcVersion (Join-Path $Build 'LanChatClient.rc') $Version
Sync-RcVersion (Join-Path $Build 'LanChatServer.rc') $Version
Log "rc 版本同步为 $Version"

$libs   = @('-lws2_32','-lshell32','-lcomctl32','-lgdi32','-lcomdlg32','-lwinhttp','-lversion','-lwinmm','-lgdiplus','-ldwmapi','-lole32','-luuid','-lmfuuid','-ladvapi32')
$tagVer = 'v' + ($Version.Split('.')[0..2] -join '.')

Push-Location $Build
try {
    # 3) 编译对象
    Run $Gpp @('-c','client_gbk.cpp','-o','client.o','-std=c++11','-O2','-finput-charset=GBK','-fexec-charset=GBK') 'client 编译'
    if (Test-Path -LiteralPath (Join-Path $Build 'client_splash_gbk.cpp')) {
        Run $Gpp @('-c','client_splash_gbk.cpp','-o','client_splash.o','-std=c++11','-O2','-finput-charset=GBK','-fexec-charset=GBK') 'client 闪屏模块编译'
    }
    Run $Gpp @('-c','server_gbk.cpp','-o','server.o','-std=c++11','-O2','-finput-charset=GBK','-fexec-charset=GBK') 'server 编译'
    if (Test-Path -LiteralPath (Join-Path $Build 'server_roulette_gbk.cpp')) {
        Run $Gpp @('-c','server_roulette_gbk.cpp','-o','server_roulette.o','-std=c++11','-O2','-finput-charset=GBK','-fexec-charset=GBK') 'server 轮盘赌模块编译'
    }
    if (Test-Path -LiteralPath (Join-Path $Build 'server_games_gbk.cpp')) {
        Run $Gpp @('-c','server_games_gbk.cpp','-o','server_games.o','-std=c++11','-O2','-finput-charset=GBK','-fexec-charset=GBK') 'server 多人游戏模块编译'
    }
    if (Test-Path -LiteralPath (Join-Path $Build 'server_watch_gbk.cpp')) {
        Run $Gpp @('-c','server_watch_gbk.cpp','-o','server_watch.o','-std=c++11','-O2','-finput-charset=GBK','-fexec-charset=GBK') 'server 一起看模块编译'
    }
    if (Test-Path -LiteralPath (Join-Path $Build 'server_supabase_gbk.cpp')) {
        Run $Gpp @('-c','server_supabase_gbk.cpp','-o','server_supabase.o','-std=c++11','-O2','-finput-charset=GBK','-fexec-charset=GBK') 'server Supabase 模块编译'
    }
    if (Test-Path -LiteralPath (Join-Path $Build 'server_ai_gbk.cpp')) {
        Run $Gpp @('-c','server_ai_gbk.cpp','-o','server_ai.o','-std=c++11','-O2','-finput-charset=GBK','-fexec-charset=GBK') 'server AI 模块编译'
    }

    # 4) 资源
    $prep = @("--preprocessor=$Gcc",'--preprocessor-arg=-E','--preprocessor-arg=-xc++','--preprocessor-arg=-DRC_INVOKED','-I.')
    # --codepage=65001 让 windres 按 UTF-8 解析 rc 里的中文版本字符串，避免属性显示问号
    Run $Windres (@('--codepage=65001','-i','LanChatClient.rc','-O','coff','-o','client_res.o') + $prep) 'client 资源'
    Run $Windres (@('--codepage=65001','-i','LanChatServer.rc','-O','coff','-o','server_res.o') + $prep) 'server 资源'

    # 5) 链接（先出 build，再用 PowerShell 复制到 dist，绕开中文路径）
    $clientObjs = @('client.o')
    if (Test-Path -LiteralPath (Join-Path $Build 'client_splash.o')) { $clientObjs += 'client_splash.o' }
    Run $Gpp (@($clientObjs,'client_res.o','-o',"client_$tagVer.exe") + $libs + @('-std=c++11','-O2','-mwindows','-static','-s')) 'client 链接'
    $serverObjs = @('server.o')
    if (Test-Path -LiteralPath (Join-Path $Build 'server_roulette.o')) { $serverObjs += 'server_roulette.o' }
    if (Test-Path -LiteralPath (Join-Path $Build 'server_games.o')) { $serverObjs += 'server_games.o' }
    if (Test-Path -LiteralPath (Join-Path $Build 'server_watch.o')) { $serverObjs += 'server_watch.o' }
    if (Test-Path -LiteralPath (Join-Path $Build 'server_supabase.o')) { $serverObjs += 'server_supabase.o' }
    if (Test-Path -LiteralPath (Join-Path $Build 'server_ai.o')) { $serverObjs += 'server_ai.o' }
    Run $Gpp (@($serverObjs,'server_res.o','-o',"server_$tagVer.exe") + $libs + @('-std=c++11','-O2','-mwindows','-static','-s')) 'server 链接'

    Copy-Item "client_$tagVer.exe" (Join-Path $Dist "client_$tagVer.exe") -Force
    Copy-Item "server_$tagVer.exe" (Join-Path $Dist "server_$tagVer.exe") -Force
    # 复制 VLC 运行时到 dist（开发直跑 dist\server_v9.0.2.exe 也能内联播放；安装包仍从 vendor\vlc 打包）
    if (-not (Test-Path (Join-Path $Dist 'vlc\libvlc.dll'))) {
        Copy-Item (Join-Path $Root 'vendor\vlc') (Join-Path $Dist 'vlc') -Recurse -Force
        Log "已复制 vendor\vlc -> dist\vlc"
    }
    # 复制恶魔轮盘赌 AI 美术素材到 dist\rt（客户端按 exe 同目录 rt\ 加载；源用 \* 避免目标已存在时嵌套成 rt\rt）
    $rtSrc = Join-Path $Res 'rt'
    $rtDst = Join-Path $Dist 'rt'
    if (Test-Path $rtSrc) {
        if (-not (Test-Path $rtDst)) { New-Item -ItemType Directory -Path $rtDst -Force | Out-Null }
        Copy-Item (Join-Path $rtSrc '*') $rtDst -Recurse -Force
        Log "已同步 resources\rt -> dist\rt"
    }
}
finally { Pop-Location }

Log '==== 构建完成 ===='
Get-ChildItem $Dist -Filter *.exe | ForEach-Object {
    Log ("{0}  {1:N1} KB  MD5={2}" -f $_.Name, ($_.Length/1KB), (Get-FileHash $_.FullName -Algorithm MD5).Hash)
}
