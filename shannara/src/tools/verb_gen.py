"""Reading aid for hand-porting game-layer functions: straight symbolic translation of the decoded instructions (dump_insns.py JSON) to C++-like lines.

    python tools/verb_gen.py ../game_out/insns_full.json NAME-REGEX [OUT.txt]

Registers hold symbolic expressions; `push` builds the pending stack; a `call` takes its register arguments from the callee's convention (eax edx ebx ecx) and its
stack arguments from the `add esp, N` that follows (cdecl-style engine calls such as print_obj and wprintf) and prints `name(args)` with the *actual* values (unlike
pseudo_c.py, which prints stale register values for stack arguments). wprintf's arguments are the stack in pop order: the format first, then the arguments in the order
they are substituted (so the last print_obj result pushed comes first).  Branches stay as `if (...) goto L_xxx;` with the compared expressions.
Output restates the game's logic: keep it local (game_out/), not in git.
"""
import json
import re
import sys

REG = ["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"]
FULL = {"ax": "eax", "al": "eax", "bx": "ebx", "bl": "ebx", "cx": "ecx", "cl": "ecx", "dx": "edx", "dl": "edx", "si": "esi", "di": "edi"}
PARAMS = {}
try:
    import os
    _pp = os.path.join(os.path.dirname(__file__), "..", "..", "game_out", "params.json")
    PARAMS = json.load(open(_pp))
except Exception:
    pass
JCC = {"jz": "==", "je": "==", "jnz": "!=", "jne": "!=", "jb": "<u", "jnb": ">=u", "jbe": "<=u", "ja": ">u", "jl": "<", "jge": ">=", "jle": "<=", "jg": ">", "js": "<0", "jns": ">=0"}
KNOWN_REG_ARGS = {}
WORDS = {0xCD92E: "dobj", 0xCD92C: "subj", 0xCD926: "iobj", 0xADE96: "room", 0xADE98: "actor", 0xADEB0: "leader"}


def name_of(op, text):
    m = re.search(r"([A-Za-z_][\w?@$]*)(\+\d+)?", text)
    return text


def clean(s):
    return re.sub(r"\b(dword|word|byte) ptr\s+|\bds:|\bcs:|\boffset\s+", "", s).split(";")[0].strip()


def operands(text):
    t = clean(text)
    parts = t.split(None, 1)
    if len(parts) < 2:
        return []
    out, depth, cur = [], 0, ""
    for ch in parts[1]:
        depth += (ch == "[") - (ch == "]")
        if ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    out.append(cur.strip())
    return out


def mem_name(op, text_op):
    a = op["addr"]
    return text_op


def emit_print(out, sargs, regs):
    if not sargs:
        sargs = [regs.get("eax", "eax")]
    f0 = sargs[0]
    if re.match(r"0x[Ff]0[0-9A-Fa-f]{6}$", f0):
        f0 = "msg(%d, 0x%X)" % ((int(f0, 16) >> 16) & 0xFF, int(f0, 16) & 0xFFFF)
    out.append("  print(%s);" % ", ".join([f0] + sargs[1:]))


class LostRegister(Exception):
    """a register is read whose value differs between the paths that meet before it: the symbolic translation cannot express that"""


def gen(name, v, retn, strict=False):
    ins = v["insns"]
    targets = set()
    for r in ins:
        if r["mn"] in JCC or r["mn"] == "jmp":
            if r["ops"] and r["ops"][0]["t"] == 7:
                targets.add(r["ops"][0]["addr"])
            targets.update(r.get("jt", []))
    out = ["// %s @ 0x%X" % (name, v["ea"])]
    wp = {}         # label whose code is `call wprintf; add esp, N`: paths that jump there get the call inlined
    for k_, r_ in enumerate(ins):
        if r_["ea"] in targets and r_["mn"] == "call" and clean(r_["text"]).endswith("wprintf"):
            j_ = k_ + 1
            if j_ < len(ins) and ins[j_]["mn"] == "add" and clean(ins[j_]["text"]).startswith("add     esp"):
                j_ += 1
            if j_ < len(ins):
                wp[r_["ea"]] = ins[j_]["ea"]
    targets.update(wp.values())
    skip_until = None
    skip = set()
    for k_, r_ in enumerate(ins):          # register saves of the prologue and the matching pops before each retn
        if r_["mn"] == "push" and r_["ops"][0]["t"] == 1:
            skip.add(r_["ea"])
        else:
            break
    for k_, r_ in enumerate(ins):
        if r_["mn"] == "retn":
            j_ = k_ - 1
            while j_ >= 0 and ins[j_]["mn"] == "pop" and ins[j_]["ops"][0]["t"] == 1:
                skip.add(ins[j_]["ea"])
                j_ -= 1
    regs, stack, cmp_ = {}, [], None
    incoming = {}
    incoming_stack = {}
    lost, incoming_lost = set(), {}

    def read(rg):
        if strict and rg in lost and rg not in regs:
            raise LostRegister("%s: %s at 0x%X" % (name, rg, r["ea"]))
        return regs.get(rg, rg)

    def differing(a, b):            # registers whose value depends on the path taken (constants written to a variable of their own stay right)
        d_ = set()
        for k_ in set(a) | set(b):
            if a.get(k_) != b.get(k_) and k_ in REG:
                if k_ == "eax" or not all(x is None or re.match(r"(0x[0-9A-F]+|\d+)$", x) or x == k_ for x in (a.get(k_), b.get(k_))):
                    d_.add(k_)
        return d_
    terminal = False
    nres = 0
    pending_call = None
    n = len(ins)
    k = 0
    while k < n:
        r = ins[k]
        mn, ops, text = r["mn"], r["ops"], clean(r["text"])
        ot = operands(r["text"])
        if r["ea"] in wp and (terminal or stack):
            # inlined at each jump; reached by fall-through: print here
            if not terminal:
                emit_print(out, [stack.pop() for _ in range(len(stack))], regs)
                regs["eax"] = "ret_wprintf"
            skip_until = wp[r["ea"]]
        if skip_until is not None:
            if r["ea"] != skip_until:
                k += 1
                continue
            skip_until = None
        if r["ea"] in targets and not (r["ea"] in wp):
            out.append("L_%X:" % r["ea"])
            inc = incoming.get(r["ea"])
            cur = None if terminal else dict(regs)
            if cur is None:
                regs = dict(inc) if inc else {}
                lost = set(incoming_lost.get(r["ea"], ()))
            elif inc is not None:
                lost = lost | incoming_lost.get(r["ea"], set()) | differing(cur, inc)
                regs = {k_: v_ for k_, v_ in cur.items() if inc.get(k_) == v_}
            else:
                regs = {}
            ist = incoming_stack.get(r["ea"], [])
            if (ist or (stack and not terminal)) and (terminal or ist != stack):
                out.append("  /* stack arrives as %s and %s */" % (ist, [] if terminal else stack))
            stack, cmp_ = [], None
        if r["ea"] in skip:
            k += 1
            continue
        terminal = mn in ("jmp", "retn")
        if mn in JCC or mn == "jmp":
            if ops and ops[0]["t"] == 7:
                t_ = ops[0]["addr"]
                snap = dict(regs)
                if stack:
                    incoming_stack[t_] = list(stack)
                incoming_lost[t_] = incoming_lost.get(t_, set()) | lost
                if t_ in incoming:
                    incoming_lost[t_] |= differing(incoming[t_], snap)
                    incoming[t_] = {k_: v_ for k_, v_ in incoming[t_].items() if snap.get(k_) == v_}
                else:
                    incoming[t_] = snap

        def val(i):
            o = ot[i]
            if ops[i]["t"] == 5:
                v_ = ops[i]["val"]
                if re.match(r"(a[A-Z_]\w*|unk_\w+)$", o):
                    return o
                if 0xA0000 <= v_ < 0xB0000:
                    return "unk_%X" % v_
                return "0x%X" % v_ if v_ > 9 else str(v_)
            if ops[i]["t"] == 2:
                a = ops[i]["addr"]
                if ops[i]["dt"] == 1 and a in WORDS:
                    return WORDS[a]
                if ops[i]["dt"] == 2 and a in WORDS and False:
                    return WORDS[a]
                return "%s(0x%X)" % ({0: "byte", 1: "word", 2: "dword"}[ops[i]["dt"]], a)
            if o in regs:
                return regs[o]
            return read(FULL[o]) if o in FULL else read(o) if o in REG else o
        if mn == "mov" and ops[0]["t"] == 1:
            e = val(1)
            regs[ot[0]] = e
            if ot[0] in ("ebx", "ecx", "esi", "edi", "ebp", "edx") and ops[0]["dt"] == 2:
                out.append("  %s = %s;" % (ot[0], e))
                if re.match(r"(byte|word|dword)\(", e):       # the register keeps the value read, whatever is written to memory later
                    regs[ot[0]] = ot[0]
            if ot[0] in FULL:
                regs[FULL[ot[0]]] = e
        elif mn == "mov":
            out.append("  %s = %s;" % (ot[0], val(1)))
        elif mn == "xor" and ot[0] == ot[1]:
            regs[ot[0]] = "0"
            if ot[0] in ("ebx", "ecx", "esi", "edi", "ebp", "edx"):
                out.append("  %s = 0;" % ot[0])
        elif mn == "movsx" or mn == "movzx":
            regs[ot[0]] = val(1)
            if ot[0] in FULL:
                regs[FULL[ot[0]]] = regs[ot[0]]
        elif mn == "sar" or mn == "shr":
            cur = read(ot[0])
            m = re.match(r"dword\(0x([0-9A-F]+)\)$", cur)
            if m and ops[1]["val"] == 16:
                a = int(m.group(1), 16) + 2
                regs[ot[0]] = WORDS.get(a, "word(0x%X)" % a)
            else:
                regs[ot[0]] = "(%s >> %s)" % (cur, val(1))
        elif mn == "push":
            if ops[0]["t"] == 5 and ops[0]["val"] > 0x400000 and False:
                pass
            if ops[0]["t"] == 5 and 0xA0000 <= ops[0]["val"] < 0xB0000 and not (ot[0].startswith("a") or ot[0].startswith("unk")):
                stack.append("unk_%X" % ops[0]["val"])
            else:
                stack.append(val(0) if ops[0]["t"] != 5 else (ot[0] if ot[0].startswith("a") or ot[0].startswith("unk") else val(0)))
        elif mn == "pop":
            regs[ot[0]] = "<saved>"
        elif mn in ("add", "sub") and ot[0] == "esp":
            pass
        elif mn == "call":
            tgt = ot[0]
            nstack = 0
            nxt = ins[k + 1] if k + 1 < n else None
            if nxt and nxt["mn"] == "add" and clean(nxt["text"]).startswith("add     esp"):
                nstack = ops_val(nxt) // 4
            elif tgt in retn:
                nstack = retn[tgt] // 4
            args = []
            for rg in ("eax", "edx", "ebx", "ecx"):
                pass
            sargs = [stack.pop() for _ in range(min(nstack, len(stack)))]
            regargs = [("eax", regs.get("eax", "eax")), ("edx", regs.get("edx", "edx")), ("ebx", regs.get("ebx", "ebx")), ("ecx", regs.get("ecx", "ecx"))]
            if tgt == "print_obj":
                fl = sargs[0]
                tx = "po(%s)" % ", ".join(sargs)
                nres += 1
                var = "r%d" % nres
                out.append("  %s = %s;" % (var, tx))
                regs["eax"] = var
                stack_result = var
            elif tgt == "wprintf":
                sargs = sargs + [stack.pop() for _ in range(len(stack))]
                emit_print(out, sargs, regs)
                regs["eax"] = "ret_wprintf"
            else:
                if tgt in PARAMS:
                    regargs = [(rg, read(rg)) for rg in PARAMS[tgt]]
                    ra = ", ".join(x[1] for x in regargs)
                else:
                    ra = ", ".join("%s=%s" % x for x in regargs[:3] if x[1] != x[0])
                sa = ", ".join(sargs)
                var = None
                nres += 1
                var = "v%d" % nres
                out.append("  %s = %s(%s);" % (var, tgt, "; ".join(x for x in (ra, sa) if x)))
                regs["eax"] = var
                pass        # the engine functions save and restore every register but eax
            cmp_ = None
        elif mn == "add" and ot[0] == "esp":
            pass
        elif mn == "cmp" or mn == "test":
            cmp_ = (mn, val(0), val(1), ot)
        elif mn in JCC:
            tgt = "L_%X" % ops[0]["addr"]
            if cmp_:
                if cmp_[0] == "test" and cmp_[1] == cmp_[2]:
                    out.append("  if (%s %s 0) goto %s;" % (cmp_[1], JCC[mn], tgt))
                else:
                    out.append("  if (%s %s %s) goto %s;" % (cmp_[1], JCC[mn], cmp_[2], tgt))
            else:
                out.append("  if (flags %s) goto %s;" % (JCC[mn], tgt))
        elif mn == "jmp" and ops[0]["t"] == 7 and ops[0]["addr"] in wp:
            emit_print(out, [stack.pop() for _ in range(len(stack))], regs)
            out.append("  goto L_%X;" % wp[ops[0]["addr"]])
        elif mn == "jmp":
            if "jt" in r:
                out.append("  switch (%s) { /* %s */ }" % (ot[0], ", ".join("L_%X" % t for t in r["jt"])))
            else:
                out.append("  goto L_%X;" % ops[0]["addr"])
        elif mn == "retn":
            out.append("  return %s;" % read("eax"))
        elif mn in ("inc", "dec"):
            if ops[0]["t"] == 1 and regs.get(ot[0], ot[0]) != ot[0]:
                out.append("  %s = %s;" % (ot[0], regs[ot[0]]))
            out.append("  %s%s;" % (ot[0], "++" if mn == "inc" else "--"))
            if ops[0]["t"] == 1:
                regs[ot[0]] = ot[0]
        elif mn in ("add", "sub", "and", "or"):
            regs[ot[0]] = "(%s %s %s)" % (read(ot[0]), {"add": "+", "sub": "-", "and": "&", "or": "|"}[mn], val(1)) if ops[0]["t"] == 1 else None
            if ops[0]["t"] != 1:
                out.append("  %s %s= %s;" % (ot[0], {"add": "+", "sub": "-", "and": "&", "or": "|"}[mn], val(1)))
            cmp_ = None
        elif mn == "cwde":
            pass
        else:
            out.append("  /* %s */" % text)
        k += 1
    return "\n".join(out)


def ops_val(r):
    return r["ops"][1]["val"]


def cxx_name(n):
    return re.sub(r"\W", "_", n)


CALLS = {"object_has_attr": ("g.world().hasAttr", 2), "object_set_attr": ("g.world().setAttr", 2), "object_clear_attr": ("g.world().clearAttr", 2),
         "object_get_default_verb?": ("g.world().defaultVerb", 1), "object_set_default_verb?": ("g.world().setDefaultVerb", 2),
         "run_command?": ("g.command", 3), "call_object_handler?": ("g.callObjectHandler", 2)}


def to_cpp(name, body):
    """a C++ handler: registers are symbolic, jumps stay gotos (to be tidied by hand), unknown calls become g.<name>(...) members to be written"""
    lines = body.split("\n")[1:]
    if any(re.search(r"/\*|switch", l) for l in lines):
        return None
    rs, vs = [], []
    out = []
    for l in lines:
        m = re.match(r"^(\s+)(v\d+) = ([\w?]+)\((.*)\);$", l)
        if m:
            fn, args = m.group(3), m.group(4)
            vals = [a_.split("=", 1)[1] if "=" in a_ else a_ for a_ in re.split(r";\s*", args) if a_]
            vals = [x.split("=", 1)[1] if re.match(r"^e[a-d]x=", x) else x for x in [y.strip() for y in re.split(r",\s*(?=e[a-d]x=)|;\s*", args) if y.strip()]]
            vals = [re.sub(r"^e[a-d]x=", "", y) for y in vals]
            if fn in CALLS and CALLS[fn][1]:
                vals = vals[:CALLS[fn][1]]
            cn = CALLS.get(fn, ("g.%s" % re.sub(r"\W", "_", fn), 0))[0]
            if fn in ("object_set_attr", "object_clear_attr", "object_set_default_verb?"):
                l = "%s%s(%s);" % (m.group(1), cn, ", ".join(vals))
            else:
                vs.append(m.group(2))
                l = "%s%s = %s(%s);" % (m.group(1), m.group(2), cn, ", ".join(vals))
        l = re.sub(r"\bpo\(", "g.po(", l)
        l = re.sub(r"\bprint\(", "g.print(", l)
        l = re.sub(r"\bmsg\(", "g.msg(", l)
        l = re.sub(r"\bsubj\b", "g.subject()", l)
        l = re.sub(r"\bdobj\b", "g.dobj()", l)
        l = re.sub(r"\biobj\b", "g.iobj()", l)
        l = re.sub(r"\broom\b", "g.currentRoom()", l)
        l = re.sub(r"\b(a[A-Z]\w*)\b", r"g.exe(Str::\1).c_str()", l)
        l = re.sub(r"\bunk_([0-9A-F]+)\b", r"g.exe(0x\1).c_str()", l)
        mm = re.match(r"^(\s+)(r\d+) =", l)
        if mm:
            rs.append(mm.group(2))
            l = l.replace(mm.group(2) + " =", mm.group(2) + " =", 1)
        m = re.match(r"^(\s+)if \((.*) (<u|<=u|>u|>=u) (.*)\) goto", l)
        if m:
            op = {"<u": "<", "<=u": "<=", ">u": ">", ">=u": ">="}[m.group(3)]
            l = "%sif ((unsigned)(%s) %s (unsigned)(%s)) goto%s" % (m.group(1), m.group(2), op, m.group(4), l.split(") goto", 1)[1])
        out.append(l)
    # register variables: keep `ebx = ...;` lines only when the register is read elsewhere
    regvars = []
    for rg in ("ebx", "ecx", "esi", "edi", "ebp", "edx"):
        reads = [l for l in out if re.search(r"\b%s\b" % rg, l) and not re.match(r"^\s+%s = " % rg, l)]
        if reads:
            regvars.append(rg)
        else:
            out = [l for l in out if not re.match(r"^\s+%s = " % rg, l)]
    head = ["int %s(Game &g) {" % cxx_name(name)]
    if regvars:
        head.append("  int %s;" % ", ".join("%s = 0" % r_ for r_ in regvars))
    if rs:
        head.append("  std::string %s;" % ", ".join(rs))
    if vs:
        head.append("  int %s;" % ", ".join(vs))
    return "\n".join(head + out + ["}"])


def main():
    d = json.load(open(sys.argv[1]))
    retn = {}
    pat = re.compile(sys.argv[2])
    res = []
    cpp = len(sys.argv) > 4 and sys.argv[4] == "cpp"
    for k, v in d.items():
        if pat.search(k):
            b = gen(k, v, retn)
            if cpp:
                b = to_cpp(k, b) or "// %s: needs a hand port" % k
            res.append(b)
    s = "\n\n".join(res)
    if len(sys.argv) > 3:
        open(sys.argv[3], "w").write(s)
    else:
        print(s)


if __name__ == "__main__":
    main()
