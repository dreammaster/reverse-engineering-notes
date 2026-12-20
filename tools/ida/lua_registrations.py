"""Finds the Lua globals that the engine registers one by one ("push offset function; call lua_pushcclosure; push offset name; call lua_setfield")
and writes "name function caller" lines to build/tww/lua_globals.txt. The addresses of lua_pushcclosure and lua_setfield are the ones of this database."""
import idautils
import idc

PUSHCCLOSURE = 0x5787E0
SETFIELD = 0x578DA0
OUT = r"C:\dev\visionnaire\build\tww\lua_globals.txt"


def string_at(ea):
    raw = idc.get_strlit_contents(ea)
    return raw.decode("ascii", "replace") if raw else None


def push_offset(ea):
    if idc.print_insn_mnem(ea) == "push" and idc.get_operand_type(ea, 0) == idc.o_imm:
        return idc.get_operand_value(ea, 0)
    return None


found = []

for ref in idautils.CodeRefsTo(PUSHCCLOSURE, 0):
    # the function that is pushed: the nearest "push offset" before the call that is code
    func = None
    ea = ref

    for _ in range(8):
        ea = idc.prev_head(ea)
        value = push_offset(ea)

        if value is not None and idc.get_segm_name(value) == ".text":
            func = value
            break

    # the name: the nearest "push offset <string>" after the call, before the setfield call
    name = None
    ea = ref

    for _ in range(10):
        ea = idc.next_head(ea, ref + 64)

        if ea == idc.BADADDR:
            break

        if idc.print_insn_mnem(ea) == "call" and idc.get_operand_value(ea, 0) == SETFIELD:
            break

        value = push_offset(ea)

        if value is not None and idc.get_segm_name(value) in (".rdata", ".data"):
            text = string_at(value)

            if text:
                name = text

    found.append((name, func, ref))

found.sort(key=lambda item: item[2])

with open(OUT, "w") as out:
    for name, func, ref in found:
        out.write("%s %s 0x%x\n" % (name, ("0x%x" % func) if func else "?", ref))

print("registrations:", len(found))
