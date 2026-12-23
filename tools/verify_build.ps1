<#
LanChat 构建 / 安装包完整性校验脚本（v9.0.4 M7）
用法：
  .\tools\verify_build.ps1                         # 全量校验（含逻辑测试）
  .\tools\verify_build.ps1 -SkipLogic               # 跳过纯逻辑测试
  .\tools\verify_build.ps1 -SkipInstaller           # 跳过安装包检查
  .\tools\verify_build.ps1 -Version 9.0.4
说明：
  * 不启动界面、不联网、不模拟点击；只做文件 / 版本 / 素材 / 安装包静态校验。
  * 全部通过返回 0；任一失败返回 1，可作为打包前门禁。
#>
[CmdletBinding()]
param(
    [string]$Version = '9.0.4',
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
