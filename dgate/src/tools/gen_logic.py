"""
Turns the game's own functions (object handlers, verb defaults, exits, timed events, room music) into C++, from what the evaluator behind
the handler digest finds out about them (reversing/scripts/asm_eval.py).

    python src/tools/gen_logic.py OUT            # from dgate/, needs Dgate.asm and Dgate.LE; about half a minute
    python src/tools/gen_logic.py - objh_004     # shows single functions

It was used once: the files in dgate/logic were checked against the original afterwards and are edited by hand. The generator is kept to
show where they come from, and for the functions of conversations. Don't let it write over dgate/logic: OUT is another folder. Functions it can't
do (loops, tables) are listed; they were written by hand, and so was the function before all verbs (run_verb_prehandler, Logic::beforeObjects).

How it differs from the digest: every call that does something is made exactly once, and values that change on the way are kept in local
variables. Conditions with the same outcome are joined to || and &&.
"""
import collections
import concurrent.futures
import multiprocessing
import os
import re
import sys
import threading

sys.dont_write_bytecode = True
sys.path[:0] = ["reversing/scripts", "src/tools"]
import digest_handlers as D
from asm_eval import NEGATE, Evaluator, TooBig, number

import gen_names

QUERIES = {n for n in D.SILENT if n not in ("rand_", "random_pick", "sprintf_", "sound_is_playing", "get_clock?")} | \
          {"sub_27425", "sub_2ED29", "sub_3F705", "sub_40414", "sub_496AE", "sub_4FC91", "sub_50147", "sub_1B4B6", "sub_1E3A0", "sub_591E9"}
# phases whose result somebody looks at
RESULT_PHASES = {1, 2, 3, 4, 5, 6, 0x0F, 0x16, 0x1A, 0x1B, 0x1D, 0x1E}


class Hard(Exception):
    pass


class Builder(Evaluator):
    """Like the digest's evaluator, but ("t", ip...) stands for the result of a call that is made once, or for a value from before a change.
    Nodes: ("call", name, args, t), ("let", t, value), ("set", place, value), ("ret", value), ("if", cond, yes, no), ("switch", value, cases)"""

    def call(self, st, op, ip):
        name = self.l.canonical(op)
        if op in ("eax", "ebx", "ecx", "edx", "esi", "edi", "ebp") or not re.fullmatch(r"[\w?$@]+", op):
            raise Hard("indirect call")
        args = tuple(st.regs.get(r, ("arg", r)) for r in self.arity(op))
        if name in self.cdecl:
            args = self.stack_args(st, ip)
        n = self.popped(op)
        if n:
            args += tuple(reversed(st.stack[-n:]))
            del st.stack[-n:]
        args = tuple(self.known(st, a) for a in args)
        st.regs.pop("ah", None)
        if name in QUERIES:
            st.regs["eax"] = ("call", name, args)
            return None
        if name not in self.pure:
            self.age(st, lambda x: x[0] == "m" and x[1] not in self.sticky or x[0] == "call", ip=ip)
            for a in [a for a in st.mem if a not in self.sticky]:
                del st.mem[a]
            st.limits = {k: x for k, x in st.limits.items() if self.stable(k)}
        t = "t", ip
        st.regs["eax"] = t
        return "call", name, args, t

    def stable(self, v):
        if isinstance(v, tuple) and v and v[0] == "t":
            return True
        if isinstance(v, tuple) and v and v[0] == "call":
            return False
        return super().stable(v)

    def age(self, st, changed, value=None, new=None, ip=None):
        ip = self.ip if ip is None else ip

        def mark(v):
            if not isinstance(v, tuple) or not v or v[0] == "t":
                return v
            if v[0] in ("m", "call") and changed(v):
                t = "t", ip, v
                if ("let", t, v) not in self.lets:
                    self.lets.append(("let", t, v))
                if v in st.limits:
                    st.limits[t] = st.limits[v]
                return t
            return tuple(map(mark, v))

        def update(v):
            return new if new and not isinstance(v, int) and v == value else mark(v)
        for d in (st.regs, st.locals):
            for k in list(d):
                if isinstance(d[k], tuple) and k not in ("esp",):
                    d[k] = update(d[k])
        st.stack = [update(v) if isinstance(v, tuple) else v for v in st.stack]
        if st.flags:
            st.flags = tuple(map(update, st.flags))

    def _tree(self, ip, st, visits):
        out = []
        while True:
            self.left -= 1
            if self.left < 0:
                raise TooBig
            visits[ip] = visits.get(ip, 0) + 1
            if visits[ip] > 1:
                raise Hard("loop")
            self.lets, self.ip = [], ip
            e, n = self.step(st, ip)
            out += self.lets
            if e:
                out.append(e)
                if e[0] == "stop":
                    raise Hard(e[1])
                if e[0] == "ret":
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
                parts = [(tuple(c), self._sub(t, st.copy(), visits)) for t, c in cases.items()]
                if n[2][0] == "scan" and n[2][1][0] == "&":
                    _, (_, words), count, x = n[2]
                    rest = next(y for c, y in parts if 0 in c)
                    return out + [("switch", x, [(tuple(sorted(GAME.img.u16(words + 2 * (count - 1 - i)) for i in c)), y) for c, y in parts if 0 not in c], rest)]
                return out + [("switch", n[2], parts)]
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
            return out + self.join((op, a, b), x, y)

    # A condition is (op, a, b), ("and", c, c...) or ("or", c, c...)
    @staticmethod
    def negate(c):
        if c[0] in ("and", "or"):
            return ({"and": "or", "or": "and"}[c[0]],) + tuple(map(Builder.negate, c[1:]))
        return (NEGATE[c[0]],) + c[1:]

    @staticmethod
    def both(kind, c, d):
        return (kind,) + (c[1:] if c[0] == kind else (c,)) + (d[1:] if d[0] == kind else (d,))

    def join(self, c, x, y):
        if x == y:
            return x
        tail = []
        while x and y and x[-1] == y[-1]:
            tail.insert(0, x[-1])
            x, y = x[:-1], y[:-1]
        # if c: (if d: A else B) else B -> if c and d: A else B, and the like
        for c1, x1, y1 in ((c, x, y), (self.negate(c), y, x)):
            if len(x1) == 1 and x1[0][0] == "if":
                _, d, a, b = x1[0]
                if b == y1:
                    return self.oriented(self.both("and", c1, d), a, b) + tail
                if a == y1:
                    return self.oriented(self.both("and", c1, self.negate(d)), b, a) + tail
        return self.oriented(c, x, y) + tail

    def oriented(self, c, x, y):
        if not x or (y and c[0] in ("!=", ">", ">=") and not (len(x) == 1 and x[0][0] == "ret")):
            c, x, y = self.negate(c), y, x
        return [("if", c, x, y)]


def plain(text):
    """without parentheses around the whole"""
    if text[0] == "(" and text[-1] == ")":
        depth = 0
        for i, c in enumerate(text):
            depth += (c == "(") - (c == ")")
            if depth == 0:
                return text[1:-1] if i == len(text) - 1 else text
    return text


def uses(v, out):
    """the temporaries in a value or node, in out"""
    if isinstance(v, (tuple, list)):
        if len(v) and v[0] == "t":
            out.append(v)
        else:
            for x in v:
                uses(x, out)
    return out


class Writer:
    """C++ for the trees of one function"""

    def __init__(self, game, names):
        self.g, self.n = game, names

    # ---- values ---------------------------------------------------------------------------------
    def value(self, v, kind="n"):
        g = self.g
        if isinstance(v, int):
            v &= 0xFFFFFFFF
            s = v - (1 << 32) if v >> 31 else v
            if v >> 24 == 0xF0:
                return "msg(%d, %d)" % (v >> 16 & 0xFF, v & 0xFFFF)
            if kind == "o" and s == 1:
                return "kPlayer"
            if kind == "o" and s in self.n.objects:
                return "Obj::" + self.n.objects[s]
            if kind == "o" and s == 0:
                return "Obj::None"
            if kind == "v" and s in self.n.verbs:
                return "Verb::" + self.n.verbs[s]
            if kind == "a" and s in self.n.attributes:
                return self.n.attributes[s]
            if kind == "p" and 0 < s < 0x10000:
                return "pic(%d, %d)" % (s >> 8, s & 0xFF)
            if kind == "f":
                return self.n.form(s)
            if kind == "b":
                return "true" if s else "false"
            if kind == "s" and s >= 0x80000:
                return self.n.text(s)
            if kind == "h":
                return "0x%X" % s if s > 9 else str(s)
            return str(s)
        t = v[0]
        if t == "todo":
            return "TODO(%s)" % v[1]
        if t == "t":
            if v not in self.names:
                raise Hard("temporary without a value")
            return self.names[v]
        if t == "inline":
            return self.value(v[1], kind)
        if t == "m":
            return self.n.variable(v[1], v[2])
        if t == "&":
            if kind == "h":
                return "0x%X" % v[1]
            if self.n.is_text(v[1]) or kind == "s":
                return self.n.text(v[1])
            return "0x%X" % v[1]
        if t == "call":
            return self.call(v[1], v[2])
        if t == "cond":
            return "(%s)" % self.cond(v[1:4])
        if t == "op":
            _, op, a, b = v
            if op == ">>" and isinstance(b, int) and isinstance(a, tuple) and a[0] == "op" and a[1] == "-" and a[3] == ("op", ">>", a[2], 31):
                return "(%s / %d)" % (self.value(a[2]), 1 << b)
            if op == "+" and isinstance(b, int) and b >> 24 == 0xF0:
                a, b = b, a
            if op == "+" and isinstance(b, tuple) and b[0] == "cond" and isinstance(a, int):
                return "(%s ? %s : %s)" % (self.cond(b[1:4]), self.value(a + 1), self.value(a))
            return "(%s %s %s)" % (self.value(a), op, self.value(b))
        if t == "deref":
            text = v[1][0]
            # ds:object_table[x-1 + (x-1)*4]: the type of object x
            m = re.match(r"ds:object_table\[", text)
            if m:
                x = [y[1][1] if y[0] == "lea" and y[1][0] == "[{}-1]" else y[2] for y in self.leaves(v)]
                if x and all(y == x[0] for y in x):
                    return self.value(("call", "object_type", (x[0],)))
            m = re.fullmatch(r"\(?([\w]+?)(\+[0-9A-F]+h?)?\)?\[\{\}\*4\]", text)
            a = m and self.g.ev.data_address(m[1] + (m[2] or ""))
            if a:
                cname, more, is_text = gen_names.ENTRIES[a]
                index = self.value(v[1][1])
                index = "%s[%s%s]" % (cname, index[1:-1] if index[0] == "(" and not more and index.count("(") == 1 else index, " + %d" % more if more else "")
                return "text(%s)" % index if is_text else index
        if t == "lea":
            m = re.fullmatch(r"\[\{\}([+-])([0-9A-F]+h?)\]", v[1][0])
            if m:
                return "(%s %s %d)" % (self.value(v[1][1]), m[1], number(m[2]))
        if t == "name" and self.n.label(v[1]):
            return self.value(("&", self.n.label(v[1])), kind)
        raise Hard("value %r" % (v,))

    def leaves(self, v):
        """the terms x-1 in an index into the table of objects"""
        out = []

        def visit(y):
            if isinstance(y, tuple):
                if y[0] == "lea" and y[1][0] == "[{}-1]" or y[0] == "op" and y[1] == "-" and y[3] == 1:
                    out.append(y)
                else:
                    for z in y:
                        visit(z)
        visit(v[1][1:])
        return out

    def call(self, name, args):
        if name == "print_obj":
            verb = ", " + self.value(args[2], "s") if len(args) > 2 and args[2] else ""
            return "name(%s, %s%s)" % (self.value(args[0], "f"), self.value(args[1], "o"), verb)
        if name == "wprintf" and args and args[0] == ("&", 0) :
            raise Hard("text")
        if name == "post_event_value":
            if args[0] == 0x800:
                return "speak(%s)" % self.value(args[1])
            raise Hard("post_event_value")
        if name not in self.n.functions:
            raise Hard("calls " + name)
        cname, kinds = self.n.functions[name]
        if len(args) != len(kinds) and kinds != "*":
            args = args[:len(kinds)] + (0,) * (len(kinds) - len(args))
        if kinds == "*":
            kinds = "s" * len(args)
        return "%s(%s)" % (cname, ", ".join(plain(self.value(a, k)) for a, k in zip(args, kinds)))

    def kind(self, v):
        if v[0] in ("t", "inline"):
            v = self.meaning.get(v, v) if v[0] == "t" else v[1]
        k = self.g.kind(v)
        return "o" if v[0] == "call" and v[1] in ("sub_10872",) else k

    def is_bool(self, v):
        if v[0] == "t":
            v = self.meaning.get(v, v)
        if v[0] == "inline":
            v = v[1]
        if v[0] == "m":
            return v[2] == 1
        return v[0] == "call" and v[1] in self.n.booleans

    def cond(self, c):
        if c[0] in ("and", "or"):
            sep = " && " if c[0] == "and" else " || "
            return sep.join("(%s)" % self.cond(x) if x[0] in ("and", "or") else self.cond(x) for x in c[1:])
        op, a, b = c
        if b == 0 and op in ("==", "!=") and isinstance(a, tuple) and self.is_bool(a):
            return ("!" if op == "==" else "") + self.value(a)
        ka = self.kind(a) if isinstance(a, tuple) else "n"
        kb = self.kind(b) if isinstance(b, tuple) else "n"
        return "%s %s %s" % (self.value(a, kb), op, self.value(b, ka))

    # ---- searches -------------------------------------------------------------------------------
    @staticmethod
    def shifted(v):
        """(x, n) for x + n"""
        if isinstance(v, tuple) and v[0] == "op" and v[1] in "+-" and isinstance(v[3], int):
            n = v[3] - (1 << 32) if v[3] >> 31 else v[3]
            return v[2], n if v[1] == "+" else -n
        if isinstance(v, tuple) and v[0] == "lea":
            m = re.fullmatch(r"\[\{\}([+-])([0-9A-F]+h?)\]", v[1][0])
            if m:
                return v[1][1], number(m[2]) * (1 if m[1] == "+" else -1)
        return v, 0

    def search(self, nodes):
        """A tree of comparisons of one value with numbers, as the compiler makes it for a switch, and jump tables, become
        ("switch", value, [(cases, nodes)], default)."""
        if len(nodes) != 1 or nodes[0][0] not in ("if", "switch"):
            return nodes
        e = nodes[0]
        if e[0] == "if" and (e[1][0] in ("and", "or") or not isinstance(e[1][2], int)):
            return nodes
        x, _ = self.shifted(e[1][1] if e[0] == "if" else e[1])
        points, only_equal = set(), [True]

        def mine(ns):
            """is this still part of the search?"""
            if len(ns) != 1:
                return False
            n = ns[0]
            if n[0] == "if":
                return n[1][0] not in ("and", "or") and isinstance(n[1][2], int) and self.shifted(n[1][1])[0] == x
            return n[0] == "switch" and len(n) == 3 and self.shifted(n[1])[0] == x

        def collect(ns):
            if not mine(ns):
                return
            n = ns[0]
            if n[0] == "if":
                op, a, b = n[1]
                b -= (1 << 32 if b >> 31 else 0) + self.shifted(a)[1]
                points.update((b, b + 1) if op in (">", "<=") else (b,) if op in ("==", "!=") else (b - 1, b))
                only_equal[0] &= op in ("==", "!=")
                collect(n[2])
                collect(n[3])
            else:
                only_equal[0] = False
                k = self.shifted(n[1])[1]
                for cases, y in n[2]:
                    points.update(c - k for c in cases)
                    collect(y)

        def at(ns, p):
            while mine(ns):
                n = ns[0]
                if n[0] == "if":
                    op, a, b = n[1]
                    k = self.shifted(a)[1]
                    v = p + k
                    if k < 0 and op not in ("==", "!="):
                        v &= 0xFFFFFFFF
                    b -= 1 << 32 if b >> 31 and v < 0 else 0
                    ns = n[2] if {"==": v == b, "!=": v != b, "<": v < b, "<=": v <= b, ">": v > b, ">=": v >= b}[op] else n[3]
                else:
                    v = p + self.shifted(n[1])[1]
                    ns = next((y for cases, y in n[2] if v in cases), [])
            return ns

        collect(nodes)
        if len(points) > 200:
            return nodes
        leaves = {p: at(nodes, p) for p in points}
        outside = [at(nodes, q) for p in points for q in (p - 1, p + 1) if q not in points and q >= 0]
        if not outside:
            return nodes
        rest = max(outside, key=outside.count)
        if any(o != rest for o in outside):
            return nodes
        groups = []
        for p in sorted(leaves):
            if leaves[p] != rest:
                for g in groups:
                    if g[1] == leaves[p]:
                        g[0].append(p)
                        break
                else:
                    groups.append(([p], leaves[p]))
        if not groups:
            return rest
        if len(groups) == 1 and len(groups[0][0]) <= 3:
            cond = tuple(("==", x, p) for p in groups[0][0])
            return [("if", cond[0] if len(cond) == 1 else ("or",) + cond, groups[0][1], rest)] if groups[0][1] else \
                   [("if", Builder.negate(cond[0] if len(cond) == 1 else ("or",) + cond), rest, [])]
        if only_equal[0] and sum(len(g[0]) for g in groups) < 4:
            return nodes
        return [("switch", x, [(tuple(c), y) for c, y in groups], rest)]

    def searches(self, nodes):
        out = []
        for e in nodes:
            new = self.search([e])
            for n in new:
                if n[0] == "if":
                    n = ("if", n[1], self.searches(n[2]), self.searches(n[3]))
                elif n[0] == "switch":
                    n = ("switch", n[1], [(c, self.searches(y)) for c, y in n[2]]) + tuple(self.searches(y) for y in n[3:])
                out.append(n)
        return out

    # ---- statements -----------------------------------------------------------------------------
    def prepare(self, nodes):
        """drops values nobody uses, and puts results that are used at once where they are used"""
        while True:
            used = collections.Counter(self.reads(nodes))
            new = self.clean(nodes, used)
            if new == nodes:
                return nodes
            nodes = new

    def reads(self, nodes):
        out = []
        for e in nodes:
            if e[0] == "call":
                uses(e[2], out)
            elif e[0] in ("let", "set"):
                uses(e[2], out)
                if e[0] == "set":
                    uses(e[1], out)
            elif e[0] == "ret":
                uses(e[1], out)
            elif e[0] == "if":
                uses(e[1], out)
                out += self.reads(e[2]) + self.reads(e[3])
            elif e[0] == "switch":
                uses(e[1], out)
                for x in [y for _, y in e[2]] + list(e[3:]):
                    out += self.reads(x)
        return out

    def clean(self, nodes, used):
        out = []
        for i, e in enumerate(nodes):
            if e[0] == "let" and not used[e[1]]:
                continue
            if e[0] == "if":
                x, y = self.clean(e[2], used), self.clean(e[3], used)
                if x == y:
                    out += x
                    continue
                e = ("if", e[1], x, y) if x else ("if", Builder.negate(e[1]), y, x)
            elif e[0] == "switch":
                e = ("switch", e[1], [(c, self.clean(x, used)) for c, x in e[2]]) + tuple(self.clean(x, used) for x in e[3:])
            out.append(e)
        # inline: the only use is in the next statement, together with constants only
        res, i = [], 0
        while i < len(out):
            e = out[i]
            if e[0] in ("call", "let") and i + 1 < len(out):
                t, v = (e[3], ("call",) + e[1:3]) if e[0] == "call" else e[1:3]
                nxt = out[i + 1]
                part = {"if": 1, "ret": 1, "let": 2, "set": 2, "call": 2, "switch": 1}[nxt[0]]
                if used[t] == 1 and t in uses(nxt[part], []) and self.alone(nxt[part], t, e[0] == "let"):
                    nxt = list(nxt)
                    nxt[part] = self.replace(nxt[part], t, ("inline", v))
                    out[i + 1] = tuple(nxt)
                    i += 1
                    continue
            res.append(e)
            i += 1
        return res

    def alone(self, v, t, pure):
        """nothing in v but t can be influenced by t's call"""
        if v == t or not isinstance(v, tuple):
            return True
        if v and v[0] in ("m", "call", "t", "inline"):
            return pure and v[0] != "inline" and (v[0] != "call" or all(self.alone(x, t, pure) for x in v[1:]))
        if v and v[0] in ("and", "or"):
            return self.alone(v[1], t, pure) and t in uses(v[1], [])      # evaluated first
        return all(self.alone(x, t, pure) for x in v)

    def replace(self, v, t, new):
        if v == t:
            return new
        return tuple(self.replace(x, t, new) for x in v) if isinstance(v, tuple) else v

    def meanings(self, nodes):
        for e in nodes:
            if e[0] == "let":
                self.meaning[e[1]] = self.meaning.get(e[2], e[2])
            elif e[0] == "call":
                self.meaning[e[3]] = ("call",) + e[1:3]
            elif e[0] == "if":
                self.meanings(e[2])
                self.meanings(e[3])
            elif e[0] == "switch":
                for x in [y for _, y in e[2]] + list(e[3:]):
                    self.meanings(x)

    def temp(self, t):
        if t not in self.names:
            base = self.n.temp_name(self.meaning.get(t, t))
            k = self.taken[base] = self.taken.get(base, 0) + 1
            self.names[t] = base if k == 1 else "%s%d" % (base, k)
        return self.names[t]

    def ctype(self, t):
        m = self.meaning.get(t, t)
        return "std::string" if m[0] == "call" and m[1] == "print_obj" else "bool" if self.is_bool(t) and m[0] == "call" else "int"

    def begin(self):
        self.names, self.taken, self.meaning, self.declared = {}, {}, {}, set()

    def body(self, nodes, pad, scope=None, last=False):
        """lines; last: falling off the end is the same as return 0"""
        out = []
        for i, e in enumerate(nodes):
            t = {"call": lambda: e[3], "let": lambda: e[1]}.get(e[0], lambda: None)()
            if t is not None:
                left = set(uses([x for x in nodes[i + 1:]], []))
                needed = t in self.all_used
                text = self.value(e[2]) if e[0] == "let" else self.call(e[1], e[2])
                if not needed:
                    out.append(pad + text + ";")
                elif t in self.outer:
                    out.append(pad + "%s = %s;" % (self.temp(t), text))
                else:
                    assert t in left
                    out.append(pad + "const %s %s = %s;" % (self.ctype(t), self.temp(t), text))
            elif e[0] == "set":
                if e[1][0] != "m":
                    raise Hard("indexed write")
                kind = self.kind(e[1])
                place = self.value(e[1])
                x, k = self.shifted(e[2])
                if x == e[1] and k:
                    sign = "+" if k > 0 else "-"
                    out.append(pad + ("%s%s;" % (place, sign * 2) if abs(k) == 1 else "%s %s= %d;" % (place, sign, abs(k))))
                else:
                    out.append(pad + "%s = %s;" % (place, plain(self.value(e[2], kind))))
            elif e[0] == "ret":
                out.append(pad + "return %s;" % plain(self.value(e[1], self.ret_kind)))
            elif e[0] == "if":
                out += self.branches(e, pad, i == len(nodes) - 1)
            elif e[0] == "switch":
                v = e[1]
                kind = self.kind(v) if isinstance(v, tuple) else "n"
                out.append(pad + "switch (%s) {" % self.value(v))
                for cases, x in list(e[2]) + [(None, x) for x in e[3:] if x]:
                    labels = [pad + "case %s:" % self.value(c & 0xFFFFFFFF, kind) for c in cases] if cases else [pad + "default:"]
                    if self.local(x):
                        labels[-1] += " {"
                    out += labels + self.body(x, pad + "\t")
                    if not self.ends(x):
                        out.append(pad + "\tbreak;")
                    if self.local(x):
                        out.append(pad + "}")
                out.append(pad + "}")
            else:
                raise Hard(e[0])
        return out

    def local(self, nodes):
        return any(e[0] in ("call", "let") and (e[3] if e[0] == "call" else e[1]) in self.all_used for e in nodes)

    def ends(self, nodes):
        if nodes and nodes[-1][0] == "switch":
            e = nodes[-1]
            return len(e) == 4 and self.ends(e[3]) and all(self.ends(x) for _, x in e[2])
        return bool(nodes) and (nodes[-1][0] == "ret" or nodes[-1][0] == "if" and self.ends(nodes[-1][2]) and self.ends(nodes[-1][3]))

    def block(self, lines, head, pad):
        """if (...) with braces only where they are needed"""
        one = len(lines) == 1 or len(lines) > 1 and False
        return [pad + head + ("" if one else " {")] + lines + ([] if one else [pad + "}"])

    def branches(self, e, pad, is_last):
        _, c, x, y = e
        a = self.body(x, pad + "\t")
        out = [pad + "if (%s)" % self.cond(c)]
        if self.ends(x) and y:
            # no else after a return
            return self.block(a, "if (%s)" % self.cond(c), pad) + self.body(y, pad)
        parts = [("if (%s)" % self.cond(c), a)]
        while len(y) == 1 and y[0][0] == "if":
            _, c, x, y = y[0]
            parts.append(("else if (%s)" % self.cond(c), self.body(x, pad + "\t")))
        if y:
            parts.append(("else", self.body(y, pad + "\t")))
        out = []
        braces = [len(p) != 1 for _, p in parts]
        for i, (head, lines) in enumerate(parts):
            prefix = pad + ("} " if i and braces[i - 1] else "") + head + (" {" if braces[i] else "")
            out += [prefix] + lines
        if braces[-1]:
            out.append(pad + "}")
        return out

    def section(self, nodes, pad, ret_kind="n"):
        """one independent tree (a case of the switch over phases and verbs)"""
        try:
            return self.section1(nodes, pad, ret_kind)
        except Hard as e:
            return [pad + "return TODO(%s);" % e]

    def section1(self, nodes, pad, ret_kind):
        self.begin()
        self.ret_kind = ret_kind
        nodes = self.prepare(self.searches(self.prepare(nodes)))
        self.meanings(nodes)
        self.all_used = set(self.reads(nodes))
        self.outer = set()
        self.scopes(nodes, set())
        out = []
        for t in sorted(self.outer, key=str):
            out.append(pad + "%s %s%s;" % (self.ctype(t), self.temp(t), {"int": " = 0", "bool": " = false"}.get(self.ctype(t), "")))
        return out + self.body(nodes, pad)

    def scopes(self, nodes, known):
        """finds the temporaries that are used outside of the block that sets them"""
        known = set(known)
        for e in nodes:
            part = {"call": 2, "let": 2, "set": slice(1, 3), "ret": 1, "if": 1, "switch": 1}[e[0]]
            for t in uses(e[part], []):
                if t not in known:
                    self.outer.add(t)
            if e[0] == "if":
                self.scopes(e[2], known)
                self.scopes(e[3], known)
            elif e[0] == "switch":
                for x in [y for _, y in e[2]] + list(e[3:]):
                    self.scopes(x, known)
            if e[0] == "call":
                known.add(e[3])
            elif e[0] == "let":
                known.add(e[1])


GAME = None


def setup():
    global GAME, WRITER
    sys.setrecursionlimit(8000)
    D.setup()
    GAME = D.GAME
    old = GAME.ev
    GAME.ev = Builder(GAME.listing, old.pure, old.silent, old.sticky, old.cdecl)
    GAME.ev.arity_cache.update({"sub_1998B": (), "game_over": (), "rand_": (), "wprintf": ()})
    GAME.ev.lets, GAME.ev.ip = [], 0
    WRITER = Writer(GAME, gen_names.Names(GAME))


def grow(ip, st, budget=None):
    """the tree of one case; what can't be done is ("ret", ("todo", why))"""
    try:
        return GAME.ev.tree(ip, st, budget) if budget else GAME.ev.tree(ip, st)
    except (Hard, TooBig) as e:
        return [("ret", ("todo", str(e) or "too big"))]


def trivial(tree):
    return len(tree) == 1 and tree[0][0] == "ret" and isinstance(tree[0][1], int)


def without_result(nodes):
    out = []
    for e in nodes:
        if e[0] == "ret" and isinstance(e[1], tuple) and e[1][0] == "todo":
            return [e]
        if e[0] == "ret":
            e = ("ret", 0)
        elif e[0] == "if":
            e = ("if", e[1], without_result(e[2]), without_result(e[3]))
            if e[2] == e[3]:
                out += e[2]
                continue
        elif e[0] == "switch":
            e = ("switch", e[1], [(c, without_result(x)) for c, x in e[2]])
        out.append(e)
    return out


def verb_groups(name, regs):
    """[([verbs], tree)]; verbs None = the function doesn't look at the verb"""
    g = GAME
    ip = g.listing.funcs[name]
    plain = Evaluator.reach(g.ev, ip, g.state(regs))
    verb = ("m", g.sym["current_verb"], 4)
    if not any(D.Game.contains(x, verb) for c in plain[2] for x in c[1:]):
        return [(None, grow(ip, g.state(regs)))]
    groups = {}
    for v in sorted(g.verbs):
        tree = grow(ip, g.state(regs, v), 40000)
        groups.setdefault(repr(tree), ([], tree))[0].append(v)
    return list(groups.values())


def function(name):
    """C++ lines of the function's body"""
    g, w = GAME, WRITER
    pad = "\t"
    out = []
    if name.startswith("objh_"):
        phases = collections.OrderedDict()
        default = collections.Counter()
        for ph in D.PHASES:
            if ph in D.VERB_PHASES:
                groups = verb_groups(name, {"eax": ph})
            else:
                groups = [(None, grow(g.listing.funcs[name], g.state({"eax": ph})))]
            if ph not in RESULT_PHASES:
                groups = [(v, without_result(t)) for v, t in groups]
            if all(trivial(t) for _, t in groups) and len(groups) == 1:
                default[groups[0][1][0][1]] += ph in RESULT_PHASES
                if groups[0][1][0][1] == 0 or ph not in RESULT_PHASES:
                    continue
            phases.setdefault(repr(groups), ([], groups))[0].append(ph)
        # nothing to do for a phase, but the result isn't 0: that is the phase itself
        rest = [(p, gr) for p, gr in phases.values() if len(gr) == 1 and gr[0][0] is None and trivial(gr[0][1])]
        final = "0"
        if any(default[0] == 0 for _ in rest) and all(gr[0][1][0][1] == ph for p, gr in rest for ph in p):
            final = "phase"
            phases = {k: v for k, v in phases.items() if v not in rest}
        w.used_text = False
        cases = []
        for phs, groups in phases.values():
            head = "".join(pad + "case %s:\n" % w.n.phases[p] for p in phs)[:-1]
            if len(groups) == 1 and (groups[0][0] is None):
                lines = w.section(groups[0][1], pad + "\t")
                if lines[-1] == pad + "\treturn 0;" and final == "0" and len(lines) > 1:
                    lines[-1] = pad + "\tbreak;"
                elif lines[-1] == pad + "\t}":
                    lines.append(pad + "\tbreak;")
                if any(re.match(r"\t\t(const |int |bool )", x) for x in lines):
                    head += " {"
                    lines.append(pad + "}")
                cases += [head] + lines
                continue
            cases.append(head)
            cases.append(pad + "\tswitch (_verb) {")
            biggest = max(groups, key=lambda x: len(x[0]))
            rest_ = biggest if trivial(biggest[1]) and biggest[1][0][1] == 0 or len(biggest[0]) > 40 else None
            for verbs, tree in groups:
                if (verbs, tree) == rest_:
                    continue
                if trivial(tree) and tree[0][1] == 0 and rest_ and trivial(rest_[1]) and rest_[1][0][1] == 0:
                    continue
                cases += [pad + "\tcase Verb::%s:" % w.n.verbs[v] for v in verbs]
                lines = w.section(tree, pad + "\t\t")
                if any(re.match(r"\t\t\t(const |int |bool |std)", x) for x in lines):
                    cases[-1] += " {"
                    lines.append(pad + "\t}")
                cases += lines
            if rest_ and not (trivial(rest_[1]) and rest_[1][0][1] == 0):
                lines = w.section(rest_[1], pad + "\t\t")
                brace = any(re.match(r"\t\t\t(const |int |bool |std)", x) for x in lines)
                cases += [pad + "\tdefault:" + (" {" if brace else "")] + lines + ([pad + "\t}"] if brace else [])
            else:
                cases += [pad + "\tdefault:", pad + "\t\treturn 0;"]
            cases.append(pad + "\t}")
        if cases:
            out += [pad + "switch (phase) {"] + cases + [pad + "}"]
        out.append(pad + "return %s;" % final)
        return out
    if name.startswith("exit_fn_"):
        a, b = (grow(g.listing.funcs[name], g.state({"eax": m})) for m in (0x0F, 1))
        if a == b:
            return w.section(a, pad, "o")
        lines = w.section(b, pad + "\t", "o")
        return w.block(lines, "if (!going)", pad) + w.section(a, pad, "o")
    if name.startswith("verbdef_"):
        verbs = sorted(set(g.verb_default[g.symbols[name]]))
        groups = {}
        for v in verbs:
            t = grow(g.listing.funcs[name], g.state({}, v))
            groups.setdefault(repr(t), ([], t))[0].append(v)
        groups = list(groups.values())
        if len(groups) == 1:
            return w.section(groups[0][1], pad)
        out.append(pad + "switch (_verb) {")
        for vs, t in groups:
            out += [pad + "case Verb::%s:" % w.n.verbs[v] for v in vs] + w.section(t, pad + "\t")
        return out + [pad + "default:", pad + "\treturn 0;", pad + "}"]
    if name == "run_verb_prehandler":
        out.append(pad + "switch (_verb) {")
        for v in sorted(g.verbs):
            t = grow(g.listing.funcs[name], g.state({"eax": v}, v))
            if not (trivial(t) and t[0][1] == 0):
                lines = w.section(t, pad + "\t")
                brace = any(re.match(r"\t\t(const |int |bool |std)", x) for x in lines)
                out += [pad + "case Verb::%s:%s" % (w.n.verbs[v], " {" if brace else "")] + lines + ([pad + "}"] if brace else [])
        return out + [pad + "default:", pad + "\treturn 0;", pad + "}"]
    return w.section(grow(g.listing.funcs[name], g.state()), pad)


def wrap(lines, width=150):
    """breaks long lines after a comma or before an operator"""
    out = []
    for x in lines:
        tabs = len(x) - len(x.lstrip("\t"))
        while len(x.expandtabs(4)) > width:
            cut = max(x.rfind(", ", 0, width - 3 * tabs) + 1, x.rfind(" && ", 0, width - 3 * tabs), x.rfind(" || ", 0, width - 3 * tabs))
            if cut <= tabs + 10:
                break
            out.append(x[:cut])
            x = "\t" * (tabs + 2) + x[cut:].lstrip()
        out.append(x)
    return out


def convert(name):
    """(name, lines or None, problem)"""
    result = []

    def run():
        try:
            result.append((name, wrap(function(name)), None))
        except (Hard, TooBig) as e:
            result.append((name, None, str(e) or "too big"))
        except Exception as e:
            result.append((name, None, "ERROR %r" % e))
    threading.stack_size(200 << 20)
    t = threading.Thread(target=run)
    t.start()
    t.join()
    return result[0]


# The original's source files, by the address where each begins, and what we call them
FILES = [(0x18D8E, "player"), (0x19000, "verbs"), (0x25991, "drevlin"), (0x2AF56, "elven_ship"), (0x2D7FF, "castle"), (0x2F644, "volkaran"), (0x321A9, "city"),
         (0x35E8E, "equilan"), (0x3A20D, "tytan"), (0x3B345, "abri"), (0x3D9C7, "nursery"), (0x3F5D4, "cave"), (0x417F2, "square"), (0x42F11, "secret_cave"),
         (0x447BC, "necropolis"), (0x48F9B, "council"), (0x4B4CE, "chelestra"), (0x4D2FC, "vortex"), (0x4E346, "village"), (0x4FD97, "ship"),
         (0x52AB8, "nexus"), (0x53A3C, "end")]


def signature(name):
    kind, _, n = name.partition("_")
    if name.startswith("objh_"):
        return "int Logic::object%03d(int phase)" % int(n)
    if name.startswith("exit_fn_"):
        return "int Logic::exit%02d(bool going)" % int(name[8:])
    if name.startswith("event_"):
        return "int Logic::event%02d()" % int(n)
    if name.startswith("room_music_"):
        return "int Logic::roomMusic%03d()" % int(name[11:])
    if name.startswith("verbdef_"):
        return "int Logic::verb%s()" % gen_names.verbs()[int(name.split("_")[1])]
    return "int Logic::beforeObjects()"


def main():
    out, wanted = sys.argv[1], sys.argv[2:]
    setup()
    names = [n for n in GAME.listing.funcs if re.match(r"(objh|exit_fn|event|verbdef|room_music)_\d", n)]
    if out == "-":
        for n in wanted:
            _, lines, problem = convert(n)
            print("%s {\n%s\n}\n" % (signature(n), "\n".join(lines or ["\t// " + problem])))
        return
    names.sort(key=GAME.listing.address_of)
    with concurrent.futures.ProcessPoolExecutor(max(1, multiprocessing.cpu_count() * 2 // 3), initializer=setup) as pool:
        results = list(pool.map(convert, names, chunksize=4))
    os.makedirs(out, exist_ok=True)
    hard = collections.defaultdict(list)
    files = collections.defaultdict(list)
    for name, lines, problem in results:
        a = GAME.listing.address_of(name)
        comment = GAME.comment.get(name, "")
        comment = comment.split("; ", 1)[-1] if "; " in comment else comment
        if problem:
            hard[problem].append(name)
        f = [n for b, n in FILES if b <= a][-1]
        files[f].append("// %s 0x%X%s\n%s {\n%s\n}\n" % (name, a, ": " + comment if comment else "", signature(name), "\n".join(lines or ["\t// TODO " + problem])))
    for f, parts in files.items():
        with open(os.path.join(out, f + ".cpp"), "w", encoding="utf-8", newline="\n") as h:
            h.write('#include "dgate/logic/logic.h"\n\nnamespace DGate {\n\n' + "\n".join(parts) + "\n} // namespace DGate\n")
    print("%d functions, %d lines" % (len(results), sum(len(r[1] or []) for r in results)))
    for p, ns in sorted(hard.items(), key=lambda x: -len(x[1])):
        print("  %s: %s" % (p, " ".join(ns)))


if __name__ == "__main__":
    main()
