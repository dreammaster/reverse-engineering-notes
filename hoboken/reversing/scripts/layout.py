"""
Records where the overlays and call stubs of SLH.EXE ended up in the flattened
image, and checks that every overlay stub still points at the same code.

    python -I reversing/scripts/layout.py game/SLH.EXE slh_decoded.exe

Writes reversing/analysis/overlays.tsv and stubs.tsv. All offsets are file offsets
in the flattened exe unless the column says otherwise.
"""
import os
import struct
import sys

# Values for the shipped SLH.EXE (version 1.1); rtlink_decode in info mode prints them
SEGMENT_LIST = 0x26480
FIRST_STUB = 0x27AC0


def main(orig_name, dec_name):
    orig = open(orig_name, 'rb').read()
    dec = open(dec_name, 'rb').read()
    ocode = struct.unpack_from('<H', orig, 8)[0] * 16
    dcode = struct.unpack_from('<H', dec, 8)[0] * 16

    # 32 byte records; the numbers increase but have gaps
    overlays = []
    entry, last = SEGMENT_LIST, 1
    while True:
        _, _, offset, _, num = struct.unpack_from('<IIIHH', orig, entry)
        if not last < num < 0x200:
            break
        paras, header = struct.unpack_from('<2H', orig, offset)
        overlays.append((num, offset + header * 16, (paras - header) * 16))
        last = num
        entry += 32

    # The overlays replace the data segment, which follows them
    first = min(o[1] for o in overlays)
    # the data segment starts 8 bytes before the Microsoft runtime's copyright string
    data_start = orig.find(b'MS Run-Time') - 8
    data_size = first - data_start
    pos = dcode + (data_start - ocode)
    placed = []
    for num, code, size in overlays:
        placed.append((num, pos, size, code))
        pos += size
    data_pos = pos

    stubs = []
    bad = 0
    o = FIRST_STUB
    while orig[o] == 0x9A and orig[o + 5] == 0xEA:
        off, seg = struct.unpack_from('<2H', orig, o + 6)
        dpos = o - ocode + dcode
        noff, nseg = struct.unpack_from('<2H', dec, dpos + 6)
        target = dcode + nseg * 16 + noff
        if seg == 0:
            # position in the segment list, counting from 1
            index = struct.unpack_from('<H', orig, o + 10)[0] - 1
            num, code, _ = overlays[index]
            # only the data segment fixups may differ
            if sum(a != b for a, b in zip(orig[code + off:code + off + 8], dec[target:target + 8])) > 2:
                bad += 1
            stubs.append((dpos, target, num, off))
            o += 12
        else:
            stubs.append((dpos, target, 0, off))
            o += 10
        while orig[o] == 0:
            o += 1

    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'analysis')
    with open(os.path.join(out, 'overlays.tsv'), 'w', newline='\n') as f:
        f.write('segment\toffset\tsize\toriginal_offset\n')
        for num, pos, size, code in placed:
            f.write('%d\t0x%x\t0x%x\t0x%x\n' % (num, pos, size, code))
        f.write('data\t0x%x\t0x%x\t0x%x\n' % (data_pos, data_size, data_start))
    with open(os.path.join(out, 'stubs.tsv'), 'w', newline='\n') as f:
        f.write('stub\ttarget\toverlay\toffset_in_segment\n')
        for row in stubs:
            f.write('0x%x\t0x%x\t%d\t0x%x\n' % row)
    print('%d overlays, %d stubs (%d into overlays), %d pointing at the wrong code' %
          (len(overlays), len(stubs), sum(1 for s in stubs if s[2]), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1], sys.argv[2]))
