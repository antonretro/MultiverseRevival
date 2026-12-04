# Make the Graphics Pack: every game data file (graphics, music, sounds, themes, levels) in ONE file,
# MultiverseRevival.pak. It is the separate download for people who build the game from source: put it next to
# MultiverseRevival.exe (e.g. build\) and the game finds everything (engine/platform/Vfs.cpp mountSelf, "split build").
# The code repo never holds this data (Nintendo-based art, neoarc's themes and levels): the pak is shared with the game
# builds, not on GitHub.
#
#   powershell -File tools\make_graphics_pack.ps1                       # -> E:\mvr_release_staging\GraphicsPack\
#   powershell -File tools\make_graphics_pack.ps1 -Out D:\somewhere -PlayFolder "C:\...\Multiverse Revival"
param([string]$PlayFolder = "$env:USERPROFILE\Downloads\Multiverse Revival",
      [string]$Out = "E:\mvr_release_staging\GraphicsPack")
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
if (-not (Test-Path "$PlayFolder\data_folders.txt")) { throw "No data_folders.txt in $PlayFolder" }
New-Item -ItemType Directory -Force $Out | Out-Null
$empty = Join-Path $env:TEMP 'mvr_empty.bin'
[IO.File]::WriteAllBytes($empty, [byte[]]@())
$pak = Join-Path $Out 'MultiverseRevival.pak'
python -I "$repo\tools\make_pack.py" --exe $empty --src $PlayFolder --ours "$repo\data\ours" --out $pak
if ($LASTEXITCODE) { throw 'make_pack failed' }
@"
Multiverse Revival - Graphics Pack
==================================
This one file holds all the game's graphics, music, sounds, themes and levels.

How to use it:
  1. Put MultiverseRevival.pak in the SAME folder as MultiverseRevival.exe
     (if you built the game yourself: the build\ folder).
  2. Start the game. That's it.

Updating the game later? Keep this file and just replace the exe.

Original game (c) neoarc. Mario and related characters (c) Nintendo. Fan project, not affiliated with either.
"@ | Set-Content -Encoding utf8 (Join-Path $Out 'README - Graphics Pack.txt')
$mb = [math]::Round((Get-Item $pak).Length / 1MB)
Write-Host "Graphics Pack: $pak ($mb MB)"
