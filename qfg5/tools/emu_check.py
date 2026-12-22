#!/usr/bin/env python3
"""Check the x86 interpreter (src/x86.cpp) against the processor.   python tools/emu_check.py [-v]

Each room's code is run twice in the trace host, natively and interpreted (QFG5_EMU), over the same mock engine: room setup, a click on every
panorama noun of docs/room_click_probe.tsv, every trigger of docs/room_trigger_probe.tsv, and a look and a talk on every character. The two logs
of engine calls must agree. Addresses, which differ from run to run, are masked, and differences only above bit 15 of an argument are counted
apart (see halfword_only). -v shows the first difference of each run that disagrees otherwise.
"""
import csv, glob, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from probe_clicks import GAME, HOST, ROOT, dll_of


def run(dll, env):
    try:
        out = subprocess.run([HOST, os.path.join(GAME, "WData", "Rooms", "Room%03d.dll" % dll), "1"], env=dict(os.environ, **env),
                             capture_output=True, timeout=60).stdout.decode("latin1")
    except subprocess.TimeoutExpired:
        return "timeout"
    return out


def mask(out):
    """The log without what may differ between two runs: heap and stack addresses, and the report of a crash."""
    out = out.replace("\r\n", "\n")
    out = re.sub(r"\n!! (EXCEPTION|interpreter:)[^\n]*(\n   [^\n]*)*", "\n!! fault", out)
    # anything that is not an address of the room image, a time stamp flag or a small number
    def address(m):
        v = int(m.group(0), 16)
        return m.group(0) if 0x10000000 <= v < 0x10040000 or v in (0x80000000, 0xC0000000, 0xFFFFFFFF, 0x40000000) else "P"
    out = re.sub(r"0x[0-9A-F]{5,8}\b", address, out)
    return re.sub(r"\b(?!1000)[0-9A-Fa-f]{8}\b", "P", out)   # what %p prints


def halfword_only(native, interpreted):
    """True if every difference between two logs is above bit 15 of an argument. MSVC pushes a 16-bit argument as a whole register, so those
    bits are leftovers, which the two runs need not share."""
    x, y = native.replace("\r\n", "\n").split("\n"), interpreted.replace("\r\n", "\n").split("\n")
    if len(x) != len(y):
        return False
    number = re.compile(r"0x([0-9A-F]+)\b")
    for p, q in zip(x, y):
        if mask(p) == mask(q):
            continue
        a, b = number.findall(p), number.findall(q)
        if number.sub("N", p) != number.sub("N", q) or any(mask("0x" + m) != mask("0x" + n) and int(m, 16) & 0xFFFF != int(n, 16) & 0xFFFF
                                                           for m, n in zip(a, b)):
            return False
    return True


def first_difference(a, b):
    x, y = a.split("\n"), b.split("\n")
    for i, (p, q) in enumerate(zip(x, y)):
        if p != q:
            return "  line %d\n    native      %s\n    interpreted %s" % (i + 1, p[:150], q[:150])
    return "  one log ends early (%d / %d lines): %s" % (len(x), len(y), (x + y)[min(len(x), len(y))][:150])


def jobs():
    exists = lambda room: os.path.exists(os.path.join(GAME, "WData", "Rooms", "Room%03d.dll" % room))
    for path in sorted(glob.glob(os.path.join(GAME, "WData", "Rooms", "Room*.dll"))):
        yield int(os.path.basename(path)[4:7]), "setup", {"QFG5_CLICK": "0,0,0"}
    for r in csv.DictReader(open(os.path.join(ROOT, "docs", "room_click_probe.tsv")), delimiter="\t"):
        dll = dll_of(int(r["room"]))
        if exists(dll):
            yield dll, "click", {"QFG5_CLICK": "%s,%s,%d" % (r["noun"], r["verb"], 9 if r["verb"] == "1" else 13)}
    for r in csv.DictReader(open(os.path.join(ROOT, "docs", "room_trigger_probe.tsv")), delimiter="\t"):
        dll = dll_of(int(r["room"]))
        if exists(dll):
            yield dll, "trigger", {"QFG5_TRIGGER": r.get("trigger") or r.get("id")}
    count = {}
    for r in csv.DictReader(open(os.path.join(ROOT, "docs", "room_cast.tsv")), delimiter="\t"):
        room = int(r["room"])
        count[room] = count.get(room, 0) + 1
    for room, n in count.items():
        # two more than the cast table has: the host also counts characters without a model
        for i in range(n + 2):
            for event in (9, 13):
                yield room, "character", {"QFG5_CHARCLICK": "%d,%d" % (i, event)}


def check(job, retries=2):
    """Run one job both ways; a disagreement is tried again, because a run over the mock engine that reads garbage need not repeat itself."""
    room, kind, env = job
    native, interpreted = run(room, env), run(room, dict(env, QFG5_EMU="1"))
    a, b = mask(native), mask(interpreted)
    same = a == b
    leftovers = not same and halfword_only(native, interpreted)
    if not same and not leftovers and retries:
        return check(job, retries - 1)[:7] + (True,)
    return job, same, a, b, native.count("\n"), "!! interpreter:" in interpreted, leftovers, False


def main():
    with ThreadPoolExecutor(8) as ex:
        results = list(ex.map(check, jobs()))
    totals = {}
    for (room, kind, env), same, a, b, lines, faulted, leftovers, retried in results:
        t = totals.setdefault(kind, [0, 0, 0, 0, 0, 0])
        t[0] += 1
        t[1] += same
        t[2] += lines
        t[3] += faulted
        t[4] += leftovers
        t[5] += retried
        if not same and not leftovers and "-v" in sys.argv:
            print(room, kind, {k: v for k, v in env.items()})
            print(first_difference(a, b))
    for kind, (runs, same, lines, faulted, leftovers, retried) in totals.items():
        print("%-10s %4d runs, %4d identical, %2d differ above bit 15 only, %d otherwise (%d tried again); %d interpreter faults; %d lines of log"
              % (kind, runs, same, leftovers, runs - same - leftovers, retried, faulted, lines))


if __name__ == "__main__":
    main()
