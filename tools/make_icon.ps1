# Regenerates res\fromzero.ico: a phosphor "0" with an amber carry bit on a chip.
Add-Type -AssemblyName System.Drawing
$out = Join-Path $PSScriptRoot '..\res\fromzero.ico'
$sizes = 16, 20, 24, 32, 40, 48, 64, 256

function RoundRect($x, $y, $w, $h, $r) {
    $p = New-Object Drawing.Drawing2D.GraphicsPath
    $d = $r * 2
    $p.AddArc($x, $y, $d, $d, 180, 90); $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
    $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90); $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
    $p.CloseFigure(); $p
}
function Brush($hex, $a = 255) { New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb($a, [Drawing.ColorTranslator]::FromHtml($hex))) }

$images = foreach ($s in $sizes) {
    $bmp = New-Object Drawing.Bitmap $s, $s
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'; $g.PixelOffsetMode = 'HighQuality'
    $g.ScaleTransform($s / 256.0, $s / 256.0)
    $green = '#4CF08C'; $amber = '#FFB547'; $dark = '#0B1110'
    $small = $s -le 24
    if ($small) {
        $g.FillPath((Brush $dark), (RoundRect 0 0 256 256 40))
        $zx = 62; $zy = 30; $zw = 132; $zh = 196; $t = 44
    } else {
        foreach ($i in 0..3) {   # chip pins
            $o = 68 + $i * 36
            $g.FillRectangle((Brush '#2C8F57'), $o, 6, 14, 244)
            $g.FillRectangle((Brush '#2C8F57'), 6, $o, 244, 14)
        }
        $body = RoundRect 24 24 208 208 30
        $g.FillPath((Brush $dark), $body)
        $g.DrawPath((New-Object Drawing.Pen ([Drawing.ColorTranslator]::FromHtml('#31403F')), 8), $body)
        $zx = 80; $zy = 56; $zw = 96; $zh = 144; $t = 26
        $glow = New-Object Drawing.Pen ([Drawing.Color]::FromArgb(50, [Drawing.ColorTranslator]::FromHtml($green))), ($t + 18)
        $g.DrawPath($glow, (RoundRect ($zx + $t / 2) ($zy + $t / 2) ($zw - $t) ($zh - $t) 26))
    }
    $ring = RoundRect $zx $zy $zw $zh ($zw * 0.36)
    $ring.AddPath((RoundRect ($zx + $t) ($zy + $t) ($zw - 2 * $t) ($zh - 2 * $t) 8), $false)
    $g.FillPath((Brush $green), $ring)
    $c = if ($small) { 30 } else { 26 }
    $g.FillRectangle((Brush $amber), 128 - $c / 2, 128 - $c / 2, $c, $c)
    $g.Dispose()
    $ms = New-Object IO.MemoryStream
    if ($s -eq 256) { $bmp.Save($ms, [Drawing.Imaging.ImageFormat]::Png) }
    else {   # classic 32-bit DIB for maximum compatibility
        $bw = New-Object IO.BinaryWriter $ms
        $mask = [int][math]::Ceiling($s / 32.0) * 4
        foreach ($v in 40, $s, ($s * 2)) { $bw.Write([int32]$v) }
        $bw.Write([int16]1); $bw.Write([int16]32)
        foreach ($v in 0, ($s * $s * 4 + $mask * $s), 0, 0, 0, 0) { $bw.Write([int32]$v) }
        for ($y = $s - 1; $y -ge 0; $y--) { for ($x = 0; $x -lt $s; $x++) { $bw.Write([int32]$bmp.GetPixel($x, $y).ToArgb()) } }
        $bw.Write((New-Object byte[] ($mask * $s))); $bw.Flush()
    }
    $bmp.Dispose()
    , $ms.ToArray()
}

$fs = [IO.File]::Create([IO.Path]::GetFullPath($out))
$w = New-Object IO.BinaryWriter $fs
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$sizes.Count)
$off = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $b = [byte]($sizes[$i] % 256)
    $w.Write($b); $w.Write($b); $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]32)
    $w.Write([uint32]$images[$i].Length); $w.Write([uint32]$off); $off += $images[$i].Length
}
foreach ($im in $images) { $w.Write([byte[]]$im) }
$w.Close()
