#!/bin/bash
# Creates slh.idb from scratch: flatten SLH.EXE's RTLink overlays, let IDA load and
# analyse the result, run init_idb.py. Never overwrites an existing database.
#   reversing/scripts/create_idb.sh
# Run from hoboken/. Leaves slh_decoded.exe and slh.idb here (both git-ignored).
set -e
IDAT="${IDAT:-/c/Program Files/IDA Pro 8.3/idat.exe}"
DECODE="${RTLINK_DECODE:-/c/dev/tools/rtlink_decode/msvc17/Debug/rtlink_decode.exe}"
[ -e slh.idb ] && { echo "slh.idb already exists - move it away first"; exit 1; }
# the tool looks for the exe's own bare name inside it, so run it from game/
( cd game && "$DECODE" SLH.EXE ../slh_decoded.exe >/dev/null )
python -I reversing/scripts/layout.py game/SLH.EXE slh_decoded.exe
mkdir -p ../temp/hoboken
WORK="$(mktemp -d ../temp/hoboken/idb.XXXXXX)"
cp slh_decoded.exe reversing/scripts/init_idb.py reversing/analysis/{overlays,stubs}.tsv "$WORK/"
( cd "$WORK" && timeout 900 "$IDAT" -A -c -L"ida.log" -S"init_idb.py" -o"slh.idb" slh_decoded.exe >/dev/null 2>&1 ) \
  || { echo "idat failed, see $WORK/ida.log"; tail -20 "$WORK/ida.log"; exit 1; }
if grep -A8 Traceback "$WORK/ida.log"; then echo "init_idb.py failed, see $WORK"; exit 1; fi
cp "$WORK/slh.idb" .
cat "$WORK/init_idb.log"
echo "created slh.idb (work files in $WORK)"
