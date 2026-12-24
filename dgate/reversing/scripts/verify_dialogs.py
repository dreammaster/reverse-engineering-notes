"""
Checks the tables of digest_dialogs.py against the machine code, in the emulator of verify_digest.py:
  - every line of every menu: the calls and variables its function changes, for random states of the lines and variables
  - every text chosen by a function: the text and voice in dialog_texts.tsv
  - every handler that starts a conversation or switches a line: whether exactly those happen whose conditions,
    as written in the tables, hold

    python reversing/scripts/verify_dialogs.py [rounds]       # from dgate/, needs the unicorn module; about half a minute
"""
import collections
import concurrent.futures
import csv
import multiprocessing
import random
import re
import struct
import sys

import digest_dialogs as T
import digest_handlers as D
import verify_digest as V
from asm_eval import TooBig
from unicorn import UcError

V.REAL |= {"dialog_flag_is_set", "dialog_get_flag_ptr"}
G = DLG = ACTIONS = None
OPS = {"==": lambda a, b: a == b, "!=": lambda a, b: a != b, "<": lambda a, b: a < b, "<=": lambda a, b: a <= b,
       ">": lambda a, b: a > b, ">=": lambda a, b: a >= b}


def read(name):
    return list(csv.DictReader(open(D.OUT + name, encoding="utf-8"), delimiter="\t"))


def holds(cond):
    """evaluates a condition as it is written in the tables"""
    m = V.M
    if cond.startswith("not "):
        return not holds(cond[4:])
    f = re.fullmatch(r"0x([0-9a-f]+)\.(\d+) is (on|off)", cond)
    if f:
        menu, line = int(f[1], 16), int(f[2])
        return bool(m.uc.mem_read(G.symbols["dialog_item_flags"] + DLG.lines[menu, line]["index"], 1)[0] & 1) == (f[3] == "on")

    def operand(s):
        s = re.sub(r"^(-?\d+):.*", r"\1", s)
        if re.fullmatch(r"-?\d+", s):
            return int(s)
        c = re.fullmatch(r"(\w+\??)\((.*)\)", s)
        if c:
            if c[1] not in V.REAL:
                return V.RESULT if c[1] in D.GAME.listing.funcs or c[1] in V.M.address else skip(s)
            args = []
            for a in re.split(r", (?=[^,]*)", c[2]):
                attr = re.fullmatch(r"attr(\d+)", a)
                args.append(int(attr[1]) if attr else operand(a))
            return V.M.run(V.M.address[c[1]], dict(zip(("eax", "edx", "ebx", "ecx"), [a & 0xFFFFFFFF for a in args])), None) & 0xFFFF
        if s in G.symbols:
            a = G.symbols[s]
            n = WIDTH.get(s) or G.listing.width.get(s, 4)
            return int.from_bytes(m.uc.mem_read(a, n), "little", signed=n == 2)
        return skip(s)
    c = re.fullmatch(r"(.*?) (==|!=|<|<=|>|>=) (.*)", cond)
    if c:
        return OPS[c[2]](operand(c[1]), operand(c[3]))
    return bool(operand(cond))


def skip(s):
    raise V.Skip(s)


WIDTH = {}


def setup():
    global G, DLG, ACTIONS
    V.setup()
    D.GAME.__class__ = T.Game
    G, DLG = D.GAME, T.Dialogs(D.GAME)
    WIDTH.update({n: 2 for n in D.OBJECT_VARS})
    ACTIONS = collections.defaultdict(list)     # function -> [(place, conditions, action)]
    for r in read("dialog_scenes.tsv"):
        f, e = map(int, re.findall(r"\d+", r["picture"]))
        for place in r["where"].split("; "):
            ACTIONS[r["function"]].append((place, r["conditions"], ("play_scene", int(r["scene"], 0), f << 8 | e)))
    for r in read("dialog_lines.tsv"):
        for col, on in (("switched_on_by", 1), ("switched_off_by", 0)):
            for x in filter(None, r[col].split("; ")):
                m = re.fullmatch(r"(\w+) \((?:.*?)\)(?: ((?:phase|mode).*?|verb.*?)?)?(?: if (.*))?", x)
                if m and not x.startswith("0x"):
                    ACTIONS[m[1]].append((m[2] or "", m[3] or "", ("dialog_set_flag", int(r["menu"], 16), int(r["line"]), on)))


def towards(conds, rnd):
    """memory changes that make the simple ones of the conditions true"""
    out, flags = [], {}
    for c in conds:
        f = re.fullmatch(r"0x([0-9a-f]+)\.(\d+) is (on|off)", c)
        v = re.fullmatch(r"(\w+) (==|!=|<=|>=) (\d+)(?::.*)?", c)
        q = re.fullmatch(r"(not )?(object_parent_is|object_parent_slot_is|object_is_inside|object_has_attr)\((\d+):[^,]*, (?:attr)?(\w+)[^,]*(?:, (\d+))?\)", c)
        e = re.fullmatch(r"(not )?event_pending\((\d+)\)", c)
        if f:
            flags[G.symbols["dialog_item_flags"] + DLG.lines[int(f[1], 16), int(f[2])]["index"]] = bytes([f[3] == "on"])
        elif v and v[1] in G.symbols:
            n = WIDTH.get(v[1]) or G.listing.width.get(v[1], 4)
            out.append((G.symbols[v[1]], (int(v[3]) + (v[2] == "!=")).to_bytes(n, "little")))
        elif q:
            o, x = int(q[3]), int(q[4]) if q[4].isdigit() else V.M.value(("m", G.symbols[q[4]], 2))
            rec = G.img.u32(G.symbols["object_table"] + 5 * (o - 1) + 1)
            ty = G.img.u8(G.symbols["object_table"] + 5 * (o - 1))
            if q[2] == "object_has_attr":
                bit = G.img.u8(G.symbols["attribute_defs"] + 5 * (x - 1))
                a = rec + 8 + bit // 8
                old = dict(out).get(a, G.img.bytes(a, 1))[0]
                out.append((a, bytes([old & ~(1 << bit % 8) | (not q[1]) << bit % 8])))
            elif ty in (2, 3, 5):
                a = rec + (0x0A if ty == 5 else 0x0B)
                out.append((a, struct.pack("<H", x if not q[1] else 0)))
                if q[5]:
                    out.append((a + 2, bytes([int(q[5])])))
        elif e and not e[1]:
            out += [(G.symbols["events"], bytes([int(e[2]), 5, 0])), (G.symbols["event_count"], b"\1\0\0\0")]
    return out, list(flags.items())


def random_flags(rnd):
    n = G.img.u32(G.symbols["dialog_line_count"])
    return G.symbols["dialog_item_flags"], bytes(rnd.choice((0, 0, 1)) for _ in range(n))


def attempt(out, bad, where, check):
    try:
        r = check()
    except (V.Skip, TooBig, UcError) as e:
        out["skipped: %s %s" % (type(e).__name__, e)] += 1
        return
    out["agree" if r is None else "DIFFER"] += 1
    if r:
        bad.append((where, r))


def result(r):
    """the conversation code ignores what the function returns"""
    return None if r and r.startswith("returns ") else r


def lines(job):
    menu, rounds = job
    out, bad, rnd = collections.Counter(), [], random.Random(menu)
    count, first, fn = DLG.menus[menu]
    ptr = V.M.address["dialog_get_flag_ptr"]
    for k in range(count):
        V.M.reset([])
        if V.M.run(ptr, {"eax": menu, "edx": k}, None) != G.symbols["dialog_item_flags"] + first + k:
            bad.append((T.ref(menu, k), "flag isn't where the table says"))
        if not fn:
            continue
        for i in range(rounds):
            regs = {"eax": menu, "edx": k}
            _, _, compared = G.ev.reach(G.listing.funcs[fn], G.state(regs))
            own = [(v[1], bytes([rnd.choice((0, 1)) for _ in range(v[2])][:1]) + bytes(v[2] - 1))
                   for c in compared for v in D.walk(c) if v[0] == "m" and len(v) == 3 and isinstance(v[1], int) and v[1] >= D.DATA]
            # often everything off, which many of the conditions ask for
            flags = random_flags(rnd) if i % 2 else (G.symbols["dialog_item_flags"], bytes(G.img.u32(G.symbols["dialog_line_count"])))
            attempt(out, bad, T.ref(menu, k), lambda: result(V.compare(fn, regs, None, own + [flags])))
    return out, bad


def texts(job):
    """texts chosen by functions"""
    out, bad, rnd = collections.Counter(), [], random.Random(1)
    rows = {int(r["text"]): r["message"] for r in read("dialog_texts.tsv")}
    for t, x in DLG.texts.items():
        if x["string"] < 0x8000:
            continue
        fn = G.listing.name[G.img.u32(DLG.functions + 4 * (x["string"] - 0x8000))]
        names = set(re.findall(r"if (\w+) ", rows[t]))
        for i in range(8):
            patches = [(G.symbols[n], bytes([rnd.choice((0, 1))])) for n in names if n in G.symbols]
            for o, p in re.findall(r"object_parent_is\((\d+):[^,]*, (\d+)", rows[t]):
                rec = G.img.u32(G.symbols["object_table"] + 5 * (int(o) - 1) + 1)
                patches.append((rec + 0x0B, struct.pack("<H", rnd.choice((int(p), 0)))))
            patches.append((G.symbols["dialog_voice"], b"\xff\xff"))

            def check():
                V.M.reset(patches)
                log = []
                r = V.M.run(G.symbols[fn], {"edx": 0, "eax": 0}, log)
                w = V.M.written
                a = G.symbols["dialog_voice"]
                got = "msg(%d:%d)" % (r >> 16 & 0xFF, r & 0xFFFF) if r >> 24 == 0xF0 else "literal(%#x)" % r
                if a in w:
                    got += " voice %d" % (w[a] | w[a + 1] << 8)
                if rows[t].startswith("at random"):
                    return None if got in rows[t][10:].split(" / ") else "%s isn't in the table" % got
                V.M.reset(patches)
                want = []
                for part in rows[t].split(" / "):
                    what, _, c = part.partition(" if ")
                    if what.startswith(("msg(", "literal(")) and all(holds(x) for x in c.split(" and ") if x):
                        want.append(what)
                return None if want == [got] else "text is %s, table %s" % (got, want)
            attempt(out, bad, "text %d" % t, check)
    return out, bad


def handlers(job):
    """conversations started and lines switched by a handler"""
    name, rounds = job
    out, bad, rnd = collections.Counter(), [], random.Random(name)
    rows, cases = [], []
    for place, conds, action in ACTIONS[name]:
        phases = [int(x, 16) for x in re.findall(r"(?:phase|mode) ([0-9A-F,]+)", place) for x in x.split(",")]
        verbs = [int(x) for x in re.findall(r"(?:verb |, )(\d+):", place)]
        if "other verbs" in place:
            out["skipped: other verbs"] += 1
            return out, bad
        rows.append((phases, verbs, [c for c in conds.split(" and ") if c], action))
        for p in phases or [None]:
            for v in verbs or [3]:
                case = ({} if p is None else {"eax": p}, v)
                if case not in cases:
                    cases.append(case)
    seen = set()
    states = [(*x, [], []) for x in V.states(name, rounds, cases)]
    for phases, verbs, conds, _ in rows:
        # and states in which the conditions of one row hold as far as they are simple
        some = [({} if p is None else {"eax": p}, v) for p in phases or [None] for v in verbs or [3]]
        V.M.reset([])
        states += [(*x, *towards(conds, rnd)) for x in V.states(name, 4, some)]
    for regs, verb, patches, more, on in states:
        p = regs.get("eax")
        patches = patches + more

        def check():
            V.M.reset(patches + [flags] + on)
            log = []
            V.M.run(G.symbols[name], regs, log)
            got = set()
            for n, r, _ in log:
                n = (n or "").rstrip("?")
                if n == "play_scene":
                    got.add((n, r["eax"] & 0xFFFF, r["edx"] & 0xFFFF))
                elif n == "dialog_set_flag":
                    got.add((n, r["eax"] & 0xFFFF, r["edx"], r["ebx"] & 1))
            V.M.reset(patches + [flags] + on)
            want = {a for ph, vb, conds, a in rows if (not ph or p in ph) and (not vb or verb in vb) and all(map(holds, conds))}
            seen.update(got)
            return None if got == want else "does %s, tables %s" % (sorted(got - want), sorted(want - got))
        flags = random_flags(rnd)
        attempt(out, bad, "%s %s verb %s" % (name, regs, verb), check)
    for a in sorted({r[3] for r in rows} - seen):
        out["never seen: %s %s" % (name, a)] += 1
    out["actions in the tables"] += len({r[3] for r in rows})
    out["actions seen in the emulator"] += len(seen & {r[3] for r in rows})
    return out, bad


def run(job):
    kind, args = job
    return kind, {"lines": lines, "texts": texts, "handlers": handlers}[kind](args)


def main():
    rounds = int(sys.argv[1]) if len(sys.argv) > 1 else 3
    setup()
    jobs = [("handlers", (n, 25 * rounds)) for n in sorted(ACTIONS, key=lambda n: (n != "event_05", -len(ACTIONS[n])))] + [("texts", None)] + [("lines", (m, rounds)) for m in DLG.menus]
    total, bad = collections.defaultdict(collections.Counter), collections.defaultdict(list)
    with concurrent.futures.ProcessPoolExecutor(max(1, multiprocessing.cpu_count() * 2 // 3), initializer=setup) as pool:
        for kind, (c, b) in pool.map(run, jobs):
            total[kind] += c
            bad[kind] += b
    for kind in total:
        print(kind)
        for k, v in total[kind].most_common(60):
            print("%8d %s" % (v, k))
        shown = {}
        for where, what in bad[kind]:
            shown.setdefault(where.split()[0] if kind == "handlers" else where, (where, what))
        for where, what in list(shown.values())[:25]:
            print("    %s: %s" % (where, what[:300]))


if __name__ == "__main__":
    main()
