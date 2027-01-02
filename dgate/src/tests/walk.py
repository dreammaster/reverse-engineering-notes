"""
Plays the game from the start to the end, in the engine's rules (tools/rules_ops.cpp) and in the original side by side. After every command the texts, everything
asked of screen and sound, and the state have to be the same; unlike compare_rules.py the state goes on from command to command.

    python src/tests/walk.py <rules_ops> [walk file] [-v] [-q] [--from=LINE]
    # from dgate/; -v: show every command's texts (--from: from that line on), -q: only the summary

<rules_ops> has make_save next to it. A walk file has one command per line; objects and verbs are named as in dgate/tables/names.h:

    Take Shirt                  a verb with up to two objects
    go n                        a way: n ne e se s sw w nw up down
    talk Limbeck | 1 0 2        after "|": the answers to what the command asks, in the order it asks: lines of a conversation (from 0), results of puzzles
    ! var NAME INDEX VALUE      a change made in both from outside, for what a puzzle screen does (also: move, attr, event = pending, party, scene)
    ? Obj                       a check: the object is carried (also: "? room Obj", "? here Obj")
    look                        shows where the player is
    show                        from here on the texts of every command are printed (-v: from the start, -vv: with everything else)
"""
import os
import re
import struct
import subprocess
import sys
import tempfile
import zlib

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from compare_rules import DIRECTIONS, GAME, ROOT, SCRATCH, Rules, signed         # noqa: E402  (exits with 77 without unicorn)


def names():
    text = open(os.path.join(ROOT, "src/dgate/tables/names.h")).read()
    part = lambda n: {m[1]: int(m[2], 0) for m in re.finditer(r"(\w+) = (\w+)", re.search(r"namespace %s \{(.*?)\n\}" % n, text, re.S)[1])}
    return part("Obj"), part("Verb"), part("Phase")


class Engine:
    def __init__(self, tool):
        self.p = subprocess.Popen([tool, os.environ.get("DGATE_ENGINE_GAME", GAME)], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(self, line, answered=True):
        self.p.stdin.write(line + "\n")
        self.p.stdin.flush()
        if answered:
            answer = self.p.stdout.readline()
            if not answer:
                sys.exit("rules_ops ended at: " + line)
            return answer.rstrip("\n")


class Walk:
    def __init__(self, tool, verbose, quiet, alone=False):
        self.alone = alone                                   # explore.py: the engine only
        self.obj, self.verb, self.phase = names()
        self.title = {v: k for k, v in self.obj.items()}
        self.verbose, self.quiet = verbose, quiet
        with open(os.path.join(ROOT, "reversing/analysis/objects.tsv"), encoding="utf-8") as f:
            self.types = {int(x.split("\t")[0]): x.split("\t")[1] for x in f.read().split("\n")[1:] if x}
        self.ref = Rules(tool)
        self.ref.scripted = True
        self.engine = Engine(tool)
        self.count = 0
        self.seed = 1                                       # the same for every command: lines can be added anywhere
        with tempfile.TemporaryDirectory() as folder:
            save = os.path.join(folder, "start.sav")
            subprocess.run([os.path.join(os.path.dirname(tool), "make_save"), save, "var", "partyCount", "0", "1"], check=True)
            with open(save, "rb") as f:
                data = f.read()[32:]
            o = self.ref.o
            o.write(SCRATCH, struct.pack("<I", SCRATCH + 0x20000) + bytes(12))
            o.write(SCRATCH + 0x20000, data)
            assert o.call("serialize_state", 0xB, SCRATCH) == 0
            self.engine.send("load " + save, False)
            self.engine.send("fresh", False)
            self.engine.send("state")                                   # it has read the file
        self.ref.base = self.ref.o.read(0x80000, 0x80000)
        # as Game::start does
        room = self.room()
        for phase in ("ShowRoom", "FirstVisit"):
            self.command(("call", room, self.phase[phase]), [], phase)
        for attribute in (7, 8):
            self.change("attr", room, attribute, 1)

    def room(self):
        return int(self.engine.send("look").split()[0])

    def look(self):
        room, score, exits, *objects = self.engine.send("look").split()
        room, exits = int(room), int(exits)
        inside = {}
        for x in objects:
            i, at, slot = map(int, x.split(":"))
            inside.setdefault(at, []).append((i, slot))
        def tree(at, depth):
            for i, slot in inside.get(at, ()):
                yield "%s%s (%d)%s" % ("  " * depth, self.title.get(i, "?"), i, " [on]" if slot else "")
                if i != 1 and depth < 4:
                    yield from tree(i, depth + 1)
        ways = " ".join(d for i, d in enumerate(DIRECTIONS[1:]) if exits >> i & 1)
        return "\n".join(["--- %s (%d), score %s, ways: %s" % (self.title.get(room, "?"), room, score, ways)] + list(tree(room, 1)) +
                         ([" carried:"] + list(tree(1, 1)) if inside.get(1) else []))

    def change(self, op, *a):
        if op == "scene":
            op = "sceneset"
        if op == "event":
            op = "pending"
        if not self.alone:
            self.ref.change(op, *a)
        self.engine.send(" ".join(map(str, (op,) + a)), False)

    def command(self, c, answers, what):
        """one command in both; returns what the original says"""
        op, args = c[0], c[1:]
        self.ref.answers = list(answers)
        self.engine.send("answers " + " ".join(map(str, answers)), False)
        line = self.engine.send(" ".join(map(str, (op, self.seed) + args)))
        result, crc, *ours = line.split(" ")
        if self.alone:
            self.count += 1
            return ours
        r, log = self.ref.do(op, self.seed, *args, changes=None)
        self.count += 1
        if ours != log:
            i = next((i for i, (x, y) in enumerate(zip(ours, log)) if x != y), min(len(ours), len(log)))
            self.fail(what, "note %d: original %s\n engine %s" % (i, self.show(log[i:i + 4]), self.show(ours[i:i + 4])))
        if r is not None and int(result) != r:
            self.fail(what, "result: original %d, engine %s" % (r, result))
        if zlib.crc32(self.ref.bytes()) != int(crc):
            mine, theirs = bytes.fromhex(self.engine.send("state")), self.ref.bytes()
            where = []
            for at, n, name in self.ref.names():
                if mine[at:at + n] != theirs[at:at + n]:
                    where.append(name)
                    if self.verbose > 1:
                        print("%s\n  original %s\n  engine   %s" % (name, theirs[at:at + n].hex(" ", 4), mine[at:at + n].hex(" ", 4)))
            self.fail(what, "state differs: %s" % (where or "events or variables of rooms"))
        if self.verbose:
            shown = [x for x in log if self.verbose > 1 or x.startswith(("text:", "window:", "post,", "choose", "gameOver"))]
            print("    " + self.show(shown).replace("\n", "\n    "))
        if self.ref.answers:
            self.fail(what, "%d answers weren't asked for" % len(self.ref.answers))
        return log

    def show(self, log):
        out = []
        for x in log:
            m = re.match(r"(text|window):(\w+)$", x)
            if m:
                out.append("%s: %s" % (m[1], bytes.fromhex(m[2]).decode("cp437").replace("\v", "").replace("\f", "")))
            else:
                out.append("<%s>" % x)
        return "\n".join(out)

    def fail(self, what, why):
        sys.exit("%s\n%s: %s" % (self.look(), what, why))

    def run(self, command, answers, what):
        self.last = []
        posted = [command]
        while posted:
            log = self.command(posted.pop(0), answers, what)
            answers = []
            self.last += log
            posted += [("turn",) + tuple(map(int, x.split(",")[1:])) for x in log if x.startswith("post,")]
            if any(x == "gameOver" for x in log):
                return "over"

    def object(self, word):
        if word not in self.obj and not word.isdigit():
            sys.exit("no object %s" % word)
        return self.obj.get(word) or int(word)

    def carried(self, thing, holder):
        inside = {}
        for x in self.engine.send("look").split()[3:]:
            i, at, _ = map(int, x.split(":"))
            inside[i] = at
        for _ in range(8):
            if thing not in inside:
                return False
            thing = inside[thing]
            if thing == holder:
                return True
        return False

    def there(self, thing):
        """In the room or carried, however deep; scenery that is nowhere belongs to the picture of a room"""
        room = self.room()
        if thing in (1, room) or self.carried(thing, room) or self.carried(thing, 1):
            return True
        if str(thing) in self.engine.send("members").split():
            return True
        if thing == self.obj["Xar"] and room == self.obj["Circle"]:       # dead, he is only part of the picture
            return True
        return self.types[thing] in ("scenery", "container") and not any(x.startswith("%d:" % thing) for x in self.engine.send("look").split()[3:])

    def line(self, number, line):
        words, _, answers = line.partition("|")
        answers = [int(x) for x in answers.split()]
        words = words.split()
        what = "line %d, %s" % (number, line)
        if self.verbose:
            print("> %s" % line)
        if words[0] == "look":
            print(self.look())
        elif words[0] == "show":                       # from here on every command's texts, as with -v
            self.verbose = max(self.verbose, 1)
        elif words[0] == "!":
            op, *a = words[1:]
            if op == "var":
                a = [a[0], int(a[1]), int(a[2])]
            else:
                a = [self.obj[x] if x in self.obj else int(x, 0) for x in a]
            self.change(op, *a)
        elif words[0] == "?":
            holder = 1 if len(words) == 2 else self.room() if words[1] == "here" else None
            if words[1] == "room" and len(words) == 3:
                if self.room() != self.object(words[2]):
                    self.fail(what, "not in this room")
            elif not self.carried(self.object(words[-1]), holder):
                self.fail(what, "isn't there")
        else:
            if words[0] == "go":
                command = ("turn", self.verb["Go"], DIRECTIONS.index(words[1]), 0)
            else:
                verb = {"talk": "TalkTo"}.get(words[0], words[0])
                if verb not in self.verb:
                    sys.exit("line %d: no verb %s" % (number, verb))
                objects = [self.object(x) for x in words[1:]]
                command = ("turn", self.verb[verb]) + tuple((objects + [0, 0])[:2])
                for word, thing in zip(words[1:], objects):     # as with the mouse, only what is there can be used
                    if not self.there(thing):
                        self.fail(what, "%s isn't there" % word)
            return self.run(command, answers, what)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    if not args:
        sys.exit(__doc__)
    if not os.path.exists(os.path.join(ROOT, "Dgate.LE")) or not os.path.exists(os.path.join(GAME, "OBJECT.DAT")):
        print("skipped: no Dgate.LE or game files")
        sys.exit(77)
    tool = os.path.abspath(args[0])
    walk = Walk(tool, 2 if "-vv" in sys.argv else int("-v" in sys.argv), "-q" in sys.argv)
    path = args[1] if len(args) > 1 else os.path.join(HERE, "walk.txt")
    end = None
    first = next((int(a[7:]) for a in sys.argv if a.startswith("--from=")), 0)
    with open(path, encoding="utf-8") as f:
        for number, line in enumerate(f, 1):
            line = line.split("#")[0].strip()
            if number == first:
                walk.verbose = max(walk.verbose, 1)
            if line:
                end = walk.line(number, line)
    if not walk.quiet:
        print(walk.look())
    print("%d commands, no difference%s" % (walk.count, ", the game is over" if end == "over" else ""))


if __name__ == "__main__":
    main()
