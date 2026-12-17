# Makes the release files in a NEW staging folder (default C:\mvr_tmp\release_staging\<time>; version from app/Version.h).
# It never writes into "Multiverse Revival Release" (the published files) and never overwrites or deletes an existing
# output: copy finished files to the release folder by hand once Anthony OKs them (2026-12-01: a test run replaced the
# shipped Beta 4 APK and README there).
#   MultiverseRevival-<ver>-Windows.zip  one-file exe (tools/make_pack.py) + add-on paks + README.txt
# Add-on paks (Beta 5): every -AddonFolders folder (default Data/Wonder) stays out of the main data and ships as its own
# MultiverseRevival.<Name>.pak next to it on every platform (Android: mvr.<Name>.pack asset). -NoAddonPaks drops them.
#   MultiverseRevival-<ver>-Android.apk  signed release APK (tools/build_android.ps1 -Release; key outside the repo)
#   MultiverseRevival-<ver>-WiiU.zip     SD card layout: wiiu/apps/MultiverseRevival.wuhb + wiiu/apps/multiverse/MultiverseRevival.pak
#                                        (all data in one pak, like the 3DS; kept under 2 GB)
#   MultiverseRevival-<ver>-3DS.zip      SD card layout: 3ds/MultiverseRevival/<3dsx + data> + cias/MultiverseRevival.cia
#                                        (tools/build_3ds.py --cia first; tools/make_3ds_data.py drops @2x and shrinks huge layers)
#   MultiverseRevival-<ver>-Wii.zip      SD/USB layout: apps/MultiverseRevival/{boot.dol, meta.xml, icon.png, MultiverseRevival.pak}
#                                        (tools/build_wii.py first; pictures over 1024x1024, the Wii GPU's limit, are shrunk)
# Needs a desktop build first (build.bat); the Wii U part needs tools/build_wiiu.py's output. Intermediate files are
# deleted as it goes (disk space). README.txt is generated in the release folder (tools/make_readme.py) and copied into each zip.
#   powershell -ExecutionPolicy Bypass -File tools\make_release.ps1 [-Windows] [-Android] [-WiiU] [-N3DS] [-Wii] [-StageDir E:\mvr_build]
# -Base (Beta 7): the base game with NO Nintendo data (tools/make_base_data.py), for GitHub Releases: the same file names
# (MultiverseRevival-<ver>-<platform>.zip, Android .apk), SHA256SUMS.txt, and tools/check_base_release.py fails the run if any
# package holds original data (path + content check) or a file is 2 GB or more. Nothing is published.
# -StageDir: build the big intermediates (packed exe, Android pack / CMake / gradle output / temp, zips) on another
# drive; finished files are then moved to -OutDir, or to -SpareOutDir when that would leave under 2.5 GB free there.
param([switch]$Windows, [switch]$Android, [switch]$WiiU, [switch]$N3DS, [switch]$Wii,
      [string]$N3dsBuild = 'E:\mvr_3ds',
      [string]$WiiBuild = '',
      # Programs built elsewhere (tools/package_from_ci.ps1 passes the CI's): MultiverseRevival.exe + mvr_vfs_check.exe,
      # MultiverseRevival.wuhb, and the Android jniLibs\<abi>\libmain.so. Defaults: this checkout's own build.
      [string]$WinBuild = '',
      [string]$WiiUBuild = '',
      [string]$AndroidLibs = '',
      [string]$PlayFolder = "$env:USERPROFILE\Downloads\Multiverse Revival",
      [string]$OutDir = "C:\mvr_tmp\release_staging\$(Get-Date -Format yyyyMMdd-HHmmss)",
      [string]$StageDir = '',
      [string]$SpareOutDir = "E:\mvr_release_staging\$(Get-Date -Format yyyyMMdd-HHmmss)",
      # Add-on packs (Beta 5, engine/platform/Vfs.h): these data folders never go into the main data; each becomes its own
      # MultiverseRevival.<Name>.pak next to it (Android: an mvr.<Name>.pack asset). Beta 5 ships them in every package.
      [string[]]$AddonFolders = @('Data/Wonder'),
      # The one switch for 1.0+ "bring your own copy": leave the add-on paks out of every package (the main data still
      # leaves those folders out, so a user's own MultiverseRevival.Wonder.pak dropped in later is picked up).
      [switch]$NoAddonPaks,
      # World-language fonts (OFL; never in git): Noto Sans CJK / Arabic and Unifont with their licence files. They are
      # copied into data\ours\Resources\Font (git-ignored) so every pak carries them; 3DS / Wii keep only Unifont.
      # Missing folder = the release stops (Beta 7 keeps CJK in the base so every language works offline at first start).
      [Alias('FontsDir')][string]$FontDir = 'E:\mvr_fonts',
      # Beta 7 base game (no Nintendo assets): tools/make_base_data.py assembles a play folder (CandyArcade, Candy Nights,
      # our sounds/songs + default.SF2, neoarc's menu songs, our Ours minus the pack files) and every package is made
      # from it instead of -PlayFolder's Data. Styles, costumes and icons are Theme Packs.
      [switch]$Base,
      [string]$AudioDir = 'E:\mvr_audio',
      [string]$LeaveOut = '',
      # More original data for the base check (tools/check_base_release.py --ref), besides -PlayFolder's Data: the
      # recovered 2019 / v7.8 data, the community theme zips and the built theme packs. Missing ones are skipped.
      [string[]]$BaseRefs = @())
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
if (-not $WiiBuild) { $WiiBuild = "$repo\build\wii" }
if (-not $WinBuild) { $WinBuild = "$repo\build" }
if (-not $WiiUBuild) { $WiiUBuild = "$repo\build\wiiu" }
# No package switch = every package (before the font check below, which asks which ones ship Noto: review Dec 16).
if (-not ($Windows -or $Android -or $WiiU -or $N3DS -or $Wii)) {
    $Windows = $Android = $WiiU = $true
    $N3DS = Test-Path "$N3dsBuild\MultiverseRevival.cia"  # only when a 3DS build is there
    $Wii = Test-Path "$WiiBuild\apps\MultiverseRevival\boot.dol"  # only when a Wii build is there
}

# Fonts for the world languages (engine/ui/Kit.cpp setTextLanguage): Noto in Resources/Font/Noto, Unifont beside it.
$fontOut = "$repo\data\ours\Resources\Font"
# Only the packages that ship Noto stop without it (review): 3DS / Wii U / Wii carry Unifont only.
$shipsNoto = $Windows -or $Android -or $Base
$fontsMissing = @('NotoSansCJK-Regular.ttc', 'NotoSansCJK-Bold.ttc') | Where-Object { -not (Test-Path (Join-Path $FontDir $_)) }
if ($shipsNoto -and $fontsMissing) {
    # Loud, not a warning (review, Dec 16): a release without them shows no Japanese / Chinese / Korean / Arabic text.
    throw "World-language fonts missing from ${FontDir}: $($fontsMissing -join ', ') (Noto Sans CJK / Arabic + Unifont, OFL). Copy them there or pass -FontsDir <folder>."
}
if (Test-Path $FontDir) {
    New-Item -ItemType Directory -Force "$fontOut\Noto" | Out-Null
    foreach ($f in Get-ChildItem $FontDir -File) {
        $dest = if ($f.Name -like 'Noto*') { "$fontOut\Noto\$($f.Name)" } else { "$fontOut\$($f.Name)" }
        if (-not (Test-Path $dest) -or (Get-Item $dest).Length -ne $f.Length) { Copy-Item $f.FullName $dest -Force }
    }
} else {
    Write-Warning "No ${FontDir}: the consoles' Unifont is not refreshed (the copy already in data\ours is used)"
}
# The Revival ability cards AbilityCard{Double,Long,Triple}Jump.png (Demo 2.1 art, Nintendo-derived, never in git): made into
# data\ours from the play folder's Demo 2.1 data before any pak takes data\ours, so no package ships without them.
$oursDir = "$repo\data\ours"
$originalPlay = $PlayFolder  # the original data (the base check compares against it)
if ($Base) {
    # No ability cards (Demo 2.1 art): the base game's data is assembled from known parts into a new folder.
    $baseRoot = if ($StageDir) { $StageDir } else { 'E:\mvr_tmp' }
    $basePlay = "$baseRoot\base_play_$(Get-Date -Format yyyyMMdd-HHmmss)"
    $lo = if ($LeaveOut) { @('--leave-out', $LeaveOut) } else { @() }
    python -I "$repo\tools\make_base_data.py" --play $PlayFolder --out $basePlay --audio $AudioDir @lo | Out-Host
    if ($LASTEXITCODE) { throw 'make_base_data failed' }
    $PlayFolder = $basePlay
    $oursDir = "$basePlay\Ours"
    $AddonFolders = @()  # no add-on paks in the base game: Wonder and the rest are Theme Packs (base check: no Data/ inside)
} else {
    $cardSrc = "$PlayFolder\Data\Demo 2.1"
    if (-not (Test-Path "$cardSrc\Resources\Sprite\AbilityFlag.sprite")) { throw "No $cardSrc\Resources\Sprite\AbilityFlag.sprite for the ability cards" }
    python -I "$repo\tools\make_ability_cards.py" $cardSrc - "$repo\data\ours\Resources\Sprite" | Out-Host
    if ($LASTEXITCODE) { throw 'make_ability_cards failed' }
}
$ver = ([regex]'MVR_VERSION "([^"]+)"').Match((Get-Content "$repo\app\Version.h" -Raw)).Groups[1].Value
$tag = ($ver -replace 'Beta (\d+)', 'Beta$1') -replace ' ', '-'  # "1.0 Beta 2" -> 1.0-Beta2
# Safety: stop before building anything if the output would go into the published release folder or replace a file.
foreach ($d in @($OutDir, $SpareOutDir)) {
    if ($d.TrimEnd('\', '/') -match '[\\/]Multiverse Revival Release$') {
        throw "Refusing to write into the published release folder ($d). Use a staging -OutDir and copy by hand."
    }
}
$names = @('README.txt')
if ($Base) { $names += 'SHA256SUMS.txt' }
if ($Windows) { $names += "MultiverseRevival-$tag-Windows.zip" }
if ($Android) { $names += "MultiverseRevival-$tag-Android.apk" }
if ($WiiU) { $names += "MultiverseRevival-$tag-WiiU.zip" }
if ($N3DS) { $names += "MultiverseRevival-$tag-3DS.zip" }
foreach ($d in @($OutDir, $SpareOutDir)) {
    foreach ($n in $names) {
        $p = Join-Path $d $n
        if (Test-Path $p) { throw "$p already exists: pick another -OutDir (nothing is ever overwritten)." }
    }
}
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

# Add-on folders that the play folder really lists (a folder that is not listed is ignored).
$addons = @($AddonFolders | ForEach-Object { $_ -replace '\\', '/' } | Where-Object { $folders -contains $_ })
$excludeArgs = @($addons | ForEach-Object { '--exclude-folder'; $_ })

# Builds one add-on pak per add-on folder into $dir: MultiverseRevival.<Name>.pak (Name = the folder's last part).
# Returns their paths (none with -NoAddonPaks). $src / $list: the play folder (or a platform stage) and its folder list.
function New-AddonPaks($dir, $src, $list) {
    if ($NoAddonPaks) { return @() }
    $out = @()
    foreach ($f in $addons) {
        $name = Split-Path $f -Leaf
        $empty = "$dir\empty-addon.bin"
        [IO.File]::WriteAllBytes($empty, [byte[]]@())
        $pak = "$dir\MultiverseRevival.$name.pak"
        $packArgs = @('--exe', $empty, '--src', $src, '--out', $pak, '--only-folder', $f)
        if ($list) { $packArgs += @('--list', $list) }
        python -I "$repo\tools\make_pack.py" @packArgs | Out-Host  # its lines must not join the returned list of paks
        if ($LASTEXITCODE) { throw "make_pack (add-on $name) failed" }
        Remove-Item $empty
        $out += $pak
    }
    return $out
}

function Add-ZipFile($zip, $path, $name) {
    $level = if ($path -match '\.(png|ogg|mp3|jpg|exe|wuhb|zip|pak)$') { 'NoCompression' } else { 'Optimal' }
    [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $path, $name, $level) | Out-Null
}

# Moves a finished file from the staging folder to $OutDir (or $SpareOutDir if that drive would drop under 2.5 GB).
function Publish($file) {
    if ((Split-Path $file -Parent) -eq $OutDir) { return $file }
    $free = (Get-PSDrive $OutDir.Substring(0, 1)).Free
    $dest = if ($free - (Get-Item $file).Length -gt 2.5GB) { $OutDir } else { $SpareOutDir }
    New-Item -ItemType Directory -Force $dest | Out-Null
    $to = Join-Path $dest (Split-Path $file -Leaf)
    if (Test-Path $to) { throw "$to already exists (nothing is ever overwritten)" }
    Move-Item $file $to
    return $to
}

if ($Windows) {
    $tmp = if ($StageDir) { "$StageDir\MultiverseRevival_release.exe" } else { "$repo\build\MultiverseRevival_release.exe" }
    python -I "$repo\tools\make_pack.py" --exe "$WinBuild\MultiverseRevival.exe" --src $PlayFolder --ours $oursDir --out $tmp @excludeArgs
    if ($LASTEXITCODE) { throw 'make_pack failed' }
    & "$WinBuild\mvr_vfs_check.exe" $tmp @addons | Select-Object -Last 1  # add-on folders are their own paks: not checked in the main one
    if ($LASTEXITCODE) { throw 'vfs check failed' }
    $addonPaks = New-AddonPaks (Split-Path $tmp -Parent) $PlayFolder $null
    $zipPath = "$work\MultiverseRevival-$tag-Windows.zip"
    if (Test-Path $zipPath) { Remove-Item $zipPath }
    $zip = [System.IO.Compression.ZipFile]::Open($zipPath, 'Create')
    try {
        Add-ZipFile $zip $tmp 'MultiverseRevival.exe'
        foreach ($p in $addonPaks) { Add-ZipFile $zip $p (Split-Path $p -Leaf) }  # next to the exe
        if (Test-Path $readme) { Add-ZipFile $zip $readme 'README.txt' }
    } finally { $zip.Dispose() }
    Remove-Item $tmp
    foreach ($p in $addonPaks) { Remove-Item $p }
    $zipPath = Publish $zipPath
    "Windows: $zipPath ({0:N0} MB)" -f ((Get-Item $zipPath).Length / 1MB)
}

if ($Android) {
    $apk = "$work\MultiverseRevival-$tag-Android.apk"
    $st = if ($StageDir) { "$StageDir\android" } else { '' }
    & "$PSScriptRoot\build_android.ps1" -Release -PlayFolder $PlayFolder -DataFolders $folders -Out $apk -StageDir $st `
        -AddonFolders $addons -NoAddonPaks:$NoAddonPaks -PrebuiltLibs $AndroidLibs -OursDir $oursDir
    if (-not (Test-Path $apk)) { throw 'APK not built' }
    # Intermediates: the 1+ GB pack, CMake folders and gradle's output.
    if ($st) { Remove-Item $st -Recurse -Force -ErrorAction SilentlyContinue }
    else { Remove-Item "$repo\build\android\assets\mvr.pack", "$repo\platform\android\app\build" -Recurse -Force -ErrorAction SilentlyContinue }
    $apk = Publish $apk
    "Android: $apk ({0:N0} MB)" -f ((Get-Item $apk).Length / 1MB)
}

if ($WiiU) {
    $wuhb = "$WiiUBuild\MultiverseRevival.wuhb"
    if (-not (Test-Path $wuhb)) { throw "No $wuhb (run python tools\build_wiiu.py)" }
    $zipPath = "$work\MultiverseRevival-$tag-WiiU.zip"
    if (Test-Path $zipPath) { Remove-Item $zipPath }
    $zip = [System.IO.Compression.ZipFile]::Open($zipPath, 'Create')
    try {
        Add-ZipFile $zip $wuhb 'wiiu/apps/MultiverseRevival.wuhb'
        if (Test-Path $readme) { Add-ZipFile $zip $readme 'README.txt' }
        # Beta 5: all data in ONE MultiverseRevival.pak (engine/platform/Vfs.cpp mountSelf, __WIIU__), like the 3DS (CLAUDE.md
        # rule 1): ~20k loose files on the SD card are slow to stat / open one by one. Paths in the pak are relative to
        # wiiu/apps/multiverse/ (data_folders.txt, Data/..., Ours/..., TitleLogo.png, EditorCard.png, gamecontrollerdb.txt).
        $wdir = if ($StageDir) { $StageDir } else { "$repo\build\wiiu" }
        New-Item -ItemType Directory -Force $wdir | Out-Null
        $list = "$wdir\data_folders.txt"
        # -Base: keep the "# packs-fill" marker, or make_pack stops on the Data folders that only Theme Packs bring.
        $fill = if ($Base) { @('# packs-fill: the Data folders below come from installed Theme Packs; missing ones are skipped.') } else { @() }
        (@('# Game data folders, newest first (Wii U: inside MultiverseRevival.pak).') + $fill + $folders) -join "`n" |
            Set-Content -Encoding ascii -NoNewline $list
        $empty = "$wdir\empty.bin"
        [IO.File]::WriteAllBytes($empty, [byte[]]@())
        $pak = "$wdir\MultiverseRevival.pak"
        python -I "$repo\tools\make_pack.py" --exe $empty --src $PlayFolder --list $list --ours $oursDir --out $pak @excludeArgs
        if ($LASTEXITCODE) { throw 'make_pack (Wii U) failed' }
        $addonPaks = New-AddonPaks $wdir $PlayFolder $list
        # newlib on the Wii U's 32-bit CPU seeks with a 32-bit offset: a pak of 2 GB or more would not read past that point.
        foreach ($p in @($pak) + $addonPaks) {
            if ((Get-Item $p).Length -ge 2GB) { throw "Wii U pak $p is $([int]((Get-Item $p).Length / 1MB)) MB: it must stay under 2048 MB" }
        }
        Add-ZipFile $zip $pak 'wiiu/apps/multiverse/MultiverseRevival.pak'
        foreach ($p in $addonPaks) { Add-ZipFile $zip $p "wiiu/apps/multiverse/$(Split-Path $p -Leaf)" }
    } finally { $zip.Dispose() }
    Remove-Item (@($pak, $empty) + $addonPaks) -ErrorAction SilentlyContinue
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
    python -I "$repo\tools\make_3ds_data.py" --folder $stage --play-folder $PlayFolder --ours $oursDir --cache "$N3dsBuild\shrunk"
    if ($LASTEXITCODE) { throw 'make_3ds_data failed' }
    # 3DS: Unifont only (Noto CJK is ~20 MB a weight; the 3DS has 64 / 128 MB in all).
    $noto = "$stage\3ds\MultiverseRevival\Ours\Resources\Font\Noto"
    if (Test-Path $noto) { Remove-Item $noto -Recurse -Force }
    $empty = "$N3dsBuild\empty.bin"
    New-Item -ItemType File -Force $empty | Out-Null
    $pak = "$N3dsBuild\MultiverseRevival.pak"
    python -I "$repo\tools\make_pack.py" --exe $empty --src "$stage\3ds\MultiverseRevival" --ours "$stage\3ds\MultiverseRevival\Ours" --out $pak @excludeArgs
    if ($LASTEXITCODE) { throw 'make_pack (3DS) failed' }
    # Add-ons: one more file each next to the main pak (CLAUDE.md rule 1: the main data stays one file, still no loose files).
    $addonPaks = New-AddonPaks $N3dsBuild "$stage\3ds\MultiverseRevival" $null
    $zipPath = "$work\MultiverseRevival-$tag-3DS.zip"
    if (Test-Path $zipPath) { Remove-Item $zipPath }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [IO.Compression.ZipFile]::Open($zipPath, 'Create')
    try {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $tdsx, '3ds/MultiverseRevival/MultiverseRevival.3dsx', 'Optimal') | Out-Null
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $pak,  '3ds/MultiverseRevival/MultiverseRevival.pak',  'NoCompression') | Out-Null
        foreach ($p in $addonPaks) {
            [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $p, "3ds/MultiverseRevival/$(Split-Path $p -Leaf)", 'NoCompression') | Out-Null
        }
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $cia,  'cias/MultiverseRevival.cia',                   'Optimal') | Out-Null
        if (Test-Path $readme) { [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $readme, 'README.txt', 'Optimal') | Out-Null }
    } finally { $zip.Dispose() }
    $zipPath = Publish $zipPath
    "3DS: $zipPath ({0:N0} MB)" -f ((Get-Item $zipPath).Length / 1MB)
}

if ($Wii) {
    # Wii (Homebrew Channel): boot.dol + meta.xml + icon.png from tools/build_wii.py, and ALL the data in one
    # MultiverseRevival.pak (CLAUDE.md rule 1: never loose files; libfat on SD / USB is as slow per file as the 3DS).
    $app = "$WiiBuild\apps\MultiverseRevival"
    foreach ($f in 'boot.dol', 'meta.xml', 'icon.png') {
        if (-not (Test-Path "$app\$f")) { throw "No $app\$f (run tools\build_lock.ps1 python -I tools\build_wii.py)" }
    }
    $stage = "$WiiBuild\stage"
    if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
    # Same layout tool as the 3DS (no @2x partners), with the Wii's 1024x1024 texture limit and its own shrink cache.
    python -I "$repo\tools\make_3ds_data.py" --folder $stage --play-folder $PlayFolder --ours $oursDir `
        --cache "$WiiBuild\shrunk" --max 1024x1024 --app apps/MultiverseRevival
    if ($LASTEXITCODE) { throw 'make_3ds_data (Wii) failed' }
    # Wii: Unifont only (88 MB of RAM in all).
    $noto = "$stage\apps\MultiverseRevival\Ours\Resources\Font\Noto"
    if (Test-Path $noto) { Remove-Item $noto -Recurse -Force }
    $empty = "$WiiBuild\empty.bin"
    New-Item -ItemType File -Force $empty | Out-Null
    $pak = "$WiiBuild\MultiverseRevival.pak"
    python -I "$repo\tools\make_pack.py" --exe $empty --src "$stage\apps\MultiverseRevival" --ours "$stage\apps\MultiverseRevival\Ours" --out $pak
    if ($LASTEXITCODE) { throw 'make_pack (Wii) failed' }
    Remove-Item $stage -Recurse -Force
    $zipPath = "$work\MultiverseRevival-$tag-Wii.zip"
    if (Test-Path $zipPath) { Remove-Item $zipPath }
    $zip = [IO.Compression.ZipFile]::Open($zipPath, 'Create')
    try {
        foreach ($f in 'boot.dol', 'meta.xml', 'icon.png') {
            [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, "$app\$f", "apps/MultiverseRevival/$f", 'Optimal') | Out-Null
        }
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $pak, 'apps/MultiverseRevival/MultiverseRevival.pak', 'NoCompression') | Out-Null
        if (Test-Path $readme) { [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $readme, 'README.txt', 'Optimal') | Out-Null }
    } finally { $zip.Dispose() }
    $zipPath = Publish $zipPath
    "Wii: $zipPath ({0:N0} MB)" -f ((Get-Item $zipPath).Length / 1MB)
}

# Beta 7 base release (GitHub Releases: one release per version, every platform attached): no Nintendo-derived file in any
# base package (path, type, name and content check incl. look-alike pictures and sound fingerprints, tools/check_base_release.py), every file under 2 GB, and SHA256SUMS.txt beside them.
# A failure stops here: nothing is published by this script (the coordinator creates the release by hand).
if ($Base) {
    $outs = @(foreach ($d in @($OutDir, $SpareOutDir)) {
        if (Test-Path $d) { Get-ChildItem $d -File | Where-Object { $_.Name -like "MultiverseRevival-$tag-*" } | ForEach-Object { $_.FullName } }
    })
    if (-not $outs) { throw 'No base release files to check' }
    $sums = "$OutDir\SHA256SUMS.txt"
    if (Test-Path $sums) { throw "$sums already exists (nothing is ever overwritten)" }
    if (-not $BaseRefs) {
        $mainRepo = Split-Path (git -C $repo rev-parse --path-format=absolute --git-common-dir) -Parent  # recovery\ is not in worktrees
        $BaseRefs = @("$mainRepo\recovery\data\v5.22", "$mainRepo\recovery\data\v7.8",
                      "$env:USERPROFILE\Documents\Mario Multiverse Archive\Themes", 'E:\mvr_theme_packs\packs')
    }
    $refArgs = @(foreach ($r in $BaseRefs) { '--ref'; $r })
    python -I "$repo\tools\check_base_release.py" --play $originalPlay @refArgs --cache "$env:TEMP\mvr_base_check_cache.json" --sums $sums @outs | Out-Host
    if ($LASTEXITCODE) { throw 'Base release check FAILED: original (Nintendo-derived) data in a base package; see the list above' }
    "Base release ready for GitHub: $($outs.Count) file(s) + $sums"
}
