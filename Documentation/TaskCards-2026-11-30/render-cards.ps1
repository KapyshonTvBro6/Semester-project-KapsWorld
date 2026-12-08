param([string]$Root, [string]$Only = '')
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$tasks = Get-Content -LiteralPath (Join-Path $Root 'tasks.json') -Encoding UTF8 -Raw | ConvertFrom-Json
$illustrations = Get-Content -LiteralPath (Join-Path $Root 'illustrations.json') -Encoding UTF8 -Raw | ConvertFrom-Json
$out = Join-Path $Root 'PNG'
[void](New-Item -ItemType Directory -Path $out -Force)

function Color($hex) { [Drawing.ColorTranslator]::FromHtml($hex) }
function Brush($hex) { [Drawing.SolidBrush]::new((Color $hex)) }
function Font($family, $size, $style) { [Drawing.Font]::new($family,$size,$style,[Drawing.GraphicsUnit]::Pixel) }
function Draw-Line($value,$face,$ink,$x,$y) { $g.DrawString($value,$face,$ink,[single]$x,[single]$y) }
function Draw-Paragraph($value,$face,$ink,$x,$y,$width) {
    $height = [Math]::Ceiling($g.MeasureString($value,$face,[int]$width).Height)
    $box = [Drawing.RectangleF]::new($x,$y,$width,$height + 4)
    $g.DrawString($value,$face,$ink,$box)
    return ($y + $height)
}
$ink = Brush '#232A27'
$sub = Brush '#53615A'
$light = Brush '#F4F0E6'
$panel = Brush '#E9E5D9'
$line = Brush '#C9C5B7'
$badge = Brush '#365B4D'
$extra = Brush '#79522C'
$white = Brush '#FFFCF3'
$base = Font 'Segoe UI' 33 'Regular'
$bold = Font 'Segoe UI' 27 'Bold'
$title = Font 'Segoe UI' 54 'Bold'
$small = Font 'Segoe UI' 25 'Regular'
$meta = Font 'Segoe UI' 22 'Regular'
foreach ($task in $tasks) {
    $id,$name,$priority,$owner,$description,$done,$related = $task
    if ($Only -and $id -ne $Only) { continue }
    $entry = $illustrations | Where-Object id -eq $id
    if (-not $entry) { throw "Missing illustration mapping for $id" }
    $src = Join-Path $Root $entry.path
    if (-not $src -or -not (Test-Path -LiteralPath $src)) { throw "Missing illustration $id" }
    $picture = [Drawing.Image]::FromFile($src)
    $bitmap = [Drawing.Bitmap]::new(1200,1460)
    $g = [Drawing.Graphics]::FromImage($bitmap)
    try {
        $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::HighQuality
        $g.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
        $g.TextRenderingHint = [Drawing.Text.TextRenderingHint]::AntiAliasGridFit
        $g.FillRectangle($light,0,0,1200,1460)
        $g.FillRectangle($badge,0,0,1200,10)
        Draw-Line 'KapsWorld  /  Задачи команды' $bold $ink 54 39
        $tag = "№$id   /   $priority"
        $tagWidth = [int][Math]::Ceiling($g.MeasureString($tag,$meta).Width + 36)
        $g.FillRectangle($(if ($id -eq '13') {$extra} else {$badge}),(1146-$tagWidth),37,$tagWidth,41)
        Draw-Line $tag $meta $white (1163-$tagWidth) 42
        $w=1092; $h=545; $ratio=$w/$h; $sw=[double]$picture.Width; $sh=[double]$picture.Height
        if ($sw/$sh -gt $ratio) { $sw=$sh*$ratio } else { $sh=$sw/$ratio }
        $dest=[Drawing.Rectangle]::new(54,98,$w,$h)
        $g.DrawImage($picture,$dest,[single](($picture.Width-$sw)/2),[single](($picture.Height-$sh)/2),[single]$sw,[single]$sh,[Drawing.GraphicsUnit]::Pixel)
        $y = Draw-Paragraph $name $title $ink 50 681 1096
        $y = Draw-Paragraph $description $base $ink 51 ($y+22) 1096
        $boxY = $y+30
        $innerWidth=1044
        $doneHeight=[Math]::Ceiling($g.MeasureString($done,$base,[int]$innerWidth).Height)
        $bottom = $boxY+78+$doneHeight
        if ($bottom -gt 1355) { throw "Text overflow on card $id at $bottom" }
        $g.FillRectangle($panel,54,$boxY,1092,(78+$doneHeight))
        $g.FillRectangle($badge,54,$boxY,6,(78+$doneHeight))
        Draw-Line 'Готово, когда' $bold $badge 76 ($boxY+14)
        [void](Draw-Paragraph $done $base $ink 74 ($boxY+54) $innerWidth)
        $g.FillRectangle($line,54,1378,1092,1)
        Draw-Line "Кто берёт — $owner" $small $ink 51 1396
        $rel = "Связанные карточки — $related"
        $right = 1149-[int]$g.MeasureString($rel,$small).Width
        Draw-Line $rel $small $sub $right 1396
        $bitmap.Save((Join-Path $out "$id.png"), [Drawing.Imaging.ImageFormat]::Png)
        Write-Output "$id  1200x1460  text-bottom=$bottom"
    } finally {
        $g.Dispose()
        $bitmap.Dispose()
        $picture.Dispose()
    }
}
