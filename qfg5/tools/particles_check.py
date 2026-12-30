#!/usr/bin/env python3
"""Compares the port's particle emitters (src/particles.cpp, through build/.../particletest) with the
original's, run under the emulator (tools/particles_probe.py), over a set of seeds and arguments.

Usage: python tools/particles_check.py [path of particletest]
"""
import os, random, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import particles_probe as probe

SPELLS = [0x24, 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C, 0x40, 0x44]

def vector(rng, scale):
    return ",".join("%.6f" % (rng.uniform(-scale, scale)) for _ in range(3))

def cases():
    rng = random.Random(5)
    for trial in range(4):
        seed = rng.randrange(1, 1 << 30)
        yield 0x00, seed, [vector(rng, 50), str(rng.choice((2, 20, 200)))]
        yield 0x04, seed, [vector(rng, 50), vector(rng, 1), str(rng.choice((2, 20)))]
        yield 0x4C, seed, [vector(rng, 50), vector(rng, 0.05), str(rng.choice((4, 16)))]
        yield 0x50, seed, [vector(rng, 50), vector(rng, 0.05), vector(rng, 1), str(rng.choice((4, 16)))]
        for slot in SPELLS:
            yield slot, seed, [vector(rng, 50), vector(rng, 1.5), str(rng.randrange(1, 9000)), str(rng.choice((8, 16, 280)))]

def main():
    tool = sys.argv[1] if len(sys.argv) > 1 else os.path.join("build", "cm", "particletest.exe")
    probe.mu.mem_write(probe.HEAP + 0x100 + 0x118, struct.pack("<d", 33.0))    # the frame time the trails use
    failed = count = 0
    for slot, seed, args in cases():
        theirs = probe.dump(probe.run(slot, seed, args))
        ours = subprocess.run([tool, hex(slot), str(seed)] + args, capture_output=True, text=True).stdout.splitlines()
        count += len(theirs)
        bad = len(theirs) != len(ours)
        for a, b in zip(theirs, ours):
            x, y = [float(v) for v in a.split()], [float(v) for v in b.split()]
            if len(x) != len(y) or any(abs(p - q) > 1e-6 * max(1.0, abs(p)) for p, q in zip(x, y)):
                if not bad:
                    print("slot %#x args %s\n  original %s\n  port     %s" % (slot, args, a, b))
                bad = True
                break
        if len(theirs) != len(ours):
            print("slot %#x args %s: %d particles, the port %d" % (slot, args, len(theirs), len(ours)))
        failed += bad
    print("%d particles compared, %d cases differ" % (count, failed))
    return 1 if failed else 0

if __name__ == "__main__":
    sys.exit(main())
