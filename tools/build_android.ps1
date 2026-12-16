# Builds the Android TV APK of Multiverse Revival: libmain.so for armeabi-v7a + arm64-v8a (NDK + CMake + Ninja),
# the data pack (tools/make_pack.py, stored uncompressed in the APK's assets), the TV banner/icons, then gradle.
# Output: a new C:\mvr_tmp\release_staging\android-<time>\MultiverseRevival.apk (or -Out; never overwritten). Optional: -Install (adb install -r + launch on the box).
#
#   powershell -ExecutionPolicy Bypass -File tools\build_android.ps1 [-SkipPack] [-Install] [-Abis arm64-v8a] [-Release] [-NoHd]
# Default: arm64-v8a only, HD (@2x) pictures kept, PNGs recompressed losslessly.
# -Release: sign with the release key from -KeyProps (outside the repo, never committed) and name the build after
# app/Version.h's MVR_VERSION. Without it the APK is signed with the debug key.
param(
    [string]$PlayFolder = "$env:USERPROFILE\Downloads\Multiverse Revival",
    [string[]]$DataFolders = @('Data/Demo 2.1', 'Data/v7.8', 'Data/Classic 2019'),
    # arm64 only (Beta 5): nearly every phone, handheld and TV box since about 2017 is 64-bit; -Abis armeabi-v7a,arm64-v8a
    # builds both for an old 32-bit box.
    [string[]]$Abis = @('arm64-v8a'),
    # A new staging folder each run; never the published "Multiverse Revival Release" folder, never an existing file.
    [string]$Out = "C:\mvr_tmp\release_staging\android-$(Get-Date -Format yyyyMMdd-HHmmss)\MultiverseRevival.apk",
    [switch]$SkipPack,
    [switch]$Install,
    [switch]$Release,
    [string]$KeyProps = "$env:USERPROFILE\.multiverse-release\keystore.properties",
    # Big intermediates (pack, CMake, gradle output, temp) go here; default build\android in the repo.
    [string]$StageDir = '',
    # Add-on packs (Beta 5, engine/platform/Vfs.h): these data folders stay out of mvr.pack; each becomes an
    # mvr.<Name>.pack asset named in assets/mvr_addons.txt. -NoAddonPaks leaves them out (1.0+ "bring your own copy").
    [string[]]$AddonFolders = @(),
    [switch]$NoAddonPaks,
    # Opt-in: leave the @2x HD pictures out of the pack (about 190 MB smaller). Off by default: TV boxes run at 1080p / 4K,
    # where the HD styles matter (Beta 5 decision).
    [switch]$NoHd,
    # Already-built native code (tools/package_from_ci.ps1: the CI's jniLibs\<abi>\libmain.so): skips step 1.
    [string]$PrebuiltLibs = '',
    # The Ours folder to pack (make_release.ps1 -Base: the base game's own copy). Default: the repo's data\ours.
    [string]$OursDir = ''
)
$ErrorActionPreference = 'Stop'
# Safety (2026-12-01): stop before building if the APK would land in the published release folder or replace a file.
if ((Split-Path $Out -Parent).TrimEnd('\', '/') -match '[\\/]Multiverse Revival Release$') {
    throw "Refusing to write into the published release folder ($Out). Use a staging -Out and copy by hand."
}
if (Test-Path $Out) { throw "$Out already exists: pick another -Out (nothing is ever overwritten)." }
New-Item -ItemType Directory -Force (Split-Path $Out -Parent) | Out-Null
$repo = Split-Path $PSScriptRoot -Parent
if (-not $OursDir) { $OursDir = "$repo\data\ours" }
$sdk = "$env:LOCALAPPDATA\Android\Sdk"
$ndk = Get-ChildItem "$sdk\ndk" -Directory | Sort-Object Name -Descending | Select-Object -First 1
if (-not $ndk) { throw "No NDK in $sdk\ndk" }
$env:PATH = "$env:APPDATA\Python\Python312\Scripts;$env:PATH"  # pip cmake + ninja
$stage = if ($StageDir) { $StageDir } else { Join-Path $repo 'build\android' }
$gradleOut = if ($StageDir) { Join-Path $StageDir 'gradle-out' } else { Join-Path $repo 'platform\android\app\build' }
if ($StageDir) {
    $tmp = Join-Path $StageDir 'tmp'
    New-Item -ItemType Directory -Force $tmp | Out-Null
    $env:TEMP = $tmp; $env:TMP = $tmp
    $env:GRADLE_OPTS = "-Djava.io.tmpdir=$($tmp -replace '\\', '/')"
}
New-Item -ItemType Directory -Force "$stage\assets", "$stage\jniLibs" | Out-Null

# 1. Native code, one CMake build folder per ABI (or the CI's, -PrebuiltLibs).
if ($PrebuiltLibs) {
    foreach ($abi in $Abis) {
        New-Item -ItemType Directory -Force "$stage\jniLibs\$abi" | Out-Null
        Copy-Item "$PrebuiltLibs\$abi\libmain.so" "$stage\jniLibs\$abi\libmain.so" -Force
    }
}
foreach ($abi in $(if ($PrebuiltLibs) { @() } else { $Abis })) {
    $bd = "$stage\cmake-$abi"
    cmake -S $repo -B $bd -G Ninja -DCMAKE_BUILD_TYPE=Release `
        "-DCMAKE_TOOLCHAIN_FILE=$($ndk.FullName)\build\cmake\android.toolchain.cmake" `
        "-DANDROID_ABI=$abi" -DANDROID_PLATFORM=21 -DANDROID_STL=c++_static
    if ($LASTEXITCODE) { throw "cmake configure failed ($abi)" }
    cmake --build $bd --target MultiverseRevival
    if ($LASTEXITCODE) { throw "build failed ($abi)" }
    New-Item -ItemType Directory -Force "$stage\jniLibs\$abi" | Out-Null
    $strip = Get-ChildItem "$($ndk.FullName)\toolchains\llvm\prebuilt\*\bin\llvm-strip.exe" | Select-Object -First 1
    & $strip.FullName --strip-unneeded -o "$stage\jniLibs\$abi\libmain.so" "$bd\libmain.so"
}
# Drop ABIs that were not asked for this time.
Get-ChildItem "$stage\jniLibs" -Directory | Where-Object { $Abis -notcontains $_.Name } | Remove-Item -Recurse -Force

# 2. Data pack (paths relative to internal storage; read in place from assets/mvr.pack).
if (-not $SkipPack -or -not (Test-Path "$stage\assets\mvr.pack")) {
    $list = "$stage\data_folders.txt"
    (@('# Android pack: data folders, newest first') + $DataFolders) -join "`n" | Set-Content -Encoding ascii $list
    $empty = "$stage\empty.bin"
    [IO.File]::WriteAllBytes($empty, [byte[]]@())
    $addons = @($AddonFolders | ForEach-Object { $_ -replace '\\', '/' } | Where-Object { $DataFolders -contains $_ })
    $excludeArgs = @($addons | ForEach-Object { '--exclude-folder'; $_ })
    # Smaller APK (Beta 5): lossless PNG recompression (pixels checked identical; cached in %LOCALAPPDATA%\mvr_png_cache so
    # only the first pack is slow). -NoHd also leaves out the @2x HD pictures (the game falls back to the normal ones).
    $packArgs = @('--exe', $empty, '--src', $PlayFolder, '--list', $list, '--ours', $OursDir, '--out', "$stage\assets\mvr.pack",
                  '--optimize-png', "$env:LOCALAPPDATA\mvr_png_cache")
    if ($NoHd) { $packArgs += '--no-hd' }
    python -I "$repo\tools\make_pack.py" @packArgs @excludeArgs
    if ($LASTEXITCODE) { throw 'make_pack failed' }
    # Add-on packs: old ones from an earlier run go first, then one asset per add-on folder and the list that names them.
    Remove-Item "$stage\assets\mvr.*.pack", "$stage\assets\mvr_addons.txt" -ErrorAction SilentlyContinue
    if (-not $NoAddonPaks -and $addons.Count) {
        $names = @()
        foreach ($f in $addons) {
            $name = "mvr.$(Split-Path $f -Leaf).pack"
            # Same PNG recompression (and -NoHd) as the main pack; stored uncompressed in the APK like mvr.pack
            # (build.gradle noCompress 'pack' matches mvr.<Name>.pack too).
            $addonArgs = @('--exe', $empty, '--src', $PlayFolder, '--list', $list, '--out', "$stage\assets\$name", '--only-folder', $f,
                           '--optimize-png', "$env:LOCALAPPDATA\mvr_png_cache")
            if ($NoHd) { $addonArgs += '--no-hd' }
            python -I "$repo\tools\make_pack.py" @addonArgs
            if ($LASTEXITCODE) { throw "make_pack (add-on $f) failed" }
            $names += $name
        }
        (@('# Add-on packs mounted over mvr.pack (engine/platform/Vfs.cpp)') + $names) -join "`n" |
            Set-Content -Encoding ascii -NoNewline "$stage\assets\mvr_addons.txt"
    }
}

# 3. TV banner + launcher icons from the title logo (game art: build folder only).
python -I "$repo\tools\android_art.py" --logo "$PlayFolder\TitleLogo.png" --out "$stage\res"
if ($LASTEXITCODE) { throw 'android_art failed' }

# 4. Gradle (cached 8.9 distribution; AGP 8.7.2).
$proj = Join-Path $repo 'platform\android'
"sdk.dir=$($sdk -replace '\\', '/')" | Set-Content -Encoding ascii "$proj\local.properties"
$gradle = Get-ChildItem "$env:USERPROFILE\.gradle\wrapper\dists\gradle-8.9-*\*\gradle-8.9\bin\gradle.bat" | Select-Object -First 1
if (-not $gradle) { throw 'Gradle 8.9 not found in ~/.gradle/wrapper/dists' }
$count = (& "C:\Program Files\Git\cmd\git.exe" -C $repo rev-list --count HEAD).Trim()
$hash = (& "C:\Program Files\Git\cmd\git.exe" -C $repo rev-parse --short HEAD).Trim()
Push-Location $proj
try {
    $gargs = @("-PmvrVersionCode=$count", "-PmvrVersionName=0.1.$count ($hash)")
    if ($Release) {
        if (-not (Test-Path $KeyProps)) { throw "Release key settings not found: $KeyProps" }
        $ver = ([regex]'MVR_VERSION "([^"]+)"').Match((Get-Content "$repo\app\Version.h" -Raw)).Groups[1].Value
        $gargs = @("-PmvrVersionCode=$count", "-PmvrVersionName=$ver (build $count)", "-PmvrKeyProps=$KeyProps")
    }
    if ($StageDir) { $gargs += @("-PmvrStage=$($stage -replace '\\', '/')", "-PmvrBuildDir=$($gradleOut -replace '\\', '/')") }
    & $gradle.FullName --no-daemon -q assembleRelease @gargs
    if ($LASTEXITCODE) { throw 'gradle failed' }
} finally { Pop-Location }
Copy-Item "$gradleOut\outputs\apk\release\app-release.apk" $Out
Write-Host ("APK -> $Out ({0:N0} MB)" -f ((Get-Item $Out).Length / 1MB))

# 5. Optional: install on the TV box and start it.
if ($Install) {
    $adb = "$sdk\platform-tools\adb.exe"
    & $adb install -r $Out
    if ($LASTEXITCODE) { throw 'adb install failed' }
    & $adb shell am start -n com.antonretro.multiverse/.MultiverseActivity
}
