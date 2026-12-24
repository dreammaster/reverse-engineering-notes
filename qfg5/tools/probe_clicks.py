#!/usr/bin/env python3
"""Sweep the room DLLs' click handlers in the trace host.   python tools/probe_clicks.py   -> docs/room_click_probe.tsv

For every panorama noun (FTR id) of every room and the verbs look (verb 1, event 9) and act (verb 4, event 13), run build/roomtrace.exe with
QFG5_CLICK=noun,verb,type and record what the room's OnEvent does. Columns: room, noun, verb, init (ok / partial: Init() stopped early in the
mock engine, so the result is less reliable), result (default = the handler returned nonzero, the engine then speaks the context tree line;
handled = it returned 0; crash), change (room changes as room.view.entry), calls (engine calls made, names only, ';' separated).
"""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qgm, ftr

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = os.environ.get("QFG5_DIR", r"d:/GOG Games/Quest for Glory 5")
HOST = os.path.join(ROOT, "build", "roomtrace.exe")
ALIASES = [(581, 589, 581), (591, 599, 591), (601, 609, 601), (611, 619, 611), (621, 629, 621), (260, 269, 260), (800, 801, 790),
           (805, 806, 795), (681, 681, 680), (691, 691, 690), (701, 705, 700), (765, 765, 760), (766, 766, 761), (767, 767, 762)]

def dll_of(room):
    for a, b, d in ALIASES:
        if a <= room <= b: return d
    return room

def room_changes(log):
    """Destinations (room.view.entry) of the room changes in a trace: the engine call itself, or script step 0x41 which makes it later,
    AppCall(time, delay, room, view, entry, mode) / AddAtom(time, delay, 0x41, room, view, entry, ...)."""
    change = [".".join(m) for m in re.findall(r"== ChangeRoom (-?\d+) (-?\d+) (-?\d+)", log)]
    for pattern in (r"QGScript_AppCall\((?:0x[0-9A-F]+, ){2}0x([0-9A-F]+), 0x([0-9A-F]+), 0x([0-9A-F]+)",
                    r"QGScript_AddAtom\((?:0x[0-9A-F]+, ){2}0x41, 0x([0-9A-F]+), 0x([0-9A-F]+), 0x([0-9A-F]+)"):
        change += [".".join(str(int(v, 16)) for v in m) for m in re.findall(pattern, log)]
    return change

def probe(job):
    room, dll, noun, verb, etype = job
    env = dict(os.environ, QFG5_CLICK="%d,%d,%d" % (noun, verb, etype), QFG5_ROOM=str(room))
    try:
        out = subprocess.run([HOST, os.path.join(GAME, "WData", "Rooms", "Room%03d.dll" % dll), "1"], env=env, capture_output=True,
                             timeout=20).stdout.decode("latin1")
    except subprocess.TimeoutExpired:
        return (room, noun, verb, "?", "timeout", "", "")
    init = "ok" if "== Init done" in out else "partial"
    if "== Click(" not in out:
        return (room, noun, verb, init, "crash", "", "")
    tail = out.split("== Click(", 1)[1].split("\n", 1)[1]
    body = tail.split("== Click returned", 1)
    calls = []
    for line in body[0].split("\n"):
        m = re.match(r"\s+(?:Game\+0x[0-9A-F]+ (\S+?)\(|(\w+)#\d+ \+0x[0-9A-F]+ (\S+?)\(|(Camera[^(]*)\()", line)
        if m: calls.append(m.group(1) or m.group(3) or m.group(4))
    if len(body) < 2 or "EXCEPTION" in body[0]:
        result = "crash"
    else:
        result = "default" if int(body[1].split()[0]) else "handled"
    return (room, noun, verb, init, result, ";".join(room_changes(body[0])), ";".join(calls))

def main():
    cdn = qgm.spk_resources(os.path.join(GAME, "DATA", "CDN.SPK"))
    nouns = {}
    for (t, rid), d in cdn.items():
        if t == 1 and rid != 9000:
            nouns.setdefault(rid // 10, set()).update(i["id"] for i in ftr.parse_ftr(d))
    jobs = []
    for room, ids in sorted(nouns.items()):
        dll = dll_of(room)
        if not os.path.exists(os.path.join(GAME, "WData", "Rooms", "Room%03d.dll" % dll)): continue
        for n in sorted(ids):
            jobs += [(room, dll, n, 1, 9), (room, dll, n, 4, 13)]
    with ThreadPoolExecutor(8) as ex:
        rows = list(ex.map(probe, jobs))
    out = os.path.join(ROOT, "docs", "room_click_probe.tsv")
    with open(out, "w", newline="\n") as f:
        f.write("room\tnoun\tverb\tinit\tresult\tchange\tcalls\n")
        for r in rows: f.write("%d\t%d\t%d\t%s\t%s\t%s\t%s\n" % r)
    from collections import Counter
    print(len(rows), "probes", Counter(r[4] for r in rows), Counter(r[3] for r in rows))

if __name__ == "__main__":
    main()
