"""Writes the readable form of the object handlers: goto-style C++ over the Game API (tools/verb_gen.py's symbolic translation), one function per handler.

    python tools/handlers_readable.py ../game_out/insns_full.json ../game_out/gen_objh.cpp OUT.cpp [REGEX]

Handlers the symbolic translator cannot express (switches, jump tables) are left to the mechanical translation (handlers_gen.py). Calls to engine functions that
are not part of the Game API go through the forwarding wrappers written at the top of the file. The output has no game text: strings are exe string ids
(Str::aXxx) and SHANSTR message ids.
"""
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(__file__))
import verb_gen as vg

d = json.load(open(sys.argv[1]))
gen = open(sys.argv[2]).read()
out_path = sys.argv[3]
pat = re.compile(sys.argv[4] if len(sys.argv) > 4 else r"^objh_")
params = json.load(open(os.path.join(os.path.dirname(__file__), "..", "..", "game_out", "params.json")))
byident = {re.sub(r"\W", "_", k): k for k in params}
translated = set(re.findall(r"^uint32_t (\w+)\(Game &g", gen, re.M))

NICE = [
    (r"\bg\.bitset_test\(0xCD8AC, ([^)]*)\)", r"g.flag(\1)"),
    (r"\bg\.bitset_set\(0xCD8AC, ([^)]*)\)", r"g.setFlag(\1, true)"),
    (r"\bg\.bitset_clear\(0xCD8AC, ([^)]*)\)", r"g.setFlag(\1, false)"),
    (r"\bg\.object_parent_is\(([^,()]*), ([^,()]*)\)", r"(g.world().location(\1) == (\2))"),
    (r"\bg\.object_is_within\(([^,()]*), ([^,()]*)\)", r"g.world().isWithin(\1, \2)"),
    (r"\bg\.object_has_attr\(", "g.world().hasAttr("),
    (r"\bg\.object_move_\(", "g.moveObject("),
    (r"\bg\.object_carrier_\(", "g.carrier("),
    (r"\bg\.party_has_member_\(", "g.partyHasMember("),
]
API = {"po", "print", "msg", "exe", "subject", "dobj", "iobj", "verb", "currentRoom", "world", "command", "callObjectHandler", "flag", "setFlag", "moveObject", "carrier",
       "partyHasMember", "rd8", "rd16", "rd32", "wr8", "wr16", "wr32", "addScore"}
used = set()
bodies, lost = [], []
# handler_diff finds these two different (objh_403 reuses a register that is also a call argument): left to the mechanical translation
SKIP = {"objh_065", "objh_403"}
for k, v in d.items():
    if not pat.match(k) or k in SKIP:
        continue
    try:
        c = vg.to_cpp(k, vg.gen(k, v, {}, strict=True))
    except vg.LostRegister:
        lost.append(k)
        c = None
    except Exception:
        c = None
    if not c:
        continue
    c = c.replace("(Game &g)", "(Game &g, int mode)", 1)
    c = re.sub(r"\beax\b", "mode", c)
    if re.search(r"\bmode(\+\+|--| [-+|&]?=[^=])", c):       # eax was reused as a scratch register: leave it to the mechanical translation
        continue
    c = c.replace("return mode;", "return 0;")
    # string constants handed to engine functions are plain addresses; a string result printed directly is the format
    def addr_args(m):
        s = m.group(0)
        s = re.sub(r"g\.exe\((0x[0-9A-F]+)\)\.c_str\(\)", r"\1", s)
        return re.sub(r"g\.exe\((Str::\w+)\)\.c_str\(\)", r"(uint32_t)\1", s)
    c = re.sub(r"\bg\.print\((v\d+)\);", r"g.print(g.str(\1));", c)
    def num_args(m):
        parts, depth, cur = [], 0, ""
        for ch in m.group(2):
            depth += ch in "(["
            depth -= ch in ")]"
            if ch == "," and depth == 0:
                parts.append(cur.strip())
                cur = ""
            else:
                cur += ch
        parts.append(cur.strip())
        parts = [parts[0]] + ["Game::num((int)%s)" % a if re.match(r"^(v\d+|e[a-ds][xip])$", a) else a for a in parts[1:]]
        return "%sg.print(%s);" % (m.group(1), ", ".join(parts))
    c = re.sub(r"^(\s*)g\.print\((.*)\);$", num_args, c, flags=re.M)
    c = re.sub(r"\bdword\(0xCD918\)", "g.verb()", c)
    c = re.sub(r"\b(dword|word|byte)\(", lambda m: "g.rd%s(" % {"dword": 32, "word": 16, "byte": 8}[m.group(1)], c)
    W = {"byte": 8, "word": 16, "dword": 32}
    c = re.sub(r"^(\s*)(byte|word|dword)_([0-9A-F]+)(?:\+(\d+))? = (.*);$", lambda m: "%sg.wr%d(0x%X, %s);" % (m.group(1), W[m.group(2)], int(m.group(3), 16) + int(m.group(4) or 0), m.group(5)), c, flags=re.M)
    c = re.sub(r"\b(byte|word|dword)_([0-9A-F]+)(?:\+(\d+))?\b", lambda m: "g.rd%d(0x%X)" % (W[m.group(1)], int(m.group(2), 16) + int(m.group(3) or 0)), c)
    for a, b in NICE:
        c = re.sub(a, b, c)
    for m in re.finditer(r"\bg\.([A-Za-z_]\w*)\(", c):
        if m.group(1) not in API:
            used.add(m.group(1))
    bodies.append(c)

VARIADIC = {"journal_add_entries_", "value_in_list_"}
unknown = {n for n in used if n not in translated and n not in byident}
bodies = [b for b in bodies if not any(re.search(r"\bg\.%s\(" % n, b) for n in unknown)]
used -= unknown

# ---- tidy: binary-search ladders on the verb / mode / object become switches -------------------------------------------------------------------------------
def ladder_line(l, var):
    """('lt'|'le'|'eq'|'ne', n, label) / ('goto', None, label) / ('ret', None, None) for a ladder statement on `var`"""
    v = re.escape(var)
    m = re.match(r"^\s*if \(\(unsigned\)\(%s\) (<|<=) \(unsigned\)\((0x[0-9A-Fa-f]+|\d+)\)\) goto (L_\w+);$" % v, l)
    if m:
        return ("lt" if m.group(1) == "<" else "le", int(m.group(2), 0), m.group(3))
    m = re.match(r"^\s*if \(%s (==|!=) (0x[0-9A-Fa-f]+|\d+)\) goto (L_\w+);$" % v, l)
    if m:
        return ("eq" if m.group(1) == "==" else "ne", int(m.group(2), 0), m.group(3))
    m = re.match(r"^\s*goto (L_\w+);$", l)
    if m:
        return ("goto", None, m.group(1))
    if re.match(r"^\s*return 0;$", l):
        return ("ret", None, None)
    return None


def tidy_function(text):
    lines = text.split("\n")
    for var in ("mode", "g.verb()", "g.dobj()", "g.iobj()"):
        changed = True
        while changed:
            changed = False
            labels = {}
            for i, l in enumerate(lines):
                m = re.match(r"^(L_\w+):", l)
                if m:
                    labels[m.group(1)] = i

            def run_at(i):
                """the contiguous ladder statements starting at line i (at least one compare on var)"""
                j, out = i, []
                while j < len(lines):
                    s = ladder_line(lines[j], var)
                    if not s:
                        break
                    out.append(s)
                    j += 1
                    if s[0] in ("goto", "ret"):
                        break
                return out, j

            starts = [labels[k] + 1 for k in labels] + [i for i in range(1, len(lines)) if ladder_line(lines[i], var) and ladder_line(lines[i], var)[0] in ('lt', 'le', 'eq', 'ne') and not ladder_line(lines[i - 1], var)]
            for i in range(len(lines)):
                if i not in starts and not (i > 0 and lines[i - 1].startswith("int objh_")):
                    pass
            done = False
            for i in sorted(set(starts)):
                if i >= len(lines) or not any(ladder_line(lines[i], var) and ladder_line(lines[i], var)[0] in ("lt", "le", "eq", "ne") for _ in [0]):
                    continue
                # simulate the entry run (following gotos into pure ladder blocks) for every value of interest
                consts = set()
                seen_labels = set()

                def collect(k):
                    r, _ = run_at(k)
                    for s in r:
                        if s[1] is not None:
                            consts.add(s[1])
                        if s[2] and s[2] in labels and s[2] not in seen_labels:
                            tr, _ = run_at(labels[s[2]] + 1)
                            if tr and all(x[0] in ("lt", "le", "eq", "ne", "goto", "ret") for x in tr) and tr[-1][0] in ("goto", "ret"):
                                seen_labels.add(s[2])
                                collect(labels[s[2]] + 1)
                collect(i)
                if not consts:
                    continue
                top = max(consts) + 2

                def target(v):
                    k = i
                    steps = 0
                    while steps < 200:
                        steps += 1
                        r, end = run_at(k)
                        nxt = None
                        for s in r:
                            kind, n, lab = s
                            hit = (kind == "lt" and v < n) or (kind == "le" and v <= n) or (kind == "eq" and v == n) or (kind == "ne" and v != n) or kind == "goto"
                            if kind == "ret":
                                return "RET"
                            if hit:
                                nxt = lab
                                break
                        if nxt is None:
                            return ("FALL", end)
                        if nxt in seen_labels:
                            k = labels[nxt] + 1
                            continue
                        return nxt
                    return None
                targets = {v: target(v) for v in range(0, top + 1)}
                if any(t is None for t in targets.values()):
                    continue
                default = targets[top]
                groups = {}
                for v, t in targets.items():
                    if t != default:
                        groups.setdefault(t, []).append(v)
                if sum(len(g) for g in groups.values()) > 40:
                    continue
                r, end = run_at(i)
                body = ["  switch (%s) {" % var]
                for t, vs in groups.items():
                    cs = " ".join("case 0x%X:" % v for v in vs)
                    body.append("  %s %s" % (cs, "return 0;" if t == "RET" else ("break;" if isinstance(t, tuple) else "goto %s;" % t)))
                body.append("  default: %s" % ("return 0;" if default == "RET" else ("break;" if isinstance(default, tuple) else "goto %s;" % default)))
                body.append("  }")
                if isinstance(default, tuple) or any(isinstance(t, tuple) for t in groups):
                    pass
                lines[i:end] = body
                changed = done = True
                break
            if done:
                # drop pure-ladder blocks nobody refers to any more
                while True:
                    ref = set(re.findall(r"goto (L_\w+);", "\n".join(lines)))
                    drop = False
                    for k in range(len(lines)):
                        m = re.match(r"^(L_\w+):", lines[k])
                        if m and m.group(1) not in ref:
                            r, e2 = run_at(k + 1)
                            if r and e2 > k + 1 and r[-1][0] in ("goto", "ret"):
                                del lines[k:e2]
                                drop = True
                                break
                    if not drop:
                        break
    return "\n".join(lines)


import subprocess


def compile_errors(txt):
    tmp = os.path.join(os.path.dirname(os.path.abspath(out_path)), "_probe.cpp")
    open(tmp, "w", newline="\n").write(txt)
    r = subprocess.run(["g++", "-std=c++11", "-w", "-fno-exceptions", "-fno-rtti", "-I" + os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."), "-fsyntax-only", tmp],
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
    return [int(m.group(1)) for m in re.finditer(r"_probe\.cpp:(\d+):\d+: error", r.stderr)]


wrappers = []
for n in sorted(used):
    regs = params.get(byident.get(n, ""), [])
    rl = "".join(", uint32_t " + r for r in regs)
    if n in translated:
        wrappers.append("uint32_t %s(Game &g%s, uint32_t);\nstatic uint32_t call_%s(Game &g%s) { return %s(g%s, 0); }" % (n, rl, n, rl, n, "".join(", " + r for r in regs)))
    else:
        wrappers.append("static uint32_t call_%s(Game &g%s) { return g.%s(%s0); }" % (n, rl, n, "".join(r + ", " for r in regs)))
    if n in VARIADIC and n in translated and not regs:
        wrappers[-1] = ("uint32_t %s(Game &g, uint32_t);\ntemplate <class... A> static uint32_t call_%s(Game &g, A... a) {\n  const uint32_t v[] = {(uint32_t)a...};\n"
                        "  uint32_t base = g.sp - 0x800;\n  for (size_t i = 0; i < sizeof v / sizeof v[0]; i++)\n    g.wr32(base + 4 * (uint32_t)i, v[i]);\n  return %s(g, base) & 0xFF;   // returns its answer in al\n}") % (n, n, n)
    elif n in VARIADIC:
        wrappers[-1] = "template <class... A> static uint32_t call_%s(Game &g, A...) { return g.stub(\"%s\"); }" % (n, n)


def fix(text):
    for n in used:
        text = re.sub(r"\bg\.%s\(" % n, "call_%s(g, " % n, text)
        text = text.replace("call_%s(g, )" % n, "call_%s(g)" % n)
    def addr_args(m):
        s = m.group(0)
        s = re.sub(r"g\.exe\((0x[0-9A-F]+)\)\.c_str\(\)", r"\1", s)
        return re.sub(r"g\.exe\((Str::\w+)\)\.c_str\(\)", r"(uint32_t)\1", s)
    return re.sub(r"^.*\bcall_\w+\(.*$", addr_args, text, flags=re.M)


head = ["// GENERATED by tools/handlers_readable.py: the object handlers as readable C++ (no game text: strings are exe / SHANSTR ids).",
        '#include "shannara/game.h"', '#include "shannara/tables/engine_names.h"', "", "namespace Shannara {", ""]


def assemble(bs):
    names = [re.match(r"int (objh_\d+)\(", b).group(1) for b in bs]
    tail = ["", "void registerReadableHandlers(Game &g) {"] + ["  g.setObjectHandler(%d, %s);" % (int(n.split("_")[1]), n) for n in names] + ["}", "", "} // namespace Shannara", ""]
    return "\n".join(head) + "\n\n".join(wrappers) + "\n\n" + fix("\n\n".join(bs)) + "\n" + "\n".join(tail)


bodies = [tidy_function(b) for b in bodies]
import collections
for _ in range(6):
    txt = assemble(bodies)
    if os.environ.get("HR_WHY") and not os.path.exists("game_out/why_done"):
        open("game_out/why_done", "w").write("1")
        r0 = subprocess.run(["g++", "-std=c++11", "-w", "-fsyntax-only", "-I" + os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."), os.path.join(os.path.dirname(os.path.abspath(out_path)), "_probe.cpp")], stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
        open("game_out/why.txt", "w").write(r0.stderr)
        open("game_out/why_probe.cpp", "w").write(txt)
    errs = compile_errors(txt)
    if not errs:
        break
    lines = txt.split("\n")
    bad = set()
    for e in errs:
        for j in range(e - 1, -1, -1):
            m = re.match(r"int (objh_\d+)\(", lines[j])
            if m:
                bad.add(m.group(1))
                break
    bodies = [b for b in bodies if re.match(r"int (objh_\d+)\(", b).group(1) not in bad]
    print("dropped", len(bad), "left", len(bodies))
open(out_path, "w", newline="\n").write(assemble(bodies))
print(len(lost), "left to the mechanical translation for a register that depends on the path:", " ".join(lost))
print(len(bodies), "handlers,", len(wrappers), "wrappers")
