"""
Dumps the initial state of every object from slh_decoded.exe and checks it.

    python reversing/scripts/dump_objects.py

Writes reversing/analysis/objects.tsv (with names from game/OBJECT.DAT) and
attributes.tsv. Field offsets come from the accessors (accessors.tsv).
"""
import collections
import os
import struct

from image import Image, ROOT

OUT = os.path.join(ROOT, 'reversing', 'analysis')
TYPE_NAMES = {1: 'room', 2: 'item', 3: 'weapon', 4: 'scenery', 5: 'character',
              6: 'hero', 7: 'enemy', 8: 'fixture'}
# record offsets by type
LOCATION = {2: 8, 3: 6, 5: 6, 6: 8, 8: 6}
SLOT = {2: 10, 3: 8, 5: 8, 6: 10, 8: 8}
NEXT = {2: 12, 3: 10, 5: 10, 6: 12, 8: 10}
LIST_HEADS = {1: 6, 2: 14, 5: 12, 6: 14}  # first head; the type table gives the count
HANDLER = {1: 10, 2: 26, 4: 10, 5: 22, 6: 52, 7: 42, 8: 16}
VERB = {2: 22, 4: 6, 5: 18, 8: 12}  # rooms always answer 0x12
ATTRIBUTES = 0xA5CC8  # segment variable; 4 byte descriptors from +0x14, by id


def dump_overrides(im):
    """the objects whose name or description a function chooses (call_name_override)"""
    ids = im.seg(0xA5D1A)
    with open(os.path.join(OUT, 'name_overrides.tsv'), 'w', newline='\n') as f:
        f.write('object\taddress\n')
        for i in range(26):
            f.write('%d\t0x%x\n' % (im.word(ids + 6 * i), im.thunk_target(im.far(0x37162 + 6 * i))))


def main():
    im = Image()
    dump_overrides(im)
    with open(os.path.join(ROOT, 'game', 'OBJECT.DAT'), 'rb') as f:
        pool = f.read()[2:]

    def name(offset):
        if not 0 < offset < len(pool):
            return ''
        return pool[offset - 1:pool.find(b'\0', offset - 1)].decode('latin-1')

    sizes = im.seg(0xA5CCA)
    lists = {t: im.byte(sizes + (t - 1) * 3 + 1) for t in TYPE_NAMES}
    size = {t: im.byte(sizes + (t - 1) * 3 + 2) for t in TYPE_NAMES}

    table = im.seg(ATTRIBUTES)
    attributes = []
    for a in range(1, 64):
        bit, pad, mask = struct.unpack_from('<BBH', im.mem, table + 0x14 + 4 * a)
        if pad or mask > 0xFF or bit >= 64:
            break
        attributes.append((a, bit, mask))

    objects = []
    for i in range(1, im.object_count + 1):
        t, rec = im.object_entry(i)
        r = bytes(im.mem[rec:rec + size[t]])
        word = lambda off: struct.unpack_from('<H', r, off)[0]
        o = {'id': i, 'type': t, 'name': name(word(0)),
             'alt': name(word(2)) if t in (1, 2, 3, 4, 5, 6, 7, 8) else '', 'record': r}
        for key, offsets, byte in (('location', LOCATION, False), ('slot', SLOT, True),
                                   ('next', NEXT, False), ('handler', HANDLER, False),
                                   ('verb', VERB, False)):
            if t in offsets:
                o[key] = r[offsets[t]] if byte else word(offsets[t])
        if t == 1:
            o['verb'] = 0x12
        if t in LIST_HEADS:
            o['heads'] = [word(LIST_HEADS[t] + 2 * k) for k in range(lists[t])]
        o['attrs'] = [a for a, bit, mask in attributes
                      if mask >> (t - 1) & 1 and r[4 + bit // 8] >> (bit % 8) & 1]
        objects.append(o)
    by_id = {o['id']: o for o in objects}

    # the containment tree: every list holds objects that say they are in it
    problems, listed = [], collections.Counter()
    for o in objects:
        for slot, head in enumerate(o.get('heads', [])):
            seen = set()
            child = head
            while child:
                c = by_id.get(child)
                if not c or child in seen:
                    problems.append('object %d list %d: bad link %d' % (o['id'], slot, child))
                    break
                seen.add(child)
                listed[child] += 1
                if c.get('location') != o['id'] or c.get('slot') != slot:
                    problems.append('object %d is in list %d of %d but says %s/%s' %
                                    (child, slot, o['id'], c.get('location'), c.get('slot')))
                child = c.get('next', 0)
    for o in objects:
        if o.get('location') and listed[o['id']] != 1:
            problems.append('object %d has location %d but is in %d lists' %
                            (o['id'], o['location'], listed[o['id']]))
    handlers = [o['handler'] for o in objects if o.get('handler')]

    with open(os.path.join(OUT, 'objects.tsv'), 'w', newline='\n', encoding='utf-8') as f:
        f.write('id\ttype\tkind\tname\talt\tlocation\tslot\tnext\thandler\tdefault_verb\tlist_heads\tattrs\trecord_hex\n')
        for o in objects:
            f.write('\t'.join(str(x) for x in (
                o['id'], o['type'], TYPE_NAMES[o['type']], o['name'], o['alt'],
                o.get('location', ''), o.get('slot', ''), o.get('next', ''), o.get('handler', ''),
                o.get('verb', ''), ','.join(map(str, o.get('heads', []))),
                ','.join(map(str, o['attrs'])), o['record'].hex())) + '\n')
    with open(os.path.join(OUT, 'attributes.tsv'), 'w', newline='\n') as f:
        f.write('id\tbit\ttype_mask\tset_on\n')
        for a, bit, mask in attributes:
            on = collections.Counter(TYPE_NAMES[o['type']] for o in objects if a in o['attrs'])
            f.write('%d\t%d\t0x%02x\t%s\n' % (a, bit, mask, ', '.join('%s %d' % kv for kv in on.most_common())))

    print('%d objects, %d attributes' % (len(objects), len(attributes)))
    print('%d with a handler, %d distinct, range %d..%d' %
          (len(handlers), len(set(handlers)), min(handlers), max(handlers)))
    print('%d containment problems' % len(problems))
    for p in problems[:10]:
        print('  ' + p)


main()
