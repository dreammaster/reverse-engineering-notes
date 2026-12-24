"""
Checks the handler digest against the machine code.

Every object handler, verb default, computed exit and timed event is run in a CPU emulator with random values for the
variables it tests, and its digest is evaluated for the same state. The calls made, their arguments, the variables
written and the result have to agree. Functions that only look something up run for real, all others are only noted.

    python reversing/scripts/verify_digest.py [rounds]       # from dgate/, needs the unicorn module; 2 rounds take about half a minute
"""
import collections
import concurrent.futures
import csv
import multiprocessing
import random
import re
import struct
import sys

import digest_handlers as D
from asm_eval import TooBig
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_MODE_32, Uc, UcError
from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_EBP, UC_X86_REG_EBX, UC_X86_REG_ECX, UC_X86_REG_EDI, UC_X86_REG_EDX,
                               UC_X86_REG_EIP, UC_X86_REG_ESI, UC_X86_REG_ESP)

REG = dict(eax=UC_X86_REG_EAX, edx=UC_X86_REG_EDX, ebx=UC_X86_REG_EBX, ecx=UC_X86_REG_ECX, esi=UC_X86_REG_ESI, edi=UC_X86_REG_EDI,
           ebp=UC_X86_REG_EBP)
BASE, SIZE = 0x10000, 0x100000
STACK, STOP = 0x300000, 0x3F0000
RESULT = 1              # what the noted functions return
TEXT = 0x12345          # and print_obj, whose result is an address
# these look things up in the object records and tables, and work without the rest of the game
REAL = {n for n in D.SILENT if n.startswith(("object_", "event_", "room_"))} - {"object_get_name", "object_get_desc"} | {"party_contains?"}


class Skip(Exception):
    """the digest has no definite value here"""


class Machine:
    def __init__(self, game):
        self.g = game
        self.uc = Uc(UC_ARCH_X86, UC_MODE_32)
        self.uc.mem_map(BASE, SIZE)
        self.uc.mem_map(STACK, 0x100000)
        self.image = b""
        for a in range(BASE, BASE + SIZE, 0x1000):
            try:
                self.image += game.img.bytes(a, 0x1000)
            except Exception:
                self.image += b"".join(self.byte(a + i) for i in range(0x1000))
        names = {r["address"]: r["name"] for r in csv.DictReader(open(D.OUT + "names_Dgate.tsv"), delimiter="\t")}
        self.name = {int(a, 16): n.rstrip("?") for a, n in names.items()}
        self.name.update({a: n for n, a in game.symbols.items()})
        self.address = {n: a for a, n in self.name.items()}
        for f in game.listing.funcs:
            a = game.listing.address_of(f)
            if a:
                self.address.setdefault(f, a)
                self.name.setdefault(a, f)
        self.uc.hook_add(UC_HOOK_CODE, self.on_code)
        self.uc.hook_add(UC_HOOK_MEM_WRITE, self.on_write)

    def byte(self, a):
        try:
            return self.g.img.bytes(a, 1)
        except Exception:
            return b"\0"

    def reset(self, patches):
        self.uc.mem_write(BASE, self.image)
        for a, b in patches:
            self.uc.mem_write(a, b)

    def on_write(self, uc, access, address, size, value, data):
        if self.log is not None and not self.inside and D.DATA <= address < BASE + SIZE:
            for i in range(size):
                self.written[address + i] = value >> 8 * i & 0xFF

    def on_code(self, uc, address, size, data):
        if self.inside:
            if address != self.inside:
                return
            self.inside = 0
        if self.log is None:
            return
        code = uc.mem_read(address, size)
        esp = uc.reg_read(UC_X86_REG_ESP)
        if code[0] in (0xE9, 0xEB):
            # a jump to the start of another function is a call followed by a return
            target = address + size + int.from_bytes(code[1:size], "little", signed=True)
            if self.name.get(target) not in self.g.listing.funcs or self.g.listing.funcs[self.name[target]] == self.start:
                return
            size = struct.unpack("<I", uc.mem_read(esp, 4))[0] - address
            esp += 4
            if self.name[target] not in REAL:
                uc.reg_write(UC_X86_REG_ESP, esp)
        elif code[0] == 0xE8:
            target = address + size + struct.unpack("<i", code[1:5])[0]
        elif code[0] == 0xFF and code[1] >> 3 & 7 == 2:
            target = None
        else:
            return
        name = self.name.get(target)
        after = address + size
        if name in REAL:
            self.inside = after
            return
        label = next((f for f in (name, "sub_%X" % (target or 0), (name or "") + "?") if f in self.g.listing.funcs), None)
        self.log.append((name, {r: uc.reg_read(REG[r]) for r in ("eax", "edx", "ebx", "ecx")}, struct.unpack("<12I", uc.mem_read(esp, 48))))
        n = self.g.ev.popped(label) if label else 0
        uc.reg_write(UC_X86_REG_ESP, esp + 4 * n)
        uc.reg_write(UC_X86_REG_EAX, TEXT if name and name.startswith("print_obj") else RESULT)
        uc.reg_write(UC_X86_REG_EIP, after)

    def run(self, address, regs, log):
        self.log, self.inside, self.written = log, 0, {}
        self.start = self.g.listing.funcs.get(self.name.get(address))
        self.uc.mem_write(STACK + 0x80000, struct.pack("<I", STOP))
        self.uc.reg_write(UC_X86_REG_ESP, STACK + 0x80000)
        for r in REG:
            self.uc.reg_write(REG[r], regs.get(r, 0x7777))
        self.uc.emu_start(address, STOP, count=60000)
        if self.uc.reg_read(UC_X86_REG_EIP) != STOP:
            raise Skip("doesn't end")
        return self.uc.reg_read(UC_X86_REG_EAX)

    # ---- evaluating the digest ------------------------------------------------------------------
    def value(self, v):
        if isinstance(v, int):
            return v & 0xFFFFFFFF
        t = v[0]
        if t == "m":
            x = int.from_bytes(self.uc.mem_read(v[1], v[2]), "little")
            return x | 0xFFFF0000 if v[2] == 2 and x & 0x8000 else x
        if t == "&":
            return v[1]
        if t == "call":
            if v[1] == "print_obj":
                return TEXT
            if v[1] in REAL:
                args = [self.value(a) for a in v[2]]
                x = self.run(self.address[v[1]], dict(zip(("eax", "edx", "ebx", "ecx"), args)), None)
                return x & 0xFFFF if self.g.kind(v) == "o" else x       # object ids are returned in ax
            return RESULT
        if t == "cond":
            return int(self.holds(*v[1:4]))
        if t == "op" and v[1] in "+-&|^*<<>>":
            return self.g.ev.arith(v[1], self.value(v[2]), self.value(v[3]))
        raise Skip(t)

    def holds(self, op, a, b):
        a, b = self.value(a), self.value(b)
        if op in ("==", "!="):
            return (a == b or a & 0xFFFF == b & 0xFFFF and (a >> 16 in (0, 0xFFFF)) and b >> 16 in (0, 0xFFFF)) == (op == "==")
        if a >> 31 or b >> 31:
            raise Skip("sign")          # the digest doesn't say whether a comparison is signed
        return {"<": a < b, "<=": a <= b, ">": a > b, ">=": a >= b}[op]

    def evaluate(self, tree, log, written):
        """performs a digest; returns the result"""
        for e in tree:
            if e[0] == "if":
                r = self.evaluate(e[2] if self.holds(*e[1]) else e[3], log, written)
                if r is not None:
                    return r
            elif e[0] == "ret":
                try:
                    return self.value(e[1]) if e[1][0:1] != ("?",) else "?"
                except TypeError:
                    return self.value(e[1])
                except Skip:
                    return "?"
            elif e[0] == "call":
                args = []
                for a in e[2]:
                    try:
                        args.append(self.value(a))
                    except Skip:
                        args.append(None)
                log.append((e[1], args))
            elif e[0] == "set":
                if e[1][0] != "m":
                    raise Skip("indexed write")
                try:
                    x = self.value(e[2])
                except Skip:
                    x = None
                for i in range(e[1][2]):
                    written[e[1][1] + i] = None if x is None else x >> 8 * i & 0xFF
                if x is None:
                    raise Skip("unknown value")
                self.uc.mem_write(e[1][1], (x & (1 << 8 * e[1][2]) - 1).to_bytes(e[1][2], "little"))
            else:
                raise Skip(e[0])
        return None


M = None


def setup():
    global M
    D.setup()
    M = Machine(D.GAME)


def compare(name, regs, verb, patches):
    """None if both agree, else what differs"""
    g = D.GAME
    ip = g.listing.funcs[name]
    tree = g.ev.tree(ip, g.state(regs, verb))
    a = M.address.get(g.listing.canonical(name)) or g.listing.address_of(name)
    log1, log2, w2 = [], [], {}
    M.reset(patches)
    r1 = M.run(a, regs, log1)
    w1 = M.written
    M.reset(patches)
    r2 = M.evaluate(tree, log2, w2)
    silent = {n.rstrip("?") for n in D.SILENT}
    log1 = [x for x in log1 if (x[0] or "").rstrip("?") not in silent]
    if len(log1) != len(log2):
        return "calls %s, digest %s" % ([x[0] for x in log1], [x[0] for x in log2])
    for (n1, r, stack), (n2, args) in zip(log1, log2):
        if n1 and n2 != "indirect" and n1.rstrip("?") != n2.rstrip("?"):
            return "calls %s, digest %s" % (n1, n2)
        real = stack if n2 in D.CDECL else [r["eax"], r["edx"], r["ebx"], r["ecx"]][:len(args)] + list(stack)
        if n2 not in D.CDECL and n2 != "indirect":
            k = len(g.ev.arity(n2)) if n2 in g.listing.funcs else min(4, len(args))
            real = [r[x] for x in ("eax", "edx", "ebx", "ecx")][:k] + list(stack)
        if n2 != "indirect":
            for i, x in enumerate(args):
                if x is not None and x != real[i] and x & 0xFFFF != real[i] & 0xFFFF:
                    return "%s argument %d is %#x, digest %#x" % (n2, i, real[i], x)
    if r2 is not None and r2 != "?" and r1 != r2 and r1 & 0xFFFF != r2 & 0xFFFF:
        return "returns %#x, digest %#x" % (r1, r2)
    if set(w1) != set(w2) or any(w2[k] is not None and w2[k] != w1[k] for k in w1):
        return "writes %s, digest %s" % ({hex(k): v for k, v in w1.items()}, {hex(k): v for k, v in w2.items()})
    return None


def states(name, rounds, wanted=None):
    """(registers, verb, patches) to try a function with; wanted: other cases than one of each kind"""
    g = D.GAME
    rnd = random.Random(name)
    m = re.search(r"; (\d+):", g.comment.get(name, ""))
    owner = int(m.group(1)) if m else 1
    rooms = [i for i in g.objects if i in ROOMS(g)]
    cases = []
    if name.startswith("objh_"):
        for ph in D.PHASES:
            if ph in D.VERB_PHASES:
                for verbs, _ in g.verb_groups(name, {"eax": ph}):
                    cases += [({"eax": ph}, v) for v in (rnd.sample(verbs, min(2, len(verbs))) if verbs else [3])]
            else:
                cases.append(({"eax": ph}, 3))
    elif name.startswith("exit_fn_"):
        cases = [({"eax": 1}, 3), ({"eax": 15}, 3)]
    elif name.startswith("verbdef_"):
        cases = [({}, v) for v in g.verb_default[g.symbols[name]]]
    else:
        cases = [({}, 3)]
    for regs, verb in wanted or cases:
        ip = g.listing.funcs[name]
        _, _, compared = g.ev.reach(ip, g.state(regs, verb))
        vs = {v[1]: v[2] for c in compared for v in D.walk(c) if v[0] == "m" and len(v) == 3 and isinstance(v[1], int) and v[1] >= D.DATA}
        # values worth trying: what the variable is compared with
        against = collections.defaultdict(lambda: [0, 1])
        for op, a, b in compared:
            if isinstance(a, tuple) and a[0] == "m" and isinstance(b, int):
                against[a[1]] += [b, b + 1]
        sym = g.symbols
        for k in range(rounds):
            patches = [(a, (rnd.choice(against[a]) & (1 << 8 * n) - 1).to_bytes(n, "little")) for a, n in vs.items() if g.listing.name.get(a) not in D.OBJECT_VARS]
            some = [v for a, vv in against.items() if g.listing.name.get(a) in D.OBJECT_VARS for v in vv if 0 < v <= len(g.objects)] or [1]
            other = rnd.choice(some + [rnd.randrange(1, len(g.objects) + 1)])
            dobj, iobj = (other, owner) if regs.get("eax") in (3, 4) else (owner, other)
            for var, v in (("current_dobj", dobj), ("current_iobj", iobj), ("current_room", rnd.choice([r for r in some if r in rooms] + [rnd.choice(rooms)]))):
                patches.append((sym[var], struct.pack("<H", v)))
            patches.append((sym["current_verb"], struct.pack("<I", verb)))
            # attributes at random, for the puzzle states kept there
            for c in compared:
                for v in D.walk(c):
                    if v[0] == "call" and v[1] == "object_has_attr" and len(v) >= 3 and all(isinstance(x, int) for x in v[2]) and rnd.random() < .5:
                        o, at = v[2]
                        rec = g.img.u32(sym["object_table"] + 5 * (o - 1) + 1)
                        bit = g.img.u8(sym["attribute_defs"] + 5 * (at - 1))
                        old = dict(patches).get(rec + 8 + bit // 8, bytes([g.img.u8(rec + 8 + bit // 8)]))[0]
                        patches.append((rec + 8 + bit // 8, bytes([old ^ 1 << bit % 8])))
            yield regs, verb, patches


def verify(job):
    name, rounds = job
    out = collections.Counter()
    bad = []
    for regs, verb, patches in states(name, rounds):
        try:
            r = compare(name, regs, verb, patches)
        except Skip as e:
            out["skipped: %s" % e] += 1
            continue
        except TooBig:
            out["skipped: too big"] += 1
            continue
        except UcError as e:
            out["skipped: emulator " + str(e)] += 1
            continue
        out["agree" if r is None else "DIFFER"] += 1
        if r:
            bad.append((name, regs, verb, r))
    return out, bad


_rooms = set()


def ROOMS(g):
    if not _rooms:
        _rooms.update(int(r["id"]) for r in D.table("objects.tsv") if r["type"] == "room")
    return _rooms


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 2
    D.setup()
    names = [n for n in D.GAME.listing.funcs if re.match(r"(objh|exit_fn|event|verbdef)_\d", n)]
    total, bad = collections.Counter(), []
    with concurrent.futures.ProcessPoolExecutor(max(1, multiprocessing.cpu_count() * 2 // 3), initializer=setup) as pool:
        for c, b in pool.map(verify, [(n, rounds) for n in names], chunksize=8):
            total += c
            bad += b
    for k, v in total.most_common():
        print("%6d %s" % (v, k))
    print("functions that differ: %d of %d" % (len({b[0] for b in bad}), len(names)))
    seen = set()
    for b in bad:
        if b[0] not in seen and len(seen) < 25:
            seen.add(b[0])
            print("  %s %s verb %s: %s" % (b[0], b[1], b[2], b[3][:300]))


if __name__ == "__main__":
    main()
