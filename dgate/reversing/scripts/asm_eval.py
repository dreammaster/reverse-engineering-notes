"""
Evaluates functions of the exported listing symbolically, for digest_handlers.py.

A function is run with some inputs known (the phase in eax, the verb in current_verb) and the rest unknown.
Known comparisons are decided, unknown ones split the run in two. Two ways of running:

    Evaluator.tree(...)   what happens, as nested conditions, for reading
    Evaluator.reach(...)  every instruction that can be reached, for completeness; doesn't remember earlier conditions,
                          so it can only find too much, never too little

Values are ints or tuples:
    ("m", address, size)     memory          ("l", offset, size)  local variable
    ("&", address)           address         ("call", name, args) result of a call
    ("cond", op, a, b)       comparison      ("op", name, a, b)   arithmetic
    ("arg", register)        an input        ("?", n)             unknown
    ("old", value)           what the value was before the last change
    ("scan", table, count, x)  what `repne scasw` leaves in ecx
    ("deref", operand, size) indexed memory  ("lea", operand)     its address; operand = (text with {}, register values...)
"""
import re

REGS = {}
for _full, _w, _lo, _hi in (("eax", "ax", "al", "ah"), ("ebx", "bx", "bl", "bh"), ("ecx", "cx", "cl", "ch"), ("edx", "dx", "dl", "dh")):
    REGS.update({_full: (_full, 4), _w: (_full, 2), _lo: (_full, 1), _hi: (_hi, 1)})
for _full, _w in (("esi", "si"), ("edi", "di"), ("ebp", "bp")):
    REGS.update({_full: (_full, 4), _w: (_full, 2)})
SIZE = {"byte": 1, "word": 2, "dword": 4}
NEGATE = {"==": "!=", "!=": "==", "<": ">=", ">=": "<", ">": "<=", "<=": ">"}
JCC = dict(jz="==", jnz="!=", jb="<", jnb=">=", ja=">", jbe="<=", jl="<", jge=">=", jg=">", jle="<=", js="<", jns=">=")
SETCC = {"set" + k[1:]: v for k, v in JCC.items()}
ARG_REGS = ("eax", "edx", "ebx", "ecx")
INF = 1 << 40


def number(s):
    """IDA's notation: 0F00C00AEh, 17h, 5, 'x'; None if s isn't a number"""
    s = s.strip()
    if re.fullmatch(r"-?[0-9][0-9A-F]*h", s):
        return int(s[:-1], 16)
    if re.fullmatch(r"-?[0-9]+", s):
        return int(s)
    if re.fullmatch(r"'.'", s):
        return ord(s[1])
    return None


class Listing:
    """The instructions of an exported .asm file, and addresses of all names that have one."""

    def __init__(self, path, symbols):
        self.code = []          # (mnemonic, [operands]) or ("data",)
        self.labels = {}        # label -> index into code
        self.func_of = []       # function name per instruction, None outside of functions
        self.funcs = {}         # name -> index
        self.tables = {}        # jump table -> labels
        self.width = {}         # variable -> bytes, as defined in the listing
        self.addr = dict(symbols)
        self.name = {a: n for n, a in symbols.items()}
        cur = table = None
        for line in open(path, encoding="utf-8", errors="replace"):
            code = line.rstrip("\n")
            if code.startswith(";") or not code.strip():
                continue
            code = self._strip_comment(code)
            if not code.strip():
                continue
            m = re.match(r"(jpt_\w+)\s+dd ", code)
            if m:
                table = self.tables[m.group(1)] = []
            elif not re.match(r"\s+dd offset", code):
                table = None
            if table is not None:
                table += re.findall(r"offset ([\w?$@]+)", code)
            m = re.match(r"([\w?$@]+)\s+proc\b", code)
            if m:
                cur = m.group(1)
                self.labels[cur] = self.funcs[cur] = len(self.code)
                continue
            if re.match(r"[\w?$@]+\s+endp\b", code):
                cur = None
                continue
            m = re.match(r"([\w?$@]+):\s*$", code)
            if m:
                self.labels[m.group(1)] = len(self.code)
                continue
            if not code[:1].isspace():
                m = re.match(r"(\S+)\s+(db|dw|dd)\s", code)
                if m:
                    self.width[m.group(1)] = {"db": 1, "dw": 2, "dd": 4}[m.group(2)]
                if not re.match(r"\S+\s*=", code):
                    self._add(("data",), cur)
                continue
            code = code.strip()
            if not code:
                continue
            mn, _, rest = code.partition(" ")
            if mn in ("db", "dw", "dd", "align", "dq") or mn.startswith("assume"):
                self._add(("data",), cur)
                continue
            self._add((mn, [o.strip() for o in self._split(rest)]), cur)

    def _add(self, ins, func):
        if ins != ("data",) or not self.code or self.code[-1] != ins:
            self.code.append(ins)
            self.func_of.append(func)

    @staticmethod
    def _strip_comment(s):
        q = None
        for i, c in enumerate(s):
            if q:
                q = None if c == q else q
            elif c in "'\"" and s[i:i + 3] != "';'":
                q = c if c in s[i + 1:] else None
            elif c == ";" and s[i - 1:i + 2] != "';'":
                return s[:i].rstrip()
        return s

    @staticmethod
    def _split(s):
        return [x for x in re.split(r",(?!')", s) if x.strip()]

    def canonical(self, name):
        """the name of the symbol table for a function the listing still has as sub_XXXX"""
        return self.name.get(self.address_of(name), name) if name.startswith("sub_") else name

    def address_of(self, name):
        if name in self.addr:
            return self.addr[name]
        m = re.fullmatch(r"(?:sub|loc|locret|byte|word|dword|unk|off|asc|stru|funcs|flt|dbl|jpt|def|qword|algn)_([0-9A-F]+)", name)
        return int(m.group(1), 16) if m else None


class State:
    __slots__ = ("regs", "stack", "mem", "locals", "flags", "limits", "prologue")

    def __init__(self):
        self.regs, self.stack, self.mem, self.locals, self.flags, self.limits, self.prologue = {}, [], {}, {}, None, {}, True

    def copy(self):
        s = State.__new__(State)
        s.regs, s.stack, s.mem, s.locals = dict(self.regs), list(self.stack), dict(self.mem), dict(self.locals)
        s.flags, s.limits, s.prologue = self.flags, dict(self.limits), self.prologue
        return s

    def key(self, limits=True):
        return (frozenset(self.regs.items()), tuple(self.stack), frozenset(self.mem.items()), frozenset(self.locals.items()), self.flags,
                frozenset(self.limits.items()) if limits else None)


class TooBig(Exception):
    pass


class Evaluator:
    def __init__(self, listing, pure, silent, sticky, cdecl):
        """pure: functions that change nothing (conditions stay known after them); silent: those of
        them that are only of interest for their result; sticky: addresses that keep
        their value in calls; cdecl: functions with arguments on the stack"""
        self.l, self.pure, self.silent, self.sticky, self.cdecl = listing, pure, silent, sticky, cdecl
        self.arity_cache, self.pops = {}, {}
        self.unknown = 0
        self.rounds = 30, 100       # visits of an instruction before reach() forgets what changes, and everything

    # ---- operands -------------------------------------------------------------------------------
    def fresh(self, ip):
        return "?", ip

    def data_address(self, op):
        """address of an operand like `dword ptr X+2`, `ds:X`, or None; X may be anything with a known address"""
        op = re.sub(r"^(?:(?:byte|word|dword) ptr )?(?:ds:|cs:)?", "", op)
        m = re.fullmatch(r"\(?([\w?$@]+?)([+-][0-9A-F]+h?)?\)?", op)
        if not m or number(m.group(1)) is not None:
            return None
        a = self.l.address_of(m.group(1))
        if a is None:
            return None
        return a + (number(m.group(2).lstrip("+")) if m.group(2) else 0)

    def size(self, op, other=None):
        m = re.match(r"(byte|word|dword) ptr ", op)
        if m:
            return SIZE[m.group(1)]
        if op in REGS:
            return REGS[op][1]
        if other in REGS:
            return REGS[other][1]
        m = re.search(r"\b(byte|word|dword)_", op)
        if m:
            return SIZE[m.group(1)]
        m = re.search(r"[A-Za-z_?$@][\w?$@]*", re.sub(r"\b[dc]s:", "", op))
        return self.l.width.get(m.group(0), 4) if m else 4

    def local(self, op):
        m = re.fullmatch(r"(?:(?:byte|word|dword) ptr )?\[esp\+(?:[0-9A-F]+h?\+)?(var|arg)_([0-9A-F]+)([+-][0-9A-F]+h?)?\]", op)
        if not m:
            return None
        off = int(m.group(2), 16)
        return (4 + off if m.group(1) == "arg" else -off) + (number(m.group(3).lstrip("+")) if m.group(3) else 0)

    def read(self, st, op, ip, other=None):
        n = number(op)
        if n is not None:
            return n & 0xFFFFFFFF if n < 0 else n
        if op in REGS:
            r = REGS[op][0]
            if len(r) == 2 and r not in st.regs and isinstance(st.regs.get("e%sx" % r[0]), int):
                return st.regs["e%sx" % r[0]] >> 8 & 0xFF
            return st.regs.get(r, ("arg", r) if len(r) == 3 else ("?", r))
        if op.startswith("offset "):
            a = self.data_address(op[7:])
            return ("&", a) if a is not None else ("name", op[7:])
        size = self.size(op, other)
        off = self.local(op)
        if off is not None:
            return st.locals.get(off, ("l", off, size))
        a = self.data_address(op)
        if a is not None:
            return self.load(st, a, size)
        return ("deref", self.normal(st, op), size)

    def load(self, st, a, size):
        if a in st.mem:
            return st.mem[a]
        return "m", a, size

    def normal(self, st, op):
        """an indexed operand: its text with {} for the registers, and their values"""
        op = re.sub(r"^(?:byte|word|dword) ptr ", "", op)
        vals = []

        def put(m):
            vals.append(st.regs.get(m.group(1), ("arg", m.group(1))))
            return "{}"
        return (re.sub(r"\b(e(?:[abcd]x|[sd]i|bp))\b", put, op),) + tuple(vals)

    @staticmethod
    def known(st, v):
        """the number, if the conditions so far leave only one"""
        lim = st.limits.get(v) if isinstance(v, tuple) else None
        return lim[0] if isinstance(lim, tuple) and lim[0] == lim[1] else v

    @staticmethod
    def bounded(v, ip):
        """v, or an unknown if the expression has grown large, as it does in loops"""
        n, todo = 0, [v]
        while todo:
            x = todo.pop()
            if isinstance(x, tuple):
                n += 1
                if n > 60:
                    return "?", ip
                todo.extend(x)
        return v

    def write(self, st, op, v, ip):
        """returns an effect for writes to globals"""
        v = self.bounded(v, ip)
        if op in REGS:
            r, size = REGS[op]
            st.regs[r] = v
            if size >= 2:
                st.regs.pop(r[1] + "h", None)
            return None
        off = self.local(op)
        if off is not None:
            st.locals[off] = v
            return None
        a = self.data_address(op)
        if a is not None:
            new = ("m", a, self.size(op))
            effect = "set", new, v
            self.age(st, lambda x: x[:2] == ("m", a), v, new)
            if isinstance(v, int):
                st.mem[a] = v
            else:
                st.mem.pop(a, None)         # from here on the variable itself stands for the value
            for k in [k for k in st.limits if self.mentions(k, a)]:
                del st.limits[k]
            return effect
        return "set", ("deref", self.normal(st, op), self.size(op)), v

    def age(self, st, changed, value=None, new=None):
        """Marks values in registers and on the stack that were read before a change with ("old", value);
        those that are the new value become the variable."""
        def mark(v):
            if not isinstance(v, tuple) or not v or v[0] == "old":
                return v
            if v[0] in ("m", "call") and changed(v):
                return "old", v
            return tuple(map(mark, v))

        def update(v):
            return new if new and not isinstance(v, int) and v == value else mark(v)
        for d in (st.regs, st.locals):
            for k in d:
                if isinstance(d[k], tuple):
                    d[k] = update(d[k])
        st.stack = [update(v) if isinstance(v, tuple) else v for v in st.stack]
        if st.flags:
            st.flags = tuple(map(update, st.flags))

    def mentions(self, v, a):
        return isinstance(v, tuple) and (v[:2] == ("m", a) or any(self.mentions(x, a) for x in v[1:]))

    # ---- calls ----------------------------------------------------------------------------------
    def arity(self, name):
        """argument registers of a function"""
        if name not in self.arity_cache:
            # the functions it can reach that aren't known yet; they may call each other, so solve them together
            group, todo = {}, [name]
            while todo:
                f = todo.pop()
                if f not in group and f not in self.arity_cache:
                    group[f] = self.summary(f)
                    todo += [c for c, _ in group[f][1]]
            uses = {f: set(used) for f, (used, _) in group.items()}
            changed = True
            while changed:
                changed = False
                for f, (_, calls) in group.items():
                    for c, free in calls:
                        new = (set(self.arity_cache[c]) if c in self.arity_cache else set(self.first(uses[c]))) & free - uses[f]
                        if new:
                            uses[f] |= new
                            changed = True
            for f in group:
                self.arity_cache[f] = self.first(uses[f])
        return self.arity_cache[name]

    @staticmethod
    def first(used):
        """Watcom fills eax, edx, ebx, ecx in this order"""
        return ARG_REGS[:max([ARG_REGS.index(r) + 1 for r in used] or [0])]

    def summary(self, name):
        """(registers a function reads before it writes them, {(called function, registers not written before)});
        saving a register isn't reading"""
        used, pushed, popped, calls = set(), set(), set(), set()
        seen, todo = set(), [(self.l.funcs[name], frozenset())] if name in self.l.funcs else []
        while todo and len(seen) < 3000:
            ip, written = todo.pop()
            if (ip, written) in seen or ip >= len(self.l.code):
                continue
            seen.add((ip, written))
            ins = self.l.code[ip]
            mn, ops = ins[0], ins[1] if len(ins) > 1 else []
            if mn in ("data", "retn", "retf"):
                continue
            if mn == "push" and ops[0] in ARG_REGS:
                if ops[0] not in written:
                    pushed.add(ops[0])
            elif mn == "pop":
                popped.add(ops[0])
                written = written | {ops[0]}
            elif mn == "call":
                if not ops[0].startswith("__"):     # C runtime, has calling conventions of its own
                    calls.add((ops[0], frozenset(ARG_REGS) - written))
                written = written | {"eax"}
            else:
                zero = mn in ("xor", "sub") and len(ops) == 2 and ops[0] == ops[1]
                for i, op in enumerate(ops):
                    if not zero and not (i == 0 and mn in ("mov", "movsx", "movzx", "lea") and op in REGS) and not mn.startswith("j"):
                        used |= {"e%sx" % r[-2] for r in re.findall(r"\b(e?[abcd][xlh])\b", op)} - written
                if ops and ops[0] in REGS and mn not in ("cmp", "test"):
                    full = REGS[ops[0]][0]
                    written = written | {full if len(full) == 3 else "e%sx" % full[0]}
            if mn == "jmp":
                todo += [(t, written) for t in set(self.targets(ops[0]))]
                continue
            if mn in JCC:
                todo += [(t, written) for t in self.targets(ops[0])]
            todo.append((ip + 1, written))
        # a register that is pushed and never popped is an argument kept on the stack
        return used | pushed - popped, calls

    def targets(self, op, st=None):
        op = re.sub(r"^(short|near ptr|far ptr) ", "", op)
        if op in self.l.labels:
            return [self.l.labels[op]]
        m = re.fullmatch(r"cs:(jpt_[0-9A-F]+)\[(e..)\*4\]", op)
        if m:
            idx = st.regs.get(m.group(2)) if st else None
            table = [self.l.labels[x] for x in self.l.tables.get(m.group(1), []) if x in self.l.labels]
            if isinstance(idx, int):
                return [table[idx]] if idx < len(table) else []
            return table
        return []

    def popped(self, name):
        """number of stack arguments that a function removes with `retn N`"""
        if name not in self.pops:
            self.pops[name] = 0
            seen, todo = set(), [self.l.funcs[name]] if name in self.l.funcs else []
            while todo and len(seen) < 3000:
                ip = todo.pop()
                if ip in seen or ip >= len(self.l.code) or self.l.code[ip][0] == "data":
                    continue
                seen.add(ip)
                mn, ops = self.l.code[ip]
                if mn == "retn":
                    self.pops[name] = (number(ops[0]) or 0) // 4 if ops else 0
                    break
                if mn == "jmp" or mn in JCC:
                    todo += self.targets(ops[0])
                if mn != "jmp":
                    todo.append(ip + 1)
        return self.pops[name]

    def stack_args(self, st, ip):
        """arguments of a cdecl call: as many as the next `add esp` removes"""
        n, i, steps = None, ip + 1, 0
        while steps < 14 and i < len(self.l.code):
            ins = self.l.code[i]
            if ins[0] == "add" and ins[1][0] == "esp":
                n = number(ins[1][1]) // 4
                break
            if ins[0] in ("call", "data", "retn", "pop") or ins[0] in JCC:
                break
            if ins[0] == "jmp":
                t = self.targets(ins[1][0])
                if len(t) != 1:
                    break
                i = t[0]
            else:
                i += 1
            steps += 1
        out = []
        for v in reversed(st.stack):
            if v == "saved" or n is not None and len(out) == n:
                break
            out.append(v)
        return tuple(out)

    def call(self, st, op, ip):
        name = self.l.canonical(op)
        if op in REGS or not re.fullmatch(r"[\w?$@]+", op):
            name = "indirect"
            args = (self.read(st, op, ip) if op in REGS else ("deref", self.normal(st, op), 4),)
        else:
            args = tuple(st.regs.get(r, ("arg", r)) for r in self.arity(op))
        if name in self.cdecl:
            args = self.stack_args(st, ip)
        n = self.popped(op)
        if n:           # further arguments on the stack, which the function removes
            args += tuple(reversed(st.stack[-n:]))
            del st.stack[-n:]
        args = tuple(self.known(st, a) for a in args)
        v = ("call", name, args) if name in self.pure and name not in ("rand_",) else ("call", name, args, ip)
        if name not in self.pure:
            for a in [a for a in st.mem if a not in self.sticky]:
                del st.mem[a]
            st.limits = {k: x for k, x in st.limits.items() if self.stable(k)}
            self.age(st, lambda x: x[0] == "m" and x[1] not in self.sticky or x[0] == "call" and len(x) == 3 and x[1] != "print_obj")
        st.regs["eax"] = self.bounded(v, ip)
        st.regs.pop("ah", None)
        return None if name in self.silent else ("call", name, args)

    def stable(self, v):
        """does the value survive a call of unknown effect?"""
        if not isinstance(v, tuple) or not v:
            return True
        if isinstance(v[0], tuple):         # a comparison of two values
            return all(map(self.stable, v))
        if v[0] == "m":
            return v[1] in self.sticky
        if v[0] == "deref":
            return False
        if v[0] == "call":                  # the result of a query may change, the result of a certain call doesn't
            return len(v) == 4
        return all(map(self.stable, v[1:]))

    # ---- one instruction ------------------------------------------------------------------------
    def step(self, st, ip):
        """Executes the instruction in place. Returns (effect or None, next) where next is an index, None after a
        return, ("jump", [targets]) or ("branch", (op, a, b), target, fall through)."""
        ins = self.l.code[ip]
        mn = ins[0]
        if mn == "data":
            return ("stop", "runs into data"), None
        ops = ins[1]
        if mn != "push" and not (mn == "sub" and ops[0] == "esp"):
            st.prologue = False
        nxt = ip + 1
        if mn in ("retn", "retf"):
            return ("ret", self.known(st, st.regs.get("eax", ("arg", "eax")))), None
        if mn == "jmp":
            t = self.targets(ops[0], st)
            if not t or ops[0] in self.l.funcs and ops[0] != self.l.func_of[ip]:
                # a jump to another function is a call followed by a return
                e = self.call(st, ops[0], ip)
                return e, ("ret",)
            return None, t[0] if len(t) == 1 else ("jump", t, st.regs.get(re.search(r"\[(e..)", ops[0]).group(1)))
        if mn in JCC:
            t = self.targets(ops[0])
            if st.flags is None or not t:
                return None, ("branch", (JCC[mn], ("?", ip), 0), t[0] if t else nxt, nxt)
            a, b = st.flags
            return None, ("branch", (JCC[mn], a, b), t[0], nxt)
        if mn == "call":
            return self.call(st, ops[0], ip), nxt
        if mn == "push":
            st.stack.append("saved" if st.prologue and re.fullmatch(r"e[a-d]x|e[sd]i|ebp", ops[0]) else self.read(st, ops[0], ip))
            return None, nxt
        if mn == "pop":
            v = st.stack.pop() if st.stack else ("?", ip)
            return self.write(st, ops[0], ("?", ops[0]) if v == "saved" else v, ip), nxt
        if mn in ("add", "sub") and ops[0] == "esp":
            n = (number(ops[1]) or 0) // 4
            if mn == "sub":
                st.stack += ["saved"] * n
            else:
                del st.stack[max(0, len(st.stack) - n):]
            return None, nxt
        if mn in ("cmp", "test"):
            a, b = self.read(st, ops[0], ip, ops[1]), self.read(st, ops[1], ip, ops[0])
            if mn == "test":
                a, b = (a, 0) if ops[0] == ops[1] else (self.arith("&", a, b), 0)
            elif isinstance(b, int) and self.size(ops[0], ops[1]) < 4:
                b &= (1 << 8 * self.size(ops[0], ops[1])) - 1
            st.flags = (a, b)
            return None, nxt
        if mn == "repne" and ops == ["scasw"]:
            # search for ax in a table of words; ecx is then used as the index of a switch
            st.regs["ecx"] = ("scan", st.regs.get("edi"), st.regs.get("ecx"), st.regs.get("eax"))
            st.flags = (("?", ip), 0)
            return None, nxt
        if mn in ("nop", "cld", "std"):
            return None, nxt
        if mn in ("mov", "movsx", "movzx"):
            return self.write(st, ops[0], self.read(st, ops[1], ip, ops[0]), ip), nxt
        if mn == "lea":
            v = self.normal(st, ops[1])
            if len(v) > 1 and all(isinstance(x, int) for x in v[1:]):
                text = v[0]
                for x in v[1:]:
                    text = text.replace("{}", str(x), 1)
                m = re.fullmatch(r"\[(\d+(?:[+*-](?:[0-9A-F]+h|\d+))*)\]", text)
                if m:           # all known
                    v = eval(re.sub(r"([0-9A-F]+)h", lambda k: str(int(k[1], 16)), m[1])) & 0xFFFFFFFF
                    return self.write(st, ops[0], v, ip), nxt
            return self.write(st, ops[0], ("lea", v), ip), nxt
        if mn in ("cwde", "cbw"):
            return None, nxt
        if mn == "cdq":
            st.regs["edx"] = ("?", ip)
            return None, nxt
        if mn in SETCC:
            a, b = st.flags or (("?", ip), 0)
            r = self.decide(SETCC[mn], a, b, {})
            return self.write(st, ops[0], int(r) if r is not None else ("cond", SETCC[mn], a, b), ip), nxt
        if mn in ("inc", "dec"):
            a = self.read(st, ops[0], ip)
            v = self.arith("+" if mn == "inc" else "-", a, 1)
            st.flags = (v, 0)
            return self.write(st, ops[0], v, ip), nxt
        sym = {"add": "+", "sub": "-", "and": "&", "or": "|", "xor": "^", "shl": "<<", "shr": ">>", "sar": ">>", "imul": "*"}.get(mn)
        if sym and len(ops) >= 2:
            if mn in ("xor", "sub") and ops[0] == ops[1]:
                v = 0
            else:
                a = self.read(st, ops[-2], ip, ops[-1])
                b = self.read(st, ops[-1], ip, ops[0])
                v = self.arith(sym, a, b, st)
            st.flags = (v, 0)
            return self.write(st, ops[0], v, ip), nxt
        if mn == "neg":
            return self.write(st, ops[0], self.arith("-", 0, self.read(st, ops[0], ip)), ip), nxt
        if mn in ("div", "idiv"):
            a, b = st.regs.get("eax", ("arg", "eax")), self.read(st, ops[0], ip)
            st.regs["eax"], st.regs["edx"] = self.bounded(("op", "/", a, b), ip), self.bounded(("op", "%", a, b), ip)
            return None, nxt
        if ops and ops[0] in REGS:
            self.write(st, ops[0], ("?", ip), ip)
        self.unknown += 1
        return None, nxt

    def arith(self, sym, a, b, st=None):
        if isinstance(a, int) and isinstance(b, int):
            v = {"+": a + b, "-": a - b, "&": a & b, "|": a | b, "^": a ^ b, "<<": a << (b & 31), "*": a * b,
                 ">>": (a - (1 << 32) if a >> 31 & 1 else a) >> (b & 31)}[sym]
            return v & 0xFFFFFFFF
        if sym == ">>" and b == 16 and a[0] in ("m", "l") and a[2] == 4:
            # a signed word is read as the upper half of the dword that ends with it
            if a[0] == "m":
                return self.load(st, a[1] + 2, 2) if st else ("m", a[1] + 2, 2)
            return st.locals.get(a[1] + 2, ("l", a[1] + 2, 2)) if st else ("l", a[1] + 2, 2)
        if sym == "-" and isinstance(b, int) and (-b & 0xFFFFFFFF) >> 24 == 0xF0:
            return "op", "+", a, -b & 0xFFFFFFFF         # message id + 0 or 1
        if sym == "&" and b in (0xFF, 0xFFFF):
            return a
        if b == 0 and sym in ("+", "-", "|", "^", "<<", ">>"):
            return a
        return "op", sym, a, b

    # ---- conditions -----------------------------------------------------------------------------
    def simplify(self, op, a, b):
        """cond compared with 0 or 1 is the condition itself"""
        while isinstance(a, tuple) and a[0] == "cond" and b in (0, 1) and op in ("==", "!="):
            truth = (op == "==") == (b == 1)
            op, a, b = (a[1] if truth else NEGATE[a[1]]), a[2], a[3]
        if isinstance(a, int) and not isinstance(b, int):
            op, a, b = {"<": ">", ">": "<", "<=": ">=", ">=": "<="}.get(op, op), b, a
        return op, a, b

    def decide(self, op, a, b, limits):
        op, a, b = self.simplify(op, a, b)
        if a == b:
            return op in ("==", "<=", ">=")
        if isinstance(a, tuple) and a[0] == "&" and b == 0:
            return op in ("!=", ">", ">=")
        if not isinstance(b, int):
            r = limits.get((a, b))
            return None if r is None else (r if op == "==" else not r) if op in ("==", "!=") else None
        lo, hi, no = (a, a, frozenset()) if isinstance(a, int) else limits.get(a, (-INF, INF, frozenset()))
        if op in ("==", "!="):
            r = True if lo == hi == b else False if b < lo or b > hi or b in no else None
            return r if r is None or op == "==" else not r
        if op in (">", "<="):
            r = True if lo > b else False if hi <= b else None
            return r if r is None or op == ">" else not r
        r = True if hi < b else False if lo >= b else None
        return r if r is None or op == "<" else not r

    def assume(self, st, op, a, b):
        op, a, b = self.simplify(op, a, b)
        if not isinstance(b, int):
            if op in ("==", "!="):
                st.limits[a, b] = op == "=="
            return
        lo, hi, no = st.limits.get(a, (-INF, INF, frozenset()))
        if op == "==":
            lo = hi = b
        elif op == "!=":
            no = no | {b}
        elif op == "<":
            hi = min(hi, b - 1)
        elif op == "<=":
            hi = min(hi, b)
        elif op == ">":
            lo = max(lo, b + 1)
        else:
            lo = max(lo, b)
        while lo in no:
            lo += 1
        while hi in no:
            hi -= 1
        st.limits[a] = (lo, hi, no)

    # ---- running --------------------------------------------------------------------------------
    def tree(self, ip, st, budget=6000):
        """[effect..., ("if", (op, a, b), [then], [else])] with common endings moved behind the condition"""
        self.left, self.memo = budget, {}
        return self._tree(ip, st, {})

    def _tree(self, ip, st, visits):
        out = []
        while True:
            self.left -= 1
            if self.left < 0:
                raise TooBig
            visits[ip] = visits.get(ip, 0) + 1
            if visits[ip] > 2:
                return out + [("loop",)]
            e, n = self.step(st, ip)
            if e:
                out.append(e)
                if e[0] in ("ret", "stop"):
                    return out
            if n == ("ret",):
                return out + [("ret", st.regs["eax"])]
            if isinstance(n, int):
                ip = n
                continue
            if n[0] == "jump":
                cases = {}
                for i, t in enumerate(n[1]):
                    cases.setdefault(t, []).append(i)
                return out + [("switch", n[2], [(tuple(c), self._sub(t, st.copy(), visits)) for t, c in cases.items()])]
            _, (op, a, b), target, fall = n
            r = self.decide(op, a, b, st.limits)
            if r is not None:
                ip = target if r else fall
                continue
            op, a, b = self.simplify(op, a, b)
            yes, no = st, st.copy()
            self.assume(yes, op, a, b)
            self.assume(no, NEGATE[op], a, b)
            x = self._sub(target, yes, visits)
            y = self._sub(fall, no, visits)
            if op in ("!=", ">", ">="):
                op, x, y = NEGATE[op], y, x
            tail = []
            while x and y and x[-1] == y[-1]:
                tail.insert(0, x[-1])
                x, y = x[:-1], y[:-1]
            if x or y:
                out.append(("if", (op, a, b), x, y))
            return out + tail

    def _sub(self, ip, st, visits):
        k = (ip, st.key())
        if k not in self.memo:
            self.memo[k] = self._tree(ip, st, dict(visits))
        return self.memo[k]

    @staticmethod
    def widen(st, old):
        for a, b in ((st.regs, old.regs), (st.locals, old.locals), (st.mem, old.mem)):
            for k in a:
                if a[k] != b.get(k):
                    a[k] = b[k] = ("?", "loop")
        for i in range(len(st.stack)):
            if i >= len(old.stack) or st.stack[i] != old.stack[i]:
                st.stack[i] = ("?", "loop")

    def reach(self, ip, st):
        """(set of reached indices, list of effects, set of compared values)"""
        seen, effects, compared, todo = set(), set(), set(), [(ip, st)]
        reached, count, before = set(), {}, {}
        while todo:
            ip, st = todo.pop()
            while True:
                count[ip] = count.get(ip, 0) + 1
                if count[ip] == self.rounds[0]:
                    before[ip] = st.copy()
                elif count[ip] > self.rounds[0]:
                    # a loop: forget what differs from an earlier round
                    self.widen(st, before[ip])
                if count[ip] > self.rounds[1]:
                    st.regs = {k: ("?", "loop") for k in st.regs}
                    st.locals = {k: ("?", "loop") for k in st.locals}
                    st.mem = {k: v for k, v in st.mem.items() if k in self.sticky}
                    st.stack = [("?", "loop")] * len(before[ip].stack)
                    st.flags = None
                k = (ip, st.key(False))
                if k in seen:
                    break
                seen.add(k)
                reached.add(ip)
                e, n = self.step(st, ip)
                if e:
                    effects.add(e)
                    if e[0] in ("ret", "stop"):
                        break
                if n == ("ret",):
                    break
                if isinstance(n, int):
                    ip = n
                    continue
                if n[0] == "jump":
                    compared.add(("switch", n[2], 0))
                    todo += [(t, st.copy()) for t in set(n[1])]
                    break
                _, (op, a, b), target, fall = n
                compared.add(self.simplify(op, a, b))
                r = self.decide(op, a, b, {})
                if r is None:
                    todo.append((target, st.copy()))
                    ip = fall
                else:
                    ip = target if r else fall
        return reached, effects, compared
