# Runs one list of game commands on the original (DOSBox oracle) and on the generated port, then compares the transcripts.
#
#   run_compare.ps1 -Commands walks\start.txt [-Name start] [-Build c:\dev\legend\temp\gwgen] [-SkipOracle]
#
# Commands: one game command per line (see make_keys.py). The oracle transcript is written to <game>\<Name>.txt (git-ignored with the game folder), the port output to
# <Build>\<Name>.port.txt. -SkipOracle reuses an existing oracle transcript (the DOSBox run takes about a minute).
param(
    [Parameter(Mandatory = $true)][string]$Commands,
    [string]$Name = "",
    [string]$Build = "c:\dev\legend\temp\gwgen",
    [string]$Game = "c:\dev\legend\gateway\game",
    [switch]$SkipOracle
)
$here = $PSScriptRoot
if (-not $Name) { $Name = [IO.Path]::GetFileNameWithoutExtension($Commands) }
$Commands = (Resolve-Path $Commands).Path
python "$here\make_keys.py" $Commands $Name
$dir = Split-Path $Commands
$transcript = Join-Path $Game "$Name.txt"
if (-not $SkipOracle) {
    Remove-Item $transcript -ErrorAction SilentlyContinue
    & "$here\run_original.ps1" -Keys (Join-Path $dir "$Name.oracle.keys") -Game $Game -TimeoutSec 900 | Out-Null
}
$portOut = Join-Path $Game "$Name.port.txt"      # the game's own transcript (GW_LOG), written like the SCRIPT command does
Remove-Item $portOut -ErrorAction SilentlyContinue
$env:GW_LOG = "$Name.port.txt"
$env:GW_KEYS = Join-Path $dir "$Name.port.keys"
$env:GW_GAME = $Game
$env:GW_STRINGS = Join-Path $Game "GATESTR.DAT"
$env:GW_MAXCALLS = "20000000"
$exe = Join-Path $Build "gw_run_$Name.exe"
Copy-Item (Join-Path $Build "gw_run.exe") $exe -Force      # a fresh name each time: the virus scanner checks new executables once
& $exe (Join-Path $Game "gatemain_decoded.exe") run *> (Join-Path $Build "$Name.port.console.txt")
python "$here\compare.py" $transcript $portOut
