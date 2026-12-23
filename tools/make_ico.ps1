# 将一张方形 PNG 生成含多尺寸条目的 Windows ICO（PNG-in-ICO，Vista+ / windres 2.47 支持）
# 用法: .\make_ico.ps1 -InputPng ..\resources\_src_client.png -OutIco ..\resources\lanchat.ico
param(
    [Parameter(Mandatory = $true)][string]$InputPng,
    [Parameter(Mandatory = $true)][string]$OutIco,
    [int[]]$Sizes = @(16, 24, 32, 48, 64, 128, 256),
    # 圆角半径占边长比例；>0 时用圆角 Alpha 蒙版把源图圆角外的白角抠成透明（保留原设计、不裁主体）；0=整图铺满
    [double]$CornerRatio = 0.105
)
Add-Type -AssemblyName System.Drawing
$src = [System.Drawing.Image]::FromFile((Resolve-Path -LiteralPath $InputPng).Path)
if ($src.Width -ne $src.Height) { throw "源图必须为正方形，当前 $($src.Width)x$($src.Height)" }
$pngs = New-Object System.Collections.Generic.List[byte[]]
foreach ($s in $Sizes) {
    $bmp = New-Object System.Drawing.Bitmap($s, $s)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.Clear([System.Drawing.Color]::Transparent)
    if ($CornerRatio -gt 0) {
        # 圆角 Alpha 蒙版：只在圆角矩形内绘制源图，四角保持透明，消除源图圆角外的白色画布角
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
