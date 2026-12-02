"""
Builds the key scripts of the original (DOSBox oracle) and of the port from one list of game commands.

    python make_keys.py commands.txt name        writes name.oracle.keys and name.port.keys next to commands.txt (the game commands themselves: one per line,
                                                  `#` lines are comments).  The oracle script also records a SCRIPT transcript in <name>.txt in the game folder.
"""
import os
import sys

src, name = sys.argv[1], sys.argv[2]
cmds = [l.rstrip("\r\n") for l in open(src) if l.strip() and not l.startswith("#")]
d = os.path.dirname(os.path.abspath(src))
oracle = ["{WAIT 4000}", "{SPACE}{NOENTER}", "{WAIT 5000}", "{F4}{NOENTER}", "script", name + ".txt"] + cmds
port = ["{SPACE}{NOENTER}", "{SPACE}{NOENTER}", "{F4}{NOENTER}"] + cmds      # F4: the text only layout (no MORE prompts), like the oracle script
open(os.path.join(d, name + ".oracle.keys"), "w", newline="\n").write("\n".join(oracle) + "\n")
open(os.path.join(d, name + ".port.keys"), "w", newline="\n").write("\n".join(port) + "\n")
print("%d commands" % len(cmds))
