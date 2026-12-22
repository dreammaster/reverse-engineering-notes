param([Parameter(Mandatory)][string]$From, [Parameter(Mandatory)][string]$To, [Parameter(Mandatory)][int]$Npc, [string]$Edits = "", [int]$Flags = -1)
# Makes the game directory of a PROG9 run with an NPC of another region. PROG9 picks the conversation by the NPC.DAT record number, and
# PROG4 loads the NPCs listed for the region in AREA.DAT (128-byte records of 64 record numbers; record 0 is the first town). So record
# $Npc gets the place of the mining supply store keeper (record 17) and replaces 17 in the list of region 0. The party starts two cells
# north, facing down, as prog9_mineshop.txt does. $From is game_asm; $Edits as for edit_party.ps1.
#   trainers (class they teach, price per level): 36, 331 class 1 (900); 74 class 0 (1250); 111, 254 class 2 (700); 109 class 3
#   others: 2 inn, 149 dormitory, 49 temple, 122 enhancer, 163 game table, 220 guard, 293 undertaker
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$tmp = "$To.start"
& "$here\make_start_state.ps1" -From $From -To $tmp -Area 1 -X 57 -Y 3 -Facing 3
& "$here\edit_party.ps1" -From $tmp -To $To -Edits $Edits
Remove-Item -Recurse -Force $tmp
$p = Join-Path $To "CURRGAME\NPC.DAT"
$b = [System.IO.File]::ReadAllBytes($p)
$b[$Npc * 32] = $b[17 * 32]; $b[$Npc * 32 + 1] = $b[17 * 32 + 1]
if ($Flags -ge 0) { $b[$Npc * 32 + 2] = $Flags }     # e.g. 0x40 for the undertaker, hidden (48h) until a member has died
[System.IO.File]::WriteAllBytes($p, $b)
$p = Join-Path $To "CURRGAME\AREA.DAT"
$b = [System.IO.File]::ReadAllBytes($p)
for ($i = 0; $i -lt 128; $i += 2) {
    if ($b[$i] -eq 17 -and $b[$i + 1] -eq 0) { $b[$i] = $Npc -band 0xFF; $b[$i + 1] = $Npc -shr 8 }
}
[System.IO.File]::WriteAllBytes($p, $b)
