# Shared build lock: at most two Multiverse builds (any checkout or worktree) compile at a time (slot B only with 3 GB+ RAM
# free), so the 16 GB PC isn't swamped; tools/ship.ps1 takes both slots. It also waits while an AntonCut (Rust: cargo / rustc) build is running.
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

# Two slots (2026-12-01, coordinator): ~7 builds queued on one lock. Slot A is the original mutex name (so a script copy
# from before this change still interlocks with it); slot B lets a second single-target / cross build run beside it, but
# only while at least 3 GB of RAM is free. -Exclusive (tools/ship.ps1: the full build + every test) takes BOTH slots.
$script:SlotNames = @('Global\MultiverseRevivalBuild2', 'Global\MultiverseRevivalBuildB')

function Get-FreeRamGB {
    try { return [double](Get-CimInstance Win32_OperatingSystem -ErrorAction Stop).FreePhysicalMemory / 1MB } catch { return 99.0 }
}

function Get-FreeCGB {
    try { return [double](Get-PSDrive C -ErrorAction Stop).Free / 1GB } catch { return 99.0 }
}

function Enter-Slot($m, [int]$ms) {
    try { return $m.WaitOne($ms) } catch [System.Threading.AbandonedMutexException] { return $true }
}

function Enter-BuildLock($cmdArgs = @(), [switch]$Exclusive) {
    $slots = @($script:SlotNames | ForEach-Object { New-Object System.Threading.Mutex($false, $_) })
    $t0 = Get-Date; $said = $false; $saidPrio = $false; $saidRam = $false
    while ($true) {
        $held = @()
        if ($Exclusive) {
            # A first, then B (every exclusive waiter goes in the same order, so two of them can't deadlock). A is KEPT while
            # waiting for B: releasing it let small builds keep slipping in, and a ship once waited 24 min (2026-12-01).
            if (Enter-Slot $slots[0] 15000) {
                $held += $slots[0]
                while (-not (Enter-Slot $slots[1] 15000)) {
                    if (-not $said) { Write-Host "build lock: holding slot A, waiting for slot B..."; $said = $true }
                }
                $held += $slots[1]
            }
        } else {
            # ONE build at a time (Anthony, 2026-12-01: "make sure things happen one at a time"; RAM pushed the pagefile to
            # 37 GB and filled C:). Slot B is off: every build waits for slot A. Set MVR_LOCK_SLOT_B=1 to allow a second one.
            if (Enter-Slot $slots[0] 0) { $held += $slots[0] }
            elseif ($env:MVR_LOCK_SLOT_B -eq '1' -and (Get-FreeRamGB) -ge 6 -and (Get-FreeCGB) -ge 8 -and (Enter-Slot $slots[1] 0)) { $held += $slots[1] }
        }
        $need = if ($Exclusive) { 2 } else { 1 }
        if ($held.Count -ge $need) {
            $prio = Get-BuildPriority
            if (-not $prio -or (Test-IsPriorityCheckout $prio $cmdArgs)) { $m = $held; break }
            foreach ($h in $held) { $h.ReleaseMutex() }  # a priority build is waiting elsewhere: let it go first
            if (-not $saidPrio) { Write-Host "build lock: priority build for $prio goes first, waiting..."; $saidPrio = $true }
            Start-Sleep -Seconds 5
            continue
        }
        if (-not $said) { Write-Host "build lock: waiting for another build to finish..."; $said = $true }
        if (-not $Exclusive) { Start-Sleep -Seconds 3 }
    }
    foreach ($s in $slots) { if ($m -notcontains $s) { $s.Dispose() } }
    # (2026-12-01) Disk guard: C: filled up twice today (0 MB free) and builds died halfway with "No space left on device",
    # leaving truncated files behind. Under 5 GB free on C: no build starts: the slot goes back and the caller stops.
    # Override for one run with MVR_ALLOW_LOW_DISK=1.
    # (2026-12-07, coordinator) Builds now live on E: (worktrees, build dirs, ccache, and temp below once C: is under 10 GB),
    # while C:'s free space swings by several GB with the Windows page file. So the 5 GB check is on the drive the build
    # writes to (the current folder's drive, resolved through the C:\mvr junctions), and C: keeps a 2 GB floor for Windows.
    $buildPath = (Get-Location).Path
    try { $item = Get-Item -LiteralPath $buildPath -ErrorAction Stop; while ($item) { if ($item.LinkType -eq 'Junction' -or $item.LinkType -eq 'SymbolicLink') { $buildPath = @($item.Target)[0] + $buildPath.Substring($item.FullName.Length); break }; $item = $item.Parent } } catch {}
    $buildDrive = $buildPath.Substring(0, 1).ToUpper()
    $checks = @(@{ Drive = $buildDrive; Need = 5GB })
    # (2026-12-16) Also every other drive the command names (cmake --build E:/mvr_build_beta7 run from a C: worktree slipped
    # past the E: floor, because only the current folder's drive was checked).
    $named = @($Cmd | Where-Object { $_ -match '^[A-Za-z]:[\\/]' } | ForEach-Object { $_.Substring(0, 1).ToUpper() } | Sort-Object -Unique)
    foreach ($d in $named) { if ($d -ne $buildDrive -and $d -ne 'C') { $checks += @{ Drive = $d; Need = 5GB } } }
    if ($buildDrive -ne 'C') { $checks += @{ Drive = 'C'; Need = 2GB } }
    foreach ($c in $checks) {
        $freeNow = (Get-PSDrive $c.Drive -ErrorAction SilentlyContinue).Free
        if ($freeNow -and $freeNow -lt $c.Need -and $env:MVR_ALLOW_LOW_DISK -ne '1') {
            Exit-BuildLock $m
            $msg = "build lock: REFUSED - $($c.Drive): has only $([math]::Round($freeNow / 1GB, 1)) GB free (need $([int]($c.Need / 1GB)) GB). Free space on $($c.Drive): and run again."
            Write-Host $msg
            throw $msg
        }
    }
    # (2026-11-29) No longer waits for AntonCut's Rust builds: AntonCut rebuilds often, and waiting up to 45 min each
    # time stalled every Multiverse job. One Multiverse build + one cargo build at a time is fine on this PC.
    $saidRust = $false
    # (2026-12-01, Anthony: "Yes, move to C:") Compiler / linker temp files go to C:\mvr_tmp on the NVMe SSD. E: is a slow USB
    # drive that can disconnect. If C: drops under 10 GB free, fall back to E:\mvr_tmp with a warning.
    $freeC = (Get-PSDrive C -ErrorAction SilentlyContinue).Free
    if ($buildDrive -ne 'C' -and (Test-Path "${buildDrive}:\")) { $tmp = "${buildDrive}:\mvr_tmp" }  # (2026-12-07) builds on E: keep their temp on E: too
    elseif ($freeC -and $freeC -ge 10GB) { $tmp = 'C:\mvr_tmp' }
    elseif (Test-Path 'E:\') { $tmp = 'E:\mvr_tmp'; Write-Host "build lock: WARNING C: has $([int]($freeC/1GB)) GB free (< 10): temp files go to E:\mvr_tmp" }
    else { $tmp = $null }
    if ($tmp) {
        if (-not (Test-Path $tmp)) { New-Item -ItemType Directory -Force $tmp | Out-Null }
        $env:TEMP = $tmp; $env:TMP = $tmp
    }
    # (2026-12-01) Anything run through the lock (tests, sweeps, shots, timings) is SILENT: a test run once blasted Anthony with
    # repeated Mario sounds. SDL's dummy audio driver plays nothing; children inherit it.
    $env:SDL_AUDIODRIVER = 'dummy'
    # (2026-12-01) Fewer compiler jobs: every g++ takes ~0.5-1 GB, and ninja's default (all cores) pushed the PC into the
    # pagefile. `cmake --build` without -j (build.bat / ship.ps1) now uses 3 jobs for the exclusive ship, 2 otherwise.
    # An explicit -j N on the command line still wins: workers use -j 2.
    if (-not $env:MVR_KEEP_PARALLEL) { $env:CMAKE_BUILD_PARALLEL_LEVEL = if ($Exclusive) { '3' } else { '2' } }
    if ($said -or $saidRust) { Write-Host "build lock: acquired after $([int]((Get-Date) - $t0).TotalSeconds) s" }
    return , $m  # the held slot(s), as an array
}

function Exit-BuildLock($m) { foreach ($h in @($m)) { if ($h) { try { $h.ReleaseMutex() } catch {} ; $h.Dispose() } } }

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
