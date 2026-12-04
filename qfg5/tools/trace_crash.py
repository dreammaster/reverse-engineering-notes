#!/usr/bin/env python3
"""python tools/trace_crash.py Room580 [before_bytes]  -- show the last trace lines and the disassembly around the crash."""
import re, subprocess, sys, os
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
n = sys.argv[1]; back = int(sys.argv[2]) if len(sys.argv) > 2 else 40
t = open(os.path.join(root, "ida/trace", n + ".txt"), errors="replace").read()
print("\n".join(t.split("\n\n")[0].split("\n")[-4:]))
m = re.search(r"EXCEPTION 0x\w+ at ([0-9A-Fa-f]+) \(access addr (\w+)\)", t)
if not m: sys.exit("no crash")
a = int(m.group(1), 16)
print("crash at %X access %s" % (a, m.group(2)))
out = subprocess.run(["C:/mingw32/bin/objdump.exe", "-d", "-M", "intel", "--start-address=0x%X" % (a - back), "--stop-address=0x%X" % (a + 8),
                      "d:/GOG Games/Quest for Glory 5/WData/Rooms/%s.dll" % n], capture_output=True, text=True).stdout
print("\n".join(l[:100] for l in out.split("\n")[-14:]))
