#!/usr/bin/env python3
"""Which characters each room places when it is entered.   python tools/room_cast.py   -> docs/room_cast.tsv, docs/room_menus.tsv, src/room_cast_data.inc, src/room_menu_data.inc

Runs every room DLL's Init() in the trace host (build/roomtrace.exe) and records the NewCharacter calls: the character id (which is also the model
number), the entry point of the region data that gives its position and facing, and the noun of its name in message tree 199, which the rooms look
up just before; also what the room then tells the character (posture, sequence to play, fidget timer, another entry point), and what looking at or talking to each character says first (the room is run once
more for each of those clicks; the conversation menus that talking opens are walked by tools/room_menus.py). Story flags are all zero and the hero is the fighter, so this is the first visit. Init() stops early in some rooms (column
init = partial): characters they create after that point are missing.
"""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qgm
import room_menus
from room_menus import NO_LINE
from probe_clicks import GAME, HOST, ROOT

# slot -> the argument holding the entry point
SLOTS = {"0D4": 2, "0DC": 2}


def host(path, **env):
    """The trace host's output for a room, None if it does not finish."""
    try:
        return subprocess.run([HOST, path, "1"], env=dict(os.environ, **env), capture_output=True, timeout=30).stdout.decode("latin1").replace("\r\n", "\n")
    except subprocess.TimeoutExpired:
        return None


def click(path, index, event):
    """What the first click on the index'th character of a room says, as (tree, noun, verb, cond), and the conversation menus it opens.  The
    character's callback gets the click first; a click it leaves alone speaks the line of the character's own tree and noun."""
    def run(**env):
        return host(path, QFG5_CHARCLICK="%d,%d" % (index, event), **env)

    out = run()
    if out is None or "== CharClick(" not in out:
        return NO_LINE, []
    before, after = out.split("== CharClick(", 1)
    tree, noun = [int(v) for v in re.search(r"tree (\d+), noun (\d+)", after).groups()]
    if "== CharClick returned 1" in after:
        return ((tree, noun, 1 if event == 9 else 4, 0) if tree else NO_LINE), []
    explorer = room_menus.Explorer(run)
    opened = room_menus.MENU.findall(after)
    if opened:
        root = [int(v) for v in opened[-1][:4]]
        explorer.explore(root[0], tuple(root[1:]), [])
    return room_menus.said_in(after, room_menus.tree_objects(out)), explorer.menus


def trace(path):
    room = int(os.path.basename(path)[4:7])
    # QFG5_CLICK makes the host recover from a crash in Init(), so that the calls before it are still logged
    out = host(path, QFG5_CLICK="0,0,0")
    if out is None:
        return room, "timeout", []
    out = out.split("== Click(")[0]
    created = 0                       # the host numbers the characters in the order the room creates them
    cast, noun, byName, byPointer = [], 0, {}, {}
    for line in out.split("\n"):
        m = re.search(r"QGMessageTree_GetValue\(0x([0-9A-F]+), 0x4, 0x1, 0x1\)", line)
        if m:
            noun = int(m.group(1), 16) & 0xFFFF
        if re.match(r"\s*Game\+0x0D8 ", line):
            created += 1
        m = re.match(r"\s*Game\+0x(0D4|0DC) \w+\(([^)]*)\)(?: -> 0x([0-9A-F]+) QGCharacter#(\d+))?", line)
        if m:
            args = [int(a, 16) for a in m.group(2).split(",")]
            # a room that places a character twice looks its name up once
            noun = noun or next((c["noun"] for c in cast if c["model"] == args[0]), 0)
            c = {"model": args[0], "entry": args[SLOTS[m.group(1)]], "noun": noun, "posture": 0, "state": -1, "block": 0, "wait": 0, "active": 0, "index": created}
            created += 1
            cast.append(c)
            noun = 0
            if m.group(3):
                # scripts name a character by the address of its second base class
                byName[m.group(4)] = byPointer[int(m.group(3), 16) + 0x10] = c
            continue
        # what the room then tells the character
        m = re.match(r"\s*QGCharacter\w*#(\d+) \+0x(0C|E4|108) \w+\(([^)]*)\)", line)
        if m and m.group(1) in byName:
            c, args = byName[m.group(1)], [int(a, 16) for a in m.group(3).split(",")]
            if m.group(2) == "0C":
                c["entry"] = args[1]          # moved to another entry point
            elif m.group(2) == "E4":
                c["posture"] = args[0]        # net message 6: the block of the resting state
            else:
                c["wait"], c["active"] = args[0], args[1]     # net message 7: the fidget timer
        m = re.match(r"\s*QGScript#\d+ \+0x\w+ QGScript_(CharSetCmd06|PostCmd1B)\(([^)]*)\)", line)
        if m:
            args = [int(a, 16) for a in m.group(2).split(",")]
            c = byPointer.get(args[2])
            if c and m.group(1) == "CharSetCmd06":
                c["posture"] = args[3]
            elif c and args[3] < 26:
                c["state"], c["block"] = args[3], args[4] if args[4] < 0x80000000 else 0
    for c in cast:
        c["look"] = click(path, c["index"], 9)[0]
        c["talk"], c["menus"] = click(path, c["index"], 13)
    return room, "ok" if "== Init done" in out else "partial", cast


def write_menus(menus):
    """docs/room_menus.tsv and src/room_menu_data.inc: keys only, the lines themselves stay in the game's message trees."""
    with open(os.path.join(ROOT, "docs", "room_menus.tsv"), "w", newline="\n") as f:
        f.write("menu\troom\tcharacter\ttree\tnoun\tverb\tcond\tsay_tree\tsay_noun\tsay_verb\tsay_cond\tnext\n")
        for i, m in enumerate(menus):
            for c in m["choices"]:
                f.write("\t".join(str(v) for v in (i, m["room"], m["character"], m["tree"]) + c["key"] + c["say"] + (c["next"],)) + "\n")
    with open(os.path.join(ROOT, "src", "room_menu_data.inc"), "w", newline="\n") as f:
        f.write("// Generated by tools/room_cast.py; do not edit.\n")
        f.write("static const RoomChoice kRoomChoices[] = {\n")
        for m in menus:
            for c in m["choices"]:
                f.write("\t{%d, %d, %d, {%d, %d, %d, %d}, %d},\n" % (c["key"] + c["say"] + (c["next"],)))
        f.write("};\n")
        f.write("static const RoomMenu kRoomMenus[] = {\n")
        first = 0
        for m in menus:
            f.write("\t{%d, %d, %d},\n" % (m["tree"], first, len(m["choices"])))
            first += len(m["choices"])
        f.write("};\n")
    print(len(menus), "menus,", sum(len(m["choices"]) for m in menus), "choices")


def main():
    import glob
    models = {i for (t, i) in qgm.spk_resources(os.path.join(GAME, "DATA", "HDNW.SPK")) if t == 13}
    with ThreadPoolExecutor(8) as ex:
        rooms = list(ex.map(trace, sorted(glob.glob(os.path.join(GAME, "WData", "Rooms", "Room*.dll")))))
    fields = ("model", "entry", "noun", "posture", "state", "block", "wait", "active")
    # number the menus of all characters in one list
    menus = []
    for room, _, cast in rooms:
        for c in cast:
            if c["model"] not in models:
                continue
            first = len(menus)
            c["menu"] = first if c["menus"] else -1
            for m in c["menus"]:
                for choice in m["choices"]:
                    if choice["next"] >= 0:
                        choice["next"] += first
                menus.append(dict(m, room=room, character=c["model"]))
    write_menus(menus)
    rows = [(room,) + tuple(c[k] for k in fields) + c["look"] + c["talk"] + (c["menu"], init)
            for room, init, cast in rooms for c in cast if c["model"] in models]
    with open(os.path.join(ROOT, "docs", "room_cast.tsv"), "w", newline="\n") as f:
        names = ["room", "character", "entry", "noun", "posture", "state", "block", "wait", "active"]
        names += [event + "_" + part for event in ("look", "talk") for part in ("tree", "noun", "verb", "cond")]
        f.write("\t".join(names + ["menu", "init"]) + "\n")
        for row in rows:
            f.write(("%d\t" * 7 + "%#x\t%#x\t" + "%d\t" * 9 + "%s\n") % row)
    with open(os.path.join(ROOT, "src", "room_cast_data.inc"), "w", newline="\n") as f:
        f.write("// Generated by tools/room_cast.py; do not edit.\n")
        f.write("static const RoomCharacter kRoomCast[] = {\n")
        for row in rows:
            f.write("\t{%d, %d, %d, %d, %d, %d, %d, %#xu, %#xu, {%d, %d, %d, %d}, {%d, %d, %d, %d}, %d},\n" % row[:-1])
        f.write("};\n")
    print(len(rows), "characters in", len({r[0] for r in rows}), "rooms;", sum(i == "partial" for _, i, _ in rooms), "rooms stopped early,",
          sum(i == "timeout" for _, i, _ in rooms), "timed out")


if __name__ == "__main__":
    main()
