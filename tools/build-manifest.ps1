<#
LanChat 增量更新清单生成工具（v9.0.6）
用法：
  .\tools\stage-payload.ps1 -Version 9.0.6
  .\tools\build-manifest.ps1 -Version 9.0.6
  .\tools\build-manifest.ps1 -Version 9.0.6 -Upload -Token $env:LCU_RELEASE_TOKEN
输出：
  dist\manifest\latest.json            （客户端/服务端启动时拉取的清单）
  dist\manifest\manifest_v9.0.6.json   （本版本留档）
清单字段：version/tag/files[]{path,size,sha256,targets,url}
  * path 为相对安装目录的 '/' 路径；targets=client|server|both；
  * 未变化且上一版清单里有 url 的文件直接复用旧资产地址，不重复上传；
  * 变化/新增文件 url 为空，-Upload 时按内容寻址名 f_<sha256>.dat 上传到 Release 并回填。
注意：令牌只通过 -Token 或环境变量 LCU_RELEASE_TOKEN 传入，绝不写盘；发布动作需用户明确指令。
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Version,
    [string]$PayloadDir = (Join-Path $PSScriptRoot '..\dist\payload'),
    [string]$OutDir     = (Join-Path $PSScriptRoot '..\dist\manifest'),
    [string]$PreviousManifest,
    [string]$Tag,
    [string]$Owner = 'yangziyu114515',
    [string]$Repo  = 'lan-chat',
    [string]$NoteFile,
    [string]$SetupFile,
    [switch]$Upload,
    [string]$Token = $env:LCU_RELEASE_TOKEN,
    [string]$ReleaseId
)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$Root = Split-Path -Parent (Split-Path -Parent $PSCommandPath)
$PayloadDir = [IO.Path]::GetFullPath($PayloadDir)
$OutDir = [IO.Path]::GetFullPath($OutDir)
if (-not (Test-Path -LiteralPath $PayloadDir)) { throw "载荷目录不存在：$PayloadDir（先运行 stage-payload.ps1）" }
if (-not $Tag) { $Tag = "v$Version" }
if (-not $PreviousManifest) { $PreviousManifest = Join-Path $OutDir 'latest.json' }
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

# 上一版清单：path -> @{ sha; url }
$prev = @{}
if (Test-Path -LiteralPath $PreviousManifest) {
    try {
        $old = Get-Content -LiteralPath $PreviousManifest -Raw -Encoding UTF8 | ConvertFrom-Json
        foreach ($f in $old.files) { $prev[$f.path] = @{ sha = $f.sha256; url = $f.url } }
        Write-Host "[manifest] 已载入上一版清单：$PreviousManifest（$($prev.Count) 个文件）"
    } catch { Write-Warning "上一版清单解析失败，将按全新清单生成：$($_.Exception.Message)" }
}

function Get-Targets([string]$rel) {
    if ($rel -match '^client_v.*\.exe$') { return 'client' }
    if ($rel -match '^server_v.*\.exe$') { return 'both' }   # 客户端整包更新同机 server；server 自更新也包含
    return 'client'
}

$files = Get-ChildItem -LiteralPath $PayloadDir -Recurse -File -Force | Sort-Object FullName
$manifestFiles = New-Object System.Collections.Generic.List[object]
$missingUrl = New-Object System.Collections.Generic.List[object]
$reused = 0
foreach ($fi in $files) {
    $rel = $fi.FullName.Substring($PayloadDir.TrimEnd('\').Length + 1).Replace('\','/')
    $sha = (Get-FileHash -LiteralPath $fi.FullName -Algorithm SHA256).Hash.ToLower()
    $url = ''
    if ($prev.ContainsKey($rel) -and $prev[$rel].sha -eq $sha -and $prev[$rel].url) {
        $url = $prev[$rel].url; $reused++
    } else {
        $missingUrl.Add([pscustomobject]@{ path=$rel; file=$fi.FullName; sha=$sha }) | Out-Null
    }
    $manifestFiles.Add([ordered]@{
        path = $rel; size = $fi.Length; sha256 = $sha; targets = (Get-Targets $rel); url = $url
    }) | Out-Null
}

$note = ''
if ($NoteFile -and (Test-Path -LiteralPath $NoteFile)) { $note = (Get-Content -LiteralPath $NoteFile -Raw -Encoding UTF8) }
$manifest = [ordered]@{
    version = $Version
    tag = $Tag
    generated_at = (Get-Date).ToString('yyyy-MM-ddTHH:mm:sszzz')
    note = $note
    files = $manifestFiles
}

if ($SetupFile) {
    $SetupFile = [IO.Path]::GetFullPath($SetupFile)
    if (-not (Test-Path -LiteralPath $SetupFile)) { throw "setup 安装包不存在：$SetupFile" }
    $setupItem = Get-Item -LiteralPath $SetupFile
    $setupSha = (Get-FileHash -LiteralPath $SetupFile -Algorithm SHA256).Hash.ToLowerInvariant()
    $manifest['setup'] = [ordered]@{
        name = $setupItem.Name
        size = $setupItem.Length
        sha256 = $setupSha
    }
    Write-Host "[manifest] setup 校验信息：$($setupItem.Name)  $($setupItem.Length) B  $($setupSha.Substring(0,12))..."
}

$json = $manifest | ConvertTo-Json -Depth 6
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
[IO.File]::WriteAllText((Join-Path $OutDir 'latest.json'), $json, $utf8NoBom)
[IO.File]::WriteAllText((Join-Path $OutDir "manifest_v$Version.json"), $json, $utf8NoBom)

Write-Host "[manifest] 版本=$Version  文件=$($manifestFiles.Count)  复用旧URL=$reused  待上传=$($missingUrl.Count)"
foreach ($m in $missingUrl) { Write-Host "    待上传: $($m.path)  ($($m.sha.Substring(0,12)))" }

# ---------------- 可选：上传变化资产 + latest.json 到 Release ----------------
if (-not $Upload) {
    Write-Host '[manifest] 未指定 -Upload，仅生成本地清单。发布时加 -Upload -Token <令牌> 回填 URL。'
    return
}
if (-not $Token) { throw '上传需要 -Token 或环境变量 LCU_RELEASE_TOKEN（令牌不会写盘）' }

function Ensure-GitHubRelease {
    $h = @{ Authorization = "Bearer $Token"; Accept = 'application/vnd.github+json'; 'X-GitHub-Api-Version' = '2022-11-28' }
    try { return Invoke-RestMethod -Method Get -Headers $h -Uri "https://api.github.com/repos/$Owner/$Repo/releases/tags/$Tag" }
    catch {
        $body = @{ tag_name=$Tag; name="LAN CHAT $Version"; body=$note; draft=$false; prerelease=$false } | ConvertTo-Json -Depth 4
        return Invoke-RestMethod -Method Post -Headers $h -ContentType 'application/json; charset=utf-8' `
            -Uri "https://api.github.com/repos/$Owner/$Repo/releases" -Body ([Text.Encoding]::UTF8.GetBytes($body))
    }
}
function Upload-GitHubAsset($relId, [string]$localFile, [string]$assetName) {
    $h = @{ Authorization = "Bearer $Token"; Accept = 'application/vnd.github+json'; 'X-GitHub-Api-Version' = '2022-11-28' }
    $old = Invoke-RestMethod -Method Get -Headers $h -Uri "https://api.github.com/repos/$Owner/$Repo/releases/$relId/assets?per_page=100"
    foreach ($a in $old) { if ($a.name -eq $assetName) { Invoke-RestMethod -Method Delete -Headers $h -Uri "https://api.github.com/repos/$Owner/$Repo/releases/assets/$($a.id)" | Out-Null } }
    $bytes = [IO.File]::ReadAllBytes($localFile)
    $up = Invoke-RestMethod -Method Post -Headers $h -ContentType 'application/octet-stream' `
        -Uri "https://uploads.github.com/repos/$Owner/$Repo/releases/$relId/assets?name=$([Uri]::EscapeDataString($assetName))" -Body $bytes
    return $up.browser_download_url
}
function Ensure-GiteeRelease {
    $list = Invoke-RestMethod -Method Get -Uri "https://gitee.com/api/v5/repos/$Owner/$Repo/releases?access_token=$Token&per_page=100"
    $hit = @($list | Where-Object { $_.tag_name -eq $Tag }) | Select-Object -First 1
    if ($hit) { return $hit }
    $body = @{ access_token=$Token; tag_name=$Tag; name="LAN CHAT $Version"; body=$note } | ConvertTo-Json -Depth 4
    return Invoke-RestMethod -Method Post -ContentType 'application/json; charset=utf-8' `
        -Uri "https://gitee.com/api/v5/repos/$Owner/$Repo/releases" -Body ([Text.Encoding]::UTF8.GetBytes($body))
}
function Upload-GiteeAsset($relId, [string]$localFile, [string]$assetName) {
    # Gitee 附件接口要求 multipart/form-data，用 curl.exe 最稳（经验：JSON 体用于建 Release，附件走 multipart）
    $tmp = Join-Path $env:TEMP ("lcu_up_" + [Guid]::NewGuid().ToString('N') + '.bin')
    Copy-Item -LiteralPath $localFile -Destination $tmp -Force
    try {
        $raw = & curl.exe -sS -X POST "https://gitee.com/api/v5/repos/$Owner/$Repo/releases/$relId/attach_files?access_token=$Token" `
            -F "file=@$tmp;filename=$assetName"
        $obj = $raw | ConvertFrom-Json
        return ($obj.browser_download_url, $obj.url, $obj.download_url | Where-Object { $_ } | Select-Object -First 1)
    } finally { Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue }
}

$gh = Ensure-GitHubRelease
$ge = Ensure-GiteeRelease
Write-Host "[upload] GitHub release id=$($gh.id)  Gitee id=$($ge.id)"

# 上传变化文件，回填两个平台的 URL（清单以 GitHub 资产地址为主；Gitee 作为备用源时由发布流程同步）
foreach ($m in $missingUrl) {
    $asset = "f_$($m.sha).dat"
    $ghUrl = Upload-GitHubAsset $gh.id $m.file $asset
    $geUrl = Upload-GiteeAsset $ge.id $m.file $asset
    $entry = $manifestFiles | Where-Object { $_.path -eq $m.path } | Select-Object -First 1
    if ($entry) { $entry.url = $ghUrl }
    Write-Host "[upload] $($m.path) -> $ghUrl"
}
# 上传 latest.json（先删同名旧资产）
$latestPath = Join-Path $OutDir 'latest.json'
$json = $manifest | ConvertTo-Json -Depth 6
[IO.File]::WriteAllText($latestPath, $json, $utf8NoBom)
[IO.File]::WriteAllText((Join-Path $OutDir "manifest_v$Version.json"), $json, $utf8NoBom)
[void](Upload-GitHubAsset $gh.id $latestPath 'latest.json')
[void](Upload-GiteeAsset $ge.id $latestPath 'latest.json')
Write-Host '[upload] latest.json 已上传到 GitHub / Gitee Release'
