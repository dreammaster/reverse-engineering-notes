#!/bin/sh
# Screenshot comparison of the graphics layout:  run_shots.sh <keys file> [build folder] [--oracle]
# Runs the port on the key script (GW_SHOTS) into temp/pshots; with --oracle the original runs first (patched DOSBox, PowerShell) into temp/oshots.
# IGNORE="x0,y0,x1,y1 ..." lists rectangles of animated pictures (e.g. the blinking light of the first room: 285,57,300,72) and of the mouse cursor that DOSBox draws itself (318,238,335,260).
# Then compares shotNNN.ppm of both with shotcmp.py (5-6-5 bit colours, see oracle/README.md).
HERE="$(cd "$(dirname "$0")" && pwd)"
KEYS="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"; BUILD="${2:-/c/dev/legend/temp/gwgen3}"
T=/c/dev/legend/temp
GAME="$HERE/../game"
# the walks save games: every run starts from the save files that exist now (GATE*.SAV of the game folder) and puts them back afterwards
SAVES=$T/savebase; rm -rf $SAVES; mkdir -p $SAVES; cp "$GAME"/GATE*.SAV $SAVES/ 2>/dev/null
# a key script without the line "# NEEDS SAVES" runs without any save files (with saves the game asks "Do you want to RESTORE?" at the start)
hide_saves() { grep -q "^# NEEDS SAVES" "$KEYS" || rm -f "$GAME"/GATE*.SAV; }
restore_saves() { rm -f "$GAME"/GATE*.SAV; cp $SAVES/* "$GAME"/ 2>/dev/null; }
hide_saves
if [ "$3" = "--oracle" ]; then
	rm -rf $T/oshots
	powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "& '$(cygpath -w "$HERE")\run_original.ps1' -Keys '$(cygpath -w "$KEYS")' -ShotDir '$(cygpath -w $T/oshots)' -TimeoutSec ${TIMEOUT:-600}"
	restore_saves
	hide_saves
fi
rm -rf $T/pshots; mkdir -p $T/pshots
cp "$BUILD/gw_run.exe" "$BUILD/gw_run_shots.exe"
GW_SHOTS="$(cygpath -m $T/pshots)" GW_LOG=shots.port.txt GW_KEYS="$KEYS" GW_GAME="$GAME" GW_STRINGS="$GAME/GATESTR.DAT" GW_MAXCALLS=100000000 "$BUILD/gw_run_shots.exe" "$GAME/gatemain_decoded.exe" run > $T/shots.port.console.txt 2>&1
restore_saves
status=0
for f in $T/oshots/shot*.ppm; do
	[ -f "$f" ] || { echo "no oracle screenshots"; exit 1; }
	n=$(basename $f)
	echo -n "$n: "
	if [ -f $T/pshots/$n ]; then python "$HERE/../src/tools/shotcmp.py" cmp $f $T/pshots/$n $T/pshots/diff_${n%.ppm}.png $(for r in $IGNORE; do echo --ignore $r; done) || status=1; else echo "no port screenshot"; status=1; fi
done
exit $status
