"""
Debug aid: copies the generated functions.cpp to functions_dbg.cpp and makes the named functions print their arguments and every `return` (with its line number in the
generated function) on stderr.  Build it with the g++ line from tools/build_gen.sh (only functions.cpp is replaced) and run the harness with it.

    python debug_returns.py <build folder> function [function ...]
"""
import os
import re
import sys

out = sys.argv[1]
names = sys.argv[2:]
src = open(os.path.join(out, "functions.cpp"), newline="", errors="replace").read().replace("\r\n", "\n").split("\n")
res = ["#include <cstdio>"]
cur = None
n = 0
for line in src:
    m = re.match(r"^// (\w+)$", line)
    if m:
        cur = m.group(1)
        n = 0
    if cur in names:
        if "traceEnter(" in line and "if (g_traceFn)" in line:
            res.append(line)
            res.append('\tfprintf(stderr, "[ENTER %s] %%llx %%llx %%llx\\n", (long long)p0, (long long)p1, (long long)p2);' % cur)
            continue
        mm = re.match(r"^(\s*)return (.*);$", line)
        if mm:
            n += 1
            res.append('%s{ intptr_t rv_ = (intptr_t)(%s); fprintf(stderr, "[RET %s #%d] %%llx\\n", (long long)rv_); return rv_; }' % (mm.group(1), mm.group(2), cur, n))
            continue
    res.append(line)
open(os.path.join(out, "functions_dbg.cpp"), "w", newline="\n").write("\n".join(res))
print("written")
