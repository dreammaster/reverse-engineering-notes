#!/bin/bash
# BinDiff of two databases, headless and on copies: exports both, diffs them.
#   reversing/scripts/bindiff.sh ../shannara/Shannara.idb Dgate.idb ../temp/dgate/shan_vs_dg.BinDiff
# First = the database with the names, second = the one to receive them; feed the
# result to make_bindiff_names.py. Needs the BinExport plugin (comes with BinDiff 8).
set -e
IDAT="${IDAT:-/c/Program Files/IDA Pro 8.3/idat.exe}"
BD="${BD:-/c/Program Files/BinDiff/bin/bindiff.exe}"
mkdir -p ../temp/dgate
WORK="$(mktemp -d ../temp/dgate/bindiff.XXXXXX)"
mkdir "$WORK/1" "$WORK/2"
cp "$1" "$WORK/1/primary.idb"; cp "$2" "$WORK/2/secondary.idb"
export_one() { ( cd "$WORK/$1" && timeout 280 "$IDAT" -A -Lida.log -OBinExportModule:$2.BinExport -OBinExportAutoAction:BinExportBinary $2.idb >/dev/null 2>&1 || true
                 [ -s $2.BinExport ] || { echo "export of $2 failed, see $WORK/$1/ida.log"; exit 1; } ) }
export_one 1 primary & P=$!
export_one 2 secondary
wait $P
( cd "$WORK" && "$BD" --primary 1/primary.BinExport --secondary 2/secondary.BinExport --output_dir . | grep -E "Similarity|rror" )
cp "$WORK/primary_vs_secondary.BinDiff" "$3"
