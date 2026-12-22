param([Parameter(Mandatory)][string]$From, [Parameter(Mandatory)][string]$To, [Parameter(Mandatory)][string]$Edits)
# Copies the game directory $From to $To and sets bytes of CURRGAME\PARTY.DAT: $Edits is "offset=value,offset=value" (absolute file
# offsets, decimal or 0x..). Party member records are 100 bytes: record 10, 11, 12 start at 1000, 1100, 1200; within a record
# +1Bh status (0 well, 6 unconscious, 7..0Dh ailments, 0Eh up gone),
# +36h word the HP figure the temple screen labels "Max" (+38h: "Current"), +40h word armour, +42h word weapon, +35h flags.
# Header record 0: byte 32h = party flags (10h / 20h select the special strip pictures).
#   lose_equip : "1064=22,1066=76,1164=63,1166=0,1167=1,1264=227"
#   lose_flag10: "50=16,1064=22,1164=63"   lose_flag20: "50=32,1064=22,1066=76"   lose_flag30: "50=48,1164=63,1027=8"
#   lose_odd   : "1066=63,1164=32,1264=255"
#   lose_stat3 : "1027=8,1127=6,1227=0,1164=63,1166=0,1167=1"   lose_stat4: "1027=13,1127=14,1227=0"   lose_stat8: "1027=11,1127=9,1227=0"
# (each applied to the `lose` game directory, see README.md; the run is prog10_lose.txt)
if (Test-Path $To) { Remove-Item -Recurse -Force $To }
Copy-Item -Recurse $From $To
$p = Join-Path $To "CURRGAME\PARTY.DAT"
$b = [System.IO.File]::ReadAllBytes($p)
foreach ($e in $Edits.Split(",", [StringSplitOptions]::RemoveEmptyEntries)) {
    $kv = $e.Split("=")
    $b[[int]$kv[0]] = [byte][int]$kv[1]
}
[System.IO.File]::WriteAllBytes($p, $b)
