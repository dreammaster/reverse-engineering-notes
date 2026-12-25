#!/usr/bin/env python3
"""Lockstep combat test: the original KEH.EXE (in fodemu) against the engine (fodrun round).

Each seed makes a random party, walks into a fight in the original, gives random orders, and dumps the original's memory
on entry to its combat sort. fodrun starts from that dump, plays the round with the same dice, and compares the party,
enemies, map, save block and random number state with the original's at the end of the round, then again once the next
round's combatant table is built.

    python lockstep.py <fod gamedir> <workdir> [first [last]] [--build engine/build/src/fod] [--keep]

The game directory is only read. A line is printed for every seed that differs, and a summary at the end.
"""
import argparse, os, random, re, shutil, struct, subprocess, sys

# (map, x, y) with enemies in reach
PLACES = [(1, 17, 13), (18, 14, 16), (19, 16, 16), (16, 9, 13), (26, 16, 14)]
MEMBER, ROSTER = 0x14C, 0x3A
# weapon item -> (ammo items by mode, clip size by mode, burst by mode); None = bare hands
WEAPONS = {2: ([12], [9], [1]), 4: ([22], [13], [1]), 5: ([20, 19], [18, 5], [2, 2]), 7: ([25], [6], [1]),
           8: ([23, 24, 22], [30, 40, 13], [3, 3, 3]), 11: ([19, 21], [5, 30], [3, 3]), 26: ([26], [1], [1]),
           27: ([27], [1], [1]), 28: ([28], [1], [1]), 30: ([31], [35], [1]), 32: ([32], [1], [1]), 37: ([37], [1], [1])}
# BIOS key words (scan code << 8 | ASCII)
ESC, SPACE, UP = 0x011B, 0x3920, 0x4800
KEY = {'1': 0x0231, 'A': 0x1E61, 'B': 0x3062, 'E': 0x1265, 'F': 0x2166, 'G': 0x2267, 'L': 0x266C, 'R': 0x1372,
       'S': 0x1F73, 'W': 0x1177, 'Y': 0x1579}


def make_party(game, work, seed):
    """Copies the game into work, places the party next to enemies and rolls it. Returns the keys for one round."""
    rnd = random.Random(seed)
    shutil.rmtree(work, ignore_errors=True)
    shutil.copytree(game, work, ignore=shutil.ignore_patterns('*.zip'))
    disk = bytearray(open(os.path.join(work, 'DISK1'), 'rb').read())
    where, x, y = PLACES[seed % len(PLACES)]
    struct.pack_into('<hh', disk, 0xA, x, y)
    disk[0x12 + disk[0x30]] = where
    proto = bytes(disk[ROSTER:ROSTER + MEMBER])

    count = rnd.randint(1, 4)
    keys, running = [], False
    for k in range(count):
        m = bytearray(proto)
        name = [b'Maya', b'Bo', b'Cid', b'Dee'][k]
        m[0:len(name) + 1] = name + b'\0'
        m[0x49] = k                                             # roster number
        for i in range(7):
            m[0x18 + i] = rnd.randint(8, 25)                    # attributes
        for i in range(16):
            m[0x34 + i] = rnd.choice([0, 0, rnd.randint(1, 8)])  # passive skills
            m[0x24 + i] = rnd.choice([0, 0, rnd.randint(1, 8)])  # active skills
        hp = rnd.choice([999, 999, 60, 20])
        struct.pack_into('<hh', m, 0x44, hp, hp)
        m[0x62:0x62 + 36] = bytes([0xFF, 0, 0, 0, 0, 0]) * 6
        weapon = rnd.choice(list(WEAPONS) + [None])
        ammo, clips, burst = WEAPONS.get(weapon, ([], [0], [0]))
        if weapon is not None:
            m[0x62:0x68] = bytes([weapon, 0, clips[0], 0, 0, 0])
            if ammo[0] != weapon:
                m[0x68:0x6E] = bytes([ammo[0], 0, clips[0], 0, 0, 0])
        m[0x4A] = 0 if weapon is not None else 0xFF
        disk[ROSTER + k * MEMBER:ROSTER + (k + 1) * MEMBER] = m

        # this member's orders
        r = rnd.random()
        if running:
            continue
        if k == 0 and r > 0.9:                                   # the whole party runs: get closer or flee
            keys += [KEY['R'], KEY['G']] if r > 0.95 else [KEY['R'], KEY['F'], UP]
            running = True
        elif r > 0.8 and weapon is not None and ammo[0] != weapon:
            keys.append(KEY['L'])                                # load
        elif r > 0.72 and weapon is not None:
            keys += [KEY['W'], KEY['1']]                         # ready bare hands
        elif r < 0.12:
            keys.append(KEY['E'])
        else:
            keys += [KEY['A'], KEY['1']]                         # attack the first target
            if weapon is not None and burst[0] > 1:
                keys.append(KEY[rnd.choice('SBF')])
    for k in range(count, 5):
        disk[ROSTER + k * MEMBER] = 0
    disk[0x31] = count
    disk[0x32:0x37] = bytes(range(5))
    for slot in (1, 2, 3):
        open(os.path.join(work, 'DISK%d' % slot), 'wb').write(disk)
    return keys + [KEY['Y']]


def run_seed(args, seed):
    work = os.path.abspath(os.path.join(args.work, 'seed%d' % seed))
    keys = make_party(args.game, work, seed)
    saves = os.path.join(work, 'emu')
    before, after, following = (os.path.join(work, n) for n in ('before.mem', 'after.mem', 'next.mem'))

    emu = [os.path.join(args.build, 'fodemu'), os.path.join(work, 'FOD.EXE'), work, saves, 'gfx', '3', 'run', '60']
    for _ in range(25):                                          # skip the title screens
        emu += ['key', '%04x' % ESC, 'run', '3']
    emu += ['key', '%04x' % SPACE, 'run', '20',
            'bp', '1000:5390', 'bp', '1000:6707']                # sortCombatants, end of round
    for key in keys:
        emu += ['key', '%04x' % key, 'run', '30']
    emu += ['dump', before, 'finish', '60', 'dump', after,
            'bp', '1000:67C7', 'finish', '60', 'dump', following]  # next table built
    log = subprocess.run(emu, capture_output=True, text=True, errors='replace').stdout
    if log.count(': bp') < 1:
        return 'seed %d: no fight' % seed, False

    cmd = [os.path.join(args.build, 'fodrun'), work, 'round', before, after]
    if re.findall(r'^finish: (\w+)', log, re.M)[1:] == ['bp']:   # not after a wipe, when the program quits
        cmd.append(following)
    run = subprocess.run(cmd, capture_output=True, text=True, errors='replace')
    found = re.findall(r'^(?:combatants \d+|next -?\d+/\d+), differences (\d+)', run.stdout, re.M)
    ok = run.returncode == 0 and found and all(n == '0' for n in found)
    report = 'seed %d: %s' % (seed, ' '.join('%04x' % k for k in keys))
    if not ok:
        report += '\n' + '\n'.join([l for l in run.stdout.splitlines() if l.startswith(('DIFF', 'NEXT'))][:8]
                                   + run.stderr.splitlines()[-3:])
    elif not args.keep:
        shutil.rmtree(work, ignore_errors=True)
    return report, ok


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('game')
    p.add_argument('work')
    p.add_argument('first', type=int, nargs='?', default=1)
    p.add_argument('last', type=int, nargs='?')
    p.add_argument('--build', default='engine/build/src/fod')
    p.add_argument('--keep', action='store_true', help='keep the files of seeds that match')
    args = p.parse_args()
    args.build = os.path.abspath(args.build)
    last = args.last if args.last is not None else args.first
    good = 0
    for seed in range(args.first, last + 1):
        report, ok = run_seed(args, seed)
        good += ok
        if not ok:
            print(report, flush=True)
    print('%d of %d seeds match' % (good, last - args.first + 1))
    return 0 if good == last - args.first + 1 else 1


if __name__ == '__main__':
    sys.exit(main())
