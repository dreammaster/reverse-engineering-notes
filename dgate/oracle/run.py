"""
Runs the original game from scripts in the patched DOSBox (oracle/README.md), without a window, several at a time.

    python oracle/run.py [--vga] [--window] [--sound] [--save DGATE000.SAV] SCRIPT.ts ...

Each script gets a folder of its own, temp/dgate/oracle/<name> (<name>_vga), that holds its screenshots, states, log and savegames (c1, c2 ..., one for each run). The game folder is mounted as a CD,
so nothing is ever written there. The scripts are those of the DOSBox patch (dosbox/timed_script.inc), with these additions:

    include FILE             the lines of another script
    @name                    in waitmem, waitnot and poke: the address of a symbol, or @0x84156 for an address in the database
    <time> state FILE        saves the program's data; oracle/state.py shows and compares them
"""
import argparse
import concurrent.futures
import csv
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TEMP = os.path.join(os.path.dirname(ROOT), "temp")
DOSBOX = os.environ.get("DGATE_DOSBOX", os.path.join(TEMP, "dosbox-dgate", "visualc_net", "Release", "dosbox.exe"))
# where DOS/4GW puts the program's two objects (address in memory - address in the database). It depends on nothing but the program and the DOSBox
# configuration below; state.py checks it with every state it reads
CODE = {"Dgate": 0x19A000, "DgateVGA": 0x199000}
DATA = {"Dgate": 0x194000, "DgateVGA": 0x192000}
DATA_START, DATA_SIZE = 0x80000, 0x36000

INI = "MOUSE=C:\\DGATE\\MOUSE\nMUSIC=QUIET\nSOUND=QUIET\nSPEED=1\nGAMEDATA=D:\\\nPICDATA=D:\\\nVOCDATA=D:\\\nSAVEDATA=C:\\DGATE\\\n"
CONF = """[sdl]
output=surface
autolock=true
priority=higher,higher
[dosbox]
machine=svga_s3
memsize=16
[cpu]
core=dynamic
cycles=fixed 60000
[mixer]
nosound=true
[sblaster]
sbtype=none
[midi]
mpu401=none
[speaker]
pcspeaker=false
[autoexec]
mount c "%s"
mount d "%s" -t cdrom
d:
DGATE.EXE
exit
"""


def symbols(version):
    with open(os.path.join(ROOT, "reversing", "analysis", "symbols_%s.tsv" % version), encoding="utf-8") as f:
        return {r["name"]: int(r["address"], 16) for r in csv.DictReader(f, delimiter="\t")}


def address(text, version, names):
    a = int(text, 16) if re.match(r"0x[0-9a-fA-F]+$", text) else names[text]
    return a + (DATA if a >= DATA_START else CODE)[version]


def read_script(path, version, names):
    out = []
    for line in open(path, encoding="utf-8"):
        line = line.rstrip()
        m = re.match(r"include\s+(\S+)", line)
        if m:
            out += read_script(os.path.join(os.path.dirname(path), m.group(1)), version, names)
            continue
        if line.lstrip().startswith("#"):
            continue
        line = re.sub(r"@(\w+\??)", lambda m: "%x" % address(m.group(1), version, names), line)
        line = re.sub(r"^(\S+) state (\S+)$", lambda m: "%s dump %s %x %x" % (m.group(1), m.group(2), DATA_START + DATA[version], DATA_SIZE), line)
        out.append(line)
    return out


def run(path, version, window, timeout, saves, sound=False):
    name = os.path.splitext(os.path.basename(path))[0]
    out = os.path.join(TEMP, "dgate", "oracle", name + ("_vga" if version == "DgateVGA" else ""))
    game = os.path.join(ROOT, "game", "DGATE" + ("VGA" if version == "DgateVGA" else ""))
    # drive C is a new folder every time, because savegames that are there already change the dialogs
    drive = next(d for d in ("c%d" % i for i in range(1, 10000)) if not os.path.exists(os.path.join(out, d)))
    os.makedirs(os.path.join(out, drive, "DGATE"))
    for f in saves:
        shutil.copy2(f, os.path.join(out, drive, "DGATE"))
    def write(file, text, newline="\r\n"):
        with open(os.path.join(out, file), "w", encoding="ascii", newline=newline) as f:
            f.write(text)
    # nothing is heard, but the game waits for its sounds and voices
    write(drive + "/DGATE/LEGEND.INI", INI.replace("SOUND=QUIET", "SOUND=SB16.DIG\nVOICE=SB16.DIG") if sound else INI)
    conf = CONF.replace("sbtype=none", "sbtype=sb16") if sound else CONF
    write("dosbox.conf", conf % (os.path.join(out, drive), game))
    write("script.ts", "\n".join(read_script(path, version, symbols(version))) + "\n", "\n")
    write("log.txt", "")
    env = dict(os.environ, DOSBOX_TSCRIPT=os.path.join(out, "script.ts"), DOSBOX_TSDIR=out, DOSBOX_TSLOG=os.path.join(out, "log.txt"),
               DOSBOX_TIME="700000000")      # the game seeds its random numbers with the time
    if not window:
        env.update(SDL_VIDEODRIVER="dummy", DOSBOX_FAST="1")
    try:
        code = subprocess.run([DOSBOX, "-conf", os.path.join(out, "dosbox.conf"), "-noconsole"], cwd=out, env=env, timeout=timeout).returncode
    except subprocess.TimeoutExpired:
        code = "timeout"
    last = open(os.path.join(out, "log.txt")).read().strip().split("\n")[-1]
    ok = code == 0 and last.endswith("exit")
    return ok, "%s: %s   %s" % (name, "ok" if ok else "FAILED (%s, %s)" % (code, last), os.path.join(out, drive))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("scripts", nargs="+")
    p.add_argument("--vga", action="store_true", help="the VGA version")
    p.add_argument("--window", action="store_true", help="show the window and run at normal speed")
    p.add_argument("--sound", action="store_true", help="with a sound card (sounds and voices, no music)")
    p.add_argument("--save", action="append", default=[], metavar="FILE", help="a savegame (DGATE000.SAV ...) that the game finds")
    p.add_argument("--timeout", type=int, default=300, help="seconds")
    a = p.parse_args()
    if not os.path.exists(DOSBOX):
        sys.exit("no %s: see oracle/README.md" % DOSBOX)
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(min(4, len(a.scripts))) as pool:
        for ok, text in pool.map(lambda s: run(s, "DgateVGA" if a.vga else "Dgate", a.window, a.timeout, a.save, a.sound), a.scripts):
            print(text)
            failed += not ok
    sys.exit(bool(failed))


if __name__ == "__main__":
    main()
