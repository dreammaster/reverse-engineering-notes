"""The main screen against checksums of screenshots that were equal to the original's (oracle/rooms.py).

    python src/tests/test_screen.py BUILDFOLDER GAMEFOLDER WORKFOLDER [--write]

Each line of screens.txt: room, clicks of rooms.py --play, words for make_save, then a checksum for each screenshot.
--write makes the checksums anew: only after rooms.py has found no difference for the same lines."""
import concurrent.futures
import hashlib
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "oracle"))
import rooms
import shot


def checksum(name):
    p = shot.Shot(name)
    data = b"".join(p.pixels.translate(bytes(c[i] for c in p.palette)) for i in range(3))
    return hashlib.sha1(data).hexdigest()[:12]


def run(line, build, game, work):
    room, seed, words = [f.strip() for f in line.split("|")[:3]]
    folder = os.path.join(work, "%s_%s" % (room, seed))
    os.makedirs(folder, exist_ok=True)
    save, script = os.path.join(folder, "T.SAV"), os.path.join(folder, "t.ts")
    subprocess.run([os.path.join(build, "make_save"), save, "room", room] + words.split(), check=True)
    with open(script, "w", newline="\n") as f:
        f.write("+100 move 630 470\n+4000 move 630 469\n+100 shot start.dgs\n" + rooms.clicks(int(room), int(seed)).replace(";", "\n") + "\n+1 exit\n")
    subprocess.run([os.path.join(build, "play"), game, script, folder, "--save", save, "--still"], check=True, stdout=subprocess.DEVNULL)
    names = ["start"] + [k + str(i) for i in range(10) for k in "mn"]
    return room, seed, words, [checksum(os.path.join(folder, n + ".dgs")) for n in names]


def main():
    build, game, work = sys.argv[1:4]
    if not os.path.exists(os.path.join(game, "DGATE.EXE")):
        return 77
    listing = os.path.join(HERE, "screens.txt")
    with open(listing) as f:
        lines = [l.strip() for l in f if l.strip()]
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        results = list(pool.map(lambda l: run(l, build, game, work), lines))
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
            print("room %s: differs from screenshot %d on (%d of %d)" % (room, wrong[0], len(wrong), len(sums)))
    print("%d rooms, %d differ" % (len(lines), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
