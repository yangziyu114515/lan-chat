param(
    [string]$Url = '',
    [string]$OutFile = '',
    [string]$DownloadDir = '',
    [int64]$MinSize = 5000000,
    [string]$ExpectedSha256 = '',
    [int64]$ExpectedSize = 0,
    [switch]$Latest,
    [string]$Owner = 'yangziyu114515',
    [string]$Repo = 'lan-chat',
    [string]$InfoFile = '',
    [string]$PathFile = ''
)

# LanChat online installer downloader.
# Compatible with Windows 7 PowerShell 2.0 / .NET Framework 2.0 and newer.
# Exit codes: 0 = downloaded and verified; 1 = download/detection/size failure; 3 = hash mismatch.
$ErrorActionPreference = 'Stop'
try { $ProgressPreference = 'SilentlyContinue' } catch {}

if ($PathFile -and (Test-Path -LiteralPath $PathFile)) {
    Remove-Item -LiteralPath $PathFile -Force -ErrorAction SilentlyContinue
}

# Best-effort TLS 1.2. The numeric value 3072 works even when the enum is old.
try {
    [Net.ServicePointManager]::SecurityProtocol =
        ([Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]3072)
} catch {}

function Get-DownloadsDirectory {
    $knownFolderId = '{374DE290-123F-4565-9164-39C4925E467B}'
    try {
        $shellFolders = Get-ItemProperty -Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders' -ErrorAction Stop
        $configured = $shellFolders.$knownFolderId
        if ($configured) {
            $expanded = [Environment]::ExpandEnvironmentVariables($configured)
            if ($expanded) { return $expanded }
        }
    } catch {}

    $candidates = New-Object System.Collections.ArrayList
    if ($env:USERPROFILE) { [void]$candidates.Add((Join-Path $env:USERPROFILE 'Downloads')) }
    if ($env:OneDrive) { [void]$candidates.Add((Join-Path $env:OneDrive 'Downloads')) }
    if ($env:OneDriveConsumer) { [void]$candidates.Add((Join-Path $env:OneDriveConsumer 'Downloads')) }
    foreach ($candidate in $candidates) {
        if ($candidate -and (Test-Path -LiteralPath $candidate)) { return $candidate }
    }
    if ($env:USERPROFILE) { return (Join-Path $env:USERPROFILE 'Downloads') }
    return (Join-Path $env:TEMP 'Downloads')
}

function Get-FileNameFromUrl {
    param([string]$RequestUrl)
    try {
        $uri = New-Object Uri($RequestUrl)
        $name = [IO.Path]::GetFileName($uri.LocalPath)
        if ($name) { return [Uri]::UnescapeDataString($name) }
    } catch {}
    return 'LanChat_latest_setup.exe'
}

function Ensure-OutputDirectory {
    $dir = Split-Path -Parent $OutFile
    if ($dir -and -not (Test-Path -LiteralPath $dir)) {
        New-Item -ItemType Directory -Path $dir -Force | Out-Null
    }
}

if (-not $DownloadDir) { $DownloadDir = Get-DownloadsDirectory }
if ($DownloadDir) { $DownloadDir = [Environment]::ExpandEnvironmentVariables($DownloadDir) }

function Test-Download {
    param([string]$Path, [int64]$Minimum)
    if (-not (Test-Path -LiteralPath $Path)) { return $false }
    $item = Get-Item -LiteralPath $Path
    return ($item.Length -ge $Minimum)
}

function Get-Sha256Hex {
    param([string]$Path)
    $sha = $null
    $stream = $null
    try {
        $sha = [Security.Cryptography.SHA256]::Create()
        $stream = [IO.File]::OpenRead($Path)
        $hashBytes = $sha.ComputeHash($stream)
        return ([BitConverter]::ToString($hashBytes).Replace('-', '').ToLowerInvariant())
    } finally {
        if ($stream) { $stream.Close() }
        if ($sha) { $sha.Dispose() }
    }
}

function Get-HttpText {
    param([string]$RequestUrl, [int]$TimeoutMs = 20000)
    $request = $null
    $response = $null
    $reader = $null
    try {
        $request = [Net.HttpWebRequest]::Create($RequestUrl)
        $request.Method = 'GET'
        $request.UserAgent = 'LanChat-OnlineInstaller'
        $request.Timeout = $TimeoutMs
        $request.ReadWriteTimeout = $TimeoutMs
        $request.AllowAutoRedirect = $true
        $response = $request.GetResponse()
        $reader = New-Object IO.StreamReader($response.GetResponseStream(), [Text.Encoding]::UTF8)
        return $reader.ReadToEnd()
    } finally {
        if ($reader) { $reader.Close() }
        if ($response) { $response.Close() }
    }
}

function Get-LatestReleaseInfos {
    $sources = @(
        [pscustomobject]@{ Name = 'gitee'; Api = "https://gitee.com/api/v5/repos/$Owner/$Repo/releases/latest" },
        [pscustomobject]@{ Name = 'github'; Api = "https://api.github.com/repos/$Owner/$Repo/releases/latest" }
    )
    $results = New-Object System.Collections.ArrayList

    foreach ($source in $sources) {
        try {
            $json = Get-HttpText $source.Api 20000
            $tag = ''
            $tagMatch = [regex]::Match($json, '"tag_name"\s*:\s*"([^"]+)"')
            if ($tagMatch.Success) { $tag = $tagMatch.Groups[1].Value }

            $urlMatches = [regex]::Matches($json, '"browser_download_url"\s*:\s*"([^"]+)"')
            $urls = @($urlMatches | ForEach-Object { $_.Groups[1].Value })
            $setupUrl = $urls |
                Where-Object { $_ -match 'LanChat_v[^"/]+_setup\.exe$' -and $_ -notmatch 'online_setup' } |
                Select-Object -First 1
            $manifestUrl = $urls | Where-Object { $_ -match '/latest\.json$' } | Select-Object -First 1

            if (-not $setupUrl) { continue }

            $setupHash = ''
            $setupSize = [int64]0
            if ($manifestUrl) {
                try {
                    $manifest = Get-HttpText $manifestUrl 20000
                    $setupMatch = [regex]::Match($manifest, '"setup"\s*:\s*\{(?<body>.*?)\}', [Text.RegularExpressions.RegexOptions]::Singleline)
                    if ($setupMatch.Success) {
                        $body = $setupMatch.Groups['body'].Value
                        $hashMatch = [regex]::Match($body, '"sha256"\s*:\s*"([a-fA-F0-9]{64})"')
                        if ($hashMatch.Success) { $setupHash = $hashMatch.Groups[1].Value.ToLowerInvariant() }
                        $sizeMatch = [regex]::Match($body, '"size"\s*:\s*(\d+)')
                        if ($sizeMatch.Success) { $setupSize = [int64]$sizeMatch.Groups[1].Value }
                    }
                } catch {}
            }

            [void]$results.Add([pscustomobject]@{
                Source = $source.Name
                Tag = $tag
                SetupUrl = $setupUrl
                ManifestUrl = $manifestUrl
                ExpectedSha256 = $setupHash
                ExpectedSize = $setupSize
            })
        } catch {}
    }

    if ($results.Count -eq 0) {
        throw '无法从 Gitee / GitHub 获取最新 Release 信息，请检查网络后改用离线安装包。'
    }
    return $results.ToArray()
}

function Write-InfoFile {
    param([string]$Path, $Info)
    if (-not $Path) { return }
    try {
        $lines = @(
            "source=$($Info.Source)",
            "tag=$($Info.Tag)",
            "url=$($Info.SetupUrl)",
            "sha256=$($Info.ExpectedSha256)",
            "size=$($Info.ExpectedSize)",
            "path=$OutFile"
        )
        $encoding = New-Object System.Text.UTF8Encoding($false)
        [IO.File]::WriteAllLines($Path, $lines, $encoding)
    } catch {}
}

function Download-WithCurl {
    $curl = Get-Command curl.exe -ErrorAction SilentlyContinue
    if (-not $curl) { return $false }

    try {
        # Abort if speed stays below 2 KB/s for 30 seconds; retry transient errors.
        & $curl.Source -sS -L --fail `
            --connect-timeout 15 --speed-time 30 --speed-limit 2048 --max-time 900 `
            --retry 2 --retry-delay 1 -A 'LanChat-OnlineInstaller' `
            -o $OutFile $script:AttemptUrl
        if ($LASTEXITCODE -eq 0 -and (Test-Download $OutFile $MinSize)) {
            return $true
        }
    } catch {}

    if (Test-Path -LiteralPath $OutFile) {
        Remove-Item -LiteralPath $OutFile -Force -ErrorAction SilentlyContinue
    }
    return $false
}

function Download-WithHttp {
    $request = $null
    $response = $null
    $stream = $null
    $fileStream = $null

    try {
        $request = [Net.HttpWebRequest]::Create($script:AttemptUrl)
        $request.Method = 'GET'
        $request.UserAgent = 'LanChat-OnlineInstaller'
        $request.Timeout = 20000
        $request.ReadWriteTimeout = 60000
        $request.AllowAutoRedirect = $true

        $response = $request.GetResponse()
        $stream = $response.GetResponseStream()
        $fileStream = [IO.File]::Create($OutFile)
        $buffer = New-Object byte[] 65536

        while (($read = $stream.Read($buffer, 0, $buffer.Length)) -gt 0) {
            $fileStream.Write($buffer, 0, $read)
        }
        $fileStream.Flush()
        $fileStream.Close()
        $fileStream = $null
        $stream.Close()
        $stream = $null
        $response.Close()
        $response = $null

        if (Test-Download $OutFile $MinSize) { return $true }
    } catch {
        try { [Console]::Error.WriteLine($_.Exception.Message) } catch {}
    } finally {
        if ($fileStream) { $fileStream.Close() }
        if ($stream) { $stream.Close() }
        if ($response) { $response.Close() }
    }

    if (Test-Path -LiteralPath $OutFile) {
        Remove-Item -LiteralPath $OutFile -Force -ErrorAction SilentlyContinue
    }
    return $false
}

function Test-DownloadedFile {
    param([int64]$AttemptSize, [string]$AttemptHash)

    if ($AttemptSize -gt 0) {
        $actualSize = (Get-Item -LiteralPath $OutFile).Length
        if ($actualSize -ne $AttemptSize) {
            try { [Console]::Error.WriteLine("Size mismatch: actual=$actualSize expected=$AttemptSize") } catch {}
            return $false
        }
    }

    if ($AttemptHash -and $AttemptHash.Trim().Length -gt 0) {
        try {
            $actual = Get-Sha256Hex $OutFile
            if ($actual -ne $AttemptHash.Trim().ToLowerInvariant()) {
                try { [Console]::Error.WriteLine("SHA256 mismatch: actual=$actual expected=$AttemptHash") } catch {}
                return $false
            }
        } catch {
            try { [Console]::Error.WriteLine($_.Exception.Message) } catch {}
            return $false
        }
    }

    return $true
}

function Invoke-DownloadAttempt {
    param([string]$AttemptUrl, [int64]$AttemptSize, [string]$AttemptHash)

    $script:AttemptUrl = $AttemptUrl
    Ensure-OutputDirectory
    if (Test-Path -LiteralPath $OutFile) {
        Remove-Item -LiteralPath $OutFile -Force -ErrorAction SilentlyContinue
    }

    $downloaded = $false
    if (Download-WithCurl) {
        $downloaded = $true
    } elseif (Download-WithHttp) {
        $downloaded = $true
    }
    if (-not $downloaded) { return $false }

    if (-not (Test-DownloadedFile $AttemptSize $AttemptHash)) {
        Remove-Item -LiteralPath $OutFile -Force -ErrorAction SilentlyContinue
        return $false
    }
    return $true
}

$outFileExplicit = -not [string]::IsNullOrWhiteSpace($OutFile)
$attempts = @()
if ($Latest) {
    $releaseInfos = @(Get-LatestReleaseInfos)
    foreach ($info in $releaseInfos) {
        if (-not $outFileExplicit) {
            $OutFile = Join-Path $DownloadDir (Get-FileNameFromUrl $info.SetupUrl)
        }
        $attemptHash = $ExpectedSha256
        if (-not $attemptHash) { $attemptHash = $info.ExpectedSha256 }
        $attemptSize = $ExpectedSize
        if ($attemptSize -le 0) { $attemptSize = $info.ExpectedSize }
        Write-InfoFile $InfoFile $info
        $attempts += [pscustomobject]@{
            Url = $info.SetupUrl
            Size = $attemptSize
            Hash = $attemptHash
            Info = $info
        }
    }
} else {
    if (-not $Url) {
        try { [Console]::Error.WriteLine('缺少下载地址，且未指定 -Latest。') } catch {}
        exit 1
    }
    if (-not $outFileExplicit) {
        if (-not $DownloadDir) { $DownloadDir = Get-DownloadsDirectory }
        $OutFile = Join-Path $DownloadDir (Get-FileNameFromUrl $Url)
    }
    $attempts += [pscustomobject]@{ Url = $Url; Size = $ExpectedSize; Hash = $ExpectedSha256; Info = $null }
}

$success = $false
foreach ($attempt in $attempts) {
    if (Invoke-DownloadAttempt $attempt.Url $attempt.Size $attempt.Hash) {
        $success = $true
        break
    }
}

if (-not $success) { exit 1 }

if ($PathFile) {
    try {
        $pathEncoding = New-Object System.Text.UTF8Encoding($false)
        [IO.File]::WriteAllText($PathFile, $OutFile, $pathEncoding)
    } catch {}
}
exit 0
