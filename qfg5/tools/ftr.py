#!/usr/bin/env python3
"""FTR (CDN type 1) polygon lists.   python tools/ftr.py [CDN.SPK [id]]

Loader sub_456A10 (class off_50A320, items sub_456620 / sub_4567A0 which also keeps the bounding box):
  s16 count
  count * { s16 id; s16 zero; u16 flag; s16 numPoints; numPoints * { s16 x; s16 y } }
"""
import struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qgm

def parse_ftr(d):
    n = struct.unpack_from("<h", d, 0)[0]; p = 2; out = []
    for _ in range(n):
        ident, zero, flag, c = struct.unpack_from("<hhHh", d, p); p += 8
        pts = [struct.unpack_from("<hh", d, p + 4 * k) for k in range(c)]; p += 4 * c
        out.append(dict(id=ident, zero=zero, flag=flag, points=pts))
    if p != len(d): raise ValueError("trailing data")
    return out

if __name__ == "__main__":
    res = qgm.spk_resources(sys.argv[1] if len(sys.argv) > 1 else r"d:/GOG Games/Quest for Glory 5/DATA/CDN.SPK")
    ok = items = 0
    for (t, rid), d in sorted(res.items()):
        if t != 1 or (len(sys.argv) > 2 and str(rid) != sys.argv[2]): continue
        f = parse_ftr(d); ok += 1; items += len(f)
        if len(sys.argv) > 2:
            for it in f: print(it["id"], it["flag"], it["points"])
    print("records", ok, "polygons", items)
