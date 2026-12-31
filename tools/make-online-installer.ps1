<#
LanChat 在线引导安装包构建脚本（NSIS 3.13）
用法：
  .\tools\make-online-installer.ps1 -Version 9.0.7
输出：
  dist\LanChat_v<版本>_online_setup.exe（体积很小的通用引导器）
运行时行为：
  自动查询 Gitee / GitHub latest Release，选择最新 LanChat_v*_setup.exe；
  若最新 latest.json 含 setup.sha256/size，则校验，否则至少校验文件大小。
说明：
  引导器本身不绑定某个离线包哈希，因此离线包重新打包后无需重打在线包；
  但发布新版本时仍应上传最新离线 setup、在线 setup 和 latest.json。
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
$Inst = Join-Path $Root 'installer'
$Dist = Join-Path $Root 'dist'
$Mk   = 'D:\msys64\mingw64\bin\makensis.exe'
$Nsi  = 'LanChatOnline.nsi'
$Online = Join-Path $Dist "LanChat_v${Version}_online_setup.exe"
$Offline = Join-Path $Dist "LanChat_v${Version}_setup.exe"

if (-not (Test-Path -LiteralPath $Mk)) { throw "找不到 makensis：$Mk" }
if (-not (Test-Path -LiteralPath (Join-Path $Inst $Nsi))) { throw "缺少 $Nsi" }

if (Test-Path -LiteralPath $Offline) {
    $offlineHash = (Get-FileHash -LiteralPath $Offline -Algorithm SHA256).Hash.ToLowerInvariant()
    Write-Host "当前离线包（仅参考，不写入在线包）：$Offline"
    Write-Host "SHA256：$offlineHash"
} else {
    Write-Warning "未发现当前版本离线包；在线包仍可构建，但发布前请先打离线包。"
}

$nsiPath = Join-Path $Inst $Nsi
Push-Location $Inst
try {
    & $Mk '/V3' "/DPRODUCT_VERSION=$Version" $Nsi
    if ($LASTEXITCODE -ne 0) { throw "makensis 在线包失败（exit=$LASTEXITCODE）" }
}
finally { Pop-Location }

if (-not (Test-Path -LiteralPath $Online)) { throw "在线包未生成：$Online" }
$size = (Get-Item -LiteralPath $Online).Length
if ($size -gt 5MB) { Write-Warning "在线包体积异常偏大（$([math]::Round($size/1MB,2)) MB），请确认没有把完整包打进 NSIS" }
"在线安装包：$Online"
"体积：{0:N0} KB" -f ($size / 1KB)
"MD5 ：{0}" -f (Get-FileHash -LiteralPath $Online -Algorithm MD5).Hash
"SHA256：{0}" -f (Get-FileHash -LiteralPath $Online -Algorithm SHA256).Hash
