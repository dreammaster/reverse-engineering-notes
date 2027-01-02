"""
Names what the table dumps found: object handlers (objh_NNN), exit functions
(exit_fn_NN), conversation functions (conv_cb_NN, conv_text_NN), default verb handlers (verb_<word>) and the object accessors
listed in reversing/analysis/names_manual.tsv. The manual names replace whatever
is there; the others only replace sub_ names.

    bash reversing/scripts/apply_to_idb.sh slh.idb reversing/scripts/apply_tables.py --export slh.asm
"""
import re

import ida_funcs
import ida_kernwin
import idautils
import idc


def rows(name):
    with open('reversing/analysis/%s.tsv' % name, encoding='utf-8') as f:
        return [l.split('\t') for l in f.read().splitlines()[1:]]


def name_function(ea, name, comment=None, force=False):
    f = ida_funcs.get_func(ea)
    if not f or f.start_ea != ea:
        ida_funcs.add_func(ea)
        f = ida_funcs.get_func(ea)
    if not f or f.start_ea != ea:
        print('WARN no function at %x for %s' % (ea, name))
        return
    if force or idc.get_func_name(ea).startswith(('sub_', 'nullsub_')):
        if not idc.set_name(ea, name, idc.SN_NOCHECK | idc.SN_NOWARN):
            print('WARN cannot name %x %s' % (ea, name))
    if comment:
        idc.set_func_cmt(ea, comment, 0)


for index, stub, address, objects, names in rows('handlers'):
    n = 'objh_%03d' % int(index)
    name_function(int(address, 16), n, 'object handler %s: %s' % (index, names), force=True)
    idc.set_name(int(stub, 16), n + '_stub', idc.SN_NOCHECK | idc.SN_NOWARN)
for index, stub, address, rooms in rows('exit_functions'):
    n = 'exit_fn_%02d' % int(index)
    name_function(int(address, 16), n, 'computed exit: %s' % rooms, force=True)
    idc.set_name(int(stub, 16), n + '_stub', idc.SN_NOCHECK | idc.SN_NOWARN)
for obj, address in rows('name_overrides'):
    name_function(int(address, 16), 'objname_%03d' % int(obj), 'name and description of object %s' % obj, force=True)
for verb, word, address in rows('verb_handlers'):
    suffix = re.sub(r'\W+', '_', word.lower()) if word else '%02x' % int(verb)
    name_function(int(address, 16), 'verb_' + suffix, 'default handler of verb %s %s' % (verb, word))
# accessors the matcher could not name: <types>_<get|set>_<record offsets>
KINDS = ('', 'room', 'item', 'weapon', 'scenery', 'character', 'hero', 'enemy', 'fixture')
fields = {}
for function, address, kind, index, op, field in rows('accessors'):
    if function.startswith('sub_') and op != 'error':
        entry = fields.setdefault(int(address, 16), {'op': op, 'kinds': []})
        part = (KINDS[int(kind)], field.split('.')[0].split('/')[0].split(',')[0])
        if part not in entry['kinds']:
            entry['kinds'].append(part)
for ea, entry in fields.items():
    offsets = [o for _, o in entry['kinds']]
    if len(entry['kinds']) > 2:
        n = 'obj_%s_%s' % (entry['op'], offsets[0])
    else:
        n = '%s_%s_%s' % ('_'.join(k for k, _ in entry['kinds']), entry['op'], '_'.join(offsets))
    if idc.get_name_ea_simple(n) not in (idc.BADADDR, ea):
        n = '%s_%x' % (n, ea)
    name_function(ea, n)

named = set()
for kind, index, stub, address, menus in rows('conversation_functions'):
    if address in named:
        continue  # several indices share a function
    named.add(address)
    n = ('conv_cb_%02d' if kind == 'callback' else 'conv_text_%02d') % int(index)
    name_function(int(address, 16), n, ('callback of menus %s' % menus) if menus else None, force=True)
    idc.set_name(int(stub, 16), n + '_stub', idc.SN_NOCHECK | idc.SN_NOWARN)
for address, name in rows('names_manual'):
    name_function(int(address, 16), name, force=True)

# call stubs take their target's name
for stub in list(idautils.Functions()):
    if not idc.get_func_name(stub).startswith('thunk_'):
        continue
    for x in idautils.XrefsFrom(stub + 5):
        target = idc.get_func_name(x.to)
        if x.type in (idc.fl_JF, idc.fl_JN) and target:
            idc.set_name(stub, 'thunk_' + target, idc.SN_NOCHECK | idc.SN_NOWARN)

idc.save_database(idc.get_idb_path(), 0)
if not ida_kernwin.is_idaq():
    idc.qexit(0)
