# Pad-only walk through every screen (Beta 5 "fully pad-navigable" check), on an SDL virtual controller through the
# game's real input path (game/screens/PadScript.h). Runs tests\padwalk\*.txt in order from a FRESH config (the first
# script walks the first-run flow), prints each script's log and a total. Screens it shot: tests\padwalk\*.bmp (they hold
# original art: never commit them).
# NEVER on Anthony's screen: the game runs on a separate, never-shown Windows desktop (like tools/dolphin_hidden.ps1),
# and with --pad-script it hides its own window and draws with the software renderer as well.
# Usage:  powershell -ExecutionPolicy Bypass -File tools\padwalk.ps1 [-Exe build\MultiverseRevival.exe] [-Data <dir> ...]
#         [-Only 3]   (scripts whose name starts with that)
# A script may start with "# args: <more launch args>" (paths relative to the repo).
param(
    [string]$Exe = 'build\MultiverseRevival.exe',
    [string[]]$Data = @("$env:USERPROFILE\Downloads\SFMB-DEMO2.1", 'recovery\data\v5.22'),
    [string]$Only = '',
    [int]$TimeoutSec = 300
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
$exePath = (Resolve-Path $Exe).Path
$exeDir = Split-Path $exePath -Parent
$cfg = Join-Path $exeDir 'config.json'
if (-not $Only -and (Test-Path $cfg)) { Move-Item $cfg "$cfg.padwalk-backup" -Force; Write-Host "config.json set aside (restored at the end)" }
$env:SDL_AUDIODRIVER = 'dummy'  # silent

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class PadWalkDesktop {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct STARTUPINFO {
        public int cb; public string lpReserved; public string lpDesktop; public string lpTitle;
        public int dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
        public short wShowWindow, cbReserved2; public IntPtr lpReserved2, hStdInput, hStdOutput, hStdError;
    }
    [StructLayout(LayoutKind.Sequential)]
    public struct PROCESS_INFORMATION { public IntPtr hProcess, hThread; public int dwProcessId, dwThreadId; }
    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr CreateDesktop(string name, IntPtr dev, IntPtr mode, int flags, uint access, IntPtr sa);
    [DllImport("user32.dll", SetLastError = true)] public static extern bool CloseDesktop(IntPtr h);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern bool CreateProcess(string app, string cmd, IntPtr pa, IntPtr ta, bool inherit, uint flags,
        IntPtr env, string dir, ref STARTUPINFO si, out PROCESS_INFORMATION pi);
    [DllImport("kernel32.dll")] public static extern uint WaitForSingleObject(IntPtr h, uint ms);
    [DllImport("kernel32.dll")] public static extern bool TerminateProcess(IntPtr h, uint code);
    [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
'@

$name = 'mvr_padwalk_' + $PID
$desk = [PadWalkDesktop]::CreateDesktop($name, [IntPtr]::Zero, [IntPtr]::Zero, 0, 0x10000000 <# GENERIC_ALL #>, [IntPtr]::Zero)
if ($desk -eq [IntPtr]::Zero) { throw "CreateDesktop failed ($([Runtime.InteropServices.Marshal]::GetLastWin32Error()))" }
$failed = 0
try {
    foreach ($script in Get-ChildItem (Join-Path $root 'tests\padwalk') -Filter *.txt | Sort-Object Name) {
        if ($Only -and -not $script.Name.StartsWith($Only)) { continue }
        Write-Host "=== $($script.Name)"
        Remove-Item "$($script.FullName).*" -ErrorAction SilentlyContinue  # old log and shots
        $dataArgs = ($Data | ForEach-Object { "`"$_`"" }) -join ' '
        # A script can add launch args with a "# args: ..." line (e.g. --stage-clear <level>, --my-levels).
        $extra = (Get-Content $script.FullName | Where-Object { $_ -match '^# args:' } | ForEach-Object { $_.Substring(7).Trim() }) -join ' '
        $cmd = "`"$exePath`" $dataArgs $extra --pad-script `"$($script.FullName)`""
        $si = New-Object PadWalkDesktop+STARTUPINFO
        $si.cb = [Runtime.InteropServices.Marshal]::SizeOf($si)
        $si.lpDesktop = "WinSta0\$name"
        $pi = New-Object PadWalkDesktop+PROCESS_INFORMATION
        if (-not [PadWalkDesktop]::CreateProcess($exePath, $cmd, [IntPtr]::Zero, [IntPtr]::Zero, $false, 0, [IntPtr]::Zero, $root, [ref]$si, [ref]$pi)) {
            throw "CreateProcess failed ($([Runtime.InteropServices.Marshal]::GetLastWin32Error()))"
        }
        if ([PadWalkDesktop]::WaitForSingleObject($pi.hProcess, [uint32]($TimeoutSec * 1000)) -ne 0) {
            [PadWalkDesktop]::TerminateProcess($pi.hProcess, 1) | Out-Null
            [PadWalkDesktop]::WaitForSingleObject($pi.hProcess, 10000) | Out-Null
            Write-Host "  TIMEOUT"; $failed++
        }
        [PadWalkDesktop]::CloseHandle($pi.hThread) | Out-Null
        [PadWalkDesktop]::CloseHandle($pi.hProcess) | Out-Null
        $logFile = "$($script.FullName).log"
        if (-not (Test-Path $logFile)) { Write-Host "  no log (the game did not start?)"; $failed++; continue }
        $log = Get-Content $logFile
        $log | Where-Object { $_ -cmatch 'FAIL|ok |pad script:|^--' } | ForEach-Object { Write-Host "  $_" }
        if (@($log | Select-String -CaseSensitive '  FAIL ').Count -gt 0) { $failed++ }
    }
} finally {
    [PadWalkDesktop]::CloseDesktop($desk) | Out-Null
    if (-not $Only) {
        Remove-Item $cfg -ErrorAction SilentlyContinue
        if (Test-Path "$cfg.padwalk-backup") { Move-Item "$cfg.padwalk-backup" $cfg -Force }
    }
}
if ($failed) { Write-Host "pad walk: $failed script(s) with failures"; exit 1 }
Write-Host "pad walk: every script passed"
