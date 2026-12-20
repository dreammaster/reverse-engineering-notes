"""Reads the numeric globals that the engine sets ("fld ds:<double>; lua_pushnumber; push offset <name>; lua_setfield") in 0x58de10-0x58f235
and writes "name value" lines in the order of the code to build/tww/lua_enums.txt."""
import struct

import idc
import ida_bytes

START, END = 0x58DE10, 0x58F235
SETFIELD = 0x578DA0
OUT = r"C:\dev\visionnaire\build\tww\lua_enums.txt"

ea = START
last_value = None
last_name = None
rows = []

while ea < END:
    mnem = idc.print_insn_mnem(ea)

    if mnem == "fld":
        for operand in (0, 1):
            if idc.get_operand_type(ea, operand) == idc.o_mem:
                address = idc.get_operand_value(ea, operand)
                last_value = struct.unpack("<d", ida_bytes.get_bytes(address, 8))[0]
    elif mnem == "fldz":
        last_value = 0.0
    elif mnem == "fld1":
        last_value = 1.0
    elif mnem == "push" and idc.get_operand_type(ea, 0) == idc.o_imm:
        value = idc.get_operand_value(ea, 0)

        if idc.get_segm_name(value) in (".rdata", ".data"):
            raw = idc.get_strlit_contents(value)

            if raw:
                last_name = raw.decode("ascii", "replace")
    elif mnem == "call" and idc.get_operand_value(ea, 0) == SETFIELD:
        rows.append((last_name, last_value))

    ea = idc.next_head(ea, END)

with open(OUT, "w") as out:
    for name, value in rows:
        out.write("%s %s\n" % (name, value))

print("enums:", len(rows))
