#!/bin/bash
# Creates an IDB from scratch: cut the LE image out of a bound EXE, let IDA load and
# analyse it, run init_idb.py. Never overwrites an existing database.
#   reversing/scripts/create_idb.sh game/DGATE/DGATE.EXE Dgate
# Run from dgate/. Leaves Dgate.LE and Dgate.idb here (both git-ignored).
# Uses a private work directory, so several databases can be built at the same time.
set -e
EXE="$1"; NAME="$2"
IDAT="${IDAT:-/c/Program Files/IDA Pro 8.3/idat.exe}"
[ -n "$NAME" ] || { echo "usage: create_idb.sh EXE NAME"; exit 1; }
[ -e "$NAME.idb" ] && { echo "$NAME.idb already exists - move it away first"; exit 1; }
mkdir -p ../temp/dgate
WORK="$(mktemp -d ../temp/dgate/idb.XXXXXX)"
python -I reversing/scripts/extract_le.py "$EXE" "$WORK/$NAME.LE"
cp reversing/scripts/init_idb.py "$WORK/"
( cd "$WORK" && timeout 540 "$IDAT" -A -c -L"ida.log" -S"init_idb.py" -o"$NAME.idb" "$NAME.LE" >/dev/null 2>&1 ) \
  || { echo "idat failed, see $WORK/ida.log"; tail -20 "$WORK/ida.log"; exit 1; }
if grep -A8 Traceback "$WORK/ida.log"; then echo "init_idb.py failed, see $WORK"; exit 1; fi
cp "$WORK/$NAME.LE" "$WORK/$NAME.idb" .
cat "$WORK/init_idb.log"
echo "created $NAME.idb (work files in $WORK)"
