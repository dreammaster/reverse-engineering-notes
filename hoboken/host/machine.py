"""
An emulated PC just large enough to run the original SLH.EXE: a unicorn CPU in
real mode, DOS, the video, keyboard, timer and mouse BIOS calls, and the VGA
ports. The game's own overlay manager loads the overlays, so nothing about the
program is translated or patched.

The program is loaded at segment 0x800: with 0x1000, the base of slh.idb, it is
a few KB short of memory. Machine.ea() translates an slh.idb address of
resident code (below the first overlay) to where it is here.

Files are read from the game folder and never written there: anything the game
creates or changes lives in Machine.written.
"""
import copy
import collections
import os
import struct
import zlib

import unicorn
from unicorn import x86_const as x86

LOAD = 0x0800          # paragraph of the load module
IDB_LOAD = 0x1000      # where slh.idb has it
PSP = LOAD - 0x10
ENV = PSP - 0x20
TOP = 0xA000           # end of conventional memory
BIOS = 0xF000          # default interrupt stubs
TIMER = 0x800          # offset in BIOS of the default timer handler
HOOK = 0xF1            # interrupt number the stubs use to reach the host
NEVER = 0x200000

REGS = {n: getattr(x86, 'UC_X86_REG_' + n.upper()) for n in
        'ax bx cx dx si di bp sp ip cs ds es ss al ah bl bh cl ch dl dh eflags'.split()}


class Exit(Exception):
    pass


class Unsupported(Exception):
    pass


class File:
    def __init__(self, name, data):
        self.name, self.data, self.pos = name, data, 0


class Machine:
    def __init__(self, game_dir, program='SLH.EXE'):
        self.game_dir = game_dir
        # upper case name -> contents; the configuration is ours: no sound cards
        self.written = {'LEGEND.INI': bytearray(b'MOUSE=XMOUSE\r\nGAMEDATA=C:\\\r\nVOCDATA=C:\\\r\nSAVEDATA=C:\\\r\n')}
        self.files = {}            # handle -> File
        self.opened = []           # names, in order
        self.keys = collections.deque()  # BIOS key words: scan << 8 | ascii
        self.mouse = [320, 100, 0]  # x (0..639), y, buttons
        self.mouse_presses = [[0, 0, 0] for _ in range(2)]  # count, x, y
        self.mouse_releases = [[0, 0, 0] for _ in range(2)]
        self.mouse_handler = None   # (mask, segment, offset)
        self.palette = bytearray(768)
        self.dac_index = 0
        self.mode = 3
        self.ticks = 0             # timer interrupts delivered
        self.retrace = 0
        self.slices = 0
        self.output = []           # DOS character output
        self.hooks = {}            # linear address -> function(machine)
        self.trace = None          # list collecting (interrupt, ax) when set
        self.redirect = False
        self.dta = PSP * 16 + 0x80

        uc = self.uc = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_16)
        uc.mem_map(0, 0x110000)
        self._bios()
        self._load(os.path.join(game_dir, program), program)
        uc.hook_add(unicorn.UC_HOOK_INTR, self._interrupt)
        uc.hook_add(unicorn.UC_HOOK_INSN, self._in, None, 1, 0, x86.UC_X86_INS_IN)
        uc.hook_add(unicorn.UC_HOOK_INSN, self._out, None, 1, 0, x86.UC_X86_INS_OUT)

    def dos_state(self):
        """what DOS keeps outside the emulated memory: files, open handles, blocks"""
        return copy.deepcopy((self.written, self.files, self.blocks, self.dta))

    def set_dos_state(self, state):
        # one deepcopy, so that a handle and its file keep sharing their data
        self.written, self.files, self.blocks, self.dta = copy.deepcopy(state)

    # registers and memory -------------------------------------------------

    def get(self, name):
        return self.uc.reg_read(REGS[name])

    def set(self, **values):
        for name, value in values.items():
            self.uc.reg_write(REGS[name], value)

    def read(self, ea, n):
        return bytes(self.uc.mem_read(ea, n))

    def write(self, ea, data):
        self.uc.mem_write(ea, bytes(data))

    def word(self, ea):
        return struct.unpack('<H', self.read(ea, 2))[0]

    def put_word(self, ea, value):
        self.write(ea, struct.pack('<H', value & 0xFFFF))

    def string(self, seg, off, end=b'\0'):
        out = bytearray()
        ea = seg * 16 + off
        while True:
            c = self.read(ea + len(out), 1)
            if c == end or len(out) > 4096:
                return out.decode('latin-1')
            out += c

    def ea(self, idb_address):
        """where a resident slh.idb address is in this machine"""
        return idb_address - (IDB_LOAD - LOAD) * 16

    def idb(self, address):
        return address + (IDB_LOAD - LOAD) * 16

    def linear(self):
        return self.get('cs') * 16 + self.get('ip')

    def push(self, value):
        sp = (self.get('sp') - 2) & 0xFFFF
        self.set(sp=sp)
        self.put_word(self.get('ss') * 16 + sp, value)

    def carry(self, on):
        f = self.get('eflags')
        self.set(eflags=f | 1 if on else f & ~1)

    def zero(self, on):
        f = self.get('eflags')
        self.set(eflags=f | 0x40 if on else f & ~0x40)

    # loading ---------------------------------------------------------------

    def _bios(self):
        for n in range(256):
            self.write(BIOS * 16 + n * 4, bytes([0xCD, HOOK, 0xCF, n]))
            self.write(n * 4, struct.pack('<HH', n * 4, BIOS))
        # the timer handler is real code, because it has to call int 1Ch:
        # count a tick at 40:6C, int 1Ch, iret
        self.write(BIOS * 16 + TIMER, bytes.fromhex('501eb840008ed8ff066c001f58cd1ccf'))
        self.write(8 * 4, struct.pack('<HH', TIMER, BIOS))
        self.put_word(0x410, 0x0021)     # equipment: one floppy, colour VGA
        self.put_word(0x413, 640)        # KB of conventional memory
        self.put_word(0x44A, 80)
        self.put_word(0x463, 0x3D4)      # CRT controller port

    def _load(self, path, name):
        with open(path, 'rb') as f:
            d = f.read()
        last, pages, nrel, header, _, _, ss, sp, _, ip, cs, table = struct.unpack_from('<12H', d, 2)
        size = pages * 512 - (512 - last if last else 0) - header * 16
        self.write(LOAD * 16, d[header * 16:header * 16 + size])
        for i in range(nrel):
            off, seg = struct.unpack_from('<HH', d, table + 4 * i)
            ea = (LOAD + seg) * 16 + off
            self.put_word(ea, self.word(ea) + LOAD)
        env = b'COMSPEC=C:\\COMMAND.COM\0PATH=C:\\\0\0' + struct.pack('<H', 1) + b'C:\\' + name.encode() + b'\0'
        self.write(ENV * 16, env)
        psp = bytearray(256)
        psp[0:2] = b'\xCD\x20'
        struct.pack_into('<H', psp, 2, TOP)
        struct.pack_into('<H', psp, 0x2C, ENV)
        psp[0x18:0x2C] = b'\x01\x01\x01\x00\x02' + b'\xFF' * 15
        psp[0x80:0x82] = b'\x00\x0D'
        self.write(PSP * 16, psp)
        self.blocks = {PSP: TOP - PSP}   # DOS memory blocks: segment -> paragraphs
        self.set(cs=LOAD + cs, ip=ip, ss=LOAD + ss, sp=sp, ds=PSP, es=PSP, ax=0, bx=0, eflags=0x202)

    # execution -------------------------------------------------------------

    def hook(self, address, function):
        """call function(machine) each time execution reaches a linear address"""
        self.hooks[address] = function
        self.uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, a, size, data: self.hooks[a](self),
                         None, address, address)

    def _step(self, count):
        """execute about `count` instructions"""
        while count > 0:
            self.redirect = False
            self.uc.emu_start(self.linear(), NEVER, count=count)
            if not self.redirect:
                break
            count -= 100  # stopped by an interrupt on the way

    def run(self, slices, per_slice=20000):
        """run for `slices` timer ticks of `per_slice` instructions each"""
        for _ in range(slices):
            self._step(per_slice)
            self.slices += 1
            # the tick waits for interrupts to be enabled, as the real one would
            for _ in range(500):
                if self.get('eflags') & 0x200:
                    self.ticks += 1
                    self.deliver(8)
                    break
                self._step(7)

    def deliver(self, n):
        """enter the handler of interrupt n as the hardware would"""
        off, seg = struct.unpack('<HH', self.read(n * 4, 4))
        if self.is_default(n):
            self.service(n)
            return
        flags = self.get('eflags')
        self.push(flags)
        self.push(self.get('cs'))
        self.push(self.get('ip'))
        self.set(cs=seg, ip=off, eflags=flags & ~0x300)

    def is_default(self, n):
        """whether interrupt n still leads to the host's stub"""
        return struct.unpack('<HH', self.read(n * 4, 4)) == (n * 4, BIOS)

    def _interrupt(self, uc, n, data):
        if n == HOOK:
            # inside a default stub: the fourth byte says which interrupt it is
            number = self.read(self.get('cs') * 16 + self.get('ip') + 1, 1)[0]
            flags_at = self.get('ss') * 16 + ((self.get('sp') + 4) & 0xFFFF)
            self.service(number)
            # iret restores the flags: pass the results through the stacked copy
            self.put_word(flags_at, (self.word(flags_at) & ~0x41) | (self.get('eflags') & 0x41))
        elif self.is_default(n):
            self.service(n)
        else:
            self.deliver(n)
            self.redirect = True
            uc.emu_stop()

    def service(self, n):
        if self.trace is not None:
            self.trace.append((n, self.get('ax')))
        handler = {0x10: self._video, 0x11: self._equipment, 0x12: self._memory_size,
                   0x16: self._keyboard, 0x1A: self._clock, 0x21: self._dos,
                   0x33: self._mouse}.get(n)
        if handler:
            handler()
        elif n == 0x2F:
            self.set(al=0)     # nothing resident: no XMS
        elif n == 0x15:
            self.carry(True)
        elif n == 0x20:
            raise Exit(0)
        elif n not in (3, 0x1C, 0x23, 0x24, 0x28, 0x2A, 0x67):
            raise Unsupported('interrupt %02x ax=%04x at %04x:%04x' %
                              (n, self.get('ax'), self.get('cs'), self.get('ip')))

    # BIOS ------------------------------------------------------------------

    def _equipment(self):
        self.set(ax=self.word(0x410))

    def _memory_size(self):
        self.set(ax=640)

    def _video(self):
        ah, al = self.get('ah'), self.get('al')
        if ah == 0:
            self.mode = al & 0x7F
            self.write(0x449, bytes([self.mode]))
            if not al & 0x80:
                self.write(0xA0000, bytes(0x10000))
        elif ah == 0x0F:
            self.set(ax=(80 << 8) | self.mode, bh=0)
        elif ah == 0x1A:
            self.set(al=0x1A, bx=0x0008)          # VGA with a colour display
        elif ah == 0x12 and self.get('bl') == 0x10:
            self.set(bx=0x0003, cx=0x0009)
        elif ah == 0x10:
            if al == 0x12:                        # set a block of DAC registers
                first, count = self.get('bx'), self.get('cx')
                self.palette[first * 3:(first + count) * 3] = self.read(self.get('es') * 16 + self.get('dx'), count * 3)
            elif al == 0x10:
                i = self.get('bx') & 0xFF
                self.palette[i * 3:i * 3 + 3] = bytes((self.get('dh'), self.get('ch'), self.get('cl')))
            elif al == 0x17:
                first, count = self.get('bx'), self.get('cx')
                self.write(self.get('es') * 16 + self.get('dx'), self.palette[first * 3:(first + count) * 3])
        elif ah == 0x4F:
            self.set(ax=0x014F)                   # no VESA

    def _keyboard(self):
        ah = self.get('ah') & 0x0F
        if ah == 0:
            self.set(ax=self.keys.popleft() if self.keys else 0)
        elif ah == 1:
            self.zero(not self.keys)
            if self.keys:
                self.set(ax=self.keys[0])
        elif ah == 2:
            self.set(al=0)

    def _clock(self):
        if self.get('ah') == 0:
            self.set(cx=self.ticks >> 16, dx=self.ticks & 0xFFFF, al=0)

    # mouse -----------------------------------------------------------------

    def _mouse(self):
        fn = self.get('ax')
        x, y, buttons = self.mouse
        if fn == 0:
            self.set(ax=0xFFFF, bx=2)
        elif fn == 3:
            self.set(bx=buttons, cx=x, dx=y)
        elif fn == 4:
            self.mouse[0], self.mouse[1] = self.get('cx'), self.get('dx')
        elif fn in (5, 6):
            record = (self.mouse_presses if fn == 5 else self.mouse_releases)[self.get('bx') & 1]
            self.set(ax=buttons, bx=record[0], cx=record[1], dx=record[2])
            record[0] = 0
        elif fn == 0x0B:
            self.set(cx=0, dx=0)
        elif fn == 0x0C:
            self.mouse_handler = (self.get('cx'), self.get('es'), self.get('dx'))
        elif fn == 0x14:
            old = self.mouse_handler or (0, 0, 0)
            self.mouse_handler = (self.get('cx'), self.get('es'), self.get('dx'))
            self.set(cx=old[0], es=old[1], dx=old[2])

    def point(self, x, y, buttons=0):
        """move the pointer (320x200 screen coordinates) and set the buttons"""
        before = self.mouse[2]
        self.mouse = [x * 2, y, buttons]
        for button in (0, 1):
            mask = 1 << button
            if buttons & mask and not before & mask:
                record = self.mouse_presses[button]
            elif before & mask and not buttons & mask:
                record = self.mouse_releases[button]
            else:
                continue
            record[0] += 1
            record[1], record[2] = x * 2, y

    # ports -----------------------------------------------------------------

    def _in(self, uc, port, size, data):
        if port == 0x3DA:
            self.retrace += 1
            return (0x00, 0x09)[self.retrace >> 2 & 1]
        if port == 0x3C9:
            value = self.palette[self.dac_index % 768]
            self.dac_index += 1
            return value
        if port == 0x60:
            return 0
        if port == 0x40:
            self.retrace += 7
            return -self.retrace & 0xFF
        return 0 if port in (0x20, 0x21, 0x61) else 0xFF

    def _out(self, uc, port, size, value, data):
        for i in range(size):
            p, v = port + i, value >> 8 * i & 0xFF
            if p in (0x3C8, 0x3C7):
                self.dac_index = v * 3
            elif p == 0x3C9:
                self.palette[self.dac_index % 768] = v
                self.dac_index += 1

    # DOS -------------------------------------------------------------------

    def _path(self, name):
        return name.upper().replace('/', '\\').split('\\')[-1].split(':')[-1]

    def _find_file(self, name):
        """the contents of a file as the program sees it, or None"""
        if name in self.written:
            return self.written[name]
        for entry in os.listdir(self.game_dir):
            if entry.upper() == name:
                with open(os.path.join(self.game_dir, entry), 'rb') as f:
                    return bytearray(f.read())
        return None

    def _fail(self, code):
        self.set(ax=code)
        self.carry(True)

    def _largest_gap(self, wanted):
        """(first segment with room for `wanted` paragraphs or None, largest free run)"""
        found, largest, free = None, 0, PSP
        for seg in sorted(self.blocks) + [TOP + 1]:
            room = seg - free - 1
            if found is None and room >= wanted:
                found = free
            largest = max(largest, room)
            if seg in self.blocks:
                free = seg + self.blocks[seg] + 1
        return found, max(largest, 0)

    def _dos(self):
        ah, al = self.get('ah'), self.get('al')
        bx, cx, dx = self.get('bx'), self.get('cx'), self.get('dx')
        ds, es = self.get('ds'), self.get('es')
        self.carry(False)
        if ah in (0x3C, 0x3D, 0x5B):
            name = self._path(self.string(ds, dx))
            if ah == 0x3D:
                data = self._find_file(name)
                if data is None:
                    return self._fail(2)
                if al & 3:
                    data = self.written.setdefault(name, data)
            else:
                data = self.written[name] = bytearray()
            handle = next(h for h in range(5, 40) if h not in self.files)
            self.files[handle] = File(name, data)
            self.opened.append(name)
            self.set(ax=handle)
        elif ah == 0x3E:
            if self.files.pop(bx, None) is None and bx > 4:
                self._fail(6)
        elif ah in (0x45, 0x46):                  # duplicate a handle
            handle = cx if ah == 0x46 else next(h for h in range(5, 40) if h not in self.files)
            if bx in self.files:
                self.files[handle] = self.files[bx]
            elif bx > 4:
                return self._fail(6)
            if ah == 0x45:
                self.set(ax=handle)
        elif ah == 0x3F:
            f = self.files.get(bx)
            if bx == 0:
                return self.set(ax=0)
            if not f:
                return self._fail(6)
            chunk = f.data[f.pos:f.pos + cx]
            self.write(ds * 16 + dx, chunk)
            f.pos += len(chunk)
            self.set(ax=len(chunk))
        elif ah == 0x40:
            chunk = self.read(ds * 16 + dx, cx)
            if bx in (1, 2):
                self.output.append(chunk.decode('latin-1'))
            elif bx in self.files:
                f = self.files[bx]
                if cx == 0:
                    del f.data[f.pos:]
                else:
                    f.data.extend(bytes(max(0, f.pos - len(f.data))))
                    f.data[f.pos:f.pos + cx] = chunk
                    f.pos += cx
            elif bx > 4:
                return self._fail(6)
            self.set(ax=cx)
        elif ah == 0x42:
            f = self.files.get(bx)
            if not f:
                return self._fail(6)
            offset = cx << 16 | dx
            if offset & 0x80000000:
                offset -= 1 << 32
            f.pos = max(0, (0, f.pos, len(f.data))[al] + offset)
            self.set(ax=f.pos & 0xFFFF, dx=f.pos >> 16)
        elif ah == 0x41:
            if self.written.pop(self._path(self.string(ds, dx)), None) is None:
                self._fail(2)
        elif ah == 0x43:
            if self._find_file(self._path(self.string(ds, dx))) is None:
                return self._fail(2)
            self.set(cx=0x20)
        elif ah == 0x56:
            old = self._path(self.string(ds, dx))
            data = self._find_file(old)
            if data is None:
                return self._fail(2)
            self.written[self._path(self.string(es, self.get('di')))] = data
            self.written.pop(old, None)
        elif ah == 0x44:
            if al == 0:
                self.set(dx=0x80D3 if bx < 5 else 0x0002)
            elif al in (8, 9):
                self.set(ax=1, dx=0)
            else:
                self.set(ax=0)
        elif ah == 0x48:
            seg, largest = self._largest_gap(bx)
            if seg is None:
                self.set(bx=largest)
                return self._fail(8)
            self.blocks[seg] = bx
            self.set(ax=seg)
        elif ah == 0x49:
            if self.blocks.pop(es, None) is None:
                self._fail(9)
        elif ah == 0x4A:
            following = [s for s in self.blocks if s > es]
            limit = (min(following) - 1 if following else TOP) - es
            if bx > limit:
                self.set(bx=limit)
                return self._fail(8)
            self.blocks[es] = bx
        elif ah == 0x58:                          # allocation strategy, no upper memory
            if al in (0, 2):
                self.set(ax=0)
        elif ah == 0x25:
            self.write(al * 4, struct.pack('<HH', dx, ds))
        elif ah == 0x35:
            off, seg = struct.unpack('<HH', self.read(al * 4, 4))
            self.set(bx=off, es=seg)
        elif ah == 0x30:
            self.set(ax=0x0005, bx=0, cx=0)
        elif ah == 0x2A:
            self.set(cx=1994, dx=0x0601, al=3)
        elif ah in (0x2B, 0x2D):                  # set date / time: accepted, ignored
            self.set(al=0)
        elif ah == 0x2C:
            hundredths = self.ticks * 549 // 100      # 18.2 ticks a second
            self.set(cx=(12 << 8) | hundredths // 6000 % 60,
                     dx=(hundredths // 100 % 60) << 8 | hundredths % 100)
        elif ah == 0x19:
            self.set(al=2)
        elif ah == 0x0E:
            self.set(al=3)
        elif ah == 0x47:
            self.write(ds * 16 + self.get('si'), b'\0')
        elif ah in (0x0D, 0x3B):
            pass
        elif ah in (0x51, 0x62):
            self.set(bx=PSP)
        elif ah == 0x33:
            self.set(dl=0)
        elif ah == 0x37:
            self.set(al=0, dl=ord('/'))
        elif ah == 0x1A:
            self.dta = ds * 16 + dx
        elif ah == 0x2F:
            self.set(es=self.dta >> 4, bx=self.dta & 15)
        elif ah == 0x4E:
            name = self._path(self.string(ds, dx))
            data = self._find_file(name)
            if data is None:
                return self._fail(18)
            self.write(self.dta + 0x15, struct.pack('<BHHI', 0x20, 0, 0, len(data)))
            self.write(self.dta + 0x1E, name.encode() + b'\0')
        elif ah == 0x4F:
            self._fail(18)
        elif ah == 0x02 or ah == 0x06 and dx & 0xFF != 0xFF:
            self.output.append(chr(dx & 0xFF))
        elif ah == 0x06:
            self.zero(not self.keys)
            self.set(al=self.keys.popleft() & 0xFF if self.keys else 0)
        elif ah in (0x07, 0x08):
            self.set(al=self.keys.popleft() & 0xFF if self.keys else 0)
        elif ah == 0x09:
            self.output.append(self.string(ds, dx, b'$'))
        elif ah == 0x0B:
            self.set(al=0xFF if self.keys else 0)
        elif ah == 0x4C:
            raise Exit(al)
        else:
            raise Unsupported('DOS function %02x at %04x:%04x' % (ah, self.get('cs'), self.get('ip')))

    # output ----------------------------------------------------------------

    def screenshot(self, path):
        """the 320x200 256 colour screen as a PNG"""
        pixels = self.read(0xA0000, 64000)
        rows = b''.join(b'\0' + pixels[y * 320:(y + 1) * 320] for y in range(200))
        palette = bytes((c << 2 | c >> 4) & 0xFF for c in self.palette)

        def chunk(kind, data):
            return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

        with open(path, 'wb') as f:
            f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 320, 200, 8, 3, 0, 0, 0)) +
                    chunk(b'PLTE', palette) + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))
