#!/usr/bin/env python3
"""Generate src/tools/roomtrace_stubs.inc: thiscall stub functions for the engine vtables room DLLs call into.

  python tools/gen_trace_stubs.py

For every vtable (QGGame, QGScript, QGSound, QGMessageTree, QGCharacter interface) each slot gets a stub with the right
number of stack arguments, taken from the `retn N` of the slot's function in ida/QfG5.asm (MSVC __thiscall: callee pops).
Thunks that `jmp` to another function use that function's `retn`.  Slots whose arity cannot be found get 0 arguments and
are flagged '?' in the table (calling them from a room would unbalance the stack).
"""
import os, re
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
asm = open(os.path.join(root, "ida/QfG5.asm"), encoding="latin1").read().split("\n")

funcs = {}
name = None
for l in asm:
    m = re.match(r"([^\s;]+)\s+proc near", l)
    if m:
        name = m.group(1); funcs[name] = []
        continue
    if name: funcs[name].append(l)
    if re.search(r"\s+endp", l): name = None

def code(l): return re.sub(r"\s+", " ", l.split(";")[0]).strip()

def retn_of(sym, depth=0):
    f = funcs.get(re.sub(r"^(loc|off)_", "sub_", sym)) or funcs.get(sym)
    if not f or depth > 3: return None
    vals = set(); tail = None
    for l in f:
        c = code(l)
        m = re.match(r"retn(?: ([0-9A-F]+)h?)?$", c)
        if m:
            vals.add(int(m.group(1), 16) if m.group(1) else 0)
        m = re.match(r"jmp ([^\s;]+)$", c)
        if m and m.group(1) in funcs: tail = m.group(1)
    if vals: return max(vals)
    if tail: return retn_of(tail, depth + 1)
    return None

def vtable(label, max_slots):
    i = next((k for k, l in enumerate(asm) if l.startswith(label + " ")), None)
    if i is None: raise SystemExit("no vtable " + label)
    out = []
    first = True
    for l in asm[i:]:
        first = False
        if l.strip().startswith(";") or not l.strip(): continue
        m = re.search(r"^[^\s;]*\s+dd offset ", l)
        if m: m = re.search(r"dd offset ([^\s;]+)", l)
        if not m: break
        out.append(m.group(1))
        if len(out) >= max_slots: break
    return out

import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
# (class id, C++ name, vtable label (original or renamed), max slots)
CLASSES = [
    ("GAME", "QGGame", ["QGGame_vtbl", "off_50D718"], 162),
    ("SCRIPT", "QGScript", ["QGScript_vtbl", "off_50F0E0"], 135),
    ("SOUND", "QGSound", ["QGSound_vtbl", "off_50F468"], 23),
    ("TREE", "QGMessageTree", ["QGMessageTree_vtbl", "off_510BE8"], 3),
    ("CHAR", "QGCharacter", ["QGCharacter_vtbl", "off_508C58"], 64),
    ("PAGE", "QGPage", ["off_509670"], 40),
    ("EFFECT", "QGEffect", ["off_509AB0"], 5),        # what QGGame +0x21C makes; +0x10 sets how long it has left
    ("APP", "QGApp", ["QGApp_vtbl", "off_5083D0"], 20),
    ("HERO", "QGHeroChar", ["QGHeroChar_vtbl", "off_50A420"], 57),
    ("INV", "QGInventory", ["QGInventory_vtbl", "off_50D5D0"], 8),
    ("TALK", "QGTalkMgr", ["QGTalkMgr_vtbl", "off_50AC68"], 13),
    ("PLAYER", "QGPlayer", ["QGPlayer_vtbl", "off_50EAE0"], 64),
    ("CSUB", "QGCharacter_sub", ["off_508B48"], 68),
    ("PSUB", "QGPlayer_sub", ["QGPlayer_sub_vtbl", "off_50E9D0"], 70),
    ("MODEL", "QGModel", ["off_50DAE0"], 21),          # the 3-D model instance at world object +0x30
    ("WOBJ", "QGWorldObj7", ["off_509D78"], 40),       # QGGame +0x22C/+0x230 NewObj
    ("FREE", "QGFreeModel", ["off_510DF0"], 40),       # QGGame +0x10C NewQGFreeModel
    ("SYS", "QGSys566540", ["off_508338"], 10),
    ("RESMGR", "g_resMgr", ["off_509EB8"], 7),           # the subsystems QGGame caches, which rooms also call directly
    ("PARTICLES", "g_sys_5687A0", ["off_50E600"], 37),
    ("NAVMGR", "g_navMgr", ["off_50DF20"], 13),
    ("G2SUB", "G2Node_sub", ["off_50F460"], 2),        # +0x10 of sounds, scripts and graphics: {dtor, SetCallback(func, arg)}
    ("SCRIPT2", "QGScript", ["off_50DBF0"], 180),      # QGGame +0x30 NewQGScript: a subclass with more slots
    ("SCRIPT3", "QGScript", ["off_508F40"], 214),      # QGGame +0x34 NewQGScript: a subclass of that
    ("QGROOM", "QGRoom", ["QGRoom_vtbl", "off_50E370"], 8),
    ("VOICE", "QGCharacter_voice", ["off_5108D0"], 41),  # what QGCharacter_sub +0xD8 returns (character +0x608)
    ("GRAPHIC", "QGGraphic", ["off_50A510"], 16),       # QGGame +0x14 NewQGGraphic
    ("OBJECT2D", "QG2DObject", ["QG2DObject_vtbl", "off_510D60"], 22),     # what QGGame +0x00 WorldLookup finds
    ("PANORAMA", "QGPanorama", ["QGPanorama_vtbl", "off_50E348"], 16),     # QGRoom +0x24, the view shown
    ("MENUDLG", "QGMenuDlg", ["QGMenuDlg_vtbl", "off_5092A8"], 13),       # QGGame +0x80: the item list of shops and Ask-about windows
]
# the leading slots of a subclass keep the base class's names, which the probe tools look for
BASE = {"SCRIPT2": "SCRIPT", "SCRIPT3": "SCRIPT"}
names = {}
# IDA lays part of this vtable out as bytes, which vtable() cannot read
SLOTS = {"SYS": ["sub_41D160", "sub_41D1D0", "sub_41D360", "sub_41D380", "sub_41D3B0",
                 "sub_41D3E0", "sub_41D410", "sub_41D470", "Monster_Number", "sub_41E0F0"]}
game_names = {}
for r in open(os.path.join(root, "docs/game_vtable.tsv")):
    if r.startswith(("#", "slot")): continue
    p = r.rstrip("\n").split("\t")
    game_names[int(p[1], 16)] = p[3]
import re as _re
for l in open(os.path.join(root, "annotations/22_game_vtable_manual.tsv"), encoding="utf-8"):
    p = l.rstrip("\n").split("\t")
    m = _re.search(r"slot \+0x([0-9A-Fa-f]+)", p[3]) if len(p) > 3 else None
    if m and p[1].startswith("QGGame_"): game_names[int(m.group(1), 16)] = p[1][7:]

out = ["/* Generated by tools/gen_trace_stubs.py - do not edit. */\n"]
tables = []
# the same names and arities for the port's interpreted rooms (src/roomvm.h)
vm = ["/* Generated by tools/gen_trace_stubs.py - do not edit. */\n"]
for cid, cname, labels, n in CLASSES:
    syms = SLOTS.get(cid)
    for lab in [] if syms else labels:
        try:
            syms = vtable(lab, n); break
        except SystemExit:
            continue
    if syms is None: raise SystemExit("vtable not found for " + cname)
    rows = []
    for k, sym in enumerate(syms):
        r = retn_of(sym)
        # QGGame +0x64 ends in a jump into the talk manager (QGTalkMgr_Clear), so its pops are not to be seen; it takes nothing
        if r is None and cid == "GAME" and 4 * k == 0x64:
            r = 0
        nargs = (r // 4) if r is not None else (1 if k == 0 else 0)   # unknown slot 0 = scalar deleting destructor(flag)
        nm = game_names.get(4 * k) if cid == "GAME" else None
        if nm is None and cid in BASE and k < len(names[BASE[cid]]): nm = names[BASE[cid]][k]
        if nm is None: nm = sym
        rows.append((nm, nargs, r is None))
        params = "".join(", uint32_t a%d" % (i + 1) for i in range(nargs))
        vals = ", ".join("a%d" % (i + 1) for i in range(nargs)) or "0"
        out.append("static uint32_t __attribute__((thiscall)) s_%s_%d(void *self%s) { uint32_t v[] = {%s}; gFrame = __builtin_frame_address(0); return onCall(CLS_%s, %d, self, v, %d); }\n"
                   % (cid, k, params, vals, cid, k, nargs))
    names[cid] = [r[0] for r in rows]
    vm.append("static const VmSlot kSlots_%s[] = {\n" % cid)
    for k, (nm, na, unk) in enumerate(rows):
        vm.append('\t{"%s", %d},\n' % (nm, -1 if unk and k else na))
    vm.append("};\n")
    out.append("static const StubInfo tbl_%s[] = {\n" % cid)
    for k, (nm, na, unk) in enumerate(rows):
        out.append('\t{"%s", %d, %d, (void *)s_%s_%d},\n' % (nm, na, 1 if unk else 0, cid, k))
    out.append("};\n")
    tables.append((cid, cname, len(rows)))
# classes[] is indexed by the CLS_ constants of roomtrace.cpp
for i, (cid, _, _) in enumerate(tables):
    out.append('static_assert(CLS_%s == %d, "keep the enum in roomtrace.cpp in step with CLASSES");\n' % (cid, i))
out.append("static const ClassInfo classes[] = {\n")
for cid, cname, n in tables:
    out.append('\t{"%s", tbl_%s, %d},\n' % (cname, cid, n))
out.append("};\n")
vm.append("static const VmClass kClasses[] = {\n")
for cid, cname, n in tables:
    vm.append('\t{"%s", kSlots_%s, %d},\n' % (cname, cid, n))
vm.append("};\n")
open(os.path.join(root, "src/roomvm_slots.inc"), "w", newline="\n").write("".join(vm))
os.makedirs(os.path.join(root, "src/tools"), exist_ok=True)
open(os.path.join(root, "src/tools/roomtrace_stubs.inc"), "w", newline="\n").write("".join(out))
print("ok:", ", ".join("%s=%d" % (c, n) for c, _, n in tables))
unk = 0
