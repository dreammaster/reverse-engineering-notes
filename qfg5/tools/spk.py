"""Minimal Python reader for QfG5 .SPK archives (see src/spk.cpp)."""
import struct, os
GAME = os.environ.get("QFG5_DIR", r"D:\GOG Games\Quest for Glory 5")

class Spk:
    def __init__(self, path):
        if not os.path.isabs(path) and not os.path.exists(path):
            path = os.path.join(GAME, "DATA", path)
        self.f = open(path, "rb"); d = self.f.read(); self.d = d
        magic, ds, nt, ver, numbered = struct.unpack_from("<IIIHH", d, 0)
        assert magic == 0xFFAACCEE
        self.numbered = numbered; self.entries = {}   # (type,id|name) -> (off,size)
        for i in range(nt):
            t, co = struct.unpack_from("<II", d, 16 + i * 8)
            m, sz, n, _ = struct.unpack_from("<IIII", d, co)
            p = co + 16
            for _ in range(n):
                if numbered:
                    rid, off, size = struct.unpack_from("<III", d, p); p += 12
                else:
                    e = d.index(b"\0", p); rid = d[p:e].decode("latin1").upper(); off, size = struct.unpack_from("<II", d, e + 1); p = e + 9
                self.entries[(t, rid)] = (off, size)
    def get(self, t, rid):
        off, size = self.entries[(t, rid)]; return self.d[off:off + size]
    def ids(self, t): return sorted(k[1] for k in self.entries if k[0] == t)
