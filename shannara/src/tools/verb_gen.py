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


def gen(name, v, retn):
    ins = v["insns"]
    targets = set()
    for r in ins:
        if r["mn"] in JCC or r["mn"] == "jmp":
            if r["ops"] and r["ops"][0]["t"] == 7:
                targets.add(r["ops"][0]["addr"])
            targets.update(r.get("jt", []))
    out = ["// %s @ 0x%X" % (name, v["ea"])]
    regs, stack, cmp_ = {}, [], None
    nres = 0
    pending_call = None
    n = len(ins)
    k = 0
    while k < n:
        r = ins[k]
        mn, ops, text = r["mn"], r["ops"], clean(r["text"])
        ot = operands(r["text"])
        if r["ea"] in targets:
            out.append("L_%X:" % r["ea"])
            regs, stack, cmp_ = {}, [], None

        def val(i):
            o = ot[i]
            if ops[i]["t"] == 5:
                v_ = ops[i]["val"]
                return "0x%X" % v_ if v_ > 9 else str(v_)
            return regs.get(o, o)
        if mn == "mov" and ops[0]["t"] == 1:
            e = val(1)
            if ops[1]["t"] == 2 and ops[1]["dt"] == 2:
                e = "dword(0x%X)" % ops[1]["addr"]
            elif ops[1]["t"] == 2 and ops[1]["dt"] == 1:
                e = "word(0x%X)" % ops[1]["addr"]
            elif ops[1]["t"] == 2 and ops[1]["dt"] == 0:
                e = "byte(0x%X)" % ops[1]["addr"]
            if ops[0]["dt"] == 2:
                regs[ot[0]] = e
        elif mn == "mov":
            out.append("  %s = %s;" % (ot[0], val(1)))
        elif mn == "xor" and ot[0] == ot[1]:
            regs[ot[0]] = "0"
        elif mn == "movsx" or mn == "movzx":
            regs[ot[0]] = val(1)
            if ops[1]["t"] == 2:
                regs[ot[0]] = "%s(0x%X)" % ({0: "byte", 1: "word", 2: "dword"}[ops[1]["dt"]], ops[1]["addr"])
        elif mn == "sar" or mn == "shr":
            cur = regs.get(ot[0], ot[0])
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
                if not sargs:
                    sargs = [regs.get("eax", "eax")]
                f0 = sargs[0]
                if re.match(r"0x[Ff]0[0-9A-Fa-f]{6}$", f0):
                    f0 = "msg(%d, 0x%X)" % ((int(f0, 16) >> 16) & 0xFF, int(f0, 16) & 0xFFFF)
                out.append("  print(%s);" % ", ".join([f0] + sargs[1:]))
                regs["eax"] = "ret_wprintf"
            else:
                ra = ", ".join("%s=%s" % x for x in regargs[:3] if x[1] != x[0])
                sa = ", ".join(sargs)
                var = None
                nres += 1
                var = "v%d" % nres
                out.append("  %s = %s(%s);" % (var, tgt, "; ".join(x for x in (ra, sa) if x)))
                regs["eax"] = var
                for rg in ("edx", "ebx", "ecx"):
                    regs.pop(rg, None)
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
        elif mn == "jmp":
            if "jt" in r:
                out.append("  switch (%s) { /* %s */ }" % (ot[0], ", ".join("L_%X" % t for t in r["jt"])))
            else:
                out.append("  goto L_%X;" % ops[0]["addr"])
        elif mn == "retn":
            out.append("  return %s;" % regs.get("eax", "eax"))
        elif mn in ("inc", "dec"):
            out.append("  %s%s;" % (ot[0], "++" if mn == "inc" else "--"))
        elif mn in ("add", "sub", "and", "or"):
            regs[ot[0]] = "(%s %s %s)" % (regs.get(ot[0], ot[0]), {"add": "+", "sub": "-", "and": "&", "or": "|"}[mn], val(1)) if ops[0]["t"] == 1 else None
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


def to_cpp(name, body):
    """straight-line bodies (no labels, gotos or unknown calls) as a C++ handler"""
    lines = [l for l in body.split("\n")[1:]]
    if any(l.startswith("L_") or "goto" in l or "/*" in l or re.search(r"\bv\d+ =", l) or "switch" in l for l in lines):
        return None
    out = ["int %s(Game &g) {" % cxx_name(name)]
    for l in lines:
        l = l.replace("po(", "g.po(", 1) if "po(" in l else l
        l = re.sub(r"\bprint\(", "g.print(", l)
        l = re.sub(r"\bmsg\(", "g.msg(", l)
        l = re.sub(r"\bsubj\b", "g.subject()", l)
        l = re.sub(r"\bdobj\b", "g.dobj()", l)
        l = re.sub(r"\biobj\b", "g.iobj()", l)
        l = re.sub(r"\b(a[A-Z]\w*)\b", r"g.exe(Str::\1).c_str()", l)
        l = re.sub(r"\bunk_([0-9A-F]+)\b", r"g.exe(0x\1).c_str()", l)
        l = re.sub(r"^(\s+)(r\d+) =", r"\1std::string \2 =", l)
        out.append(l)
    out.append("}")
    return "\n".join(out)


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
