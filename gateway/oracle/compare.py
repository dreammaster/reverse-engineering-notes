"""
Compares the text of a run of the original (the game's SCRIPT transcript, see README.md) with the output of the generated port (`gw_run <exe> run`).

    python compare.py original_transcript.txt port_output.txt

Both texts are split into one block per typed command (a line starting with `>`); inside a block all white space is collapsed to single blanks, because the
port does not wrap lines yet and indents with a tab where the original uses three blanks.  Prints the first differences and exits with 1 when there are any.
"""
import re
import sys

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(errors="replace")


def blocks(text):
    text = text.replace("\r", "")
    out = []
    cur = None
    for line in text.split("\n"):
        if line.startswith("[host]") or line.startswith("score ") and "turns" in line and "clock" in line:
            continue
        m = re.match(r"^>\s*(.*)$", line)
        if m:
            cur = [m.group(1).strip(), []]
            out.append(cur)
        elif cur is not None:
            cur[1].append(line)
    # the original wraps by pixel width, which can leave a punctuation mark alone at the start of a line: "card ." reads "card."
    return [(cmd, re.sub(r"\s+([.,;:!?])", r"", " ".join(" ".join(lines).split()))) for cmd, lines in out]


def main():
    a = blocks(open(sys.argv[1], "rb").read().decode("latin-1"))
    b = blocks(open(sys.argv[2], "rb").read().decode("latin-1"))
    bad = 0
    for i in range(max(len(a), len(b))):
        x = a[i] if i < len(a) else ("<missing>", "")
        y = b[i] if i < len(b) else ("<missing>", "")
        last = i == max(len(a), len(b)) - 1 or i == min(len(a), len(b)) - 1
        if last and x[0] == y[0] and (x[1].startswith(y[1]) or y[1].startswith(x[1])):
            continue      # the end of a run: the transcript of one side stops in the middle of the last reply (the original is killed, the port runs out of keys)
        if x != y:
            bad += 1
            print("command %d: original %r / port %r" % (i, x[0], y[0]))
            print("   original: %s" % x[1][:300])
            print("   port:     %s" % y[1][:300])
    print("%d of %d commands differ" % (bad, max(len(a), len(b))))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
