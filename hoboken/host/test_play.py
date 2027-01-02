"""
Compares whole turns of src/hoboken/game.cpp with the original's:

    python host/test_play.py <build> [count]      # from hoboken/

In random rooms, with the player moved there, a command about things at hand is given
to both. Only the screen, sound and input routines are stubbed in the original: the
handlers, the default verbs, movement and the end of the turn all run. The text, the
message buffer, the changes to the saved state and the routines reached must be the
same.

Needs gen/symbols.tsv, like test_logic.py. Exits non-zero on any difference.
"""
import collections
import os
import random
import sys

sys.dont_write_bytecode = True
from game import ROOT
from test_host import table
from test_engine import state_of
from test_logic import Original, arguments, engine, PLAYER, SEED, RUNTIME

COMMAND_GIVEN = (0x48970, 0x489C0, 0x489BE)          # verb, direct and indirect object, as execute_command finds them
ROOM, WALK = 0xA0610, 0x4E
# routines of the original that the engine has its own translation of
# what execute_command does to the screen before the command
PRELUDE = ['sub_50842', 'show_background'] + ['Windows_ReserveRegions'] * 3
EXTRA = ('set_room_music',)      # asked of the front end when a room is entered
KEPT = ('run_command', 'advance_time', 'go_to_room', 'move_direction', 'room_exit_mask', 'exec_word_handler')


def watch_time(original, ended):
    """notes in ended how much had been asked of the screen when execute_command was done with passing time"""
    game, m, returns = original.game, original.game.m, set()

    def passing_time(machine):
        stack = machine.get('ss') * 16 + machine.get('sp')
        back = machine.word(stack + 2) * 16 + machine.word(stack)
        if back not in returns:
            returns.add(back)
            machine.hook(back, lambda _: ended.append(len(original.log)))
            machine.uc.ctl_flush_tb()       # or code already run would not see the new hook

    address = original.names['thunk_advance_time']
    m.hook(m.ea(game.stubs.get(address, address)), passing_time)


def main():
    program = os.path.join(sys.argv[1], 'hoboken_logic')
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 2000
    rng = random.Random(int(os.environ.get('SEED', 1)))
    original = Original(KEPT, EXTRA)
    game, m = original.game, original.game.m
    objects, regions, state = original.objects, original.regions, original.state

    rows = table('objects.tsv')
    verbs = [int(row[0]) for row in table('verb_handlers.tsv')]
    rooms = [i for i, (kind, _, _) in enumerate(objects, 1) if kind == 1]
    contents = collections.defaultdict(list)
    for row in rows:
        if row[5] and int(row[5]):
            contents[int(row[5])].append(int(row[0]))

    def at_hand(room):
        found, queue = [], [room, PLAYER]
        while queue:
            for inner in contents[queue.pop()]:
                found.append(inner)
                queue.append(inner)
        return found or [room]

    ended = []
    watch_time(original, ended)

    cases = []
    for _ in range(count):
        room = rng.choice(rooms)
        things = at_hand(room)

        def thing():
            return rng.choice(things) if rng.random() < 0.9 else rng.randrange(1, len(objects) + 1)

        if rng.random() < 0.15:
            command = (WALK, rng.randrange(1, 11), 0)
        else:
            command = (rng.choice(verbs), thing(), thing() if rng.random() < 0.25 else 0)
        poke = {SEED: rng.randrange(0x10000), SEED + 2: 0}
        poke.update((a, m.word(game.data(a))) for a in RUNTIME)
        cases.append((room, command, poke))

    commands = []
    for room, command, poke in cases:
        commands += ['reset', 'move %d %d' % (PLAYER, room), 'poke %d %d' % (ROOM, room)]
        commands += ['poke %d %d' % kv for kv in poke.items()]
        commands.append('turn %d %d %d' % command)
    records, run = engine(program, state, commands)

    differ, left_out, compared = [], collections.Counter(), 0
    if len(records) != len(cases):
        differ.append(('the engine stopped', cases[len(records)], run.returncode))
    for (room, command, poke), want in zip(cases, records):
        if want['missing']:
            left_out.update(set(want['missing']))
            continue
        game.restore(original.start)
        try:
            game.call('object_move', PLAYER, room, 0)
            m.put_word(game.data(ROOM), room)
            for address, value in list(poke.items()) + list(zip(COMMAND_GIVEN, command)):
                m.put_word(game.data(address), value)
            del original.log[:]
            del ended[:]
            del original.printed[:]
            game.call('execute_command', limit=1000)
        except Exception as e:          # it waits for the player, or crashes
            left_out['the original did not return'] += 1
            if not isinstance(e, RuntimeError):
                original = Original(KEPT, EXTRA)
                game, m = original.game, original.game.m
                watch_time(original, ended)
            continue
        compared += 1
        after = state_of(game, objects, regions)
        changes = {n: after[n] for n in range(len(after)) if after[n] != state[n]}
        # what follows the end of the turn is the original redrawing the screen
        log = original.log
        if [name for name, _ in log[:len(PRELUDE)]] == PRELUDE:
            log = log[len(PRELUDE):]
        # ... and after time has passed
        log = log[:ended[-1] - len(original.log)] if ended and ended[-1] < len(original.log) else log
        events, wanted = arguments(log, want['events'], original.moved)
        buffer = m.read(m.word(game.data(0xA6142)) * 16 + 0x391A, 2000).split(b'\0')[0]
        what = []
        if len(log) != len(want['events']) or events != wanted:
            ours, theirs = [n for n, _ in want['events']], [n for n, _ in log]
            what.append(('calls', theirs, ours) if theirs != ours else
                        ('arguments', [x for x in zip(events, wanted) if x[0] != x[1]][:3]))
        if b''.join(original.printed) != want['text']:
            what.append(('text', b''.join(original.printed)[:200], want['text'][:200]))
        if buffer != want['buffer']:
            what.append(('buffer', buffer[:100], want['buffer'][:100]))
        if changes != want['changes']:
            d = sorted(k for k in set(changes) | set(want['changes']) if changes.get(k) != want['changes'].get(k))
            what.append(('state', [(k, changes.get(k), want['changes'].get(k)) for k in d[:5]]))
        if what:
            differ.append((room, command, what))

    print('%-4s %d turns compared, %d differ' % ('ok' if compared and not differ else 'FAIL', compared, len(differ)))
    for d in differ[:int(os.environ.get('SHOW', 6))]:
        print('    ', d)
    if left_out:
        print('     not compared:', dict(left_out))
    with open(os.path.join(ROOT, 'gen', 'play_differences.txt'), 'w') as f:
        for d in differ:
            f.write('%r\n' % (d,))
    sys.exit(1 if differ else 0)


if __name__ == '__main__':
    main()
