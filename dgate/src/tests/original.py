"""
Runs functions of the original program in a CPU emulator. Unlike reversing/scripts/verify_digest.py, which looks at one function at a time, the state stays
from call to call, so that whole series can be compared with the engine.

    o = Original("Dgate.LE", "reversing/analysis/symbols_Dgate.tsv", le_image)
    o.call("object_move", 5, 3, 0)          # arguments in eax, edx, ebx, ecx
    o.call("print_obj", stack=[...])
    o.hook("write_window", f)               # f(o) runs instead of the function; its result goes to eax
"""
import csv
import struct
import sys

sys.dont_write_bytecode = True
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_MODE_32, Uc, UcError
from unicorn.x86_const import (UC_X86_REG_CS, UC_X86_REG_DS, UC_X86_REG_EAX, UC_X86_REG_EBP, UC_X86_REG_EBX, UC_X86_REG_ECX, UC_X86_REG_EDI, UC_X86_REG_EDX,
                               UC_X86_REG_EIP, UC_X86_REG_ES, UC_X86_REG_ESI, UC_X86_REG_ESP, UC_X86_REG_GDTR, UC_X86_REG_SS)

BASE, SIZE = 0x10000, 0x100000
SCRATCH = 0x200000          # memory for arguments
STACK = 0x3F0000
STOP = 0x3FF000
GDT = 0x3FE000
ARGS = (UC_X86_REG_EAX, UC_X86_REG_EDX, UC_X86_REG_EBX, UC_X86_REG_ECX)


class Original:
    def __init__(self, le, symbols, le_image):          # le_image: the module in reversing/scripts
        img = le_image.LEImage(le)
        self.uc = Uc(UC_ARCH_X86, UC_MODE_32)
        self.uc.mem_map(BASE, SIZE)
        self.uc.mem_map(SCRATCH, 0x200000)
        for base, _, _, _, _, mem in img.objects:
            self.uc.mem_write(base, bytes(mem))
        self.start = bytes(self.uc.mem_read(BASE, SIZE))
        self.names = {}
        for table in (symbols.replace("symbols_", "names_"), symbols):        # the names found by comparing with other programs, then ours
            with open(table, encoding="utf-8") as f:
                self.names.update((r["name"].rstrip("?"), int(r["address"], 16)) for r in csv.DictReader(f, delimiter="\t"))
        # The C library loads es from ds, so there have to be segments: flat ones, for code and data
        self.uc.mem_write(GDT, struct.pack("<3Q", 0, 0x00CF9B000000FFFF, 0x00CF93000000FFFF))
        self.uc.reg_write(UC_X86_REG_GDTR, (0, GDT, 23, 0))
        self.uc.reg_write(UC_X86_REG_CS, 8)
        for r in (UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_SS):
            self.uc.reg_write(r, 16)

    def reset(self):
        self.uc.mem_write(BASE, self.start)

    def address(self, name):
        if isinstance(name, int):
            return name
        return int(name[4:], 16) if name.startswith("sub_") and name not in self.names else self.names[name]

    def hook(self, name, f, pops=0):
        """pops: arguments on the stack that the function itself removes. If f returns False, the function runs after all; a pair (esp, eip): go on there"""
        a = self.address(name)

        def run(uc, address, size, data):
            esp = uc.reg_read(UC_X86_REG_ESP)
            r = f(self)
            if r is False:
                return
            if isinstance(r, tuple):
                uc.reg_write(UC_X86_REG_ESP, r[0])
                uc.reg_write(UC_X86_REG_EIP, r[1])
                return
            if r is not None:
                uc.reg_write(UC_X86_REG_EAX, r & 0xFFFFFFFF)
            uc.reg_write(UC_X86_REG_ESP, esp + 4 + 4 * pops)
            uc.reg_write(UC_X86_REG_EIP, self.u32(esp))

        if a >= STOP:
            self.uc.mem_write(a, b"\x90")
        self.uc.hook_add(UC_HOOK_CODE, run, begin=a, end=a)

    def skip(self, name, pops=0):
        """the function does nothing and returns 0: much faster than a hook"""
        self.uc.mem_write(self.address(name), b"\x31\xC0" + (b"\xC2" + struct.pack("<H", 4 * pops) if pops else b"\xC3"))

    def arg(self, i):
        return self.uc.reg_read(ARGS[i])

    def call(self, name, *regs, stack=()):
        esp = STACK - 4 * (len(stack) + 1)
        # a stack without remains of earlier calls: a variable that isn't set reads as 0
        self.uc.mem_write(STACK - 0x1000, bytes(0x1000))
        self.uc.mem_write(esp, struct.pack("<%dI" % (len(stack) + 1), STOP, *[x & 0xFFFFFFFF for x in stack]))
        self.uc.reg_write(UC_X86_REG_ESP, esp)
        for r in (UC_X86_REG_ESI, UC_X86_REG_EDI, UC_X86_REG_EBP):
            self.uc.reg_write(r, 0x7777)
        for i, r in enumerate(ARGS):
            self.uc.reg_write(r, regs[i] & 0xFFFFFFFF if i < len(regs) else 0x7777)
        try:
            self.uc.emu_start(self.address(name), STOP, count=2000000)
        except UcError as e:
            raise RuntimeError("%s%r %r: %s at %#x" % (name, regs, stack, e, self.uc.reg_read(UC_X86_REG_EIP)))
        if self.uc.reg_read(UC_X86_REG_EIP) != STOP:
            raise RuntimeError("%s doesn't end" % name)
        return self.uc.reg_read(UC_X86_REG_EAX)

    def read(self, a, n):
        return bytes(self.uc.mem_read(a, n))

    def write(self, a, data):
        self.uc.mem_write(a, data)

    def u32(self, a):
        return struct.unpack("<I", self.uc.mem_read(a, 4))[0]

    def cstr(self, a):
        out = b""
        while b"\0" not in out:
            out += self.read(a + len(out), 32)
        return out[:out.index(b"\0")]
