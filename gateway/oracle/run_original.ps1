# Runs the original Gateway under the patched DOSBox with a scripted key file.
#
#   run_original.ps1 -Keys walk.keys [-Game c:\dev\legend\gateway\game] [-Dosbox <dosbox.exe>]
#                    [-Gap 3000] [-TimeoutSec 600] [-Screenshot out.png] [-ShotDir <folder for {SHOT} screenshots (PPM)>]
#
# The key file format and the DOSBox patch are described in oracle/README.md.
# The game's own SCRIPT transcript (see README) is the text record of the run.
param(
    [Parameter(Mandatory = $true)][string]$Keys,
    [string]$Game = "c:\dev\legend\gateway\game",
    [string]$Dosbox = "c:\dev\dosbox-0.74-3\visualc_net\Debug\dosbox.exe",
    [int]$Gap = 3000,
    [int]$TimeoutSec = 600,
    [string]$Screenshot = "",
    [string]$ShotDir = "",
    [string]$Args = "0 258 9 2 816 1 7 544",
    [string]$Exe = "GATEMAIN.EXE",
    [string]$Cycles = $(if ($env:ORACLE_CYCLES) { $env:ORACLE_CYCLES } else { "max" }),      # "fixed 100000" etc. (ORACLE_CYCLES): with a fixed number the emulated time of a run does not depend on the host
    [switch]$KeepOpen,
    [switch]$NoExit
)

$keysFull = (Resolve-Path $Keys).Path
$work = "c:\dev\legend\temp\gw_oracle"
New-Item -ItemType Directory -Force $work | Out-Null
$conf = Join-Path $work "gw.conf"
@"
[sdl]
fullscreen=false
output=surface
[dosbox]
machine=vgaonly
memsize=16
[render]
frameskip=0
[cpu]
core=normal
cycles=$Cycles
[mixer]
nosound=true
[sblaster]
sbtype=none
[midi]
mpu401=none
[speaker]
pcspeaker=false
[autoexec]
mount c "$Game"
c:
$Exe $Args
$(if (-not $KeepOpen) { "exit" })
"@ | Set-Content -Encoding ASCII $conf

$env:DOSBOX_KEYS = $keysFull
$env:DOSBOX_KEYMODE = "poll"
if ($ShotDir) { New-Item -ItemType Directory -Force $ShotDir | Out-Null; $env:DOSBOX_SHOTDIR = (Resolve-Path $ShotDir).Path }
$env:DOSBOX_KEYGAP = "$Gap"
$env:DOSBOX_KEYEXIT = $(if ($NoExit) { "0" } else { "1" })
Push-Location $work
$p = Start-Process $Dosbox -ArgumentList "-conf", "`"$conf`"", "-noconsole" -PassThru
if (-not $p.WaitForExit($TimeoutSec * 1000)) {
    if ($Screenshot) {
        Add-Type -AssemblyName System.Drawing
        Add-Type @"
using System; using System.Runtime.InteropServices;
public class GwW { [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f); [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r); public struct RECT{public int L,T,R,B;} }
"@
        $p.Refresh(); $h = $p.MainWindowHandle; $r = New-Object GwW+RECT
        [GwW]::GetWindowRect($h, [ref]$r) | Out-Null
        $bmp = New-Object Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
        $g = [Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc()
        [GwW]::PrintWindow($h, $dc, 2) | Out-Null; $g.ReleaseHdc($dc)
        $bmp.Save($Screenshot)
    }
    $p.Kill()
    "timeout after $TimeoutSec s; DOSBox killed"
    exit 2
}
Pop-Location
"DOSBox exited"
