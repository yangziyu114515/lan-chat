<#
LanChat 原生安装器构建脚本（C++/Win32，不依赖 NSIS/PowerShell 下载器）
用法：
  .\tools\make-native-installer.ps1 -Version 9.0.7
输出：
  dist\LanChat_v<版本>_native_setup.exe
#>
[CmdletBinding()]
param(
    [string]$Version = '9.0.7'
)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $PSCommandPath)
if ([string]::IsNullOrWhiteSpace($Root) -or -not (Test-Path -LiteralPath $Root)) { throw "工程根无效：$Root" }
$Root = [IO.Path]::GetFullPath($Root).TrimEnd('\')
$Dist = Join-Path $Root 'dist'
$Build = Join-Path $Root 'build\installer-native'
$ToolDir = 'D:\msys64\mingw64\bin'
$Gpp = Join-Path $ToolDir 'g++.exe'
$Source = Join-Path $Root 'installer\native\lanchat_setup.cpp'
$env:PATH = "$ToolDir;" + $env:PATH

if (-not (Test-Path -LiteralPath $Gpp)) { throw "找不到 g++：$Gpp" }
if (-not (Test-Path -LiteralPath $Source)) { throw "缺少原生安装器源码：$Source" }
New-Item -ItemType Directory -Path $Build,$Dist -Force | Out-Null

# 复制到 ASCII 构建目录，避开 MinGW/链接器对中文路径的编码问题。
$buildSource = Join-Path $Build 'lanchat_setup.cpp'
$buildRc = Join-Path $Build 'lanchat_setup.rc'
$buildIcon = Join-Path $Build 'lanchat.ico'
$buildManifest = Join-Path $Build 'LanChat.manifest'
Copy-Item -LiteralPath $Source -Destination $buildSource -Force
Copy-Item -LiteralPath (Join-Path $Root 'installer\native\lanchat_setup.rc') -Destination $buildRc -Force
Copy-Item -LiteralPath (Join-Path $Root 'resources\lanchat.ico') -Destination $buildIcon -Force
Copy-Item -LiteralPath (Join-Path $Root 'resources\LanChat.manifest') -Destination $buildManifest -Force

$outBuild = Join-Path $Build 'LanChat_native_setup.exe'
$resObj = Join-Path $Build 'setup_res.o'
if (Test-Path -LiteralPath $outBuild) { Remove-Item -LiteralPath $outBuild -Force }
if (Test-Path -LiteralPath $resObj) { Remove-Item -LiteralPath $resObj -Force }

Push-Location $Build
try {
    & (Join-Path $ToolDir 'windres.exe') -O coff 'lanchat_setup.rc' -o 'setup_res.o'
    if ($LASTEXITCODE -ne 0) { throw "资源编译失败（exit=$LASTEXITCODE）" }

    & $Gpp -std=c++11 -O2 -mwindows -municode -static -s `
        -finput-charset=UTF-8 `
        'lanchat_setup.cpp' 'setup_res.o' `
        -o 'LanChat_native_setup.exe' `
        -lwinhttp -lcomctl32 -lshell32 -lole32 -luuid -ladvapi32 -lgdi32
    if ($LASTEXITCODE -ne 0) { throw "原生安装器编译失败（exit=$LASTEXITCODE）" }
}
finally { Pop-Location }

$outDist = Join-Path $Dist "LanChat_v${Version}_native_setup.exe"
Copy-Item -LiteralPath $outBuild -Destination $outDist -Force

$item = Get-Item -LiteralPath $outDist
"原生安装包：$outDist"
"体积：{0:N0} KB" -f ($item.Length / 1KB)
"MD5 ：{0}" -f (Get-FileHash -LiteralPath $outDist -Algorithm MD5).Hash
"SHA256：{0}" -f (Get-FileHash -LiteralPath $outDist -Algorithm SHA256).Hash.ToLowerInvariant()
