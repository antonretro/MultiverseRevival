# Level check over a big folder of downloaded levels (the Discord archive: <root>\levels\<thread id>\*.sfmb_map), no bot, no shots.
#   tools\check_archive.ps1 <archive root> [-Out C:\mvr_tmp\archive_check] [-Timeout 60] [-Ticks 300]
# One checker process per level (a crash or hang only costs that level), resumable: a level with a result file is skipped.
# The archive is only READ: each map is copied to <Out>\stage first, the copy is deleted after its run.
# Output: <Out>\json\<thread>__<name>.json (the checker's result + crash/timedOut/seconds); tools\archive_report.py aggregates them.
[CmdletBinding(PositionalBinding = $false)]
param([Parameter(Mandatory, Position = 0)][string]$Root, [string]$Out = 'C:\mvr_tmp\archive_check', [int]$Timeout = 60, [int]$Ticks = 300,
      [switch]$Panorama, [string]$Exe = '')   # -Panorama: only levels with an author picture.png, ticks 0, writes <Out>\pano\<slug>.png (the whole main stage)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$checker = if ($Exe) { $Exe } else { Join-Path $repo 'build\mvr_level_check.exe' }
if (-not (Test-Path $checker)) { throw "build the checker first: $checker" }
$env:SDL_AUDIODRIVER = 'dummy'
$dirs = @()
$list = Join-Path $env:USERPROFILE 'Downloads\Multiverse Revival\data_folders.txt'
$base = Split-Path $list -Parent
foreach ($l in Get-Content $list) { $l = $l.Trim(); if ($l -and -not $l.StartsWith('#')) { $d = Join-Path $base $l; if (Test-Path $d) { $dirs += $d } } }
$jsonDir = Join-Path $Out 'json'; $stage = Join-Path $Out 'stage\Resources\Map'
New-Item -ItemType Directory -Force $jsonDir, $stage | Out-Null
$files = Get-ChildItem (Join-Path $Root 'levels') -Recurse -File -Filter *.sfmb_map
if ($Panorama) { $files = $files | Where-Object { Test-Path (Join-Path $_.Directory.FullName 'picture.png') }; New-Item -ItemType Directory -Force (Join-Path $Out 'pano') | Out-Null }
Write-Host "$($files.Count) maps"
$n = 0
foreach ($f in $files) {
    $n++
    $slug = ($f.Directory.Name + '__' + [IO.Path]::GetFileNameWithoutExtension($f.Name)) -replace '[^A-Za-z0-9_\-]', '_'
    if ($slug.Length -gt 120) { $slug = $slug.Substring(0, 120) }
    $res = Join-Path $jsonDir "$slug.json"
    if (Test-Path $res) { continue }
    Get-ChildItem $stage -File | Remove-Item -Force
    $copy = Join-Path $stage ($slug + '.sfmb_map')
    Copy-Item -LiteralPath $f.FullName -Destination $copy
    $tmp = Join-Path $Out 'tmp.json'; Remove-Item $tmp -ErrorAction SilentlyContinue
    $t0 = Get-Date
    $argl = @("`"$tmp`"", "`"$Out\shots`"") + ($dirs | ForEach-Object { "`"$_`"" }) + @('--file', "`"$copy`"", '--src', "`"$repo`"", '--noshots', '--ticks', $(if ($Panorama) { 0 } else { $Ticks })) + $(if ($Panorama) { @('--panorama', "`"$(Join-Path $Out "pano\$slug.png")`"") } else { @() })
    $p = Start-Process -FilePath $checker -ArgumentList $argl -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $Out 'o.txt') -RedirectStandardError (Join-Path $Out 'e.txt')
    $null = $p.Handle
    try { $p.PriorityClass = 'Idle' } catch {}
    $timedOut = $false; $code = 0
    if (-not $p.WaitForExit($Timeout * 1000)) { try { $p.Kill() } catch {}; $timedOut = $true } else { $code = $p.ExitCode }
    $row = if (Test-Path $tmp) { Get-Content $tmp -Raw | ConvertFrom-Json } else { [pscustomobject]@{ file = $f.Name; loadOk = $false; error = 'no result (crashed before writing)' } }
    $row | Add-Member -NotePropertyName source -NotePropertyValue $f.FullName -Force
    $row | Add-Member -NotePropertyName thread -NotePropertyValue $f.Directory.Name -Force
    $row | Add-Member -NotePropertyName crash -NotePropertyValue ((-not $timedOut) -and $code -ne 0) -Force
    $row | Add-Member -NotePropertyName crashCode -NotePropertyValue $code -Force
    $row | Add-Member -NotePropertyName timedOut -NotePropertyValue $timedOut -Force
    $row | Add-Member -NotePropertyName seconds -NotePropertyValue ([int]((Get-Date) - $t0).TotalSeconds) -Force
    $row | ConvertTo-Json -Depth 8 | Set-Content $res -Encoding UTF8
    Remove-Item $copy -ErrorAction SilentlyContinue
    if ($n % 25 -eq 0) { Write-Host "[$n/$($files.Count)]" }
}
Write-Host 'done'
