"""Tiny PE helper: read bytes at a virtual address of QfG5.exe."""
import struct, os
EXE = os.environ.get("QFG5_EXE", r"D:\GOG Games\Quest for Glory 5\QfG5.exe")
_d = open(EXE, "rb").read()
_pe = struct.unpack_from("<I", _d, 0x3C)[0]
_ns = struct.unpack_from("<H", _d, _pe + 6)[0]
_oh = struct.unpack_from("<H", _d, _pe + 20)[0]
BASE = struct.unpack_from("<I", _d, _pe + 24 + 28)[0]
SECS = []
for i in range(_ns):
    o = _pe + 24 + _oh + i * 40
    vs, va, rs, ro = struct.unpack_from("<IIII", _d, o + 8)
    SECS.append((va + BASE, vs, ro, rs))
def rd(va, n):
    for v, vs, ro, rs in SECS:
        if v <= va < v + max(vs, rs):
            return _d[ro + va - v: ro + va - v + n]
    raise KeyError(hex(va))
def cstr(va):
    b = rd(va, 256); return b.split(b"\0")[0].decode("latin1")
