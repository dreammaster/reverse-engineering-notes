"""
Screenshots of the scripted DOSBox (.dgs: exact pixels and palette).

    python oracle/shot.py png A.dgs [B.dgs ...]         # writes A.png next to it
    python oracle/shot.py cmp A.dgs B.dgs [X1 Y1 X2 Y2 ...]   # compares colours; the rectangles are left out. Exit code 1 if they differ
    python oracle/shot.py sheet OUT.png A.dgs B.dgs ...  # all at half size on one sheet, three in a row

Format: "DGSHOT1", a line with width and height, 768 bytes palette (6 bit), width * height bytes.
"""
import struct
import sys
import zlib


class Shot:
    def __init__(self, path):
        magic, size, rest = open(path, "rb").read().split(b"\n", 2)
        assert magic == b"DGSHOT1", path
        self.w, self.h = map(int, size.split())
        self.palette = [tuple(v * 4 + (v >> 4) for v in rest[i * 3:i * 3 + 3]) for i in range(256)]
        self.pixels = rest[768:768 + self.w * self.h]

    def row(self, y, step=1):
        return b"".join(bytes(self.palette[p]) for p in self.pixels[y * self.w:(y + 1) * self.w:step])


def write_png(path, w, rows):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, len(rows), 8, 2, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(b"".join(b"\0" + r for r in rows))) + chunk(b"IEND", b""))


def compare(a, b, skip):
    if (a.w, a.h) != (b.w, b.h):
        return "sizes %dx%d and %dx%d" % (a.w, a.h, b.w, b.h)
    if a.pixels == b.pixels and a.palette == b.palette:
        return ""
    if [a.palette[p] for p in a.pixels] == [b.palette[p] for p in b.pixels]:
        return ""
    bad = [(i % a.w, i // a.w) for i in range(a.w * a.h) if a.palette[a.pixels[i]] != b.palette[b.pixels[i]]]
    bad = [(x, y) for x, y in bad if not any(l <= x < r and t <= y < d for l, t, r, d in skip)]
    if bad:
        xs, ys = zip(*bad)
        return "%d pixels differ, between %d,%d and %d,%d" % (len(bad), min(xs), min(ys), max(xs), max(ys))


def main():
    what, files = sys.argv[1], sys.argv[2:]
    if what == "png":
        for f in files:
            s = Shot(f)
            write_png(f.rsplit(".", 1)[0] + ".png", s.w, [s.row(y) for y in range(s.h)])
    elif what == "sheet":
        shots = [Shot(f) for f in files[1:]]
        w, h = max(s.w for s in shots) // 2, max(s.h for s in shots) // 2
        rows = []
        for i in range(0, len(shots), 3):
            line = shots[i:i + 3]
            for y in range(h):
                rows.append(b"".join((s.row(y * 2, 2) if y * 2 < s.h else b"").ljust(w * 3, b"\0") for s in line).ljust(w * 9, b"\0"))
        write_png(files[0], w * 3, rows)
    elif what == "cmp":
        n = list(map(int, files[2:]))
        result = compare(Shot(files[0]), Shot(files[1]), [n[i:i + 4] for i in range(0, len(n), 4)])
        print(result or "same")
        sys.exit(bool(result))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
