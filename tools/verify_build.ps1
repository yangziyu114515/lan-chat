<#
LanChat 构建 / 安装包完整性校验脚本（v9.0.4 M7）
用法：
  .\tools\verify_build.ps1                         # 全量校验（含逻辑测试）
  .\tools\verify_build.ps1 -SkipLogic               # 跳过纯逻辑测试
  .\tools\verify_build.ps1 -SkipInstaller           # 跳过安装包检查
  .\tools\verify_build.ps1 -Version 9.0.6
说明：
  * 不启动界面、不联网、不模拟点击；只做文件 / 版本 / 素材 / 安装包静态校验。
  * 全部通过返回 0；任一失败返回 1，可作为打包前门禁。
#>
[CmdletBinding()]
param(
    [string]$Version = '9.0.6',
    [switch]$SkipLogic,
    [switch]$SkipInstaller
)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = [IO.Path]::GetFullPath((Join-Path $PSCommandPath '..\..'))
$script:pass = 0
$script:fail = 0

function Check {
    param([string]$Name, [bool]$Ok, [string]$Detail = '')
    if ($Ok) {
        $script:pass++
        Write-Host ("  [PASS] {0} {1}" -f $Name, $Detail) -ForegroundColor Green
    } else {
        $script:fail++
        Write-Host ("  [FAIL] {0} {1}" -f $Name, $Detail) -ForegroundColor Red
    }
}

function RequireFile {
    param([string]$Rel, [int]$MinKB = 0)
    $path = Join-Path $Root $Rel
    if (-not (Test-Path -LiteralPath $path)) { return $false }
    $len = (Get-Item -LiteralPath $path).Length
    if ($MinKB -gt 0 -and $len -lt ($MinKB * 1024)) { return $false }
    return $true
}

Write-Host "[1/4] 纯逻辑自动测试" -ForegroundColor Cyan
if ($SkipLogic) {
    Write-Host "  [SKIP] 已跳过 -SkipLogic"
} else {
    $logic = Join-Path $Root 'tools\run_tests.ps1'
    if (Test-Path -LiteralPath $logic) {
        try {
            & $logic
            Check '逻辑测试全部通过' ($LASTEXITCODE -eq 0)
        } catch {
            Check '逻辑测试全部通过' $false $_.Exception.Message
        }
    } else {
        Check '逻辑测试脚本存在' $false $logic
    }
}

Write-Host "[2/4] 版本号一致性" -ForegroundColor Cyan
$clientH = Join-Path $Root 'src\client\client_internal.h'
$serverCpp = Join-Path $Root 'src\server\server.cpp'
$nsi = Join-Path $Root 'installer\LanChat.nsi'
$readme = Join-Path $Root 'README.txt'

$clientVer = if (Test-Path -LiteralPath $clientH) { (Select-String -Path $clientH -Pattern "MY_VERSION\s+`"$Version`"" -Quiet) } else { $false }
$serverVer = if (Test-Path -LiteralPath $serverCpp) { (Select-String -Path $serverCpp -Pattern "MY_VERSION\s+`"$Version`"" -Quiet) } else { $false }
Check "客户端版本宏 = $Version" $clientVer
Check "服务端版本宏 = $Version" $serverVer

if (Test-Path -LiteralPath $nsi) {
    $nsiText = Get-Content -LiteralPath $nsi -Raw
    Check 'nsi PRODUCT_VERSION' ($nsiText -match "PRODUCT_VERSION\s+`"$Version`"")
    Check 'nsi 客户端 exe 名' ($nsiText -match "client_v$Version\.exe")
    Check 'nsi 服务端 exe 名' ($nsiText -match "server_v$Version\.exe")
    Check 'nsi 安装包文件名' ($nsiText -match "LanChat_v$Version`_setup\.exe")
} else {
    Check 'nsi 脚本存在' $false
}

if (Test-Path -LiteralPath $readme) {
    $head = (Get-Content -LiteralPath $readme -TotalCount 1)
    Check 'README 首行版本号' ($head -eq "LAN CHAT v$Version") $head
} else {
    Check 'README.txt 存在' $false
}

Write-Host "[3/4] 编译产物与打包素材" -ForegroundColor Cyan
$clientExe = "dist\client_v$Version.exe"
$serverExe = "dist\server_v$Version.exe"
Check '客户端 exe 存在且 >500KB' (RequireFile $clientExe 500)
Check '服务端 exe 存在且 >500KB' (RequireFile $serverExe 500)

# v9.0.6 M1：Win7 兼容导入表门禁（objdump 扫描；中文路径先复制到 ASCII 临时文件再分析）
Write-Host "  --- Win7 兼容导入表扫描 ---"
$objdump = $null
$cmdOd = Get-Command objdump.exe -ErrorAction SilentlyContinue
if ($cmdOd) { $objdump = $cmdOd.Source }
elseif (Test-Path -LiteralPath 'D:\msys64\mingw64\bin\objdump.exe') { $objdump = 'D:\msys64\mingw64\bin\objdump.exe' }
if (-not $objdump) {
    Check 'objdump 可用（Win7 兼容扫描）' $false '未找到 objdump.exe'
} else {
    # Win7 自带或随系统组件提供的常见 DLL 白名单；新增依赖时需确认 Win7 可用性后再加入。
    $dllAllow = @(
        'advapi32.dll','comctl32.dll','comdlg32.dll','dwmapi.dll','gdi32.dll','gdiplus.dll',
        'kernel32.dll','msvcrt.dll','ole32.dll','shell32.dll','user32.dll','winmm.dll','ws2_32.dll',
        'winhttp.dll','version.dll','oleaut32.dll','shlwapi.dll','crypt32.dll','secur32.dll',
        'iphlpapi.dll','dnsapi.dll','userenv.dll','psapi.dll','setupapi.dll','imm32.dll',
        'uxtheme.dll','rpcrt4.dll','bcrypt.dll','ncrypt.dll','wtsapi32.dll','propsys.dll',
        'windowscodecs.dll','msimg32.dll','normaliz.dll','dbghelp.dll','wsock32.dll','ntdll.dll',
        'combase.dll'
    )
    # 硬阻断：编译器运行库 / UCRT / API-MS 虚拟 DLL，Win7 原生不保证存在（应保持 -static）。
    $dllBlockRegex = @('^api-ms-win-','^ext-ms-','^libgcc','^libstdc\+\+','^libwinpthread',
                       '^vcruntime','^msvcp','^ucrtbase')
    # Win8+ 才有的导出符号；如需使用必须 GetProcAddress 动态加载，不能出现在导入表。
    $symBlock = @('WaitOnAddress','PathCch','GetSystemTimePreciseAsFileTime','SetThreadDescription',
                  'GetDpiForWindow','GetDpiForSystem','CreateFile2','GetTempPath2')
    foreach ($exeRel in @($clientExe, $serverExe)) {
        $exeFull = Join-Path $Root $exeRel
        if (-not (Test-Path -LiteralPath $exeFull)) { continue }
        $tmpExe = Join-Path $env:TEMP ("lc_dep_{0}.exe" -f ([guid]::NewGuid().ToString('N')))
        Copy-Item -LiteralPath $exeFull -Destination $tmpExe -Force
        try {
            $dump = ((& $objdump -p $tmpExe 2>$null) -join "`n")
            $dlls = [regex]::Matches($dump, 'DLL Name:\s*([^\r\n]+)') |
                    ForEach-Object { $_.Groups[1].Value.Trim().ToLowerInvariant() } |
                    Sort-Object -Unique
            $badDll = @($dlls | Where-Object {
                $n = $_; $hit = $false
                foreach ($rx in $dllBlockRegex) { if ($n -match $rx) { $hit = $true; break } }
                $hit
            })
            $unknownDll = @($dlls | Where-Object { $dllAllow -notcontains $_ })
            $badSym = @($symBlock | Where-Object { $dump -match [regex]::Escape($_) })
            Check "$exeRel 无运行库/API-MS 高风险依赖" ($badDll.Count -eq 0) ($badDll -join ', ')
            Check "$exeRel 导入 DLL 均在 Win7 白名单" ($unknownDll.Count -eq 0) ($unknownDll -join ', ')
            Check "$exeRel 无 Win8+ 高版本符号" ($badSym.Count -eq 0) ($badSym -join ', ')
        } finally {
            Remove-Item -LiteralPath $tmpExe -Force -ErrorAction SilentlyContinue
        }
    }
}

$rtDir = Join-Path $Root 'dist\rt'
$rtCount = if (Test-Path -LiteralPath $rtDir) { (Get-ChildItem -LiteralPath $rtDir -File).Count } else { 0 }
Check '轮盘赌素材 rt 目录（≥9 个文件）' ($rtCount -ge 9) "共 $rtCount 个"

$vlcDll = Join-Path $Root 'vendor\vlc\libvlc.dll'
$vlcCore = Join-Path $Root 'vendor\vlc\libvlccore.dll'
Check 'VLC libvlc.dll' (Test-Path -LiteralPath $vlcDll)
Check 'VLC libvlccore.dll' (Test-Path -LiteralPath $vlcCore)

Check 'README.txt' (Test-Path -LiteralPath $readme)
Check 'LICENSE.txt' (Test-Path -LiteralPath (Join-Path $Root 'LICENSE.txt'))
$changelog = "_pub\v$Version\changelog_v$Version.md"
Check '更新说明 changelog' (RequireFile $changelog)

Write-Host "[4/4] 安装包" -ForegroundColor Cyan
if ($SkipInstaller) {
    Write-Host "  [SKIP] 已跳过 -SkipInstaller"
} else {
    $setup = "dist\LanChat_v$Version`_setup.exe"
    if (RequireFile $setup 5120) {
        $fi = Get-Item -LiteralPath (Join-Path $Root $setup)
        $md5 = (Get-FileHash -LiteralPath $fi.FullName -Algorithm MD5).Hash
        $kb = [math]::Round($fi.Length / 1KB, 1)
        Check '安装包存在且 >5MB' $true "$kb KB  MD5 $md5"
    } else {
        Check '安装包存在且 >5MB' $false $setup
    }
}

Write-Host ""
Write-Host ("校验合计：通过 {0}，失败 {1}" -f $script:pass, $script:fail)
if ($script:fail -gt 0) {
    Write-Host '结果：失败' -ForegroundColor Red
    exit 1
}
Write-Host '结果：全部通过' -ForegroundColor Green
exit 0
