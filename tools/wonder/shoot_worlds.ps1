# Dev: one in-game shot per Wonder world (sample stage) + a contact sheet. Usage: shoot_worlds.ps1 [Theme ...]
param([string[]]$Themes = @("Overworld","Mushroom","Forest","Beach","Underground","Desert","DesertCave","Castle","AirShip","GhostHouse","Volcano","Snow","Mountain","IceCave","Underwater","Sewer","SkyLand","Autumn","Tower"))
$Themes = @($Themes | % { $_ -split "," })   # -File passes "A,B" as one string
$D = "$env:USERPROFILE\Downloads\Multiverse Revival\Data"
$out = Join-Path (Split-Path $PSScriptRoot -Parent | Split-Path -Parent) "shots_b55\worlds"
New-Item -ItemType Directory -Force $out | Out-Null
$env:MVR_SHOT_SAMPLE = "Wonder"; $env:MVR_SHOT_TICKS = "10"; $env:MVR_SHOT_AT = "10"; $env:MVR_B3_TIMING = "1"; $env:MVR_SHOT_WARM = "1"
$exe = Join-Path (Split-Path $PSScriptRoot -Parent | Split-Path -Parent) "build\MultiverseRevival.exe"
foreach ($t in $Themes) {
    $env:MVR_SHOT_THEME = $t
    Remove-Item "$out\shot_10.bmp" -ErrorAction SilentlyContinue
    $log = & $exe "$D\Wonder" "$D\v7.8" --snapshot $out 2>&1 | Select-String "Backdrop3D" | Select -Last 1
    Copy-Item "$out\shot_10.bmp" "$out\$t.bmp" -Force
    "$t : $log"
}
