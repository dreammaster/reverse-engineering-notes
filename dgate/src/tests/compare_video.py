"""Decodes the SVGA videos (.Q) with the original's own function in the emulator, and compares every frame with the engine's.

    python src/tests/compare_video.py EXPORT.EXE GAMEFOLDER [NUMBER ...] [--frames N]        # from dgate/; all videos and frames if none are given

GAMEFOLDER has DGATE in it. What the engine makes of a frame comes as a checksum from export's "videosums".
"""
import argparse
import glob
import os
import struct
import subprocess
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SKIPPED = 77
sys.path[:0] = [HERE, os.path.join(ROOT, "reversing", "scripts")]
try:
    import le_image
    from original import Original
except ImportError as e:
    print("skipped: %s" % e)
    sys.exit(SKIPPED)

MAKE_TABLE, DECODE, WIDTH, FILE, PICTURE = 0x6C890, 0x758B0, 640, 0x4000000, 0x5000000


def frames(data):
    p, out = 0x16, []
    while True:
        kind, size = struct.unpack_from("<HI", data, p)
        p += 6
        if kind == 0xFFFF:
            return out
        if kind == 2:
            out.append((p, size))
        p += size


def main():
    a = argparse.ArgumentParser()
    a.add_argument("export")
    a.add_argument("game")
    a.add_argument("numbers", nargs="*")
    a.add_argument("--frames", type=int, default=1 << 30)
    a = a.parse_args()
    folder = os.path.join(a.game, "DGATE")
    numbers = a.numbers or sorted(os.path.basename(f)[5:-2] for f in glob.glob(folder + "/DGATE*.Q"))
    if not numbers or not os.path.exists(os.path.join(ROOT, "Dgate.LE")):
        print("skipped: no videos or no Dgate.LE")
        return SKIPPED
    o = Original(os.path.join(ROOT, "Dgate.LE"), os.path.join(ROOT, "reversing", "analysis", "symbols_Dgate.tsv"), le_image)
    o.uc.mem_map(FILE, 0x1000000)
    o.uc.mem_map(PICTURE, 0x100000)
    o.call(MAKE_TABLE, PICTURE)
    wrong = total = 0
    for n in numbers:
        with open(os.path.join(folder, "DGATE%s.Q" % n), "rb") as f:
            data = f.read()
        w, h = struct.unpack_from("<2H", data, 4)
        assert w == WIDTH
        r = subprocess.run([a.export, folder, "videosums", str(int(n))], capture_output=True, text=True)
        sums = r.stdout.split()
        chunks = frames(data)
        if r.returncode or len(sums) != len(chunks):
            print("%s: the engine has %d frames of %d %s" % (n, len(sums), len(chunks), r.stderr.strip()))
            wrong += 1
            continue
        o.write(PICTURE, bytes(w * h))
        bad = []
        for i, (p, size) in enumerate(chunks[:a.frames]):
            o.write(FILE, data[p:p + size + 8])
            o.call(DECODE, FILE, PICTURE)
            total += 1
            if zlib.adler32(o.read(PICTURE, w * h)) != int(sums[i], 16):
                bad.append(i)
        if bad:
            print("%s: %d frames differ, the first is %d" % (n, len(bad), bad[0]))
            wrong += 1
    print("%d videos, %d frames, %d videos differ" % (len(numbers), total, wrong))
    return int(wrong != 0)


if __name__ == "__main__":
    sys.exit(main())
