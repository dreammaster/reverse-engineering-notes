"""
Dumps the conversation tables built into the executable.

    python reversing/scripts/dump_conversations.py

Writes reversing/analysis/conversations.tsv (message ids only, no text) and
conversation_functions.tsv (the menu callbacks and the functions that build a
line's text). The layout is read from conversation_flag_ptr (0x578C8),
conversation_text (0x57890) and conversation_show (0x57972).

An id below 0x8000 is a single line {u16 text; u16 next}; from 0x8000 it is a
menu {u8 count; u8; u16 first; u16 callback} of options {u16 text; u16 next}.
A text index below 0x8000 names a message (or a literal string in the data
segment, ds:offset), otherwise a function.
"""
import os
import struct
import sys

from image import Image, ROOT

sys.dont_write_bytecode = True  # no cache files in the Shannara folder
sys.path.insert(0, os.path.join(ROOT, '..', 'shannara', 'reversing', 'scripts'))
import shanstr

OUT = os.path.join(ROOT, 'reversing', 'analysis')
FLAG_PTR = 0x578C8  # its `mov dx, seg` is the segment of the tables
LINE_FLAGS, LINES = 0x84, 0x13C
OPTION_FLAGS, OPTIONS = 0x418, 0x50E
MENU_FLAGS, MENUS = 0x92A, 0x958
LINE_COUNT, MENU_COUNT = 0xA0538, 0xA053E
TEXT_FUNCTIONS, TEXTS = 0xA5E5E, 0xA5E60  # segment variables
CALLBACKS, CALLBACK_BASE = 0xA5E6E, 0x8E2


def main():
    im = Image()
    code = bytes(im.mem[FLAG_PTR:FLAG_PTR + 0x80])
    # `mov dx, seg` followed by `mov di, ax`
    at = next(i for i in range(len(code) - 4) if code[i] == 0xBA and code[i + 3:i + 5] == b'\x8b\xf8')
    base = struct.unpack_from('<H', code, at + 1)[0] * 16
    nlines, nmenus = im.word(LINE_COUNT), im.word(MENU_COUNT)
    texts, text_functions = im.seg(TEXTS), im.seg(TEXT_FUNCTIONS)
    with open(os.path.join(ROOT, 'game', 'HOBOSTR.DAT'), 'rb') as f:
        strings = shanstr.ShanStr(f.read())

    used_functions, used_callbacks, problems = set(), {}, []

    def message(index, where):
        if index >= 0x8000:
            used_functions.add(index - 0x8000)
            return 'fn %d' % (index - 0x8000)
        low, high = im.word(texts + 4 * index), im.word(texts + 4 * index + 2)
        if high == im.dgroup:
            return 'ds:%x' % low  # a literal string in the executable
        block = high & 0xFF
        if high >> 8 != 0xF0 or block >= strings.nblocks or low >= strings.blocks[block][0]:
            problems.append('%s: bad text %d (%04x%04x)' % (where, index, high, low))
            return '?'
        return '%d:%d' % (block, low)

    def link(target, where):
        if target == 0xFFFF:
            return 'end'
        if target >= 0x8000:
            if target - 0x8000 >= nmenus:
                problems.append('%s: bad menu %04x' % (where, target))
            return 'menu %d' % (target - 0x8000)
        if target >= nlines:
            problems.append('%s: bad line %d' % (where, target))
        return 'line %d' % target

    rows = []
    for i in range(nlines):
        text, target = struct.unpack_from('<2H', im.mem, base + LINES + 4 * i)
        where = 'line %d' % i
        rows.append(('line', i, '', im.byte(base + LINE_FLAGS + i) & 1, link(target, where),
                     message(text, where), ''))
    noptions = 0
    for m in range(nmenus):
        count, extra, first, callback = struct.unpack_from('<BBHH', im.mem, base + MENUS + 6 * m)
        if callback:
            used_callbacks.setdefault(callback, []).append(m)
        rows.append(('menu', m, '', im.byte(base + MENU_FLAGS + m), '', '', callback or ''))
        for j in range(count):
            where = 'menu %d option %d' % (m, j)
            text, target = struct.unpack_from('<2H', im.mem, base + OPTIONS + 4 * (first + j))
            rows.append(('option', m, first + j, im.byte(base + OPTION_FLAGS + first + j) & 1,
                         link(target, where), message(text, where), ''))
        noptions = max(noptions, first + count)
    with open(os.path.join(OUT, 'conversations.tsv'), 'w', newline='\n') as f:
        f.write('kind\tid\toption\tflag\tnext\tmessage\tcallback\n')
        for r in rows:
            f.write('\t'.join(map(str, r)) + '\n')

    def target_of(table, offset):
        stub = im.far(table + offset)
        if im.mem[stub] != 0x9A or im.mem[stub + 5] != 0xEA:
            problems.append('function pointer at %x is not a call stub' % (table + offset))
            return stub, stub
        return stub, im.thunk_target(stub)

    callbacks = im.seg(CALLBACKS) + CALLBACK_BASE
    with open(os.path.join(OUT, 'conversation_functions.tsv'), 'w', newline='\n') as f:
        f.write('kind\tindex\tstub\taddress\tmenus\n')
        for c in sorted(used_callbacks):
            f.write('callback\t%d\t0x%x\t0x%x\t%s\n' %
                    ((c,) + target_of(callbacks, 4 * c) + (','.join(map(str, used_callbacks[c])),)))
        for k in sorted(used_functions):
            f.write('text\t%d\t0x%x\t0x%x\t\n' % ((k,) + target_of(text_functions, 4 * k)))

    print('%d lines, %d menus, %d options' % (nlines, nmenus, noptions))
    print('callbacks %d (highest %d), text functions %d (highest %d)' %
          (len(used_callbacks), max(used_callbacks), len(used_functions), max(used_functions or [0])))
    print('%d problems' % len(problems))
    for p in problems[:15]:
        print('  ' + p)


main()
