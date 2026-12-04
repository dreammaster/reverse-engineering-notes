#!/usr/bin/env python3
"""CDA.SPK type 9 lip-sync track reader.   python tools/cda_sync.py [CDA.SPK] [name]   (see docs/formats.md)

Layout (all u16 little endian):
  0x008E                      marker
  { time, viseme } ...        viseme keyframes, time ascending
  0xFFFF                      terminator
  '{{' (7B 7B)                phoneme list start
  { char[2] phoneme, time } ...   two ASCII characters (ARPAbet style: 'EY', 'K ', 'A0', '/H') and a time
  '}}' (7D 7D)                end
"""
import struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qgm

DEFAULT = r"d:/GOG Games/Quest for Glory 5/DATA/CDA.SPK"

def parse_sync(d):
    if len(d) < 8 or struct.unpack_from("<H", d, 0)[0] != 0x8E: raise ValueError("not a sync track")
    p = 2; vis = []
    while True:
        t, v = struct.unpack_from("<HH", d, p); p += 4
        if t == 0xFFFF: break
        vis.append((t, v))
    # the terminator is a single u16 0xFFFF; the second u16 read above belongs to '{{'
    p -= 2
    if d[p:p + 2] != b"{{": raise ValueError("no phoneme list")
    p += 2; ph = []
    while d[p:p + 2] != b"}}":
        ph.append((d[p:p + 2].decode("latin1"), struct.unpack_from("<H", d, p + 2)[0])); p += 4
    if p + 2 != len(d): raise ValueError("trailing data")
    return vis, ph

def wav_seconds(w):
    if w[:4] != b"RIFF": return None
    br = struct.unpack_from("<I", w, 28)[0]; i = 12
    while i < len(w) - 8:
        cid = w[i:i + 4]; sz = struct.unpack_from("<I", w, i + 4)[0]
        if cid == b"data": return sz / br
        i += 8 + sz
    return None

if __name__ == "__main__":
    path = sys.argv[1] if len(sys.argv) > 1 else DEFAULT
    cda = qgm.spk_resources(path)
    if len(sys.argv) > 2:
        vis, ph = parse_sync(cda[(9, sys.argv[2])])
        print("visemes", vis); print("phonemes", ph)
    else:
        ok = bad = 0
        for (t, n), d in cda.items():
            if t != 9: continue
            try: parse_sync(d); ok += 1
            except Exception as e: bad += 1; print("bad", n, e)
        print("ok", ok, "bad", bad)
