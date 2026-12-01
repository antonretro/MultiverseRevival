# Runs the Wii build in a portable Dolphin on a separate, never-shown Windows desktop, so no emulator window, taskbar
# button or focus change ever reaches the screen of whoever is using the PC (Anthony asked: no pop-ups).
#   powershell -ExecutionPolicy Bypass -File tools\dolphin_hidden.ps1 [-Dolphin C:\tmp\dolphin-portable\Dolphin-x64]
#        [-Sd build\wii\sd] [-TimeoutSec 120] [-Backend D3D11|Vulkan|Null]
# -Sd is the folder that becomes the virtual SD card: apps\MultiverseRevival\{boot.dol, MultiverseRevival.pak,
# wii_script.txt}. tools/wii_sdimg.py writes it into a FAT32 image (Dolphin's own "SD sync folder" is not applied when a
# DOL is booted with -e). The game's script (platform/wii/WiiScript.h) takes screenshots and quits; afterwards the card
# is unpacked with 7-Zip into -Out (default build\wii\sd_out): screenshots, log, config.
# The game's own log also reaches Dolphin's log (OSREPORT, the debug UART) when wii_script.txt is there.
# The Dolphin used is portable (portable.txt next to Dolphin.exe): its settings live in its own User folder, never
# in Anthony's Documents\Dolphin Emulator.
param(
    [string]$Dolphin = 'C:\tmp\dolphin-portable\Dolphin-x64',
    [string]$Sd = '',
    [string]$Out = '',
    [int]$TimeoutSec = 120,
    [string]$Backend = 'D3D11',
    [int]$DumpEvery = 0   # > 0: Dolphin dumps every frame as a PNG; every Nth one is kept in <Out>/frames (the picture check)
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
if (-not $Sd) { $Sd = Join-Path $repo 'build\wii\sd' }
if (-not $Out) { $Out = Join-Path $repo 'build\wii\sd_out' }
$Sd = (Resolve-Path $Sd).Path
$dol = Join-Path $Sd 'apps\MultiverseRevival\boot.dol'
if (-not (Test-Path $dol)) { throw "no $dol" }
$exe = Join-Path $Dolphin 'Dolphin.exe'
$sevenZip = 'C:\Program Files\7-Zip\7z.exe'
if (-not (Test-Path (Join-Path $Dolphin 'portable.txt'))) { New-Item -ItemType File (Join-Path $Dolphin 'portable.txt') | Out-Null }

# The SD card image: a blank FAT32 image Dolphin made once (build\wii\sdimg\blank.raw) plus our files.
$blank = Join-Path $repo 'build\wii\sdimg\blank.raw'
if (-not (Test-Path $blank)) {
    throw "no ${blank}: delete <Dolphin>\User\Load\WiiSD.raw, run this once (Dolphin makes a blank 128 MB card), copy it to $blank"
}
$card = Join-Path $Dolphin 'User\Load\WiiSD.raw'
New-Item -ItemType Directory -Force (Split-Path $card) | Out-Null
python -I (Join-Path $repo 'tools\wii_sdimg.py') --blank $blank --out $card --put $Sd
if ($LASTEXITCODE) { throw 'wii_sdimg failed' }

# Portable settings: no audio, no update check / analytics prompts, the SD card on (no folder sync).
$cfg = Join-Path $Dolphin 'User\Config'
New-Item -ItemType Directory -Force $cfg | Out-Null
@"
[General]
WiiSDCardEnableFolderSync = False
[Core]
GFXBackend = $Backend
WiiSDCard = True
WiiSDCardAllowWrites = True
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
[Movie]
DumpFrames = $(if ($DumpEvery -gt 0) { 'True' } else { 'False' })
DumpFramesSilent = True
"@ | Set-Content -Encoding ascii (Join-Path $cfg 'Dolphin.ini')
# XFB copies written to emulated RAM, so the game's own screenshots (it reads the TV frame buffer) see the picture.
@"
[Settings]
DumpFramesAsImages = True
[Hacks]
XFBToTextureEnable = False
ImmediateXFBEnable = False
"@ | Set-Content -Encoding ascii (Join-Path $cfg 'GFX.ini')
# Dolphin's log (User\Logs\dolphin.log): boot, OS reports (the game's log through the debug UART), SD card, panics.
@"
[Logs]
BOOT = True
CORE = True
OSREPORT = True
OSREPORT_HLE = True
MASTER = True
COMMON = True
PowerPC = True
HLE = True
IOS = True
IOS_SD = True
VIDEO = True
[Options]
Verbosity = 3
WriteToFile = True
"@ | Set-Content -Encoding ascii (Join-Path $cfg 'Logger.ini')
$dlog = Join-Path $Dolphin 'User\Logs\dolphin.log'
if (Test-Path $dlog) { Clear-Content $dlog }
$frames = Join-Path $Dolphin 'User\Dump\Frames'
if (Test-Path $frames) { Remove-Item $frames -Recurse -Force }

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
$t0 = Get-Date
try {
    $si = New-Object HiddenDesktop+STARTUPINFO
    $si.cb = [Runtime.InteropServices.Marshal]::SizeOf($si)
    $si.lpDesktop = "WinSta0\$name"
    $pi = New-Object HiddenDesktop+PROCESS_INFORMATION
    $cmd = "`"$exe`" -b -e `"$dol`""
    if (-not [HiddenDesktop]::CreateProcess($exe, $cmd, [IntPtr]::Zero, [IntPtr]::Zero, $false, 0, [IntPtr]::Zero, $Dolphin, [ref]$si, [ref]$pi)) {
        throw "CreateProcess failed ($([Runtime.InteropServices.Marshal]::GetLastWin32Error()))"
    }
    "Dolphin pid $($pi.dwProcessId) on hidden desktop $name ($Backend, timeout $TimeoutSec s)"
    $r = [HiddenDesktop]::WaitForSingleObject($pi.hProcess, [uint32]($TimeoutSec * 1000))
    if ($r -ne 0) {
        "timeout: stopping Dolphin"
        [HiddenDesktop]::TerminateProcess($pi.hProcess, 1) | Out-Null
        [HiddenDesktop]::WaitForSingleObject($pi.hProcess, 10000) | Out-Null
    }
    $code = 0
    [HiddenDesktop]::GetExitCodeProcess($pi.hProcess, [ref]$code) | Out-Null
    "Dolphin exit $code after $([int]((Get-Date) - $t0).TotalSeconds) s"
    [HiddenDesktop]::CloseHandle($pi.hThread) | Out-Null
    [HiddenDesktop]::CloseHandle($pi.hProcess) | Out-Null
} finally {
    [HiddenDesktop]::CloseDesktop($desk) | Out-Null
}
if (Test-Path $dlog) {
    "--- dolphin.log: the game's log and problems ---"
    Get-Content $dlog | Where-Object { $_ -match 'OSREPORT|exception|Panic| E\[|W\[PowerPC' } | Select-Object -Last 60
}
# The card after the run: screenshots, log.txt, config.
if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
& $sevenZip x -y "-o$Out" $card | Out-Null
Get-ChildItem $Out -Recurse -Include *.png, *.bmp, log.txt -ErrorAction SilentlyContinue | ForEach-Object { "card: $($_.FullName)" }
if ($DumpEvery -gt 0 -and (Test-Path $frames)) {
    $keep = Join-Path $Out 'frames'
    New-Item -ItemType Directory -Force $keep | Out-Null
    $all = @(Get-ChildItem $frames -Recurse -Filter *.png | Sort-Object LastWriteTime)
    for ($i = 0; $i -lt $all.Count; $i += $DumpEvery) { Copy-Item $all[$i].FullName (Join-Path $keep ('frame_{0:D5}.png' -f $i)) }
    if ($all.Count) { Copy-Item $all[-1].FullName (Join-Path $keep ('frame_{0:D5}.png' -f ($all.Count - 1))) }
    "frames: $($all.Count) dumped, kept every $DumpEvery in $keep"
    Remove-Item $frames -Recurse -Force
}
