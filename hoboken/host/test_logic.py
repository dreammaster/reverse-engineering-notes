"""
Compares the translated handlers of src/hoboken/logic with the original's:

    python host/test_logic.py <build> [count] [--object N]     # from hoboken/

Every object with a handler is tried in several phases with several commands, the same
in both. The original's screen and input routines, which the engine passes to its
host, are replaced by stubs that note the call. The routines reached and their
arguments, the text printed, the message buffer, the result and the changes to the
saved state must all be the same.

Needs gen/symbols.tsv (reversing/scripts/refresh_symbols.sh). Exits non-zero on any
difference.
"""
import collections
import os
import random
import re
import struct
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from game import ROOT, OVERLAYS
from test_host import boot, table
from test_engine import layout, state_of

COMMAND = (0x489BC, 0x489BA, 0x489B8, 0x489B4, 0x489B6)     # the command, as run_command leaves it
ROOM, SELECTED, ACTING, SEED = 0xA0610, 0xA0618, 0xA0612, 0xA5AA0
# set by the running game and not saved, so copied from it to the engine
RUNTIME = (0xA0626,)                                        # sound is on
PHASES = (1, 2, 3, 4, 5, 6, 6, 6, 6, 7, 8, 9, 10, 13, 14, 15)
PLAYER = 356
# routines no handler or exit function run is sure to reach, called directly: how often, and their arguments
ROUTINES = {'verb_buy': 600, 'verb_sell': 600, 'sub_5283E': 200, 'sub_5C3A2': 200, 'sub_6E09E': 200, 'cmdAttach': 200,
            'sub_537EC': 300, 'advance_time': 600,
            'sub_50B06': 300, 'sub_14E46': 200}
# the queue of timed events: how many, where the walk through it is, and the (event, turns to go) pairs
EVENTS, EVENT_AT, QUEUE, SKIP_TIME, ASK, STEP = 0xA0602, 0xA0604, 0x44D30 + 0x3C44, 0xA0600, 0xA05FE, 0xA0616
# what these leave in AX means nothing: their callers drop it
NO_RESULT = ('sub_5C3A2', 'advance_time')
# also used by the original's own text decoding, so left in place
INTERNAL = ('memAlloc2', 'Picture_free', 'call_name_override')


def arguments(log, events, moved):
    """the arguments the two routine lists can be compared by: as many as the engine passed, without the addresses of locals (the stacks are in
    different places), and with segment values written as the analysis database has them: the program is loaded 'moved' paragraphs higher"""
    ours, theirs = [], []
    for (name, words), (other, w) in zip(log, events):
        words, w = words[:len(w)], list(w)
        w = [words[i] if (words[i] - v) & 0xFFFF == moved & 0xFFFF and v >= 0x1000 else v for i, v in enumerate(w)]
        for i in range(len(w) - 1):
            if w[i + 1] == 0x9E42 and w[i] >= 0xF000:
                words[i:i + 2] = w[i:i + 2]
        ours.append((name, words))
        theirs.append((other, w))
    return ours, theirs


def engine(program, state, commands):
    """one record per "=" the engine printed"""
    with tempfile.TemporaryDirectory() as folder:
        source = os.path.join(folder, 'in.sav')
        with open(source, 'wb') as f:
            f.write(state)
        run = subprocess.run([program, os.path.join(ROOT, 'game'), source], input='\n'.join(commands) + '\n',
                             capture_output=True, text=True, timeout=600)
    records, current = [], {'events': [], 'missing': []}
    for line in run.stdout.splitlines():
        tag, _, rest = line.partition(' ')
        if tag == 'e':
            parts = rest.split()
            current['events'].append((parts[0], [int(x) for x in parts[1:]]))
        elif tag == 'u':
            current['missing'].append(rest)
        elif tag == 't':
            current['text'] = bytes.fromhex(rest)
        elif tag == 'm':
            current['buffer'] = bytes.fromhex(rest)
        elif tag == 'd' or line == 'd':
            current['changes'] = {int(a): int(b) for a, b in (x.split(':') for x in rest.split())}
        elif tag == '=':
            current['result'] = int(rest)
            records.append(current)
            current = {'events': [], 'missing': []}
    return records, run


def verbs_in(game, address):
    """the small numbers a function compares against: likely the verbs it answers"""
    text = game.image.mem[address:address + 0x600]
    found = set()
    for i in range(len(text) - 3):
        if text[i] == 0x3D and text[i + 2] == 0:                                   # cmp ax, n
            found.add(text[i + 1])
        elif text[i] == 0x2D and text[i + 2] == 0:                                 # sub ax, n
            found.add(text[i + 1])
        elif text[i:i + 2] == b'\x26\x83' and text[i + 2] == 0x3E:                 # cmp es:word, n
            found.add(text[i + 5] if i + 5 < len(text) else 0)
    return sorted(v for v in found if 0 < v < 0x60)


def symbols():
    out = {}
    with open(os.path.join(ROOT, 'gen', 'symbols.tsv'), encoding='utf-8', errors='replace') as f:
        for line in f:
            ea, name, size, _ = line.split('\t')
            if size != '-1':
                out[re.sub(r'\?$', '', name)] = int(ea, 16)
    return out


class Original:
    """the running game, with the routines the engine passes on to its host stubbed"""

    def __init__(self, kept=(), extra=()):
        """kept: services to leave in place, which the engine handles itself"""
        game = self.game = boot()
        m = game.m
        self.objects, self.regions = layout(game)
        self.printed = game.capture()
        self.log, self.unstubbed = [], []
        names = self.names = symbols()
        with open(os.path.join(ROOT, 'src', 'hoboken', 'logic', 'services.inc'), encoding='utf-8') as f:
            services = re.findall(r'_host\.service\("(\w+)"', f.read())
        for name in services + list(extra):
            if name not in INTERNAL and name not in kept:
                self.stub(name, names)
        self.moved = (m.ea(0x10000) >> 4) - 0x1000
        self.start = game.snapshot()
        self.state = state_of(game, self.objects, self.regions)

    def entry(self, name):
        """where to call a routine: its resident stub if it has one"""
        for label in ('thunk_' + name, 'j_' + name, name):
            if label in self.names:
                return self.names[label]
        return int(name[4:], 16)

    def stub(self, name, names):
        game, m = self.game, self.game.m
        short = re.match(r'^sub_([0-9A-F]+)$', name)
        address = int(short.group(1), 16) if short else names.get(name)
        if address is None or (address >= OVERLAYS and address not in game.stubs):
            self.unstubbed.append(name)
            return
        ea = m.ea(game.stubs[address] if address >= OVERLAYS else address)
        m.write(ea, b'\xCB')                                      # retf

        def hook(machine):
            stack = machine.get('ss') * 16 + machine.get('sp')
            self.log.append((name, [machine.word(stack + 4 + 2 * i) for i in range(12)]))
            machine.set(ax=0, dx=0)

        m.hook(ea, hook)
        m.uc.ctl_remove_cache(ea, ea + 16)


def main():
    program = os.path.join(sys.argv[1], 'hoboken_logic')
    only = None
    args = sys.argv[2:]
    if '--object' in args:
        at = args.index('--object')
        only = int(args[at + 1])
        del args[at:at + 2]
    per_object = int(args[0]) if args else 8
    rng = random.Random(1)
    original = Original()
    game, m, objects, regions, state = original.game, original.game.m, original.objects, original.regions, original.state

    rows = table('objects.tsv')
    handlers = {}
    for row in table('handlers.tsv'):
        handlers[int(row[0])] = int(row[2], 0)
    with_handler = [(int(r[0]), int(r[8])) for r in rows if r[8] and int(r[8])]
    if only:
        with_handler = [x for x in with_handler if x[0] == only]
    verbs = [int(row[0]) for row in table('verb_handlers.tsv')]
    rooms = [i for i, (kind, _, _) in enumerate(objects, 1) if kind == 1]
    player_room = game.call('object_get_location', PLAYER)[0]

    cases = []
    for obj, index in with_handler:
        likely = verbs_in(game, handlers[index]) or verbs
        for n in range(per_object):
            phase = rng.choice(PHASES)
            verb = rng.choice(likely) if rng.random() < 0.8 else rng.choice(verbs)
            other = rng.randrange(1, len(objects) + 1)
            direct, indirect = (obj, other) if phase != 4 else (other, obj)
            room = obj if obj in rooms else rng.choice([player_room, rng.choice(rooms)])
            poke = dict(zip(COMMAND, (verb, direct, indirect, rng.choice([0, 0, 5]), 0)))
            poke.update({ROOM: room, SELECTED: PLAYER, ACTING: PLAYER, SEED: rng.randrange(0x10000), SEED + 2: 0})
            poke.update((a, m.word(game.data(a))) for a in RUNTIME)
            cases.append(('handler', obj, phase, poke))
    exits = [] if only else [int(row[0]) for row in table('exit_functions.tsv')]
    for number in exits:
        for n in range(per_object):
            room = rng.choice(rooms)
            poke = dict(zip(COMMAND, (rng.choice(verbs), 0, 0, 0, 0)))
            poke.update({ROOM: room, SELECTED: PLAYER, ACTING: PLAYER, SEED: rng.randrange(0x10000), SEED + 2: 0})
            poke.update((a, m.word(game.data(a))) for a in RUNTIME)
            cases.append(('exit', number, 15 if n % 2 else rng.choice(PHASES), poke))

    things = [i for i, (kind, _, _) in enumerate(objects, 1) if kind not in (1, 6)]
    heroes = [i for i, (kind, _, _) in enumerate(objects, 1) if kind == 6]
    for name, count in ([] if only else sorted(ROUTINES.items())):
        for n in range(count):
            room, item = rng.choice(rooms), rng.choice(things)
            poke = dict(zip(COMMAND, (rng.choice(verbs), item, rng.choice([0, rng.choice(things)]), 7, 0)))
            poke.update({ROOM: room, SELECTED: PLAYER, ACTING: rng.choice([PLAYER] + heroes), SEED: rng.randrange(0x10000), SEED + 2: 0})
            poke.update((a, m.word(game.data(a))) for a in RUNTIME)
            args = (0, 0, 0)
            if name in ('sub_5283E', 'cmdAttach'):
                args = (rng.choice(things), 0, 0)
            elif name == 'sub_50B06':
                args = (room if n % 2 else rng.choice([0x40, 0x49, 0x4B, 0x4C, 0x4D, 0x58, 0x6E, 0x6F, 0x71]), 0, 0)
            elif name == 'sub_537EC':
                args = (rng.choice(rooms), rng.randrange(1, 55), rng.choice([0, 0, 2, 3]))
            elif name == 'advance_time':
                args = (rng.randrange(2), rng.choice([0, 1, 1, 2, 5, 12, 40]), 0)
                queued = rng.sample(range(1, 9), rng.randrange(0, 6))
                poke.update({EVENTS: len(queued), EVENT_AT: 0, SKIP_TIME: 0, ASK: rng.randrange(2), STEP: rng.choice([1, 1, 1, 3, 8])})
                for i, event in enumerate(queued):
                    poke[QUEUE + 4 * i] = event
                    poke[QUEUE + 4 * i + 2] = rng.choice([0, 1, 2, 3, 6, 30, 0xFFFF])
            cases.append(('call', name, args, poke))

    commands = []
    for kind, number, phase, poke in cases:
        commands.append('reset')
        commands += ['poke %d %d' % kv for kv in poke.items()]
        if kind == 'call':
            commands.append('call %s %d %d %d' % ((number,) + phase))
        else:
            commands.append('%s %d %d' % (kind, number, phase))
    records, run = engine(program, state, commands)

    differ, missing, skipped, compared = [], collections.Counter(), [], 0
    if len(records) != len(cases):
        differ.append(('the engine stopped', cases[len(records)], run.returncode))
    for (kind, number, phase, poke), want in zip(cases, records):
        obj = number if kind == 'handler' else 'exit %d' % number if kind == 'exit' else number
        if want['missing']:
            missing.update(want['missing'])
            continue
        unchecked = [name for name, _ in want['events'] if name in original.unstubbed]
        if unchecked:
            missing.update('(wants %s)' % name for name in unchecked)
            continue
        game.restore(original.start)
        for address, value in poke.items():
            m.put_word(game.data(address), value)
        del original.log[:]
        del original.printed[:]
        try:
            if kind == 'call':
                args = phase[:{'sub_537EC': 3, 'advance_time': 2, 'sub_5283E': 1, 'cmdAttach': 1, 'sub_50B06': 1, 'sub_14E46': 1}.get(number, 0)]
                result = game.call(hex(original.entry(number)), *args, limit=300)[0]
            else:
                result = game.call('call_%s' % ('object_handler' if kind == 'handler' else 'exit_function'), number, phase,
                                   limit=300)[0]
        except Exception as e:          # it waits for the player, or crashes
            skipped.append((obj, phase, type(e).__name__))
            if not isinstance(e, RuntimeError):          # a crash leaves the emulator unusable
                original = Original()
                game, m = original.game, original.game.m
            continue
        # a call that stays inside one overlay goes straight to the routine, past the stub on its entry point
        called = {name for name, _ in original.log}
        inside = [name for name, _ in want['events'] if name == 'run_command' and name not in called]
        if inside:
            missing.update(['(calls run_command within its overlay)'])
            continue
        compared += 1
        after = state_of(game, objects, regions)
        changes = {n: after[n] for n in range(len(after)) if after[n] != state[n]}
        events, wanted = arguments(original.log, want['events'], original.moved)
        buffer_at = m.word(game.data(0xA6142)) * 16 + 0x391A
        buffer = m.read(buffer_at, 2000).split(b'\0')[0]
        what = []
        if result != want['result'] and number not in NO_RESULT:
            what.append(('result', result, want['result']))
        if len(original.log) != len(want['events']) or events != wanted:
            what.append(('calls', [(n, w[:4]) for n, w in original.log][:6], want['events'][:6]))
        if b''.join(original.printed) != want['text']:
            what.append(('text', b''.join(original.printed)[:160], want['text'][:160]))
        if buffer != want['buffer']:
            what.append(('buffer', buffer[:100], want['buffer'][:100]))
        if changes != want['changes']:
            d = sorted(k for k in set(changes) | set(want['changes']) if changes.get(k) != want['changes'].get(k))
            what.append(('state', [(k, changes.get(k), want['changes'].get(k)) for k in d[:5]]))
        if what:
            differ.append((obj, phase, poke[COMMAND[0]], what))

    objects_differing = {d[0] for d in differ}
    print('%-4s %d runs compared, %d differ (%d routines)' %
          ('ok' if compared and not differ else 'FAIL', compared, len(differ), len(objects_differing)))
    for d in differ[:int(os.environ.get('SHOW', 6))]:
        print('    ', d)
    if skipped:
        print('     %d not compared: the original did not return, e.g. %s' % (len(skipped), skipped[:4]))
    if missing:
        print('     not translated, so not compared:', dict(missing))
    if original.unstubbed:
        print('     services that could not be stubbed:', original.unstubbed)
    with open(os.path.join(ROOT, 'gen', 'differences.txt'), 'w') as f:
        for d in differ:
            f.write('%r\n' % (d,))
    sys.exit(1 if differ else 0)


if __name__ == '__main__':
    main()
