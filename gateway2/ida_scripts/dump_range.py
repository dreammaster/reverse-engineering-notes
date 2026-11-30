"""
Read-only: writes the disassembly of an address range to %TEMP%\gw_dump.txt. Range from environment variables DUMP_START / DUMP_END (hex).
"""
import os

import idc

a = int(os.environ["DUMP_START"], 16)
e = int(os.environ["DUMP_END"], 16)
out = open(os.path.join(os.environ["TEMP"], "gw_dump.txt"), "w")
ea = a
while ea < e and ea != idc.BADADDR:
    out.write("%05X  %s\n" % (ea, idc.GetDisasm(ea)))
    ea = idc.next_head(ea)
out.close()
print("dumped")
