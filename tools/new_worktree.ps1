# Make a build-ready worktree for a session (2026-12-01, Anthony: work on C:, the NVMe SSD; E: is a slow USB drive).
# Usage:  powershell -ExecutionPolicy Bypass -File tools\new_worktree.ps1 <name> <branch> [-Base <commit>] [-NoConfigure]
#   <name>   folder name: C:\mvr\<name> (falls back to E:\mvr_<name> when C: has under 10 GB free)
#   <branch> an existing branch is checked out; a new one is created from -Base (default feature/multiverse-mayhem-animation);
#            "-" makes a detached worktree at -Base (the ship worktree)
# It links recovery\data to the main checkout's (a JUNCTION: remove it only with tools\remove_worktree.ps1) and configures
# build\ with the offline SDL / json sources in C:\mvr\deps (no downloads) and the pkg-config stub.
param(
    [Parameter(Mandatory)][string]$Name,
    [Parameter(Mandatory)][string]$Branch,
    [string]$Base = 'feature/multiverse-mayhem-animation',
    [switch]$NoConfigure
)
$ErrorActionPreference = 'Stop'
$git = 'C:\Program Files\Git\cmd\git.exe'   # never devkitPro's msys git (it rewrites worktree .git pointers)
$main = Split-Path $PSScriptRoot -Parent
$freeC = (Get-PSDrive C).Free
$dir = if ($freeC -ge 10GB) { "C:\mvr\$Name" } else { Write-Host "WARNING: C: has $([int]($freeC/1GB)) GB free: using E:"; "E:\mvr_$Name" }
if (Test-Path $dir) { throw "$dir already exists" }
New-Item -ItemType Directory -Force (Split-Path $dir -Parent) | Out-Null

& $git -C $main show-ref --verify --quiet "refs/heads/$Branch"
if ($Branch -eq '-') { & $git -C $main worktree add --detach $dir $Base }   # detached (the ship worktree)
elseif ($LASTEXITCODE -eq 0) { & $git -C $main worktree add $dir $Branch }
else { & $git -C $main worktree add -b $Branch $dir $Base }
if ($LASTEXITCODE) { throw 'git worktree add failed' }

$data = Join-Path $main 'recovery\data'
if (-not (Get-ChildItem $data -ErrorAction SilentlyContinue)) { throw "main recovery\data is empty or missing: restore it first" }
New-Item -ItemType Directory -Force (Join-Path $dir 'recovery') | Out-Null
New-Item -ItemType Junction -Path (Join-Path $dir 'recovery\data') -Target $data | Out-Null

if (-not $NoConfigure) {
    $env:PATH = "$env:APPDATA\Python\Python312\Scripts;C:\mingw64\bin;$env:PATH"
    $deps = 'C:/mvr/deps'
    $cmakeArgs = @('-S', $dir, '-B', (Join-Path $dir 'build'), '-G', 'Ninja',
        '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_CXX_COMPILER=g++', '-DCMAKE_C_COMPILER=gcc',
        '-DFETCHCONTENT_FULLY_DISCONNECTED=ON',
        "-DFETCHCONTENT_SOURCE_DIR_JSON=$deps/json-src", "-DFETCHCONTENT_SOURCE_DIR_MINIZ=$deps/miniz-src",
        "-DFETCHCONTENT_SOURCE_DIR_SDL2=$deps/sdl2-src", "-DFETCHCONTENT_SOURCE_DIR_SDL2_IMAGE=$deps/sdl2_image-src",
        "-DFETCHCONTENT_SOURCE_DIR_SDL2_MIXER=$deps/sdl2_mixer-src",
        '-DPKG_CONFIG_EXECUTABLE:FILEPATH=C:/mvr_tmp/bin/pkg-config.exe')
    foreach ($need in "$deps/sdl2_mixer-src", 'C:/mvr_tmp/bin/pkg-config.exe') {
        if (-not (Test-Path $need)) { throw "missing $need (copy it from E:\mvr_ship\build\_deps or E:\mvr_tmp\bin)" }
    }
    # cmake runs in this process under the lock: passed through `powershell -File`, "-DX:FILEPATH=..." was parsed as a
    # PowerShell -Param:value switch and configure failed.
    . (Join-Path $main 'tools\build_lock.ps1')
    $lock = Enter-BuildLock $cmakeArgs
    try { & cmake @cmakeArgs; $code = $LASTEXITCODE } finally { Exit-BuildLock $lock }
    if ($code) { throw 'configure failed' }
}
"ready: $dir (branch $Branch). Build: tools\build_lock.ps1 cmake --build `"$dir\build`" -j 6 --target MultiverseRevival <your tests>"
