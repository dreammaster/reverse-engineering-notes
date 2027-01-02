"""
Compares the names and listings of src/ with the original's:

    python host/test_names.py <build>        # from hoboken/, build as in test_engine.py

In several shuffled worlds (objects moved, attributes and heroes changed) the engine
and the original name every object in various forms and list what everything holds.
The text and the resulting state must be the same.

Exits non-zero on any difference.
"""
import os
import random
import sys

sys.dont_write_bytecode = True
from game import ROOT
from test_host import boot
from test_engine import layout, state_of, run_engine, random_commands, ORIGINAL, LISTS

SELECTED = 0xA0618
VARIABLES = {0xA1E3A: (0, 1), 0xA1E3D: (0, 1), 0xA1276: (0, 1), 0xA1277: (0, 1)}
AMOUNT, AMOUNTS = 0xA1E0C, (30000, 3000, 300, 30, 7)
PLAYER = 356
VERBS = ('are', 'is', 'have', 'were', 'do', 'go', 'carry', 'fly', 'miss', 'buzz', 'push', 'watch', 'seem',
         'look here', 'you do')
FLAGS = (1, 2, 3, 4, 5, 6, 7, 0x11, 0x12, 0x13, 0x14, 0x22, 0x33, 0x40, 0x50, 0x42, 0x52, 0x54, 0x92, 0xD2)
WORDS = 0x700                  # free low memory: where verbs are put for the original


def engine(program, state, commands):
    out, saved = run_engine(program, state, commands, [os.path.join(ROOT, 'game')])
    groups, text, scene = [], b'', False
    for line in out.splitlines():
        if line.startswith('= '):
            groups.append((text, int(line[2:]), scene))
            text, scene = b'', False
        elif line.startswith('t '):
            text = bytes.fromhex(line[2:])
        elif line.startswith('scene '):
            scene = True
    return groups, saved


def main():
    program = os.path.join(sys.argv[1], 'hoboken_turn')
    rng = random.Random(1)
    game = boot()
    m = game.m
    objects, regions = layout(game)
    pieces = game.capture()
    start = game.snapshot()
    rooms = [i for i, (kind, _, _) in enumerate(objects, 1) if kind == 1]
    heroes = [i for i, (kind, _, _) in enumerate(objects, 1) if kind == 6]
    holders = [i for i, (kind, _, _) in enumerate(objects, 1) if LISTS[kind]]
    totals = {'names': [0, []], 'listings': [0, []], 'states': [0, []]}
    scenes = 0

    for world in range(6):
        game.restore(start)
        actor = PLAYER
        if world:
            for command in random_commands(objects, rng, 600):
                game.call(ORIGINAL[command[0]], *command[1:])
            actor = rng.choice(heroes)
            m.put_word(game.data(SELECTED), actor)
            for address, values in VARIABLES.items():
                m.write(game.data(address), bytes([rng.choice(values)]))
            m.put_word(game.data(AMOUNT), rng.choice(AMOUNTS))
        here = game.snapshot()
        state = state_of(game, objects, regions)

        # names
        cases = [(rng.choice(FLAGS), i, rng.choice(VERBS)) for i in range(1, len(objects) + 1)]
        commands = ['actor %d' % actor] + ['name %d %d %s' % (f, i, v) for f, i, v in cases]
        # the tool reads a verb as one word
        cases = [(f, i, v.split()[0]) for f, i, v in cases]
        expected, saved = engine(program, state, commands)
        for (flags, obj, verb), (text, _, _) in zip(cases, expected):
            m.write(WORDS, verb.encode() + b'\0')
            del pieces[:]
            offset, segment = game.call('print_obj?', flags, obj, WORDS, 0)
            got = b''.join(pieces) if flags & 0x80 else game.string_at(segment, offset)
            totals['names'][0] += 1
            if got != text:
                totals['names'][1].append((flags, obj, verb, got, text))
        after = state_of(game, objects, regions)
        totals['states'][0] += 1
        if after != saved:
            totals['states'][1].append((world, 'names', [n for n in range(len(after)) if after[n] != saved[n]][:5]))

        # listings
        chosen = holders if world == 0 else rng.sample(holders, 60) + rng.sample(rooms, 20)
        for obj in chosen:
            within, all_ = (1, 1) if rng.random() < 0.7 else (rng.randrange(2), rng.randrange(2))
            game.restore(here)
            expected, saved = engine(program, state, ['actor %d' % actor, 'list %d %d %d' % (obj, within, all_)])
            text, count, scene = expected[0]
            if scene:
                scenes += 1
                continue
            del pieces[:]
            result = game.call('0x133f4', obj, within, all_)[0]
            got = b''.join(pieces)
            totals['listings'][0] += 1
            if got != text or result != count:
                totals['listings'][1].append((world, obj, within, all_, result, count, got, text))
            after = state_of(game, objects, regions)
            totals['states'][0] += 1
            if after != saved:
                totals['states'][1].append((world, obj, [n for n in range(len(after)) if after[n] != saved[n]][:5]))

    failures = 0
    for what, (total, differ) in totals.items():
        ok = total and not differ
        failures += not ok
        print('%-4s %d %s compared, %d differ' % ('ok' if ok else 'FAIL', total, what, len(differ)))
        for d in differ[:4]:
            print('    ', d)
    if scenes:
        print('     (%d listings would play a scripted scene and were not compared)' % scenes)
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
