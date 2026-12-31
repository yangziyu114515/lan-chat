<#
LanChat 增量更新载荷暂存脚本（与 installer\LanChat.nsi 的文件清单保持一致）
用法：
  .\tools\stage-payload.ps1 -Version 9.0.6
输出：
  dist\payload\  —— 镜像安装目录中由程序分发的全部文件（不含用户配置/聊天记录/收到的文件）
随后用 tools\build-manifest.ps1 -PayloadDir dist\payload 生成 latest.json。
说明：
  * 只暂存“程序自带文件”：client/server exe、README/LICENSE、帮助、rt 素材、vlc 解码包。
  * client_config.ini、聊天日志、收到的文件、uninst.exe、旧版本 exe 一律不进清单（用户数据不更新）。
#>
[CmdletBinding()]
param([string]$Version = '9.0.6')
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $PSCommandPath)
$Dist = Join-Path $Root 'dist'
$Pay  = Join-Path $Dist 'payload'
$Vendor = Join-Path $Root 'vendor\vlc'

foreach ($exe in @("client_v$Version.exe", "server_v$Version.exe")) {
    if (-not (Test-Path -LiteralPath (Join-Path $Dist $exe))) { throw "缺少 dist\$exe，先运行 build.ps1 -Version $Version.0" }
}

if (Test-Path -LiteralPath $Pay) { Remove-Item -LiteralPath $Pay -Recurse -Force }
New-Item -ItemType Directory -Path $Pay -Force | Out-Null

function Copy-File([string]$From, [string]$ToRel) {
    $to = Join-Path $Pay $ToRel
    New-Item -ItemType Directory -Path (Split-Path $to -Parent) -Force | Out-Null
    Copy-Item -LiteralPath $From -Destination $to -Force
}

# 根目录文件
Copy-File (Join-Path $Dist "client_v$Version.exe") "client_v$Version.exe"
Copy-File (Join-Path $Dist "server_v$Version.exe") "server_v$Version.exe"
Copy-File (Join-Path $Root 'README.txt') 'README.txt'
Copy-File (Join-Path $Root 'LICENSE.txt') 'LICENSE.txt'

# 帮助目录（与 NSIS 一致）
Copy-File (Join-Path $Root 'README.txt') '帮助\使用说明.txt'
Copy-File (Join-Path $Root 'LICENSE.txt') '帮助\许可协议.txt'
$cl = Join-Path $Root "_pub\v$Version\changelog_v$Version.md"
if (Test-Path -LiteralPath $cl) { Copy-File $cl "帮助\更新说明_v$Version.txt" }
else { Write-Warning "缺少更新说明 $cl，已跳过（不影响增量清单）" }

# 收到的文件目录：只放预置说明（与 NSIS 一致）
$recv = Join-Path $Pay '收到的文件\接收文件说明.txt'
New-Item -ItemType Directory -Path (Split-Path $recv -Parent) -Force | Out-Null
$recvText = "LAN CHAT 接收的文件、语音消息会自动保存在本文件夹。`r`n`r`n安装版默认路径：$env:LOCALAPPDATA\LanChat\收到的文件`r`n便携版则在 client_v$Version.exe 同目录的「收到的文件」文件夹内。`r`n"
[IO.File]::WriteAllText($recv, $recvText, (New-Object Text.UTF8Encoding($false)))

# 游戏素材 rt（dist\rt 由 build.ps1 从 resources\rt 同步）
$rtSrc = Join-Path $Dist 'rt'
if (Test-Path -LiteralPath $rtSrc) {
    Copy-Item -LiteralPath $rtSrc -Destination (Join-Path $Pay 'rt') -Recurse -Force
} else { Write-Warning "缺少 dist\rt，跳过素材目录" }

# VLC 解码包（约 48MB，变化很少；清单会记录哈希，未变化的文件不会重复下载）
if (Test-Path -LiteralPath $Vendor) {
    Copy-Item -LiteralPath $Vendor -Destination (Join-Path $Pay 'vlc') -Recurse -Force
} else { Write-Warning "缺少 vendor\vlc，跳过解码包" }

$count = (Get-ChildItem -LiteralPath $Pay -Recurse -File).Count
$sizeMB = [math]::Round(((Get-ChildItem -LiteralPath $Pay -Recurse -File | Measure-Object Length -Sum).Sum / 1MB), 1)
Write-Host "[stage] $Pay"
Write-Host "[stage] 文件数=$count  总体积=${sizeMB} MB"
