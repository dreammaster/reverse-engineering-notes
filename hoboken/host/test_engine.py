"""
Compares the engine in src/ with the original running in the host:

    cmake -S src -B <build> -G "MinGW Makefiles"; cmake --build <build>
    python host/test_engine.py <build>          # from hoboken/

1. the engine loads the running game's state and writes it back unchanged;
2. its accessors answer as the original's do, for every object;
3. after the same random moves and attribute changes in both, every object record is
   the same.

Exits non-zero on any difference.
"""
import os
import random
import struct
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from test_host import boot

OBJECT_TABLE = 0xA5CC6       # segment variables and counts, as in reversing/analysis
REGION_TABLE = 0xA5E2A
REGION_COUNT = 0xA0666
MOVABLE = (2, 3, 5, 6, 8)    # types that have a location


def layout(game):
    """(type, address, size) of every object record, and (address, size) of the saved regions, in the running game"""
    m = game.m
    table = m.word(game.data(OBJECT_TABLE)) * 16
    sizes = {}
    objects = []
    with open(os.path.join(os.path.dirname(__file__), '..', 'reversing', 'analysis', 'objects.tsv'), encoding='utf-8') as f:
        for row in f.read().splitlines()[1:]:
            fields = row.split('\t')
            sizes[int(fields[1])] = len(fields[12]) // 2
    for i in range(1, game.image.object_count + 1):
        entry = table + 0xEE + 6 * i
        kind = m.read(entry, 1)[0]
        objects.append((kind, m.word(entry + 4) * 16 + m.word(entry + 2), sizes[kind]))
    table = m.word(game.data(REGION_TABLE)) * 16 + 0x30C
    regions = [(m.word(table + 6 * i + 2) * 16 + m.word(table + 6 * i), m.word(table + 6 * i + 4))
               for i in range(m.word(game.data(REGION_COUNT)))]
    return objects, regions


def state_of(game, objects, regions):
    records = b''.join(bytes(game.m.read(a, n)) for _, a, n in objects)
    saved = b''.join(bytes(game.m.read(a, n)) for a, n in regions)
    return bytes(32) + records + saved + bytes(8)


def run_engine(program, state, commands, options=()):
    with tempfile.TemporaryDirectory() as folder:
        source, result = os.path.join(folder, 'in.sav'), os.path.join(folder, 'out.sav')
        with open(source, 'wb') as f:
            f.write(state)
        out = subprocess.run([program] + list(options) + [source], input='\n'.join(commands + ['save ' + result]) + '\n',
                             capture_output=True, text=True, check=True).stdout
        with open(result, 'rb') as f:
            return out, f.read()


def original_query(game, objects):
    lines = []
    for i, (kind, _, _) in enumerate(objects, 1):
        call = lambda name, *args: game.call(name, i, *args)[0]
        heads = [call('object_get_list_head', k) for k in range(LISTS[kind])]
        row = [i, call('object_get_location'), call('object_get_slot') & 0xFF, call('object_get_next'),
               call('object_get_default_verb'), call('object_get_handler_index')] + heads + [0] * (3 - len(heads))
        lines.append(row)
    return lines


LISTS = {1: 1, 2: 2, 3: 0, 4: 0, 5: 3, 6: 3, 7: 0, 8: 0}


def random_commands(objects, rng, count):
    parents = [(i, k) for i, (kind, _, _) in enumerate(objects, 1) for k in range(LISTS[kind])]
    movable = [i for i, (kind, _, _) in enumerate(objects, 1) if kind in MOVABLE]
    busy = rng.sample(movable, 40)          # move the same few often, so lists get long
    commands = []
    for _ in range(count):
        pick = rng.random()
        if pick < 0.6:
            what = rng.choice(busy)
            parent, slot = rng.choice(parents[:12] + [(0, 0)]) if pick < 0.4 else rng.choice(parents)
            if parent != what:
                commands.append(('move', what, parent, slot))
        else:
            commands.append(('set' if pick < 0.8 else 'clear', rng.randrange(1, len(objects) + 1), rng.randrange(1, 56)))
    return commands


ORIGINAL = {'move': 'object_move', 'set': 'object_set_attr', 'clear': 'object_clear_attr'}


def main():
    program = os.path.join(sys.argv[1], 'hoboken_model')
    game = boot()
    objects, regions = layout(game)
    state = state_of(game, objects, regions)
    rng = random.Random(1)
    failures = 0

    def check(ok, what):
        nonlocal failures
        print('%-4s %s' % ('ok' if ok else 'FAIL', what))
        failures += not ok

    out, saved = run_engine(program, state, ['query'])
    check(saved == state, 'state of %d bytes loads and saves unchanged' % len(state))

    engine = [[int(v) for v in line.split()] for line in out.splitlines()]
    original = original_query(game, objects)
    differ = [(o, e[:9]) for o, e in zip(original, engine) if o != e[:9]]
    check(not differ and len(engine) == len(objects),
          'location, slot, next, verb, handler and lists of %d objects %s' % (len(engine), differ[:3]))
    pairs = [(rng.randrange(1, len(objects) + 1), rng.randrange(1, 56)) for _ in range(1500)]
    pairs += [(line[0], a) for line in engine for a in line[9:]]
    differ = [(i, a) for i, a in pairs if bool(game.call('object_has_attr', i, a)[0]) != (a in engine[i - 1][9:])]
    check(not differ, '%d attribute tests %s' % (len(pairs), differ[:5]))

    commands = random_commands(objects, rng, 4000)
    for command in commands:
        game.call(ORIGINAL[command[0]], *command[1:])
    after = state_of(game, objects, regions)
    _, saved = run_engine(program, state, [' '.join(map(str, c)) for c in commands])
    changed = sum(x != y for x, y in zip(state, after))
    differ = [n for n in range(len(after)) if saved[n] != after[n]]
    check(len(saved) == len(after) and not differ,
          '%d moves and attribute changes: %d bytes changed, %d differ %s' % (len(commands), changed, len(differ), differ[:5]))
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
