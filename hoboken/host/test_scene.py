"""
Compares the layers of room pictures (src/hoboken/scene.cpp) with the ones the
original loads:

    python host/test_scene.py <build> [worlds]      # from hoboken/

In worlds with objects moved at random, every room's picture is set up in both.

Needs gen/symbols.tsv, like test_logic.py. Exits non-zero on any difference.
"""
import collections
import os
import random
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from game import ROOT
from test_logic import Original, PLAYER

ROOM, RELOAD = 0xA0610, 0x4896A        # the current room; set to have every layer loaded anew
DRAW = 0x16                            # the phase of a room's handler that sets up its picture


def main():
    program = os.path.join(sys.argv[1], 'hoboken_logic')
    worlds = int(sys.argv[2]) if len(sys.argv) > 2 else 6
    rng = random.Random(int(os.environ.get('SEED', 1)))
    original = Original(kept=('setup_pic_regions', 'disable_pic_regions'))
    game, m, state = original.game, original.game.m, original.state

    loaded = []
    address = original.names['load_pic_in']
    m.hook(m.ea(game.stubs.get(address, address)), lambda mm: loaded.append(mm.word(mm.get('ss') * 16 + mm.get('sp') + 8)))
    original.start = game.snapshot()

    rooms = [i for i, (kind, _, _) in enumerate(original.objects, 1) if kind == 1]
    things = [i for i, (kind, _, _) in enumerate(original.objects, 1) if kind != 1]
    cases = []
    for world in range(worlds):
        # the first world as it is
        moves = [(rng.choice(things), rng.choice([0, 2, PLAYER, rng.choice(rooms), rng.choice(things)]))
                 for _ in range(world and rng.randrange(20, 300))]
        moves = [(a, b) for a, b in moves if a != b]
        for room in rooms:
            cases.append((world, room, moves))
    commands = []
    for world, room, moves in cases:
        commands.append('reset')
        commands += ['move %d %d' % move for move in moves]
        commands += ['poke %d %d' % (ROOM, room), 'handler %d %d' % (room, DRAW)]
    with tempfile.TemporaryDirectory() as folder:
        source = os.path.join(folder, 'in.sav')
        with open(source, 'wb') as f:
            f.write(state)
        run = subprocess.run([program, os.path.join(ROOT, 'game'), source], input='\n'.join(commands) + '\n',
                             capture_output=True, text=True, timeout=600)
    ours, current = [], []
    for line in run.stdout.splitlines():
        if line == 'p' or line.startswith('p '):
            current += [int(x) for x in line.split()[1:]]
        elif line.startswith('='):
            ours.append(current)
            current = []

    differ, left_out, compared, layered = [], collections.Counter(), 0, 0
    if len(ours) != len(cases):
        differ.append(('the engine stopped', cases[len(ours)][:2], run.returncode))
    at = None
    for (world, room, moves), want in zip(cases, ours):
        if at != world:
            game.restore(original.start)
            for a, b in moves:
                game.call('object_move', a, b, 0)
            moved, at = game.snapshot(), world
        game.restore(moved)
        try:
            m.put_word(game.data(ROOM), room)
            m.put_word(game.data(RELOAD), 1)
            del loaded[:]
            game.call('call_object_handler', room, DRAW, limit=300)
        except Exception as e:
            left_out['the original did not return (%s)' % type(e).__name__] += 1
            continue
        compared += 1
        layered += len(loaded) > 1
        if loaded != want:
            differ.append((world, room, loaded, want))

    print('%-4s %d room pictures compared (%d of several layers), %d differ' % (
        'ok' if compared and not differ else 'FAIL', compared, layered, len(differ)))
    for d in differ[:int(os.environ.get('SHOW', 6))]:
        print('    ', d)
    if left_out:
        print('     not compared:', dict(left_out))
    sys.exit(1 if differ else 0)


if __name__ == '__main__':
    main()
