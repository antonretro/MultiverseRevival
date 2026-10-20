# shot.ps1 -Exe <path> -Out <png> [-Args <string>] [-Keys "{ENTER}|{ENTER}"] [-Wait 3]
param([string]$Exe, [string]$Out, [string]$ArgList = "", [string]$Keys = "", [double]$Wait = 3, [double]$After = 2)
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class W {
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint c, uint t);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
"@
$p = if ($ArgList) { Start-Process -FilePath $Exe -ArgumentList $ArgList -PassThru } else { Start-Process -FilePath $Exe -PassThru }
Start-Sleep -Seconds $Wait
$p.Refresh()
$h = $p.MainWindowHandle
if ($Keys) {
  # Keys: VK codes in hex separated by '|', e.g. "0D|0D" (Enter twice). Posted, so focus is not needed.
  foreach ($k in $Keys.Split('|')) {
    $vk = [Convert]::ToUInt32($k, 16); $sc = [W]::MapVirtualKey($vk, 0)
    [W]::PostMessage($h, 0x100, [IntPtr]$vk, [IntPtr](1 + ($sc -shl 16))) | Out-Null
    Start-Sleep -Milliseconds 120
    [W]::PostMessage($h, 0x101, [IntPtr]$vk, [IntPtr]([int64](1 + ($sc -shl 16)) + 0xC0000000)) | Out-Null
    Start-Sleep -Milliseconds 900
  }
}
Start-Sleep -Seconds $After
$r = New-Object W+RECT
[W]::GetClientRect($h, [ref]$r) | Out-Null
$w = $r.R - $r.L; $hgt = $r.B - $r.T
$bmp = New-Object System.Drawing.Bitmap $w, $hgt
$g = [System.Drawing.Graphics]::FromImage($bmp)
$dc = $g.GetHdc()
[W]::PrintWindow($h, $dc, 3) | Out-Null   # PW_CLIENTONLY | PW_RENDERFULLCONTENT
$g.ReleaseHdc($dc); $g.Dispose()
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Stop-Process -Id $p.Id -Force
"saved $Out ${w}x$hgt"
