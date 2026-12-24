#!/usr/bin/env python3
"""Run every room's script-trigger hook in the trace host.   python tools/probe_triggers.py   -> docs/room_trigger_probe.tsv

For every type 2 trigger polygon in the rooms' region data (docs/formats.md, "Triggers, exits and room changes") run build/roomtrace.exe with
QFG5_TRIGGER=id, once per hero class at noon, and again at 22:00 where noon leads to no room change. Columns: room, id, class (0..2), init (ok / partial), result (ran / crash / timeout), change (the
room changes as room.view.entry, ';' separated), calls (engine calls made, names only) and hour.
"""
import os, re, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qgm
from probe_clicks import GAME, HOST, ROOT, dll_of, room_changes


def triggers(data):
    hdr = struct.unpack_from("<24I", data, 0)
    if not hdr[4]:
        return
    for k in range(struct.unpack_from("<I", data, hdr[4])[0]):
        at = struct.unpack_from("<I", data, hdr[4] + 4 + 4 * k)[0]
        yield struct.unpack_from("<5I", data, at)  # type, a, b, c, d


def probe(job, hour=12):
    room, dll, ident, cls = job
    env = dict(os.environ, QFG5_TRIGGER=str(ident), QFG5_HERO_CLASS=str(cls), QFG5_HOUR=str(hour), QFG5_ROOM=str(room))
    try:
        out = subprocess.run([HOST, os.path.join(GAME, "WData", "Rooms", "Room%03d.dll" % dll), "1"], env=env, capture_output=True,
                             timeout=20).stdout.decode("latin1")
    except subprocess.TimeoutExpired:
        return (room, ident, cls, "?", "timeout", "", "")
    init = "ok" if "== Init done" in out else "partial"
    if "== Trigger(" not in out:
        return (room, ident, cls, init, "crash", "", "")
    tail = out.split("== Trigger(", 1)[1].split("\n", 1)[1]
    change = room_changes(tail)
    calls = []
    for line in tail.split("\n"):
        m = re.match(r"\s+(?:Game\+0x[0-9A-F]+ (\S+?)\(|(\w+)#\d+ \+0x[0-9A-F]+ (\S+?)\(|(Camera[^(]*)\()", line)
        if m:
            calls.append(m.group(1) or m.group(3) or m.group(4))
    result = "ran" if "== Trigger returned" in tail else "crash"
    return (room, ident, cls, init, result, ";".join(change), ";".join(calls))


def probe_day_and_night(job):
    """The probe at noon; if that leads nowhere, at 22:00 too (some ways open only at night)."""
    row = probe(job)
    if not row[5]:
        night = probe(job, 22)
        if night[5]:
            return night + (22,)
    return row + (12,)


def main():
    cdn = qgm.spk_resources(os.path.join(GAME, "DATA", "CDN.SPK"))
    jobs = []
    for (t, room), data in sorted(cdn.items()):
        dll = dll_of(room)
        if t != 6 or not os.path.exists(os.path.join(GAME, "WData", "Rooms", "Room%03d.dll" % dll)):
            continue
        for ident in sorted({d for (kind, a, b, c, d) in triggers(data) if kind == 2}):
            jobs += [(room, dll, ident, cls) for cls in range(3)]
    with ThreadPoolExecutor(8) as ex:
        rows = list(ex.map(probe_day_and_night, jobs))
    with open(os.path.join(ROOT, "docs", "room_trigger_probe.tsv"), "w", newline="\n") as f:
        f.write("room\tid\tclass\tinit\tresult\tchange\tcalls\thour\n")
        for r in rows:
            f.write("\t".join(map(str, r)) + "\n")
    print(len(rows), "probes;", sum(r[4] == "ran" for r in rows), "ran;", sum(bool(r[5]) for r in rows), "change rooms")


if __name__ == "__main__":
    main()
