# LucentBar - build-time icon generator (no external dependencies).
# Uses System.Drawing (built into Windows PowerShell) to create a PNG-compressed
# multi-size ICO so the source repository can stay text-only.
param([string]$Out = (Join-Path $PSScriptRoot 'app.ico'))

Add-Type -AssemblyName System.Drawing
$S = 256

function New-RoundPath([float]$x, [float]$y, [float]$w, [float]$h, [float]$r) {
    $p = New-Object System.Drawing.Drawing2D.GraphicsPath
    $d = 2 * $r
    $p.AddArc($x, $y, $d, $d, 180, 90)
    $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
    $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90)
    $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
    $p.CloseFigure()
    return $p
}

$bmp = New-Object System.Drawing.Bitmap $S, $S, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
$g.Clear([System.Drawing.Color]::Transparent)

# Rounded tile with vertical gradient.
$pad = 13.5; $r = 52.5; $tileW = $S - 2 * $pad
$tile = New-RoundPath $pad $pad $tileW $tileW $r
$rect = New-Object System.Drawing.RectangleF $pad, $pad, $tileW, $tileW
$brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
    $rect,
    [System.Drawing.Color]::FromArgb(255, 38, 44, 55),
    [System.Drawing.Color]::FromArgb(255, 17, 20, 26),
    [System.Drawing.Drawing2D.LinearGradientMode]::Vertical)
$g.FillPath($brush, $tile)
$brush.Dispose()

# Soft diagonal glow, clipped to the tile.
$g.SetClip($tile)
$glow = New-Object System.Drawing.Drawing2D.GraphicsPath
$glow.AddEllipse(-45, -125, 220, 230)
$glowBrush = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(24, 120, 160, 255))
$g.FillPath($glowBrush, $glow)
$glowBrush.Dispose(); $glow.Dispose()
$g.ResetClip()

# Subtle inner border.
$pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(38, 255, 255, 255)), 2
$g.DrawPath($pen, $tile)
$pen.Dispose()

# Glass taskbar pill in the lower third.
$bar = New-RoundPath 37.5 152.5 181 57.5 25
$barFill = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(30, 255, 255, 255))
$barPen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(64, 255, 255, 255)), 1.75
$g.FillPath($barFill, $bar)
$g.DrawPath($barPen, $bar)
$barFill.Dispose(); $barPen.Dispose(); $bar.Dispose()

# Three centered icons (middle one accent blue).
$sz = 21.0; $gap = 10.0; $cy = 181.0
$total = $sz * 3 + $gap * 2
$x0 = ($S - $total) / 2.0
$cols = @(
    [System.Drawing.Color]::FromArgb(255, 238, 244, 255),
    [System.Drawing.Color]::FromArgb(255, 111, 158, 255),
    [System.Drawing.Color]::FromArgb(255, 238, 244, 255)
)
for ($i = 0; $i -lt 3; $i++) {
    $x = $x0 + $i * ($sz + $gap)
    $sq = New-RoundPath $x ($cy - $sz / 2.0) $sz $sz 6
    $sb = New-Object System.Drawing.SolidBrush $cols[$i]
    $g.FillPath($sb, $sq)
    $sb.Dispose(); $sq.Dispose()
}

# Start mark on the left (2x2 dots).
$startBrush = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(235, 235, 240, 250))
for ($sx = 0; $sx -lt 2; $sx++) {
    for ($sy = 0; $sy -lt 2; $sy++) {
        $p = New-RoundPath (53.5 + $sx * 8.5) (173 + $sy * 8.5) 6.5 6.5 1.75
        $g.FillPath($startBrush, $p)
        $p.Dispose()
    }
}
$startBrush.Dispose()

# Tray dots on the right (3 circles).
$trayBrush = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(210, 235, 240, 250))
for ($i = 0; $i -lt 3; $i++) {
    $g.FillEllipse($trayBrush, (182 + $i * 9.75), 179, 5.5, 5.5)
}
$trayBrush.Dispose()
$g.Dispose()

# Downsample to PNG-compressed ICO frames.
$outSizes = @(16, 24, 32, 48, 64)
$frames = @()
foreach ($n in $outSizes) {
    $resized = New-Object System.Drawing.Bitmap $n, $n, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $rg = [System.Drawing.Graphics]::FromImage($resized)
    $rg.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $rg.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $rg.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $rg.Clear([System.Drawing.Color]::Transparent)
    $rg.DrawImage($bmp, 0, 0, $n, $n)
    $rg.Dispose()
    $ms = New-Object System.IO.MemoryStream
    $resized.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $frames += ,$ms.ToArray()
    $ms.Dispose(); $resized.Dispose()
}
$bmp.Dispose()

$outPath = [System.IO.Path]::GetFullPath($Out)
$dir = [System.IO.Path]::GetDirectoryName($outPath)
if ($dir -and -not (Test-Path $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
$fs = [System.IO.File]::Create($outPath)
$bw = New-Object System.IO.BinaryWriter $fs
$count = $frames.Count
$bw.Write([UInt16]0); $bw.Write([UInt16]1); $bw.Write([UInt16]$count)
$offset = 6 + 16 * $count
for ($i = 0; $i -lt $count; $i++) {
    $dim = [byte]($outSizes[$i] % 256)
    $bw.Write($dim); $bw.Write($dim)
    $bw.Write([byte]0); $bw.Write([byte]0)
    $bw.Write([UInt16]1); $bw.Write([UInt16]32)
    $bw.Write([UInt32]$frames[$i].Length); $bw.Write([UInt32]$offset)
    $offset += $frames[$i].Length
}
for ($i = 0; $i -lt $count; $i++) { $bw.Write($frames[$i]) }
$bw.Close(); $fs.Dispose()
Write-Host "Generated $outPath ($((Get-Item $outPath).Length) bytes)"