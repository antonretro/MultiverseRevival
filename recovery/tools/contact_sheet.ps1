# Render every frame of a .sprite sheet into a numbered grid image, for identifying frames by eye.
# Usage: powershell -File contact_sheet.ps1 <sprite dir> <name> <out.png> [imageName] [scale]
param([string]$Dir, [string]$Name, [string]$Out, [string]$Image = "", [int]$Scale = 2)
Add-Type -AssemblyName System.Drawing
$json = Get-Content (Join-Path $Dir "$Name.sprite") -Raw -Encoding UTF8 | ConvertFrom-Json
if (-not $Image) { $Image = $Name }
$src = [System.Drawing.Image]::FromFile((Join-Path $Dir "$Image.png"))
$frames = @($json.Frames)
$cell = 48 * $Scale; $cols = 12; $rows = [Math]::Ceiling($frames.Count / $cols)
$bmp = New-Object System.Drawing.Bitmap ($cols * $cell), ($rows * ($cell + 14))
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.InterpolationMode = 'NearestNeighbor'; $g.PixelOffsetMode = 'Half'
$g.Clear([System.Drawing.Color]::FromArgb(255, 70, 110, 200))
$font = New-Object System.Drawing.Font "Consolas", 9
for ($i = 0; $i -lt $frames.Count; $i++) {
    $r = ($frames[$i].Rect -split ' ') | ForEach-Object { [int]$_ }
    $w = $r[2] - $r[0]; $h = $r[3] - $r[1]
    $cx = ($i % $cols) * $cell; $cy = [Math]::Floor($i / $cols) * ($cell + 14)
    $s = [Math]::Min($Scale, [Math]::Min([Math]::Floor(($cell - 4) / [Math]::Max(1, $w)), [Math]::Floor(($cell - 4) / [Math]::Max(1, $h))))
    if ($s -lt 1) { $s = 1 }
    $dst = New-Object System.Drawing.Rectangle ($cx + 2), ($cy + 2), ($w * $s), ($h * $s)
    $g.DrawImage($src, $dst, $r[0], $r[1], $w, $h, [System.Drawing.GraphicsUnit]::Pixel)
    $g.DrawString("$i", $font, [System.Drawing.Brushes]::White, $cx + 2, $cy + $cell)
}
$bmp.Save($Out); $g.Dispose(); $bmp.Dispose(); $src.Dispose()
"$($frames.Count) frames -> $Out"
