# Pad-only walk through every screen (Beta 5 "fully pad-navigable" check), on an SDL virtual controller through the
# game's real input path (game/screens/PadScript.h). Runs tests\padwalk\*.txt in order from a FRESH config (the first
# script walks the first-run flow), prints each script's log and a total. Screens it shot: tests\padwalk\*.bmp (they hold
# original art: never commit them).
# Usage:  powershell -ExecutionPolicy Bypass -File tools\padwalk.ps1 [-Exe build\MultiverseRevival.exe] [-Data <dir> ...]
param(
    [string]$Exe = 'build\MultiverseRevival.exe',
    [string[]]$Data = @("$env:USERPROFILE\Downloads\SFMB-DEMO2.1", 'recovery\data\v5.22')
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
$exeDir = Split-Path (Resolve-Path $Exe) -Parent
$cfg = Join-Path $exeDir 'config.json'
if (Test-Path $cfg) { Move-Item $cfg "$cfg.padwalk-backup" -Force; Write-Host "config.json set aside (restored at the end)" }
$env:SDL_AUDIODRIVER = 'dummy'  # silent
$failed = 0
try {
    foreach ($script in Get-ChildItem (Join-Path $root 'tests\padwalk') -Filter *.txt | Sort-Object Name) {
        Write-Host "=== $($script.Name)"
        $argList = @($Data | ForEach-Object { "`"$_`"" }) + @('--pad-script', "`"$($script.FullName)`"")
        $p = Start-Process -FilePath $Exe -ArgumentList $argList -PassThru
        if (-not $p.WaitForExit(300000)) { $p.Kill(); Write-Host "  TIMEOUT"; $failed++ }
        $log = Get-Content "$($script.FullName).log"
        $log | Where-Object { $_ -cmatch 'FAIL|ok |pad script:|^--' } | ForEach-Object { Write-Host "  $_" }
        if (@($log | Select-String -CaseSensitive '  FAIL ').Count -gt 0) { $failed++ }
    }
} finally {
    Remove-Item $cfg -ErrorAction SilentlyContinue
    if (Test-Path "$cfg.padwalk-backup") { Move-Item "$cfg.padwalk-backup" $cfg -Force }
}
if ($failed) { Write-Host "pad walk: $failed script(s) with failures"; exit 1 }
Write-Host "pad walk: every script passed"
