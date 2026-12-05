"""
Lists the generated functions that do not compile: runs g++ -fsyntax-only on <build dir>/functions.cpp, maps every error line to the function it is in (each
function is preceded by a `// name` comment line) and writes the names to the exclusion file for gen_cpp.py --exclude.

    python find_bad_functions.py <build dir> <exclusion file> [extra g++ flags, e.g. -DGW_GAME2]

Repeat (regenerate with the list, run again) until the list stays the same: excluding a function can expose errors in code that used it.
"""
import os
import re
import subprocess
import sys

build, out = sys.argv[1], sys.argv[2]
extra = sys.argv[3:]
src = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
cmd = ["g++", "-std=c++11", "-fsyntax-only", "-w", "-fexceptions", "-fno-rtti", "-fmax-errors=0", "-I" + build, "-I" + src, "-I" + src + "/gateway",
       "-I" + os.path.join(src, "..", "..", "xanth", "src")] + extra + [os.path.join(build, "functions.cpp")]
res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
text = res.stdout.decode("utf-8", "replace")
lines = open(os.path.join(build, "functions.cpp"), encoding="utf-8", errors="replace").read().split("\n")
starts = []
for i, l in enumerate(lines):
    m = re.match(r"^// (\S+)$", l)
    if m:
        starts.append((i + 1, m.group(1)))


def owner(line):
    name = None
    for n, nm in starts:
        if n > line:
            break
        name = nm
    return name


bad = set()
for m in re.finditer(r"functions\.cpp:(\d+):\d+: error", text):
    n = owner(int(m.group(1)))
    if n:
        bad.add(n)
old = set(open(out).read().split()) if os.path.exists(out) else set()
allbad = old | bad
open(out, "w").write("\n".join(sorted(allbad)) + "\n")
print("%d errors in %d functions (%d new, %d in the list)" % (len(re.findall(r": error", text)), len(bad), len(bad - old), len(allbad)))
