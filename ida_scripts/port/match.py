"""
Step 3 (run on the TARGET database, e.g. cadaver2/game): find the candidates there.

    reads   work/rows_src.json, work/insns_src.json, optional work/manual.json
            ({"0x11043": "0x11052", ...}: source ea -> target ea, for routines that differ too much to match)
    env     CADAVER_SRC_TABLE / CADAVER_DST_TABLE  rename tables of the two databases
            (default renames/cadaver1/cad.tsv and renames/cadaver2/game.tsv)
    writes  work/match.json

1. each candidate function is searched for as its masked instruction pattern (unique hit = match);
2. matched routines, the routines named in both tables and every other routine whose first ten
   instructions agree and are unique on both sides are paired up;
3. the paired routines are walked instruction by instruction to learn which data offset of the
   source is which in the target (counted per pair; a count of 1 is weak evidence), and the
   immediates equal to a candidate's data offset are tracked as a cross check for arrays.

Run with -NoExport.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *  # noqa: E402,F401,F403
import common as C  # noqa: E402

sys.path.insert(0, os.path.join(C.ROOT, "tools"))
import renames_lib as R  # noqa: E402

src = json.load(open(C.wpath("rows_src.json")))
rows = src["rows"]
sins = {int(k): v for k, v in json.load(open(C.wpath("insns_src.json"))).items()}
manual = {}
if os.path.exists(C.wpath("manual.json")):
    manual = {int(k, 0): int(v, 0) for k, v in json.load(open(C.wpath("manual.json"))).items()}
lo, hi = C.code_range()
dbase = C.data_base()
code = ida_bytes.get_bytes(lo, hi - lo)

found, report = {}, []
for r in rows:
    if r["kind"] != "func":
        continue
    b = bytes.fromhex(r["pat"][0])
    m = [c == "1" for c in r["pat"][1]]
    rx = C.to_regex(b, m)
    hits, pos = [], 0
    while True:
        mm = rx.search(code, pos)
        if not mm:
            break
        hits.append(lo + mm.start())
        pos = mm.start() + 1
    if len(hits) == 1:
        found[r["ea"]] = hits[0]
    report.append((r["new"], r["ea"], hits))
found.update(manual)


def tsv_funcs(env, default):
    p = os.environ.get(env) or os.path.join(C.ROOT, default)
    rws, _ = R.parse_tsv(p)
    return {x.new: x.ea for x in rws if x.kind == "func"}


t1 = tsv_funcs("CADAVER_SRC_TABLE", "renames/cadaver1/cad.tsv")
t2 = tsv_funcs("CADAVER_DST_TABLE", "renames/cadaver2/game.tsv")
pairs = {t1[n]: t2[n] for n in t1 if n in t2}
pairs.update(found)

# structural pairing
gall = {}
for fea in idautils.Functions():
    f = ida_funcs.get_func(fea)
    ea, l = fea, []
    while ea < f.end_ea and len(l) < 10:
        insn = ida_ua.insn_t()
        n = ida_ua.decode_insn(insn, ea)
        if n == 0:
            break
        l.append((n, insn.itype))
        ea += n
    if len(l) == 10:
        gall.setdefault(tuple(l), []).append(fea)
ckeys = {}
for cea, cl in sins.items():
    if len(cl) >= 10:
        ckeys.setdefault(tuple((x[0], x[1]) for x in cl[:10]), []).append(cea)
auto = 0
for key, ceas in ckeys.items():
    if len(ceas) == 1 and len(gall.get(key, [])) == 1 and ceas[0] not in pairs and gall[key][0] not in pairs.values():
        pairs[ceas[0]] = gall[key][0]
        auto += 1

watch = {r["off"] for r in rows if r["kind"] == "data"}
mapcount, immmap = {}, {}
for cea, gea in pairs.items():
    cl = sins.get(cea)
    if cl is None:
        continue
    ea = gea
    for ci in cl:
        insn = ida_ua.insn_t()
        n = ida_ua.decode_insn(insn, ea)
        if n != ci[0] or insn.itype != ci[1]:
            break
        for a, b2 in zip(ci[3], C.imm_operands(insn)):
            if a in watch:
                immmap.setdefault(a, []).append(b2)
        for a, b2 in zip(ci[2], C.mem_operands(insn, ea)):
            if a >= 0x20 and b2 >= 0:
                mapcount[(a, b2)] = mapcount.get((a, b2), 0) + 1
        ea += n

gsig = {}
for cea, gea in found.items():
    f0 = ida_funcs.get_func(gea)
    isf = bool(f0 and f0.start_ea == gea)
    bb, mm = C.masked(gea, 40, (f0.end_ea - gea) if isf else None)
    gsig[str(cea)] = dict(ea=gea, sig=C.sig_str(bb, mm, 16), isfunc=isf, cur=ida_name.get_ea_name(gea), segoff=C.segoff(gea))
json.dump(dict(data_base=dbase, data_para=C.data_para(), gsig=gsig, report=report, npairs=len(pairs), auto_pairs=auto,
               mapcount=["%d:%d:%d" % (a, c, n) for (a, c), n in mapcount.items()],
               immmap={str(k): v for k, v in immmap.items()}),
          open(C.wpath("match.json"), "w"), indent=1)
print("matched %d of %d functions; %d pairs (%d structural); %d data operand pairs" % (
    len(found), len(report), len(pairs), auto, len(mapcount)))
