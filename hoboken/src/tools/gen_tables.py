#!/usr/bin/env python3
"""Generates hoboken/tables/layout.inc: the structure compiled into the original
executable that the engine needs to read its state. Only numbers: the state
itself comes from the user's RESTART.DAT, the names and text from the game files.

    python src/tools/gen_tables.py        (from hoboken/)
"""
import os
import re
import struct
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(ROOT, 'reversing', 'scripts'))
from image import Image, BASE

ATTRIBUTES = 0xA5CC8    # segment variable; {u8 bit, u8, u16 type mask} from +0x14, by id
TYPE_SIZES = 0xA5CCA    # segment variable; {u8, u8 child lists, u8 record size} by type
EXITS = 0xA5DC8         # segment variable; {u8 direction, u8 kind, u16 argument} from +0x1744
EXIT_FUNCTIONS = 0x54
DATA_SEGMENT = 0x3DA7   # of the load module, in paragraphs


def rows(values, per_line=16):
    return ''.join('\t' + ' '.join('%s,' % v for v in values[i:i + per_line]) + '\n'
                   for i in range(0, len(values), per_line))


def table_rows(name):
    with open(os.path.join(ROOT, 'reversing', 'analysis', name), encoding='utf-8') as f:
        return [line.split('\t') for line in f.read().splitlines()[1:]]


def exits(im):
    """every room's exits; a room record gives the count and the first (1-based)"""
    last = 0
    for row in table_rows('objects.tsv'):
        record = bytes.fromhex(row[12])
        if row[1] == '1' and record[14] | record[15] << 8:
            last = max(last, (record[14] | record[15] << 8) + record[12] - 1)
    at = im.seg(EXITS) + 0x1744
    return [(im.byte(at + 4 * i), im.byte(at + 4 * i + 1), im.word(at + 4 * i + 2)) for i in range(last)]


def plain_verbs():
    """(verb id, message bank, index) of the default handlers that only print one message"""
    with open(os.path.join(ROOT, 'reversing', 'analysis', 'handler_digest.txt'), encoding='utf-8') as f:
        blocks = f.read().split('\n\n')
    messages = {}
    for block in blocks:
        match = re.match(r'(verb_\w+)\n  Font_WriteMessage\(msg\((\d+):(\w+)\)\)\n  -> 1$', block.strip())
        if match:
            messages[match.group(1)] = int(match.group(2)), int(match.group(3), 0)
    found = []
    for verb, word, _ in table_rows('verb_handlers.tsv'):
        name = 'verb_' + (re.sub(r'\W+', '_', word.lower()) if word else '%02x' % int(verb))
        if name in messages and (int(verb),) + messages[name] not in found:
            found.append((int(verb),) + messages[name])
    return sorted(found)


def image_layout(im, header):
    """where the parts of SLH.EXE go to make the memory image the analysis database has, and the segment words to put into it"""
    with open(os.path.join(ROOT, 'slh_decoded.exe'), 'rb') as f:
        decoded = f.read()
    with open(os.path.join(ROOT, 'game', 'SLH.EXE'), 'rb') as f:
        original = f.read()
    count, paragraphs = struct.unpack_from('<2H', decoded, 6)
    code, original_code = paragraphs * 16, struct.unpack_from('<H', original, 8)[0] * 16
    parts = [[int(x, 16) for x in row[1:]] for row in table_rows('overlays.tsv')]      # decoded offset, size, original offset
    ranges = [(BASE, min(p[0] for p in parts) - code, original_code)] + [(BASE + pos - code, size, at) for pos, size, at in parts]
    table = struct.unpack_from('<H', decoded, 24)[0]
    fixups = []
    for i in range(count):
        offset, segment = struct.unpack_from('<2H', decoded, table + 4 * i)
        at = BASE + segment * 16 + offset
        if im.mem[at - 3] not in (0x9A, 0xEA):       # the segments of far calls and jumps are only code
            fixups.append((at, im.word(at)))
    out = [header]
    out.append('// {address in the analysis database, length, offset in SLH.EXE}\n')
    out.append('static const unsigned long kImageRanges[][3] = {\n%s};\n' % rows(['{0x%x, 0x%x, 0x%x}' % r for r in ranges], 4))
    out.append('// segment words: {address, value}\n')
    out.append('static const unsigned long kImageFixups[][2] = {\n%s};\n' % rows(['{0x%x, 0x%x}' % f for f in sorted(fixups)], 8))
    with open(os.path.join(ROOT, 'src', 'hoboken', 'tables', 'image.inc'), 'w', newline='\n') as f:
        f.write(''.join(out))
    print('%d image ranges, %d segment words' % (len(ranges), len(fixups)))


def main():
    im = Image()
    sizes = im.seg(TYPE_SIZES)
    types = [(im.byte(sizes + t * 3 + 1), im.byte(sizes + t * 3 + 2)) for t in range(8)]
    table = im.seg(ATTRIBUTES)
    attributes = [(0, 0)]
    for a in range(1, 64):
        bit, pad, mask = struct.unpack_from('<BBH', im.mem, table + 0x14 + 4 * a)
        if pad or mask > 0xFF or bit >= 64:
            break
        attributes.append((bit, mask))
    object_types = [0] + [im.object_entry(i)[0] for i in range(1, im.object_count + 1)]
    with open(os.path.join(ROOT, 'reversing', 'analysis', 'save_regions.tsv')) as f:
        regions = [line.split('\t') for line in f.read().splitlines()[1:]]

    out = ['// generated by tools/gen_tables.py from the original executable - do not edit. Structure only: no game data or text.\n']
    out.append('static const int kObjectCount = %d;\t// ids 1..kObjectCount\n' % im.object_count)
    out.append('// by object type 1..8: {child lists, record size in bytes}\n')
    out.append('static const unsigned char kTypeTable[8][2] = {\n%s};\n' % rows(['{%d, %d}' % t for t in types], 8))
    out.append('static const unsigned char kObjectType[] = {\n%s};\n' % rows(object_types, 32))
    out.append('static const int kAttributeCount = %d;\n' % (len(attributes) - 1))
    out.append('// by attribute id: {bit offset from record + 4, mask of the types that have it (bit type - 1)}\n')
    out.append('static const unsigned short kAttributes[][2] = {\n%s};\n' % rows(['{%d, 0x%02x}' % a for a in attributes], 8))
    out.append('// the saved memory regions, in save order: {address in the analysis database, size}\n')
    out.append('static const unsigned long kSaveRegions[][2] = {\n%s};\n' % rows(['{%s, %s}' % (r[1], r[2]) for r in regions], 8))
    with open(os.path.join(ROOT, 'src', 'hoboken', 'tables', 'layout.inc'), 'w', newline='\n') as f:
        f.write(''.join(out))

    ways, plain = exits(im), plain_verbs()
    out = [out[0]]
    out.append('static const int kExitFunctionCount = %d;\n' % EXIT_FUNCTIONS)
    out.append('// {direction, kind, argument}; a room record has the number of its exits and the first one, from 1\n')
    out.append('static const unsigned short kExits[][3] = {\n%s};\n' % rows(['{%d, %d, %d}' % e for e in ways], 8))
    out.append('// default verb handlers that only print a message: {verb, message block, index}\n')
    out.append('static const unsigned short kPlainVerbs[][3] = {\n%s};\n' % rows(['{%d, %d, %d}' % v for v in plain], 8))
    with open(os.path.join(ROOT, 'src', 'hoboken', 'tables', 'turn.inc'), 'w', newline='\n') as f:
        f.write(''.join(out))
    print('%d exits, %d plain verbs' % (len(ways), len(plain)))

    # where the formatter's own strings are in the user's SLH.EXE (the strings are not copied)
    with open(os.path.join(ROOT, 'game', 'SLH.EXE'), 'rb') as f:
        exe = f.read()
    data = struct.unpack_from('<H', exe, 8)[0] * 16 + DATA_SEGMENT * 16
    irregular = exe.find(b'are\0\0\0is\0')
    assert exe[data + 0xB2:data + 0xB6] == b'the\0' and irregular > 0
    out = [out[0]]
    out.append('static const unsigned long kExeData = 0x%x;\t// file offset of the data segment\n' % data)
    out.append('static const unsigned long kExeVerbForms = 0x%x;\t// {char plain[6]; char third[6]} x 5\n' % irregular)
    with open(os.path.join(ROOT, 'src', 'hoboken', 'tables', 'text.inc'), 'w', newline='\n') as f:
        f.write(''.join(out))
    print('%d objects, %d attributes, %d regions' % (im.object_count, len(attributes) - 1, len(regions)))
    image_layout(im, out[0])


if __name__ == '__main__':
    main()
