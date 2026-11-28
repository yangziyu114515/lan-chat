# 生成自签名代码签名证书（仅本机使用，不随发行包公开私钥）
# 用法：pwsh -File new_selfsigned_cert.ps1
# 产物：D:\局域网聊天\certs\lanchat_selfsigned.pfx（含私钥，请自行保管）

Import-Module PKI -ErrorAction SilentlyContinue
$out = 'D:\局域网聊天\certs'
New-Item -ItemType Directory -Path $out -Force | Out-Null

$cert = New-SelfSignedCertificate `
    -Type CodeSigningCert `
    -Subject "CN=Lan Chat Studio, O=Lan Chat, C=CN" `
    -CertStoreLocation "Cert:\CurrentUser\My" `
    -KeyExportPolicy Exportable `
    -KeyUsage DigitalSignature `
    -NotAfter (Get-Date).AddYears(3)

$pwd = ConvertTo-SecureString -String '***REMOVED-PASSWORD***' -Force -AsPlainText
Export-PfxCertificate -Cert $cert -FilePath "$out\lanchat_selfsigned.pfx" -Password $pwd | Out-Null
Export-Certificate  -Cert $cert -FilePath "$out\lanchat_selfsigned.cer" | Out-Null

Write-Host ("证书已生成，指纹：" + $cert.Thumbprint)
Write-Host "自签名证书不会被系统与杀软信任，仅用于验证签名流程。"
Write-Host "要真正消除拦截，请购买 CA 颁发的 OV / EV 代码签名证书后替换 sign_release.ps1 中的 PFX 路径与密码。"
