#!/usr/bin/env python3
"""Driver for the QfG5 IDA workflow.

  python tools/ida.py create   # make ida/QfG5.idb from the game exe (slow, ~40s)
  python tools/ida.py apply    # apply annotations/*.tsv, re-export ida/QfG5.asm + .idc
  python tools/ida.py run X.py # run an arbitrary IDAPython script against the idb

Env: QFG5_EXE (default D:\GOG Games\Quest for Glory 5\QfG5.exe), IDAT.
"""
import os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
IDA_DIR = os.path.join(ROOT, "ida")
IDAT = os.environ.get("IDAT", r"C:\Program Files\IDA Pro 8.3\idat.exe")
EXE = os.environ.get("QFG5_EXE", r"D:\GOG Games\Quest for Glory 5\QfG5.exe")
IDB = os.path.join(IDA_DIR, "QfG5.idb")

def idat(*args, extra_env=None):
    env = dict(os.environ, QFG5_ROOT=ROOT)
    env.update(extra_env or {})
    cmd = [IDAT, "-L" + os.path.join(IDA_DIR, "ida.log")] + list(args)
    print(" ".join(cmd))
    subprocess.run(cmd, check=True, env=env, stdout=subprocess.DEVNULL)

def main():
    if len(sys.argv) < 2:
        print(__doc__); return 1
    os.makedirs(IDA_DIR, exist_ok=True)
    cmd = sys.argv[1]
    if cmd == "create":
        idat("-B", "-c", "-TPortable", "-o" + IDB, EXE)
    elif cmd == "apply":
        idat("-A", "-S" + os.path.join(HERE, "ida_apply.py"), IDB)
    elif cmd == "run":
        script = os.path.abspath(sys.argv[2])
        idat("-A", "-S" + script, IDB)
    else:
        print(__doc__); return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())
