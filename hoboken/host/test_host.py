"""
Runs the original game to its first room and checks our analysis against it:

    python host/test_host.py        # from hoboken/

1. a command given with the mouse;
2. the object records the running game holds, against objects.tsv;
3. what handler_digest.txt says a handler prints for a verb, against what the
   handler does when called;
4. a call into an overlay, and going on afterwards.

Writes nothing; exits non-zero if any check fails.
"""
import collections
import os
import re
import sys

sys.dont_write_bytecode = True
from game import Game, ROOT

ANALYSIS = os.path.join(ROOT, 'reversing', 'analysis')
VERB = 0x489BC         # the verb of the current command
ROOM = 0xA0610         # the current room
LOOK_PHASE = 6         # the direct object's own turn


def table(name):
    with open(os.path.join(ANALYSIS, name), encoding='utf-8') as f:
        return [line.split('\t') for line in f.read().splitlines()[1:]]


def boot():
    game = Game()
    game.wait(200)
    for ticks in (150, 150, 300):   # Escape past the intro
        game.key('esc')
        game.wait(ticks)
    assert any('headquarters' in t for t in game.written), 'did not reach the first room'
    return game


def check_objects(game):
    m = game.m
    objects = table('objects.tsv')
    differ = collections.Counter()
    wrong_pointer = 0
    locations = 0
    for row in objects:
        number, kind, record = int(row[0]), row[2], bytes.fromhex(row[12])
        offset, segment = game.call('object_record', number)
        at = segment * 16 + offset
        live = m.read(at, len(record))
        if live[:4] != record[:4]:
            wrong_pointer += 1             # the name offsets never change
        elif live != record:
            differ[kind] += 1
        if row[5]:
            where = {'item': 8, 'weapon': 6, 'character': 6, 'hero': 8, 'fixture': 6}[kind]
            location = live[where] | live[where + 1] << 8
            assert game.call('object_get_location', number)[0] == location
            locations += 1
    print('objects: %d records found, %d with the wrong names; %d locations read alike' %
          (len(objects), wrong_pointer, locations))
    print('  changed since the start of the game: %s' % (dict(differ) or 'none'))
    return wrong_pointer


def expected_messages():
    """(handler, verb id, message) where the digest says: in phase 6, for this
    verb, print this one message and answer 1, whatever the state"""
    verbs = {row[1].replace(' ', '_'): int(row[0]) for row in table('verbs.tsv')}
    with open(os.path.join(ANALYSIS, 'handler_digest.txt'), encoding='utf-8') as f:
        text = f.read()
    for block in text.split('\n\n'):
        head = re.match(r'(objh_\d+)', block)
        if not head:
            continue
        for match in re.finditer(r'^  if phase==6:\n    if cmd==(\w+):\n      Font_WriteMessage\(msg\((\d+):(\w+)\)\)\n'
                                 r'      -> 1\n(?!      )', block, re.M):
            verb, bank, index = match.groups()
            if verb in verbs:
                yield head.group(1), verbs[verb], int(bank), int(index, 0)


def check_handlers(game):
    game.mute()
    start = game.snapshot()
    total, wrong = 0, []
    for handler, verb, bank, index in expected_messages():
        game.restore(start)
        game.m.put_word(game.data(VERB), verb)
        del game.written[:]
        result = game.call(handler, LOOK_PHASE)[0]
        total += 1
        want = game.message(index, 0xF000 | bank)
        if result != 1 or game.written != [want]:
            wrong.append((handler, verb, '%d:%d' % (bank, index), result, game.written[:2]))
    game.restore(start)
    print('handlers: %d verb responses from the digest, %d differ' % (total, len(wrong)))
    for w in wrong[:10]:
        print('  ', w)
    return len(wrong)


def check_mouse(game):
    """a whole command the way a player gives it: "Look at", then the cabinet"""
    del game.written[:]
    game.click(20, 32)
    game.click(110, 60)
    want = game.message(0x32, 0xF000 | 14)     # what objh_139 answers
    ok = want in game.written
    print('mouse: "Look at" the storage cabinet %s' % ('answers as the digest says' if ok else 'FAILED'))
    return 0 if ok else 1


def check_overlay_call(game):
    """a function in an overlay: go to the marketplace, look, and come back"""
    start = game.snapshot()
    del game.written[:]
    game.call('go_to_room', 5)
    there = game.m.word(game.data(ROOM))
    moved = game.m.read(0xA0000, 64000) != start[0][0xA0000:0xA0000 + 64000]
    game.restore(start)
    game.wait(100)                                  # the game must still run
    back = game.m.word(game.data(ROOM))
    ok = there == 5 and back != 5 and moved
    print('overlay call: go_to_room(5) %s' % ('draws the room, and the game plays on after restoring' if ok
                                              else 'FAILED %s' % ((there, back, moved),)))
    return 0 if ok else 1


def main():
    game = boot()
    print('booted: %d files opened, %d timer ticks' % (len(game.m.opened), game.m.ticks))
    bad = check_mouse(game)
    bad += check_objects(game)
    bad += check_handlers(game)
    bad += check_overlay_call(game)
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
