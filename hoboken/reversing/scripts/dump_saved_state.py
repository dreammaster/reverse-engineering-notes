"""
Lists what a saved game holds, and the variables the game logic uses.

    python reversing/scripts/dump_saved_state.py    (after extract_digest.py)

serialize_state (0x54972) writes a 32 byte header, every object record, the
regions of a table, four words and the scheduled event list.
Writes reversing/analysis/save_regions.tsv, and variables.tsv: every global the
digest mentions, whether it is saved, and which functions write and read it.
"""
import os
import re
import struct

from image import Image, ROOT

OUT = os.path.join(ROOT, 'reversing', 'analysis')
REGION_SEG, REGIONS = 0xA5E2A, 0x30C  # {u16 offset, u16 segment, u16 size}
REGION_COUNT = 0xA0666
CONVERSATION_SEG = 0x578C8


def main():
    im = Image()
    table = im.seg(REGION_SEG) + REGIONS
    regions = []
    for i in range(im.word(REGION_COUNT)):
        regions.append((im.far(table + 6 * i), im.word(table + 6 * i + 4)))

    # known contents
    code = bytes(im.mem[CONVERSATION_SEG:CONVERSATION_SEG + 0x80])
    at = next(i for i in range(len(code) - 4) if code[i] == 0xBA and code[i + 3:i + 5] == b'\x8b\xf8')
    conv = struct.unpack_from('<H', code, at + 1)[0] * 16
    known = {conv + 0x84: 'conversation line flags', conv + 0x418: 'conversation option flags',
             conv + 0x92A: 'conversation menu flags', 0xA0610: 'current room'}
    with open(os.path.join(OUT, 'save_regions.tsv'), 'w', newline='\n') as f:
        f.write('index\taddress\tsize\tcontents\n')
        for i, (address, size) in enumerate(regions):
            f.write('%d\t0x%x\t%d\t%s\n' % (i, address, size, known.get(address, '')))

    def saved(address):
        return any(a <= address < a + s for a, s in regions)

    variables = {}
    function = None
    with open(os.path.join(OUT, 'handler_digest.txt'), encoding='utf-8') as f:
        for line in f:
            if line.strip() and not line.startswith(' '):
                function = line.split()[0]
                continue
            write = re.match(r'\s*(?:es:|ds:)?(byte|word|dword)_([0-9A-F]{5})(?:\+\d+)? (=|or |and |inc |dec |add |sub |xor )', line)
            write = write or re.match(r'\s*(inc|dec) (?:es:)?(byte|word)_([0-9A-F]{5})', line)
            written = None
            if write:
                g = write.groups()
                written = int(g[2], 16) if g[0] in ('inc', 'dec') else int(g[1], 16)
            for kind, hexa in re.findall(r'\b(byte|word|dword)_([0-9A-F]{5})\b', line):
                address = int(hexa, 16)
                v = variables.setdefault(address, {'kind': kind, 'written': set(), 'read': set()})
                v['written' if address == written else 'read'].add(function)

    with open(os.path.join(OUT, 'variables.tsv'), 'w', newline='\n') as f:
        f.write('address\tkind\tsaved\twritten_by\tread_by\n')
        for address in sorted(variables):
            v = variables[address]
            f.write('0x%x\t%s\t%d\t%s\t%s\n' % (address, v['kind'], saved(address),
                    ','.join(sorted(v['written'])), ','.join(sorted(v['read']))))

    total = sum(s for _, s in regions)
    written = [a for a in variables if variables[a]['written']]
    print('%d regions, %d bytes' % (len(regions), total))
    for a in known:
        print('  %s saved: %s' % (known[a], saved(a)))
    print('%d variables in the digest, %d written by it, of those %d saved and %d not' %
          (len(variables), len(written), sum(map(saved, written)), len(written) - sum(map(saved, written))))
    print('not saved:', ' '.join('%x' % a for a in sorted(written) if not saved(a)))
    object_bytes = 0
    sizes = im.seg(0xA5CCA)
    for i in range(1, im.object_count + 1):
        object_bytes += im.byte(sizes + (im.object_entry(i)[0] - 1) * 3 + 2)
    print('object records: %d bytes' % object_bytes)


main()
