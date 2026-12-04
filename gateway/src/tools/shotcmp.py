"""
Screenshot tool for the graphics layout (PPM = what the oracle's {SHOT} token and the port's GW_SHOT write).

    python shotcmp.py png <in.ppm> <out.png>           convert
    python shotcmp.py crop <in.ppm> <out.png> x0 y0 x1 y1 [scale]   a magnified part of the screen
    python shotcmp.py cmp <a.ppm> <b.ppm> [diff.png] [--ignore x0,y0,x1,y1 ...]   count differing pixels, report the bounding box of the differences,
                                                       optionally write a PNG with the differing pixels in red over a dimmed copy of a
                                                       (--ignore: rectangles of animated pictures that depend on the clock; both sides are reduced to 5-6-5 bits per colour first: the oracle's DOSBox renders VGA in 16 bit colour)

Exit code 0 = identical, 1 = different.
"""
import struct
import sys
import zlib


def read_ppm(path):
    d = open(path, "rb").read()
    pos = 0
    fields = []
    while len(fields) < 4:
        while d[pos:pos + 1].isspace():
            pos += 1
        if d[pos:pos + 1] == b"#":
            while d[pos:pos + 1] != b"\n":
                pos += 1
            continue
        start = pos
        while not d[pos:pos + 1].isspace():
            pos += 1
        fields.append(d[start:pos])
    pos += 1
    if fields[0] != b"P6":
        raise SystemExit("%s: not a P6 file" % path)
    w, h = int(fields[1]), int(fields[2])
    return w, h, d[pos:pos + w * h * 3]


def quant565(rgb):
    out = bytearray(len(rgb))
    for i in range(0, len(rgb), 3):
        out[i] = ((rgb[i] >> 3) * 0x21) >> 2
        out[i + 1] = ((rgb[i + 1] >> 2) * 0x41) >> 4
        out[i + 2] = ((rgb[i + 2] >> 3) * 0x21) >> 2
    return bytes(out)


def write_png(path, w, h, rgb):
    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    rows = b"".join(b"\0" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b"")
    open(path, "wb").write(png)


def main():
    if len(sys.argv) >= 4 and sys.argv[1] == "png":
        w, h, rgb = read_ppm(sys.argv[2])
        write_png(sys.argv[3], w, h, rgb)
        return 0
    if len(sys.argv) >= 8 and sys.argv[1] == "crop":
        w, h, rgb = read_ppm(sys.argv[2])
        x0, y0, x1, y1 = [int(v) for v in sys.argv[4:8]]
        k = int(sys.argv[8]) if len(sys.argv) > 8 else 4
        out = bytearray()
        for y in range(y0, y1):
            row = bytearray()
            for x in range(x0, x1):
                row += rgb[(y * w + x) * 3:(y * w + x) * 3 + 3] * k
            out += bytes(row) * k
        write_png(sys.argv[3], (x1 - x0) * k, (y1 - y0) * k, bytes(out))
        return 0
    if len(sys.argv) >= 4 and sys.argv[1] == "cmp":
        args = sys.argv[2:]
        ignore = []
        while "--ignore" in args:
            k = args.index("--ignore")
            ignore.append([int(v) for v in args[k + 1].split(",")])
            del args[k:k + 2]
        sys.argv = sys.argv[:2] + args
        wa, ha, a = read_ppm(sys.argv[2])
        wb, hb, b = read_ppm(sys.argv[3])
        a, b = quant565(a), quant565(b)
        if (wa, ha) != (wb, hb):
            print("size differs: %dx%d vs %dx%d" % (wa, ha, wb, hb))
            return 1
        out = bytearray(len(a))
        count = 0
        x0 = y0 = 1 << 30
        x1 = y1 = -1
        for y in range(ha):
            for x in range(wa):
                i = (y * wa + x) * 3
                if a[i:i + 3] != b[i:i + 3] and not any(r[0] <= x <= r[2] and r[1] <= y <= r[3] for r in ignore):
                    count += 1
                    x0, y0, x1, y1 = min(x0, x), min(y0, y), max(x1, x), max(y1, y)
                    out[i:i + 3] = b"\xff\x00\x00"
                else:
                    out[i:i + 3] = bytes(v // 3 for v in a[i:i + 3])
        print("%d of %d pixels differ" % (count, wa * ha) + (" (box %d,%d - %d,%d)" % (x0, y0, x1, y1) if count else ""))
        if len(sys.argv) > 4:
            write_png(sys.argv[4], wa, ha, bytes(out))
        return 1 if count else 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main())
