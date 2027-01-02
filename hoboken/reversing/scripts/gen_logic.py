"""
Writes the game logic of Superhero League of Hoboken as C++ (src/hoboken/logic/) from slh.asm with the structured decompiler in decompiler/
(a copy of Xanth's, adapted).

    python reversing/scripts/gen_logic.py [--show function ...]      # from hoboken/; needs gen/symbols.tsv (refresh_symbols.sh)

Every object handler, exit function, conversation function, default verb handler, computer command and name callback becomes a function
`int32 name(Logic &g, uint16 ...)`, as do the routines they call that are game rules rather than drawing. What is left is a member of Logic,
written by hand (src/hoboken/logic.h).

No game text is written: messages are ids, and strings of the executable are offsets into its data segment. Far pointers stay two words, as the
original pushes them.
"""
import os
import re
import sys
import traceback

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, 'decompiler'))
ROOT = os.path.join(HERE, '..', '..')

import decomp_gen as G
from decomp_emit import function_text
from decomp_out import Names
from decomp_eval import CALLSIG, NOARGS

FAMILY = re.compile(r'^(objh_\d+|exit_fn_\d+|conv_cb_\d+|conv_text_\d+|verb_\w+|cmd[A-Z]\w*|objname_\d+)\??$')
# routines written by hand as members of Logic
HAND = {
    'object_record', 'object_get_name', 'object_has_attr', 'object_set_attr', 'object_clear_attr', 'object_parent_is', 'object_move',
    'object_get_location', 'object_get_slot', 'object_get_list_head', 'object_get_next_sibling', 'object_get_default_verb',
    'object_set_default_verb', 'object_is_in_list', 'object_is_within', 'print_obj', 'ResourceText_GetStr', 'Font_WriteMessage', 'wputchar',
    'msg_sprintf', '_sprintf', '_rand', 'run_command', 'call_object_handler', 'exec_word_handler', 'go_to_room',
    'move_direction', 'room_exit_mask', 'call_name_override', 'object_get_next', 'call_exit_function',
}
CLIB = {'_memmove', 'strcpy', 'strcat', 'memcpy', 'strlen', '_strlwr', '_strupr', 'strchr', 'strcmp', 'memset', 'memmove', '__aFldiv', '__aFlmul', '__aFNalmul'}
# Drawing, input and devices. A routine that calls one of DRAW is not generated; SERVICES may be called by generated code but are written by hand.
DRAW = re.compile(r'^(Image_|Screen_|Windows_|Gfx_|Font_(?!WriteMessage)|Mouse_|Palette_|Events_|DialogBtn_|Picture|PicFile|Memory_|Regions_|'
                  r'pic_|vga_|load_pic|memAlloc|new_handle|rtlink_|show_background|font_|lines_|Timer|DosFile|File_|sub_1E0FE|sub_1E132|'
                  r'sub_2[0-9A-F]{4}$|_(?!rand|sprintf|itoa|strupr|strlwr|strcmp|strchr|memmove))')
SERVICES = {'wait_ticks_or_click', 'show_text_box', 'show_yes_no_dialog', 'show_dialog', 'RoomItem_Draw', 'setup_pic_regions',
            'disable_pic_regions', 'disable_pic_region_', 'disable_pic_object_', 'overlay_visible', 'play_music_entry', 'set_room_music',
            'voc_play_track', 'msg_show_buffer', 'conversation_show', 'msleep', 'set_mouse_cursor', 'MouseCursor_SetSmallArrow',
            'tutorial_start', 'popup_window_event', 'end_game'}


# the members of Logic that logic.cpp implements; the others it calls are passed on to the host
WRITTEN = {
    'Font_WriteMessage', 'wputchar', 'msg_sprintf', '_sprintf', '_rand', 'ResourceText_GetStr', 'strcpy', 'strcat', 'memcpy', 'memset',
    '_strupr', 'object_record', 'object_has_attr', 'object_set_attr', 'object_clear_attr', 'object_get_location', 'object_get_slot',
    'object_get_list_head', 'object_get_next', 'object_parent_is', 'object_move', 'object_get_default_verb', 'object_set_default_verb',
    'object_is_in_list', 'object_is_within', 'object_get_name', 'print_obj', 'call_object_handler', 'call_exit_function',
    'call_name_override', '__aFlmul', '__aFldiv', 'memsetw', '_memmove', 'sub_29432', 'memAlloc2',
}


CALLBACKS = ('update_room_light?',)
# what a timed event runs, by event number from 1: the table sub_29432 goes through
EVENTS = ('sub_791D6', 'sub_6ED88', 'sub_829B8', 'sub_6E09E', 'sub_686C8', 'sub_6FAB0', 'sub_68E0C', 'sub_83380')
# which picture a room has under its layers
PICTURES = ('sub_50B06',)
# the segments that hold the layer tables of room pictures; some layers name a routine that decides whether to show them
LAYER_SEGMENTS = ('dseg',) + tuple('seg%03d' % n for n in range(93, 101))


def layer_conditions():
    """the names of the routines the picture layer tables point to (through their resident stubs)"""
    segment, found = None, set()
    with open(os.path.join(ROOT, 'slh.asm'), encoding='utf-8', errors='replace') as f:
        for line in f:
            m = re.match(r'^(\w+)\s+(segment|ends)\b', line)
            if m:
                segment = m.group(1) if m.group(2) == 'segment' else None
            elif segment in LAYER_SEGMENTS:
                m = re.search(r'\bdd\s+thunk_(sub_[0-9A-F]+)\b', line)
                if m:
                    found.add(m.group(1))
    return sorted(found)


SPECIAL_VERBS = ('sub_591E4', 'sub_59952', 'sub_5A21C')


def clean(name):
    name = name.rstrip('?')
    return name[2:] if name.startswith('j_') else name


def cpp(name):
    return re.sub(r'[^A-Za-z0-9_]', '_', clean(name))


class Symbols:
    def __init__(self):
        self.address, self.segment_start, self.segments = {}, {}, {}
        with open(os.path.join(ROOT, 'gen', 'symbols.tsv'), encoding='utf-8', errors='replace') as f:
            for line in f:
                ea, name, size, start = line.rstrip('\n').split('\t')
                ea, start = int(ea, 16), int(start, 16)
                if size == '-1':
                    self.segments[name] = start
                    continue
                self.address[name] = ea
                self.segment_start[name] = start

    def add_dummy(self, name):
        """IDA's automatic names (byte_A1277) are not listed: the address is in the name"""
        m = re.match(r'^(?:byte|word|dword|unk|off|asc|stru|seg|flt|algn)_([0-9A-F]{5})$', name)
        if m and name not in self.address:
            ea = int(m.group(1), 16)
            self.address[name] = ea
            self.segment_start[name] = max(s for s in self.segments.values() if s <= ea)
        return name in self.address


class LogicNames(Names):
    def __init__(self, ctx, symbols, generated):
        self.ctx, self.symbols, self.generated = ctx, symbols, generated    # C++ name -> (function, parameter count, returns far)
        self.used = {}        # constant name -> value
        self.calls = {}       # member of Logic -> argument counts seen
        self.frame = False
        self.sizes = {}

    # ---- data
    def constant(self, name, value):
        name = cpp(name)
        if self.used.setdefault(name, value) != value:
            name = '%s_%X' % (name, value)
            self.used[name] = value
        return name

    def address(self, name):
        if self.symbols.add_dummy(name):
            return self.symbols.address[name]
        raise KeyError('no symbol ' + name)

    def glob(self, name, disp, size):
        base = self.constant(name, self.address(name))
        return '%s(%s%s)' % ({1: 'B', 2: 'W', 4: 'D'}[size or 2], base, ' + %d' % disp if disp else '')

    def offset(self, name):
        """the near address of a symbol, within its segment"""
        # the disassembler names a string after its words: game text, so it goes by its address here
        shown = 'text_%05X' % self.address(name) if re.match(r'a[A-Z0-9]', name) else cpp(name)
        return self.constant('o_' + shown, self.address(name) - self.symbols.segment_start[name])

    def segof(self, name):
        if name in self.symbols.segments:
            start = self.symbols.segments[name]
        elif self.symbols.add_dummy(name):
            start = self.symbols.segment_start[name]
        else:
            m = re.match(r'^seg(\d+|_\w+)$', name)
            raise KeyError('no segment ' + name) if not m else KeyError(name)
        return self.constant('p_' + cpp(name), start >> 4)

    def addr(self, sym):
        if sym in self.ctx.procs:
            return 'CODE(0x%X)' % self.symbols.address.get(sym, 0)
        return self.offset(sym)

    def string(self, sym):
        if sym in self.ctx.procs:
            return 'CODE(0x%X), 0' % self.symbols.address.get(sym, 0)
        return '%s, DS' % self.offset(sym)

    def dsoff(self, sym):
        return self.offset(sym) if sym in self.symbols.address or self.symbols.add_dummy(sym) else sym

    def kstring(self, off):
        return '0x%X, DS' % off

    def msg(self, block, index):
        return 'MSG(%d, %d)' % (block, index)

    # ---- locals
    def loc(self, func, name, disp, size):
        info = self.ctx.locs.get(func, {}).get(name)
        m = re.match(r'^bp([+-]\d+)$', name)
        offset = int(m.group(1)) if m else info[1] if info else None
        if offset is not None and offset > 0:
            return 'arg%d' % ((offset + disp - 6) // 2)
        if offset is not None and self.frame:
            return '%s(%s)' % ({1: 'LB', 2: 'LW', 4: 'LD'}[size or 2], '-0x%X' % -(offset + disp) if offset + disp < 0 else offset + disp)
        if m:
            name = 'var_%X' % -offset
        n = re.sub(r'^var_', 'v', name)
        if disp:
            n += '_%d' % disp
        self.sizes[n] = max(self.sizes.get(n, 0), size or 2)
        return n

    def declared(self, n):
        return not n.startswith('arg')

    # ---- functions
    def func(self, name):
        return cpp(name)

    def returns_far(self, name):
        n = cpp(name)
        if n in ('print_obj', 'object_get_name', 'ResourceText_GetStr'):
            return True
        return n in self.generated and self.generated[n][2]

    def min_params(self, name):
        n = cpp(name)
        return self.generated[n][1] if n in self.generated else 0

    def call(self, tgt, args):
        n = cpp(tgt)
        if n in self.generated:
            words = []
            for a in args:
                if a.startswith('MSG('):
                    b, i = a[4:-1].split(', ')
                    words += ['%s' % i, '0x%X' % (0xF000 | int(b))]
                elif a.startswith('FARPTR('):
                    words += ['lo(%s)' % a, 'hi(%s)' % a]
                else:
                    words += [x.strip() for x in a.split(',')] if a.endswith(', DS') else [a]
            count = self.generated[n][1]
            words = (words + ['0'] * count)[:count]
            return '%s(%s)' % (n, ', '.join(['g'] + words))
        self.calls.setdefault(n, set()).add(len(args))
        return 'g.%s(%s)' % (n, ', '.join(args))

    def header(self, name, params):
        return 'int32 %s(%s)' % (cpp(name), ', '.join(['Logic &g'] + ['uint16 ' + p for p in params]))

    def prolog(self):
        return []


def stub_targets(ctx):
    """overlay entry points (`call rtlink_thunk / jmp target`): stub name -> target routine"""
    out = {}
    for n, e in ctx.procs.items():
        if (e + 1 < len(ctx.insns) and ctx.insns[e].mn == 'call' and ctx.insns[e].ops
                and G.STRIP.sub('', ctx.insns[e].ops[0].strip()) == 'rtlink_thunk' and ctx.insns[e + 1].mn == 'jmp'):
            out[n] = G.STRIP.sub('', ctx.insns[e + 1].ops[0].strip())
    return out


def reachable(ctx, name):
    return [ctx.insns[i] for i in G.L.reachable(ctx.insns, ctx.labels, ctx.tables, ctx.procs[name])]


def callees(ctx, name):
    for x in reachable(ctx, name):
        if x.mn == 'call' and x.ops:
            yield G.STRIP.sub('', x.ops[0].strip())


def is_logic(ctx, target):
    """a routine that is game rules: not large, and it calls nothing that draws"""
    name = clean(target)
    if target not in ctx.procs or DRAW.match(name) or name in HAND or name in CLIB or name in SERVICES:
        return False
    body = reachable(ctx, target)
    if len(body) > 900 or any(x.mn in ('int', 'in', 'out') for x in body):
        return False
    return not any(DRAW.match(clean(c)) for c in callees(ctx, target))


def frame_size(ctx, name):
    for x in reachable(ctx, name)[:6]:
        if x.mn == 'sub' and x.ops[0].strip() == 'sp':
            return G.L.num(x.ops[1])
    return 0


def parameter_count(ctx, name):
    offsets = [v[1] for v in ctx.locs.get(name, {}).values() if v[1] > 0]
    n = (max(offsets) - 6) // 2 + 1 if offsets else 0
    for call_name, sizes in CALLSIG.items():
        if cpp(call_name) == cpp(name):
            n = max(n, max(sizes))
    return n


def main():
    show = sys.argv[2:] if sys.argv[1:2] == ['--show'] else None
    ctx = G.Ctx()
    symbols = Symbols()
    stubs = stub_targets(ctx)
    # a call through a stub is a call of its target
    for x in ctx.insns:
        if x.mn == 'call' and x.ops:
            t = G.STRIP.sub('', x.ops[0].strip())
            if t in stubs:
                x.ops = [stubs[t]]
    # a constant written as the distance between two symbols
    for x in ctx.insns:
        for i, o in enumerate(x.ops):
            m = re.match(r'^\(offset (\S+) - offset (\S+)\)', o.strip())
            if m:
                ends = [n for n in m.groups() if n in symbols.address or symbols.add_dummy(n)]
                if len(ends) == 2:
                    x.ops[i] = '%d' % ((symbols.address[ends[0]] - symbols.address[ends[1]]) & 0xFFFF)
    NOARGS.update(n for n in ctx.procs
                  if not any(v[1] > 0 for v in ctx.locs.get(n, {}).values()) and not CALLSIG.get(n))
    for stub, target in stubs.items():
        if stub in CALLSIG:
            CALLSIG.setdefault(target, set()).update(CALLSIG[stub])

    todo = sorted(n for n in ctx.procs if FAMILY.match(n) and n not in stubs)
    # the verbs with a step of their own before the objects are asked
    todo += [n for n in SPECIAL_VERBS if n in ctx.procs]
    conditions = [n for n in layer_conditions() if n in ctx.procs]
    todo += [n for n in conditions if n not in todo]
    # routines that are only ever passed by address
    todo += [n for n in CALLBACKS + EVENTS + PICTURES + ('advance_time?',) if n in ctx.procs and n not in todo]
    seen = {cpp(n) for n in todo}
    queue = list(todo)
    while queue:
        n = queue.pop()
        for c in callees(ctx, n):
            if c in ctx.procs and cpp(c) not in seen and not c.startswith('loc_') and is_logic(ctx, c):
                seen.add(cpp(c))
                todo.append(c)
                queue.append(c)

    generated = {}
    for n in todo:
        far = bool(re.match(r'^(objname_|conv_text_)', n)) or ctx.ret_used.get(n, 0) == 2
        generated[cpp(n)] = (n, parameter_count(ctx, n), far)
    names = LogicNames(ctx, symbols, generated)

    texts, failed = {}, {}
    for n in ([x for x in todo if x in show or cpp(x) in show] if show else todo):
        # locals reached by address: `lea`, or an index added to the frame pointer
        names.frame = any(x.mn == 'lea' or any(re.search(r'\[bp\+(si|di|bx)\b', o) for o in x.ops) for x in reachable(ctx, n))
        names.sizes = {}
        try:
            text = function_text(ctx, n, names)
        except Exception as e:
            if show:
                traceback.print_exc()
            failed[n] = '%s: %s' % (type(e).__name__, str(e)[:90])
            continue
        head, rest = text.split('{\n', 1)
        declarations = []
        if names.frame:
            declarations.append('\tFrame fr(g, 0x%X);\n' % frame_size(ctx, n))
        # byte locals wrap at 8 bits
        for local, size in names.sizes.items():
            if size == 1:
                rest = re.sub(r'(\tuint16 [^;]*)\b%s = 0(, |;)' % local, lambda m: m.group(1) + '%s_BYTE%s' % (local, m.group(2)), rest, count=1)
        bytes_ = re.findall(r'\b(\w+)_BYTE\b', rest)
        if bytes_:
            rest = re.sub(r'\b\w+_BYTE(, |;)', lambda m: '' if m.group(1) == ', ' else '\x00', rest)
            rest = re.sub(r', \x00', ';', rest).replace('\tuint16 \x00\n', '').replace('\x00', ';')
            declarations.append('\tuint8 %s;\n' % ', '.join('%s = 0' % b for b in bytes_))
        texts[n] = head + '{\n' + ''.join(declarations) + rest

    print('%d functions generated, %d failed' % (len(texts), len(failed)))
    if show:
        for t in texts.values():
            print(t)
        for n, e in failed.items():
            print('FAILED', n, e)
        return
    write(names, generated, texts, failed)


def emit(path, body):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(body)


HEADER = '// generated by reversing/scripts/gen_logic.py from the original program - do not edit. No game text: messages are ids.\n'


def write(names, generated, texts, failed):
    out = os.path.join(ROOT, 'src', 'hoboken', 'logic')
    os.makedirs(out, exist_ok=True)
    for name in os.listdir(out):
        if name.endswith('.cpp'):
            with open(os.path.join(out, name), encoding='utf-8') as f:
                generated_file = f.readline() == HEADER
            if generated_file:
                os.remove(os.path.join(out, name))
    families = {}
    for n, t in texts.items():
        family = re.match(r'^(objh|exit_fn|conv|verb|cmd|objname)', n)
        families.setdefault(family.group(1) if family else 'rules', []).append(t)
    for family, ts in families.items():
        step = 100 if family == 'objh' else 1000
        for k in range(0, len(ts), step):
            suffix = '_%d' % (k // step) if len(ts) > step else ''
            emit(os.path.join(out, '%s%s.cpp' % (family, suffix)),
                 HEADER + '#include "hoboken/logic/logic.h"\n\nnamespace Hoboken {\n\n' + '\n\n'.join(ts[k:k + step]) +
                 '\n\n} // namespace Hoboken\n')

    decls = [HEADER]
    stubs = [HEADER + '#include "hoboken/logic/logic.h"\n\nnamespace Hoboken {\n\n'
             '// Functions the decompiler cannot translate yet: they report it and do nothing.\n']
    for c in sorted(generated):
        original, count, _ = generated[c]
        decls.append('int32 %s(Logic &g%s);\n' % (c, ''.join(', uint16' for _ in range(count))))
        if original in failed:
            stubs.append('int32 %s(Logic &g%s) { return g.untranslated("%s"); }\n' % (c, ''.join(', uint16' for _ in range(count)), c))
    emit(os.path.join(out, 'functions.inc'), ''.join(decls))
    emit(os.path.join(out, 'missing.cpp'), ''.join(stubs) + '\n} // namespace Hoboken\n')
    emit(os.path.join(out, 'symbols.inc'),
         HEADER + ''.join('static const uint32 %s = 0x%X;\n' % (k, v) for k, v in sorted(names.used.items())))

    # tables of the families, by number
    table = [HEADER + '#include "hoboken/logic/logic.h"\n\nnamespace Hoboken {\n\n']
    by_address = {names.symbols.address.get(original): c for c, (original, _, _) in generated.items()}
    # several numbers of conversation functions share one routine
    aliases = {'conv_cb_': {}, 'conv_text_': {}}
    with open(os.path.join(ROOT, 'reversing', 'analysis', 'conversation_functions.tsv'), encoding='utf-8') as f:
        for line in list(f)[1:]:
            kind, number, _, address = line.rstrip('\n').split('\t')[:4]
            aliases['conv_cb_' if kind == 'callback' else 'conv_text_'][int(number)] = by_address.get(int(address, 16))
    for prefix, label, kind, given in (('objh_', 'kObjectHandlers', 'LogicFn', 'a'), ('exit_fn_', 'kExitFunctions', 'LogicFn', 'a'),
                                       ('conv_cb_', 'kConversationCallbacks', 'CallbackFn', 'ab'),
                                       ('conv_text_', 'kConversationTexts', 'LogicFn', 'a')):
        numbers = {int(c[len(prefix):]): c for c in generated if c.startswith(prefix)}
        numbers.update((i, c) for i, c in aliases.get(prefix, {}).items() if c)
        top = max(numbers) + 1
        for c in sorted(set(numbers.values())):
            args = ''.join(', %s' % (given[k] if k < len(given) else '0') for k in range(generated[c][1]))
            head = ', '.join(['Logic &g'] + ['uint16 %s' % x for x in given])
            table.append('static int32 t_%s(%s) { %s return %s(g%s); }\n' % (c, head, ' '.join('(void)%s;' % x for x in given), c, args))
        table.append('\nextern const %s %s[] = {\n' % (kind, label))
        table.append(''.join('\t%s,\n' % ('t_' + numbers[i] if i in numbers else 'nullptr') for i in range(top)))
        table.append('};\nextern const unsigned %sCount = %d;\n\n' % (label, top))
    # the routines of picture layers, by the address of their resident stubs
    table.append('// by the address the layer tables hold\n')
    stubs = []
    for n in layer_conditions():
        c = cpp(n)
        if c not in generated:
            continue
        address = names.symbols.address.get('thunk_' + n)
        args = ''.join(', a' if k == 0 else ', 0' for k in range(generated[c][1]))
        table.append('static int32 l_%s(Logic &g, uint16 a) { (void)a; return %s(g%s); }\n' % (c, c, args))
        stubs.append((address, c))
    table.append('\nextern const LayerCondition kLayerConditions[] = {\n')
    table.append(''.join('\t{0x%X, l_%s},\n' % s for s in sorted(stubs)))
    table.append('};\nextern const unsigned kLayerConditionsCount = %d;\n\n' % len(stubs))
    # the default handler of each verb
    verbs = {}
    with open(os.path.join(ROOT, 'reversing', 'analysis', 'verb_handlers.tsv'), encoding='utf-8') as f:
        for line in list(f)[1:]:
            number, _, address = line.rstrip('\n').split('\t')
            verbs[int(number)] = by_address[int(address, 16)]
    for c in sorted(set(verbs.values())):
        table.append('static int32 t_%s(Logic &g) { return %s(g%s); }\n' % (c, c, ', 0' * generated[c][1]))
    top = max(verbs) + 1
    table.append('\nextern const VerbFn kVerbHandlers[] = {\n')
    table.append(''.join('\t%s,\n' % ('t_' + verbs[i] if i in verbs else 'nullptr') for i in range(top)))
    table.append('};\nextern const unsigned kVerbHandlersCount = %d;\n\n' % top)
    emit(os.path.join(out, 'dispatch.cpp'), ''.join(table) + '} // namespace Hoboken\n')

    emit(os.path.join(out, 'failed.txt'), ''.join('%s\t%s\n' % kv for kv in sorted(failed.items())))
    members = [HEADER]
    for n in sorted(set(names.calls) | WRITTEN):
        members.append('template<class... A> int32 %s(const A &... a) { Words w; w.add(a...); return x_%s(w); }\n' % (n, n))
        if n in WRITTEN:
            members.append('int32 x_%s(const Words &args);\n' % n)
        else:
            members.append('int32 x_%s(const Words &args) { return _host.service("%s", args); }\n' % (n, n))
    emit(os.path.join(out, 'services.inc'), ''.join(members))
    emit(os.path.join(out, 'services.txt'),
         ''.join('%s\t%s\n' % (n, ' '.join(map(str, sorted(c)))) for n, c in sorted(names.calls.items())))


if __name__ == '__main__':
    main()
