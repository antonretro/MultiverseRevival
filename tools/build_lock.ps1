# Shared build lock: only one Multiverse build (any checkout or worktree) compiles at a time, so the 16 GB PC isn't
# swamped. It also waits while an AntonCut (Rust: cargo / rustc) build is running.
# Usage:  powershell -ExecutionPolicy Bypass -File tools\build_lock.ps1 <command> [args...]
#   e.g.  powershell -ExecutionPolicy Bypass -File tools\build_lock.ps1 cmake --build build -j 1
# tools/ship.ps1 takes the same lock itself (see Enter-BuildLock below), so plain ship.ps1 runs queue up too.
# The lock is a Windows named mutex: if a holder crashes, the next waiter takes it over automatically.
param([Parameter(ValueFromRemainingArguments = $true)][string[]]$Cmd)

# Priority (2026-11-30, coordinator): the mutex has no queue order, so an urgent fix could wait behind 8 builds. The
# coordinator runs  tools\build_lock.ps1 -Priority <checkout folder>  (or -ClearPriority). While that file is fresh, any
# OTHER checkout that gets the mutex hands it straight back and keeps waiting, so the named checkout builds next. The file
# expires by itself after 60 min (so its build, tests and shots all go first); the coordinator clears it when that piece
# reports done.
$script:PriorityFile = 'C:\mvr_tmp\build_priority.txt'

function Get-BuildPriority {
    if (-not (Test-Path $script:PriorityFile)) { return $null }
    $f = Get-Item $script:PriorityFile
    if (((Get-Date) - $f.LastWriteTime).TotalMinutes -gt 60) { return $null }
    $p = (Get-Content $script:PriorityFile -TotalCount 1).Trim()
    if ($p) { return $p.TrimEnd('\', '/') } else { return $null }
}

function Test-IsPriorityCheckout($p, $cmdArgs = @()) {
    # The priority checkout is recognised by the current folder OR any path in the locked command (cmake -S / -B / --build
    # E:\x\build): a session often runs the main checkout's script from another folder. (The first version only looked at the
    # current folder, so the priority build itself kept handing the lock back.)
    $want = $p.Replace('/', '\')
    $cands = @((Get-Location).Path) + @($cmdArgs | Where-Object { $_ -match '^[A-Za-z]:[\\/]' })
    foreach ($c in $cands) {
        if ($c.Replace('/', '\').TrimEnd('\').StartsWith($want, [StringComparison]::OrdinalIgnoreCase)) { return $true }
    }
    return $false
}

function Enter-BuildLock($cmdArgs = @()) {
    $m = New-Object System.Threading.Mutex($false, 'Global\MultiverseRevivalBuild2')
    $t0 = Get-Date; $said = $false; $saidPrio = $false
    while ($true) {
        $got = $false
        try { $got = $m.WaitOne(15000) } catch [System.Threading.AbandonedMutexException] { $got = $true }
        if ($got) {
            $prio = Get-BuildPriority
            if (-not $prio -or (Test-IsPriorityCheckout $prio $cmdArgs)) { break }
            $m.ReleaseMutex()  # a priority build is waiting elsewhere: let it go first
            if (-not $saidPrio) { Write-Host "build lock: priority build for $prio goes first, waiting..."; $saidPrio = $true }
            Start-Sleep -Seconds 5
            continue
        }
        if (-not $said) { Write-Host "build lock: waiting for another build to finish..."; $said = $true }
    }
    # (2026-11-29) No longer waits for AntonCut's Rust builds: AntonCut rebuilds often, and waiting up to 45 min each
    # time stalled every Multiverse job. One Multiverse build + one cargo build at a time is fine on this PC.
    $saidRust = $false
    # (2026-12-01, Anthony: "Yes, move to C:") Compiler / linker temp files go to C:\mvr_tmp on the NVMe SSD. E: is a slow USB
    # drive that can disconnect. If C: drops under 10 GB free, fall back to E:\mvr_tmp with a warning.
    $freeC = (Get-PSDrive C -ErrorAction SilentlyContinue).Free
    if ($freeC -and $freeC -ge 10GB) { $tmp = 'C:\mvr_tmp' }
    elseif (Test-Path 'E:\') { $tmp = 'E:\mvr_tmp'; Write-Host "build lock: WARNING C: has $([int]($freeC/1GB)) GB free (< 10): temp files go to E:\mvr_tmp" }
    else { $tmp = $null }
    if ($tmp) {
        if (-not (Test-Path $tmp)) { New-Item -ItemType Directory -Force $tmp | Out-Null }
        $env:TEMP = $tmp; $env:TMP = $tmp
    }
    # (2026-12-01) Anything run through the lock (tests, sweeps, shots, timings) is SILENT: a test run once blasted Anthony with
    # repeated Mario sounds. SDL's dummy audio driver plays nothing; children inherit it.
    $env:SDL_AUDIODRIVER = 'dummy'
    if ($said -or $saidRust) { Write-Host "build lock: acquired after $([int]((Get-Date) - $t0).TotalSeconds) s" }
    return $m
}

function Exit-BuildLock($m) { if ($m) { try { $m.ReleaseMutex() } catch {} ; $m.Dispose() } }

if ($MyInvocation.InvocationName -ne '.' -and $Cmd -and $Cmd.Count -gt 0) {
    if ($Cmd[0] -eq '-Priority' -and $Cmd.Count -ge 2) {
        New-Item -ItemType Directory -Force (Split-Path $script:PriorityFile) | Out-Null
        Set-Content -Path $script:PriorityFile -Value ($Cmd[1].TrimEnd('\', '/')) -Encoding ascii
        "build lock: priority set to $($Cmd[1]) for 60 min"; exit 0
    }
    if ($Cmd[0] -eq '-ClearPriority') { Remove-Item $script:PriorityFile -Force -ErrorAction SilentlyContinue; "build lock: priority cleared"; exit 0 }
    $lock = Enter-BuildLock $Cmd
    try {
        $exe = $Cmd[0]; $rest = @(); if ($Cmd.Count -gt 1) { $rest = $Cmd[1..($Cmd.Count - 1)] }
        & $exe @rest
        $code = $LASTEXITCODE
    } finally { Exit-BuildLock $lock }
    exit $code
}
