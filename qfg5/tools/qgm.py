#!/usr/bin/env python3
"""QGM message tree reader / dumper.   python tools/qgm.py <file.QGM | archive.SPK[:id]> [--text]

QGM = ' MGQ' message tree (QGMessageTree loader sub_4D5AD0):
  u32 magic ' MGQ' (0x51474D20), u32 version (>=3), u32 count, u16 unknown, u16 treeId (= resource id)   (16 bytes)
  count * record:
     32 byte header: u16 noun, verb, cond, seq (the tree key), u16 mode (+0xC: 0/1 sequential, 2 random),
        u16 subCount (+0xE), u16 nameCount (+0x10), u16 flags (+0x12; bit 4 = text is encoded), u32 id (+0x14),
        u32 textLen (+0x18), u32 hasName (+0x1C)
     [13 byte name]            if hasName
     nameCount * 13 byte names (voice/sound file names)
     textLen bytes text        (flags & 4: per dword x ^= 0x0F1ACC1D, then rotate right 15; trailing 1-3 bytes are bit-inverted)
     u32 trailer               (constant 0x0067F490, a stale pointer)
"""
import struct, sys, os

def decode(b):
    out = bytearray()
    n = len(b) // 4
    for i in range(n):
        x = struct.unpack_from("<I", b, 4 * i)[0] ^ 0x0F1ACC1D
        out += struct.pack("<I", ((x >> 15) | (x << 17)) & 0xFFFFFFFF)
    for c in b[4 * n:]:
        out.append(~c & 0xFF)
    return bytes(out)

def parse(d):
    magic, ver, count = struct.unpack_from("<III", d, 0)
    if magic != 0x51474D20 or ver < 3: raise ValueError("not a QGM")
    unk, tree_id = struct.unpack_from("<HH", d, 12)
    p = 16; recs = []
    for i in range(count):
        h = struct.unpack_from("<8H4I"[:0] or "<16H", d, p)   # 16 shorts
        noun, verb, cond, seq, mode, sub, nnames, flags = h[0], h[1], h[2], h[3], h[6], h[7], h[8], h[9]
        rid, tlen, hasname = struct.unpack_from("<III", d, p + 0x14)
        if ver == 3: flags &= 1
        p += 32
        name = None
        if hasname: name = d[p:p + 13].split(b"\0")[0].decode("cp1252", "replace"); p += 13
        names = []
        for k in range(nnames):
            names.append(d[p:p + 13].split(b"\0")[0].decode("cp1252", "replace")); p += 13
        text = d[p:p + tlen]; p += tlen
        if flags & 4: text = decode(text)
        p += 4
        recs.append(dict(noun=noun, verb=verb, cond=cond, seq=seq, mode=mode, sub=sub, id=rid, flags=flags, name=name, names=names,
                         text=text.split(b"\0")[0].decode("cp1252", "replace")))
    return dict(version=ver, count=count, tree_id=tree_id, unk=unk, end=p, size=len(d), records=recs)

B36 = "0123456789abcdefghijklmnopqrstuvwxyz"

def b36(n, width):
    """Fixed width base 36 (sub_4D6380/sub_4D63C0); the engine writes the low digits."""
    out = ""
    for _ in range(width):
        out = B36[n % 36] + out; n //= 36
    return out

def voice_name(tree_id, noun, verb, cond, seq, prefix="a"):
    """Voice file name builder sub_4D6130. prefix 's' = lip-sync track (CDA type 9), 'a' = speech WAV (CDA type 10)."""
    return prefix + b36(tree_id, 3) + b36(noun, 2) + b36(verb, 2) + "." + b36(cond, 2) + b36(seq, 1)

def spk_resources(path):
    d = open(path, "rb").read()
    magic, dstart, ntypes, ver, numbered = struct.unpack_from("<IIIHH", d, 0)
    assert magic == 0xFFAACCEE
    out = {}
    for t in range(ntypes):
        typ, off = struct.unpack_from("<II", d, 16 + 8 * t)
        m, size, nrec, _ = struct.unpack_from("<IIII", d, off)
        p = off + 16
        for i in range(nrec):
            if numbered:
                rid, o, s = struct.unpack_from("<III", d, p); p += 12
            else:
                e = d.index(b"\0", p); rid = d[p:e].decode("cp1252", "replace"); o, s = struct.unpack_from("<II", d, e + 1); p = e + 9
            out[(typ, rid)] = d[o:o + s]
    return out

if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    a = sys.argv[1]
    if a.upper().endswith(".QGM"):
        r = parse(open(a, "rb").read())
        print("version", r["version"], "records", r["count"], "consumed", r["end"], "of", r["size"])
        if "--text" in sys.argv:
            for x in r["records"]: print("%d/%d/%d/%d\t%s\t%s" % (x["noun"], x["verb"], x["cond"], x["seq"], ",".join(x["names"]), x["text"]))
    else:
        res = spk_resources(a)
        ok = bad = 0
        for (t, rid), data in sorted(res.items(), key=lambda kv: str(kv[0])):
            if t == 5 and data[:4] == b" MGQ":
                try:
                    r = parse(data); ok += 1
                    if r["end"] != r["size"]: print("residual", rid, r["end"], r["size"])
                except Exception as e:
                    bad += 1; print("bad", rid, e)
        print("trees ok", ok, "bad", bad)
