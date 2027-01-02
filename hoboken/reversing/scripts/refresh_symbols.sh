#!/bin/bash
# Writes gen/symbols.tsv (git-ignored) from slh.idb, for gen_logic.py. Run from hoboken/, IDA closed.
set -e
WORK="$(mktemp -d)"; ROOT="$(pwd)"
cp slh.idb "$WORK/work.idb"; cp reversing/scripts/export_symbols.py "$WORK/"
( cd "$WORK" && timeout 280 "/c/Program Files/IDA Pro 8.3/idat.exe" -A -S"export_symbols.py symbols.tsv" work.idb >/dev/null 2>&1 )
mkdir -p gen && cp "$WORK/symbols.tsv" "$ROOT/gen/symbols.tsv"
rm -rf "$WORK"
