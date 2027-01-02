"""
Compares the game screen of src/hoboken/screen.cpp with the original's at the start
of a game:

    python host/test_screen.py <build> [--png DIR]      # from hoboken/

The engine is given the room's pictures, the compass directions, the command list and
the text read from the running game. Exits non-zero if the screens differ by more than
the room's animation and the mouse pointer.
"""
import os
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from game import ROOT
from test_host import boot

# the room picture (animated) and the mouse pointer
IGNORED = [(51, 4, 314, 125), (0, 96, 12, 114)]


def png(path, pixels, palette):
    import struct
    import zlib

    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))

    rows = b''.join(b'\0' + pixels[y * 320:(y + 1) * 320] for y in range(200))
    rgb = bytes((c << 2 | c >> 4) & 0xFF for c in palette)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 320, 200, 8, 3, 0, 0, 0))
                + chunk(b'PLTE', rgb) + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))


def main():
    build = sys.argv[1]
    game = boot()
    game.m.point(0, 100)
    game.wait(100)
    screen = bytes(game.m.read(0xA0000, 64000))
    palette = bytes(game.m.palette)
    description = [t for t in game.written if 'headquarters' in t][-1]
    # the first room: its picture and the ways out of it (south is the way in)
    state = ['pictures 512', 'exits 833', 'text ' + description.strip()]
    state += ['command ' + c for c in ('Take', 'Put', 'Look at', 'Rest', 'Wait', 'Look')]
    with tempfile.TemporaryDirectory() as folder:
        out = os.path.join(folder, 'screen')
        subprocess.run([os.path.join(build, 'hoboken_screen'), os.path.join(ROOT, 'game'), out],
                       input=('\n'.join(state) + '\n').encode('latin-1'), check=True)
        with open(out, 'rb') as f:
            data = f.read()
    ours, colours = data[:64000], data[64000:]

    differ = [(x, y) for y in range(200) for x in range(320)
              if screen[y * 320 + x] != ours[y * 320 + x]
              and not any(a <= x <= c and b <= y <= d for a, b, c, d in IGNORED)]
    used = set(screen)
    wrong = [i for i in used if palette[i * 3:i * 3 + 3] != colours[i * 3:i * 3 + 3]]
    if '--png' in sys.argv:
        folder = sys.argv[sys.argv.index('--png') + 1]
        png(os.path.join(folder, 'original.png'), screen, palette)
        png(os.path.join(folder, 'engine.png'), ours, colours)
    ok = not differ and not wrong
    print('%-4s %d pixels differ outside the room picture, %d colours' % ('ok' if ok else 'FAIL', len(differ), len(wrong)))
    if differ:
        xs, ys = [p[0] for p in differ], [p[1] for p in differ]
        print('     within (%d, %d)-(%d, %d)' % (min(xs), min(ys), max(xs), max(ys)))
    sys.exit(0 if ok else 1)


main()
