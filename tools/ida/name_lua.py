"""Names the Lua binding functions of the TWW database: the C functions of the globals (build/tww/lua_globals.txt), of the two method tables
(build/tww/lua_tables.txt: 0x688498 is Visionaire.Sprite, 0x688740 is Visionaire.TVisionaireObject) and the Lua API functions that the registration
code shows. The names are invented ("lua_" + the Lua name), the evidence is the registration (the strings), not a symbol."""
import idc
import ida_name

NAMES = {
    0x578600: "lua_pushnumber",
    0x5787E0: "lua_pushcclosure",
    0x578DA0: "lua_setfield",
    0x579C80: "luaL_newmetatable",
    0x58DE10: "Lua_RegisterEnumConstants",
    0x58F1C0: "Lua_RegisterEmptyObject",
    0x59F690: "Lua_RegisterSprite",
}
TABLES = {0x688498: "Sprite", 0x688740: "VisionaireObject"}


def put(ea, name):
    if ea and ida_name.set_name(ea, name, ida_name.SN_NOWARN | ida_name.SN_CHECK):
        return 1
    print("could not name 0x%x %s" % (ea, name))
    return 0


count = 0

for ea, name in NAMES.items():
    count += put(ea, name)

for line in open(r"C:\dev\visionnaire\build\tww\lua_globals.txt"):
    words = line.split()

    if len(words) == 3 and words[0] not in ("None",) and words[1] != "?" and words[0] in (
            "startAction", "stopAction", "startAnimation", "stopAnimation", "getVolume", "setVolume", "getObject", "getTime", "createSprite"):
        count += put(int(words[1], 16), "lua_" + words[0])

table = None

for line in open(r"C:\dev\visionnaire\build\tww\lua_tables.txt"):
    words = line.split()

    if not words or words[0] == "#":
        continue

    if words[0] == "table":
        table = TABLES.get(int(words[1], 16))
    elif table:
        count += put(int(words[1], 16), "lua_%s_%s" % (table, words[0]))

print("named", count)
