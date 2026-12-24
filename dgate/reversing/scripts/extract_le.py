"""
Extracts the game's own Linear Executable from a DOS/4GW-bound Watcom .EXE.

DGATE.EXE is [DOS/16M loader + bound DOS4GW kernel modules][MZ stub + LE image].
IDA only sees the first MZ (the extender), so the second part has to be cut out;
IDA's LE loader then handles it directly. Nothing is relocated or modified.

    python -I extract_le.py game/DGATE/DGATE.EXE DGATE.LE
"""
import struct
import sys


def find_le(d):
    """Returns the offset of the last MZ header whose e_lfanew leads to a valid LE header."""
    found = None
    p = d.find(b"MZ")
    while p >= 0:
        if p + 0x40 <= len(d):
            le = p + struct.unpack_from("<I", d, p + 0x3C)[0]
            # signature + little endian byte/word order + CPU type 386..586
            if d[le:le + 4] == b"LE\0\0" and struct.unpack_from("<H", d, le + 8)[0] in (2, 3, 4):
                found = (p, le)
        p = d.find(b"MZ", p + 1)
    if not found:
        raise SystemExit("no MZ+LE image found")
    return found


def main():
    src, dst = sys.argv[1:3]
    d = open(src, "rb").read()
    stub, le = find_le(d)

    def u32(o):
        return struct.unpack_from("<I", d, le + o)[0]

    pages, page_size, last_page = u32(0x14), u32(0x28), u32(0x2C)
    end = stub + u32(0x80) + (pages - 1) * page_size + last_page
    if end != len(d):
        raise SystemExit("image ends at %#x but the file is %#x bytes" % (end, len(d)))

    print("%s: stub at %#x, %d pages, entry %d:%08X" % (src, stub, pages, u32(0x18), u32(0x1C)))
    for i in range(u32(0x44)):
        size, base, flags, first, count, _ = struct.unpack_from("<6I", d, le + u32(0x40) + 24 * i)
        print("  object %d: base %#x size %#x flags %#x pages %d" % (i + 1, base, size, flags, count))
    with open(dst, "wb") as f:
        f.write(d[stub:])


main()
