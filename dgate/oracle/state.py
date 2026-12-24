"""
Shows and compares the states that `state` in a script of oracle/run.py saves (the program's data).

    python oracle/state.py [--vga] show A.state [NAME ...]     # the variables with a name, or only these
    python oracle/state.py [--vga] diff A.state B.state        # what is different: variables and objects, as far as they are in a savegame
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


class State:
    def __init__(self, path, version):
        self.d = open(path, "rb").read()
        self.names = symbols(version)
        # a constant table without addresses in it shows whether run.py's DATA is right
        a, n = self.names["dialog_line_voices"], 919 * 6
        image = le_image.LEImage(os.path.join(ROOT, version + ".LE"))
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
    for n in sorted(sizes):
        if n in a.names and sizes[n] in (1, 2, 4) and a.value(a.names[n], sizes[n]) != b.value(b.names[n], sizes[n]):
            print("%-28s %d -> %d" % (n, a.value(a.names[n], sizes[n]), b.value(b.names[n], sizes[n])))
    if version == "Dgate":                          # objects.tsv has the addresses of the SVGA version
        size = dict(room=29, item=42, container=48, scenery=24, character=49)
        for r in table("objects.tsv"):
            at, n = int(r["record"], 16), size[r["type"]]
            changed = [i for i in range(n) if a.bytes(at + i, 1) != b.bytes(at + i, 1)]
            if changed:
                print("object %s:%s   " % (r["id"], r["name"]) + ", ".join("+%02X: %02x -> %02x" % (i, a.bytes(at + i, 1)[0], b.bytes(at + i, 1)[0]) for i in changed))


main()
