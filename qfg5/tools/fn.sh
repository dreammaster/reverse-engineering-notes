#!/bin/sh
# usage: fn.sh sub_41EBC0 [more...]  -- print a function from the exported asm, minus blank/comment-only noise
for f in "$@"; do
  sed -n "/^$f  *proc/,/^$f  *endp/p" "$(dirname "$0")/../ida/QfG5.asm" | grep -v -E '^\s*$|^; ---|^\s*;\s*$|align 10h'
done
