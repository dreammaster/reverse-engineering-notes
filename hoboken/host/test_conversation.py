"""
Compares the conversations of src/hoboken/conversation.cpp with the original's:

    python host/test_conversation.py <build> [per_start]      # from hoboken/

Each conversation is started from every line and menu with random choices, in both.
The drawing and input routines are stubbed in the original and the choices typed as
cursor keys. The options and lines shown, and the changes to the saved state, must be
the same.

Needs gen/symbols.tsv, like test_logic.py. Exits non-zero on any difference.
"""
import collections
import os
import random
import sys

sys.dont_write_bytecode = True
from game import ROOT
from test_engine import state_of
from test_host import table
from test_logic import Original, engine, RUNTIME, SEED

# routines of the original that draw or wait
SCREEN = '''thunk_Events_WaitForRelease thunk_MouseCursor_SetSmallArrow Screen_FadeOut Windows_Clear Image_Free Font_LoadFont
Font_SetColor show_background Windows_AddWindow Image_Init Image_Create Image_LoadAlt Image_SetPosition Image_Copy Image_Load
Regions_LoadFont Gfx_FrameRect Windows_SetImageOffsetPos PicFile_Open_2 thunk_nullsub_6 Screen_UpdatePalette Image_Draw
Events_WaitForKeyRelease font_setOverrideColor font_wordWrap font_stringWidth Screen_updating sub_1E0FE sub_1E132
Screen_UpdateDone lines_setFont set_window_xy wputchar Mouse_GetMouseState sub_23552 remove_window voc_track_length
voc_play_track Events_GetKey sub_2366A thunk_wait_ticks_or_click thunk_MouseCursor_SetTick thunk_sub_50842
Mouse_removeCursorFromScreen Regions_setV1 thunk_RoomItem_Draw'''.split()
UP, DOWN, ENTER = 0x148, 0x150, 13
ROOM, ACTING = 0xA0610, 0xA0612
TEXT_WINDOW = 0xA55AA       # nothing is printed while there is none (negative)


class Stop(Exception):
    """the choices have run out"""


def main():
    program = os.path.join(sys.argv[1], 'hoboken_logic')
    per_start = int(sys.argv[2]) if len(sys.argv) > 2 else 6
    rng = random.Random(int(os.environ.get('SEED', 1)))
    original = Original(kept=('conversation_show',))
    game, m, state = original.game, original.game.m, original.state
    printed = original.printed

    waiting = {'choices': [], 'keys': [], 'shown': None}

    def address_of(name):
        return int(name[4:], 16) if name.startswith('sub_') else original.names.get(name)

    def hook(name, action):
        address = address_of(name)
        ea = m.ea(game.stubs.get(address, address))
        m.write(ea, b'\xCB')                                      # retf
        m.hook(ea, action)
        m.uc.ctl_remove_cache(ea, ea + 16)

    def argument(machine, n):
        return machine.word(machine.get('ss') * 16 + machine.get('sp') + 4 + 2 * n)

    def position(machine):                   # both coordinates are 0
        for at in (1, 3):
            machine.write(argument(machine, at + 1) * 16 + argument(machine, at), b'\0\0')
        machine.set(ax=0, dx=0)

    def key(machine):
        if not waiting['keys']:
            # a new menu: what has been printed up to here is what it offers
            if not waiting['choices']:
                raise Stop()
            waiting['shown'] = len(printed)
            waiting['keys'] = [UP] * 12 + [DOWN] * waiting['choices'].pop(0) + [ENTER]
        code = waiting['keys'].pop(0)
        event = argument(machine, 2) * 16 + argument(machine, 1)
        for offset, value in ((0, 1), (6, code)):
            machine.put_word(event + offset, value)
        if code == ENTER:
            del printed[waiting['shown']:]
        machine.set(ax=0, dx=0)

    missing = []
    for name in SCREEN:
        if address_of(name) is not None:
            hook(name, lambda machine: machine.set(ax=0, dx=0))
        else:
            missing.append(name)
    hook('Windows_GetCurrPos', position)
    hook('thunk_Events_GetMouseStateExtra', key)
    original.start = game.snapshot()

    rows = table('objects.tsv')
    rooms = [i for i, (kind, _, _) in enumerate(original.objects, 1) if kind == 1]
    heroes = [int(row[0]) for row in rows if int(row[0]) == 356] + [i for i, (kind, _, _) in enumerate(original.objects, 1) if kind == 6]
    starts = []
    for row in table('conversations.tsv'):
        start = int(row[1]) + (0x8000 if row[0] == 'menu' else 0)
        if start not in starts:
            starts.append(start)
    cases = []
    for start in starts:
        for _ in range(per_start):
            poke = {ROOM: rng.choice(rooms), ACTING: rng.choice(heroes), SEED: rng.randrange(0x10000), SEED + 2: 0}
            poke.update((a, m.word(game.data(a))) for a in RUNTIME)
            cases.append((start, [rng.randrange(4) for _ in range(rng.randrange(8))], poke))
    commands = []
    for start, choices, poke in cases:
        commands.append('reset')
        commands += ['poke %d %d' % kv for kv in poke.items()]
        commands.append('talk %d %s' % (start, ' '.join(map(str, choices))))
    records, run = engine(program, state, commands)

    differ, left_out, compared = [], collections.Counter(), 0
    if len(records) != len(cases):
        differ.append(('the engine stopped', cases[len(records)], run.returncode))
    for (start, choices, poke), want in zip(cases, records):
        game.restore(original.start)
        waiting.update(choices=list(choices), keys=[], shown=None)
        try:
            for address, value in poke.items():
                m.put_word(game.data(address), value)
            m.put_word(game.data(TEXT_WINDOW), 0)
            del printed[:]
            game.call(hex(original.names['thunk_conversation_show']), start, 0, limit=300)
        except Stop:
            pass
        except Exception as e:
            if os.environ.get('TRACE'):
                raise
            left_out['the original did not return (%s)' % type(e).__name__] += 1
            continue
        compared += 1
        after = state_of(game, original.objects, original.regions)
        changes = {n: after[n] for n in range(len(after)) if after[n] != state[n]}
        # a text function that writes its line itself leaves the original a pointer to the end of it, which it then writes again
        pieces = [p for p in printed if p != b'\n']
        shown = b''.join(p for i, p in enumerate(pieces) if i == 0 or p != pieces[i - 1])
        what = []
        if shown != want['text']:
            at = next((i for i, (a, b) in enumerate(zip(shown, want['text'])) if a != b), min(len(shown), len(want['text'])))
            what.append(('text', at, shown[at:at + 60], want['text'][at:at + 60]))
        if changes != want['changes']:
            d = sorted(k for k in set(changes) | set(want['changes']) if changes.get(k) != want['changes'].get(k))
            what.append(('state', [(k, changes.get(k), want['changes'].get(k)) for k in d[:5]]))
        if what:
            differ.append((start, choices, what))

    print('%-4s %d conversations compared, %d differ' % ('ok' if compared and not differ else 'FAIL', compared, len(differ)))
    for d in differ[:int(os.environ.get('SHOW', 6))]:
        print('    ', d)
    if left_out:
        print('     not compared:', dict(left_out))
    if missing:
        print('     no symbol:', missing)
    with open(os.path.join(ROOT, 'gen', 'conversation_differences.txt'), 'w') as f:
        for d in differ:
            f.write('%r\n' % (d,))
    sys.exit(1 if differ else 0)


if __name__ == '__main__':
    main()
