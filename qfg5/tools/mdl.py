"""Parser for QfG5 MDL ('TRIM', SPK type 13 of HDNW.SPK) 3-D models.   usage: mdl.py [id]
File: u32 'TRIM'; u32 hdrSize; u32 id; char name[16]; u32 numParts@0x1C; u32 @0x20; u32 @0x24; u32 @0x28
      palette 256 x 4 bytes at 0x2C (when hdrSize permits), part offset table (numParts u32) ends at hdrSize.
Part (offsets relative to the part start):
      0x00 char name[24]; 0x18.. 0x60 transform/bbox floats (not decoded)
      0x60 table: u32 nVerts, nUVs, nFaces, offVerts, offUVs, offFaces, offNormals
      offVerts   nVerts * float[3]
      offUVs     nUVs * float[2]
      offFaces   nFaces * { u32 v[3]; u32 uv[3]; u32 material; float normal[3] }   (40 bytes)
      (parts with offVerts == 0x78 have a 6-entry table and no normals section)
      offNormals nVerts * int32[4]   per-vertex normal x64 (fixed point) + pad
      then 0..n textures: u32 K = 4*numTextures; numTextures-1 u32 offsets (from this block) of textures 2..n; per texture:
      f32 width, f32 height, u32 log2w, log2h, wmask, hmask (24 bytes) and width*height palette indexes
      (palette = the model palette at 0x2C, 4 bytes per entry)
"""
import struct, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0] if '/' in __file__ else '.')
from spk import Spk

def parse(b):
    if b[:4] != b'MIRT': raise ValueError('not TRIM: %r' % b[:4])
    hs, mid = struct.unpack_from('<II', b, 4)
    name = b[12:28].split(b'\0')[0].decode('latin1')
    n = struct.unpack_from('<I', b, 0x1c)[0]
    offs = list(struct.unpack_from('<%dI' % n, b, hs - 4 * n)) + [len(b)]
    parts = []
    for k in range(n):
        o, end = offs[k], offs[k + 1]
        pname = b[o:o + 24].split(b'\0')[0].decode('latin1')
        nv, nuv, nf, ov, ouv, of, on = struct.unpack_from('<7I', b, o + 0x60)
        if ov == 0x78:   # older 6-entry table: no normals section
            on = of + 40 * nf
        te = o + on + (16 * nv if ov != 0x78 else 0); texs = []
        if te + 4 <= end:   # texture block: u32 K = 4*numTextures, then numTextures-1 offsets (from te) of textures 2..n, then textures
            K = struct.unpack_from('<I', b, te)[0]
            if K in (4, 8, 12, 16, 20, 24) and te + K <= end:
                tpos = [te + K] + list(struct.unpack_from('<%dI' % (K // 4 - 1), b, te + 4) if K > 4 else [])
                tpos = [tpos[0]] + [te + x for x in tpos[1:]]
                q = te
                for tp in tpos:
                    if tp + 24 > end: texs = []; break
                    fw, fh, lw, lh, mw, mh = struct.unpack_from('<2f4I', b, tp)
                    w, hh = int(fw), int(fh)
                    if w < 1 or hh < 1 or w > 1024 or hh > 1024 or tp + 24 + w * hh > end: texs = []; break
                    texs.append((w, hh, tp + 24)); q = tp + 24 + w * hh
                if texs: te = q
        parts.append(dict(texs=texs, texend=te, name=pname, start=o, size=end - o, nv=nv, nuv=nuv, nf=nf, ov=ov, ouv=ouv, of=of, on=on,
                          verts=[struct.unpack_from('<3f', b, o + ov + 12 * i) for i in range(nv)],
                          uvs=[struct.unpack_from('<2f', b, o + ouv + 8 * i) for i in range(nuv)],
                          faces=[struct.unpack_from('<7I3f', b, o + of + 40 * i) for i in range(nf)]))
    return dict(id=mid, name=name, hdr=hs, parts=parts, n=n)

def check_part(p):
    """tiling check: sections must be contiguous and exactly fill the part"""
    ok = p['ov'] in (0x7c, 0x78) and p['ouv'] == p['ov'] + 12 * p['nv'] and p['of'] == p['ouv'] + 8 * p['nuv'] \
        and p['on'] == p['of'] + 40 * p['nf'] and p['start'] + p['size'] == p['texend'] + (0 if p['ov'] == 0x7c else 0)
    return ok

if __name__ == '__main__':
    h = Spk('HDNW.SPK'); good = bad = vox = 0; badparts = 0; tot = 0
    for i in h.ids(13):
        b = h.get(13, i)
        if b[:4] != b'MIRT': vox += 1; continue
        try: m = parse(b)
        except Exception as e: bad += 1; print('FAIL', i, e); continue
        good += 1
        for p in m['parts']:
            tot += 1
            if not check_part(p):
                badparts += 1
                if badparts < 8: print('part mismatch', i, p['name'], {k: p[k] for k in ('nv', 'nuv', 'nf', 'ov', 'ouv', 'of', 'on', 'size')})
    print('models ok', good, 'failed', bad, 'parts', tot, 'untiled', badparts, 'VOX8-in-type-13', vox)
