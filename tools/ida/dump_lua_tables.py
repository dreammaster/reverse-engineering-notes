"""Finds the luaL_Reg tables ({name, function} pairs ended by {0, 0}) of a 32 bit PE and writes them to build/tww/lua_tables.txt.

Run headlessly (noexport): tools/ida/run_ida_script.ps1 -Idb tww\\TWWU -ScriptName dump_lua_tables.py -NoExport
Each table is written as "table <address> <n entries>" then one "<name> <function address>" line for each entry.
"""
import idautils
import idc
import ida_bytes
import ida_funcs
import ida_segment

OUT = r"C:\dev\visionnaire\build\tww\lua_tables.txt"


def read_cstring(ea, limit=64):
    if ea == 0 or not ida_segment.getseg(ea):
        return None
    text = bytearray()

    for i in range(limit):
        b = ida_bytes.get_byte(ea + i)

        if b == 0:
            break

        if b < 0x20 or b > 0x7E:
            return None

        text.append(b)
    else:
        return None

    if not text:
        return None

    return text.decode("ascii")


def is_code(ea):
    seg = ida_segment.getseg(ea)

    return seg is not None and idc.get_segm_name(ea) == ".text"


def is_name(text):
    return text is not None and all(c.isalnum() or c in "_.:" for c in text) and not text[0].isdigit()


tables = []

for seg in idautils.Segments():
    if idc.get_segm_name(seg) not in (".data", ".rdata"):
        continue

    ea = seg
    end = idc.get_segm_end(seg)

    while ea < end - 8:
        name = read_cstring(ida_bytes.get_dword(ea))
        func = ida_bytes.get_dword(ea + 4)

        if is_name(name) and is_code(func):
            start = ea
            entries = []

            while ea < end - 8:
                name = read_cstring(ida_bytes.get_dword(ea))
                func = ida_bytes.get_dword(ea + 4)

                if is_name(name) and is_code(func):
                    entries.append((name, func))
                    ea += 8
                else:
                    break

            terminated = ea < end - 8 and ida_bytes.get_dword(ea) == 0 and ida_bytes.get_dword(ea + 4) == 0

            if len(entries) >= 1 and terminated:
                tables.append((start, entries))

            ea += 4
        else:
            ea += 4

with open(OUT, "w") as out:
    total = 0

    for start, entries in tables:
        out.write("table 0x%x %d\n" % (start, len(entries)))

        for name, func in entries:
            out.write("%s 0x%x\n" % (name, func))
            total += 1

    out.write("# %d tables, %d entries\n" % (len(tables), total))

print("lua tables:", len(tables))
