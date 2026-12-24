"""
Gives the same random commands to the engine (tools/state_ops.cpp) and to the original's functions and compares every result, and at the end of each series the
whole state, as the original itself writes it for undo.

    python src/tests/compare_state.py <state_ops> [series] [first seed]       # from dgate/; needs unicorn. Exit code 77: something is missing
"""
import concurrent.futures
import os
import random
import struct
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.join(ROOT, "reversing", "scripts")]
try:
    import le_image
    from original import SCRATCH, STOP, Original
except ImportError as e:
    print("skipped:", e)
    sys.exit(77)

GAME = os.path.join(ROOT, "game", "DGATE")
COUNT = 487
FIELDS = ["location", "slot", "next_sibling", "list_head", "size", "capacity", "points", "icon", "default_verb", "handler_index"]
WORDS = {"location", "next_sibling", "list_head"}
VERBS = ["", "take", "are", "were", "have", "do", "go", "carry", "fly", "pass", "buzz", "push", "catch", "is", "do go", "want to go", "don't have", "undo", "forego", "x",
         "seem to be", "look at the thing and have", "a" * 60, "b" * 120 + " go", "c" * 124, "try to carry"]
# not in it: %-8s, and a percent sign with nothing after it but ".". The original prints remains of its memory then; no text of the game has these
FORMATS = ["%s", "a %s b %d%%", "%3d|%-5d|%05u|%04X", "100% sure", "%8s|%2s|", "%c%c", "%ld and %hd", "%x %o %i", "%.3d", "%+d", "", "%s%s%s%s"]
CALLBACK = STOP + 0x100
RAND, SRAND = 0x6B299, 0x6B2BD


def signed(x, bits=32):
    x &= (1 << bits) - 1
    return x - (1 << bits) if x >> bits - 1 else x


def h(b):
    return b.hex() or "-"


class Reference:
    def __init__(self):
        a = os.path.join(ROOT, "reversing", "analysis", "symbols_Dgate.tsv")
        self.o = Original(os.path.join(ROOT, "Dgate.LE"), a, le_image)
        self.o.write(self.o.names["object_name_pool"], open(os.path.join(GAME, "OBJECT.DAT"), "rb").read()[2:])
        self.begin = self.o.read(0x10000, 0x100000)
        self.messages = {}
        self.o.hook(0x147E6, self.message)                      # gets the text of a message
        self.o.hook("write_window", lambda o: self.out.append(o.cstr(o.arg(1))))
        self.o.hook("wputchar", lambda o: self.out.append(bytes([o.arg(0) & 0xFF])))
        self.o.hook(CALLBACK, self.visited)
        self.reset()

    def reset(self):
        self.o.write(0x10000, self.begin)
        self.o.write(0x99F18, struct.pack("<I", 0))             # there is a current window
        self.out = []

    def message(self, o):
        a = o.arg(0)
        if a >> 28 != 15:
            return a
        text = self.messages.get(a)
        if text is None:
            return 0
        where = SCRATCH + 0x10000 + 0x1000 * (len(text) % 13)
        o.write(where, text + b"\0")
        return where

    def visited(self, o):
        self.seen.append((signed(o.arg(0), 16), signed(o.arg(1)), signed(o.arg(2))))
        return int(len(self.seen) == self.stop)

    def serialize(self, mode, data=b""):
        o = self.o
        o.write(SCRATCH, struct.pack("<I", SCRATCH + 0x20000) + bytes(12))
        if data:
            o.write(SCRATCH + 0x20000, data)
        r = o.call("serialize_state", mode, SCRATCH)
        assert r == 0
        return o.read(SCRATCH + 0x20000, o.u32(SCRATCH) - SCRATCH - 0x20000)

    def printed(self):
        s, self.out = b"".join(self.out), []
        return s

    def do(self, op, *a):
        o, call = self.o, self.o.call
        if op == "reset":
            return self.reset() or ""
        if op == "load":
            self.serialize(0xB, open(a[0], "rb").read()[32:])
            return "1"
        if op == "get":
            r = call("object_get_" + a[0], a[1], a[2])
            return str(signed(r, 16) if a[0] in WORDS else signed(r))
        if op == "set":
            f, obj, slot, v = a
            call("object_set_" + f, obj, *([slot, v] if f in ("list_head", "capacity") else [v]))
            return ""
        if op in ("has", "mark", "unmark"):
            r = call({"has": "object_has_attr", "mark": "object_set_attr", "unmark": "object_clear_attr"}[op], *a)
            return str(r) if op == "has" else ""
        if op == "move":
            call("object_move", *a)
            return ""
        if op in ("inside", "isin", "fit", "visible", "reachable"):
            return str(call({"inside": "object_is_inside", "isin": "object_parent_slot_is", "fit": "object_check_capacity", "visible": "object_contents_visible",
                             "reachable": "object_contents_reachable"}[op], *a))
        if op == "walk":
            self.seen, self.stop = [], a[2]
            call("walk_object_tree", a[0], CALLBACK, a[1])
            return "".join("%d,%d,%d " % s for s in self.seen)
        if op == "menu":
            p, r = call("object_get_verb_menu", a[0]), []
            while o.u32(p + 4 * len(r)):
                r.append(o.u32(p + 4 * len(r)))
            return "".join("%d " % v for v in r)
        if op in ("addverb", "removeverb", "clearverbs"):
            r = call({"addverb": "verb_menu_add", "removeverb": "verb_menu_remove", "clearverbs": "verb_menu_clear"}[op], *a)
            return str(r) if op == "addverb" else ""
        if op in ("name", "display"):
            p = call("object_get_name" if op == "name" else "object_get_display_name", a[0])
            s = o.cstr(self_message(self, p)) if p else b""
            return h(b"" if s == b"<NULL>" else s)
        if op == "object":
            form, obj, verb = a
            o.write(SCRATCH + 0x100, bytes.fromhex(verb if verb != "-" else "") + b"\0")
            p = call("print_obj", stack=[form, obj, SCRATCH + 0x100])
            text = o.cstr(p) if p else b""
            if p and form & 7 == 3 and obj % 7 == 0:                 # the way that prints at once must give the same
                call("print_obj", stack=[form | 0x80, obj, SCRATCH + 0x100])
                if self.printed() != text:
                    return "prints something else"
            return h(text)
        if op == "fill":
            o.write(SCRATCH + 0x1000, bytes.fromhex(a[0] if a[0] != "-" else "") + b"\0")
            args = []
            for i, x in enumerate(a[1:]):
                if x[0] == "n":
                    args.append(int(x[1:]))
                else:
                    o.write(SCRATCH + 0x2000 + 0x400 * i, bytes.fromhex(x[1:]) + b"\0")
                    args.append(SCRATCH + 0x2000 + 0x400 * i)
            call("wprintf", stack=[SCRATCH + 0x1000] + args + [0] * 4)
            return h(self.printed())
        if op == "score":
            call("add_score", *a)
            return "%s %d" % (h(self.printed()), signed(o.u32(o.names["score"])))
        if op == "seed":
            call(SRAND, a[0])
            return ""
        if op == "random":
            if not a[0]:
                return str(call(RAND))
            o.write(SCRATCH + 0x3000, struct.pack("<64I", *range(64)))
            return str(call("random_pick", SCRATCH + 0x3000, a[0]))
        if op == "pending":
            return str(call("event_pending", a[0]))
        raise ValueError(op)


def self_message(ref, p):
    if p >> 28 != 15:
        return p
    ref.o.write(SCRATCH + 0x8000, ref.messages[p] + b"\0")
    return SCRATCH + 0x8000


def commands(rnd, ref, folder):
    """makes a series of commands; needs the original for the question whether a move is possible"""
    obj = lambda: rnd.choice([0, -1, COUNT + 1]) if rnd.random() < .03 else rnd.randrange(1, COUNT + 1)
    yield ("reset",)
    if rnd.random() < .7:
        # start from a savegame with random variables and attributes; what is where stays, so that the lists are sound
        name = os.path.join(folder, "random.sav")
        with open(name, "wb") as f:
            f.write(random_save(rnd, ref))
        yield "load", name
    yield "seed", rnd.randrange(1 << 31)
    kinds = ["get"] * 6 + ["set"] * 2 + ["has"] * 4 + ["mark"] * 3 + ["unmark"] * 2 + ["move"] * 6 + ["inside", "isin", "fit", "visible", "reachable"] * 2
    kinds += ["walk"] * 2 + ["menu"] * 2 + ["addverb"] * 2 + ["removeverb"] * 2 + ["clearverbs"] + ["name"] * 2 + ["display"] * 2 + ["object"] * 8
    kinds += ["fill"] * 3 + ["score", "random", "pending"]
    for _ in range(500):
        k = rnd.choice(kinds)
        if k == "get":
            yield k, rnd.choice(FIELDS), obj(), rnd.randrange(3)
        elif k == "set":                                             # fields that hold the lists together only change with move
            f = rnd.choice(["size", "capacity", "points", "icon", "default_verb"])
            yield k, f, obj(), rnd.randrange(2), rnd.choice([0, 1, 10, 1000, 70000, -1])
        elif k in ("has", "mark", "unmark"):
            yield k, obj(), rnd.randrange(0, 23)
        elif k == "move":
            o, p = obj(), rnd.choice([0, obj(), obj(), obj(), rnd.choice([1, 472])])
            t = ref.o.read(ref.o.names["object_table"] + 5 * (p - 1), 1)[0] if 0 < p <= COUNT else 1
            if o != p and 0 < o <= COUNT and 0 <= p <= COUNT and not ref.o.call("object_is_inside", p, o):
                yield k, o, p, rnd.randrange({1: 1, 2: 1, 3: 2, 4: 1, 5: 3}[t])
        elif k in ("inside", "visible", "reachable"):
            o = rnd.randrange(1, COUNT + 1)
            yield k, o, rnd.randrange(3) if k != "inside" else rnd.choice([obj(), ref.o.call("object_get_location", o) & 0xFFFF])
        elif k in ("isin", "fit"):
            o = obj()
            yield k, o, rnd.choice([rnd.randrange(1, COUNT + 1), ref.o.call("object_get_location", o) & 0xFFFF]), rnd.randrange(-1 if k == "isin" else 0, 2)
        elif k == "walk":
            o = rnd.choice([rnd.randrange(1, COUNT + 1), 1, 472])
            t = ref.o.read(ref.o.names["object_table"] + 5 * (o - 1), 1)[0]
            if t == 1 or o == 1:                                     # elsewhere the original starts with a variable that isn't set
                yield k, o, rnd.randrange(2), rnd.choice([0, 0, 3, 10])
        elif k == "menu":
            yield k, obj()
        elif k in ("addverb", "removeverb"):
            o = rnd.randrange(1, COUNT + 1)
            p = ref.o.call("object_get_verb_menu", o)
            verbs = [ref.o.u32(p + 4 * i) for i in range(4)]
            if p >= ref.o.names["verb_menu_pool"]:                   # without a list the original writes into something else
                yield k, o, rnd.choice(verbs + [rnd.randrange(1, 85)]) or 3
        elif k == "clearverbs":
            yield k, rnd.randrange(1, COUNT + 1)
        elif k in ("name", "display"):
            yield k, rnd.choice([obj(), rnd.choice(COMPUTED)])
        elif k == "object":
            form = rnd.randrange(8) | rnd.choice([0, 0x10]) | rnd.choice([0, 0x20]) | rnd.choice([0, 0x40])
            yield k, form, rnd.choice([obj(), obj(), 1, rnd.choice(COMPUTED)]), h(rnd.choice(VERBS).encode())
        elif k == "fill":
            f = rnd.choice(FORMATS)
            args = [rnd.choice(["t" + rnd.choice(VERBS).encode().hex(), "n%d" % signed(rnd.choice(sorted(ref.messages)))]) if c == "s" else "n%d" % rnd.randrange(32, 40000)
                    for c in conversions(f)]
            yield (k, h(f.encode())) + tuple(args)
        elif k == "score":
            yield k, rnd.choice([0, 1, 5, 10, -3]), rnd.randrange(2), rnd.randrange(2)
        elif k == "random":
            yield k, rnd.choice([0, 0, 2, 3, 10, 50])
        elif k == "pending":
            yield k, rnd.randrange(1, 41)


COMPUTED = [30, 36, 117, 181, 259, 306, 387, 388, 389, 390, 391, 392, 427, 466]


def conversions(f):
    out, i = [], 0
    while i < len(f):
        if f[i] == "%":
            i += 1
            while i < len(f) and f[i] in "+-.0123456789lhLNF":
                i += 1
            if i < len(f) and f[i] in "cdiouxXps":
                out.append(f[i])
        i += 1
    return out


def random_save(rnd, ref):
    """a savegame like the first state, but with other attributes and variables"""
    o = ref.o
    data = bytearray(32)
    for i in range(COUNT):
        t, a = struct.unpack("<BI", o.read(o.names["object_table"] + 5 * i, 5))
        rec = bytearray(o.read(a, [0, 29, 42, 48, 24, 49][t]))
        for b in range(8, 11 if t in (2, 3) else 10):
            rec[b] ^= rnd.randrange(256) & rnd.randrange(256)
        data += rec
    pool = o.names["verb_menu_pool"]
    for i in range(o.u32(o.names["save_region_count"])):
        a, n = struct.unpack("<II", o.read(o.names["save_regions"] + 8 * i, 8))
        data += o.read(a, n) if a == pool or rnd.random() < .3 else bytes(rnd.choice([0, 1, rnd.randrange(256)]) for _ in range(n))
    n = rnd.randrange(17)
    data += struct.pack("<I", n) + b"".join(struct.pack("<Bh", rnd.randrange(1, 41), rnd.randrange(1, 100)) for _ in range(16))
    return bytes(data)


REF = None


def series(job):
    global REF
    tool, seed = job
    if not REF:
        REF = Reference()
        ids = [0xF01300BC, 0xF004001F] + [0xF0000000 | b << 16 | i for b in (4, 12, 19) for i in range(0, 40, 7)]
        out = subprocess.run([tool, GAME], input="".join("message %x\n" % i for i in ids).encode(), capture_output=True).stdout.decode().split()
        REF.messages = {i: bytes.fromhex(t) for i, t in zip(ids, out) if t != "-" and b"%" not in bytes.fromhex(t) or i == 0xF004001F}
    REF.reset()
    with tempfile.TemporaryDirectory() as folder:
        done, results = [], []
        for c in commands(random.Random(seed), REF, folder):
            done.append(" ".join(map(str, c)))
            results.append(REF.do(*c))
        state = REF.serialize(3)
        save = os.path.join(folder, "end.sav")
        run = subprocess.run([tool, GAME], input="\n".join(done + ["save " + save]).encode() + b"\n", capture_output=True)
        lines = run.stdout.decode().replace("\r", "").split("\n")
        if run.returncode:
            return len(done), ["seed %d: state_ops ends with %d, %s" % (seed, run.returncode, run.stderr.decode())]
        bad = ["seed %d, %s: original %r, engine %r" % (seed, c, a, b) for c, a, b in zip(done, results, lines) if a.strip() != b.strip()]
        ours = open(save, "rb").read()[32:]
        if ours != state:
            i = next((i for i, (x, y) in enumerate(zip(ours, state)) if x != y), min(len(ours), len(state)))
            bad.append("seed %d: state differs at %#x, sizes %d and %d" % (seed, i + 32, len(state), len(ours)))
    return len(done), bad


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    if not os.path.exists(os.path.join(ROOT, "Dgate.LE")) or not os.path.exists(os.path.join(GAME, "OBJECT.DAT")):
        print("skipped: no Dgate.LE or game files")
        sys.exit(77)
    tool, n = os.path.abspath(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 40
    first = int(sys.argv[3]) if len(sys.argv) > 3 else 1
    count, bad = 0, []
    with concurrent.futures.ProcessPoolExecutor(min(8, max(1, os.cpu_count() // 2))) as pool:
        for c, b in pool.map(series, [(tool, s) for s in range(first, first + n)]):
            count += c
            bad += b
    for b in bad[:25]:
        print(b)
    print("%d series, %d commands, %d differences" % (n, count, len(bad)))
    sys.exit(bool(bad))


if __name__ == "__main__":
    main()
