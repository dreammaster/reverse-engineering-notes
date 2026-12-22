#!/usr/bin/env python3
"""QfG5 QGF fonts (SPK type 14, HDNW.SPK ids 0..4).   python tools/qgf.py [-o out.png "text"]

Layout: s32 height, baseline, spacing, leading, shaded, hasShadow; s8 widths[512]; u32 offsets[256] (file offsets, 0 = no glyph);
u32 table2[256]; glyph data. A glyph is `height` rows of byte pairs (s8 a, s8 b) covering `width` pixels: a < 0 skips -a pixels, otherwise one
pixel of opacity a (0..31) whose background is first shaded by b (> 0 lighter, < 0 darker). See docs/formats.md.
"""
import os, sys, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qgm

GAME = os.environ.get("QFG5_DIR", r"d:/GOG Games/Quest for Glory 5")

def parse(d):
    hdr = struct.unpack_from("<6i", d, 0)
    widths = struct.unpack_from("<512b", d, 24)
    offsets = struct.unpack_from("<256I", d, 24 + 512)
    table2 = struct.unpack_from("<256I", d, 24 + 512 + 1024)
    height = hdr[0]
    glyphs, ends = {}, {}
    for c, off in enumerate(offsets):
        if not off:
            continue
        w, p, rows = widths[c], off, []
        for _ in range(height):
            x, row = 0, []
            while x < w:
                a, b = struct.unpack_from("<bb", d, p)
                p += 2
                if a < 0:
                    row += [None] * -a
                    x -= a
                else:
                    row.append((a, b))
                    x += 1
            if x != w:
                raise ValueError("glyph %d: row overruns width" % c)
            rows.append(row)
        glyphs[c] = (w, rows)
        ends[c] = (off, p)
    return dict(height=height, baseline=hdr[1], spacing=hdr[2], leading=hdr[3], shaded=hdr[4], shadow=hdr[5],
                widths=widths, table2=table2, glyphs=glyphs, ends=ends)

def fonts():
    r = qgm.spk_resources(os.path.join(GAME, "DATA", "HDNW.SPK"))
    return {i: d for (t, i), d in r.items() if t == 14}

def main():
    for i, d in sorted(fonts().items()):
        f = parse(d)
        spans = sorted(f["ends"].values())
        gaps = sum(b[0] - a[1] for a, b in zip(spans, spans[1:]))
        print("font %d: height %d baseline %d spacing %d leading %d shaded %d shadow %d, %d glyphs, gaps %d, first %d, tail %d, "
              "widths2 nonzero %d, table2 nonzero %d" % (i, f["height"], f["baseline"], f["spacing"], f["leading"], f["shaded"],
              f["shadow"], len(f["glyphs"]), gaps, spans[0][0], len(d) - spans[-1][1], sum(1 for x in f["widths"][256:] if x),
              sum(1 for x in f["table2"] if x)))

if __name__ == "__main__":
    main()
