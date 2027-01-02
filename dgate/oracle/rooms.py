"""
Compares the engine's pictures of rooms with the original's: both restore a savegame with the player there (make_save of the engine), without animations.

    python oracle/rooms.py [ROOM ...]                      # all rooms by default
        --vga                  the VGA version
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
import glob
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import zlib

import run
import shot

BUILD = os.environ.get("DGATE_BUILD") or os.path.join(run.TEMP, "dgate", "build")
OUT = os.path.join(run.TEMP, "dgate", "rooms")
VERSION = "Dgate"          # "DgateVGA" with --vga
GAME = os.path.join(run.ROOT, "game", "DGATE")


def program(name):
    return os.path.join(BUILD, name + (".exe" if os.name == "nt" else ""))


def shuffled(room, seed):
    """Half of the attributes that overlays look at are set, half of their objects are where they can be seen, and half of the flags are on."""
    r = random.Random(seed * 1000 + int(room))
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


UNUSED = {"Dgate": 0x1E0C9, "DgateVGA": 0x1E006}        # a function of the original that nothing calls


def clicks(room, seed):
    r = random.Random(seed * 1000 + int(room))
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


def talk(what):
    """In room 198 two clicks make Zifnab talk; play_scene? is changed so that it is always the conversation we want."""
    number, file, entry = map(int, what.split(","))
    start, unused = run.symbols(VERSION)["play_scene?"], UNUSED[VERSION]
    patch = b"\xb8" + struct.pack("<I", number) + b"\xba" + struct.pack("<I", file << 8 | entry) + b"\x53\x51\x56\x57\x55\xe9"
    patch += struct.pack("<i", start + 5 - (unused + len(patch) + 4))
    out = ["+10 poke @0x%X %s" % (unused, patch.hex()), "+10 poke @0x%X e9%s" % (start, struct.pack("<i", unused - start - 5).hex()),
           "+10 talk %d" % (number << 16 | file << 8 | entry), "+200 move 302 95", "+100 click", "+1800 move 320 103", "+100 click"]
    r = random.Random(number)
    for i in range(10):
        out += ["+3500 shot t%d.dgs" % i, "+100 move %d %d" % (r.randrange(60, 600), r.randrange(230, 440)), "+200 click"]
    return ";".join(out)


def talks():
    out = set()
    for f in glob.glob(os.path.join(run.ROOT, "src", "dgate", "logic", "*.cpp")):
        with open(f) as text:
            for i, file, entry in re.findall(r"converse\((?:.* )?(\d+), pic\((\d+), (\d+)\)\)", text.read()):
                out.add("%s,%s,%s" % (i, file, entry))
    return sorted(out, key=lambda t: list(map(int, t.split(","))))


def person(entry):
    """Where the person is on the screen."""
    if entry not in PERSONS:
        name = os.path.join(OUT, "person_%s.bmp" % entry.replace(",", "_"))
        subprocess.run([program("export"), GAME, "pic"] + entry.split(",") + [name], check=True, stdout=subprocess.DEVNULL)
        with open(name, "rb") as f:
            w, h = struct.unpack("<ii", f.read(26)[18:])
        if VERSION == "DgateVGA":        # at 4, 4, and half as large (the export enlarges)
            PERSONS[entry] = (4, 4, 4 + w // 2, 4 + abs(h) * 5 // 12 + 1)
        else:
            PERSONS[entry] = (8, 8, 8 + w, 8 + abs(h))
    return PERSONS[entry]


PERSONS = {}


def copies(save, do):
    """"saves N;" at the start of what is done: N savegames in all, copies with other titles, each older than the one before."""
    m = re.match(r"saves (\d+);", do)
    if not m:
        return do, []
    made = []
    with open(save, "rb") as f:
        data = f.read()
    now = os.path.getmtime(save)
    for i in range(1, int(m.group(1))):
        made.append(os.path.join(os.path.dirname(save), "DGATE%03d.SAV" % i))
        with open(made[-1], "wb") as f:
            f.write((b"game%02d" % i).ljust(32, b"\0") + data[32:])
        os.utime(made[-1], (now - 60 * i,) * 2)
    return do[m.end():], made


def play(folder, save, more_saves, script):
    """Runs the engine; its savegames are in a folder of their own."""
    saves = os.path.join(folder, "saves")
    os.makedirs(saves, exist_ok=True)
    for f in os.listdir(saves):
        os.remove(os.path.join(saves, f))
    for f in [save] + more_saves:
        shutil.copy2(f, saves)
    file = os.path.join(folder, "engine.ts")
    with open(file, "w", newline="\n") as f:
        f.write(script)
    return subprocess.run([program("play"), GAME, file, folder, "--save", save, "--saves", saves, "--still"],
                          stdout=subprocess.DEVNULL, timeout=60).returncode


def compare(room, a):
    if a.menus:
        room, words, do = room.split(" | ")
        a = argparse.Namespace(**vars(a))
        a.menus, a.set, a.do, a.menus_line = None, words, do.strip(), True
        return room + " " + words, compare(room, a)[1]
    words, what = a.set, room
    if a.talk:
        room = 198
    name = "room_%d" % int(room)
    if a.set:
        name += "_" + (re.sub(r"\W+", "_", a.set) if len(a.set) < 80 else "set%08x" % zlib.crc32(a.set.encode()))
    if a.shuffle:
        words += " " + shuffled(room, a.shuffle)
        name += "_shuffle%d" % a.shuffle
    if a.visited:
        words += " visited"
        name += "_visited"
    if a.play:
        name += "_play%d" % a.play
    if a.talk:
        name += "_talk" + what.replace(",", "_")
    if a.hover:
        name += "_hover"
    if a.do:
        name += "_do%08x" % zlib.crc32(a.do.encode())
    if VERSION == "DgateVGA":
        name += "_vga"
    folder = os.path.join(OUT, name)
    os.makedirs(folder, exist_ok=True)
    save = os.path.join(folder, "DGATE000.SAV")
    subprocess.run([program("make_save"), save, "room", str(room)] + words.split(), check=True)
    do = a.do
    do, more_saves = copies(save, do or "")
    if a.play:
        do = clicks(room, a.play)
    if a.talk:
        do = talk(what)
    if a.hover:
        do = ";".join("+100 move %d %d;+300 shot p%02d.dgs" % (140 + 90 * x, 40 + 70 * y, y * 6 + x) for y in range(4) for x in range(6)) + (";" + do if do else "")
    more = "+4000 " if not do else "+4000 move 630 469\n" + do.replace(";", "\n").replace("\n ", "\n") + "\n+2000 "
    original = os.path.join(folder, "original.dgs")
    if not os.path.exists(original):
        script = os.path.join(folder, name + ".ts")
        with open(os.path.join(run.HERE, "scripts", "restore_still.ts")) as f:
            lines = f.read()
        if VERSION == "DgateVGA":
            lines = lines.replace("@0x83E28", "@0x83D14")        # the variable that stops the animations
        with open(script, "w") as f:
            f.write(re.sub(r"\S+ talk .*\n", "", lines.replace("+4000 shot", more + "shot")))
        ok, text = run.run(script, VERSION, False, 300, [save] + more_saves)
        made = os.path.join(run.TEMP, "dgate", "oracle", name + ("_vga" if VERSION == "DgateVGA" else ""))
        if not ok or not os.path.exists(os.path.join(made, "room.dgs")):
            return what, text
        for shots in re.findall(r"shot (\w+)\.dgs", more):
            shutil.copy(os.path.join(made, shots + ".dgs"), os.path.join(folder, "original_%s.dgs" % shots))
        shutil.copy(os.path.join(made, "room.dgs"), original)
    code = play(folder, save, more_saves, re.sub(r"\S+ poke .*\n", "", "+100 move 630 470\n%sshot room.dgs\n+1 exit\n" % more))
    if code:
        return what, "the engine stopped with %d" % code
    out = []
    pointer, x, y = {}, 0, 0
    for m in re.finditer(r"move (\d+) (\d+)|shot (\w+)\.dgs", more + "shot room.dgs"):
        if m.group(3):
            pointer[m.group(3)] = x, y
        else:
            x, y = int(m.group(1)), int(m.group(2))
    for s in re.findall(r"shot (\w+)\.dgs", more) + ["room"]:
        if not os.path.exists(os.path.join(folder, s + ".dgs")):
            out.append("no %s" % s)
            continue
        mine, theirs = shot.Shot(os.path.join(folder, s + ".dgs")), shot.Shot(original if s == "room" else os.path.join(folder, "original_%s.dgs" % s))
        skip = []
        if mine.w == 320 and VERSION == "Dgate" and not a.menus_line:
            # when a small screen opens, the original's pointer keeps the numbers it had on the large one until the mouse moves
            x, y = pointer[s]
            skip = [(px - 1, py - 1, px + 17, py + 17) for px, py in ((x // 2, y * 5 // 12), (min(x, 319), min(y, 199)))]
        text = shot.compare(mine, theirs, skip)
        if text and a.talk:
            # it moves at random; the comparison without it decides
            text = shot.compare(mine, theirs, skip + [person(what.split(",", 1)[1])])
        if text and "320x200" in text:
            text = "the original shows a screen of its own"
        if text:
            out.append(("%s: " % s if s != "room" else "") + text)
        if text and (a.play or a.talk):
            break       # everything after it follows from it
    return what, "; ".join(out)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("rooms", nargs="*")
    p.add_argument("--jobs", type=int, default=6)
    p.add_argument("--set", default="")
    p.add_argument("--shuffle", type=int, default=0)
    p.add_argument("--visited", action="store_true")
    p.add_argument("--talk", action="store_true", help="instead of rooms: conversations that the rules start, ID or ID,FILE,ENTRY; none: all. With random choices")
    p.add_argument("--play", type=int, default=0)
    p.add_argument("--menus", nargs="?", const="menus.txt", metavar="FILE", help="instead of rooms: what is in menus.txt, or in another list")
    p.add_argument("--hover", action="store_true")
    p.add_argument("--do", default="")
    p.add_argument("--vga", action="store_true")
    a = p.parse_args()
    a.menus_line = False
    if a.vga:
        global VERSION, GAME
        VERSION, GAME = "DgateVGA", GAME + "VGA"
    rooms = a.rooms or [int(r) for r in subprocess.run([program("make_save"), "rooms"], capture_output=True, text=True, check=True).stdout.split()]
    bad = 0
    if a.talk:
        rooms = [t for t in talks() if not a.rooms or t in a.rooms or t.split(",")[0] in a.rooms]
    if a.menus:
        with open(os.path.join(run.HERE, a.menus)) as f:
            rooms = [line for line in f if line.strip() and line[0] != "#"]
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        for room, text in pool.map(lambda r: compare(r, a), rooms):
            if text:
                bad += 1
                print("%s: %s" % (room, text), flush=True)
    print("%d %s, %d differ" % (len(rooms), "conversations" if a.talk else "rooms", bad))
    sys.exit(bool(bad))


if __name__ == "__main__":
    main()
