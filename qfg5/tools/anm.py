"""Parser for QfG5 ANM animations (SPK type 12 of HDNW.SPK).
File: u32 magic ('TRIM' or '8XOV'=VOX8, same layout), u32 hdrSize=0x24, char name[16], u32 numParts@0x18, u32 numFrames@0x1C, u32 @0x20 (66 in most),
      then numFrames * numParts records of 56 bytes (frame major; record k of a frame drives part k of the model):
        u32 flags (1), u32 ?, f32 translation[3], f32 matrix[9] (row major, includes the 1.3 model scale)
      world = matrix * v + translation   (verified on the hero: foot ends up at z ~ 3)"""
import struct, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0] if '/' in __file__ else '.')
from spk import Spk

def parse(b):
    magic = b[:4]
    hs = struct.unpack_from('<I', b, 4)[0]
    name = b[8:24].split(b'\0')[0].decode('latin1')
    nP, nF, x = struct.unpack_from('<3I', b, 0x18)
    if hs != 0x24 or len(b) != hs + nP * nF * 56: raise ValueError('bad ANM')
    frames = []
    for f in range(nF):
        fr = []
        for p in range(nP):
            d = struct.unpack_from('<2I12f', b, hs + (f * nP + p) * 56)
            fr.append(dict(flags=d[0], aux=d[1], t=d[2:5], m=d[5:14]))
        frames.append(fr)
    return dict(magic=magic, name=name, nParts=nP, nFrames=nF, x=x, frames=frames)

if __name__ == '__main__':
    h = Spk('HDNW.SPK'); ok = bad = 0; byparts = {}
    for i in h.ids(12):
        try: a = parse(h.get(12, i)); ok += 1; byparts.setdefault(a['nParts'], 0); byparts[a['nParts']] += 1
        except Exception as e: bad += 1
    print('ANM ok', ok, 'bad', bad, 'by part count', sorted(byparts.items()))
