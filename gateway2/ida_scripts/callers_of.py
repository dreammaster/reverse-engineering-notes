"""Read-only: lists callers of the address in env CALLEE (hex) with the 12 instructions before each call, to %TEMP%\gw_dump.txt."""
import os

import idautils
import idc

t = int(os.environ["CALLEE"], 16)
out = open(os.path.join(os.environ["TEMP"], "gw_dump.txt"), "w")
for r in idautils.CodeRefsTo(t, 0):
    out.write("--- caller at %05X (%s)\n" % (r, idc.get_func_name(r)))
    p = r
    lines = []
    for _ in range(12):
        p = idc.prev_head(p)
        lines.append("%05X  %s" % (p, idc.GetDisasm(p)))
    out.write("\n".join(reversed(lines)) + "\n%05X  %s\n" % (r, idc.GetDisasm(r)))
out.close()
print("done")
