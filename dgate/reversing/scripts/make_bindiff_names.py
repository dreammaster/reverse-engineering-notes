"""
Turns a BinDiff result into a rename table (address, name, similarity, confidence, source).

    python make_bindiff_names.py shan_vs_dg.BinDiff ../analysis/names_Dgate.tsv
    python make_bindiff_names.py dg_vs_dgv.BinDiff ../analysis/names_DgateVGA.tsv --same-game

Primary = database with the names, secondary = database that receives them.
Names the target already has (FLIRT signatures) are never touched. A trailing '?'
marks a name that has not been confirmed by reading the code:
  similarity >= 0.95, confidence >= 0.9   name as is ('?' for tiny functions matched only by their position)
  similarity >= 0.80, confidence >= 0.8   name + '?' (not when matched only by position)
Shannara's object handler names (objh_NNN) are dropped, verb handlers lose Shannara's verb number and
get a '?'. With --same-game (SVGA -> VGA build) everything is kept, but only from the first tier.
"""
import re
import sqlite3
import sys

AUTO = ("sub_", "nullsub", "unknown_lib", "loc_", "j_", "def_", "jpt_")
POSITIONAL = ("address sequence", "call sequence", "call reference")


def main():
    src, dst = sys.argv[1:3]
    same = "--same-game" in sys.argv
    db = sqlite3.connect(src)
    rows = db.execute("select f.address1, f.name1, f.address2, f.name2, f.similarity, f.confidence, a.name, f.instructions"
                      " from function f join functionalgorithm a on a.id = f.algorithm order by f.address2").fetchall()
    out, used = [], {r[3] for r in rows}
    for a1, n1, a2, n2, sim, conf, alg, count in rows:
        if n1.startswith(AUTO) or not n2.startswith("sub_"):
            continue
        name = n1
        positional = any(p in alg for p in POSITIONAL)
        tier1 = sim >= 0.95 and conf >= 0.9
        if not tier1 and (same or sim < 0.8 or conf < 0.8 or positional and "reference" not in alg):
            continue
        if not same:
            if name.startswith("objh_"):
                continue
            unsure = not tier1 or positional and count < 8
            m = re.match(r"verbdef_\d+_(.*)", name)
            if m:
                name, unsure = "verbdef_" + m.group(1), True
            if unsure:
                name = name.rstrip("?") + "?"
        base, k = name, 2
        while name in used:
            name = "%s_%d%s" % (base.rstrip("?"), k, "?" if base.endswith("?") else "")
            k += 1
        used.add(name)
        out.append("%#x\t%s\t%.3f\t%.3f\t%#x" % (a2, name, sim, conf, a1))
    with open(dst, "w", newline="\n") as f:
        f.write("address\tname\tsimilarity\tconfidence\tsource_address\n" + "\n".join(out) + "\n")
    print("%s: %d names, %d of them marked '?'" % (dst, len(out), sum("?" in o.split("\t")[1] for o in out)))


main()
