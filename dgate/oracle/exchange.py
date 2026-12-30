"""Savegames of the engine in the original and the other way round.

    python oracle/exchange.py [ROOM ...]

For each room: a savegame made by make_save is played for some turns and saved by the engine; both programs restore that and save it again, which has to give the
same bytes; then the engine restores the original's and saves it, again the same. Only the titles differ."""
import concurrent.futures
import glob
import os
import shutil
import subprocess
import sys

import rooms
import run

START = "4000 key ESC\n+3100 key ESC\n+3100 key ESC\n+3000 poke @0x83E28 01\n+100 type y\n+2000 key ENTER\n+100 move 630 470\n+4000 "
SAVE = "key S\n+900 type %s\n+900 key ENTER\n+2500 "
TURNS = "+4000 key Z\n+1500 key UP\n+3000 key Z\n+1500 "


def engine(folder, name, save, script):
    """The savegame that the script makes."""
    out = os.path.join(folder, name)
    os.makedirs(out, exist_ok=True)
    for f in glob.glob(os.path.join(out, "DGATE*.SAV")):
        os.remove(f)
    with open(os.path.join(out, "script.ts"), "w") as f:
        f.write(script)
    subprocess.run([rooms.program("play"), os.path.join(run.ROOT, "game", "DGATE"), os.path.join(out, "script.ts"), out, "--save", save, "--still"], check=True,
                   stdout=subprocess.DEVNULL, timeout=60)
    with open(os.path.join(out, "DGATE000.SAV"), "rb") as f:
        return f.read()


def check(room):
    folder = os.path.join(run.TEMP, "dgate", "exchange", str(room))
    os.makedirs(folder, exist_ok=True)
    first = os.path.join(folder, "first.sav")
    subprocess.run([rooms.program("make_save"), first, "room", str(room), "carry", "9"], check=True)
    played = engine(folder, "played", first, TURNS + SAVE % "played" + "exit\n")
    save = os.path.join(folder, "DGATE000.SAV")
    with open(save, "wb") as f:
        f.write(played)
    script = os.path.join(folder, "exchange_%s.ts" % room)
    with open(script, "w") as f:
        f.write(START + SAVE % "again" + "exit\n")
    ok, text = run.run(script, "Dgate", False, 120, [save])
    if not ok:
        return room, text
    with open(os.path.join(text.split("   ")[-1], "DGATE", "DGATE001.SAV"), "rb") as f:
        original = f.read()
    mine = engine(folder, "again", save, "+4000 " + SAVE % "again" + "exit\n")
    back = os.path.join(folder, "original.sav")
    with open(back, "wb") as f:
        f.write(original)
    last = engine(folder, "back", back, "+4000 " + SAVE % "again" + "exit\n")
    out = []
    for name, a, b in (("restored by both", original, mine), ("restored from the original's", original, last)):
        if a[32:] != b[32:]:
            where = [i for i in range(32, max(len(a), len(b))) if a[i:i + 1] != b[i:i + 1]]
            out.append("%s: %d bytes differ, at %s" % (name, len(where), " ".join("%x" % i for i in where[:12])))
    return room, "; ".join(out)


def main():
    todo = sys.argv[1:] or ["44", "87", "198", "300", "411", "217"]
    bad = 0
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        for room, text in pool.map(check, todo):
            bad += bool(text)
            if text:
                print("%s: %s" % (room, text))
    print("%d rooms, %d differ" % (len(todo), bad))
    sys.exit(bool(bad))


if __name__ == "__main__":
    main()
