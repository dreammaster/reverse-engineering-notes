"""Precise register-level translation of the game layer of SHANNARA.EXE (Watcom 32-bit) to C++11.

    python tools/handlers_gen.py ../game_out/insns_full.json ../game_out/params.json OUT.cpp NAME-REGEX [retn_map.txt]

Every function becomes `uint32_t name(Game &g, <register parameters>)`. The registers are `uint32_t` locals, the machine stack is the local array `fr`
(`push` stores at the next lower slot, a call that takes stack arguments gets the address of the top slot, like a C `va_list`), flags are kept as the operands
of the last flag-setting instruction and folded into the `if` that consumes them, memory is `g.rd8/16/32` / `g.wr8/16/32` over the original's data segment.
Engine and library functions are members of `Game` (`g.print_obj(args)`, `g.wprintf(args)`, `g.bitset_test(...)`): the printed text is the engine's business
(`print_obj` returns a string handle, which is what the registers carry).

The output restates the game's logic from its code: it is generated into game_out/ (not committed) unless it has been reviewed and cleaned.
"""
import json
import os
import re
import sys

R32 = ["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"]
ARG = ["eax", "edx", "ebx", "ecx"]
TY = {0: "uint8_t", 1: "uint16_t", 2: "uint32_t"}
STY = {0: "int8_t", 1: "int16_t", 2: "int32_t"}
MASK = {0: 0xFF, 1: 0xFFFF, 2: 0xFFFFFFFF}
JCC = {"jz": "eq", "je": "eq", "jnz": "ne", "jne": "ne", "jb": "b", "jc": "b", "jnb": "ae", "jae": "ae", "jnc": "ae", "jbe": "be", "jna": "be", "ja": "a", "jnbe": "a",
       "jl": "l", "jnge": "l", "jge": "ge", "jnl": "ge", "jle": "le", "jng": "le", "jg": "g", "jnle": "g", "js": "s", "jns": "ns"}
SETCC = {k.replace("j", "set", 1): v for k, v in JCC.items()}
# Functions that are not translated: the engine's presentation / input / saving boundary and the services Game implements itself.
ORACLE_STUBBED = {"refresh_room?"}
HAND_ONLY = set("""load_game? save_game? serialize_state? save_io_block? start_encounter? combat_loop? combat_hook_notify? delay? delay_animate? wait_ticks? show_dialog? make_voice?
make_sound refresh_room? send_event? send_event_code? dispatch_event? play_music_entry? set_room_music? journal_render_page? setup_pic_regions? disable_pic_regions? load_pic_sequence?
options_dialog? tutorial_start? play_cutscene? video_open? video_play? video_close? load_string_ sub_286C8 sub_73D1C sub_101A0 sub_22D50 sub_10FA0 wprintf wputchar sprintf_ print_obj bitset_test bitset_set bitset_clear object_has_attr object_set_attr object_clear_attr
object_parent_is object_is_within object_move? run_command? call_object_handler? object_carrier? party_has_member? add_score? object_get_location? object_get_default_verb?
sub_254F4 sub_68EAC object_set_default_verb? object_get_points? object_set_points? object_get_list_head? object_get_next_sibling?""".split())
GAME_LIMIT = 0x75000     # the game layer ends here, the engine / C library start


def closure(funcs, roots):
    byea = {v["ea"]: k for k, v in funcs.items()}
    seen, stack = set(), list(roots)
    while stack:
        k = stack.pop()
        if k in seen:
            continue
        seen.add(k)
        for i in funcs[k]["insns"]:
            if i["mn"] in ("call", "jmp") and i["ops"] and i["ops"][0]["t"] == 7:
                t = byea.get(i["ops"][0]["addr"])
                if t and t not in seen and t not in HAND_ONLY and funcs[t]["ea"] < GAME_LIMIT:
                    stack.append(t)
    return sorted(seen)


def ident(n):
    n = n.replace("?", "_")
    return re.sub(r"\W", "_", n)


class Unsupported(Exception):
    pass


def reg_name(op):
    r, dt = op["reg"], op["dt"]
    if dt == 0:
        r = r - 16 if r >= 16 else r
        return R32[r & 3], (r >> 2) & 1       # register, high byte?
    return R32[r & 7], 0


_ALL = None    # every instruction by address (for the shared endings)


class Func:
    def __init__(self, name, v, params, retn, funcs, byea):
        self.name, self.v, self.params, self.retn, self.funcs, self.byea = name, v, params, retn, funcs, byea
        self.lines = []
        self.pending = None         # (kind, width, a, b): kind cmp (a - b) or res (result a)
        self.d = 0                  # esp relative to entry, in bytes (<= 0)
        self.mind = 0
        self.used_fr = False
        self.temps = 0
        self.ntemps = 0
        self.ebp_d = None

    # ------------------------------------------------------------- expressions
    def ea(self, op):
        t = op["t"]
        if t == 2:
            if "sib" in op:     # [disp32 + index * scale]
                b, i, s = op["sib"]
                if b != 5 or i == 4:
                    raise Unsupported("absolute with base")
                return "(uint32_t)(%s * %d + 0x%Xu)" % (R32[i], s, op["addr"])
            return "0x%Xu" % op["addr"]
        disp = op["addr"]
        sd = disp - (1 << 32) if disp >= 0x80000000 else disp
        if "sib" in op:
            b, i, s = op["sib"]
            if b == 4:          # esp based
                if i != 4:
                    return "(uint32_t)(%s + %s * %d)" % (self.stackaddr(self.d + sd), R32[i], s)
                return self.stackaddr(self.d + sd)
            parts = [R32[b]]
            if i != 4:
                parts.append("%s * %d" % (R32[i], s) if s != 1 else R32[i])
            return "(uint32_t)(%s + (uint32_t)%d)" % (" + ".join(parts), sd) if sd else "(uint32_t)(%s)" % " + ".join(parts)
        ph = op["phrase"]
        if ph == 4:
            return self.stackaddr(self.d + sd)
        return "(uint32_t)(%s + (uint32_t)%d)" % (R32[ph], sd) if sd else R32[ph]

    def stackaddr(self, o):
        """address of esp-relative offset o (0 = the return address, 4 = the first stack argument)"""
        if o == 0:
            raise Unsupported("return address")
        self.used_fr = True
        if o > 0:
            return "(argp + %d)" % (o - 4)
        return "(sp - %d)" % (-o)

    def rd(self, op):
        t, dt = op["t"], op["dt"]
        if t == 1:
            r, hi = reg_name(op)
            if r == "esp":
                self.used_fr = True
                return "(uint32_t)(sp - %d)" % (-self.d) if self.d else "sp"
            if dt == 2:
                return r
            if dt == 1:
                return "(uint16_t)%s" % r
            return "(uint8_t)(%s >> 8)" % r if hi else "(uint8_t)%s" % r
        if t == 5:
            return "0x%Xu" % (op["val"] & MASK[dt])
        if t in (2, 3, 4):
            return "g.rd%d(%s)" % (8 << dt, self.ea(op))
        raise Unsupported("operand type %d" % t)

    def wr(self, op, e):
        t, dt = op["t"], op["dt"]
        if t == 1:
            r, hi = reg_name(op)
            self.touch(r)
            if dt == 2:
                return "%s = %s;" % (r, e)
            if dt == 1:
                return "%s = (%s & 0xFFFF0000u) | (uint16_t)(%s);" % (r, r, e)
            if hi:
                return "%s = (%s & 0xFFFF00FFu) | ((uint32_t)(uint8_t)(%s) << 8);" % (r, r, e)
            return "%s = (%s & 0xFFFFFF00u) | (uint8_t)(%s);" % (r, r, e)
        if t in (2, 3, 4):
            return "g.wr%d(%s, %s);" % (8 << dt, self.ea(op), e)
        raise Unsupported("destination")

    # ------------------------------------------------------------- flags
    def touch(self, reg):
        """a register is about to change: pending flag operands that mention it are stored first"""
        p = self.pending
        if p and (re.search(r"\b%s\b" % reg, p[2]) or (p[3] and re.search(r"\b%s\b" % reg, p[3]))):
            self.materialize()

    def materialize(self):
        p = self.pending
        if not p:
            return
        kind, w, a, b = p
        self.emit("fa = %s;" % a)
        if b is not None:
            self.emit("fb = %s;" % b)
        self.pending = (kind, w, "fa", "fb" if b is not None else None)

    def emit(self, s):
        self.lines.append("  " + s)

    def cond(self, c):
        p = self.pending
        if not p:
            raise Unsupported("flags unknown")
        kind, w, a, b = p
        T, S = TY[w], STY[w]
        if kind == "cmp":
            A, B = "(%s)(%s)" % (T, a), "(%s)(%s)" % (T, b)
            SA, SB = "(%s)(%s)" % (S, a), "(%s)(%s)" % (S, b)
            return {"eq": "%s == %s" % (A, B), "ne": "%s != %s" % (A, B), "b": "%s < %s" % (A, B), "ae": "%s >= %s" % (A, B), "be": "%s <= %s" % (A, B), "a": "%s > %s" % (A, B),
                    "l": "%s < %s" % (SA, SB), "ge": "%s >= %s" % (SA, SB), "le": "%s <= %s" % (SA, SB), "g": "%s > %s" % (SA, SB),
                    "s": "(%s)((%s)(%s) - (%s)(%s)) < 0" % (S, T, a, T, b), "ns": "(%s)((%s)(%s) - (%s)(%s)) >= 0" % (S, T, a, T, b)}[c]
        if kind == "add":       # a = result, b = left operand before the addition (carry = result < b)
            R = "(%s)(%s)" % (T, a)
            return {"eq": "%s == 0" % R, "ne": "%s != 0" % R, "b": "%s < (%s)(%s)" % (R, T, b), "ae": "%s >= (%s)(%s)" % (R, T, b), "be": "%s <= (%s)(%s)" % (R, T, b),
                    "a": "%s > (%s)(%s)" % (R, T, b), "s": "(%s)(%s) < 0" % (S, a), "ns": "(%s)(%s) >= 0" % (S, a), "l": "(%s)(%s) < 0" % (S, a),
                    "ge": "(%s)(%s) >= 0" % (S, a), "le": "(%s)(%s) <= 0" % (S, a), "g": "(%s)(%s) > 0" % (S, a)}[c]
        R = "(%s)(%s)" % (T, a)       # logical result: CF = OF = 0
        return {"eq": "%s == 0" % R, "ne": "%s != 0" % R, "b": "false", "ae": "true", "be": "%s == 0" % R, "a": "%s != 0" % R, "s": "(%s)(%s) < 0" % (S, a), "ns": "(%s)(%s) >= 0" % (S, a),
                "l": "(%s)(%s) < 0" % (S, a), "ge": "(%s)(%s) >= 0" % (S, a), "le": "(%s)(%s) <= 0" % (S, a), "g": "(%s)(%s) > 0" % (S, a)}[c]

    # ------------------------------------------------------------- shared endings
    def with_shared_endings(self):
        """the function's instructions, plus the `pop ... retn` runs of a neighbour that it jumps into (the compiler shares them)"""
        global _ALL
        ins = list(self.v["insns"])
        if _ALL is None:
            _ALL = {i["ea"]: i for v in self.funcs.values() for i in v["insns"]}
        have = {r["ea"] for r in ins}
        for r in list(ins):
            if not (r["mn"] in JCC or r["mn"] == "jmp") or not r["ops"] or r["ops"][0]["t"] != 7:
                continue
            ea, run = r["ops"][0]["addr"], []
            while ea not in have and ea in _ALL and len(run) < 8:
                i = _ALL[ea]
                run.append(i)
                if i["mn"] == "retn" or i["mn"] not in ("pop",):
                    break
                ea += i["size"]
            if run and run[-1]["mn"] == "retn":
                ins += run
                have.update(i["ea"] for i in run)
        return ins

    # ------------------------------------------------------------- calls
    def call(self, r):
        ops = r["ops"]
        if ops[0]["t"] != 7:
            # a call through a register / table / stored address: dispatched at run time on the target's original address
            self.materialize()
            self.used_fr = True
            slot = "(sp - %d)" % (-self.d) if self.d else "sp"
            tgt = self.rd(ops[0])
            if tgt.startswith("g.rd32("):
                tgt = "g.rdPtr32(" + tgt[len("g.rd32("):]       # a code pointer read from the exe image still lacks its relocation
            self.emit("eax = dispatch_by_address(g, %s, eax, edx, ebx, ecx, %s);" % (tgt, slot))
            self.pending = None
            return
        tgt = ops[0]["addr"]
        name = self.byea.get(tgt)
        if name is None:
            raise Unsupported("call to unknown address %X" % tgt)
        regs = self.params.get(name)
        if regs is None:
            raise Unsupported("no parameters for %s" % name)
        self.materialize()
        # stack arguments: the callee gets the address of the top slot
        slot = self.stackaddr(self.d + 4) if self.d + 4 != 0 else "sp"
        slot = "(sp - %d)" % (-self.d) if self.d else "sp"
        self.used_fr = True
        args = ["g"] + [reg for reg in regs] + [slot]
        callee = "g.%s" % ident(name) if name not in self.funcs_gen else ident(name)
        if name in self.funcs_gen:
            callee = ident(name)
            self.emit("eax = %s(%s);" % (callee, ", ".join(args)))
        else:
            self.emit("eax = g.%s(%s);" % (ident(name), ", ".join(args[1:])))
        self.d += self.retn.get(name, 0)      # a callee that removes its stack arguments (retn N)
        self.pending = None

    # ------------------------------------------------------------- body
    def run(self, funcs_gen):
        # first a dry run that only learns the stack depth at every label (a label reached only by a later, backward jump has no depth yet)
        self.dry = True
        self.hint = {}
        self._run(funcs_gen)
        hint = self.hint
        body = getattr(self, "body_d", None)
        self.__init__(self.name, self.v, self.params, self.retn, self.funcs, self.byea)
        self.dry = False
        self.hint = hint
        if body is not None:
            self.body_d = body
        self._run(funcs_gen)

    def _run(self, funcs_gen):
        self.funcs_gen = funcs_gen
        ins = self.with_shared_endings()
        eas = {r["ea"] for r in ins}
        targets = set()
        for r in ins:
            if r["mn"] in JCC or r["mn"] == "jmp":
                if r["ops"] and r["ops"][0]["t"] == 7:
                    tgt = r["ops"][0]["addr"]
                    if r["mn"] == "jmp" and tgt not in eas and tgt in self.byea:
                        continue        # a tail jump into another function: a call and return
                    targets.add(tgt)
                targets.update(r.get("jt", []))
        if any(t not in eas for t in targets):
            raise Unsupported("jump to code outside the function")
        self.flow = {}          # target -> flag states (after materialising) that arrive by a jump
        backward = set()
        for r in ins:
            if (r["mn"] in JCC or r["mn"] == "jmp") and r["ops"] and r["ops"][0]["t"] == 7 and r["ops"][0]["addr"] <= r["ea"]:
                backward.add(r["ops"][0]["addr"])
        depth_at = dict(self.hint)
        reach = True
        prologue = 0
        while prologue < len(ins) and ins[prologue]["mn"] == "push" and ins[prologue]["ops"][0]["t"] == 1:
            prologue += 1
        for k, r in enumerate(ins):
            ea, mn, ops = r["ea"], r["mn"], r["ops"]
            if ea in targets:
                self.materialize()
                self.lines.append("L_%X:;" % ea)
                if ea in depth_at:
                    self.d = depth_at[ea]
                elif not reach:
                    self.d = getattr(self, "body_d", 0)
                states = list(self.flow.get(ea, []))
                if reach:
                    states.append(self.pending)
                # every way in leaves the same kind of compare in fa / fb: the flags are still known
                self.pending = states[0] if states and ea not in backward and all(s == states[0] for s in states) else None
            reach = True
            self.lines.append("  // %s" % re.sub(r"\s+", " ", r["text"].split(";")[0]).strip())
            d0 = self.d
            if self.dry:
                try:
                    self.insn(k, r, prologue, depth_at, eas)
                except Unsupported:
                    pass
                self.hint = dict(depth_at)
            else:
                self.insn(k, r, prologue, depth_at, eas)
            self.mind = min(self.mind, self.d)
            if mn in ("jmp", "retn"):
                reach = False

    def stringop(self, r):
        text = re.sub(r"\s+", " ", r["text"].split(";")[0]).strip()
        parts = text.split()
        mn = r["mn"]
        rep = parts[0] if parts[0] in ("rep", "repe", "repne", "repz", "repnz") else None
        w = {"d": 4, "w": 2, "b": 1}[mn[-1]]
        T = {4: "32", 2: "16", 1: "8"}[w]
        e = self.emit
        self.materialize()
        if mn.startswith("movs"):
            body = "g.wr%s(edi, g.rd%s(esi)); esi += %d; edi += %d;" % (T, T, w, w)
        elif mn.startswith("stos"):
            body = "g.wr%s(edi, %s); edi += %d;" % (T, {"32": "eax", "16": "(uint16_t)eax", "8": "(uint8_t)eax"}[T], w)
        elif mn == "scasb":
            body = "fa = (uint8_t)eax; fb = g.rd8(edi); edi += 1;"
        elif mn == "cmpsb":
            body = "fa = g.rd8(esi); fb = g.rd8(edi); esi += 1; edi += 1;"
        else:
            raise Unsupported(mn)
        if rep is None:
            e(body)
        else:
            stop = {"rep": "", "repe": " if (fa != fb) break;", "repz": " if (fa != fb) break;", "repne": " if (fa == fb) break;", "repnz": " if (fa == fb) break;"}[rep]
            if rep == "rep" and mn in ("scasb", "cmpsb"):
                raise Unsupported("rep with a compare")
            e("while (ecx) { %s ecx--;%s }" % (body, stop))
        if mn in ("scasb", "cmpsb"):
            self.pending = ("cmp", 0, "fa", "fb")

    def note(self, depth_at, tgt):
        if not hasattr(self, "body_d"):
            self.body_d = self.d        # the first jump is inside the body: this is the depth of the frame between the prologue and the epilogues
        depth_at.setdefault(tgt, self.d)

    def insn(self, k, r, prologue, depth_at, eas):
        mn, ops = r["mn"], r["ops"]
        e = self.emit
        if mn == "mov" and ops[0]["t"] == 1 and ops[0]["dt"] == 2 and ops[0]["reg"] == 4:       # mov esp, ebp: leave a frame
            if self.ebp_d is None:
                raise Unsupported("mov esp, reg")
            e("/* esp = ebp */")
            self.d = self.ebp_d
        elif mn == "mov" and ops[1]["t"] == 1 and ops[1]["dt"] == 2 and ops[1]["reg"] == 4 and ops[0]["t"] == 1 and ops[0]["reg"] == 5:
            self.ebp_d = self.d
            e(self.wr(ops[0], self.rd(ops[1])))
        elif mn == "mov":
            e(self.wr(ops[0], self.rd(ops[1])))
        elif mn in ("movzx", "movsx"):
            src = self.rd(ops[1])
            if mn == "movsx":
                src = "(%s)(%s)" % (STY[ops[1]["dt"]], src)
                src = "(uint32_t)%s" % src if ops[0]["dt"] == 2 else "(uint16_t)%s" % src
            e(self.wr(ops[0], src))
        elif mn == "lea":
            e(self.wr(ops[0], self.ea(ops[1])))
        elif mn == "push":
            v = self.rd(ops[0])
            self.d -= 4
            self.used_fr = True
            e("g.wr32(sp - %d, %s);" % (-self.d, v))
        elif mn == "pop":
            self.used_fr = True
            e(self.wr(ops[0], "g.rd32(sp - %d)" % (-self.d) if self.d else "g.rd32(sp)"))
            self.d += 4
        elif mn in ("add", "sub") and ops[0]["t"] == 1 and ops[0]["reg"] == 4 and ops[0]["dt"] == 2:
            n = ops[1]["val"]
            self.d += n if mn == "add" else -n
        elif mn in ("add", "sub", "and", "or", "xor", "adc", "sbb"):
            w = ops[0]["dt"]
            if mn in ("adc", "sbb"):
                if not self.pending:
                    raise Unsupported("flags unknown")
                carry = self.cond("b")
                a, b = self.rd(ops[0]), self.rd(ops[1])
                self.materialize()
                carry = self.cond("b")
                e(self.wr(ops[0], "(%s)(%s %s %s %s (%s ? 1 : 0))" % (TY[w], a, "+" if mn == "adc" else "-", b, "+" if mn == "adc" else "-", carry)))
                self.pending = None
                return
            if mn == "xor" and ops[0]["t"] == 1 and ops[1]["t"] == 1 and ops[0]["reg"] == ops[1]["reg"] and ops[0]["dt"] == ops[1]["dt"]:
                e(self.wr(ops[0], "0"))
                self.pending = ("res", w, "0", None)
                return
            a, b = self.rd(ops[0]), self.rd(ops[1])
            sym = {"add": "+", "sub": "-", "and": "&", "or": "|", "xor": "^"}[mn]
            res = "(%s)(%s %s %s)" % (TY[w], a, sym, b)
            # the result may be written over an operand: keep the flag operands in temporaries
            self.materialize()
            self.ntemps += 1
            if mn == "sub":
                e("fa = %s; fb = %s;" % (a, b))
                e(self.wr(ops[0], "(%s)(fa - fb)" % TY[w]))
                self.pending = ("cmp", w, "fa", "fb")
            elif mn == "add":
                e("fa = %s; fb = %s;" % (a, b))
                e(self.wr(ops[0], "(%s)(fa + fb)" % TY[w]))
                self.pending = ("add", w, "(%s)(fa + fb)" % TY[w], "fa")
            else:
                e("fa = %s;" % res)
                e(self.wr(ops[0], "fa"))
                self.pending = ("res", w, "fa", None)
        elif mn in ("inc", "dec"):
            w = ops[0]["dt"]
            self.materialize()
            e("fa = (%s)(%s %s 1);" % (TY[w], self.rd(ops[0]), "+" if mn == "inc" else "-"))
            e(self.wr(ops[0], "fa"))
            self.pending = ("res", w, "fa", None)
        elif mn == "neg":
            w = ops[0]["dt"]
            self.materialize()
            e("fa = (%s)(0 - %s);" % (TY[w], self.rd(ops[0])))
            e(self.wr(ops[0], "fa"))
            self.pending = ("res", w, "fa", None)
        elif mn == "not":
            e(self.wr(ops[0], "(%s)(~%s)" % (TY[ops[0]["dt"]], self.rd(ops[0]))))
        elif mn in ("shl", "sal", "shr", "sar"):
            w = ops[0]["dt"]
            n = self.rd(ops[1])
            a = self.rd(ops[0])
            if mn in ("shl", "sal"):
                x = "(%s)(%s << (%s))" % (TY[w], a, n)
            elif mn == "shr":
                x = "(%s)(%s >> (%s))" % (TY[w], a, n)
            else:
                x = "(%s)((%s)%s >> (%s))" % (TY[w], STY[w], a, n)
            self.materialize()
            e("fa = %s;" % x)
            e(self.wr(ops[0], "fa"))
            self.pending = ("res", w, "fa", None)
        elif mn == "cmp":
            self.pending = ("cmp", ops[0]["dt"], self.rd(ops[0]), self.rd(ops[1]))
        elif mn == "test":
            self.pending = ("res", ops[0]["dt"], "(%s & %s)" % (self.rd(ops[0]), self.rd(ops[1])), None)
        elif mn in JCC:
            tgt = ops[0]["addr"]
            self.note(depth_at, tgt)
            self.materialize()
            self.flow.setdefault(tgt, []).append(self.pending)
            e("if (%s) goto L_%X;" % (self.cond(JCC[mn]), tgt))
        elif mn == "jmp":
            if "jt" in r:
                idx = "(%s >> 2)" % R32[ops[0]["phrase"]] if r.get("jt_scaled") else R32[ops[0]["sib"][1]]
                self.materialize()
                lines = ["switch (%s) {" % idx]
                for kk, t in enumerate(r["jt"]):
                    self.note(depth_at, t)
                    lines.append("    case %d: goto L_%X;" % (kk, t))
                lines.append("    default: break;")
                lines.append("  }")
                e("\n  ".join(lines))
            elif ops[0]["t"] == 7:
                tgt = ops[0]["addr"]
                if tgt in eas:
                    self.note(depth_at, tgt)
                    self.materialize()
                    self.flow.setdefault(tgt, []).append(self.pending)
                    e("goto L_%X;" % tgt)
                else:
                    # tail jump into another function
                    name = self.byea.get(tgt)
                    if name is None or name not in self.params:
                        raise Unsupported("tail jump to %X" % tgt)
                    self.call(r)
                    e("g.sp = sp; return eax;")
            else:
                raise Unsupported("indirect jump")
        elif mn == "call":
            self.call(r)
        elif mn == "retn":
            self.materialize()
            e("g.sp = sp; return eax;")
        elif mn == "cwde":
            e("eax = (uint32_t)(int32_t)(int16_t)eax;")
        elif mn == "cwd":
            e("edx = ((int16_t)eax < 0) ? (edx | 0xFFFFu) : (edx & 0xFFFF0000u);")
        elif mn == "cdq":
            e("edx = ((int32_t)eax < 0) ? 0xFFFFFFFFu : 0u;")
        elif mn in ("idiv", "div"):
            w = ops[-1]["dt"]
            if w != 2:
                raise Unsupported("narrow division")
            s = rd = self.rd(ops[-1])
            if mn == "idiv":
                e("{ int64_t n = ((int64_t)(int32_t)edx << 32) | eax; int32_t q = (int32_t)(n / (int32_t)%s), m = (int32_t)(n %% (int32_t)%s); eax = (uint32_t)q; edx = (uint32_t)m; }" % (s, s))
            else:
                e("{ uint64_t n = ((uint64_t)edx << 32) | eax; uint32_t q = (uint32_t)(n / %s), m = (uint32_t)(n %% %s); eax = q; edx = m; }" % (s, s))
        elif mn in ("imul",) and len(ops) == 2:
            e(self.wr(ops[0], "(%s)((%s)%s * (%s)%s)" % (TY[ops[0]["dt"]], STY[ops[0]["dt"]], self.rd(ops[0]), STY[ops[0]["dt"]], self.rd(ops[1]))))
        elif mn in ("imul",) and len(ops) == 3:
            e(self.wr(ops[0], "(%s)((%s)%s * (%s)%s)" % (TY[ops[0]["dt"]], STY[ops[0]["dt"]], self.rd(ops[1]), STY[ops[0]["dt"]], self.rd(ops[2]))))
        elif mn in SETCC:
            e(self.wr(ops[0], "(%s) ? 1 : 0" % self.cond(SETCC[mn])))
        elif mn == "xchg":
            e("{ uint32_t t = %s; %s %s }" % (self.rd(ops[0]), self.wr(ops[0], self.rd(ops[1])), self.wr(ops[1], "t")))
        elif mn in ("movsd", "movsb", "movsw", "stosd", "stosb", "stosw", "scasb", "cmpsb"):
            self.stringop(r)
        elif mn == "nop":
            pass
        else:
            raise Unsupported(mn)


def generate(funcs, params, retn, names):
    byea = {v["ea"]: k for k, v in funcs.items()}
    gen = set(names)
    for _ in range(2):          # functions that cannot be translated are called as Game members instead
        rejected = set()
        for n in names:
            f = Func(n, funcs[n], params, retn, funcs, byea)
            try:
                f.run(gen)
            except (Unsupported, KeyError, IndexError) as ex:
                rejected.add(n)
                if os.environ.get("GEN_WHY"):
                    print("rejected", n, repr(ex))
        gen = set(names) - rejected
    out, bad = [], {}
    sigs = []
    for n in names:
        v = funcs[n]
        if n not in gen:
            bad[n] = "rejected"
            continue
        f = Func(n, v, params, retn, funcs, byea)
        try:
            f.run(gen)
        except (Unsupported, KeyError, IndexError) as ex:
            bad[n] = str(ex)
            continue
        regs = params.get(n, [])
        sig = "uint32_t %s(Game &g%s, uint32_t argp = 0)" % (ident(n), "".join(", uint32_t %s" % r for r in regs))
        sig_def = "uint32_t %s(Game &g%s, uint32_t argp)" % (ident(n), "".join(", uint32_t %s" % r for r in regs))
        sigs.append(sig + ";")
        decl = ["  uint32_t %s;" % ", ".join("%s = 0" % r for r in R32 if r not in regs and r != "esp" and r != "ebp") if True else ""]
        decl = ["  uint32_t %s;" % ", ".join(("%s = 0" % r) for r in ("eax", "ecx", "edx", "ebx", "esi", "edi", "ebp") if r not in regs)]
        decl.append("  uint32_t fa = 0, fb = 0;")
        if n in ORACLE_STUBBED:
            decl.append("  if (!g.liveRoomRefresh || g.refreshDepth > 3) return 0;      // the unicorn oracle stubs this routine, so the tests that compare with it do too; the depth guard stops a room handler that re-enters the room endlessly")
            decl.append("  struct Depth { Game &g; explicit Depth(Game &x) : g(x) { g.refreshDepth++; } ~Depth() { g.refreshDepth--; } } depth_(g);")
        decl.append("  uint32_t sp = g.sp; g.sp = sp - %d; (void)sp; (void)argp;" % (-f.mind + 16))
        body = "\n".join(f.lines)
        out.append("// %s @ 0x%X\n%s {\n%s\n%s\n}\n" % (n, v["ea"], sig_def, "\n".join(decl), body))
    return out, sigs, bad


def main():
    HAND_ONLY.difference_update(os.environ.get("GEN_ALLOW", "").split())      # GEN_ALLOW="name ...": translate these after all (tools/gen_cutscenes.py)
    funcs = json.load(open(sys.argv[1]))
    params = json.load(open(sys.argv[2]))
    retn = {}
    if len(sys.argv) > 5:
        for l in open(sys.argv[5]).read().split("\n"):
            if l.strip():
                k, v = l.rsplit(None, 1)
                retn[k] = int(v)
    pat = re.compile(sys.argv[4])
    names = [k for k in funcs if pat.search(k)]
    roots_file = os.path.join(os.path.dirname(os.path.abspath(__file__)), "code_table_roots.txt")
    if os.path.exists(roots_file) and not os.environ.get("GEN_NO_ROOTS"):
        names += [l.strip() for l in open(roots_file) if l.strip() and not l.startswith("#") and l.strip() in funcs and l.strip() not in names]
    if len(sys.argv) > 6 and sys.argv[6] == "closure":
        names = closure(funcs, names)
    out, sigs, bad = generate(funcs, params, retn, names)
    reg = ["void registerObjectHandlers(Game &g);", ""]
    adapters, regs = [], []
    for n in names:
        mv = re.match(r"verbdef_(\d+)", n)
        if mv and n not in bad:
            adapters.append("static int adaptv_%s(Game &g) { return (int)%s(g); }" % (mv.group(1), ident(n)))
            regs.append("  if (!g.hasVerbDefault(%d)) g.setVerbDefault(%d, adaptv_%s);" % (int(mv.group(1)), int(mv.group(1)), mv.group(1)))
            continue
        m = re.match(r"objh_(\d+)$", n)
        if m and n not in bad:
            ps = params.get(n, [])
            args = ", ".join("(uint32_t)mode" if r in ("eax", "edx") else "0" for r in ps)
            adapters.append("static int adapt_%s(Game &g, int mode) { (void)mode; return (int)%s(g%s); }" % (m.group(1), n, ", " + args if args else ""))
            regs.append("  g.setObjectHandler(%d, adapt_%s);" % (int(m.group(1)), m.group(1)))
    gen_names = [n for n in names if n not in bad and n in funcs]
    disp = ["uint32_t dispatch_by_address(Game &g, uint32_t addr, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t argp) {", "  (void)eax; (void)edx; (void)ebx; (void)ecx; (void)argp;", "  if (getenv(\"SHANNARA_TRACE_DISPATCH\")) fprintf(stderr, \"dispatch %X eax %X edx %X\\n\", addr, eax, edx);", "  switch (addr) {"]
    for n in gen_names:
        if n.startswith("verbdef_"):            # (an object handler may also be called through a pointer table: objh_600)
            continue
        ps = params.get(n)
        if ps is None:
            continue
        disp.append("  case 0x%Xu: return %s(g%s, argp);" % (funcs[n]["ea"], ident(n), "".join(", " + r for r in ps)))
    disp += ["  default: return g.stub(\"dispatch_by_address\");", "  }", "}", ""]
    sigs.append("uint32_t dispatch_by_address(Game &g, uint32_t addr, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t argp);")
    hooks = []
    if "sub_1F0E4" not in bad and "sub_1F3C0" not in bad and "update_room_light?" not in bad:
        adapters += ["static int hook_go(Game &g, int d) { return (int)sub_1F0E4(g, (uint32_t)d); }",
                     "static int hook_door(Game &g, int d) { return (int)sub_1F3C0(g, (uint32_t)d); }",
                     "static void hook_light(Game &g, int a) { update_room_light_(g, (uint32_t)a); }"]
        adapters.append("static int hook_call(Game &g, uint32_t a, int mode) { return (int)dispatch_by_address(g, a, (uint32_t)mode, 0, 0, 0, 0); }")
        hooks = ["  g.hookCall = hook_call;", "  g.hookGo = hook_go; g.hookDoor = hook_door; g.hookLight = hook_light;"]
    out = out + disp + adapters + ["void registerObjectHandlers(Game &g) {"] + hooks + regs + ["}", ""]
    head = ["// GENERATED by tools/handlers_gen.py from the decoded SHANNARA.EXE - not committed", '#include "shannara/gen/runtime.h"', "#include <cstdio>", "#include <cstdlib>", "namespace Shannara {", ""]
    whole = "\n".join(head + sigs + [""] + out + ["} // namespace Shannara", ""])
    # the choice boxes and help pages are the front end's to show (Game::choose, Game::showHelp)
    whole = re.sub(r"eax = choice_dialog_\(g, eax, edx, ecx, \(sp - \d+\)\);", "eax = g.choose(eax, edx);", whole)
    whole = re.sub(r"eax = show_help_page_\(g, eax, ecx, \(sp - \d+\)\);", "eax = g.showHelp(eax);", whole)
    # the game over screen's choices leave through longjmp or the program's end in the original: the front end carries them out (Game::gameOver)
    whole = re.sub(r"eax = game_over_screen_\(g, \(sp - \d+\)\);", "eax = g.gameOver(eax);", whole)
    whole = re.sub(r"eax = sub_412D0\(g, \(sp - \d+\)\);", "// sub_412D0 fades the screen to black, waiting on the clock: the front end fades", whole)
    open(sys.argv[3], "w", newline="\n").write(whole)
    print("%d generated, %d rejected" % (len(out), len(bad)))
    import collections
    c = collections.Counter(re.sub(r"[0-9A-Fa-f]{4,}", "N", v) for v in bad.values())
    for k, n in c.most_common(12):
        print("  ", n, k)


if __name__ == "__main__":
    main()
