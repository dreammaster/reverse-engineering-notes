"""
Finds out which record field each object accessor reads or writes, for each of
the 8 object types, by running it under emu.py on one object of every type.

    python reversing/scripts/probe_accessors.py

Reads the function list from slh.asm (everything that calls
object_record (0x10600), the record lookup) and writes reversing/analysis/accessors.tsv: one row per
function, object type and list index, with
  op      get or set
  field   record offset, and .b / .w for the width, or /mask for a single flag bit
"""
import collections
import os
import re
import struct

from emu import Emu

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..', '..')
TYPES = range(1, 9)


def accessors():
    """(name, address, number of word arguments) of the functions calling object_record"""
    names = {}
    for table in ('names_slh', 'names_manual'):
        with open(os.path.join(ROOT, 'reversing', 'analysis', table + '.tsv')) as f:
            for line in f.read().splitlines()[1:]:
                cols = line.split('\t')
                names[cols[1]] = int(cols[0], 16)
    out, cur = [], None
    with open(os.path.join(ROOT, 'slh.asm'), encoding='latin-1') as f:
        for line in f:
            m = re.match(r'(\S+)\s+proc (far|near)', line)
            if m:
                name = m.group(1)
                ea = names.get(name)
                if ea is None and name.startswith('sub_'):
                    ea = int(name[4:], 16)
                cur = {'name': name, 'ea': ea, 'args': set(), 'uses': False}
                out.append(cur)
                continue
            if cur is None:
                continue
            m = re.match(r'arg_([0-9A-F]+)\s*= (\w+) ptr', line)
            if m:
                at = int(m.group(1), 16)
                cur['args'].add(at + (2 if m.group(2) == 'dword' else 0))
            if re.search(r'call\s+(near ptr )?(sub_10600|object_record)\b', line):
                cur['uses'] = True
    return [(f['name'], f['ea'], max(f['args'], default=0) // 2 + 1) for f in out if f['uses'] and f['ea']]


def main():
    emu = Emu()
    im = emu.im
    sample, size = {}, {}
    sizes = im.seg(0xA5CCA)
    lists = {}
    for obj in range(1, im.object_count + 1):
        t, rec = im.object_entry(obj)
        sample.setdefault(t, (obj, rec))
    for t in TYPES:
        lists[t] = im.byte(sizes + (t - 1) * 3 + 1)
        size[t] = im.byte(sizes + (t - 1) * 3 + 2)

    def run(ea, rec, record, args):
        """call with the record set to `record`: (ax, dx), the record afterwards"""
        emu.uc.mem_write(rec, bytes(record))
        result = emu.call(ea, *args)
        after = bytes(emu.uc.mem_read(rec, len(record)))
        emu.uc.mem_write(rec, bytes(emu.im.mem[rec:rec + len(record)]))
        return result, after

    def writes(ea, rec, n, args):
        changed = {}
        for fill in (0x00, 0xFF):
            before = bytes([fill]) * n
            _, after = run(ea, rec, before, args)
            for i in range(n):
                if after[i] != before[i]:
                    changed.setdefault(i, after[i] ^ before[i])
        return changed

    def reads(ea, rec, n, args):
        """offsets that change what is returned, each with the bits that do"""
        base, _ = run(ea, rec, bytes(n), args)
        found = {}
        for i in range(n):
            mask = 0
            for bit in range(8):
                record = bytearray(n)
                record[i] = 1 << bit
                if run(ea, rec, record, args)[0] != base:
                    mask |= 1 << bit
            if mask:
                found[i] = mask
        return found

    def describe(found, setter):
        offs = sorted(found)
        if len(offs) == 2 and offs[1] == offs[0] + 1:
            return '%d.w' % offs[0]
        if len(offs) == 1:
            mask = found[offs[0]]
            if mask != 0xFF and not setter or bin(mask).count('1') == 1:
                return '%d/0x%02x' % (offs[0], mask)
            return '%d.b' % offs[0]
        return ','.join(str(o) for o in offs)

    rows = []
    for name, ea, nargs in accessors():
        emu.reset()
        for t in TYPES:
            if t not in sample:
                continue
            obj, rec = sample[t]
            n = size[t]
            indexes = range(max(lists[t], 1)) if nargs > 1 else [0]
            seen = set()
            for index in indexes:
                try:
                    if nargs >= 3:
                        changed = writes(ea, rec, n, [obj, index, 0x5A5A])
                    elif nargs == 2 and index == 0:
                        changed = writes(ea, rec, n, [obj, 0x5A5A])
                    else:
                        changed = {}
                    if changed:
                        op, field = 'set', describe(changed, True)
                    else:
                        found = reads(ea, rec, n, [obj, index] if nargs > 1 else [obj])
                        if not found:
                            continue
                        op, field = 'get', describe(found, False)
                except Exception as e:
                    rows.append((name, ea, t, index, 'error', str(e)[:40]))
                    break
                if (op, field) in seen:
                    continue
                seen.add((op, field))
                rows.append((name, ea, t, index, op, field))

    with open(os.path.join(ROOT, 'reversing', 'analysis', 'accessors.tsv'), 'w', newline='\n') as f:
        f.write('function\taddress\ttype\tindex\top\tfield\n')
        for r in rows:
            f.write('%s\t0x%x\t%d\t%d\t%s\t%s\n' % r)

    by = collections.OrderedDict()
    for name, ea, t, index, op, field in rows:
        by.setdefault((name, ea), []).append('%d%s:%s%s' % (t, '[%d]' % index if index else '', op[0], field))
    for (name, ea), v in by.items():
        print('%-28s %x  %s' % (name, ea, ' '.join(v)))


main()
