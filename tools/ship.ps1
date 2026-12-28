# Build, run every test, refresh both play copies and the backup bundle - one command, short output.
# Usage (project root):  powershell -ExecutionPolicy Bypass -File tools\ship.ps1 [-NoCopy] [-NoBackup] [-Single]
# Prints one line per step; on failure prints only the failing lines and exits 1. Does NOT commit.
# -Single: also make the one-file game (exe + every data folder packed in, tools/make_pack.py) from the Downloads
# play copy, check it (mvr_vfs_check) and write it to Downloads\MultiverseRevival.exe. Never written while it runs.
# -ReleaseCheck: also auto-play every level of every version (tests/release_check.cpp, ~40 min) -> build\release_check\report.md.
param([switch]$NoCopy, [switch]$NoBackup, [switch]$Single, [switch]$ReleaseCheck)
$ErrorActionPreference = 'Continue'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
$git = 'C:\Program Files\Git\cmd\git.exe'
$demo = "$env:USERPROFILE\Downloads\SFMB-DEMO2.1"
$v78 = "$root\recovery\data\v7.8"
$v522 = "$root\recovery\data\v5.22"

# ONE play copy (Anthony, 2026-11-25): only a checkout that contains the tip of the main branch may update his play
# copies and Downloads\MultiverseRevival.exe. A worktree that is behind builds a test copy in C:\mvr_test instead, so an older
# build never replaces a newer one.
$mainBranch = 'feature/multiverse-mayhem-animation'
# Compare with origin's tip (fetched now), not the local branch: a session once committed straight onto the main checkout's
# local feature branch, so every ship looked "behind" and never refreshed the play copies (2026-12-01).
& $git fetch -q origin $mainBranch 2>$null
$mainRef = "origin/$mainBranch"
& $git rev-parse -q --verify $mainRef 2>$null | Out-Null
if ($LASTEXITCODE -ne 0) { $mainRef = $mainBranch }
& $git merge-base --is-ancestor $mainRef HEAD 2>$null
$isCurrent = ($LASTEXITCODE -eq 0)
$testDir = "C:\mvr_test\$(Split-Path $root -Leaf)"  # everything on C: (Anthony)
if (-not $isCurrent) { "behind $mainBranch - play copies NOT updated; test copy goes to $testDir"; $NoCopy = $true }

# Only close a copy running from this checkout's build folder (it locks the exe); never Anthony's play copies.
Get-Process MultiverseRevival -ErrorAction SilentlyContinue | Where-Object { $_.Path -like (Join-Path $root 'build\*') } | Stop-Process -ErrorAction SilentlyContinue
. (Join-Path $PSScriptRoot 'build_lock.ps1')
$buildLock = Enter-BuildLock -Exclusive  # both slots: one build at a time across every checkout / worktree (and after AntonCut's)
& python -I "$root/site/tools/gen_objects.py" --status-only | Out-Null  # editor: objects light up as they get built
$out = & "$env:SystemRoot\System32\cmd.exe" /c "$root\build.bat" 2>&1
$errs = $out | Select-String -CaseSensitive -Pattern '(^|[\s:])error:|undefined reference|FAILED' | Select-Object -First 8
if ($LASTEXITCODE -ne 0 -or $errs) { "BUILD FAILED"; $errs | ForEach-Object { $_.Line.Substring(0, [Math]::Min(220, $_.Line.Length)) }; exit 1 }
"build ok"

# The Revival ability cards AbilityCard{Double,Long,Triple}Jump.png are drawn from Demo 2.1 art (Nintendo-derived, git-ignored),
# so a fresh checkout has none: make them into data\ours every ship, before the play copies / single exe take data\ours.
$cardSrc = @("$env:USERPROFILE\Downloads\Multiverse Revival\Data\Demo 2.1", $demo) |
    Where-Object { Test-Path "$_\Resources\Sprite\AbilityFlag.sprite" } | Select-Object -First 1
if ($cardSrc) {
    # Python with Pillow first: without it, warn and carry on (the cards are extras; the rest of the ship still runs).
    $global:LASTEXITCODE = 0
    $havePil = $false
    try { & python -I -c "import PIL" 2>$null; $havePil = $? -and $LASTEXITCODE -eq 0 } catch { $havePil = $false }
    if (-not $havePil) {
        "ability cards: WARNING - python or Pillow (PIL) not found - Double / Long / Triple jump cards not made"
    } else {
        $global:LASTEXITCODE = 0
        $res = & python -I "$root\tools\make_ability_cards.py" $cardSrc - "$root\data\ours\Resources\Sprite" 2>&1
        $made = @('DoubleJump', 'LongJump', 'TripleJump' | Where-Object { Test-Path "$root\data\ours\Resources\Sprite\AbilityCard$_.png" }).Count
        if ($LASTEXITCODE -ne 0 -or $made -ne 3) { "ABILITY CARDS FAILED"; $res | Select-Object -Last 4; exit 1 }
        "ability cards ok"
    }
} else { "ability cards: no Demo 2.1 data (Resources\Sprite\AbilityFlag.sprite) - Double / Long / Triple jump cards not made" }

# Tests write to fixed folders under TEMP (mvr_online_test, mvr_costume_test, ...). Every session's build_lock points TEMP
# at the same E:\mvr_tmp, so a test run in another worktree at the same time clobbered ours (random FAILs, 2026-11-30).
# Give this run its own TEMP; removed afterwards.
$testTemp = Join-Path ([IO.Path]::GetTempPath()) "ship_tests_$PID"
New-Item -ItemType Directory -Force $testTemp | Out-Null
$oldTemp = $env:TEMP; $oldTmp = $env:TMP
$env:TEMP = $testTemp; $env:TMP = $testTemp
$oldAudio = $env:SDL_AUDIODRIVER; $env:SDL_AUDIODRIVER = 'dummy'   # tests are silent (Anthony, 2026-12-01)

$fail = 0
# Skipped (with the reason): a test's own harness bug, never a game failure. Remove the entry once it is fixed.
$skipTests = @{}
foreach ($exe in Get-ChildItem "$root\build" -Filter 'mvr_*tests.exe') {
    if ($skipTests.ContainsKey($exe.BaseName)) { "SKIP $($exe.BaseName): $($skipTests[$exe.BaseName])"; continue }
    $args2 = @()
    if ($exe.Name -match 'editor|ability|audio|level_names|level_writer|levelcode|levels|costume|playmodes|batch1|batch2|batch3|platforms|smooth|noteblock|mario_anim|door|clear|emerge|level_text|theme_fallback|goal_flow|track_tests|contact|determinism|spawn|standin|enemy_block|palette_roundtrip') { $args2 = @($demo, $v522) }
    if ($exe.Name -match 'tutorial') { $args2 = @("$root\data\ours", $demo, $v522) }
    if ($exe.Name -match 'adventure') { $args2 = @("$root\data\ours", "$demo\Resources\Sprite") }
    # HUD sheets per style live in the 2019 GameThemes (the play copy's Data\Classic 2019); output stays in build\.
    if ($exe.Name -match 'hud_style') { $args2 = @($demo, "$env:USERPROFILE\Downloads\Multiverse Revival\Data\Classic 2019", '--out', "$root\build") }
    $res = & $exe.FullName @args2 2>&1
    if ($LASTEXITCODE -ne 0) {  # one retry: a crash that does not repeat is reported as FLAKY (to be fixed), not a red ship
        $first = $LASTEXITCODE
        $res = & $exe.FullName @args2 2>&1
        if ($LASTEXITCODE -eq 0) { "FLAKY $($exe.BaseName) (exit $first, passed on retry): needs a fix" }
    }
    if ($LASTEXITCODE -ne 0) {
        $fail++; "FAIL $($exe.BaseName) (exit $LASTEXITCODE)"
        $lines = @($res | Select-String 'FAIL' | Select-Object -First 4 | ForEach-Object { $_.Line })
        if (-not $lines) { $lines = @($res | Select-Object -Last 3 | ForEach-Object { "$_" }) }  # a crash prints no FAIL line
        $lines | ForEach-Object { "  $_" }
    }
}
$env:TEMP = $oldTemp; $env:TMP = $oldTmp; $env:SDL_AUDIODRIVER = $oldAudio
Remove-Item -Recurse -Force $testTemp -ErrorAction SilentlyContinue
# A build_lock -Priority set for this ship ends with it (a forgotten one blocked every other build for 20 min, 2026-11-30).
$prio = Get-BuildPriority
if ($prio -and (Test-IsPriorityCheckout $prio)) { Remove-Item $script:PriorityFile -Force -ErrorAction SilentlyContinue; "build lock: priority for $prio cleared" }
if ($fail) { "$fail test exe(s) failed"; exit 1 }
"tests ok"
Exit-BuildLock $buildLock; $buildLock = $null

if (-not $NoCopy) {
    foreach ($d in "$root\dist\Multiverse Revival", "$env:USERPROFILE\Downloads\Multiverse Revival") {
        if (Test-Path $d) {
            # Anthony (2026-11-30): always overwrite MultiverseRevival.exe itself, no -New.exe copy. If his game is open the
            # exe is locked for writing, but Windows still lets a running exe be renamed: move it aside (the open game keeps
            # running from it) and put the new build in its place, so his next launch is the new version. Never close his game.
            Get-ChildItem $d -Filter "MultiverseRevival.running-*.exe" -ErrorAction SilentlyContinue |
                ForEach-Object { Remove-Item $_.FullName -Force -ErrorAction SilentlyContinue }  # old ones whose game has closed
            Remove-Item "$d\MultiverseRevival-New.exe" -Force -ErrorAction SilentlyContinue      # from the old -New.exe way
            try { Copy-Item "$root\build\MultiverseRevival.exe" $d -Force -ErrorAction Stop }
            catch {
                try {
                    $aside = "MultiverseRevival.running-$(Get-Date -Format yyyyMMddHHmmss).exe"
                    Rename-Item "$d\MultiverseRevival.exe" $aside -ErrorAction Stop
                    Copy-Item "$root\build\MultiverseRevival.exe" $d -Force -ErrorAction Stop
                    "game is open: MultiverseRevival.exe replaced (the open game keeps running; restart it for the new version)"
                } catch { "game is open and the exe could not be moved aside: NOT copied to $d; ship again after closing the game" }
            }
            New-Item -ItemType Directory -Force "$d\Ours" | Out-Null
            Copy-Item "$root\data\ours\*" "$d\Ours" -Recurse -Force  # our own costumes (Paintra)
            # World-language fonts (OFL, not in git): from E:\mvr_fonts into the play copy, Noto in Resources\Font\Noto.
            if (Test-Path 'E:\mvr_fonts') {
                New-Item -ItemType Directory -Force "$d\Ours\Resources\Font\Noto" | Out-Null
                foreach ($f in Get-ChildItem 'E:\mvr_fonts' -File) {
                    $dest = if ($f.Name -like 'Noto*') { "$d\Ours\Resources\Font\Noto\$($f.Name)" } else { "$d\Ours\Resources\Font\$($f.Name)" }
                    if (-not (Test-Path $dest) -or (Get-Item $dest).Length -ne $f.Length) { Copy-Item $f.FullName $dest -Force }
                }
            }
        }
    }
    "play copies updated"
}
if ($Single) {
    $play = "$env:USERPROFILE\Downloads\Multiverse Revival"
    $one = "$env:USERPROFILE\Downloads\MultiverseRevival.exe"
    if (-not $isCurrent) { New-Item -ItemType Directory -Force $testDir | Out-Null; $one = "$testDir\MultiverseRevival.exe" }
    $tmp = "$root\build\MultiverseRevival_single.exe"
    $res = & python -I "$root\tools\make_pack.py" --exe "$root\build\MultiverseRevival.exe" --src $play --ours "$root\data\ours" --out $tmp 2>&1
    if ($LASTEXITCODE -ne 0) { "PACK FAILED"; $res | Select-Object -Last 4; exit 1 }
    $chk = & "$root\build\mvr_vfs_check.exe" $tmp 2>&1
    if ($LASTEXITCODE -ne 0) { "SINGLE CHECK FAILED"; $chk | Select-String 'FAIL' | Select-Object -First 6 | ForEach-Object { "  $($_.Line)" }; exit 1 }
    $running = Get-Process MultiverseRevival -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $one }
    if ($running) { "single exe built ($tmp) but $one is running - not replaced" }
    else { Move-Item $tmp $one -Force; "single exe: $one ($([math]::Round((Get-Item $one).Length / 1MB)) MB)" }
}
if ($ReleaseCheck) {
    $res = & "$root\build\mvr_release_check.exe" "$root\build\release_check" $demo $v78 $v522 2>&1
    $code = $LASTEXITCODE
    $res | Select-Object -Last 2
    if ($code -ne 0) { "RELEASE CHECK: crashes / hangs found - see build\release_check\report.md"; exit 1 }
    "release check ok (build\release_check\report.md)"
}
if (-not $NoBackup) {
    & $git bundle create "D:\02 Game Development\Backups\MultiverseRevival.bundle" --all 2>&1 | Out-Null
    "backup ok"
}
exit 0
