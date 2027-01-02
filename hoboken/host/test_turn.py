"""
Compares the turn code in src/ with the original:

    python host/test_turn.py <build>        # from hoboken/, build as in test_engine.py

What is not translated (object handlers, exit functions, default verbs) is replaced in
the original by stubs that note the request and answer what the test says, so the
order of the requests can be compared.

Exits non-zero on any difference.
"""
import os
import random
import subprocess
import sys

sys.dont_write_bytecode = True
from test_host import boot, table
from test_engine import layout, state_of, run_engine

VERB_VAR, DIRECT_VAR, INDIRECT_VAR = 0x48970, 0x489C0, 0x489BE    # the command being given
ROOM, SELECTED, ACTING, DIRECTION = 0xA0610, 0xA0618, 0xA0612, 0x4DA4F
TURNS, SILENT, TAKE_ALONG = 0xA0614, 0xA1016, 0xA1017
SHORT, PARTY, PARTY_MOVES = 0xA1280, 0x9E5C4, 0x9E5BC
PLAYER, WALK = 356, 0x4E
SPECIAL_VERBS = (0x12, 0x1A, 0x2F)


class Stubs:
    """replaces functions of the original: each notes its arguments and returns the
    scripted answer"""

    def __init__(self, game):
        self.game = game
        self.log, self.answers, self.asked = [], (0, 0), 0

    def replace(self, ea, label, arguments, answers=True, overlay=False):
        m = self.game.m
        if overlay:
            ea = self.game.stubs[ea]      # the resident call stub of an overlay function
        ea = m.ea(ea)
        m.write(ea, b'\xCB')                      # retf; the hook sets the answer in AX

        def hook(machine):
            stack = machine.get('ss') * 16 + machine.get('sp')
            self.log.append(' '.join([label] + [str(machine.word(stack + 4 + 2 * i))
                                                for i in range(arguments)]))
            if label == 's' and machine.word(stack + 4) not in SPECIAL_VERBS:
                self.log.pop()
                machine.set(ax=0)
            elif answers:
                self.asked += 1
                machine.set(ax=self.answers[1] if self.asked == self.answers[0] else 0)

        m.hook(ea, hook)
        m.uc.ctl_remove_cache(ea, ea + 16)

    def start(self, answers=(0, 0)):
        self.log = []
        self.answers, self.asked = answers, 0


def engine(program, state, commands):
    """the engine's output as one list of lines per "=" answer, and its state after"""
    out, saved = run_engine(program, state, commands)
    groups, current = [], []
    for line in out.splitlines():
        if line.startswith('= '):
            groups.append((current, int(line[2:])))
            current = []
        else:
            current.append(line)
    return groups, saved


def main():
    program = os.path.join(sys.argv[1], 'hoboken_turn')
    rng = random.Random(1)
    game = boot()
    m = game.m
    objects, regions = layout(game)
    failures = 0

    def check(differ, total, what):
        nonlocal failures
        ok = total and not differ
        failures += not ok
        print('%-4s %d %s, %d differ %s' % ('ok' if ok else 'FAIL', total, what, len(differ), differ[:2]))

    def put(address, value):
        m.put_word(game.data(address), value)

    def put_byte(address, value):
        m.write(game.data(address), bytes([value]))

    game.mute()
    start = game.snapshot()
    state = state_of(game, objects, regions)

    # the default verbs that only print a message
    verbs = [int(row[0]) for row in table('verb_handlers.tsv')]
    groups, _ = engine(program, state, ['message %d' % v for v in verbs])
    differ, total = [], 0
    for verb, (_, message) in zip(verbs, groups):
        if not message:
            continue
        game.restore(start)
        del game.written[:]
        result = game.call('exec_word_handler', verb)[0]
        total += 1
        if result != 1 or game.written != [game.message(message & 0xFFFF, message >> 16)]:
            differ.append((verb, result))
    check(differ, total, 'default verbs that print one message')

    stubs = Stubs(game)
    stubs.replace(game.names['call_object_handler'], 'h', 2)
    stubs.replace(game.names['call_exit_function'], 'x', 2)
    stubs.replace(game.names['special_verb'], 's', 1, overlay=True)
    stubs.replace(game.names['exec_word_handler'], 'd', 1, overlay=True)
    stubs.replace(game.names['advance_time?'], 'time', 2, answers=False, overlay=True)
    start = game.snapshot()

    rooms = [i for i, (kind, _, _) in enumerate(objects, 1) if kind == 1]
    heroes = [i for i, (kind, _, _) in enumerate(objects, 1) if kind == 6]

    def thing():
        return 0 if rng.random() < 0.25 else rng.randrange(1, len(objects) + 1)

    def situation():
        room, selected = rng.choice(rooms), rng.choice(heroes + [PLAYER] * 5)
        return room, selected, selected if rng.random() < 0.7 else rng.choice(heroes)

    def answers():
        return (0, 0) if rng.random() < 0.4 else (rng.randrange(1, 10), rng.randrange(1, 3))

    # who is asked about a command
    cases = []
    for _ in range(600):
        verb = rng.choice(verbs + [0x12, 0x1A, 0x2F] * 10)
        cases.append((situation(), (verb, thing(), thing()), answers()))
    commands = []
    for (room, selected, acting), command, answer in cases:
        commands += ['room %d' % room, 'actor %d' % selected, 'as %d' % acting, 'answer %d %d' % answer,
                     'run %d %d %d' % command]
    expected, _ = engine(program, state, commands)
    differ = []
    for case, want in zip(cases, expected):
        (room, selected, acting), command, answer = case
        game.restore(start)
        put(ROOM, room)
        put(SELECTED, selected)
        put(ACTING, acting)
        stubs.start(answer)
        result = game.call('run_command', *command)[0]
        if (stubs.log, result) != want:
            differ.append((case, (stubs.log, result), want))
    check(differ, len(expected), 'commands dispatched')

    # a whole turn
    cases = []
    for _ in range(100):
        verb = rng.choice(verbs + [WALK] * 10)
        direct = rng.randrange(1, 11) if verb == WALK else thing()
        cases.append((situation(), (verb, direct, thing()), answers()))
    differ = []
    turns = m.word(game.data(TURNS))
    for case in cases:
        (room, selected, _), (verb, direct, indirect), answer = case
        want, saved = engine(program, state, ['room %d' % room, 'actor %d' % selected, 'answer %d %d' % answer,
                                              'execute %d %d %d' % (verb, direct, indirect)])
        game.restore(start)
        put(ROOM, room)
        put(SELECTED, selected)
        put(VERB_VAR, verb)
        put(DIRECT_VAR, direct)
        put(INDIRECT_VAR, indirect)
        stubs.start(answer)
        game.call('execute_command', limit=20000)
        counted = (m.word(game.data(TURNS)) - turns) & 0xFFFF
        # what follows the end of the turn is the original redrawing the screen
        logged = stubs.log[:len(want[0][0])]
        if logged != want[0][0] or counted != 1:
            differ.append((case, logged, want[0][0], counted))
    check(differ, len(cases), 'whole turns')

    # movement: every room and direction
    game.restore(start)
    stubs.start()
    game.call('go_to_room', rooms[1])           # loads the overlay move_direction is in
    moving = game.snapshot()
    cases = []
    for room in rooms:
        for direction in range(1, 11):
            phase = 15 if rng.random() < 0.8 else 1
            value = rng.choice([0, rng.choice(rooms), 9999])
            cases.append((room, direction, phase, value))
    commands = []
    for room, direction, phase, value in cases:
        commands += ['room %d' % room, 'answer 1 %d' % value, 'walk %d %d' % (direction, phase)]
    expected, _ = engine(program, state, commands)
    differ = []
    for case, want in zip(cases, expected):
        room, direction, phase, value = case
        game.restore(moving)
        put(ROOM, room)
        stubs.start((1, value))
        del game.written[:]
        result = game.call('move_direction', direction, phase, near='go_to_room')[0]
        got = (stubs.log + ['cannot'] * len(game.written), result)
        if got != want:
            differ.append((case, got, want))
    check(differ, len(cases), 'moves tried')

    # the directions offered
    cases = [(room, rng.randrange(1, 4), rng.choice([0, rng.choice(rooms), 9999])) for room in rooms]
    commands = []
    for room, n, value in cases:
        commands += ['room %d' % room, 'answer %d %d' % (n, value), 'mask']
    expected, _ = engine(program, state, commands)
    differ = []
    for case, want in zip(cases, expected):
        room, n, value = case
        game.restore(start)
        put(ROOM, room)
        stubs.start((n, value))
        result = game.call('room_exit_mask')[0]
        if (stubs.log, result) != want:
            differ.append((case, (stubs.log, result), want))
    check(differ, len(cases), 'exit masks')

    # entering rooms: the requests, and the state afterwards
    differ = []
    cases = []
    home = game.call('object_get_location', PLAYER)[0]
    for _ in range(150):
        here, along = rng.choice(rooms), rng.randrange(2)
        if along:
            # "take along" moves where the player is, which makes sense only from there
            # (nothing in the program sets the flag; it only reads and clears it)
            here = home
        cases.append((here, rng.choice(rooms), rng.randrange(2), along,
                      (1, 1) if rng.random() < 0.1 else (0, 0),
                      rng.sample([h for h in heroes if h != PLAYER], rng.choice([0, 0, 1, 3, 8])),
                      rng.randrange(2), rng.choice([0, 19, 20, 21])))
    unseen, scenes = 0, []
    for case in cases:
        here, there, silent, along, answer, party, short, moves = case
        game.restore(start)
        put(ROOM, here)
        put_byte(SILENT, silent)
        put_byte(TAKE_ALONG, along)
        put_byte(SHORT, short)
        put(PARTY_MOVES, moves)
        for i in range(8):
            put(PARTY + 2 + 2 * i, party[i] if i < len(party) else 0)
        before = state_of(game, objects, regions)
        want, saved = engine(program, before, ['answer %d %d' % answer, 'go %d' % there])
        stubs.start(answer)
        result = game.call('go_to_room', there, clicks=10)[0]
        after = state_of(game, objects, regions)
        # the original also asks while it describes and draws the room, which the engine
        # leaves to roomEntered: compare the movement's own phases
        moving_phases = lambda lines: [x for x in lines if x[0] == 'h' and x.split()[2] in ('8', '9', '10', '13', '14', '15')]
        requests, logged = moving_phases(want[0][0]), moving_phases(stubs.log)
        bytes_differ = [n for n in range(len(after)) if saved[n] != after[n]]
        # listing the room's contents, not translated yet, marks what it names as seen
        # (attribute 1: bit 0 of a record's byte 4): allow exactly that to be missing
        seen, at = set(), 32
        for _, _, size in objects:
            seen.add(at + 4)
            at += size
        missing = [n for n in bytes_differ if n in seen and after[n] == saved[n] | 1]
        unseen += bool(missing)
        bytes_differ = [n for n in bytes_differ if n not in missing]
        if game.waited:
            # a scripted scene played and waited for the player; scenes are not
            # translated, so what it changed cannot be compared
            scenes.append(there)
            bytes_differ = []
        if result != want[0][1] or requests != logged or bytes_differ:
            differ.append((case, result, logged, requests, bytes_differ[:8]))
    check(differ, len(cases), 'rooms entered')
    print('     (in %d of them the original also marked listed things as seen)' % unseen)
    if scenes:
        print('     (state not compared where a scene waited for the player: rooms %s)' % sorted(set(scenes)))
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
