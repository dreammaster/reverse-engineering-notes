#!/usr/bin/env python3
"""QGGraphic image reader (CDN/HDN type 2).   python tools/qg_graphic.py [archive.SPK [id]]

Reverse engineered from QGGraphic ctor sub_4623F0 / sub_4625F0 and the draw routine sub_4628E0 (see docs/formats.md).

  u32 mode               switch in sub_4628E0: 0 raw, 1 raw index pairs, 2 RLE, 3 RLE + transparent 0xFF, 4 RLE + 0xFF = background
  u32 numFrames
  u16 palette[256]       RGB555 (the ctor converts to RGB565 when the display is 565)
  u32 frameOffset[numFrames]       (file offsets, the table starts at 0x208)
  frame (at its offset):
     u32 x, y, width, height, subCount, v14, v18        (28 bytes; x/y = draw position, v14/v18 = QGGraphic +0x38/+0x3C)
     u32 subOffset[subCount]                            (relative to the frame start)
     sub image = height rows
        mode 0: width index bytes per row
        mode 1: width (index, aux) byte pairs per row
        (some resources store the lines transposed: `width` lines of `height` entries; the parser tries row-major first. Every
         resource with id >= 200000 that uses RLE mode 3 is transposed; ids 100000..199999 are row-major)
        mode 2/3/4: RLE per row, ended by a 0 control byte: c > 0 repeat the next byte c times, c < 0 -c literal bytes
                    (mode 3: index 0xFF is transparent; mode 4: index 0xFF takes the pixel from the saved background)
"""
import struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qgm

def rgb555(v): return ((v >> 10) & 31, (v >> 5) & 31, v & 31)

def decode_sub(mode, d, p, end, w, h):
    """Returns (rows, consumed_end). rows = list of h lists; entries are palette indices, None = transparent/background."""
    rows = []
    if mode == 0:
        for _ in range(h): rows.append(list(d[p:p + w])); p += w
        return rows, p
    if mode == 1:
        for _ in range(h):
            seg = d[p:p + 2 * w]; rows.append(list(seg[0::2])); p += 2 * w
        return rows, p
    for _ in range(h):
        row = []
        while True:
            c = d[p]; p += 1
            if c == 0: break
            if c < 128:                     # repeat
                v = d[p]; p += 1
                row += [None if (mode >= 3 and v == 0xFF) else v] * c
            else:                           # literal run of 256-c bytes
                for _ in range(256 - c):
                    v = d[p]; p += 1
                    row.append(None if (mode >= 3 and v == 0xFF) else v)
        rows.append(row)
    return rows, p

def parse_graphic(d):
    mode, nf = struct.unpack_from("<II", d, 0)
    pal = struct.unpack_from("<256H", d, 8)
    offs = struct.unpack_from("<%dI" % nf, d, 0x208)
    frames = []
    for k, o in enumerate(offs):
        x, y, w, h, sc, v14, v18 = struct.unpack_from("<7I", d, o)
        subs = struct.unpack_from("<%dI" % sc, d, o + 0x1C)
        end = offs[k + 1] if k + 1 < nf else len(d)
        imgs = None
        for transposed in (False, True):
            lines, cols = (w, h) if transposed else (h, w)
            try:
                imgs = []
                for j, s in enumerate(subs):
                    later = [t for t in subs if t > s]     # sub images need not be stored in index order
                    e = o + min(later) if later else end
                    rows, q = decode_sub(mode, d, o + s, e, cols, lines)
                    if q != e or any(len(r) != cols for r in rows): raise ValueError("size mismatch")
                    imgs.append(rows)
                break
            except (ValueError, IndexError):
                imgs = None
        if imgs is None: raise ValueError("frame %d does not decode" % k)
        frames.append(dict(x=x, y=y, w=w, h=h, v14=v14, v18=v18, transposed=transposed, images=imgs))
    return dict(mode=mode, palette=pal, frames=frames)

if __name__ == "__main__":
    path = sys.argv[1] if len(sys.argv) > 1 else r"d:/GOG Games/Quest for Glory 5/DATA/CDN.SPK"
    res = qgm.spk_resources(path)
    ok = bad = 0
    for (t, rid), d in sorted(res.items(), key=lambda kv: str(kv[0])):
        if t != 2 or (len(sys.argv) > 2 and str(rid) != sys.argv[2]): continue
        try: g = parse_graphic(d); ok += 1
        except Exception as e:
            bad += 1
            if bad <= 10: print("bad", rid, e)
    print("graphics ok", ok, "bad", bad)
