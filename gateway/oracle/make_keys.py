"""
Builds the key scripts of the original (DOSBox oracle) and of the port from one list of game commands.

    python make_keys.py commands.txt name        writes name.oracle.keys and name.port.keys next to commands.txt (the game commands themselves: one per line,
                                                  `#` lines are comments).  The oracle script also records a SCRIPT transcript in <name>.txt in the game folder.

`# SPACES n` (a comment line) types n spaces before every game command.  Lines that start with `{` are key tokens (`{SPACE}{NOENTER}`, `{WAIT n}`, `{MOVE fx fy}` ...), see README.md.  `@code N` sets the four dials of the ship console to the
Nth (1..6) of the six assigned course codes, which differ between the original and the port (the random numbers of the two do not run in step): they are read from
name.codes, the lines `oracle: dddd dddd ...` and `port: dddd dddd ...` (the display order of the CODE button; getcodes.py reads them from a run), and `@dial dddd`
sets the dials to the digits given (codes that the game prints in its text).  The dials keep their value until the next `sit` (the console starts at 0000 again), so only the difference is clicked.
"""
import os
import sys

src, name = sys.argv[1], sys.argv[2]
cmds = [l.rstrip("\r\n") for l in open(src) if l.strip() and not l.startswith("#")]
spaces = 0         # `# SPACES n` in the list: n spaces are typed before every game command (a key that a cutscene or a pause waits for eats one, instead of the first letter of the command)
for l in open(src):
    if l.startswith("# SPACES "):
        spaces = int(l.split()[2])
d = os.path.dirname(os.path.abspath(src))
sys.path.insert(0, os.path.join(d, ".."))
import consolekeys


CLICKS = {"@code": (107, 620), "@go": (653, 210), "@return": (653, 345), "@orbit": (870, 250), "@land": (870, 450), "@info": (107, 850), "@view": (107, 735)}      # per mille of the screen


def click(fx, fy):
    return ["{MOVE %d %d}" % (fx, fy), "{WAIT 3000}", "{MDOWN}", "{WAIT 3000}", "{MUP}", "{WAIT 8000}"]


def expand(cmds, codes, spaces=0, codemap=None):
    out, dials, fresh = [], (0, 0, 0, 0), False
    for c in cmds:
        if spaces and not c.startswith("{") and not c.startswith("@") and not c.endswith("{NOENTER}"):
            out += ["{SPACE}{NOENTER}"] * spaces
        if c == "@codebtn":          # the CODE button (shows the list of course codes on the console screen)
            out += click(*CLICKS["@code"]) + click(*CLICKS["@code"])
            continue
        if c in CLICKS:          # @go @return @orbit @land: a click on that button of the ship console (the first click after a cutscene is lost, so a click on the CODE button comes first)
            out += click(*CLICKS["@code"]) + click(*CLICKS[c])
            continue
        if c.startswith("@code ") or c.startswith("@dial "):
            code = (codes[int(c.split()[1]) - 1] if int(c.split()[1]) <= len(codes) else "0000") if c.startswith("@code ") else c.split()[1]
            if codemap and code in codemap:          # the codes of the Part 2 worlds differ between the original and the port (`@dial` names the port's code, walks/oracle.codemap maps it)
                code = codemap[code]
            if fresh:          # the first click on the console is lost (the first dial would stay a digit short): a click on the CODE button first
                out += ["{MOVE 107 620}", "{WAIT 3000}", "{MDOWN}", "{WAIT 3000}", "{MUP}", "{WAIT 8000}"]
                fresh = False
            out += consolekeys.dial_lines(code, dials)
            dials = tuple(int(x) for x in code)
        else:
            if c == "sit":          # the console starts with all four dials at 0 every time
                dials, fresh = (0, 0, 0, 0), True
            out.append(c)
    return out


codes = {"oracle": [], "port": []}
if os.path.exists(os.path.join(d, name + ".codes")):
    for l in open(os.path.join(d, name + ".codes")):
        if ":" in l and not l.startswith("#"):
            k, v = l.split(":", 1)
            codes[k.strip()] = v.split()
codemap = {}
if os.path.exists(os.path.join(d, "oracle.codemap")):
    for l in open(os.path.join(d, "oracle.codemap")):
        if len(l.split()) == 2 and not l.startswith("#"):
            codemap[l.split()[0]] = l.split()[1]
oracle = ["{WAIT 4000}", "{SPACE}{NOENTER}", "{WAIT 20000}", "{SPACE}{NOENTER}", "{WAIT 20000}", "{F4}{NOENTER}", "script", name + ".txt"] + expand(cmds, codes["oracle"], spaces, codemap)
port = ["{SPACE}{NOENTER}", "{SPACE}{NOENTER}", "{F4}{NOENTER}"] + expand(cmds, codes["port"], spaces)      # F4: the text only layout (no MORE prompts), like the oracle script
open(os.path.join(d, name + ".oracle.keys"), "w", newline="\n").write("\n".join(oracle) + "\n")
open(os.path.join(d, name + ".port.keys"), "w", newline="\n").write("\n".join(port) + "\n")
print("%d commands" % len(cmds))
