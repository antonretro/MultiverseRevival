---
name: multiverse-ship
description: Build, test, commit, refresh play copies and back up Multiverse Revival. Use after every finished piece of work.
---


**Fast path (use this):** `powershell -ExecutionPolicy Bypass -File tools\ship.ps1` = build + every test + copy exe to dist and Downloads + backup bundle, 4-line output. Then commit only your files. Only fall back to the manual steps below if it fails and you need detail.

# Ship

PowerShell, repo root:
```
& "$env:SystemRoot\System32\cmd.exe" /c .\build.bat        # devkitPro shadows cmd; use .\ path
$d="$env:USERPROFILE\Downloads\SFMB-DEMO2.1"
foreach ($t in "mvr_tests","mvr_item_tests","mvr_ui_tests","mvr_menu_tests","mvr_physics_tests") { & ".\build\$t.exe" | Select-Object -Last 1; "$t $LASTEXITCODE" }
.\build\mvr_editor_tests.exe $d recovery\data\v5.22 | Select-Object -Last 1
.\build\mvr_level_writer_tests.exe $d recovery\data\v5.22 | Select-Object -Last 1
```
Failures: rerun one exe and `Select-String FAIL`. All must exit 0.

Commit only your files (`git add <paths>`; `.claude/` needs `-f`); never original assets. Message ends with
`Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Never push.

Then:
```
copy build\MultiverseRevival.exe "dist\Multiverse Revival\"
copy build\MultiverseRevival.exe "$env:USERPROFILE\Downloads\Multiverse Revival\"
git bundle create "D:\02 Game Development\Backups\MultiverseRevival.bundle" --all
```
Don't touch `Data\` / `data_folders.txt` in the copies. Update the tracker (`multiverse-tracker`).

