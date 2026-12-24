"""
Shows and compares the states that `state` in a script of oracle/run.py saves (the program's data).

    python oracle/state.py [--vga] show A.state [NAME ...]     # the variables with a name, or only these
    python oracle/state.py [--vga] diff A.state B.state        # what is different: variables and objects, as far as they are in a savegame
Instead of a state, both take a savegame (.SAV, .DAT).
"""
import csv
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "reversing", "scripts"))
import le_image
from run import CODE, DATA, DATA_SIZE, DATA_START, ROOT, symbols

ANALYSIS = os.path.join(ROOT, "reversing", "analysis")
# not in variables.tsv because the handlers don't use them, or worth showing first
BASIC = [("current_room", 2), ("actor", 2), ("turn_count", 4), ("minute_of_day", 4), ("day_number", 4), ("score", 4), ("previous_room", 2), ("current_verb", 4),
         ("current_dobj", 2), ("current_iobj", 2), ("party_count", 4)]


def table(name):
    with open(os.path.join(ANALYSIS, name), encoding="utf-8") as f:
        return list(csv.DictReader(f, delimiter="\t"))


RECORD = dict(room=29, item=42, container=48, scenery=24, character=49)


def from_savegame(path, image, names):
    """the program's data at the start, with what the savegame has"""
    save = open(path, "rb").read()
    d = bytearray(image.bytes(DATA_START, DATA_SIZE).ljust(DATA_SIZE, b"\0"))
    pos = 32
    places = [(image.u32(names["object_table"] + 5 * i + 1), RECORD[r["type"]]) for i, r in enumerate(table("objects.tsv"))]
    places += [(image.u32(names["save_regions"] + 8 * i), image.u32(names["save_regions"] + 8 * i + 4)) for i in range(image.u32(names["save_region_count"]))]
    for a, n in places + [(names["event_count"], 4), (names["events"], 48)]:
        d[a - DATA_START:a - DATA_START + n] = save[pos:pos + n]
        pos += n
    if pos != len(save):
        sys.exit("%s: %d bytes, a savegame has %d" % (path, len(save), pos))
    return bytes(d)


class State:
    def __init__(self, path, version):
        self.names = symbols(version)
        # a constant table without addresses in it shows whether run.py's DATA is right
        a, n = self.names["dialog_line_voices"], 919 * 6
        image = le_image.LEImage(os.path.join(ROOT, version + ".LE"))
        self.d = from_savegame(path, image, self.names) if path.upper().endswith((".SAV", ".DAT")) else open(path, "rb").read()
        if len(self.d) != DATA_SIZE or self.bytes(a, n) != bytes(image.bytes(a, n)):
            sys.exit("%s: the program isn't where run.py expects it" % path)

    def bytes(self, a, n):
        return self.d[a - DATA_START:a - DATA_START + n]

    def value(self, a, n):
        return int.from_bytes(self.bytes(a, n), "little", signed=True)


def main():
    args = sys.argv[1:]
    version = "DgateVGA" if "--vga" in args else "Dgate"
    args = [a for a in args if a != "--vga"]
    if len(args) < 2 or args[0] not in ("show", "diff"):
        sys.exit(__doc__)
    sizes = dict((r["name"], int(r["bytes"])) for r in table("variables.tsv") if r["bytes"].isdigit())
    sizes.update(BASIC)
    a = State(args[1], version)
    if args[0] == "show":
        wanted = args[2:] or [n for n, _ in BASIC] + sorted(n for n in sizes if n in a.names and n not in dict(BASIC))
        for n in wanted:
            print("%-28s %d" % (n, a.value(a.names[n], sizes.get(n, 4))))
        return
    b = State(args[2], version)
    if any(x.upper().endswith((".SAV", ".DAT")) for x in args[1:3]):
        saved = {int(r["address"], 16) for r in table("save_regions.tsv")} if version == "Dgate" else set()
        sizes = {n: k for n, k in sizes.items() if a.names.get(n) in saved}
    for n in sorted(sizes):
        if n in a.names and sizes[n] in (1, 2, 4) and a.value(a.names[n], sizes[n]) != b.value(b.names[n], sizes[n]):
            print("%-28s %d -> %d" % (n, a.value(a.names[n], sizes[n]), b.value(b.names[n], sizes[n])))
    for a0, n in ((int(r["address"], 16), int(r["bytes"])) for r in table("save_regions.tsv")) if version == "Dgate" else ():
        changed = [i for i in range(n) if a.bytes(a0 + i, 1) != b.bytes(a0 + i, 1)]
        if changed and n > 4:
            print("%-28s bytes %s" % (next((k for k, v in a.names.items() if v == a0), hex(a0)), " ".join(map(str, changed[:20]))))
    for n, size in (("event_count", 4), ("events", 48)):
        if a.bytes(a.names[n], size) != b.bytes(b.names[n], size):
            print("%-28s %s -> %s" % (n, a.bytes(a.names[n], size).hex(), b.bytes(b.names[n], size).hex()))
    if version == "Dgate":                          # objects.tsv has the addresses of the SVGA version
        for r in table("objects.tsv"):
            at, n = int(r["record"], 16), RECORD[r["type"]]
            changed = [i for i in range(n) if a.bytes(at + i, 1) != b.bytes(at + i, 1)]
            if changed:
                print("object %s:%s   " % (r["id"], r["name"]) + ", ".join("+%02X: %02x -> %02x" % (i, a.bytes(at + i, 1)[0], b.bytes(at + i, 1)[0]) for i in changed))


main()
