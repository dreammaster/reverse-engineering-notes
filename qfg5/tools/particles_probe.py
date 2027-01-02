#!/usr/bin/env python3
"""Runs one of QfG5.exe's particle emitters (Particles vtable 0x50E600) under the unicorn emulator
and prints the particles it made, one per line, for comparison with the port's (tools/particletest).

The random numbers come from a fixed generator, so that both sides can draw the same ones:
  s = s * 214013 + 2531011 (mod 2^32);  value in [0, n] = (s >> 16) * (n + 1) >> 16

Usage: python tools/particles_probe.py SLOT SEED ARG...
  SLOT  offset in the vtable, e.g. 0x24
  ARG   an integer, three numbers "x,y,z" passed as a pointer to a vector, or "d:1.5" passed as a double
(QFG5_EXE names the executable.)
"""
import math, os, struct, sys
from unicorn import Uc, UcError, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_ESP, UC_X86_REG_EIP
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe

VTABLE, APP, PI_SCALED = 0x50E600, 0x5665B8, 0x566580
CTOR, OPERATOR_NEW = 0x49FCF0, None
RECORD, COUNT = 0x108, 0x400
STACK, HEAP, HOOKS, STOP = 0x10000000, 0x20000000, 0x30000000, 0x30000FF0

mu = Uc(UC_ARCH_X86, UC_MODE_32)
top = max(v + max(vs, rs) for v, vs, ro, rs in pe.SECS)
mu.mem_map(pe.BASE, (top - pe.BASE + 0xFFFF) & ~0xFFFF)
for v, vs, ro, rs in pe.SECS:
    mu.mem_write(v, pe._d[ro:ro + rs])
mu.mem_map(0, 0x1000)                    # fs:0, the exception chain
mu.mem_map(STACK, 0x100000)
mu.mem_map(HEAP, 0x200000)
mu.mem_map(HOOKS, 0x1000)

def rd32(a):
    return struct.unpack("<I", mu.mem_read(a, 4))[0]
def wr32(a, v):
    mu.mem_write(a, struct.pack("<I", v & 0xFFFFFFFF))

state = [1]
def draw(n):
    state[0] = (state[0] * 214013 + 2531011) & 0xFFFFFFFF
    return ((state[0] >> 16) * (n + 1)) >> 16

def on_hook(uc, addr, size, user):
    esp = uc.reg_read(UC_X86_REG_ESP)
    ret, arg = rd32(esp), rd32(esp + 4)
    if addr == HOOKS:                    # QGApp slot +0x08, Random(n) -> [0, n)
        value = draw(arg - 1)
    else:                                # slot +0x0C, RandomInclusive(n) -> [0, n]
        value = draw(arg)
    uc.reg_write(UC_X86_REG_EAX, value)
    uc.reg_write(UC_X86_REG_ESP, esp + 8)
    uc.reg_write(UC_X86_REG_EIP, ret)
mu.hook_add(UC_HOOK_CODE, on_hook, None, HOOKS, HOOKS + 0xF)

# QGApp with just its random functions
app, vt = HEAP + 0x100, HEAP + 0x1000
wr32(APP, app)
wr32(app, vt)
wr32(vt + 8, HOOKS)
wr32(vt + 12, HOOKS + 4)

# the pool: the object's +8 points at 0x400 records
system, pool = HEAP + 0x2000, HEAP + 0x10000
wr32(system, VTABLE)
wr32(system + 8, pool)
mu.mem_write(PI_SCALED, struct.pack("<d", math.pi))
for i in range(256):                      # the circle's cosines and sines, as the constructor lays them out
    a = i * math.pi / 128
    mu.mem_write(system + 0x10 + 8 * i, struct.pack("<d", math.cos(a)))
    mu.mem_write(system + 0x810 + 8 * i, struct.pack("<d", math.sin(a)))
    mu.mem_write(system + 0x1010 + 8 * i, struct.pack("<d", 1 + 10 * math.exp(-100 * (i / 128 - 1) ** 2)))

ATEXIT = 0x4EC260                        # the CRT's, for the emitters with tables of colours of their own
def on_atexit(uc, addr, size, user):
    esp = uc.reg_read(UC_X86_REG_ESP)
    uc.reg_write(UC_X86_REG_EAX, 0)
    uc.reg_write(UC_X86_REG_ESP, esp + 4)
    uc.reg_write(UC_X86_REG_EIP, rd32(esp))
mu.hook_add(UC_HOOK_CODE, on_atexit, None, ATEXIT, ATEXIT)

def run(slot, seed, args):
    state[0] = seed
    mu.mem_write(pool, b"\0" * (RECORD * COUNT))
    at = HEAP + 0x8000
    words = []
    for a in args:
        if "," in a:
            # slot +0x84 takes an actor, whose place is at +0x30
            off = 0x30 if slot == 0x84 and not words else 0
            mu.mem_write(at + off, struct.pack("<3d", *map(float, a.split(","))))
            words.append(at)
            at += 0x80
        elif a.startswith("d:"):
            words += struct.unpack("<2I", struct.pack("<d", float(a[2:])))
        else:
            words.append(int(a, 0))
    esp = STACK + 0xF0000
    for w in reversed(words):
        esp -= 4
        wr32(esp, w)
    esp -= 4
    wr32(esp, STOP)
    mu.reg_write(UC_X86_REG_ESP, esp)
    mu.reg_write(UC_X86_REG_ECX, system)
    mu.emu_start(rd32(VTABLE + slot), STOP)
    return bytes(mu.mem_read(pool, RECORD * COUNT))

UPDATE = 0x49FED0                        # Particles_Update, which reads the frame time from QGApp and the camera
def update(frames, ms=33):
    nothing = HEAP + 0x180000
    wr32(app + 0xBC, nothing)
    wr32(nothing + 0x24, nothing + 0x1000)
    wr32(app + 0x114, ms)
    mu.mem_write(app + 0x118, struct.pack("<d", float(ms)))
    for _ in range(frames):
        esp = STACK + 0xF0000 - 4
        wr32(esp, STOP)
        mu.reg_write(UC_X86_REG_ESP, esp)
        mu.reg_write(UC_X86_REG_ECX, system)
        mu.emu_start(UPDATE, STOP)
    return bytes(mu.mem_read(pool, RECORD * COUNT))

def dump(data):
    """shape motion fade life delay | colour | pos | vel | acc | alpha size phase | damage spell spin drag | centre | axis"""
    out = []
    for i in range(COUNT):
        r = data[i * RECORD:(i + 1) * RECORD]
        if not struct.unpack_from("<H", r, 0)[0]:
            continue
        shape, motion, fade = r[4], r[5], r[6]
        life, delay = struct.unpack_from("<2i", r, 8)
        d = lambda off, n=1: struct.unpack_from("<%dd" % n, r, off)
        f = [shape, motion, fade, life, delay]
        f += d(0x10, 3) + d(0x28, 3) + d(0x40, 3) + d(0x58, 3)
        f += d(0xB0) + d(0xB8) + d(0xC0)
        if motion == 3:
            f += list(struct.unpack_from("<i", r, 0xA0)) + list(struct.unpack_from("<i", r, 0xA8)) + [0, 0]
        else:
            f += [0, 0] + list(d(0xA0)) + list(d(0xA8))
        f += list(d(0x70, 3)) + list(d(0x88, 3)) if motion == 1 else [0] * 6
        out.append(" ".join("%.9g" % v for v in f))
    return out

if __name__ == "__main__":
    for line in dump(run(int(sys.argv[1], 0), int(sys.argv[2], 0), sys.argv[3:])):
        print(line)
