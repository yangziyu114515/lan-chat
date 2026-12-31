# 将一张方形 PNG 生成含多尺寸条目的 Windows ICO（PNG-in-ICO，Vista+ / windres 2.47 支持）
# 用法: .\make_ico.ps1 -InputPng ..\resources\_src_client.png -OutIco ..\resources\lanchat.ico
# 默认先从四个角做洪水填充，把圆角外与角部相连的白色画布抠成透明，避免图标四角发白；
# 如源图本身已是透明底，可加 -NoRemoveWhiteCorners。
param(
    [Parameter(Mandatory = $true)][string]$InputPng,
    [Parameter(Mandatory = $true)][string]$OutIco,
    [int[]]$Sizes = @(16, 24, 32, 48, 64, 128, 256),
    # 可选：圆角 Alpha 蒙版比例；默认 0=不使用几何蒙版（已由洪水填充精确抠角）。
    # 仅当源图四角不是白色而是其他底色时才需要 >0，且比例必须 >= 源图真实圆角半径。
    [double]$CornerRatio = 0,
    [int]$WhiteThreshold = 235,
    [switch]$NoRemoveWhiteCorners
)
Add-Type -AssemblyName System.Drawing

$src0 = [System.Drawing.Image]::FromFile((Resolve-Path -LiteralPath $InputPng).Path)
if ($src0.Width -ne $src0.Height) { throw "源图必须为正方形，当前 $($src0.Width)x$($src0.Height)" }
$w = $src0.Width; $h = $src0.Height

# 统一转 32bpp ARGB，便于按像素改 Alpha
$src = New-Object System.Drawing.Bitmap($w, $h, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g0 = [System.Drawing.Graphics]::FromImage($src)
$g0.DrawImage($src0, 0, 0, $w, $h)
$g0.Dispose(); $src0.Dispose()

if (-not $NoRemoveWhiteCorners) {
    # 从四个角洪水填充：只清除与角部连通的近白色像素（圆角外的画布底），
    # 图标内部的白色主体被彩色边缘隔开，不会被误删。
    $rect = New-Object System.Drawing.Rectangle(0, 0, $w, $h)
    $data = $src.LockBits($rect, [System.Drawing.Imaging.ImageLockMode]::ReadWrite,
                          [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $stride = $data.Stride
    $bytes = New-Object byte[] ($stride * $h)
    [System.Runtime.InteropServices.Marshal]::Copy($data.Scan0, $bytes, 0, $bytes.Length)

    $stack = New-Object System.Collections.Generic.Stack[int]
    # 直接用字节索引（B,G,R,A）做种子与扩散，避免像素 id 反算坐标时的取整误差
    $xmax = $w - 1
    $ymax = $h - 1
    $seedTL = 0
    $seedTR = $xmax * 4
    $seedBL = $ymax * $stride
    $seedBR = $seedBL + $xmax * 4
    foreach ($s in @($seedTL, $seedTR, $seedBL, $seedBR)) { $stack.Push([int]$s) }
    $removed = 0
    while ($stack.Count -gt 0) {
        $idx = $stack.Pop()
        if ($bytes[$idx + 3] -eq 0) { continue }
        # 内存顺序 B,G,R,A
        if (-not ($bytes[$idx + 2] -ge $WhiteThreshold -and
                  $bytes[$idx + 1] -ge $WhiteThreshold -and
                  $bytes[$idx]     -ge $WhiteThreshold)) { continue }
        $bytes[$idx + 3] = 0
        # 透明像素的 RGB 也清零，避免缩放时白色 RGB 向边缘渗色
        $bytes[$idx] = 0; $bytes[$idx + 1] = 0; $bytes[$idx + 2] = 0
        $removed++
        $col = ($idx % $stride) / 4
        if ($col -gt 0)       { $stack.Push($idx - 4) }
        if ($col -lt $w - 1)  { $stack.Push($idx + 4) }
        if ($idx -ge $stride) { $stack.Push($idx - $stride) }
        if ($idx -lt ($bytes.Length - $stride)) { $stack.Push($idx + $stride) }
    }

    [System.Runtime.InteropServices.Marshal]::Copy($bytes, 0, $data.Scan0, $bytes.Length)
    $src.UnlockBits($data)
    Write-Host ("  抠除角部白底像素 {0:N0} 个" -f $removed)
}

$pngs = New-Object System.Collections.Generic.List[byte[]]
foreach ($s in $Sizes) {
    $bmp = New-Object System.Drawing.Bitmap($s, $s)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
    $g.Clear([System.Drawing.Color]::Transparent)
    if ($CornerRatio -gt 0) {
        # 可选：圆角 Alpha 蒙版，只在圆角矩形内绘制源图
        $r = [int][Math]::Round($s * $CornerRatio)
        if ($r -lt 1) { $r = 1 }
        $d = $r * 2
        $path = New-Object System.Drawing.Drawing2D.GraphicsPath
        $path.AddArc(0, 0, $d, $d, 180, 90)
        $path.AddArc($s - $d, 0, $d, $d, 270, 90)
        $path.AddArc($s - $d, $s - $d, $d, $d, 0, 90)
        $path.AddArc(0, $s - $d, $d, $d, 90, 90)
        $path.CloseFigure()
        $brush = New-Object System.Drawing.TextureBrush($src)
        $brush.WrapMode = [System.Drawing.Drawing2D.WrapMode]::Clamp
        $brush.Transform = New-Object System.Drawing.Drawing2D.Matrix(($s / $src.Width), 0, 0, ($s / $src.Height), 0, 0)
        $g.FillPath($brush, $path)
        $brush.Dispose(); $path.Dispose()
    } else {
        $g.DrawImage($src, 0, 0, $s, $s)
    }
    $g.Dispose()
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $pngs.Add($ms.ToArray())
    $bmp.Dispose(); $ms.Dispose()
}
$src.Dispose()
$out = [System.IO.File]::Create((New-Object System.IO.FileInfo($OutIco)).FullName)
$bw = New-Object System.IO.BinaryWriter($out)
$bw.Write([uint16]0); $bw.Write([uint16]1); $bw.Write([uint16]$Sizes.Count)
$offset = 6 + 16 * $Sizes.Count
for ($i = 0; $i -lt $Sizes.Count; $i++) {
    $s = $Sizes[$i]; $data = $pngs[$i]
    $bw.Write([byte]($(if ($s -ge 256) { 0 } else { $s })))
    $bw.Write([byte]($(if ($s -ge 256) { 0 } else { $s })))
    $bw.Write([byte]0); $bw.Write([byte]0)
    $bw.Write([uint16]1); $bw.Write([uint16]32)
    $bw.Write([uint32]$data.Length); $bw.Write([uint32]$offset)
    $offset += $data.Length
}
foreach ($data in $pngs) { $bw.Write($data) }
$bw.Close(); $out.Close()
Write-Host ("已生成 {0}（{1} 个尺寸，{2} 字节）" -f $OutIco, $Sizes.Count, (Get-Item -LiteralPath $OutIco).Length)
