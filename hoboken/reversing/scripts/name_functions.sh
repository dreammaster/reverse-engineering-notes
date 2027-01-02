#!/bin/bash
# Matches a freshly created slh.idb against Xanth's database and applies the names.
# Run from hoboken/ right after create_idb.sh (it needs the sub_ names to be untouched).
set -e
IDAT="${IDAT:-/c/Program Files/IDA Pro 8.3/idat.exe}"
XANTH="${XANTH:-../xanth/xanth.idb}"
MATCH=../shannara/reversing/scripts
mkdir -p ../temp/hoboken
W="$(mktemp -d ../temp/hoboken/match.XXXXXX)"
cp slh.idb "$W/slh.idb"; cp "$XANTH" "$W/x.idb"
cp $MATCH/{extract_func_features.py,match_engines.py} "$W/"
bash reversing/scripts/bindiff.sh "$XANTH" slh.idb "$W/bindiff.BinDiff"
( cd "$W" && "$IDAT" -A -S"extract_func_features.py slh.json" slh.idb >/dev/null 2>&1 || true
  "$IDAT" -A -S"extract_func_features.py x.json" x.idb >/dev/null 2>&1 || true
  python -I match_engines.py x.json slh.json matches.json | tail -1 )
python reversing/scripts/make_names.py "$W/bindiff.BinDiff" "$W/matches.json" reversing/analysis/names_slh.tsv
bash reversing/scripts/apply_to_idb.sh slh.idb reversing/scripts/apply_names.py --export slh.asm
# names from the object, exit and verb tables (the committed TSVs in reversing/analysis)
bash reversing/scripts/apply_to_idb.sh slh.idb reversing/scripts/apply_tables.py --export slh.asm
