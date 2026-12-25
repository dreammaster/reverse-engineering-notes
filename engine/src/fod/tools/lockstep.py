#!/usr/bin/env python3
"""Lockstep combat test: the original KEH.EXE (in fodemu) against the engine (fodrun round).

Each seed makes a random party, walks into a fight in the original and gives random orders for a few rounds, dumping the
original's memory on entry to each round's combat sort. fodrun starts from each dump, plays the round with the same dice,
and compares the party, enemies, map, save block and random number state with the original's at the end of the round,
then again once the next round's combatant table is built.

    python lockstep.py <fod gamedir> <workdir> [first [last]] [--rounds 3] [--build engine/build/src/fod] [--keep]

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
KEY = {'A': 0x1E61, 'B': 0x3062, 'C': 0x2E63, 'D': 0x2064, 'E': 0x1265, 'F': 0x2166, 'G': 0x2267, 'I': 0x1769,
       'L': 0x266C, 'R': 0x1372, 'S': 0x1F73, 'T': 0x1474, 'U': 0x1675, 'W': 0x1177, 'Y': 0x1579}


DIGIT = [0x0231, 0x0332, 0x0433, 0x0534, 0x0635, 0x0736, 0x0837, 0x0938]
RIGHT, CANTEEN = 0x4D00, 55
MONSTERS_AT = 0x2E446                                        # far pointer to the loaded map's monster records
MONSTER_MAPS = {1: 6, 2: 12, 28: 3}                          # map: how many single monsters it has
DS = 0x21240
DIGIT_KEYS = {str(n): '%04x' % (0x0231 + 0x101 * (n - 1)) for n in range(1, 10)}
FKEY = [0x3B00, 0x3C00, 0x3D00, 0x3E00, 0x3F00]              # members are picked with F1-F5


def make_party(game, work, seed, monsters=False, levelup=False):
    """Copies the game into work, places the party next to enemies and rolls it.
    Returns the random generator and what each member carries."""
    rnd = random.Random(seed)
    shutil.rmtree(work, ignore_errors=True)
    shutil.copytree(game, work, ignore=shutil.ignore_patterns('*.zip'))
    disk = bytearray(open(os.path.join(work, 'DISK1'), 'rb').read())
    where, x, y = PLACES[seed % len(PLACES)]
    if monsters:
        where, x, y = [(1, 17, 13), (2, 12, 12), (28, 9, 6)][seed % 3]
    struct.pack_into('<hh', disk, 0xA, x, y)
    disk[0x12 + disk[0x30]] = where
    proto = bytes(disk[ROSTER:ROSTER + MEMBER])

    party = []
    count = rnd.randint(3 if levelup else 1, 4)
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
        for i in (0, 4, 0x0B):                                  # doctoring needs some level to be offered at all
            if m[0x24 + i]:
                m[0x24 + i] = rnd.randint(8, 20)
        hp = rnd.choice([999, 999, 999, 60, 20])
        struct.pack_into('<hh', m, 0x44, hp, hp)
        if k and rnd.random() < 0.15:                           # knocked out, someone to heal
            struct.pack_into('<h', m, 0x44, -rnd.randint(1, 12))
        m[0x58] = rnd.choice([0, 0, 0, 1 << rnd.randint(0, 3)])  # poisoned, irradiated, rabid, envenomed
        m[0x62:0x62 + 36] = bytes([0xFF, 0, 0, 0, 0, 0]) * 6
        weapon = rnd.choice(list(WEAPONS) + [None])
        ammo, clips, burst = WEAPONS.get(weapon, ([], [0], [0]))
        items = []
        if weapon is not None:
            jammed = 1 if ammo[0] != weapon and rnd.random() < 0.15 else 0
            items.append([weapon, 0, clips[0], jammed, 0, 0])
            if ammo[0] != weapon:
                items.append([ammo[0], 0, clips[0], 0, 0, 0])
        else:
            jammed = 0
        items.append([CANTEEN, 0, 0, 0, 0, 0])
        for i, item in enumerate(items):
            m[0x62 + 6 * i:0x68 + 6 * i] = bytes(item)
        m[0x52] = len(items)
        if levelup:                                             # at or close to the next rank
            m[0x4E] = 1
            m[0x1A], m[0x1E] = rnd.randint(22, 25), 25          # quick and lucky, so that running away works
            struct.pack_into('<II', m, 0x5A, 1500 + rnd.randint(-60, 1600), 1500)
        m[0x4A] = 0 if weapon is not None else 0xFF
        disk[ROSTER + k * MEMBER:ROSTER + (k + 1) * MEMBER] = m
        party.append({'weapon': weapon, 'spare': weapon is not None and ammo[0] != weapon,
                      'burst': burst[0] > 1, 'jammed': jammed, 'items': len(items),
                      'skills': [i for i in range(16) if m[0x24 + i]],
                      'hurt': struct.unpack_from('<h', m, 0x44)[0] < 1, 'sick': m[0x58]})
    for k in range(count, 5):
        disk[ROSTER + k * MEMBER] = 0
    disk[0x31] = count
    disk[0x32:0x37] = bytes(range(5))
    for slot in (1, 2, 3):
        open(os.path.join(work, 'DISK%d' % slot), 'wb').write(disk)
    return rnd, party


def use_order(rnd, m, k, party):
    """Keys for U)se: an item or a skill picked from the character sheet."""
    count = len(party)
    kind = rnd.choice(['drop', 'trade' if count > 1 else 'drop', 'use', 'field', 'skill', 'skill', 'skill'])
    item = rnd.randrange(m['items'])
    if kind == 'drop':
        return [KEY['U'], DIGIT[item], KEY['D']]
    if kind == 'trade':
        return [KEY['U'], DIGIT[item], KEY['T'], FKEY[rnd.choice([i for i in range(count) if i != k])]]
    if kind == 'use':                                            # the canteen, on a neighbouring square
        return [KEY['U'], DIGIT[m['items'] - 1], KEY['U'], UP]
    if kind == 'field' or not m['skills']:
        return [KEY['U'], KEY[rnd.choice('SIDWACL')], UP]
    n = rnd.randrange(min(8, len(m['skills'])))
    if 0 in m['skills'] and any(p['hurt'] for p in party):    # someone is down: doctor them
        n = m['skills'].index(0)
    keys = [KEY['U'], RIGHT, DIGIT[n]]
    skill = m['skills'][n]
    if skill in (0, 4, 0x0B):                                    # whom to treat, and for what
        wanted = [i for i, p in enumerate(party) if (p['sick'] if skill else p['hurt'])] or list(range(count))
        keys += [FKEY[rnd.choice(wanted)]] if count > 1 else []
        keys += [DIGIT[0]] if skill else []
    elif skill == 0x0E:                                          # stun whom
        keys += [DIGIT[0]]
    elif skill != 0x0D:
        keys += [UP]
    return keys


def orders(rnd, party, first_round):
    """Keys for one round of orders."""
    keys = []
    for k, m in enumerate(party):
        r = rnd.random()
        if m['jammed'] and first_round:
            keys.append(KEY['L'])                                # unjam
        elif k == 0 and r < 0.04:                                # the whole party runs: get closer or flee
            keys += [KEY['R'], KEY['G']] if r < 0.02 else [KEY['R'], KEY['F'], UP]
            break
        elif r < 0.12:
            keys.append(KEY['E'])
        elif r < 0.20 and m['spare']:
            keys.append(KEY['L'])                                # load
        elif r < 0.27 and m['weapon'] is not None:
            keys += [KEY['W'], DIGIT[0]]                         # ready bare hands
        elif r < 0.50:
            keys += use_order(rnd, m, k, party)
        else:
            keys += [KEY['A'], DIGIT[0]]                         # attack the first target
            if m['burst']:
                keys.append(KEY[rnd.choice('SBF')])
    # an order can be refused (nothing in range, nothing to heal): evade whoever is still waiting, then confirm
    return keys + [KEY['E']] * len(party) + [KEY['Y']]


def monster_pokes(rnd, emu, work, seed):
    """fodemu commands that bring some of the map's monsters next to the party and anger them."""
    mem = os.path.join(work, 'loaded.mem')
    subprocess.run(emu + ['dump', mem], capture_output=True)
    with open(mem, 'rb') as f:
        data = f.read()
    off, seg = struct.unpack_from('<HH', data, MONSTERS_AT)
    base = seg * 16 + off
    disk = open(os.path.join(work, 'DISK1'), 'rb').read()
    where = disk[0x12 + disk[0x30]]
    x, y = struct.unpack_from('<hh', disk, 0xA)
    pokes = []
    for i in rnd.sample(range(MONSTER_MAPS[where]), rnd.randint(1, 3)):
        at = base + 0x68 * i
        dx, dy = rnd.choice([(1, 0), (-1, 0), (0, 1), (0, -1), (2, 1), (-3, 0), (0, 4)])
        for field, value in ((0x5B, x + dx), (0x5C, y + dy), (0x5D, rnd.randint(0x3D, 0xB0)), (0x60, 0xFF)):
            pokes += ['poke', '%04x:%04x' % ((at + field) >> 4, (at + field) & 15), '%02x' % (value & 0xFF)]
    return pokes


def run_seed(args, seed):
    work = os.path.abspath(os.path.join(args.work, 'seed%d' % seed))
    rnd, party = make_party(args.game, work, seed, args.monsters, args.levelup)
    saves = os.path.join(work, 'emu')

    emu = [os.path.join(args.build, 'fodemu'), os.path.join(work, 'FOD.EXE'), work, saves, 'gfx', '3', 'run', '60']
    for _ in range(25):                                          # skip the title screens
        emu += ['key', '%04x' % ESC, 'run', '3']
    if args.monsters:
        emu += monster_pokes(rnd, emu, work, seed)
    emu += ['key', '%04x' % SPACE, 'run', '20']
    # stop on entry to sortCombatants, at the end of a round, and once the next round's table is built
    emu += ['bp', '1000:5390', 'bp', '1000:6707', 'bp', '1000:67C7']
    dumps, given, rounds_keys = [], [], []
    for n in range(args.rounds):
        keys = orders(rnd, party, n == 0)
        if args.levelup and n == args.rounds - 1:                # end the fight by running away
            keys = [KEY['R'], KEY['F'], UP] + [KEY['E']] * len(party) + [KEY['Y']]
        rounds_keys.append(keys)
        given.append(' '.join('%04x' % k for k in keys))
        dumps.append([os.path.join(work, '%s%d.mem' % (s, n)) for s in ('before', 'after', 'next')])

    def commands(count):
        cmds = []
        for keys, names in zip(rounds_keys[:count], dumps):
            for key in keys:
                cmds += ['key', '%04x' % key, 'run', '30']
            cmds += ['regs', 'dump', names[0], 'finish', '60', 'regs', 'dump', names[1],
                     'finish', '60', 'regs', 'dump', names[2]]
            if keys is not rounds_keys[count - 1]:
                cmds += ['run', '30']
        return cmds

    log = subprocess.run(emu + commands(args.rounds), capture_output=True, text=True, errors='replace').stdout
    end, digit = os.path.join(work, 'end.mem'), rnd.choice('1234567')
    stops = re.findall(r' IP=([0-9A-F]{4})', log)                # where each dump was taken
    finished = re.findall(r'^finish: (\w+)', log, re.M)

    files, rounds = [], 0
    for n, names in enumerate(dumps):
        at = stops[3 * n:3 * n + 3]
        ended = finished[2 * n:2 * n + 1]                        # 'exit' when the whole party was wiped out
        if at[:1] != ['5390'] or (at[1:2] != ['6707'] and ended != ['exit']):
            break
        files += names[:2]
        rounds += 1
        if at[2:] != ['67C7']:                                   # fled or wiped out
            break
        files.append(names[2])
    env = dict(os.environ)
    if args.levelup and rounds and len(files) == 3 * rounds:
        # Was that the last round? Then run it again, give the experience messages and point prompts the same digit
        # over and over, and stop when checkLevelUps returns.
        with open(files[-1], 'rb') as f:
            data = f.read()
        count = struct.unpack_from('<H', data, DS + struct.unpack_from('<H', data, 0x15390 + 17)[0])[0]
        fled = rounds == args.rounds or len(stops) <= 3 * rounds or stops[3 * rounds] != '5390'
        if count == 0 or fled:
            if os.path.exists(end):
                os.remove(end)
            again = subprocess.run(emu + commands(rounds) + ['bp', '1000:6940', 'anykey', DIGIT_KEYS[digit], 'finish', '400',
                                                             'regs', 'dump', end],
                                   capture_output=True, text=True, errors='replace').stdout
            if re.findall(r' IP=([0-9A-F]{4})', again)[-1:] == ['6940']:
                env.update(FOD_END=end, FOD_DIGIT=digit)
    if not rounds:
        return 'seed %d: no fight' % seed, None, 0

    # runCombat's second argument (whether enemies count from the party's weapon range): [BP+6] on entry to the sort,
    # for each round
    wide = ''
    frames = re.findall(r' BP=([0-9A-F]{4})', log)
    for n in range(rounds):
        with open(os.path.join(work, 'before%d.mem' % n), 'rb') as f:
            f.seek(DS + int(frames[3 * n], 16) + 6)
            wide += '1' if f.read(1) != b'\0' else '0'
    run = subprocess.run([os.path.join(args.build, 'fodrun'), work, 'round'] + files, capture_output=True, text=True,
                         errors='replace', env=dict(env, FOD_MAXRANGE=wide))
    found = re.findall(r'differences (\d+)', run.stdout)
    ok = run.returncode == 0 and bool(found) and all(n == '0' for n in found)
    report = 'seed %d, %d rounds' % (seed, rounds)
    args.ends += 'FOD_END' in env
    if not ok:
        lines = run.stdout.splitlines()
        bad = [l for l in lines if l.startswith('round') and not l.endswith(' 0')]
        bad += [l for l in lines if l.startswith(('DIFF', 'NEXT', 'END')) and ' rng ' not in l]
        report += '\n' + '\n'.join(bad[:8] + run.stderr.splitlines()[-3:] + ['orders: ' + g for g in given[:rounds]])
    elif not args.keep:
        shutil.rmtree(work, ignore_errors=True)
    return report, ok, rounds


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('game')
    p.add_argument('work')
    p.add_argument('first', type=int, nargs='?', default=1)
    p.add_argument('last', type=int, nargs='?')
    p.add_argument('--rounds', type=int, default=3)
    p.add_argument('--build', default='engine/build/src/fod')
    p.add_argument('--levelup', action='store_true', help='also compare experience and level-ups after the fight')
    p.add_argument('--monsters', action='store_true', help='fight the single monsters of a map')
    p.add_argument('--keep', action='store_true', help='keep the files of seeds that match')
    args = p.parse_args()
    args.ends = 0
    args.build = os.path.abspath(args.build)
    last = args.last if args.last is not None else args.first
    good = fights = total = 0
    for seed in range(args.first, last + 1):
        report, ok, rounds = run_seed(args, seed)
        fights += ok is not None
        good += bool(ok)
        total += rounds
        if ok is False:
            print(report, flush=True)
    print('%d of %d fights match (%d rounds, %d seeds without a fight)'
          % (good, fights, total, last - args.first + 1 - fights))
    if args.levelup:
        print('%d fights compared to the end' % args.ends)
    return 0 if good == fights else 1


if __name__ == '__main__':
    sys.exit(main())
