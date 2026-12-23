<#
LanChat 安装包构建脚本（NSIS 3.13）
用法：
  .\tools\make-installer.ps1            # 用 dist\ 现有 exe 打包
  .\tools\make-installer.ps1 -Build     # 先跑 build.ps1 再打包
前提：
  dist\client_v9.0.4.exe、dist\server_v9.0.4.exe 必须存在
输出：
  dist\LanChat_v9.0.4_setup.exe
说明：
  * 安装到 %LOCALAPPDATA%\LanChat（当前用户，免管理员），注册表写 HKCU，
    因为程序把 client_config.ini 写在 exe 同目录，装 Program Files 会无写权限。
  * 版本号同时出现在本脚本和 installer\LanChat.nsi 里；打包前会校验两边一致，
    避免出现「装完点运行找不到 client_vX.exe」的错位。
#>
[CmdletBinding()]
param([switch]$Build, [string]$Version = '9.0.4')
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $PSCommandPath)
if ([string]::IsNullOrWhiteSpace($Root) -or -not (Test-Path -LiteralPath $Root)) { throw "工程根无效：$Root" }
$Root = [IO.Path]::GetFullPath($Root).TrimEnd('\')
$Inst  = Join-Path $Root 'installer'
$Dist  = Join-Path $Root 'dist'
$Mk    = 'D:\msys64\mingw64\bin\makensis.exe'
$Nsi   = 'LanChat.nsi'

if (-not (Test-Path -LiteralPath $Mk)) { throw "找不到 makensis：$Mk" }
if ($Build) { & (Join-Path $Root 'build.ps1') -Version "$Version.0" }

# nsi 与脚本版本必须一致
$nsiPath = Join-Path $Inst $Nsi
$nsiText = [IO.File]::ReadAllText($nsiPath)
foreach ($needle in @("`"$Version`"", "client_v$Version.exe", "server_v$Version.exe", "LanChat_v${Version}_setup.exe")) {
    if ($nsiText -notmatch [regex]::Escape($needle)) { throw "installer\$Nsi 里没找到 $needle，先用 -Version $Version 同步 nsi 再打包" }
}

foreach ($exe in @("client_v$Version.exe", "server_v$Version.exe")) {
    $p = Join-Path $Dist $exe
    if (-not (Test-Path -LiteralPath $p)) { throw "缺少 $exe，先运行 build.ps1 -Version $Version.0" }
}

Push-Location $Inst
try {
    & $Mk '/V3' $Nsi
    if ($LASTEXITCODE -ne 0) { throw "makensis 失败（exit=$LASTEXITCODE）" }
}
finally { Pop-Location }

$setup = Join-Path $Dist "LanChat_v${Version}_setup.exe"
if (-not (Test-Path -LiteralPath $setup)) { throw "安装包未生成：$setup" }
"安装包：$setup"
"体积：{0:N0} KB" -f ((Get-Item -LiteralPath $setup).Length / 1KB)
"MD5 ：{0}" -f (Get-FileHash -LiteralPath $setup -Algorithm MD5).Hash
