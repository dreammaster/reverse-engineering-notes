param([Parameter(Mandatory)][string]$From, [Parameter(Mandatory)][string]$To)
# Makes the game directory of prog10_won.txt: $From (game_asm) copied to $To with
#  - PARTY.DAT: the three party members' current and maximum HP words (records 10-12, offsets +54 / +56) set to 250;
#  - NPC.DAT record 351 (the ants, 32 bytes each): bytes 12-13 (hit points) = 1, byte 17 (defence) = 1;
#  - PROG10.EXE: the formation table of encounter 2 (the ant fight, DS:87A0h = file offset 15540h, three groups of eight bytes) cut
#    to one ant: the first count of each group = 1 and its other slots cleared.
# test_game must be run with YENDOR1_GAME_DIR = $To (the port reads PROG10's data from the game directory too).
if (Test-Path $To) { Remove-Item -Recurse -Force $To }
Copy-Item -Recurse $From $To
$p = Join-Path $To "CURRGAME\PARTY.DAT"; $b = [System.IO.File]::ReadAllBytes($p)
foreach ($o in 1054, 1056, 1154, 1156, 1254, 1256) { $b[$o] = 250; $b[$o + 1] = 0 }
[System.IO.File]::WriteAllBytes($p, $b)
$p = Join-Path $To "CURRGAME\NPC.DAT"; $b = [System.IO.File]::ReadAllBytes($p); $o = 351 * 32
$b[$o + 12] = 1; $b[$o + 13] = 0; $b[$o + 17] = 1
[System.IO.File]::WriteAllBytes($p, $b)
$p = Join-Path $To "PROG10.EXE"; $b = [System.IO.File]::ReadAllBytes($p); $o = 0x15540
foreach ($g in 0, 8, 16, 24) { $b[$o + $g] = 1; foreach ($k in 2..7) { $b[$o + $g + $k] = 0 } }
$b[$o + 0] = 1
[System.IO.File]::WriteAllBytes($p, $b)
