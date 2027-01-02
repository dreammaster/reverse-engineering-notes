"""
Carries Xanth's function names over to Hoboken from two independent matchers.

    python make_names.py xanth_vs_slh.BinDiff matches.json ../analysis/names_slh.tsv

matches.json is from shannara/reversing/scripts/match_engines.py run with Xanth's
features first and Hoboken's second (extract_func_features.py makes them). Both
games are 16-bit Microsoft C builds of one engine, so BinDiff works too.

Names the target already has (library signatures) are never touched. A trailing
'?' marks a name that has not been confirmed by reading code. A name goes in
without one only when BinDiff is near certain (similarity >= 0.95, confidence
>= 0.9, not a tiny function placed by position alone) or both matchers agree.
Where they disagree, only a near certain BinDiff match survives. Names of Xanth's
own game content and of call stubs are dropped.
"""
import json
import re
import sqlite3
import sys

AUTO = ("sub_", "nullsub", "unknown_lib", "loc_", "j_", "def_", "jpt_", "thunk_")
XANTH_ONLY = re.compile(r"(objh_|exit_fn_|conv|cb_|line_fn|stub_)", re.I)
POSITIONAL = ("address sequence", "call sequence", "call reference")


def usable(name):
    return not name.startswith(AUTO) and not XANTH_ONLY.match(name)


def tier(m):
    """The matcher's confidence, as in xanth/reversing/scripts/make_xanth_names.py (D = too weak)"""
    via = m["via"].split(":")[0]
    r = (m["s_size"] + 6) / (m["x_size"] + 6)
    votes, dice = m.get("votes", 0), m.get("dice", 0)
    if via == "string":
        return "A"
    if via in ("cooc", "signature", "refined", "data-anchor") and 0.4 <= r <= 2.5:
        return "B"
    if via in ("callee-of", "sole-caller-of") and 0.6 <= r <= 1.7 and votes >= 3 and dice >= 0.5:
        return "B"
    if via in ("callee-of", "sole-caller-of", "order-gap", "callee-order") and 0.6 <= r <= 1.7 and m["s_size"] >= 32 and m["x_size"] >= 32:
        return "C"
    return "D"


def bindiff(path):
    """target address -> (name, source address, near certain, good enough)"""
    out = {}
    db = sqlite3.connect(path)
    for a1, n1, a2, n2, sim, conf, alg, count in db.execute(
            "select f.address1, f.name1, f.address2, f.name2, f.similarity, f.confidence, a.name, f.instructions"
            " from function f join functionalgorithm a on a.id = f.algorithm"):
        if not usable(n1) or not n2.startswith("sub_"):
            continue
        positional = any(p in alg for p in POSITIONAL)
        sure = sim >= 0.95 and conf >= 0.9 and not (positional and count < 8)
        good = sure or (sim >= 0.6 and conf >= 0.8 and not (positional and "reference" not in alg))
        if good:
            out[a2] = (n1, a1, sure)
    return out


def main():
    bd = bindiff(sys.argv[1])
    fm = {m["x"]: (m["s_name"], m["s"], tier(m)) for m in json.load(open(sys.argv[2]))
          if usable(m["s_name"]) and m["x_name"].startswith("sub_")}
    fm = {k: v for k, v in fm.items() if v[2] != "D"}

    rows, used, dropped = [], set(), 0
    for ea in sorted(set(bd) | set(fm)):
        b, f = bd.get(ea), fm.get(ea)
        if b and f and b[1] != f[1]:
            if not b[2]:
                dropped += 1
                continue
            f = None
        if b and f:
            name, src, sure, how = b[0], b[1], True, "both"
        elif b:
            name, src, sure, how = b[0], b[1], b[2], "bindiff"
        else:
            name, src, sure, how = f[0], f[1], False, "features-" + f[2]
        if not sure:
            name = name.rstrip("?") + "?"
        base, k = name, 2
        while name in used:
            name = "%s_%d%s" % (base.rstrip("?"), k, "?" if base.endswith("?") else "")
            k += 1
        used.add(name)
        rows.append("%#x\t%s\t%s\t%#x" % (ea, name, how, src))

    with open(sys.argv[3], "w", newline="\n") as out:
        out.write("address\tname\tfound_by\txanth_address\n" + "\n".join(rows) + "\n")
    hows = [r.split("\t")[2].split("-")[0] for r in rows]
    print("%s: %d names, %d marked '?'; %s; %d dropped as the matchers disagree" % (
        sys.argv[3], len(rows), sum("?" in r.split("\t")[1] for r in rows),
        ", ".join("%s %d" % (h, hows.count(h)) for h in ("both", "bindiff", "features")), dropped))


main()
