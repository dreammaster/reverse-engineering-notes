"""
slh_decoded.exe as it sits in memory. Addresses are the ones slh.idb and slh.asm
use (loaded at paragraph 0x1000, fixups applied), so sub_10600 is at 0x10600.

Names used by the readers of the object tables are defined here: the globals are
DGROUP words that hold the segment of each far table.
"""
import os
import struct

BASE = 0x10000
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')


class Image:
    def __init__(self, path=os.path.join(ROOT, 'slh_decoded.exe')):
        with open(path, 'rb') as f:
            d = f.read()
        count, header = struct.unpack_from('<2H', d, 6)
        table = struct.unpack_from('<H', d, 24)[0]
        self.mem = bytearray(0x100000)
        body = d[header * 16:]
        self.delta = BASE - header * 16   # file offset in the decoded exe -> address
        self.mem[BASE:BASE + len(body)] = body
        self.code_segments = set()
        for i in range(count):
            off, seg = struct.unpack_from('<2H', d, table + 4 * i)
            at = BASE + seg * 16 + off
            struct.pack_into('<H', self.mem, at, (self.word(at) + BASE // 16) & 0xFFFF)
            if self.mem[at - 3] in (0x9A, 0xEA):
                self.code_segments.add(self.word(at))
        # DGROUP: the paragraph of the data segment that layout.py recorded
        with open(os.path.join(ROOT, 'reversing', 'analysis', 'overlays.tsv')) as f:
            data = [l.split('\t') for l in f if l.startswith('data')][0]
        self.dgroup = (BASE + int(data[1], 16) - header * 16) // 16

    def segment_of(self, ea):
        """the code segment a function at ea runs in: the nearest one below that a far call or jump names"""
        return max(s for s in self.code_segments if s * 16 <= ea)

    def byte(self, ea):
        return self.mem[ea]

    def word(self, ea):
        return self.mem[ea] | self.mem[ea + 1] << 8

    def far(self, ea):
        """linear address of the far pointer stored at ea"""
        return self.word(ea + 2) * 16 + self.word(ea)

    def seg(self, var):
        """linear base of the segment held in a variable, e.g. seg_A5CC6 -> self.seg(0xA5CC6)"""
        return self.word(var) * 16

    def thunk_target(self, ea):
        """what a call stub (call far rtlink_thunk; jmp far target) jumps to, else ea itself"""
        if self.mem[ea] == 0x9A and self.mem[ea + 5] == 0xEA:
            return self.far(ea + 6)
        return ea

    # ---- the object table ----
    @property
    def object_count(self):
        return self.word(self.dgroup * 16 + (0x9E666 - self.dgroup * 16))

    def object_entry(self, obj):
        """(type 1..8, linear address of the record)"""
        table = self.seg(0xA5CC6)
        return self.byte(table + 0xEE + obj * 6), self.far(table + 0xF0 + obj * 6)
