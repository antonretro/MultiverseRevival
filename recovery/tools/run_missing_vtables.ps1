# Read-only Ghidra headless pass: find vtable slots with no function, create + decompile them.
# The project is opened -readOnly, so nothing is saved back. Runs at BelowNormal priority.
# Usage: powershell -File run_missing_vtables.ps1 [MarioDemo21] [Mario.exe]
param([string]$Name = "MarioDemo21", [string]$Prog = "Mario.exe", [string]$MaxMem = "6G")
$env:JAVA_HOME = "C:\Program Files\Android\Android Studio\jbr"
$env:GHIDRA_HEADLESS_MAXMEM = $MaxMem
$R = Split-Path $PSScriptRoot -Parent
$H = "$env:USERPROFILE\tools\ghidra_12.1.4_PUBLIC\support\analyzeHeadless.bat"
$P = "$R\ghidra_proj"; $S = "$R\tools\ghidra_scripts"; $L = "$R\logs"; $X = "$R\export\$Name"
$a = @("`"$P`"", $Name, "-process", $Prog, "-readOnly", "-noanalysis", "-scriptPath", "`"$S`"", "-postScript", "ExportMissingVtables.java", "`"$X`"", "-log", "`"$L\$Name.missing.log`"", "-scriptlog", "`"$L\$Name.missing.script.log`"")
$p = Start-Process $H -ArgumentList $a -PassThru -WindowStyle Hidden -RedirectStandardOutput "$L\$Name.missing.console.txt" -RedirectStandardError "$L\$Name.missing.err.txt"
try { $p.PriorityClass = "BelowNormal" } catch {}
$p.WaitForExit()
"exit $($p.ExitCode)"
