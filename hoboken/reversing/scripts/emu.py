"""
Calls single functions of the flattened executable under the unicorn emulator
(pip install unicorn). Only for code that stays away from DOS and the hardware:
accessors, table lookups. Overlays are all present at once in the flat image, so
no overlay manager is needed. Calls through the overlay stubs are not handled:
rtlink_thunk would have to be patched to return first.
"""
import struct

import unicorn
from unicorn import x86_const as x86

from image import Image

# the program's own stack is at the top of DGROUP, and code relies on SS == DS
STACK_TOP = 0xA400
SENTINEL = 0x0700  # paragraph of the return address


class Emu:
    def __init__(self, image=None):
        self.im = image or Image()
        self.uc = None
        self.reset()

    def reset(self):
        self.uc = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_16)
        self.uc.mem_map(0, 0x110000)
        self.uc.mem_write(0, bytes(self.im.mem))

    def call(self, ea, *args, **kw):
        """far call with word arguments; returns (ax, dx).
        No memory hooks: in 16 bit mode unicorn 2.1 executes differently with them."""
        uc = self.uc
        segment = kw.get('segment')
        if segment is None:
            segment = self.im.segment_of(ea)
        sp = STACK_TOP - 2 * len(args) - 4
        stack = struct.pack('<%dH' % (len(args) + 2), 0, SENTINEL, *[a & 0xFFFF for a in args])
        uc.mem_write(self.im.dgroup * 16 + sp, stack)
        uc.reg_write(x86.UC_X86_REG_SS, self.im.dgroup)
        uc.reg_write(x86.UC_X86_REG_SP, sp)
        uc.reg_write(x86.UC_X86_REG_BP, 0)
        uc.reg_write(x86.UC_X86_REG_DS, self.im.dgroup)
        uc.reg_write(x86.UC_X86_REG_ES, self.im.dgroup)
        uc.reg_write(x86.UC_X86_REG_CS, segment)
        uc.emu_start(ea, SENTINEL * 16, count=kw.get('count', 100000))
        if uc.reg_read(x86.UC_X86_REG_CS) * 16 + uc.reg_read(x86.UC_X86_REG_IP) != SENTINEL * 16:
            raise RuntimeError('0x%x did not return' % ea)
        return uc.reg_read(x86.UC_X86_REG_AX), uc.reg_read(x86.UC_X86_REG_DX)
