param([string]$Root)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.IO.Compression.FileSystem
$files = @(Get-ChildItem -LiteralPath (Join-Path $Root 'PNG') -Filter '*.png' | Sort-Object Name)
$expected = 1..14 | ForEach-Object { '{0:D2}.png' -f $_ }
if (Compare-Object $expected $files.Name) { throw 'Card set mismatch' }
$sheet = [Drawing.Bitmap]::new(1310,490)
$g = [Drawing.Graphics]::FromImage($sheet)
try {
    $g.Clear([Drawing.Color]::FromArgb(27,37,34))
    $g.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    for($i=0;$i -lt $files.Count;$i++){
        $pic = [Drawing.Image]::FromFile($files[$i].FullName)
        try {
            if($pic.Width -ne 1200 -or $pic.Height -ne 1460){ throw "Wrong size: $($files[$i].Name)" }
            $g.DrawImage($pic, (17+($i%7)*184), (17+[int][Math]::Floor($i/7)*235), 170, 207)
        } finally { $pic.Dispose() }
    }
    $sheet.Save((Join-Path $Root 'Обзор.png'),[Drawing.Imaging.ImageFormat]::Png)
} finally { $g.Dispose(); $sheet.Dispose() }
$archivePath = Join-Path $Root 'KapsWorld-TaskCards.zip'
Compress-Archive -LiteralPath @((Join-Path $Root 'PNG'),(Join-Path $Root 'Карточки.md')) -DestinationPath $archivePath -Force
$zip = [IO.Compression.ZipFile]::OpenRead($archivePath)
try {
    $pngs = @($zip.Entries | Where-Object { $_.Name -match '^[0-9]{2}\.png$' })
    if ($pngs.Count -ne 14 -or -not ($zip.Entries | Where-Object Name -eq 'Карточки.md')) { throw 'Archive contents mismatch' }
    "Verified $($pngs.Count) PNG cards and checklist"
    Get-Item -LiteralPath $archivePath | Select-Object Name,Length
} finally { $zip.Dispose() }
