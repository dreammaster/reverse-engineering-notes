"""
Runs the readers written for Xanth and Shannara over Hoboken's data files, to see
which formats are the same. Prints no game text.

    python -I reversing/scripts/check_data.py game
"""
import collections
import glob
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(HERE, '..', '..', '..', 'shannara', 'reversing', 'scripts'))
sys.path.append(os.path.join(HERE, '..', '..', '..', 'xanth', 'reversing', 'scripts'))

import fnt_read  # noqa: E402
import pic_scan  # noqa: E402
import rgn_read  # noqa: E402
import shanstr  # noqa: E402
import xanth_mus  # noqa: E402
from dcl_explode import explode  # noqa: E402

game = sys.argv[1]


def files(pattern):
    return sorted(glob.glob(os.path.join(game, pattern)))


def read(path):
    with open(path, 'rb') as f:
        return f.read()


def check_strings():
    d = read(os.path.join(game, 'HOBOSTR.DAT'))
    s = shanstr.ShanStr(d)
    print('HOBOSTR.DAT: %d blocks, %d strings' % (s.nblocks, sum(c for c, _ in s.blocks)))
    bad = 0
    for b, (count, _) in enumerate(s.blocks):
        for i in range(count):
            try:
                s.string(b, i)
            except Exception:
                bad += 1
    print('  %d strings fail to decode' % bad)


def check_objects():
    d = read(os.path.join(game, 'OBJECT.DAT'))
    size = struct.unpack_from('<H', d)[0]
    print('OBJECT.DAT: pool of %d bytes in a file of %d, %d names' % (size, len(d), d[2:].count(b'\0')))


def check_fonts():
    for path in files('*.FNT'):
        d = read(path)
        f = fnt_read.Font(d)
        header = 10 + (f.last + 1) * ((f.cw >= 0x80) + (f.cs >= 0x80))
        need = header + (f.last - f.first + 1) * f.bpr * f.height
        print('%s: %d bpp, height %d, chars %d-%d, %d bytes expected, %d present' %
              (os.path.basename(path), f.b1, f.height, f.first, f.last, need, len(d)))


def check_regions():
    for path in files('*.RGN'):
        entries = rgn_read.read(path)
        print('%s: %d entries, %d regions' %
              (os.path.basename(path), len(entries), sum(len(e[3]) for e in entries)))


def check_pictures():
    total = collections.Counter()
    for path in files('*.PIC'):
        d = read(path)
        kinds = collections.Counter()
        for e in pic_scan.entries(d):
            p = e['off'] + 4 * e['count']
            if e['flags'] & 0x10:
                p += 768
            body = d[p:e['end']]
            size = e['w'] * e['h']
            if len(body) == size:
                kind = 'raw'
            else:
                try:
                    kind = 'DCL' if len(explode(body)[0]) == size else 'DCL, wrong size'
                except Exception:
                    kind = 'unknown'
            kinds['flags %02x %s' % (e['flags'], kind)] += 1
        total.update(kinds)
        print('%s: %d entries' % (os.path.basename(path), sum(kinds.values())))
    for key, n in sorted(total.items()):
        print('  %s: %d' % (key, n))


def check_music():
    for path in files('*.MUS'):
        d = read(path)
        used = good = 0
        for i, (off, size, _, _, _) in enumerate(xanth_mus.records(d)):
            if not 0 < off < len(d):
                continue
            used += 1
            n = xanth_mus.smf_length(d, off)
            good += bool(n) and size in (n, n + 4)
        print('%s: %d records, %d are standard MIDI files of the stated size' %
              (os.path.basename(path), used, good))


def check_voice():
    for path in files('*.VOC'):
        size = os.path.getsize(path)
        with open(path, 'rb') as f:
            count = struct.unpack('<H', f.read(2))[0]
            offs = struct.unpack('<%dI' % count, f.read(4 * count))
        aligned = sum(1 for o in offs if o % 4096 == 0)
        print('%s: %d offsets, %d of them 4 KB aligned, ascending %s, last %d of %d bytes' %
              (os.path.basename(path), count, aligned, list(offs) == sorted(offs), offs[-1], size))


for check in (check_strings, check_objects, check_fonts, check_regions, check_pictures,
              check_music, check_voice):
    try:
        check()
    except Exception as e:
        print('%s FAILED: %r' % (check.__name__, e))
