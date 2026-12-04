# Release files from the GitHub Actions build (.github/workflows/build.yml) + the LOCAL game data. CI builds code only;
# the data (Nintendo / neoarc assets, data_folders.txt in the play folder) never leaves this PC.
#
#   powershell -ExecutionPolicy Bypass -File tools\package_from_ci.ps1 [-Name beta6] [-RunId <id>] [-Platforms windows,linux,...]
#
# 1. Downloads the run's artifacts (gh run download; default: the newest successful all-platform run, i.e. a tag or a
#    manual "Run workflow") into E:\mvr_release_staging\<Name>\ci.
# 2. Runs the existing packaging on them: tools\make_release.ps1 (Windows, 3DS single-file .pak, Wii, Wii U, Android) and
#    tools\ci\pack_unix.py (Linux, macOS). Finished files land in E:\mvr_release_staging\<Name>.
# Never writes to Downloads\Multiverse Revival Release (copy finished files there by hand once Anthony OKs them) and never
# overwrites: a new -Name each time.
param(
    [string]$Name = "ci-$(Get-Date -Format yyyyMMdd-HHmmss)",
    [string]$RunId = '',
    [string[]]$Platforms = @('windows', 'linux', 'macos', '3ds', 'wii', 'wiiu', 'android'),
    [string]$PlayFolder = "$env:USERPROFILE\Downloads\Multiverse Revival",
    [string]$StagingRoot = 'E:\mvr_release_staging',
    [string]$Repo = 'antonretro/MultiverseRevival',
    [switch]$NoAddonPaks
)
$ErrorActionPreference = 'Stop'
$Platforms = @($Platforms | ForEach-Object { $_ -split ',' } | Where-Object { $_ })  # "-Platforms macos,linux" via -File
$repoDir = Split-Path $PSScriptRoot -Parent
$root = Join-Path $StagingRoot $Name
if ($root.TrimEnd('\', '/') -match 'Multiverse Revival Release') { throw "Refusing to write into the published release folder ($root)." }
if (Test-Path $root) { throw "$root already exists: pick another -Name (nothing is ever overwritten)." }
if (-not (Test-Path "$PlayFolder\data_folders.txt")) { throw "No $PlayFolder\data_folders.txt (the local game data)" }
if (-not (Get-Command gh -ErrorAction SilentlyContinue)) { throw 'GitHub CLI (gh) not found' }

# 1. Which run.
if (-not $RunId) {
    $runs = gh run list -R $Repo --workflow build.yml --status success -L 40 --json databaseId,event,headBranch,displayTitle,createdAt | ConvertFrom-Json
    $run = $runs | Where-Object { $_.event -eq 'workflow_dispatch' -or ($_.event -eq 'push' -and $_.headBranch -match '^(v|release-)') } |
        Select-Object -First 1
    if (-not $run) { throw 'No successful all-platform run found: start one (Actions > Build > Run workflow, or push a v*/release-* tag) or pass -RunId' }
    $RunId = $run.databaseId
    Write-Host "Run $RunId ($($run.event) $($run.headBranch), $($run.createdAt)): $($run.displayTitle)"
}
$ci = Join-Path $root 'ci'
New-Item -ItemType Directory -Force $ci | Out-Null
foreach ($p in $Platforms) {
    gh run download $RunId -R $Repo -n $p -D (Join-Path $ci $p)
    if ($LASTEXITCODE) { Write-Warning "No '$p' artifact in run ${RunId}: skipped"; Remove-Item (Join-Path $ci $p) -Recurse -Force -ErrorAction SilentlyContinue }
}
$has = { param($p) Test-Path (Join-Path $ci $p) }

# 2. Consoles, Windows, Android: the existing release script, pointed at the CI's programs.
$mr = @{ PlayFolder = $PlayFolder; OutDir = $root; SpareOutDir = $root; StageDir = (Join-Path $root 'stage'); NoAddonPaks = $NoAddonPaks }
if (& $has 'windows') { $mr.Windows = $true; $mr.WinBuild = "$ci\windows" }
if (& $has '3ds') { $mr.N3DS = $true; $mr.N3dsBuild = "$ci\3ds" }
if (& $has 'wii') { $mr.Wii = $true; $mr.WiiBuild = "$ci\wii" }
if (& $has 'wiiu') { $mr.WiiU = $true; $mr.WiiUBuild = "$ci\wiiu" }
if (& $has 'android') { $mr.Android = $true; $mr.AndroidLibs = "$ci\android\stage\jniLibs" }
if ($mr.Windows -or $mr.N3DS -or $mr.Wii -or $mr.WiiU -or $mr.Android) {
    & "$PSScriptRoot\make_release.ps1" @mr
} else {
    python -I "$PSScriptRoot\make_readme.py" --out "$root\README.txt" --version (
        ([regex]'MVR_VERSION "([^"]+)"').Match((Get-Content "$repoDir\app\Version.h" -Raw)).Groups[1].Value)
}
Remove-Item (Join-Path $root 'stage') -Recurse -Force -ErrorAction SilentlyContinue

# 3. Linux / macOS. World-language fonts into data\ours first (make_release.ps1 does the same; git-ignored, never committed).
$fontOut = "$repoDir\data\ours\Resources\Font"
if (Test-Path 'E:\mvr_fonts') {
    New-Item -ItemType Directory -Force "$fontOut\Noto" | Out-Null
    foreach ($f in Get-ChildItem 'E:\mvr_fonts' -File) {
        $dest = if ($f.Name -like 'Noto*') { "$fontOut\Noto\$($f.Name)" } else { "$fontOut\$($f.Name)" }
        if (-not (Test-Path $dest) -or (Get-Item $dest).Length -ne $f.Length) { Copy-Item $f.FullName $dest -Force }
    }
}
# Same names as make_release.ps1 as make_release.ps1: MultiverseRevival-<1.0-Beta5>-<Platform>).
$ver = ([regex]'MVR_VERSION "([^"]+)"').Match((Get-Content "$repoDir\app\Version.h" -Raw)).Groups[1].Value
$tag = ($ver -replace 'Beta (\d+)', 'Beta$1') -replace ' ', '-'
# Add-on folders always stay out of the main data; -NoAddonPaks only leaves their own paks out (as in make_release.ps1).
$addonArgs = @('--addon', 'Data/Wonder') + $(if ($NoAddonPaks) { @('--no-addon-paks') } else { @() })
$readmeArgs = if (Test-Path "$root\README.txt") { @('--readme', "$root\README.txt") } else { @() }
if (& $has 'linux') {
    python -I "$PSScriptRoot\ci\pack_unix.py" --kind linux --ci "$ci\linux\MultiverseRevival-linux-x86_64.tar.gz" --play $PlayFolder `
        --ours "$repoDir\data\ours" --out "$root\MultiverseRevival-$tag-Linux.tar.gz" @addonArgs @readmeArgs
    if ($LASTEXITCODE) { throw 'Linux package failed' }
}
if (& $has 'macos') {
    python -I "$PSScriptRoot\ci\pack_unix.py" --kind macos --ci "$ci\macos\MultiverseRevival-macOS.zip" --play $PlayFolder `
        --ours "$repoDir\data\ours" --out "$root\MultiverseRevival-$tag-macOS.zip" @addonArgs @readmeArgs
    if ($LASTEXITCODE) { throw 'macOS package failed' }
}
Write-Host "`nDone: $root"
Get-ChildItem $root -File | ForEach-Object { '{0,-50} {1,8:N0} MB' -f $_.Name, ($_.Length / 1MB) }
