# Staged Ghidra headless runs. Each stage saves the project, so an interrupted run resumes at the next stage.
# Usage: powershell -File run_ghidra.ps1 <name> <exe path relative to recovery\>   e.g.  Mario2019 bin\v0.1.1\Mario.exe
param([string]$Name, [string]$Exe)
$ErrorActionPreference = "Continue"
$env:JAVA_HOME = "C:\Program Files\Android\Android Studio\jbr"
$env:GHIDRA_HEADLESS_MAXMEM = "10G"
$R = Split-Path $PSScriptRoot -Parent
$H = "$env:USERPROFILE\tools\ghidra_12.1.4_PUBLIC\support\analyzeHeadless.bat"
$P = "$R\ghidra_proj"; $S = "$R\tools\ghidra_scripts"; $L = "$R\logs"; $X = "$R\export\$Name"
New-Item -ItemType Directory -Force $P, $L, $X | Out-Null
$prog = Split-Path $Exe -Leaf
function Stage($tag, [string[]]$a) {
    if (Test-Path "$L\$Name.$tag.done") { "skip $tag"; return }
    "start $tag $(Get-Date -Format s)"
    & $H $P $Name @a -log "$L\$Name.$tag.log" -scriptlog "$L\$Name.$tag.script.log" *> "$L\$Name.$tag.console.txt"
    if ($LASTEXITCODE -eq 0) { New-Item "$L\$Name.$tag.done" -ItemType File -Force | Out-Null; "ok $tag $(Get-Date -Format s)" }
    else { "FAILED $tag exit $LASTEXITCODE"; exit 1 }
}
Stage "1_analyze" @("-import", "$R\$Exe", "-overwrite", "-analysisTimeoutPerFile", "10800")
Stage "2_list"    @("-process", $prog, "-noanalysis", "-scriptPath", $S, "-postScript", "ExportRecovery.java", "$X\pre_rtti", "false")
Stage "3_rtti"    @("-process", $prog, "-noanalysis", "-postScript", "RecoverClassesFromRTTIScript.java")
Stage "4_export"  @("-process", $prog, "-noanalysis", "-scriptPath", $S, "-postScript", "ExportRecovery.java", $X, "true")
"all stages done $(Get-Date -Format s)"
