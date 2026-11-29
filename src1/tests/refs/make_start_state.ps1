param([Parameter(Mandatory)][string]$From, [Parameter(Mandatory)][string]$To, [int]$Area = 0, [int]$X = 0, [int]$Y = 0, [int]$Facing = 0x17)
# Copies the game directory $From (e.g. "game_asm", the assembled party) to $To and sets the party's start place in
# CURRGAME\PARTY.DAT record 0: byte 22h = area (0 world, 1 town, 2 mine), 23h = x, 24h = y, word 36h = facing (17h up, 21h right,
# 0Dh left, 03h down). SW starts PROG4 there instead of in the tavern.
#   game_mine : -Area 2 -X 32 -Y 30 -Facing 0x17   (prog4_mine.txt)
#   game_chest: -Area 0 -X 26 -Y 14 -Facing 0x17   (prog15_chest.txt: the buried chest at world (26, 13) is the cell ahead)
if (Test-Path $To) { Remove-Item -Recurse -Force $To }
Copy-Item -Recurse $From $To
$p = Join-Path $To "CURRGAME\PARTY.DAT"
$b = [System.IO.File]::ReadAllBytes($p)
$b[0x22] = $Area; $b[0x23] = $X; $b[0x24] = $Y; $b[0x36] = $Facing; $b[0x37] = 0
[System.IO.File]::WriteAllBytes($p, $b)
