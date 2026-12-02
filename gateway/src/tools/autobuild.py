"""
Regenerates the C++ of the decompiled Gateway functions and builds the port (gw_run.exe) into a build folder.  Functions whose generated C++ does not compile
are appended to reversing/excluded_functions.txt and the build is repeated (the host layer then has to provide them, or they are not needed).

    python autobuild.py [build folder]          default: c:\\dev\\legend\\temp\\gwgen  (git-ignored; executables there are not scanned by the virus scanner)

Run the result with the environment variables GW_GAME (game folder), GW_STRINGS (GATESTR.DAT), GW_KEYS (key script) and GW_MAXCALLS, see oracle/README.md.
"""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))        # c:\dev\legend\gateway
OUT = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else r"C:\dev\legend\temp\gwgen"
EXC = os.path.join(REPO, "reversing", "excluded_functions.txt")


def posix(path):
    """c:\\dev\\x -> /c/dev/x (the build script runs under sh)"""
    path = path.replace("\\", "/")
    return "/" + path[0].lower() + path[2:] if len(path) > 1 and path[1] == ":" else path


patched = os.path.join(tempfile.gettempdir(), "gw_patched_gatemain.asm")      # cache of the patched listing, see reversing/gw_decomp_setup.py
if os.path.exists(patched):
    os.remove(patched)
for attempt in range(4):
    r = subprocess.run(["sh", posix(os.path.join(HERE, "build_gen.sh")), posix(OUT), "--exclude", posix(EXC)], capture_output=True, text=True, errors="replace")
    log = r.stdout + r.stderr
    errs = sorted(set(int(m.group(1)) for m in re.finditer(r"functions\.cpp:(\d+):\d+: error", log)))
    print("attempt", attempt, "errors", len(errs), "link problems", len(re.findall(r"undefined reference", log)))
    if not errs:
        print(log[-300:])
        break
    lines = open(os.path.join(OUT, "functions.cpp"), errors="replace").read().split("\n")
    names = set()
    for e in errs:
        i = e - 1
        while i > 0 and not lines[i].startswith("// "):
            i -= 1
        names.add(lines[i][3:].strip())
    ex = [x.rstrip("\r") for x in open(EXC).read().split("\n") if x.strip()]
    new = [n for n in sorted(names) if n not in ex]
    print("excluding", new)
    if not new:
        print(log[-2000:])
        break
    open(EXC, "w", newline="").write("\n".join(ex + new) + "\n")
