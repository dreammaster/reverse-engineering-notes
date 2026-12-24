"""
Loads a Watcom LE image (Dgate.LE) into memory with its fixups applied, without IDA.

    img = LEImage("Dgate.LE")
    img.u32(0x853BC); img.fixups[0x853BC]     # address -> target of every 32-bit pointer
    img.map_address(other, 0x1A38B)           # the same variable or function in another build
"""
import struct


class LEImage:
    def __init__(self, path):
        d = open(path, "rb").read()
        le = struct.unpack_from("<I", d, 0x3C)[0]
        if d[le:le + 4] != b"LE\0\0":
            raise ValueError("%s is not an MZ+LE image" % path)

        def h(o):
            return struct.unpack_from("<I", d, le + o)[0]

        page_size, npages, last = h(0x28), h(0x14), h(0x2C)
        self.objects = []       # (base, size, flags, first page, bytearray)
        for i in range(h(0x44)):
            size, base, flags, first, count, _ = struct.unpack_from("<6I", d, le + h(0x40) + 24 * i)
            mem = bytearray(max(size, count * page_size))
            for p in range(count):
                n = last if first + p == npages else page_size
                o = h(0x80) + (first + p - 1) * page_size
                mem[p * page_size:p * page_size + n] = d[o:o + n]
            self.objects.append((base, size, flags, first, count, mem))
        self.entry = self.objects[h(0x18) - 1][0] + h(0x1C)

        # fixups: source type 7 (32-bit offset) and 8 (32-bit self-relative) carry addresses
        self.fixups = {}
        self.relative = {}
        pages = struct.unpack_from("<%dI" % (npages + 1), d, le + h(0x68))
        for pg in range(npages):
            base = next(b + (pg + 1 - f) * page_size for b, _, _, f, c, _ in self.objects if f <= pg + 1 < f + c)
            p, end = le + h(0x6C) + pages[pg], le + h(0x6C) + pages[pg + 1]
            while p < end:
                src, flags = d[p], d[p + 1]
                if flags & 3 or src & 0x20:
                    raise ValueError("unsupported fixup at %#x" % p)
                off = struct.unpack_from("<h", d, p + 2)[0]
                p += 4
                obj = struct.unpack_from("<H", d, p)[0] if flags & 0x40 else d[p]
                p += 2 if flags & 0x40 else 1
                if src & 15 == 2:
                    continue
                target = struct.unpack_from("<I" if flags & 0x10 else "<H", d, p)[0]
                p += 4 if flags & 0x10 else 2
                target = target + self.objects[obj - 1][0] & 0xFFFFFFFF    # biased table bases are "negative"
                if src & 15 == 7:
                    self.fixups[base + off] = target
                elif src & 15 == 8:
                    self.relative[base + off] = target
        for ea, t in self.fixups.items():
            self.write(ea, struct.pack("<I", t))
        for ea, t in self.relative.items():
            self.write(ea, struct.pack("<i", t - ea - 4))

    def _find(self, ea):
        for base, size, _, _, _, mem in self.objects:
            if base <= ea < base + len(mem):
                return mem, ea - base
        raise IndexError("address %#x is outside the image" % ea)

    def write(self, ea, data):
        for i, b in enumerate(data):        # a fixup may cross a page, never an object
            mem, o = self._find(ea + i)
            mem[o] = b

    def bytes(self, ea, n):
        mem, o = self._find(ea)
        return bytes(mem[o:o + n])

    def u8(self, ea):
        return self.bytes(ea, 1)[0]

    def u16(self, ea):
        return struct.unpack("<H", self.bytes(ea, 2))[0]

    def s16(self, ea):
        return struct.unpack("<h", self.bytes(ea, 2))[0]

    def u32(self, ea):
        return struct.unpack("<I", self.bytes(ea, 4))[0]

    def cstr(self, ea):
        mem, o = self._find(ea)
        return mem[o:mem.index(0, o)].decode("cp437")

    def is_code(self, ea):
        base, size = self.objects[0][:2]
        return base <= ea < base + size

    # --- finding the same thing in another build -------------------------------------------------

    def find_code(self, other, ea, length=48):
        """Address in `other` of the code at `ea`: compares bytes, ignoring everything that is relocated
        and the displacement of calls and far jumps. None unless there is exactly one match."""
        import re
        code = self.bytes(ea, length)
        wild = set()
        for f in self.fixups:
            if ea - 4 < f < ea + length:
                wild.update(range(f - ea, f - ea + 4))
        i = 0
        while i < length:
            if i not in wild:
                if code[i] in (0xE8, 0xE9):
                    wild.update(range(i + 1, i + 5))
                    i += 5
                    continue
                if code[i] == 0x0F and i + 1 < length and 0x80 <= code[i + 1] < 0x90:
                    wild.update(range(i + 2, i + 6))
                    i += 6
                    continue
            i += 1
        pat = b"".join(b"." if i in wild else re.escape(code[i:i + 1]) for i in range(length))
        hits = [m.start() for m in re.finditer(b"(?=" + pat + b")", bytes(other.objects[0][5]), re.S)]
        return other.objects[0][0] + hits[0] if len(hits) == 1 else None

    def map_address(self, other, ea):
        """Where `ea` (variable, table or function) lives in `other`, by majority of the code referring to it."""
        import collections
        votes = collections.Counter()
        if self.is_code(ea):
            for n in (64, 40, 24):
                m = self.find_code(other, ea, n)
                if m is not None and ea not in self.fixups:
                    return m
        for src, t in self.fixups.items():
            if t == ea and self.is_code(src):
                for back, n in ((12, 40), (4, 32), (24, 60), (40, 48)):
                    m = self.find_code(other, src - back, n)
                    if m is not None and m + back in other.fixups:
                        votes[other.fixups[m + back]] += 1
                        break
        if not votes:
            return None
        best = votes.most_common(2)
        return best[0][0] if len(best) == 1 or best[0][1] > best[1][1] else None
