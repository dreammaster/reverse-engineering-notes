"""Translates the cutscene script `play_cutscene?` (twelve scenes: the opening, the party's deaths, the endings; a jump table over play_video_wait? / play_video_voiced? /
show_dialog? calls) and the game-layer routines it needs with tools/handlers_gen.py into a file of its own, game_out/gen_cut.cpp (game text: not committed). What gen_objh.cpp
defines already is left out; the video routines (video_open? video_play? video_close?) are Game members that record what plays (shannara/cutscene.cpp).

    python tools/gen_cutscenes.py ../game_out/insns_full.json ../game_out/params.json ../game_out/gen_cut.cpp ../game_out/retn_map.txt ../game_out/gen_objh.cpp
"""
import os
import re
import subprocess
import sys
import tempfile

here = os.path.dirname(os.path.abspath(__file__))
tmp = tempfile.mktemp(suffix=".cpp")
env = dict(os.environ, GEN_NO_ROOTS="1", GEN_ALLOW="play_cutscene?")
subprocess.check_call([sys.executable, os.path.join(here, "handlers_gen.py"), sys.argv[1], sys.argv[2], tmp, r"^play_cutscene\?$", sys.argv[4], "closure"], env=env)
text = open(tmp).read()
os.remove(tmp)
cut = text.index("uint32_t dispatch_by_address(Game &g, uint32_t addr, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t argp) {")
text = text[:cut] + "} // namespace Shannara\n"
text = re.sub(r"^uint32_t dispatch_by_address\(.*\);\n", "", text, flags=re.M)
text = re.sub(r"^void registerObjectHandlers\(Game &g\);\n", "", text, flags=re.M)
# drop what gen_objh.cpp defines
have = set(re.findall(r"^uint32_t (\w+)\(Game &g[^;{]*\) \{", open(sys.argv[5]).read(), re.M))
parts = re.split(r"(?m)^(?=// [^\n]* @ 0x[0-9A-F]+\n)", text)
out = [parts[0]]
for p in parts[1:]:
    m = re.search(r"^uint32_t (\w+)\(Game &g", p, re.M)
    if m and m.group(1) in have:
        continue
    out.append(p)
text = "".join(out)
if "update_room_light_(g" in text and "uint32_t update_room_light_(Game &g" not in text:
    text = text.replace("namespace Shannara {\n", "namespace Shannara {\n\nuint32_t update_room_light_(Game &g, uint32_t eax, uint32_t argp = 0);\n", 1)
open(sys.argv[3], "w", newline="\n").write(text)
print("written", sys.argv[3], len(text), "bytes; left out (already in gen_objh):", len(parts) - len(out))
