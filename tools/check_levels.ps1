# Community level check: one command for a new download.
#   tools\check_levels.ps1 <file or folder> [more files / folders] [-Out C:\mvr_tmp\levelcheck] [-Timeout 90] [-BotTimeout 180] [-NoBot]
# Each .sfmb_map / .map goes through (a) load: errors, objects the game does not know / has not built, missing art and sounds,
# a short auto-play (tests/level_check.cpp); (b) snapshots of the start and three pans, saved under <Out>\<level>\;
# (c) the bot runner for clearability (tests/beat_bot.cpp, 3 attempts, no repair search), with a timeout per step so one hang
# or crash only costs that level. Output: <Out>\results.json, <Out>\levelcheck.md and <Out>\contact_odd.png (a contact sheet
# of everything odd), via tools\levelcheck_report.py.
# It READS your level files only: they are copied into <Out>\stage first, nothing in your folders is changed, moved or deleted.
# Needs the tools built: build\mvr_level_check.exe and build\mvr_beat_bot.exe (cmake --build build --target mvr_level_check mvr_beat_bot,
# through tools\build_lock.ps1).
[CmdletBinding(PositionalBinding = $false)]
param(
    [Parameter(Mandatory, Position = 0, ValueFromRemainingArguments = $true)][string[]]$Path,
    [string]$Out = 'C:\mvr_tmp\levelcheck',
    [int]$Timeout = 90,
    [int]$BotTimeout = 180,
    [switch]$NoBot,
    [string]$Report = ''
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$build = Join-Path $root 'build'
$checker = Join-Path $build 'mvr_level_check.exe'
$bot = Join-Path $build 'mvr_beat_bot.exe'
if (-not (Test-Path $checker)) { throw "build the checker first: $checker is missing (cmake --build build --target mvr_level_check mvr_beat_bot)" }
$env:SDL_AUDIODRIVER = 'dummy'   # silent

# Data folders: the play copy's data_folders.txt (paths relative to that file), else the repo's recovery data
$dirs = @()
$list = Join-Path $env:USERPROFILE 'Downloads\Multiverse Revival\data_folders.txt'
if (Test-Path $list) {
    $base = Split-Path $list -Parent
    foreach ($l in Get-Content $list) { $l = $l.Trim(); if ($l -and -not $l.StartsWith('#')) { $d = Join-Path $base $l; if (Test-Path $d) { $dirs += $d } } }
}
if ($dirs.Count -eq 0) { foreach ($d in 'recovery\data\v7.8', 'recovery\data\v5.22') { $p = Join-Path $root $d; if (Test-Path $p) { $dirs += $p } } }
if ($dirs.Count -eq 0) { throw 'no game data folders found (data_folders.txt)' }

# The level files
$files = @()
foreach ($p in $Path) {
    if (Test-Path $p -PathType Container) { $files += Get-ChildItem $p -Recurse -File -Include *.sfmb_map, *.map | Where-Object { $_.Name -notmatch '^editor_ui' } }
    elseif (Test-Path $p) { $files += Get-Item $p }
    else { Write-Warning "not found: $p" }
}
if ($files.Count -eq 0) { throw 'no level files found' }
New-Item -ItemType Directory -Force $Out | Out-Null
$stageRoot = Join-Path $Out 'stage'
function Safe([string]$s) { ($s -replace '[^A-Za-z0-9_\-]', '_') }

function Run-Timed([string]$exe, [string[]]$argList, [int]$seconds) {
    $p = Start-Process -FilePath $exe -ArgumentList $argList -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $Out 'last_stdout.txt') -RedirectStandardError (Join-Path $Out 'last_stderr.txt')
    $null = $p.Handle
    if (-not $p.WaitForExit($seconds * 1000)) { try { $p.Kill() } catch {}; return @{ timedOut = $true; code = $null } }
    return @{ timedOut = $false; code = $p.ExitCode }
}

$results = @()
$n = 0
foreach ($f in $files) {
    $n++
    $slug = Safe ([IO.Path]::GetFileNameWithoutExtension($f.Name))
    $dir = Join-Path $Out $slug
    New-Item -ItemType Directory -Force $dir | Out-Null
    $stage = Join-Path $stageRoot "$slug\Resources\Map"
    New-Item -ItemType Directory -Force $stage | Out-Null
    $copy = Join-Path $stage $f.Name
    Copy-Item -LiteralPath $f.FullName -Destination $copy -Force      # our copy; the original is never touched
    Write-Host "[$n/$($files.Count)] $($f.Name)"
    $t0 = Get-Date
    $row = [ordered]@{ file = $f.Name; source = $f.FullName; crash = $false; crashCode = $null; timedOut = $false; bot = $null }
    $json = Join-Path $dir 'result.json'
    Remove-Item $json -ErrorAction SilentlyContinue
    $r = Run-Timed $checker (@("`"$json`"", "`"$dir`"") + ($dirs | ForEach-Object { "`"$_`"" }) + @('--file', "`"$copy`"", '--src', "`"$root`"")) $Timeout
    $row.timedOut = $r.timedOut
    if (-not $r.timedOut -and $r.code -ne 0) { $row.crash = $true; $row.crashCode = $r.code }
    if (Test-Path $json) { $res = Get-Content $json -Raw | ConvertFrom-Json; foreach ($k in $res.PSObject.Properties.Name) { $row[$k] = $res.$k } }
    else { $row.loadOk = $false; $row.error = 'no result (crashed before writing)' }
    $row.shotsDir = $dir

    if (-not $NoBot -and (Test-Path $bot) -and $row.loadOk) {
        $botOut = Join-Path $dir 'bot'
        New-Item -ItemType Directory -Force $botOut | Out-Null
        $rb = Run-Timed $bot (@("`"$botOut`"") + ($dirs | ForEach-Object { "`"$_`"" }) + @('--file', "`"$copy`"", '--attempts', '3', '--repair', '0', '--ticks', '5400')) $BotTimeout
        $md = Join-Path $botOut 'beat_bot.md'
        if ($rb.timedOut) { $row.bot = @{ status = 'TIMEOUT'; detail = "no result within $BotTimeout s" } }
        elseif ($rb.code -ne 0) { $row.bot = @{ status = 'CRASH'; detail = "exit code $($rb.code)" } }
        elseif (Test-Path $md) {
            $line = Get-Content $md | Where-Object { $_ -match '^\| ' -and $_ -notmatch '^\| folder' -and $_ -notmatch '^\|---' } | Select-Object -First 1
            if ($line) { $c = $line.Split('|') | ForEach-Object { $_.Trim() }; $row.bot = @{ status = $c[3]; detail = $c[7]; ticks = $c[5]; progress = $c[6] } }
            else { $row.bot = @{ status = 'NO_ROW'; detail = '' } }
        }
    }
    $row.seconds = [int]((Get-Date) - $t0).TotalSeconds
    $results += [pscustomobject]$row
}
$results | ConvertTo-Json -Depth 8 | Set-Content (Join-Path $Out 'results.json') -Encoding UTF8
$py = Get-Command python -ErrorAction SilentlyContinue
if ($py) {
    $args2 = @('-I', (Join-Path $PSScriptRoot 'levelcheck_report.py'), $Out)
    if ($Report) { $args2 += @('--copy', $Report) }
    & python @args2
} else { Write-Warning 'python not found: results.json written, no markdown / contact sheet' }
Write-Host "done: $Out\levelcheck.md"
