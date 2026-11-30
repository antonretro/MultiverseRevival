# Shared build lock: only one Multiverse build (any checkout or worktree) compiles at a time, so the 16 GB PC isn't
# swamped. It also waits while an AntonCut (Rust: cargo / rustc) build is running.
# Usage:  powershell -ExecutionPolicy Bypass -File tools\build_lock.ps1 <command> [args...]
#   e.g.  powershell -ExecutionPolicy Bypass -File tools\build_lock.ps1 cmake --build build -j 1
# tools/ship.ps1 takes the same lock itself (see Enter-BuildLock below), so plain ship.ps1 runs queue up too.
# The lock is a Windows named mutex: if a holder crashes, the next waiter takes it over automatically.
param([Parameter(ValueFromRemainingArguments = $true)][string[]]$Cmd)

function Enter-BuildLock {
    $m = New-Object System.Threading.Mutex($false, 'Global\MultiverseRevivalBuild2')
    $t0 = Get-Date; $said = $false
    while ($true) {
        try { if ($m.WaitOne(15000)) { break } } catch [System.Threading.AbandonedMutexException] { break }
        if (-not $said) { Write-Host "build lock: waiting for another build to finish..."; $said = $true }
    }
    # (2026-11-29) No longer waits for AntonCut's Rust builds: AntonCut rebuilds often, and waiting up to 45 min each
    # time stalled every Multiverse job. One Multiverse build + one cargo build at a time is fine on this PC.
    $saidRust = $false
    # (2026-11-30) C: is nearly full: compiler / linker temp files go to E: (252 GB free) instead of C:\...\Temp.
    if (Test-Path 'E:\') {
        $tmp = 'E:\mvr_tmp'; if (-not (Test-Path $tmp)) { New-Item -ItemType Directory -Force $tmp | Out-Null }
        $env:TEMP = $tmp; $env:TMP = $tmp
    }
    if ($said -or $saidRust) { Write-Host "build lock: acquired after $([int]((Get-Date) - $t0).TotalSeconds) s" }
    return $m
}

function Exit-BuildLock($m) { if ($m) { try { $m.ReleaseMutex() } catch {} ; $m.Dispose() } }

if ($MyInvocation.InvocationName -ne '.' -and $Cmd -and $Cmd.Count -gt 0) {
    $lock = Enter-BuildLock
    try {
        $exe = $Cmd[0]; $rest = @(); if ($Cmd.Count -gt 1) { $rest = $Cmd[1..($Cmd.Count - 1)] }
        & $exe @rest
        $code = $LASTEXITCODE
    } finally { Exit-BuildLock $lock }
    exit $code
}
