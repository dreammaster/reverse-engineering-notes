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
        real = lambda lo, hi: "d:%.6f" % rng.uniform(lo, hi)
        at, way, rgb = lambda: vector(rng, 50), lambda: vector(rng, 0.05), lambda: vector(rng, 1)
        n = lambda: str(rng.choice((2, 16, 40)))
        for slot in (0x08, 0x0C):
            yield slot, seed, [at(), rgb(), real(-200, 200), n()]
        for slot in (0x10, 0x18, 0x1C):
            yield slot, seed, [at(), n()]
        yield 0x14, seed, [at(), way(), n()]
        yield 0x20, seed, [at(), n(), rgb()]
        yield 0x48, seed, [at(), way(), rgb(), n()]
        for slot in (0x54, 0x58, 0x5C, 0x60):
            yield slot, seed, [at(), way(), n()]
        yield 0x64, seed, [at(), way(), real(0, 2), real(0, 4), real(0, 0.01), real(0, 0.01)]
        yield 0x68, seed, [at(), way(), rgb()]
        for slot in (0x6C, 0x70):
            yield slot, seed, [at(), str(rng.randrange(500, 9000))]
        yield 0x74, seed, [at(), way(), n()]
        for slot in (0x78, 0x7C):
            yield slot, seed, [at(), rgb()]
        yield 0x80, seed, [at()]
        yield 0x84, seed, [at(), rgb()]
        yield 0x88, seed, [at(), at(), way(), n()]
        yield 0x8C, seed, [at(), rgb(), n()]
        yield 0x90, seed, [at()]
        # and after some frames: the turn, the drag, the flash, the delay and falling
        for slot, args in ((0x14, [at(), way(), "16"]), (0x64, [at(), way(), "d:1", "d:2", "d:0.004", "d:0.003"]), (0x80, [at()]),
                           (0x78, [at(), rgb()]), (0x48, [at(), way(), rgb(), "16"]), (0x70, [at(), "5000"]), (0x90, [at()])):
            yield slot, seed, args + ["u:%d" % rng.choice((3, 9, 24))]

def main():
    tool = sys.argv[1] if len(sys.argv) > 1 else os.path.join("build", "cm", "particletest.exe")
    probe.mu.mem_write(probe.HEAP + 0x100 + 0x118, struct.pack("<d", 33.0))    # the frame time the trails use
    failed = count = 0
    told = set()
    for slot, seed, args in cases():
        frames = [int(a[2:]) for a in args if a.startswith("u:")]
        data = probe.run(slot, seed, [a for a in args if not a.startswith("u:")])
        if frames:
            data = probe.update(frames[0])
        theirs = probe.dump(data)
        ours = subprocess.run([tool, hex(slot), str(seed)] + args, capture_output=True, text=True).stdout.splitlines()
        count += len(theirs)
        bad = len(theirs) != len(ours)
        for a, b in zip(theirs, ours):
            x, y = [float(v) for v in a.split()], [float(v) for v in b.split()]
            if len(x) != len(y) or any(abs(p - q) > (2e-5 if frames else 5e-6) * max(1.0, abs(p)) for p, q in zip(x, y)):
                if slot not in told:
                    told.add(slot)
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
