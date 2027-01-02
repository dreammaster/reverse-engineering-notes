"""
Compares pixels drawn by the engine's graphics code with the original's first room:

    python host/test_graphics.py <build>        # from hoboken/, build as in test_engine.py

1. the room picture with the XOR frames of its animation is what the screen shows;
2. the room description, wrapped and drawn by the engine's text window, puts text
   pixels exactly where the screen has them.

Exits non-zero on any difference.
"""
import os
import struct
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from test_host import boot, ROOT

PICTURES = 'HOBO_02.PIC'       # of the first room: entry 0, animated by entries 3..14
ANIMATION = range(3, 15)
ROOM_AT = (51, 4)
FONT = 'HOBO_10.FNT'
TEXT_AT = (51, 128)            # top left and bottom right of the compared text window
TEXT_END = (314, 181)
INK = 15                       # the text colour; the window behind it is textured


def gfx(build, *args, text=None):
    with tempfile.TemporaryDirectory() as folder:
        out = os.path.join(folder, 'out')
        command = [os.path.join(build, 'hoboken_gfx'), args[0], args[1], out] + [str(a) for a in args[2:]]
        subprocess.run(command, input=text, check=True)
        with open(out, 'rb') as f:
            return f.read()


def pictures(build, path):
    d, at, found = gfx(build, 'pictures', path), 0, {}
    while at < len(d):
        index, width, height, flags, _, x, y = struct.unpack_from('<3H2B2h', d, at)
        at += 12 + 768
        found[index] = (width, height, flags, x, y, d[at:at + width * height])
        at += width * height
    return found


def main():
    build = sys.argv[1]
    game = boot()
    game.m.point(0, 100)            # keep the pointer off what is compared
    game.wait(100)
    screen = bytes(game.m.read(0xA0000, 64000))
    failures = 0

    pics = pictures(build, os.path.join(ROOT, 'game', PICTURES))
    width, height, _, _, _, pixels = pics[0]
    canvas = bytearray(pixels)
    shown = b''.join(screen[(ROOM_AT[1] + r) * 320 + ROOM_AT[0]:][:width] for r in range(height))
    matched = None
    for frame in [None] + list(ANIMATION):
        if frame is not None:
            w, h, flags, x, y, data = pics[frame]
            assert flags & 0x40, 'not an XOR frame'
            for r in range(h):
                for c in range(w):
                    canvas[(y + r) * width + x + c] ^= data[r * w + c]
        if canvas == shown:
            matched = frame
            break
    ok = matched is not None
    failures += not ok
    print('%-4s room picture of %dx%d%s' % ('ok' if ok else 'FAIL', width, height,
                                           ' with animation up to entry %d' % matched if ok else ''))

    description = [t for t in game.written if 'headquarters' in t][-1]
    drawn = gfx(build, 'text', os.path.join(ROOT, 'game', FONT), TEXT_AT[0], TEXT_AT[1],
                TEXT_END[0], TEXT_END[1] + 9, text=description.encode('latin-1'))
    differ = sum((screen[y * 320 + x] == INK) != (drawn[y * 320 + x] == 1)
                 for y in range(TEXT_AT[1], TEXT_END[1] + 1) for x in range(TEXT_AT[0], TEXT_END[0] + 1))
    failures += differ != 0
    print('%-4s text window: %d characters, %d pixels differ' % ('ok' if not differ else 'FAIL', len(description), differ))
    sys.exit(1 if failures else 0)


main()
