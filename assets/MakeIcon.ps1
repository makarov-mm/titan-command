# Rebuild the multi-resolution Windows icon on a Windows desktop.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
function New-RobotFace([int]$Size) {
    $bmp=[Drawing.Bitmap]::new($Size,$Size,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g=[Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.ScaleTransform(($Size/128.0),($Size/128.0))
    function Paint-Plate([string]$Color,[int[]]$Points) {
        $brush=[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#'+$Color))
        $p=for($i=0;$i -lt $Points.Length;$i+=2) {
            [Drawing.PointF]::new($Points[$i],$Points[$i+1])
        }
        try {$g.FillPolygon($brush,[Drawing.PointF[]]$p)} finally {$brush.Dispose()}
    }
    # Cut-steel silhouette, deep inset visor and split amber brow.
    Paint-Plate 071421 (13,30,31,11,45,11,50,5,78,5,83,11,97,11,115,30,115,48,124,54,124,88,113,96,109,106,82,123,46,123,19,106,15,96,4,88,4,54,13,48)
    foreach($side in 0,1) {
        if($side) {$g.TranslateTransform(128,0);$g.ScaleTransform(-1,1)}
        Paint-Plate 66849C (9,57,23,48,23,95,9,85)
        Paint-Plate 29465B (9,70,23,67,23,95,9,85)
        Paint-Plate F3A32F (19,33,34,17,51,17,64,32,64,58,19,47)
        Paint-Plate FFDB72 (19,33,34,17,49,17,51,22,35,23,24,34)
        Paint-Plate B35720 (19,39,48,44,64,56,64,64,19,52)
        Paint-Plate FFC751 (17,38,47,44,64,53,64,59,17,47)
        Paint-Plate 19364B (22,52,60,63,50,81,25,72)
        Paint-Plate 36ECFF (24,55,57,64,52,75,30,70)
        Paint-Plate E7FFFF (30,58,55,65,52,69,34,65)
        Paint-Plate A1BBC7 (22,73,46,82,47,113,23,99)
        Paint-Plate 43647B (23,86,42,94,47,113,23,99)
        Paint-Plate D9F2F5 (22,73,46,82,45,88,22,78)
        Paint-Plate 25425B (40,99,53,76,64,70,64,118,48,118)
        Paint-Plate 91AEBF (45,99,55,82,64,77,64,85,56,86,47,103)
        if($Size -ge 40) {
            Paint-Plate 12253A (33,32,37,27,48,27,49,32)
            Paint-Plate E47E1F (12,60,16,57,16,72,12,74)
            Paint-Plate BFD5DE (27,94,32,96,31,101,26,99)
        }
    }
    Paint-Plate 233E56 (46,18,53,10,75,10,82,18,75,39,64,47,53,39)
    Paint-Plate 4A6D84 (46,18,53,10,75,10,82,18,64,20)
    Paint-Plate 081827 (54,23,74,23,70,35,64,39,58,35)
    Paint-Plate 5EEEFF (58,26,70,26,68,31,60,31)
    Paint-Plate 0D1C2C (50,96,57,87,71,87,78,96,74,111,54,111)
    foreach($x in 56,63,70) {Paint-Plate 94B0BC ($x,94,($x+3),94,($x+3),106,$x,106)}
    $g.Dispose()
    $stream=[IO.MemoryStream]::new()
    $bmp.Save($stream,[Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    $data=$stream.ToArray()
    $stream.Dispose()
    return ,$data
}
$sizes=16,20,24,32,40,48,64,96,128,256
$images=foreach($size in $sizes){New-RobotFace $size}
$writer=[IO.BinaryWriter]::new([IO.File]::Create((Join-Path $PSScriptRoot 'titan.ico')))
try {
    $writer.Write([uint16]0); $writer.Write([uint16]1); $writer.Write([uint16]$sizes.Length)
    $offset=6+16*$sizes.Length
    for($i=0;$i -lt $sizes.Length;$i++) {
        $width=[byte]($sizes[$i]%256)
        $writer.Write($width); $writer.Write($width); $writer.Write([uint16]0)
        $writer.Write([uint16]1); $writer.Write([uint16]32)
        $writer.Write([uint32]$images[$i].Length); $writer.Write([uint32]$offset)
        $offset+=$images[$i].Length
    }
    foreach($image in $images) {$writer.Write([byte[]]$image)}
} finally {$writer.Dispose()}
