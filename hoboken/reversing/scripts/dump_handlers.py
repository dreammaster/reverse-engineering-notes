"""
Dumps the object handler table, the verbs and the default verb handlers.

    python reversing/scripts/dump_handlers.py    (after dump_objects.py)

Writes reversing/analysis/handlers.tsv, verbs.tsv and verb_handlers.tsv.
Addresses are linear, as in slh.idb. apply_handlers.py names the functions.
"""
import os
import struct

from image import Image, ROOT

OUT = os.path.join(ROOT, 'reversing', 'analysis')
HANDLERS = 0xA5D1E  # segment variable: 495 far pointers to call stubs
HANDLER_COUNT = 0x1EF
VERBS = (0x3DE40, 0x3E0A8)  # {word offset, second word offset, object count, verb} each
VERB_HANDLERS = 0x51344  # exec_word_handler: {verb, far pointer} from seg:0x268 to seg:0x45a


def write(name, header, rows):
    with open(os.path.join(OUT, name), 'w', newline='\n', encoding='utf-8') as f:
        f.write('\t'.join(header) + '\n')
        for row in rows:
            f.write('\t'.join(str(x) for x in row) + '\n')


def main():
    im = Image()
    with open(os.path.join(OUT, 'objects.tsv'), encoding='utf-8') as f:
        objects = [l.split('\t') for l in f.read().splitlines()[1:]]
    users = {}
    for o in objects:
        if o[8]:
            users.setdefault(int(o[8]), []).append(o)

    table = im.seg(HANDLERS)
    rows = []
    for i in range(1, HANDLER_COUNT + 1):
        stub = im.far(table + 4 * (i - 1))
        who = users.get(i, [])
        rows.append((i, '0x%x' % stub, '0x%x' % im.thunk_target(stub),
                     ','.join(o[0] for o in who), ', '.join(o[3] for o in who)))
    write('handlers.tsv', ('index', 'stub', 'address', 'objects', 'names'), rows)

    def text(offset):
        if not offset:
            return ''
        at = im.dgroup * 16 + offset
        return im.mem[at:im.mem.find(b'\0', at)].decode('latin-1')

    verbs = {}
    entries = []
    for at in range(VERBS[0], VERBS[1], 8):
        first, second, count, verb = struct.unpack_from('<4H', im.mem, at)
        entries.append((verb, text(first), text(second), count))
        verbs.setdefault(verb, text(first))
    write('verbs.tsv', ('verb', 'word', 'second_word', 'objects'), entries)

    # the segment is the `mov ax, seg` at the start of the function
    code = bytes(im.mem[VERB_HANDLERS:VERB_HANDLERS + 32])
    segment = struct.unpack_from('<H', code, code.index(b'\xb8') + 1)[0] * 16
    rows = []
    for at in range(segment + 0x268, segment + 0x45A, 6):
        verb = im.word(at)
        target = im.far(at + 2)
        if im.mem[target] == 0x9A and im.mem[target + 5] == 0xEA:
            target = im.thunk_target(target)
        rows.append((verb, verbs.get(verb, ''), '0x%x' % target))
    write('verb_handlers.tsv', ('verb', 'word', 'address'), rows)

    unused = [i for i in range(1, HANDLER_COUNT + 1) if i not in users]
    print('%d handlers, %d without an object, %d distinct targets' %
          (HANDLER_COUNT, len(unused), len(set(im.far(table + 4 * i) for i in range(HANDLER_COUNT)))))
    print('%d verb entries, %d verbs' % (len(entries), len(verbs)))
    print('%d default handlers' % len(rows))
    print(rows[:8], rows[-8:])


main()
