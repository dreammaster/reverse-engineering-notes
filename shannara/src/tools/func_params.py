"""Register parameters of the game's functions (Watcom `#pragma aux` style: eax edx ebx ecx first), found by live-register analysis of the decoded instructions.

    python tools/func_params.py ../game_out/insns_full.json ../game_out/params.json

A register is a parameter when some path from the function's entry reads it before writing it (a `push reg` in the prologue only saves it; a call reads the
parameters of the callee; every function but the C library is assumed to preserve every register except eax). Used by verb_gen.py to print real call
arguments instead of whatever the registers happened to hold.
"""
import json
import sys

R32 = ["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"]
ARG = ["eax", "edx", "ebx", "ecx"]
JCC = {"jz", "je", "jnz", "jne", "jb", "jc", "jnb", "jae", "jnc", "jbe", "jna", "ja", "jnbe", "jl", "jnge", "jge", "jnl", "jle", "jng", "jg", "jnle", "js", "jns"}


def reg_of(op):
    r, dt = op["reg"], op["dt"]
    if dt == 0:
        return R32[(r - 16 if r >= 16 else r) & 3], True
    return R32[r & 7], dt == 1


def operand_regs(op):
    """registers read to address memory"""
    out = []
    if op["t"] in (3, 4):
        if "sib" in op:
            b, i, _ = op["sib"]
            out += [R32[b], R32[i]]
        elif op.get("phrase", 9) < 8:
            out.append(R32[op["phrase"]])
    return out


def use_def(r, params_of):
    mn, ops = r["mn"], r["ops"]
    use, dfn = set(), set()
    if mn == "call":
        if ops and ops[0]["t"] == 7:
            use.update(params_of(ops[0]["addr"]))
        else:
            use.update(operand_regs(ops[0]) if ops else [])
        dfn.add("eax")
        return use, dfn
    if mn in ("push", "pop"):
        o = ops[0]
        if o["t"] == 1:
            if mn == "push":
                use.add(reg_of(o)[0])
            else:
                dfn.add(reg_of(o)[0])
        else:
            use.update(operand_regs(o))
        return use, dfn
    if mn == "cdq":
        return {"eax"}, {"edx"}
    if mn in ("cwde", "cwd"):
        return {"eax"}, {"eax"} if mn == "cwde" else {"edx"}
    if mn in ("idiv", "div"):
        u = {"eax", "edx"}
        if ops[0]["t"] == 1:
            u.add(reg_of(ops[0])[0])
        else:
            u.update(operand_regs(ops[0]))
        return u, {"eax", "edx"}
    if mn in ("mul", "imul") and len(ops) == 1:
        u = {"eax"}
        if ops[0]["t"] == 1:
            u.add(reg_of(ops[0])[0])
        return u, {"eax", "edx"}
    for k, o in enumerate(ops):
        if o["t"] == 1:
            rg, partial = reg_of(o)
            if k == 0 and mn in ("mov", "movzx", "movsx", "lea", "setz", "setnz", "setl", "setg", "setle", "setge", "setb", "seta", "setbe", "setnb", "sete", "setne", "setnl", "setng"):
                dfn.add(rg)
            elif k == 0 and mn in ("xor", "sub", "sbb") and len(ops) == 2 and ops[1]["t"] == 1 and ops[1]["reg"] == o["reg"] and ops[1]["dt"] == o["dt"]:
                dfn.add(rg)
                break
            elif k == 0 and mn in ("cmp", "test"):
                use.add(rg)
            elif k == 0 and mn in ("xchg",):
                use.add(rg)
                dfn.add(rg)
            elif k == 0:
                use.add(rg)
                dfn.add(rg)
            else:
                use.add(rg)
        else:
            use.update(operand_regs(o))
    if mn in ("shl", "shr", "sar", "sal", "rol", "ror") and len(ops) == 2 and ops[1]["t"] == 1:
        use.add("ecx")
    return use, dfn


def analyse(funcs):
    by_ea = {v["ea"]: k for k, v in funcs.items()}
    params = {k: set() for k in funcs}

    def params_of(addr):
        n = by_ea.get(addr)
        return params.get(n, set()) if n else set()
    changed = True
    while changed:
        changed = False
        for name, v in funcs.items():
            ins = v["insns"]
            if not ins:
                continue
            idx = {r["ea"]: k for k, r in enumerate(ins)}
            n = len(ins)
            # register saves of the prologue do not read the register
            pro = 0
            while pro < n and ins[pro]["mn"] == "push" and ins[pro]["ops"][0]["t"] == 1:
                pro += 1
            succ = []
            for k, r in enumerate(ins):
                s = []
                nxt = idx.get(r["ea"] + r["size"])
                mn = r["mn"]
                if mn == "retn":
                    pass
                elif mn == "jmp":
                    if "jt" in r:
                        s = [idx[t] for t in r["jt"] if t in idx]
                    elif r["ops"] and r["ops"][0]["t"] == 7 and r["ops"][0]["addr"] in idx:
                        s = [idx[r["ops"][0]["addr"]]]
                else:
                    if mn in JCC and r["ops"] and r["ops"][0]["t"] == 7 and r["ops"][0]["addr"] in idx:
                        s.append(idx[r["ops"][0]["addr"]])
                    if nxt is not None:
                        s.append(nxt)
                succ.append(s)
            ud = []
            for k, r in enumerate(ins):
                u, d = use_def(r, params_of)
                if k < pro and r["mn"] == "push":
                    u = set()
                if r["mn"] == "pop" and k + 1 < n and ins[k + 1]["mn"] in ("pop", "retn"):
                    pass
                ud.append((u, d))
            live = [set() for _ in range(n)]
            ch = True
            while ch:
                ch = False
                for k in range(n - 1, -1, -1):
                    out = set()
                    for s in succ[k]:
                        out |= live[s]
                    new = (out - ud[k][1]) | ud[k][0]
                    if new != live[k]:
                        live[k] = new
                        ch = True
            p = {x for x in live[0] if x in ARG}
            if p != params[name]:
                params[name] = p
                changed = True
    return {k: [a for a in ARG if a in v] for k, v in params.items()}


def main():
    funcs = json.load(open(sys.argv[1]))
    res = analyse(funcs)
    json.dump(res, open(sys.argv[2], "w"))
    print(len(res), "functions;", sum(1 for v in res.values() if v), "with register parameters")


if __name__ == "__main__":
    main()
