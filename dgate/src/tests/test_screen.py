"""The main screen against checksums of screenshots that were equal to the original's (oracle/rooms.py).

    python src/tests/test_screen.py BUILDFOLDER GAMEFOLDER WORKFOLDER [--write]

Each line of screens.txt: room, what is done, words for make_save, then a checksum for each screenshot. What is done: the seed of rooms.py --play,
"talk" and a conversation of rooms.py --talk, "menu": the line of oracle/menus.txt with this room
and these words, or a file in oracle/ and the number of its line.
--write makes the checksums anew: only after rooms.py has found no difference for the same lines."""
import concurrent.futures
import hashlib
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
run_folder = os.path.join(HERE, "..", "..", "oracle")
sys.path.insert(0, run_folder)
import rooms
import shot


def checksum(name):
    p = shot.Shot(name)
    data = b"".join(p.pixels.translate(bytes(c[i] for c in p.palette)) for i in range(3))
    return hashlib.sha1(data).hexdigest()[:12]


def run(line, work):
    room, what, words = [f.strip() for f in line.split("|")[:3]]
    folder = os.path.join(work, "_".join([room, what.replace(",", "_").replace(" ", "_")] + (words.split() if what == "menu" else [])))
    os.makedirs(folder, exist_ok=True)
    save = os.path.join(folder, "DGATE000.SAV")
    subprocess.run([rooms.program("make_save"), save, "room", room] + words.split(), check=True)
    more = []
    if what == "menu":
        with open(os.path.join(run_folder, "menus.txt")) as f:
            do = next(l.split(" | ")[2] for l in f if l.startswith("%s | %s | " % (room, words)))
        do, more = rooms.copies(save, do)
    elif re.match(r"\w+\.txt \d+$", what):
        name, number = what.split()
        with open(os.path.join(run_folder, name)) as f:
            _, words, do = [l for l in f if l.strip() and l[0] != "#"][int(number) - 1].split(" | ")
        subprocess.run([rooms.program("make_save"), save, "room", room] + words.split(), check=True)
        words = ""
        do, more = rooms.copies(save, do)
    elif what.startswith("talk "):
        do = rooms.talk(what[5:])
    else:
        do = rooms.clicks(int(room), int(what))
    script = "+100 move 630 470\n+4000 move 630 469\n+100 shot start.dgs\n" + do.strip().replace(";", "\n") + "\n+2000 shot end.dgs\n+1 exit\n"
    if rooms.play(folder, save, more, script):
        return room, what, words, ["stopped"]
    return room, what, words, [checksum(os.path.join(folder, n + ".dgs")) for n in re.findall(r"shot (\w+)\.dgs", script)]


def main():
    build, game, work = sys.argv[1:4]
    os.environ["DGATE_BUILD"] = rooms.BUILD = build
    if not os.path.exists(os.path.join(game, "DGATE.EXE")):
        return 77
    listing = os.path.join(HERE, "screens.txt")
    with open(listing) as f:
        lines = [l.strip() for l in f if l.strip()]
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        results = list(pool.map(lambda l: run(l, work), lines))
    if "--write" in sys.argv:
        with open(listing, "w", newline="\n") as f:
            for room, seed, words, sums in results:
                f.write("%s | %s | %s | %s\n" % (room, seed, words, " ".join(sums)))
        return 0
    bad = 0
    for line, (room, seed, words, sums) in zip(lines, results):
        wrong = [i for i, (a, b) in enumerate(zip(line.split("|")[3].split(), sums)) if a != b]
        if wrong:
            bad += 1
            print("room %s, %s %s: differs from screenshot %d on (%d of %d)" % (room, seed, words, wrong[0], len(wrong), len(sums)))
    print("%d rooms, %d differ" % (len(lines), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
