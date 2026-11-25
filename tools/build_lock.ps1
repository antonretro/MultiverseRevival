# Shared build lock: only one Multiverse build (any checkout or worktree) compiles at a time, so the 16 GB PC isn't
# swamped. It also waits while an AntonCut (Rust: cargo / rustc) build is running.
# Usage:  powershell -ExecutionPolicy Bypass -File tools\build_lock.ps1 <command> [args...]
#   e.g.  powershell -ExecutionPolicy Bypass -File tools\build_lock.ps1 cmake --build build -j 1
# tools/ship.ps1 takes the same lock itself (see Enter-BuildLock below), so plain ship.ps1 runs queue up too.
# The lock is a Windows named mutex: if a holder crashes, the next waiter takes it over automatically.
param([Parameter(ValueFromRemainingArguments = $true)][string[]]$Cmd)

function Enter-BuildLock {
    $m = New-Object System.Threading.Mutex($false, 'Global\MultiverseRevivalBuild')
    $t0 = Get-Date; $said = $false
    while ($true) {
        try { if ($m.WaitOne(15000)) { break } } catch [System.Threading.AbandonedMutexException] { break }
        if (-not $said) { Write-Host "build lock: waiting for another build to finish..."; $said = $true }
    }
    $saidRust = $false
    while (Get-Process cargo, rustc -ErrorAction SilentlyContinue) {
        if (-not $saidRust) { Write-Host "build lock: waiting for the AntonCut (Rust) build to finish..."; $saidRust = $true }
        if (((Get-Date) - $t0).TotalMinutes -gt 45) { Write-Host "build lock: AntonCut build still running after 45 min, going ahead"; break }
        Start-Sleep -Seconds 15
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
