#!/bin/sh
# Runs the port on a command list and compares its transcript with an existing oracle transcript (game/<name>.txt):  run_port.sh <name> [build folder]
HERE="$(cd "$(dirname "$0")" && pwd)"
NAME="$1"; BUILD="${2:-/c/dev/legend/temp/gwgen}"
GAME="$HERE/../game"
python "$HERE/make_keys.py" "$HERE/walks/$NAME.txt" "$NAME" > /dev/null
rm -f "$GAME/$NAME.port.txt"
cp "$BUILD/gw_run.exe" "$BUILD/gw_run_$NAME.exe"
GW_LOG="$NAME.port.txt" GW_KEYS="$HERE/walks/$NAME.port.keys" GW_GAME="$GAME" GW_STRINGS="$GAME/GATESTR.DAT" GW_MAXCALLS=100000000 "$BUILD/gw_run_$NAME.exe" "$GAME/gatemain_decoded.exe" run > "$BUILD/$NAME.port.console.txt" 2>&1
python "$HERE/compare.py" "$GAME/$NAME.txt" "$GAME/$NAME.port.txt" | tail -${TAILN:-1}
