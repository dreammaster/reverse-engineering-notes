"""
Dumps the room exits and the computed-exit functions.

    python reversing/scripts/dump_exits.py    (after dump_objects.py)

A room record has +0Ch = exit count and +0Eh = 1-based index of its first exit.
An exit is {u8 direction, u8 kind, u16 arg}; the movement routine (0x52FAE)
knows kind 1 (arg = target room) and kind 4 (exit function arg decides).
Writes reversing/analysis/exits.tsv and exit_functions.tsv.
"""
import collections
import os
import struct

from image import Image, ROOT

OUT = os.path.join(ROOT, 'reversing', 'analysis')
MOVE = 0x52FAE  # its `mov ax, seg` / `mov ds, ax` gives the segment of the exit table
EXITS = 0x1744
FUNCTIONS = 0x3700C  # far pointers to call stubs (the operand of the call in 0x14D88)
FUNCTION_COUNT = 0x54
DIRECTIONS = {1: 'north', 2: 'northeast', 3: 'east', 4: 'southeast', 5: 'south',
              6: 'southwest', 7: 'west', 8: 'northwest', 9: 'up', 10: 'down'}


def main():
    im = Image()
    with open(os.path.join(OUT, 'objects.tsv'), encoding='utf-8') as f:
        objects = [l.split('\t') for l in f.read().splitlines()[1:]]
    rooms = {int(o[0]): (o[3], bytes.fromhex(o[12])) for o in objects if o[1] == '1'}

    code = bytes(im.mem[MOVE:MOVE + 0x100])
    at = code.index(b'\x8e\xd8')
    assert code[at - 3] == 0xB8
    table = struct.unpack_from('<H', code, at - 2)[0] * 16 + EXITS

    rows, links, kinds = [], {}, collections.Counter()
    for room, (name, record) in rooms.items():
        count, first = record[12], struct.unpack_from('<H', record, 14)[0]
        for i in range(count if first else 0):
            direction, kind, arg = struct.unpack_from('<BBH', im.mem, table + 4 * (first - 1 + i))
            kinds[kind] += 1
            target = rooms[arg][0] if kind == 1 else ''
            if kind == 1:
                links[room, direction] = arg
            rows.append((room, name, direction, DIRECTIONS.get(direction, ''), kind, arg, target))
    with open(os.path.join(OUT, 'exits.tsv'), 'w', newline='\n', encoding='utf-8') as f:
        f.write('room\troom_name\tdirection\tdirection_name\tkind\targ\ttarget_name\n')
        for r in rows:
            f.write('\t'.join(map(str, r)) + '\n')

    with open(os.path.join(OUT, 'exit_functions.tsv'), 'w', newline='\n', encoding='utf-8') as f:
        f.write('index\tstub\taddress\trooms\n')
        for k in range(FUNCTION_COUNT):
            stub = im.far(FUNCTIONS + 4 * k)
            target = im.thunk_target(stub) if im.mem[stub] == 0x9A else stub
            used = ', '.join('%s %s' % (r[1], r[3]) for r in rows if r[4] == 4 and r[5] == k)
            f.write('%d\t0x%x\t0x%x\t%s\n' % (k, stub, target, used))

    print('%d exits in %d rooms, kinds %s' % (len(rows), len(set(r[0] for r in rows)), dict(kinds)))
    opposite = {1: 5, 2: 6, 3: 7, 4: 8, 5: 1, 6: 2, 7: 3, 8: 4, 9: 10, 10: 9}
    back = [(r, d, t) for (r, d), t in links.items() if (t, opposite.get(d)) in links]
    right = sum(links[t, opposite[d]] == r for r, d, t in back)
    print('plain exits with an exit the opposite way: %d, of which %d lead back' % (len(back), right))


main()
