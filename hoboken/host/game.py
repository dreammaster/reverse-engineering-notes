"""
Drives the original game in the emulated PC (machine.py): run it, click, press
keys, take screenshots, read what it prints, and call its functions.

    python host/game.py [script]        # from hoboken/; reads stdin without a script

Script commands, one per line (# starts a comment):
    wait N          run N timer ticks (18.2 a second of game time)
    idle [N]        run until the game waits for input (at most N ticks)
    click X Y       click the left button at screen position X, Y
    rclick X Y      the right button
    move X Y        move the pointer
    key NAME        esc, enter, space, tab, or a single character
    shot FILE       save the screen as a PNG
    text            print what the game has written since the last `text`
    call NAME ARG.. call a function by its slh.idb name (numbers may be 0x..)
    save            remember the state of the PC
    load            go back to it (needed before playing on after most calls)
    peek ADDR [N]   print N words at an slh.idb data address (as in dword_XXXXX)
"""
import os
import re
import struct
import sys

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..')
sys.path.insert(0, os.path.join(ROOT, '..', 'shannara', 'reversing', 'scripts'))
sys.path.insert(0, os.path.join(ROOT, 'reversing', 'scripts'))

import shanstr
from image import Image
from machine import LOAD, Machine

FLAT_DATA = 0x9E420    # DGROUP in slh.idb (overlays.tsv)
KEYS = {'esc': 0x011B, 'enter': 0x1C0D, 'space': 0x3920, 'tab': 0x0F09}
PRINT = 0x289AE        # Font_WriteMessage(far text or message id, ...): the text window
DRAW_TEXT = 0x27D94    # Font_WriteLines2(window, far text): what is written, after formatting
OVERLAYS = 0x4DA70     # slh.idb addresses from here to the data segment are in overlays
DATA_SEGMENT = 0x3DA7  # DGROUP, paragraphs into the load module
REST = 0x102C0         # main loop: call thunk_Events_GetMouseStateExtra


def symbols():
    """name -> slh.idb address, from the function names of the listing's name tables"""
    out = {}
    for table in ('names_slh', 'names_manual'):
        with open(os.path.join(ROOT, 'reversing', 'analysis', table + '.tsv')) as f:
            for line in f.read().splitlines()[1:]:
                cols = line.split('\t')
                out[cols[1]] = int(cols[0], 16)
    for table, prefix in (('handlers', 'objh_%03d'), ('exit_functions', 'exit_fn_%02d')):
        with open(os.path.join(ROOT, 'reversing', 'analysis', table + '.tsv'), encoding='utf-8') as f:
            for line in f.read().splitlines()[1:]:
                cols = line.split('\t')
                out[prefix % int(cols[0])] = int(cols[1], 16)   # its call stub
    return out


class Game:
    def __init__(self, game_dir=os.path.join(ROOT, 'game')):
        self.m = Machine(game_dir)
        with open(os.path.join(game_dir, 'HOBOSTR.DAT'), 'rb') as f:
            self.strings = shanstr.ShanStr(f.read())
        self.names = symbols()
        self.written = []          # what the game has printed in the text window
        self.m.hook(self.m.ea(PRINT), lambda m: self._printed())
        self.image = Image()       # the flat image: segments and call stubs
        self.stubs = {}            # slh.idb address of an overlay function -> its stub
        with open(os.path.join(ROOT, 'reversing', 'analysis', 'stubs.tsv')) as f:
            for line in f.read().splitlines()[1:]:
                stub, target = [int(x, 16) for x in line.split('\t')[:2]]
                self.stubs[target + self.image.delta] = stub + self.image.delta
        # where calls are injected: the main loop's call to poll the input, in
        # resident code with nothing half done. Hooked now, before unicorn has
        # translated any code.
        self.waiting_for_rest = self.at_rest = False
        assert self.image.byte(REST) == 0x9A, 'no call at the injection point'
        self.m.hook(self.m.ea(REST), self._rest)

    def _rest(self, m):
        if self.waiting_for_rest:
            self.waiting_for_rest = False
            self.at_rest = True
            m.uc.emu_stop()

    def _run_until(self, reached, limit):
        for _ in range(limit):
            self.m._step(20000)
            if reached():
                return True
            if self.m.get('eflags') & 0x200:
                self.m.ticks += 1
                self.m.deliver(8)
        return False

    # text ------------------------------------------------------------------

    def message(self, low, high):
        """the text behind a far value: a message id 0xF0BB:index or a pointer"""
        if high >> 8 == 0xF0:
            block, index = high & 0xFF, low
            if block < self.strings.nblocks and index < self.strings.blocks[block][0]:
                s = self.strings.string(block, index)
                return s.decode('latin-1') if isinstance(s, bytes) else s
            return '<bad message %d:%d>' % (block, index)
        return self.m.string(high, low)

    def _printed(self):
        m = self.m
        base, sp = m.get('ss') * 16, m.get('sp')
        word = lambda i: m.word(base + ((sp + 4 + 2 * i) & 0xFFFF))
        text = self.message(word(0), word(1))
        # expand %s and %d from the following arguments, as the game's formatter will
        at = [2]

        def expand(match):
            if match.group(1) == 's':
                value = self.message(word(at[0]), word(at[0] + 1))
                at[0] += 2
            else:
                value = str(struct.unpack('<h', struct.pack('<H', word(at[0])))[0])
                at[0] += 1
            return value

        self.written.append(re.sub(r'%-?\d*([sd])', expand, text))

    # running ---------------------------------------------------------------

    def wait(self, ticks):
        self.m.run(ticks)

    def idle(self, limit=3000):
        """run until nothing has changed for a while: same screen, no file reads"""
        last, same = None, 0
        for _ in range(limit // 10):
            self.m.run(10)
            state = (self.m.read(0xA0000, 64000), len(self.m.opened), len(self.written))
            same = same + 1 if state == last else 0
            last = state
            if same >= 3:
                return True
        return False

    def click(self, x, y, button=1):
        # the game looks at the pointer only now and then: move, press and release slowly
        self.m.point(x, y)
        self.m.run(60)
        self.m.point(x, y, button)
        self.m.run(20)
        self.m.point(x, y)
        self.m.run(60)

    def key(self, name):
        self.m.keys.append(KEYS.get(name, ord(name[0])))
        self.m.run(4)

    # calling into the game -------------------------------------------------

    def data(self, idb_address):
        """where a slh.idb data address is while the game runs"""
        if idb_address < OVERLAYS:
            return self.m.ea(idb_address)                     # far data, loaded with the code
        return (LOAD + DATA_SEGMENT) * 16 + idb_address - FLAT_DATA

    def call(self, name, *args, limit=2000, near=None, clicks=0):
        """far call a function with word arguments while the game is waiting for
        input; returns (ax, dx). Overlay functions are reached through their call
        stubs, so the game's own overlay manager loads them. Registers are restored.
        A function without a stub is reached through `near`, a function of the same
        overlay that has one and has been called since the overlay was last loaded.
        If the function waits for the player, up to `clicks` clicks let it go on.

        Wrap calls in snapshot() / restore() if the game is to go on afterwards:
        after a call that made the overlay manager move code, playing on ends in
        its "Return address could not be found on the BP chain" error."""
        m = self.m
        address = self.names[name] if name in self.names else int(name, 0)
        loaded = None
        if OVERLAYS <= address and address in self.stubs:
            address = self.stubs[address]
        elif OVERLAYS <= address:
            neighbour = self.names[near]
            stub = m.ea(self.stubs[neighbour])             # its jmp has the loaded address
            loaded = m.word(stub + 8), (m.word(stub + 6) + address - neighbour) & 0xFFFF
            if m.read(loaded[0] * 16 + loaded[1], 8) != bytes(self.image.mem[address:address + 8]):
                raise RuntimeError('the overlay of %s is not loaded' % name)
        self.waiting_for_rest, self.at_rest = True, False
        if not self._run_until(lambda: self.at_rest, limit):
            raise RuntimeError('the game never waits for input')
        saved = {r: m.get(r) for r in 'ax bx cx dx si di bp sp ip cs ds es eflags'.split()}
        m.set(ds=m.get('ss'))
        if loaded:
            target = loaded
        else:
            segment = self.image.segment_of(address)
            target = segment - (0x1000 - LOAD), address - segment * 16
        # A real far call, in a free spot of low memory: the overlay manager looks
        # at the instruction before a return address when it moves code.
        back = 0x600
        m.write(back - 5, struct.pack('<BHH', 0x9A, target[1], target[0]) + b'\xEB\xFE')   # call far; jmp $
        m.uc.ctl_remove_cache(back - 5, back + 2)
        for value in reversed(args):
            m.push(value)
        m.set(cs=0, ip=back - 5)
        result = None
        try:
            done = lambda: m.linear() == back
            returned = self._run_until(done, limit)
            self.waited = False              # did it take clicks to finish?
            for _ in range(clicks):
                if returned:
                    break
                self.waited = True
                m.point(160, 60, 1)
                self._run_until(done, 100)
                m.point(160, 60)
                returned = self._run_until(done, 300)
            if returned:
                result = m.get('ax'), m.get('dx')
        finally:
            for register, value in saved.items():
                m.set(**{register: value})
        if result is None:
            raise RuntimeError('%s did not return' % name)
        return result

    # testing ---------------------------------------------------------------

    def snapshot(self):
        """the state of the PC: memory with the screen, the palette and DOS files"""
        return self.m.read(0, 0xB0000), bytes(self.m.palette), self.m.dos_state()

    def restore(self, state):
        self.m.write(0, state[0])
        self.m.uc.ctl_remove_cache(0, len(state[0]))    # or code translated since then still runs
        self.m.palette[:] = state[1]
        self.m.set_dos_state(state[2])

    def capture(self):
        """stop text being drawn and collect it, formatted, in the returned list"""
        pieces = []
        ea = self.m.ea(DRAW_TEXT)
        self.m.write(ea, b'\xCB')     # retf

        def written(m):
            stack = m.get('ss') * 16 + m.get('sp')
            pieces.append(self.string_at(m.word(stack + 8), m.word(stack + 6)))

        self.m.hook(ea, written)
        self.m.uc.ctl_remove_cache(ea, ea + 16)
        return pieces

    def string_at(self, segment, offset):
        """the C string at a far pointer, as bytes"""
        at = segment * 16 + offset
        return self.m.read(at, 512).split(b'\0')[0]

    def mute(self):
        """make the text routine return at once, so a long run of calls never
        stops to page through the text window; the text is still recorded"""
        self.m.write(self.m.ea(PRINT), b'\xCB')     # retf
        self.m.uc.ctl_remove_cache(self.m.ea(PRINT), self.m.ea(PRINT) + 16)


def main():
    script = open(sys.argv[1]) if len(sys.argv) > 1 else sys.stdin
    game = Game()
    seen = 0
    for line in script:
        words = line.split('#')[0].split()
        if not words:
            continue
        command, args = words[0], words[1:]
        if command == 'wait':
            game.wait(int(args[0]))
        elif command == 'idle':
            if not game.idle(int(args[0]) if args else 3000):
                print('still busy')
        elif command in ('click', 'rclick'):
            game.click(int(args[0]), int(args[1]), 1 if command == 'click' else 2)
        elif command == 'move':
            game.m.point(int(args[0]), int(args[1]))
            game.wait(4)
        elif command == 'key':
            game.key(args[0])
        elif command == 'shot':
            game.m.screenshot(args[0])
        elif command == 'text':
            for t in game.written[seen:]:
                print('  ' + t.replace('\n', '\\n'))
            seen = len(game.written)
        elif command == 'call':
            print(command, args[0], '->', game.call(args[0], *[int(a, 0) for a in args[1:]]))
        elif command == 'save':
            state = game.snapshot()
        elif command == 'load':
            game.restore(state)
        elif command == 'peek':
            at = game.data(int(args[0], 16))
            print(args[0], [game.m.word(at + 2 * i) for i in range(int(args[1]) if len(args) > 1 else 1)])
        else:
            print('unknown command', command)
        sys.stdout.flush()


if __name__ == '__main__':
    main()
