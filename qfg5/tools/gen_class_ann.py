#!/usr/bin/env python3
"""Name the vtables of the classes behind the most used QGGame factory slots, from ida/QfG5.asm (no IDA needed).

  python tools/gen_class_ann.py

Writes annotations/23_classes.tsv (applied by `ida.py apply`) and src/qfg5_classes.h.
Classes (see docs/classes.md):  G2Node, QGScript / QGScriptAtom, QGMessageTree, QGSound, QGCharacter.
"""
import os, re, collections, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from script_types import TYPES
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
asm = open(os.path.join(root, "ida/QfG5.asm"), encoding="latin1").read().split("\n")

# Once annotations are applied the asm shows names instead of sub_XXXXXX: resolve them through the annotation files.
name2addr = {}
for fn in sorted(os.listdir(os.path.join(root, "annotations"))):
    for l in open(os.path.join(root, "annotations", fn), encoding="utf-8"):
        p = l.rstrip("\n").split("\t")
        if len(p) >= 2 and not l.startswith("#") and re.match(r"^[0-9A-F]{6}$", p[0]):
            name2addr[p[1]] = p[0]
alias = {"off_50F0E0": "QGScript_vtbl", "off_50F0C0": "QGScriptAtom_vtbl", "off_510BE8": "QGMessageTree_vtbl",
         "off_50F468": "QGSound_vtbl", "off_508C58": "QGCharacter_vtbl"}

def vtable(label, n):
    i = next((k for k, l in enumerate(asm) if l.startswith(label + " ")), None)
    if i is None:
        i = next(k for k, l in enumerate(asm) if l.startswith(alias[label] + " "))
    out = []
    for l in asm[i:]:
        if l.strip().startswith(";"): continue
        m = re.search(r"dd offset (\w+)", l)
        if not m or len(out) >= n: break
        out.append(m.group(1))
    return out

def addr(sym):
    m = re.match(r"(?:sub|loc|off|nullsub)_([0-9A-F]{6})$", sym)
    if m: return m.group(1)
    return name2addr.get(sym)

funcs = {}
name = None
for l in asm:
    m = re.match(r"(\w+)\s+proc near", l)
    if m: name = m.group(1); funcs[name] = []; continue
    if name: funcs[name].append(l)
    if re.search(r"\s+endp", l): name = None

def body(sym):
    return [re.sub(r"\s+", " ", l.split(";")[0].strip()) for l in funcs.get(sym, []) if l.split(";")[0].strip()]

ann = []      # (addr, name, comment)
seen = set()
names = set()
def add(sym, nm, comment):
    a = addr(sym)
    if not a or a in seen: return
    if nm in names: nm = "%s_%s" % (nm, a)      # same step type created by several helpers: disambiguate by address
    seen.add(a); names.add(nm); ann.append((a, nm, comment))

# ---------------------------------------------------------------- QGScript (vtable 0x50F0E0, 135 slots)
SCRIPT_N = 135
sv = vtable("off_50F0E0", SCRIPT_N)
manual_script = {
    0x000: ("QGScript_dtor", "scalar deleting destructor; cancels every atom (sub_4BB8A0) and frees the atom array"),
    0x004: ("G2Node_Unlink", "G2Node base: unlink from owner list (+4 prev, +8 next, +0xC owner). Shared by QGScript/QGSound/QGCharacter"),
    0x008: ("QGScript_Start", "appends the script to the active script list g_app+0x158, then calls Update(0)"),
    0x010: ("QGScript_Cancel", "runs the per-atom cancel handler (sub_4BB8A0) on every pending atom"),
    0x01C: ("QGScript_Rewind", "(?) re-times all atoms relative to now"),
    0x024: ("QGScript_Update", "Update(relative): fires every due atom; for each completed atom calls the callback at +0x24 (or G2Node slot 4 when none)"),
    0x028: ("QGScript_SetCallback", "[this+0x24] = cb: int (*cb)(QGScriptAtom*) - room DLL function called when an atom fires. 146 uses / 24 DLLs"),
    0x03C: ("QGScript_AddAtom", "AddAtom(time, delay, type, p48, p50, p58, p68, p70) -> QGScriptAtom*; appends a 0x78 byte atom. All typed helpers below funnel here"),
    0x0B0: ("QGScript_AddAtomString", "type 0x14 with a 0x400 byte string buffer copied from arg (operator_new)"),
    0x0D0: ("QGScript_LockControls", "atom 0x31: ++g_app->hero(+0x144)->+0x58C (input lock count). THE most used script helper (182 uses / 26 DLLs)"),
    0x0D8: ("QGScript_GameLockDec", "atom 0x33 with p48 = 0: --g_game+8 (game busy counter)"),
    0x0DC: ("QGScript_GameLockInc", "atom 0x33 with p48 = 1: ++g_game+8"),
    0x1F4: ("QGScript_SetRegionState_1", "atom 0x5E mode +1 on navMgr region p48: enable (set bit 0, clear 0x1000). 14 uses / 1 DLL"),
    0x1F8: ("QGScript_SetRegionState_0", "atom 0x5E mode 0: clear flags 0x1001. 20 uses / 5 DLLs"),
    0x1FC: ("QGScript_SetRegionState_m1", "atom 0x5E mode -1: set flag 0x1000"),
    0x13C: ("QGScript_Add_3C", "atom 0x3C (shared with 0x45/0x46: slots +0x16C/+0x170): calls target vtbl+0x70 (generic command). 18 uses / 3 DLLs"),
    0x0D4: ("QGScript_UnlockControls", "atom 0x32: --lock counter (clamped at 0) and re-enables input when it reaches 0 (12 uses)"),
}
step_const = {}
for k, sym in enumerate(sv):
    off = 4 * k
    if off in manual_script:
        nm, c = manual_script[off]
        add(sym, nm, ("QGScript slot +0x%03X: %s" % (off, c)) if off != 4 else c)
        continue
    pushes = []; typ = None
    for b in body(sym):
        if b.startswith("push"): pushes.append(b.split(None, 1)[1].strip())
        if re.match(r"call\s+dword ptr \[eax\+3Ch\]", b) and len(pushes) >= 3:
            t = pushes[-8:][::-1][2]
            typ = int(t[:-1], 16) if t.endswith("h") else (int(t) if t.isdigit() else None)
            break
    step_const[off] = typ
    if typ is not None:
        if typ in TYPES:
            nm, desc = TYPES[typ]
            add(sym, "QGScript_Add" + nm if not nm[0].isupper() else "QGScript_" + nm,
                "QGScript slot +0x%03X: adds a step of type 0x%02X: %s" % (off, typ, desc))
        else:
            add(sym, "QGScript_Add_%02X" % typ,
                "QGScript slot +0x%03X: typed helper, adds an atom of step type 0x%02X (see docs/script_step_types.tsv)" % (off, typ))
add("off_50F0E0", "QGScript_vtbl", "QGScript vtable, 135 slots (0x218 bytes of slots)")
add("off_50F0C0", "QGScriptAtom_vtbl", "QGScriptAtom vtable (0x78 byte step records of a QGScript; slot 2 = QGScriptAtom_Execute 0x4B9910)")
add("sub_4B7030", "QGScript_ctor", "QGScript(int numAtoms): 0x3C bytes - +4/+8/+0xC G2Node links, +0x10/+0x1C secondary vtables, +0x20,+0x24 callback, +0x28 atoms*, +0x2C next free atom*, +0x30 capacity, +0x34 count; atoms are 0x78 bytes")
add("sub_4BB8A0", "QGScriptAtom_Cancel", "per-atom cancel/cleanup: undoes input locks (types 0x2B..0x33) and releases objects created by the atom")
add("sub_4BB760", "QGScript_EvalPosition", "(?) interpolation helper used by Update for the 0x88000000.. timing modes")

# ---------------------------------------------------------------- QGMessageTree (vtable 0x510BE8)
add("off_510BE8", "QGMessageTree_vtbl", "QGMessageTree vtable: +0 dtor, +4 GetValue, +8 NextIndex")
add("sub_4D59A0", "QGMessageTree_ctor", "QGMessageTree: binary search tree of message nodes (root at +8, left +0x2DC, right +0x2E0)")
add("sub_4D5970", "QGMessageTree_dtor", "scalar deleting destructor")
add("sub_4D5D60", "QGMessageTree_GetValue", "GetValue(noun, verb, cond, seq) -> node->+0x2D8 (0 if the key is missing). 65 uses / 22 DLLs")
add("sub_4D5E00", "QGMessageTree_NextIndex", "NextIndex(noun, verb, cond, short *type): picks which sub-message of the node to play; node +0xC type 0 = sequential (wraps to 0), 1 = sequential (wraps to 1), 2 = random (g_app vtbl+8 rand); +0xE count, +0x2C8 current")
add("sub_4D5FC0", "QGMessageTree_FindNode", "FindNode(noun, verb, cond, seq): descends the tree comparing 4 shorts (sub_4D6460 = CompareKey); nodes are 0x2E4 bytes")
add("sub_4D6460", "QGMessageTree_CompareKey", "compares the 4 short key (noun, verb, cond, seq) with a node")

# ---------------------------------------------------------------- QGSound (vtable 0x50F468, 0x28 bytes, factory slot +0xB4)
snd = {
    0x00: ("QGSound_dtor", "scalar deleting destructor"),
    0x28: ("QGSound_v028", "forwards to the sound impl (+0x1C): sub_4BFCA0"),
    0x2C: ("QGSound_Load", "(?) forwards to sub_4BF6E0 on the impl: QGFile_Seek/Read the sound data and build the buffers. 60 uses / 20 DLLs"),
    0x30: ("QGSound_v030", "(?) forwards (arg, flag) to impl sub_4BF800"),
    0x34: ("QGSound_Play", "sets impl+0x4A (playing) = 1 and starts playback (sub_4BF840); frees itself if it was not already playing (?)"),
    0x40: ("QGSound_SetLoop", "(?) [impl+0x88] = arg (31 uses / 17 DLLs)"),
    0x44: ("QGSound_SetPosition", "(?) [impl+0x98/0x9C] = double arg; re-applies via sub_4BF990 (reads/pans/volume). 45 uses / 18 DLLs"),
    0x48: ("QGSound_FadeTo", "(?) FadeTo(a, b, ms) (QGGame_StopMusic calls it with (0, 0, ms)) -> sub_4BF8C0 which calls Play (sub_4BF840) and sub_4BF990. Most used sound slot: 66 uses / 13 DLLs"),
    0x4C: ("QGSound_Reset", "impl+0xC8 = 0, this+0x20 = 0"),
    0xD00: ("QGSound_IsPlaying", ""),
}
sndv = vtable("off_50F468", 23)
add("off_50F468", "QGSound_vtbl", "QGSound vtable (23 slots). Object: G2Node base, +0x10 secondary vtable, +0x1C impl (0x200 or 0x174 bytes: playing flag at impl+0x4A)")
add("sub_4C0DC0", "QGSound_ctor", "QGSound(a, b): 0x28 bytes from g_heap_Sound's factory QGGame_NewSound; allocates the impl at +0x1C (sub_4BEE00 when b == 0, else sub_4BED10)")
for k, sym in enumerate(sndv):
    off = 4 * k
    if off in snd and addr(sym):
        add(sym, snd[off][0], "QGSound slot +0x%02X: %s" % (off, snd[off][1]))
for k, sym in enumerate(sndv):
    off = 4 * k
    if off == 0x5 * 4: add(sym, "QGSound_IsPlaying", "QGSound slot +0x14: returns impl+0x4A")
    if off == 0x1C: add(sym, "QGSound_IsLooping", "(?) returns impl+0x88 != 0")
    if off == 0x20: add(sym, "QGSound_GetPosition", "(?) returns double impl+0x98")
    if off == 0x24: add(sym, "QGSound_GetFlagB0", "returns byte impl+0xB0")

# ---------------------------------------------------------------- QGCharacter (vtable 0x508C58) - state-log wrappers
cv = vtable("off_508C58", 29)
add("off_508C58", "QGCharacter_vtbl", "QGCharacter vtable (29 slots seen). Object 0x620 bytes (QGGame_NewCharacter, ctor sub_42DFC0 after base sub_4257A0)")
add("sub_42DFC0", "QGCharacter_ctor", "QGCharacter ctor (0x620 bytes)")
add("sub_4963C0", "QGNet_Post", "Post(objectId, cmd, size, data*) on g_net: allocates a network message {short room(g_app+0xBC)->+8; short obj; short cmd; short len; data[]} and sends it to the other players (Sierra Network multiplayer)")
for k, sym in enumerate(cv):
    off = 4 * k
    b = body(sym)
    if any(x in ("call sub_4963C0", "call QGStateLog_Post", "call QGNet_Post") for x in b):
        pushes = [x.split(None, 1)[1].strip() for x in b if x.startswith("push")]
        cmd = None
        for i, x in enumerate(b):
            if x in ("call sub_4963C0", "call QGStateLog_Post", "call QGNet_Post"):
                pp = [y.split(None, 1)[1].strip() for y in b[:i] if y.startswith("push")]
                if len(pp) >= 3:
                    c = pp[-2]; cmd = int(c[:-1], 16) if c.endswith("h") else (int(c) if c.isdigit() else None)
                break
        if cmd is not None:
            add(sym, "QGCharacter_Set_cmd%02X" % cmd, "QGCharacter slot +0x%02X: posts network message 0x%02X for object [this+0x24] (a setter whose change is replicated to the other players)" % (off, cmd))

# ---------------------------------------------------------------- misc names
add("sub_45EC00", "G2Node_Unlink", "G2Node base: unlink from owner list (+4 prev, +8 next, +0xC owner header: +4 head, +8 tail)")
add("sub_4AFA30", "QGPlayer_ctor", "constructor of the 0x5B0 byte QGPlayer stored at g_app+0x144 (base sub_4AB280): input-lock counters +0x58C/+0x590, hero name at +0xC0, owns the QGHeroChar at +0x588")

with open(os.path.join(root, "annotations", "23_classes.tsv"), "w", newline="\n") as f:
    f.write("# addr\tname\tdecl\tcomment   (generated by tools/gen_class_ann.py from ida/QfG5.asm)\n")
    for a, n, c in ann:
        f.write("%s\t%s\t-\t%s\n" % (a, n, c))
print(len(ann), "annotations")

# ---------------------------------------------------------------- header
with open(os.path.join(root, "src", "qfg5_classes.h"), "w", newline="\n") as f:
    f.write("""/* Generated by tools/gen_class_ann.py - do not edit.  See docs/classes.md.
 * Layouts/vtable offsets of the engine classes room DLLs reach through QGGame factory slots.
 * All are MSVC __thiscall objects.  (?) = unverified. */
#ifndef QFG5_CLASSES_H
#define QFG5_CLASSES_H

/* Base class of QGScript, QGSound, QGCharacter: intrusive list node. */
struct G2Node {
	void **vtbl;          /* slot 1 (+4) = Unlink */
	struct G2Node *prev;  /* +4 */
	struct G2Node *next;  /* +8 */
	struct G2NodeList *owner; /* +0xC */
};
struct G2NodeList { void **vtbl; struct G2Node *head, *tail; };  /* g_app+0x158 = list of active QGScripts */

/* QGScript: ordered list of timed 'atoms'.  Created with game->vtbl[0x2C](n). Callback gets the atom. */
struct QGScriptAtom {  /* 0x78 bytes; vtbl 0x50F0C0 */
	void **vtbl;         /* +0x00: slot 2 = Execute (0x4B9910, switch on type) */
	int pad4;
	int time;            /* +0x08: ms until due, 0x80000000 = done, 0x88/0x90/0x98/0xA0/0xA8/0xB0/0xC0/0xE0xxxxxx = special timing modes */
	int delay;           /* +0x0C */
	int field10, field14, field18, field1C;
	int unk20[6];
	void *owner;         /* +0x38: QGScript* */
	int type;            /* +0x3C: step type 0..0x62 (docs/script_step_types.tsv) */
	double timeAcc;      /* +0x40 */
	int param48;         /* +0x48: usually the target object */
	int pad4c;
	int param50;         /* +0x50 */
	int param54;
	int param58;         /* +0x58 */
	int param5C;
	int pad60[2];
	int param68;         /* +0x68 */
	int param6C;
	int param70;         /* +0x70 */
	int pad74;
};
struct QGScript {  /* 0x3C bytes; vtbl 0x50F0E0, 135 slots; ctor sub_4B7030 */
	void **vtbl;                 /* +0x00 */
	struct G2Node *nodePrev, *nodeNext;  /* +0x04, +0x08  G2Node links (QGScript is a G2Node) */
	struct G2NodeList *owner;    /* +0x0C */
	void *vtbl10;                /* +0x10 secondary vtable */
	int pad14, pad18;
	void *vtbl1C;
	int pad20;
	int (*callback)(struct QGScriptAtom *); /* +0x24 SetCallback */
	struct QGScriptAtom *atoms;  /* +0x28 */
	struct QGScriptAtom *nextFree; /* +0x2C next free atom */
	int capacity;                /* +0x30 */
	int count;                   /* +0x34 */
	int pad38;
};

#if defined(__cplusplus) && __cplusplus >= 201103L && (defined(_M_IX86) || defined(__i386__))
#include <cstddef>
static_assert(sizeof(QGScriptAtom) == 0x78, "QGScriptAtom size");
static_assert(offsetof(QGScriptAtom, type) == 0x3C && offsetof(QGScriptAtom, param48) == 0x48 &&
              offsetof(QGScriptAtom, param70) == 0x70, "QGScriptAtom layout");
static_assert(sizeof(QGScript) == 0x3C && offsetof(QGScript, callback) == 0x24 && offsetof(QGScript, count) == 0x34,
              "QGScript layout");
#endif

enum QGScriptSlot {
""")
    for k, sym in enumerate(sv):
        off = 4 * k
        a = addr(sym)
        nm = None
        if off in manual_script: nm = manual_script[off][0]
        elif step_const.get(off) is not None:
            t = step_const[off]
            nm = ("Add" + TYPES[t][0]) if t in TYPES else "Add_%02X" % t
            nm = nm.replace("AddAdd", "Add")
        if nm:
            f.write("\tQGSCRIPT_VF_%s_%03X = 0x%03X,\n" % (nm.replace("QGScript_", ""), off, off))
    f.write("""	QGSCRIPT_NUM_SLOTS = %d
};

enum QGMessageTreeSlot { QGMSGTREE_VF_dtor = 0x0, QGMSGTREE_VF_GetValue = 0x4, QGMSGTREE_VF_NextIndex = 0x8 };

enum QGSoundSlot {
	QGSOUND_VF_dtor = 0x00, QGSOUND_VF_IsPlaying = 0x14, QGSOUND_VF_IsLooping = 0x1C, QGSOUND_VF_GetPosition = 0x20,
	QGSOUND_VF_Load = 0x2C, QGSOUND_VF_Play = 0x34, QGSOUND_VF_SetLoop = 0x40, QGSOUND_VF_SetPosition = 0x44,
	QGSOUND_VF_FadeTo = 0x48, QGSOUND_VF_Reset = 0x4C
};

#endif
""" % SCRIPT_N)
print("header written")
