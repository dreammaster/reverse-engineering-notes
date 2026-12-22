#!/usr/bin/env python3
"""Where the rooms' own code can send the hero.   python tools/room_exits.py   -> docs/room_exits.tsv, src/room_exits_data.inc

Doors and most building entrances are not exit polygons: the room DLL changes rooms itself, mostly with QGScript step 0x41 (AppCall, vtable slot
+0x15C: time, delay, room, view, entry, mode; see docs/formats.md, "Triggers, exits and room changes"). This reads every such call out of the
DLLs' code and joins it with the two probe sweeps (tools/probe_triggers.py, tools/probe_clicks.py), which tell which trigger polygon or which
noun leads there. Needs objdump (OBJDUMP, default C:/mingw32/bin/objdump.exe).
"""
import collections, glob, os, re, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qgm
from probe_clicks import GAME, ROOT

OBJDUMP = os.environ.get("OBJDUMP", "C:/mingw32/bin/objdump.exe")
WORLD_MAP = 900


def disassemble(path):
    out = subprocess.run([OBJDUMP, "-d", "-M", "intel", "--no-show-raw-insn", path], capture_output=True, text=True).stdout
    lines = (re.match(r"\s*[0-9a-f]+:\t(.*)", line) for line in out.split("\n"))
    return [re.sub(r"\s+", " ", m.group(1)).strip() for m in lines if m]


def register_value(code, at, reg):
    """The constant a register holds at instruction `at`, or None."""
    for i in range(at - 1, max(0, at - 80), -1):
        if code[i] == "xor %s,%s" % (reg, reg):
            return 0
        m = re.match(r"mov %s,(0x[0-9a-f]+)$" % reg, code[i])
        if m:
            return int(m.group(1), 16)
        if re.match(r"(mov|lea|pop|add|sub|or|and) %s\b" % reg, code[i]):
            break
    return None


def change_calls(code):
    """[[room], [view], [entry]] alternatives of every call of slot +0x15C with six arguments."""
    for i, line in enumerate(code):
        if not re.match(r"call DWORD PTR \[e..\+0x15c\]$", line):
            continue
        args = []      # in argument order: the last push comes first
        other = False  # the next push is the other branch of a conditional argument
        for j in range(i - 1, max(0, i - 30), -1):
            s = code[j]
            if s.startswith("call"):
                break
            if s.startswith("jmp "):
                other = bool(args)
                continue
            if not s.startswith("push "):
                continue
            v = s[5:]
            value = int(v, 16) if v.startswith("0x") else register_value(code, j, v)
            if other:
                args[-1].append(value)
                other = False
            elif len(args) < 6:
                args.append([value])
        if len(args) == 6:
            yield args[2], args[3], args[4]


def table(path, width):
    rows = [line.rstrip("\n").split("\t") for line in open(path)]
    assert len(rows[0]) == width, path
    return rows[1:]


def main():
    cdn = qgm.spk_resources(os.path.join(GAME, "DATA", "CDN.SPK"))
    views = {i for (t, i) in cdn if t == 3}
    entries = {i: struct.unpack_from("<I", d, struct.unpack_from("<24I", d, 0)[6])[0] for (t, i), d in cdn.items() if t == 6}

    def destination(room, view, entry):
        """A checked (room, view, entry), entry -1 if not known; None if there is no such view."""
        if room == WORLD_MAP:
            return room, 0, -1
        if room is None or view is None or room * 10 + view not in views:
            return None
        if entry is None or entry >= entries.get(room, 0):
            entry = -1
        return room, view, entry

    found = collections.defaultdict(collections.Counter)  # (dll room, room, view) -> entry -> count
    for path in sorted(glob.glob(os.path.join(GAME, "WData", "Rooms", "Room*.dll"))):
        dll = int(os.path.basename(path)[4:7])
        for rooms, viewz, entryz in change_calls(disassemble(path)):
            for room in rooms:
                dest = destination(room, viewz[0], entryz[0])
                if dest and dest[0] != dll:
                    found[dll, dest[0], dest[1]][dest[2]] += 1
    exits = []
    for (dll, room, view), count in sorted(found.items()):
        entry = max(count, key=lambda e: (e >= 0, count[e], e))
        exits.append((dll, room, view, entry))

    # which spot or noun leads where, from the probes (the first destination seen, if the answer depends on the hero)
    spots = {}
    # noon answers first: where a spot leads by day wins over where it leads by night
    triggers = table(os.path.join(ROOT, "docs", "room_trigger_probe.tsv"), 8)
    for room, ident, cls, init, result, change, calls, hour in sorted(triggers, key=lambda r: int(r[7])):
        if change:
            dest = destination(*map(int, change.split(";")[0].split(".")))
            if dest:
                spots.setdefault((int(room), "kSpotTrigger", int(ident)), dest)
    for room, noun, verb, init, result, change, calls in table(os.path.join(ROOT, "docs", "room_click_probe.tsv"), 7):
        if change:
            dest = destination(*map(int, change.split(";")[0].split(".")))
            if dest:
                spots.setdefault((int(room), "kSpotNoun", int(noun)), dest)

    with open(os.path.join(ROOT, "docs", "room_exits.tsv"), "w", newline="\n") as f:
        f.write("from\tkind\tid\tto\tview\tentry\n")
        for dll, room, view, entry in exits:
            f.write("%d\tcode\t\t%d\t%d\t%d\n" % (dll, room, view, entry))
        for (source, kind, ident), dest in sorted(spots.items()):
            f.write("%d\t%s\t%d\t%d\t%d\t%d\n" % ((source, kind[5:].lower(), ident) + dest))
    with open(os.path.join(ROOT, "src", "room_exits_data.inc"), "w", newline="\n") as f:
        f.write("// Generated by tools/room_exits.py; do not edit.\n")
        f.write("static const RoomExit kRoomExits[] = {\n")
        for e in exits:
            f.write("\t{%d, %d, %d, %d},\n" % e)
        f.write("};\n\nstatic const RoomSpot kRoomSpots[] = {\n")
        for (source, kind, ident), dest in sorted(spots.items()):
            f.write("\t{%d, %s, %d, {%d, %d, %d, %d}},\n" % ((source, kind, ident, source) + dest))
        f.write("};\n")
    print(len(exits), "exits from", len({e[0] for e in exits}), "rooms;", len(spots), "spots")


if __name__ == "__main__":
    main()
