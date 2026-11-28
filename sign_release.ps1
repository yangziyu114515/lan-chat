# 代码签名脚本（局域网聊天）
# 用法：pwsh -File sign_release.ps1
# 说明：默认使用自签名证书完成流程；换成 CA 正式证书后即可获得系统与杀软信任。

$pfxPath = 'D:\局域网聊天\certs\lanchat_selfsigned.pfx'
$pfxPwd  = '***REMOVED-PASSWORD***'

$targets = @(
    'D:\局域网聊天\LanChatClient.exe',
    'D:\局域网聊天\LanChatServer.exe'
)

$signtool = 'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\signtool.exe'
if (-not (Test-Path $signtool)) {
    $signtool = (Get-ChildItem 'C:\Program Files (x86)\Windows Kits\10\bin' -Recurse -Filter signtool.exe |
                Where-Object { $_.FullName -match 'x64' } | Select-Object -First 1).FullName
}
if (-not $signtool) { throw '未找到 signtool.exe，请安装 Windows SDK' }
if (-not (Test-Path $pfxPath)) { throw "证书不存在：$pfxPath" }

foreach ($f in $targets) {
    if (-not (Test-Path $f)) { Write-Host "跳过（不存在）：$f"; continue }
    & $signtool sign /f $pfxPath /p $pfxPwd /fd sha256 /tr http://timestamp.digicert.com /td sha256 $f
    if ($LASTEXITCODE -eq 0) { Write-Host "已签名：$f" } else { Write-Host "签名失败：$f" }
}

foreach ($f in $targets) {
    if (-not (Test-Path $f)) { continue }
    $s = Get-AuthenticodeSignature -FilePath $f
    Write-Host ("{0} -> {1}" -f (Split-Path $f -Leaf), $s.Status)
}
