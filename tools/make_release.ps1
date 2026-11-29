# Makes the release files in Downloads\Multiverse Revival Release\ (version from app/Version.h):
#   MultiverseRevival-<ver>-Windows.zip  one-file exe (tools/make_pack.py) + README.txt
#   MultiverseRevival-<ver>-Android.apk  signed release APK (tools/build_android.ps1 -Release; key outside the repo)
#   MultiverseRevival-<ver>-WiiU.zip     SD card layout: wiiu/apps/MultiverseRevival.wuhb + wiiu/apps/multiverse/<data>
#   MultiverseRevival-<ver>-3DS.zip      SD card layout: 3ds/MultiverseRevival/<3dsx + data> + cias/MultiverseRevival.cia
#                                        (tools/build_3ds.py --cia first; tools/make_3ds_data.py drops @2x and shrinks huge layers)
# Needs a desktop build first (build.bat); the Wii U part needs tools/build_wiiu.py's output. Intermediate files are
# deleted as it goes (disk space). README.txt is generated in the release folder (tools/make_readme.py) and copied into each zip.
#   powershell -ExecutionPolicy Bypass -File tools\make_release.ps1 [-Windows] [-Android] [-WiiU] [-N3DS] [-StageDir E:\mvr_build]
# -StageDir: build the big intermediates (packed exe, Android pack / CMake / gradle output / temp, zips) on another
# drive; finished files are then moved to -OutDir, or to -SpareOutDir when that would leave under 2.5 GB free there.
param([switch]$Windows, [switch]$Android, [switch]$WiiU, [switch]$N3DS,
      [string]$N3dsBuild = 'E:\mvr_3ds',
      [string]$PlayFolder = "$env:USERPROFILE\Downloads\Multiverse Revival",
      [string]$OutDir = "$env:USERPROFILE\Downloads\Multiverse Revival Release",
      [string]$StageDir = '',
      [string]$SpareOutDir = 'E:\Multiverse Revival Release')
$ErrorActionPreference = 'Stop'
if (-not ($Windows -or $Android -or $WiiU -or $N3DS)) {
    $Windows = $Android = $WiiU = $true
    $N3DS = Test-Path "$N3dsBuild\MultiverseRevival.cia"  # only when a 3DS build is there
}
$repo = Split-Path $PSScriptRoot -Parent
$ver = ([regex]'MVR_VERSION "([^"]+)"').Match((Get-Content "$repo\app\Version.h" -Raw)).Groups[1].Value
$tag = ($ver -replace 'Beta (\d+)', 'Beta$1') -replace ' ', '-'  # "1.0 Beta 2" -> 1.0-Beta2
New-Item -ItemType Directory -Force $OutDir | Out-Null
if ($StageDir) { New-Item -ItemType Directory -Force $StageDir | Out-Null }
$work = if ($StageDir) { $StageDir } else { $OutDir }
$readme = "$OutDir\README.txt"
# README.txt is written from data/ours/changelog.json (the game's What's new) + tools/release_readme.txt.
python -I "$repo\tools\make_readme.py" --out $readme --version $ver
if ($LASTEXITCODE) { throw 'make_readme failed' }
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem

# Data folders the play folder lists, in order (relative, '/' separators).
$folders = Get-Content "$PlayFolder\data_folders.txt" | Where-Object { $_.Trim() -and -not $_.TrimStart().StartsWith('#') } |
    ForEach-Object { $_.Trim() -replace '\\', '/' }

function Add-ZipFile($zip, $path, $name) {
    $level = if ($path -match '\.(png|ogg|mp3|jpg|exe|wuhb|zip)$') { 'NoCompression' } else { 'Optimal' }
    [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $path, $name, $level) | Out-Null
}

# Moves a finished file from the staging folder to $OutDir (or $SpareOutDir if that drive would drop under 2.5 GB).
function Publish($file) {
    if ((Split-Path $file -Parent) -eq $OutDir) { return $file }
    $free = (Get-PSDrive $OutDir.Substring(0, 1)).Free
    $dest = if ($free - (Get-Item $file).Length -gt 2.5GB) { $OutDir } else { $SpareOutDir }
    New-Item -ItemType Directory -Force $dest | Out-Null
    $to = Join-Path $dest (Split-Path $file -Leaf)
    Move-Item $file $to -Force
    return $to
}

if ($Windows) {
    $tmp = if ($StageDir) { "$StageDir\MultiverseRevival_release.exe" } else { "$repo\build\MultiverseRevival_release.exe" }
    python -I "$repo\tools\make_pack.py" --exe "$repo\build\MultiverseRevival.exe" --src $PlayFolder --ours "$repo\data\ours" --out $tmp
    if ($LASTEXITCODE) { throw 'make_pack failed' }
    & "$repo\build\mvr_vfs_check.exe" $tmp | Select-Object -Last 1
    if ($LASTEXITCODE) { throw 'vfs check failed' }
    $zipPath = "$work\MultiverseRevival-$tag-Windows.zip"
    if (Test-Path $zipPath) { Remove-Item $zipPath }
    $zip = [System.IO.Compression.ZipFile]::Open($zipPath, 'Create')
    try { Add-ZipFile $zip $tmp 'MultiverseRevival.exe'; if (Test-Path $readme) { Add-ZipFile $zip $readme 'README.txt' } }
    finally { $zip.Dispose() }
    Remove-Item $tmp
    $zipPath = Publish $zipPath
    "Windows: $zipPath ({0:N0} MB)" -f ((Get-Item $zipPath).Length / 1MB)
}

if ($Android) {
    $apk = "$work\MultiverseRevival-$tag-Android.apk"
    $st = if ($StageDir) { "$StageDir\android" } else { '' }
    & "$PSScriptRoot\build_android.ps1" -Release -PlayFolder $PlayFolder -DataFolders $folders -Out $apk -StageDir $st
    if (-not (Test-Path $apk)) { throw 'APK not built' }
    # Intermediates: the 1+ GB pack, CMake folders and gradle's output.
    if ($st) { Remove-Item $st -Recurse -Force -ErrorAction SilentlyContinue }
    else { Remove-Item "$repo\build\android\assets\mvr.pack", "$repo\platform\android\app\build" -Recurse -Force -ErrorAction SilentlyContinue }
    $apk = Publish $apk
    "Android: $apk ({0:N0} MB)" -f ((Get-Item $apk).Length / 1MB)
}

if ($WiiU) {
    $wuhb = "$repo\build\wiiu\MultiverseRevival.wuhb"
    if (-not (Test-Path $wuhb)) { throw "No $wuhb (run python tools\build_wiiu.py)" }
    $zipPath = "$work\MultiverseRevival-$tag-WiiU.zip"
    if (Test-Path $zipPath) { Remove-Item $zipPath }
    $zip = [System.IO.Compression.ZipFile]::Open($zipPath, 'Create')
    try {
        Add-ZipFile $zip $wuhb 'wiiu/apps/MultiverseRevival.wuhb'
        if (Test-Path $readme) { Add-ZipFile $zip $readme 'README.txt' }
        $list = if ($StageDir) { "$StageDir\data_folders.txt" } else { "$repo\build\wiiu\data_folders.txt" }
        (@('# Game data folders, newest first (Wii U: next to this file on the SD card).') + $folders) -join "`n" |
            Set-Content -Encoding ascii -NoNewline $list
        Add-ZipFile $zip $list 'wiiu/apps/multiverse/data_folders.txt'
        foreach ($f in @('TitleLogo.png', 'EditorCard.png', 'gamecontrollerdb.txt')) {
            if (Test-Path "$PlayFolder\$f") { Add-ZipFile $zip "$PlayFolder\$f" "wiiu/apps/multiverse/$f" }
        }
        $trees = @($folders | ForEach-Object { @{ src = Join-Path $PlayFolder $_; rel = $_ } }) + @(@{ src = "$repo\data\ours"; rel = 'Ours' })
        foreach ($t in $trees) {
            $root = (Resolve-Path $t.src).Path.TrimEnd('\')
            foreach ($file in Get-ChildItem $root -Recurse -File) {
                $rel = $file.FullName.Substring($root.Length + 1) -replace '\\', '/'
                Add-ZipFile $zip $file.FullName "wiiu/apps/multiverse/$($t.rel)/$rel"
            }
        }
    } finally { $zip.Dispose() }
    $zipPath = Publish $zipPath
    "Wii U: $zipPath ({0:N0} MB)" -f ((Get-Item $zipPath).Length / 1MB)
}

if ($N3DS) {
    $tdsx = "$N3dsBuild\MultiverseRevival.3dsx"
    $cia = "$N3dsBuild\MultiverseRevival.cia"
    if (-not (Test-Path $cia)) { throw "No $cia (run python -I tools\build_3ds.py --cia)" }
    # Always pack 3DS data into a single MultiverseRevival.pak (loose FAT32 files take 1-2 min/level on real 3DS hardware).
    $stage = "$N3dsBuild\stage"
    if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
    python -I "$repo\tools\make_3ds_data.py" --folder $stage --play-folder $PlayFolder --ours "$repo\data\ours" --cache "$N3dsBuild\shrunk"
    if ($LASTEXITCODE) { throw 'make_3ds_data failed' }
    $empty = "$N3dsBuild\empty.bin"
    New-Item -ItemType File -Force $empty | Out-Null
    $pak = "$N3dsBuild\MultiverseRevival.pak"
    python -I "$repo\tools\make_pack.py" --exe $empty --src "$stage\3ds\MultiverseRevival" --ours "$stage\3ds\MultiverseRevival\Ours" --out $pak
    if ($LASTEXITCODE) { throw 'make_pack (3DS) failed' }
    $zipPath = "$work\MultiverseRevival-$tag-3DS.zip"
    if (Test-Path $zipPath) { Remove-Item $zipPath }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [IO.Compression.ZipFile]::Open($zipPath, 'Create')
    try {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $tdsx, '3ds/MultiverseRevival/MultiverseRevival.3dsx', 'Optimal') | Out-Null
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $pak,  '3ds/MultiverseRevival/MultiverseRevival.pak',  'NoCompression') | Out-Null
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $cia,  'cias/MultiverseRevival.cia',                   'Optimal') | Out-Null
        if (Test-Path $readme) { [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $readme, 'README.txt', 'Optimal') | Out-Null }
    } finally { $zip.Dispose() }
    $zipPath = Publish $zipPath
    "3DS: $zipPath ({0:N0} MB)" -f ((Get-Item $zipPath).Length / 1MB)
}
