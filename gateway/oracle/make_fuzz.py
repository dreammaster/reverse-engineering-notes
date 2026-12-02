"""Writes a command list of random verb / noun combinations and moves (deterministic for a seed): python make_fuzz.py <vocabulary dump> <seed> <count> > walks/fuzzN.txt
The vocabulary dump is the tab separated list of gw_vocab (index, flags, ..., word); words with flag 1 are verbs, flag 2 nouns."""
import random
import sys

rows = [l.rstrip("\n").split("\t") for l in open(sys.argv[1])]
verbs = [r[4] for r in rows if int(r[1]) & 1 and r[4].isalpha()]
nouns = [r[4] for r in rows if int(r[1]) & 2 and r[4].isalpha()]
skip = set("quit q restart restore save script unscript undo version del erase format md mkdir rd rmdir ren cd chdir chkdsk dir gwcheat zmem timeset volume menu end done resign status brief terse verbose notify music sound textfirst picfirst reconstruct yes no y ok okay oops again wait z sleep nap doze slumber snooze rest relax lie wake awaken dream date system move".split())
verbs = [v for v in verbs if v not in skip]
random.seed(int(sys.argv[2]))
dirs = ["n", "s", "e", "w", "ne", "nw", "se", "sw", "u", "d"]
out = ["# random verbs and nouns, seed %s" % sys.argv[2]]
for i in range(int(sys.argv[3])):
    k = random.random()
    if k < 0.15:
        out.append(random.choice(dirs))
    elif k < 0.25:
        out.append("look")
    elif k < 0.3:
        out.append("inventory")
    else:
        out.append("%s %s" % (random.choice(verbs), random.choice(nouns)))
print("\n".join(out))
