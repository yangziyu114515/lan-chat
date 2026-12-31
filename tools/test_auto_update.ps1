<#
LanChat 增量更新引擎本地端到端测试（无需联网、无需管理员）
用法：
  .\tools\test_auto_update.ps1
  .\tools\test_auto_update.ps1 -Version 9.0.5
原理：
  1. 用 TcpListener 在 127.0.0.1 起一个最小 HTTP 服务，提供 latest.json 与内容寻址文件；
  2. 构造一个旧安装目录（含一个过期文件 rt\gun.png）和新版本载荷（含中文路径）；
  3. 调用 dist\client_v<ver>.exe --lcu-test 走真实 WinHTTP + SHA256 + 暂存下载；
  4. 断言退出码 0、报告 STAGE OK、暂存文件哈希全部正确，且旧文件未被提前覆盖（暂存模式）。
#>
[CmdletBinding()]
param(
    [string]$Version = '9.0.5',
    [ValidateSet('client','server')][string]$Scope = 'client',
    [switch]$SkipApply
)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $PSCommandPath)
$exePrefix = if ($Scope -eq 'client') { 'client' } else { 'server' }
$Exe  = Join-Path $Root "dist\${exePrefix}_v$Version.exe"
if (-not (Test-Path -LiteralPath $Exe)) { throw "找不到 $Exe，先运行 .\build.ps1 -Version $Version.0 -SkipTests" }

$Work = Join-Path $env:TEMP ("lcu_e2e_" + [Guid]::NewGuid().ToString('N').Substring(0,8))
$Pay  = Join-Path $Work 'payload'
$Inst = Join-Path $Work 'install'
New-Item -ItemType Directory -Path $Pay -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $Inst 'rt') -Force | Out-Null

# 1) 构造新版本载荷（client 用真实 PE，便于 --apply 后助手能成功启动重启程序）
$whereExe = Join-Path $env:WINDIR 'System32\where.exe'
$clientBytes = if (Test-Path $whereExe) { [IO.File]::ReadAllBytes($whereExe) } else { [Text.Encoding]::ASCII.GetBytes('FAKE-CLIENT-9.0.6') }
$files = @(
    @{ rel = 'client_v9.0.6.exe'; bytes = $clientBytes },
    @{ rel = 'server_v9.0.6.exe'; bytes = $clientBytes },
    @{ rel = 'rt\gun.png';       bytes = [byte[]](1..200) },
    @{ rel = '帮助\使用说明.txt'; bytes = [Text.Encoding]::UTF8.GetBytes('LAN CHAT 增量更新测试：使用说明') }
)
$shaMap = @{}
$manifestFiles = @()
foreach ($f in $files) {
    $dst = Join-Path $Pay $f.rel
    New-Item -ItemType Directory -Path (Split-Path $dst -Parent) -Force | Out-Null
    [IO.File]::WriteAllBytes($dst, $f.bytes)
    $sha = (Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash.ToLower()
    $shaMap[$sha] = $dst
    $targets = if ($f.rel -like 'server_v*') { 'both' } elseif ($f.rel -like 'client_v*') { 'client' } else { 'client' }
    $manifestFiles += [ordered]@{
        path = ($f.rel -replace '\\','/')
        size = $f.bytes.Length
        sha256 = $sha
        targets = $targets
        url = "http://127.0.0.1:__PORT__/files/$sha.dat"
    }
}
# 旧安装目录：rt\gun.png 是旧内容（哈希不匹配，应触发下载），其余文件缺失；
# 放一个旧版 server_v9.0.5.exe 模拟“客户端+服务端同机安装”，client scope 应一并更新 server
[IO.File]::WriteAllBytes((Join-Path $Inst 'rt\gun.png'), [byte[]](9..120))
[IO.File]::WriteAllBytes((Join-Path $Inst 'server_v9.0.5.exe'), [Text.Encoding]::ASCII.GetBytes('OLD-SERVER-9.0.5'))

# 2) 找一个空闲端口并启动最小 HTTP 服务（后台 runspace）
$listener = [System.Net.Sockets.TcpListener]::new([System.Net.IPAddress]::Loopback, 0)
$listener.Start()
$port = ([System.Net.IPEndPoint]$listener.LocalEndpoint).Port
foreach ($mf in $manifestFiles) { $mf.url = $mf.url.Replace('__PORT__', "$port") }
$manifest = [ordered]@{ version='9.0.6'; tag='v9.0.6'; note='e2e'; files=$manifestFiles }
$manifestJson = ($manifest | ConvertTo-Json -Depth 6)
$manifestBytes = [Text.Encoding]::UTF8.GetBytes($manifestJson)

$serverPs = [powershell]::Create()
[void]$serverPs.AddScript({
    param($listener, $shaMap, $manifestBytes)
    while ($listener.Server.IsBound) {
        $client = $null
        try {
            $client = $listener.AcceptTcpClient()
            $stream = $client.GetStream()
            $reader = New-Object IO.StreamReader($stream, [Text.Encoding]::ASCII)
            $requestLine = $reader.ReadLine()
            if (-not $requestLine) { continue }
            $headerLine = $reader.ReadLine()
            while ($null -ne $headerLine -and $headerLine -ne '') { $headerLine = $reader.ReadLine() }
            $path = ($requestLine -split ' ')[1]
            $body = $null; $ctype = 'application/octet-stream'; $code = 200
            if ($path -eq '/manifest/latest.json') {
                $body = $manifestBytes; $ctype = 'application/json; charset=utf-8'
            } elseif ($path -like '/files/*') {
                $sha = [IO.Path]::GetFileNameWithoutExtension($path)
                if ($shaMap.ContainsKey($sha)) { $body = [IO.File]::ReadAllBytes($shaMap[$sha]) }
                else { $code = 404 }
            } else { $code = 404 }
            if ($null -eq $body) { $body = [Text.Encoding]::UTF8.GetBytes('not found') }
            $head = "HTTP/1.1 $code OK`r`nContent-Type: $ctype`r`nContent-Length: $($body.Length)`r`nConnection: close`r`n`r`n"
            $hb = [Text.Encoding]::ASCII.GetBytes($head)
            $stream.Write($hb, 0, $hb.Length)
            $stream.Write($body, 0, $body.Length)
            $stream.Flush()
        } catch { } finally { if ($client) { $client.Close() } }
    }
}).AddArgument($listener).AddArgument($shaMap).AddArgument($manifestBytes)
$serverHandle = $serverPs.BeginInvoke()

try {
    # 3) 跑真实客户端自测
    $report = Join-Path $Work 'report.txt'
    $argString = '--lcu-test "http://127.0.0.1:{0}/manifest/latest.json" "{1}" {2} --out "{3}"' -f $port, $Inst, $Scope, $report
    Write-Host "[e2e] 启动 $Exe $argString"
    $p = Start-Process -FilePath $Exe -ArgumentList $argString -PassThru -WindowStyle Hidden
    if (-not $p.WaitForExit(60000)) { try { $p.Kill() } catch {}; throw '客户端自测超时（60s）' }
    Write-Host "[e2e] 退出码=$($p.ExitCode)"
    if (Test-Path -LiteralPath $report) { Get-Content -LiteralPath $report -Encoding UTF8 | ForEach-Object { Write-Host "    $_" } }

    if ($p.ExitCode -ne 0) { throw "客户端 --lcu-test 退出码 $($p.ExitCode)" }
    $reportText = if (Test-Path $report) { Get-Content -LiteralPath $report -Raw -Encoding UTF8 } else { '' }
    if ($reportText -notmatch 'STAGE OK') { throw '报告缺少 STAGE OK' }

    # 4) 校验暂存文件（server scope 只应下载 targets=both 的 server exe）
    $expected = if ($Scope -eq 'client') { $files } else { @($files | Where-Object { $_.rel -eq 'server_v9.0.6.exe' }) }
    foreach ($f in $expected) {
        $staged = Join-Path (Join-Path $Inst 'updates\stage') $f.rel
        if (-not (Test-Path -LiteralPath $staged)) { throw "缺少暂存文件：$($f.rel)" }
        $h1 = (Get-FileHash -LiteralPath $staged -Algorithm SHA256).Hash.ToLower()
        $h2 = (Get-FileHash -LiteralPath (Join-Path $Pay $f.rel) -Algorithm SHA256).Hash.ToLower()
        if ($h1 -ne $h2) { throw "暂存哈希不一致：$($f.rel)" }
        Write-Host "    [OK] staged $($f.rel)"
    }
    if ($Scope -eq 'server') {
        foreach ($f in ($files | Where-Object { $_.rel -ne 'server_v9.0.6.exe' })) {
            $staged = Join-Path (Join-Path $Inst 'updates\stage') $f.rel
            if (Test-Path -LiteralPath $staged) { throw "server scope 不应暂存客户端文件：$($f.rel)" }
        }
        Write-Host '    [OK] server scope 已过滤 client 专属文件'
    }
    # 暂存模式不得覆盖安装目录现有文件（旧 gun.png 为 9..120 共 112 字节；仅 client scope 涉及）
    if ($Scope -eq 'client' -and (Get-Item (Join-Path $Inst 'rt\gun.png')).Length -ne 112) { throw '旧文件被提前覆盖（应为暂存模式）' }

    # 4.5) 仅客户端安装（目录无 server_v*.exe）：client scope 不得下载/暂存 server
    if ($Scope -eq 'client') {
        $InstOnly = Join-Path $Work 'install_only'
        New-Item -ItemType Directory -Path (Join-Path $InstOnly 'rt') -Force | Out-Null
        [IO.File]::WriteAllBytes((Join-Path $InstOnly 'rt\gun.png'), [byte[]](9..120))
        $reportOnly = Join-Path $Work 'report_only.txt'
        $argOnly = '--lcu-test "http://127.0.0.1:{0}/manifest/latest.json" "{1}" client --out "{2}"' -f $port, $InstOnly, $reportOnly
        $pOnly = Start-Process -FilePath $Exe -ArgumentList $argOnly -PassThru -WindowStyle Hidden
        if (-not $pOnly.WaitForExit(60000)) { try { $pOnly.Kill() } catch {}; throw '仅客户端自测超时' }
        if ($pOnly.ExitCode -ne 0) { if (Test-Path $reportOnly) { Get-Content $reportOnly -Raw -Encoding UTF8 | Write-Host }; throw '仅客户端自测退出码非 0' }
        $stageOnly = Join-Path $InstOnly 'updates\stage'
        if (Test-Path (Join-Path $stageOnly 'server_v9.0.6.exe')) { throw '仅客户端安装不应暂存 server_v9.0.6.exe' }
        if (-not (Test-Path (Join-Path $stageOnly 'client_v9.0.6.exe'))) { throw '仅客户端安装仍应暂存 client_v9.0.6.exe' }
        Write-Host '    [OK] 仅客户端安装：跳过 server，照常更新 client'
    }

    # 5) --apply：验证 PowerShell 助手“等退出 -> 覆盖 -> 重启”链路
    if (-not $SkipApply) {
        $Inst2 = Join-Path $Work 'install_apply'
        New-Item -ItemType Directory -Path $Inst2 -Force | Out-Null
        $report2 = Join-Path $Work 'report_apply.txt'
        $manifestUrl = "http://127.0.0.1:$port/manifest/latest.json"
        $arg2 = '--lcu-test "{0}" "{1}" {2} --apply --out "{3}"' -f $manifestUrl, $Inst2, $Scope, $report2
        Write-Host "[e2e] apply 阶段（$Scope）：$arg2"
        $p2 = Start-Process -FilePath $Exe -ArgumentList $arg2 -PassThru -WindowStyle Hidden
        if (-not $p2.WaitForExit(60000)) { try { $p2.Kill() } catch {}; throw 'apply 自测超时' }
        if ($p2.ExitCode -ne 0) {
            if (Test-Path $report2) { Get-Content $report2 -Raw -Encoding UTF8 | Write-Host }
            throw "apply 自测退出码 $($p2.ExitCode)"
        }
        $markers = if ($Scope -eq 'client') {
            @('client_v9.0.6.exe', (Join-Path 'rt' 'gun.png'), (Join-Path '帮助' '使用说明.txt'))
        } else { @('server_v9.0.6.exe') }
        $deadline = (Get-Date).AddSeconds(25)
        $okCopy = $false
        while ((Get-Date) -lt $deadline) {
            $allThere = $true
            foreach ($m in $markers) { if (-not (Test-Path (Join-Path $Inst2 $m))) { $allThere = $false; break } }
            if ($allThere) { $okCopy = $true; break }
            Start-Sleep -Milliseconds 500
        }
        if (-not $okCopy) { throw '助手未在限时内把暂存文件覆盖到安装目录' }
        $logPath = Join-Path $Inst2 'updates\update.log'
        $logText = ''
        $logDeadline = (Get-Date).AddSeconds(25)
        while ((Get-Date) -lt $logDeadline) {
            $logText = if (Test-Path $logPath) { Get-Content $logPath -Raw -Encoding UTF8 } else { '' }
            if ($logText -match 'restart') { break }
            Start-Sleep -Milliseconds 300
        }
        Write-Host "[e2e] 助手日志：`n$logText"
        if ($logText -notmatch 'copied' -or $logText -notmatch 'restart') { throw '助手日志缺少 copied/restart 记录' }
        Write-Host '    [OK] 助手覆盖与重启链路正常'
    }

    Write-Host '[e2e] 全部通过：清单拉取 / 哈希校验 / 按需下载 / 中文路径 / 暂存隔离 / 助手安装重启 正常' -ForegroundColor Green
}
finally {
    try { $listener.Stop() } catch {}
    try { $serverPs.Stop(); $serverPs.Dispose() } catch {}
    if ($env:LCU_KEEP_E2E -ne '1') {
        Remove-Item -LiteralPath $Work -Recurse -Force -ErrorAction SilentlyContinue
    } else {
        Write-Host "[e2e] 保留工作目录：$Work"
    }
}
