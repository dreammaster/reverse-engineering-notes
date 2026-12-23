"""
Set DS to the game's data segment in the code that certainly runs with it, so that
`ds:232h` operands show as the named globals (and get cross-references).

DS is traced from the program entry through calls, jumps, push / pop and the dispatch
tables in the code segment.  An instruction is marked only when every path reaching it
has the data segment in DS; everything else (the DCL library, blits that point DS at
sprite data, code no path reaches) keeps DS unknown and its operands stay numeric.

Run after apply_renames.py (it uses the table names and the data segment from the
rename table):

    .\\ida_scripts\\run_ida_script.ps1 -Idb cadaver1\\cad -ScriptName set_ds.py

    CADAVER_DS_DRY=1    report only, change nothing
"""
import os
import sys

import ida_auto
import ida_bytes
import ida_idp
import ida_segment
import ida_segregs
import ida_ua
import idautils
import idc

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "port"))
import common as C  # noqa: E402

DRY = bool(os.environ.get("CADAVER_DS_DRY"))
PARA = C.data_base() >> 4

G, O, E = "G", "O", "E"          # data segment / anything else / whatever DS was on entry
EG = "EG"                        # summaries only: E on some paths, G on others
REGS = ("ax", "bx", "cx", "dx", "si", "di", "bp", "es")
STOP = ("retn", "retf", "iret")
# dispatch tables of near pointers in the code segment, by the names of the rename table
NAMED_TABLES = ("acl_op_table", "event_cond_table", "anim_command_table", "sprite_blit_mode_table")
# Routines the trace cannot follow that are known to give DS back: mjm_read switches stacks,
# panel_refresh_page pops the registers its tail-caller pushed, decimal_string_end shares a
# tail that tests which entry was used, and the error exit of table_record_delete_bytes
# (an empty table) leaves one value on the stack.  level_load only returns with another DS
# from its error exit, after which the game quits.  Cadaver 2's load_cadaver_ini saves 16
# words around rnc_unpack with push and pop loops, which balance.
PRESERVES = ("mjm_read", "panel_refresh_page", "decimal_string_end", "table_record_delete_bytes",
             "level_load", "load_cadaver_ini")
# helpers that jump through the table whose offset the caller loads into a register
TABLE_HELPERS = ("jump_table_dispatch", "jump_table_cs_dispatch")
STACK_DEPTH = 64


def code_segments():
    out = []
    for s in idautils.Segments():
        g = ida_segment.getseg(s)
        if ida_segment.get_segm_class(g) == "CODE":
            out.append((g.start_ea, g.end_ea))
    return out


CODE = code_segments()


def in_code(ea):
    return any(a <= ea < b for a, b in CODE)


def is_head_code(ea):
    return in_code(ea) and ida_bytes.is_code(ida_bytes.get_flags(ea))


class Insn:
    def __init__(self, ea):
        i = ida_ua.insn_t()
        self.size = ida_ua.decode_insn(i, ea)
        self.ea = ea
        self.mnem = i.get_canon_mnem() if self.size else ""
        self.ops = []
        for op in i.ops:
            if op.type == ida_ua.o_void:
                break
            reg = ida_idp.get_reg_name(op.reg, 2) if op.type == ida_ua.o_reg else None
            self.ops.append((op.type, reg, op.value, op.addr))


_cache = {}


def insn(ea):
    if ea not in _cache:
        _cache[ea] = Insn(ea)
    return _cache[ea]


# ------------------------------------------------------------------ dispatch tables
def table_words(base, limit):
    """Targets of a table of near pointers at `base` (in the segment of `base`)."""
    seg = ida_segment.getseg(base)
    out = []
    for k in range(limit):
        w = ida_bytes.get_word(base + 2 * k)
        t = seg.start_ea + w
        if is_head_code(t):
            out.append(t)
    return out


def named_table_targets():
    out = {}
    for name in NAMED_TABLES:
        ea = idc.get_name_ea_simple(name)
        if ea == idc.BADADDR:
            continue
        size = ida_bytes.get_item_size(ea) // 2
        out[name] = table_words(ea, size if size > 1 else 4)
    return out


def table_base_before(ea, regs):
    """The code offset an instruction just before `ea` loads into (or adds to) one of `regs`."""
    seg = ida_segment.getseg(ea)
    p = ea
    for _ in range(24):
        p = idc.prev_head(p)
        if p == idc.BADADDR:
            break
        j = insn(p)
        if j.mnem in ("mov", "add") and len(j.ops) == 2 and j.ops[0][1] in regs and j.ops[1][0] == ida_ua.o_imm:
            v = j.ops[1][2] & 0xFFFF
            if v > 0x100 and is_head_code(seg.start_ea) and in_code(seg.start_ea + v):
                return seg.start_ea + v
    return None


def indirect_targets(ea):
    """Targets of `jmp reg`, `call reg` and `call cs:[bx]` through a table in the code segment.
    Far calls through a pointer in memory (drivers, TAD code, DCL callbacks) have none here."""
    i = insn(ea)
    if not i.ops or i.ops[0][0] == ida_ua.o_mem:
        return []
    base = table_base_before(ea, ("bx", "bp"))
    if base is None:
        return []
    # the blit tables hold one entry per width, the script tables are longer, and `call reg`
    # walks a table of (mask, handler) pairs
    name = idc.get_name(base)
    limit = ida_bytes.get_item_size(base) // 2 if name in NAMED_TABLES else 0
    if limit <= 1:
        limit = 12 if i.mnem.startswith("call") else 6
    return table_words(base, limit)


def successors(ea):
    """-> (flow successors, call targets)"""
    i = insn(ea)
    m = i.mnem
    refs = [t for t in idautils.CodeRefsFrom(ea, False) if is_head_code(t)]
    nxt = ea + i.size
    # IDA's flow flag is clear after an exit to DOS (int 21h, ah = 4Ch)
    falls = is_head_code(nxt) and ida_bytes.is_flow(ida_bytes.get_flags(nxt))
    if m in STOP:
        return [], []
    if m.startswith("call"):
        calls = refs or indirect_targets(ea)
        if any(idc.get_name(t) in TABLE_HELPERS for t in calls):
            base = table_base_before(ea, ("ax", "bp"))
            if base is not None:
                calls = calls + table_words(base, 17)       # the verb table: verbs 0 .. 16
        return ([nxt] if falls else []), calls
    if m.startswith("jmp"):
        return (refs or indirect_targets(ea)), []
    out = list(refs)
    if falls:
        out.append(nxt)
    return out, []


# ------------------------------------------------------------------ abstract interpretation
def start_state(ds):
    return (ds, (O,) * len(REGS), ())


def join_ds(a, b):
    if a == b:
        return a
    return EG if {a, b} <= {E, G, EG} else O


def join(a, b):
    if a == b:
        return a
    ds = join_ds(a[0], b[0])
    regs = tuple(x if x == y else O for x, y in zip(a[1], b[1]))
    n = min(len(a[2]), len(b[2]))
    stack = tuple(x if x == y else O for x, y in zip(a[2][len(a[2]) - n:], b[2][len(b[2]) - n:]))
    return (ds, regs, stack)


def step(ea, state):
    """State after the instruction (calls are handled by the caller)."""
    ds, regs, stack = state
    regs = dict(zip(REGS, regs))
    stack = list(stack)
    i = insn(ea)
    m, ops = i.mnem, i.ops

    def get(op):
        if op[0] == ida_ua.o_reg:
            return ds if op[1] == "ds" else regs.get(op[1], O)
        if op[0] == ida_ua.o_imm:
            return G if (op[2] & 0xFFFF) == PARA else O
        return O

    def put(name, v):
        nonlocal ds
        if name == "ds":
            ds = v
        elif name in regs:
            regs[name] = v
        elif name and name[-1] in "lh":      # al, ah, ...
            r = name[0] + "x"
            if r in regs:
                regs[r] = O

    if m == "mov" and len(ops) == 2:
        if ops[0][0] == ida_ua.o_reg:
            put(ops[0][1], get(ops[1]))
    elif m == "push" and ops:
        stack.append(get(ops[0]))
    elif m.startswith("pushf"):
        stack.append(O)
    elif m.startswith("popf"):
        if stack:
            stack.pop()
    elif m == "pop" and ops:
        v = stack.pop() if stack else O
        if ops[0][0] == ida_ua.o_reg:
            put(ops[0][1], v)
    elif m in ("add", "sub") and len(ops) == 2 and ops[0][1] == "sp" and ops[1][0] == ida_ua.o_imm:
        words = (ops[1][2] & 0xFFFF) // 2      # drops or reserves stack arguments
        if m == "sub":
            stack.extend([O] * words)
        elif words:
            del stack[-words:]
    elif m == "lds":
        ds = O
        put(ops[0][1], O)
    elif m == "xchg" and len(ops) == 2:
        a, b = get(ops[0]), get(ops[1])
        if ops[0][0] == ida_ua.o_reg:
            put(ops[0][1], b)
        if ops[1][0] == ida_ua.o_reg:
            put(ops[1][1], a)
    else:
        if m.startswith("lods"):
            regs["ax"] = regs["si"] = O
        elif m in ("mul", "imul", "div", "idiv", "cwd", "cbw"):
            regs["ax"] = regs["dx"] = O
        elif m == "int":
            regs["ax"] = O
        if ops and ops[0][0] == ida_ua.o_reg and m not in ("cmp", "test", "out"):
            if ops[0][1] != "ds":
                put(ops[0][1], O)
    return (ds, tuple(regs[r] for r in REGS), tuple(stack[-STACK_DEPTH:]))


def after_call(state, summary):
    ds, _, stack = state
    if summary == EG:            # the caller's value or the data segment
        ds = join_ds(ds, G)
    elif summary != E:
        ds = summary
    return (ds, (O,) * len(REGS), stack)


def combined(calls, summaries):
    """One summary for a call that can go to any of `calls`."""
    result = None
    for t in calls:
        v = summaries.get(t, E)
        result = v if result is None else join_ds(result, v)
    return result or E


def stored_addresses():
    """Offsets held as words in the data bytes of the first code segment (jump tables)."""
    a, b = CODE[0]
    out = set()
    for ea in range(a, b - 1):
        if not ida_bytes.is_code(ida_bytes.get_flags(ida_bytes.get_item_head(ea))):
            w = ida_bytes.get_word(ea)
            if w > 0x100 and a + w < b:
                out.add(a + w)
    return out


def program_exit_range():
    """The entry function: a jump into it from elsewhere abandons the routine (restart, exit to DOS)."""
    start = idc.get_inf_attr(idc.INF_START_EA)
    return start, idc.get_func_attr(start, idc.FUNCATTR_END)


def summarize(entry, summaries):
    """DS on return from the routine at `entry`: E (preserved), G or O."""
    if idc.get_name(entry) in PRESERVES:
        return E
    lo, hi = program_exit_range()
    seen = {entry: start_state(E)}
    work = [entry]
    result = None
    while work:
        ea = work.pop()
        st = seen[ea]
        if insn(ea).mnem in STOP:
            ds = st[0]
            result = ds if result is None else join_ds(result, ds)
            continue
        flow, calls = successors(ea)
        out = step(ea, st)
        if calls:
            out = after_call(st, combined(calls, summaries))
        for t in flow:
            if lo <= t < hi and not lo <= ea < hi:
                continue
            new = out if t not in seen else join(seen[t], out)
            if seen.get(t) != new:
                seen[t] = new
                work.append(t)
    return result or E


def all_heads():
    for a, b in CODE:
        ea = a
        while ea < b and ea != idc.BADADDR:
            if ida_bytes.is_code(ida_bytes.get_flags(ea)):
                yield ea
            ea = idc.next_head(ea, b)


def trace():
    heads = list(all_heads())
    entries = set()
    for ea in heads:
        if insn(ea).mnem.startswith("call"):
            entries.update(successors(ea)[1])
    summaries = {}
    for _ in range(8):
        new = {e: summarize(e, summaries) for e in entries}
        if new == summaries:
            break
        summaries = new

    states = {}
    work = []

    def reach(ea, st):
        new = st if ea not in states else join(states[ea], st)
        if states.get(ea) != new:
            states[ea] = new
            work.append(ea)

    lo, hi = program_exit_range()

    def run():
        while work:
            ea = work.pop()
            st = states[ea]
            flow, calls = successors(ea)
            out = step(ea, st)
            if insn(ea).mnem.startswith("call"):
                for t in calls:
                    reach(t, (st[0], st[1], ()))        # registers are live on entry
                out = after_call(st, combined(calls, summaries))
            for t in flow:
                # An abort back into the main loop: it never reloads DS, so the game relies
                # on the data segment there, whatever the trace thinks of the source.
                if lo <= t < hi and not lo <= ea < hi:
                    reach(t, (G, (O,) * len(REGS), ()))
                else:
                    reach(t, out)

    start = idc.get_inf_attr(idc.INF_START_EA)
    reach(start, start_state(O))
    run()
    tables = stored_addresses()
    # Code reached only through a stored address (continuations, interrupt handlers): give it
    # the DS of the instruction that takes the address; a handler starts with an unknown DS.
    while True:
        seeds = []
        for ea in list(states):
            for t, _, value, _ in insn(ea).ops:
                if t != ida_ua.o_imm or (value & 0xFFFF) <= 0x100:
                    continue
                target = ida_segment.getseg(ea).start_ea + (value & 0xFFFF)
                if (target not in states and is_head_code(target)
                        and not ida_bytes.is_flow(ida_bytes.get_flags(target))):
                    isr = idc.get_name(target).endswith("_isr")
                    seeds.append((target, start_state(O if isr else states[ea][0]), ea))
        for target in sorted(tables):
            if target not in states and is_head_code(target) and not ida_bytes.is_flow(ida_bytes.get_flags(target)):
                seeds.append((target, start_state(G), None))
        if not seeds:
            break
        for target, st, src in seeds:
            if target not in states:
                print("seeded %#x %s from %s, DS %s" % (target, idc.get_func_name(target) or "",
                                                      "%#x" % src if src else "a stored address", st[0]))
            reach(target, st)
        run()
    for name, targets in named_table_targets().items():
        for t in sorted(set(targets)):
            if t not in states:
                print("table %s: handler %#x not reached by the trace" % (name, t))
    return heads, states


def direct_ds_operand(ea):
    """Offset of a memory operand addressed through DS by a plain displacement, else None."""
    i = insn(ea)
    for t, _, _, addr in i.ops:
        if t == ida_ua.o_mem and not i.mnem.startswith(("call", "jmp")):
            text = idc.GetDisasm(ea).split(";")[0]     # names bring their comments with them
            if any(p in text for p in ("cs:", "es:", "ss:")):
                return None
            return addr & 0xFFFF
    return None


def main():
    heads, states = trace()
    ds_reg = ida_idp.str2reg("ds")
    good = {ea for ea in heads if ea in states and states[ea][0] == G}
    n = dict(good=0, other=0, unreached=0)
    where = {}
    for ea in heads:
        if direct_ds_operand(ea) is None:
            continue
        key = "good" if ea in good else ("other" if ea in states else "unreached")
        n[key] += 1
        if key != "good":
            f = idc.get_func_name(ea) or "(no function)"
            where.setdefault((key, f), []).append(ea)
    print("data segment %04X; %d instructions, %d reached, %d with DS = data" % (PARA, len(heads), len(states), len(good)))
    print("direct DS operands: %(good)d resolved, %(other)d with another DS, %(unreached)d unreached" % n)
    for (key, f), eas in sorted(where.items(), key=lambda kv: kv[1][0]):
        print("  %-9s %-40s %3d from %#x" % (key, f, len(eas), eas[0]))
    if DRY:
        print("(DRY RUN)")
        return

    # code the trace never reaches keeps what IDA already knew about it
    good |= {ea for ea in heads if ea not in states and ida_segregs.get_sreg(ea, ds_reg) == PARA}

    def write():
        """Set DS wherever IDA's value differs; -> how many places differed."""
        changed = 0
        for ea in heads:
            want = PARA if ea in good else idc.BADSEL
            have = ida_segregs.get_sreg(ea, ds_reg)
            if (have == PARA) != (ea in good):
                ida_segregs.split_sreg_range(ea, ds_reg, want, ida_segregs.SR_user, True)
                changed += 1
        return changed

    # IDA keeps its own range boundaries and can add more while reanalysing, so repeat
    for attempt in range(4):
        changed = write()
        for ea in heads:
            if ea in good and direct_ds_operand(ea) is not None:
                ida_auto.plan_ea(ea)
        ida_auto.auto_wait()
        print("pass %d: %d place(s) set" % (attempt + 1, changed))
        if not changed:
            break
    wrong = [ea for ea in heads if (ida_segregs.get_sreg(ea, ds_reg) == PARA) != (ea in good)]
    print("instructions whose DS still differs: %d" % len(wrong))
    print("DS set")


main()
