#!/usr/bin/env python3
"""
Add rename rows to both tables from the results of the IDA porting scripts
(ida_scripts/port/README.md): the candidate rows completed on the source database
(extract.py) and where they were found in the target database (match.py).

    python tools/port_rows.py [--work DIR] [--src renames/cadaver1/cad] [--dst renames/cadaver2/game] [--dry]

Data offsets are taken over only on evidence: the most frequent target offset of the instruction
walk when it was seen at least twice or is the same offset; a single sighting at another offset
is accepted only when an immediate of the same value was seen unchanged (arrays), otherwise
the row is left out of the target table and reported.
Rows whose address or name is already in a table are skipped, so re-running is harmless.
Candidate keys: size (data size override), skip_target (no target row), target_note (text added to the target comment).
"""
import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import renames_lib as R  # noqa: E402


def header_comments(path):
    out = []
    for l in open(path, encoding='utf-8'):
        if l.startswith('#') and not l.startswith('# ea\t'):
            out.append(l[2:].rstrip('\n') if l.startswith('# ') else l[1:].rstrip('\n'))
        elif l.strip():
            break
    return '\n'.join(out)


def listing_has(asm, name):
    return bool(name) and re.search(r'\b%s\b' % re.escape(name), asm) is not None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--work', default=os.environ.get('CADAVER_WORK') or os.path.join(ROOT, 'ida_scripts', 'port', 'work'))
    ap.add_argument('--src', default='cadaver1/cad')
    ap.add_argument('--dst', default='cadaver2/game')
    ap.add_argument('--dry', action='store_true')
    a = ap.parse_args()

    src = json.load(open(os.path.join(a.work, 'rows_src.json')))
    match = json.load(open(os.path.join(a.work, 'match.json')))
    rows, sbase, dbase, dpara = src['rows'], src['data_base'], match['data_base'], match['data_para']
    asm = {k: open(os.path.join(ROOT, 'disasm', k + '.asm'), encoding='latin1').read() for k in (a.src, a.dst)}

    counts = {}
    for s in match['mapcount']:
        o, t, n = map(int, s.split(':'))
        counts.setdefault(o, []).append((n, t))
    imm = {int(k): v for k, v in match['immmap'].items()}

    s_new, d_new = [], []
    for r in rows:
        com = r['comment'].replace('\t', ' ').replace('\n', ' ')
        if r['kind'] == 'func':
            old = r['old'] if listing_has(asm[a.src], r['old']) else ''
            s_new.append(R.Row(r['ea'], r['segoff'], 'func', old, r['new'], 'likely', 0, r['sig'], com))
            g = match['gsig'].get(str(r['ea']))
            if r.get('skip_target'):
                continue
            if not g:
                print('not found in the target: %s (%#x) - add it to manual.json if it exists there' % (r['new'], r['ea']))
                continue
            gold = g['cur'] if R.AUTO_NAME_RE.match(g['cur'] or '') and listing_has(asm[a.dst], g['cur']) else ''
            d_new.append(R.Row(g['ea'], g['segoff'], 'func', gold, r['new'], 'likely', 0, g['sig'], com + r.get('target_note', '')))
        else:
            off = r['off']
            size = r.get('size') or (max(r['refsizes']) if r['refsizes'] else 0) or 1
            old = r['old'] if listing_has(asm[a.src], r['old']) else ''
            s_new.append(R.Row(r['ea'], r['segoff'], 'data', old, r['new'], 'likely', size, '', com))
            if r.get('skip_target'):
                continue
            best = sorted(counts.get(off, []), reverse=True)
            toff = None
            if best and (best[0][0] >= 2 or best[0][1] == off):
                toff = best[0][1]
            elif imm.get(off) and all(v == off for v in imm[off]):
                toff = off
            if toff is None:
                print('no evidence for the target address of %s (ds:%X)%s' % (r['new'], off, '' if not best else ', single sighting at %X' % best[0][1]))
                continue
            gea = dbase + toff
            m = re.search(r'\b(byte|word|dword)_%X\b' % gea, asm[a.dst])
            d_new.append(R.Row(gea, '%04X:%04X' % (dpara, toff), 'data', m.group(0) if m else '', r['new'], 'likely', size, '', com))

    for key, new in ((a.src, s_new), (a.dst, d_new)):
        path = os.path.join(ROOT, 'renames', key + '.tsv')
        old_rows, errs = R.parse_tsv(path)
        if errs:
            print('\n'.join(errs))
            return 1
        have_ea, have_name = {x.ea for x in old_rows}, {x.new for x in old_rows}
        add = []
        for x in new:
            if x.ea in have_ea or x.new in have_name:
                print('skip (already in %s): %#x %s' % (key, x.ea, x.new))
            else:
                add.append(x)
        print('%s: %d new row(s), %d total' % (key, len(add), len(old_rows) + len(add)))
        if add and not a.dry:
            R.write_tsv(path, old_rows + add, header_comments(path))
    return 0


if __name__ == '__main__':
    sys.exit(main())
