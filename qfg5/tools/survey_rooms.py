#!/usr/bin/env python3
"""Run an IDAPython survey script over every room DLL (6 in parallel, each DLL copied into its own scratch dir).

  python tools/survey_rooms.py <script.py> <out dir> [rooms dir]

Examples:
  python tools/survey_rooms.py tools/ida_engine_uses.py  %TEMP%/survey      -> eu_<dll>.tsv
  python tools/survey_rooms.py tools/ida_obj_uses.py     %TEMP%/survey      -> ou_<dll>.tsv
Env: IDAT (default C:\\Program Files\\IDA Pro 8.3\\idat.exe), QFG5_ROOMS (default GOG install WData\\Rooms).
"""
import concurrent.futures, glob, os, shutil, subprocess, sys, tempfile

IDAT = os.environ.get("IDAT", r"C:\Program Files\IDA Pro 8.3\idat.exe")
script = os.path.abspath(sys.argv[1])
out = os.path.abspath(sys.argv[2])
rooms = sys.argv[3] if len(sys.argv) > 3 else os.environ.get("QFG5_ROOMS", r"D:\GOG Games\Quest for Glory 5\WData\Rooms")
os.makedirs(out, exist_ok=True)
work = tempfile.mkdtemp(prefix="qfg5survey_")

def run(dll):
    name = os.path.basename(dll)
    d = os.path.join(work, name)
    os.makedirs(d)
    local = os.path.join(d, name)
    shutil.copy(dll, local)
    env = dict(os.environ, QFG5_OUT=out)
    subprocess.run([IDAT, "-A", "-c", "-L" + os.path.join(d, "ida.log"), "-S" + script, local],
                   env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
    shutil.rmtree(d, ignore_errors=True)
    return name

dlls = sorted(glob.glob(os.path.join(rooms, "Room*.dll")))
with concurrent.futures.ThreadPoolExecutor(6) as ex:
    for n in ex.map(run, dlls):
        print("done", n, flush=True)
shutil.rmtree(work, ignore_errors=True)
