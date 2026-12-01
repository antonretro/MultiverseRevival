# Runs the Wii build in a portable Dolphin on a separate, never-shown Windows desktop, so no emulator window, taskbar
# button or focus change ever reaches the screen of whoever is using the PC (Anthony asked: no pop-ups).
#   powershell -ExecutionPolicy Bypass -File tools\dolphin_hidden.ps1 [-Dolphin C:\tmp\dolphin-portable\Dolphin-x64]
#        [-Sd build\wii\sd] [-TimeoutSec 120]
# -Sd is the folder Dolphin turns into the virtual SD card (its "SD sync folder"): put apps\MultiverseRevival\{boot.dol,
# MultiverseRevival.pak, wii_script.txt} in it. The game's script (platform/wii/WiiScript.h) takes screenshots and quits;
# Dolphin then stops (batch mode) and writes the SD card back into the folder, so shots and log.txt land in -Sd.
# The Dolphin used is portable (portable.txt next to Dolphin.exe): its settings live in its own User folder, never
# in Anthony's Documents\Dolphin Emulator.
param(
    [string]$Dolphin = 'C:\tmp\dolphin-portable\Dolphin-x64',
    [string]$Sd = '',
    [int]$TimeoutSec = 120,
    [string]$Backend = 'D3D11'
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
if (-not $Sd) { $Sd = Join-Path $repo 'build\wii\sd' }
$Sd = (Resolve-Path $Sd).Path
$dol = Join-Path $Sd 'apps\MultiverseRevival\boot.dol'
if (-not (Test-Path $dol)) { throw "no $dol" }
$exe = Join-Path $Dolphin 'Dolphin.exe'
if (-not (Test-Path (Join-Path $Dolphin 'portable.txt'))) { New-Item -ItemType File (Join-Path $Dolphin 'portable.txt') | Out-Null }

# Portable settings: no audio, no update check / analytics prompts, SD folder sync on, quit when the game stops.
$cfg = Join-Path $Dolphin 'User\Config'
New-Item -ItemType Directory -Force $cfg | Out-Null
@"
[General]
WiiSDCardEnableFolderSync = True
WiiSDCardSyncFolder = $($Sd.Replace('\', '/'))/
[Core]
WiiSDCard = True
EnableCheats = False
[DSP]
Backend = No Audio Output
[Interface]
ConfirmStop = False
UsePanicHandlers = False
OnScreenDisplayMessages = False
[Analytics]
PermissionAsked = True
Enabled = False
[AutoUpdate]
UpdateTrack =
"@ | Set-Content -Encoding ascii (Join-Path $cfg 'Dolphin.ini')
@"
[Settings]
GFXBackend = $Backend
"@ | Set-Content -Encoding ascii (Join-Path $cfg 'GFX.ini')

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class HiddenDesktop {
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
    [DllImport("kernel32.dll")] public static extern bool GetExitCodeProcess(IntPtr h, out uint code);
    [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
'@

$name = 'mvr_hidden_' + $PID
$desk = [HiddenDesktop]::CreateDesktop($name, [IntPtr]::Zero, [IntPtr]::Zero, 0, 0x10000000 <# GENERIC_ALL #>, [IntPtr]::Zero)
if ($desk -eq [IntPtr]::Zero) { throw "CreateDesktop failed ($([Runtime.InteropServices.Marshal]::GetLastWin32Error()))" }
try {
    $si = New-Object HiddenDesktop+STARTUPINFO
    $si.cb = [Runtime.InteropServices.Marshal]::SizeOf($si)
    $si.lpDesktop = "WinSta0\$name"
    $pi = New-Object HiddenDesktop+PROCESS_INFORMATION
    $cmd = "`"$exe`" -b -e `"$dol`""
    if (-not [HiddenDesktop]::CreateProcess($exe, $cmd, [IntPtr]::Zero, [IntPtr]::Zero, $false, 0, [IntPtr]::Zero, $Dolphin, [ref]$si, [ref]$pi)) {
        throw "CreateProcess failed ($([Runtime.InteropServices.Marshal]::GetLastWin32Error()))"
    }
    "Dolphin pid $($pi.dwProcessId) on hidden desktop $name (timeout $TimeoutSec s)"
    $r = [HiddenDesktop]::WaitForSingleObject($pi.hProcess, [uint32]($TimeoutSec * 1000))
    if ($r -ne 0) {
        "timeout: stopping Dolphin (the SD card is NOT written back on a forced stop)"
        [HiddenDesktop]::TerminateProcess($pi.hProcess, 1) | Out-Null
        [HiddenDesktop]::WaitForSingleObject($pi.hProcess, 10000) | Out-Null
    }
    $code = 0
    [HiddenDesktop]::GetExitCodeProcess($pi.hProcess, [ref]$code) | Out-Null
    "Dolphin exit $code"
    [HiddenDesktop]::CloseHandle($pi.hThread) | Out-Null
    [HiddenDesktop]::CloseHandle($pi.hProcess) | Out-Null
} finally {
    [HiddenDesktop]::CloseDesktop($desk) | Out-Null
}
$log = Join-Path $Sd 'apps\MultiverseRevival\log.txt'
if (Test-Path $log) { "--- log.txt (last 30) ---"; Get-Content $log -Tail 30 }
Get-ChildItem (Join-Path $Sd 'apps\MultiverseRevival') -Recurse -Include *.png, *.bmp -ErrorAction SilentlyContinue |
    ForEach-Object { "shot: $($_.FullName)" }
