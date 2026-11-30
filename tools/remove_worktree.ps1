# Remove a session worktree SAFELY (2026-12-01). Worktrees hold a recovery\data JUNCTION to the main checkout; a plain
# `git worktree remove --force`, or a bare `cmd /c rmdir` that resolves to devkitPro's cmd, followed it and emptied the main
# recovery\data twice (2026-11-25, 2026-11-30). This script unlinks every junction first and checks before removing.
# Usage:  powershell -ExecutionPolicy Bypass -File tools\remove_worktree.ps1 <worktree path>
param([Parameter(Mandatory)][string]$Path)
$ErrorActionPreference = 'Stop'
$git = 'C:\Program Files\Git\cmd\git.exe'
$main = Split-Path $PSScriptRoot -Parent
$data = Join-Path $main 'recovery\data'
$before = @(Get-ChildItem $data -Recurse -File -ErrorAction SilentlyContinue | Select-Object -First 50).Count
if ($before -eq 0) { throw "main recovery\data is already empty: stop and restore it first" }
if ((Resolve-Path $Path).Path -eq (Resolve-Path $main).Path) { throw 'that is the main checkout' }

# Unlink every junction / symlink inside the worktree (the link only, never its target).
$links = Get-ChildItem $Path -Recurse -Depth 3 -Force -Attributes ReparsePoint -ErrorAction SilentlyContinue
foreach ($l in $links) { Write-Host "unlink $($l.FullName)"; $l.Delete() }
$left = Get-ChildItem $Path -Recurse -Depth 3 -Force -Attributes ReparsePoint -ErrorAction SilentlyContinue
if ($left) { throw "junctions still present: $($left.FullName -join ', ')" }

$after = @(Get-ChildItem $data -Recurse -File -ErrorAction SilentlyContinue | Select-Object -First 50).Count
if ($after -eq 0) { throw 'main recovery\data emptied while unlinking: STOP' }

& $git -C $main worktree remove $Path   # no --force: refuses if the worktree has uncommitted work
if ($LASTEXITCODE) { throw 'git worktree remove refused (uncommitted changes?): commit or ask first' }
"removed $Path; main recovery\data still has files"
