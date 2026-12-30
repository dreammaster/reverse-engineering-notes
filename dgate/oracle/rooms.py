"""
Compares the engine's pictures of rooms with the original's: both restore a savegame with the player there (make_save of the engine), without animations.

    python oracle/rooms.py [ROOM ...]                      # all rooms by default
        --set "attr 5 15"      more words for make_save
        --shuffle N            in the state that the seed N gives: whatever the overlays of the pictures depend on is there or not, on or off
        --visited              the player has been everywhere (for the map)
        --do "+500 key F3"     more lines for both scripts, separated by ";"; the screenshot is taken 2 s after the last,
                               but there can be others in between: "+200 shot a.dgs"
        --play N               ten random clicks on verbs, things and places, the same for the same N, with a screenshot after each
        --hover                points at 24 places of the picture in turn, with a screenshot of each

The original's screenshots are kept in temp/dgate/rooms and only made once for each room and options. Needs the engine built in temp/dgate/build.
"""
import argparse
import concurrent.futures
import os
import random
import re
import shutil
import subprocess
import sys
import zlib

import run
import shot

BUILD = os.path.join(run.TEMP, "dgate", "build")
OUT = os.path.join(run.TEMP, "dgate", "rooms")


def program(name):
    return os.path.join(BUILD, name + (".exe" if os.name == "nt" else ""))


def shuffled(room, seed):
    """Half of the attributes that overlays look at are set, half of their objects are where they can be seen, and half of the flags are on."""
    r = random.Random(seed * 1000 + room)
    text = open(os.path.join(run.ROOT, "src", "dgate", "logic", "overlays.cpp"), encoding="utf-8").read()
    names = {}
    for kind in ("Obj", ""):
        for file in ("tables/names.h", "world.h", "gamestate.h"):
            body = open(os.path.join(run.ROOT, "src", "dgate", file), encoding="utf-8").read()
            for m in re.finditer(r"\b(\w+) = (\d+)", body):
                names.setdefault(m.group(1), int(m.group(2)))
    out = []
    value = lambda t: int(t) if t.isdigit() else names.get(t.split("::")[-1], 0)
    for o, place, attribute in re.findall(r"\{((?:Obj::)?\w+), ((?:Obj::)?\w+), [^,{}]+(?:, \d+\))?, (\w+), \d+\}", text):
        o, place, attribute = value(o), value(place), value(attribute)
        if o and place and place != o and r.random() < 0.5:
            out.append("move %d %d 0" % (o, place))
        if o and attribute and r.random() < 0.7:
            out.append("%s %d %d" % ("attr" if r.random() < 0.6 else "noattr", o, attribute))
    fields = re.findall(r"^\tuint8 (\w+);", open(os.path.join(run.ROOT, "src", "dgate", "tables", "savedvars.h"), encoding="utf-8").read(), re.M)
    for f in fields:
        if re.search(r"_v\.%s\b" % f, text) and r.random() < 0.5:
            out.append("var %s 0 1" % f)
    return " ".join(out)


def clicks(room, seed):
    r = random.Random(seed * 1000 + room)
    out = []
    for i in range(10):
        where = r.random()
        if where < 0.3:
            x, y = 30, 20 + 22 * r.randrange(12)
        elif where < 0.75:
            x, y = r.randrange(110, 620), r.randrange(15, 275)
        elif where < 0.95:
            x, y = 265 + 56 * r.randrange(6), 390 + 52 * r.randrange(2)
        else:
            x, y = 130, 390
        out += ["+200 move %d %d" % (x, y), "+300 shot m%d.dgs" % i]
        out += ["+100 rdown", "+100 rup"] if r.random() < 0.15 else ["+100 click"]
        out += ["+1800 shot n%d.dgs" % i]
    return ";".join(out)


def compare(room, a):
    words = a.set
    name = "room_%d" % room
    if a.set:
        name += "_" + re.sub(r"\W+", "_", a.set)
    if a.shuffle:
        words += " " + shuffled(room, a.shuffle)
        name += "_shuffle%d" % a.shuffle
    if a.visited:
        words += " visited"
        name += "_visited"
    if a.play:
        name += "_play%d" % a.play
    if a.hover:
        name += "_hover"
    if a.do:
        name += "_do%08x" % zlib.crc32(a.do.encode())
    folder = os.path.join(OUT, name)
    os.makedirs(folder, exist_ok=True)
    save = os.path.join(folder, "DGATE000.SAV")
    subprocess.run([program("make_save"), save, "room", str(room)] + words.split(), check=True)
    do = a.do
    if a.play:
        do = clicks(room, a.play)
    if a.hover:
        do = ";".join("+100 move %d %d;+300 shot p%02d.dgs" % (140 + 90 * x, 40 + 70 * y, y * 6 + x) for y in range(4) for x in range(6)) + (";" + do if do else "")
    more = "+4000 " if not do else "+4000 move 630 469\n" + do.replace(";", "\n").replace("\n ", "\n") + "\n+2000 "
    original = os.path.join(folder, "original.dgs")
    if not os.path.exists(original):
        script = os.path.join(folder, name + ".ts")
        with open(os.path.join(run.HERE, "scripts", "restore_still.ts")) as f:
            lines = f.read()
        with open(script, "w") as f:
            f.write(lines.replace("+4000 shot", more + "shot"))
        ok, text = run.run(script, "Dgate", False, 300, [save])
        made = os.path.join(run.TEMP, "dgate", "oracle", name)
        if not ok or not os.path.exists(os.path.join(made, "room.dgs")):
            return room, text
        for shots in re.findall(r"shot (\w+)\.dgs", more):
            shutil.copy(os.path.join(made, shots + ".dgs"), os.path.join(folder, "original_%s.dgs" % shots))
        shutil.copy(os.path.join(made, "room.dgs"), original)
    script = os.path.join(folder, "engine.ts")
    with open(script, "w") as f:
        f.write("+100 move 630 470\n%sshot room.dgs\n+1 exit\n" % more)
    code = subprocess.run([program("play"), os.path.join(run.ROOT, "game", "DGATE"), script, folder, "--save", save, "--still"], stdout=subprocess.DEVNULL, timeout=60).returncode
    if code:
        return room, "the engine stopped with %d" % code
    out = []
    for s in re.findall(r"shot (\w+)\.dgs", more) + ["room"]:
        if not os.path.exists(os.path.join(folder, s + ".dgs")):
            out.append("no %s" % s)
            continue
        text = shot.compare(shot.Shot(os.path.join(folder, s + ".dgs")), shot.Shot(original if s == "room" else os.path.join(folder, "original_%s.dgs" % s)), [])
        if text and "320x200" in text:
            text = "the original shows a screen of its own (magic)"
        if text:
            out.append(("%s: " % s if s != "room" else "") + text)
        if text and a.play:
            break       # everything after it follows from it
    return room, "; ".join(out)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("rooms", nargs="*", type=int)
    p.add_argument("--jobs", type=int, default=6)
    p.add_argument("--set", default="")
    p.add_argument("--shuffle", type=int, default=0)
    p.add_argument("--visited", action="store_true")
    p.add_argument("--play", type=int, default=0)
    p.add_argument("--hover", action="store_true")
    p.add_argument("--do", default="")
    a = p.parse_args()
    rooms = a.rooms or [int(r) for r in subprocess.run([program("make_save"), "rooms"], capture_output=True, text=True, check=True).stdout.split()]
    bad = 0
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        for room, text in pool.map(lambda r: compare(r, a), rooms):
            if text:
                bad += 1
                print("%d: %s" % (room, text), flush=True)
    print("%d rooms, %d differ" % (len(rooms), bad))
    sys.exit(bool(bad))


if __name__ == "__main__":
    main()
