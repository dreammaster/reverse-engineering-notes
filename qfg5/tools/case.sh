#!/bin/bash
# usage: case.sh <func> <jumptable-addr-hex> <case...>   prints the body of switch cases from ida/QfG5.asm
f=$1; jt=$2; shift 2
for c in "$@"; do
  echo "=== case $c"
  bash "$(dirname "$0")/fn.sh" $f | awk -v pat="jumptable [0-9A-F]+ case $c([^0-9]|\$)|cases [0-9,-]*\b$c\b" '
    /jumptable [0-9A-F]+ case/ {inside=0}
    $0 ~ ("jumptable " "[0-9A-F]+" " case " "'$c'" "($|[^0-9])") || $0 ~ ("jumptable [0-9A-F]+ cases [^;]*\<'$c'\>") {inside=1}
    inside {print}' | grep -vE "^\s*(;|$)" | head -40
done
