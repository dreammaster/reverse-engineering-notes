"""Translates the combat (twelve scenes: the opening, the party's deaths, the endings; a jump table over play_video_wait? / play_video_voiced? /
show_dialog? calls) and the game-layer routines it needs with tools/handlers_gen.py into a file of its own, game_out/gen_combat.cpp (game text: not committed). What gen_objh.cpp
defines already is left out; the video routines (video_open? video_play? video_close?) are Game members that record what plays (shannara/cutscene.cpp).

    python tools/gen_cutscenes.py ../game_out/insns_full.json ../game_out/params.json ../game_out/gen_combat.cpp ../game_out/retn_map.txt ../game_out/gen_objh.cpp
"""
import os
import re
import subprocess
import sys
import tempfile

here = os.path.dirname(os.path.abspath(__file__))
tmp = tempfile.mktemp(suffix=".cpp")
env = dict(os.environ, GEN_NO_ROOTS="1", GEN_ALLOW="start_encounter? combat_loop? combat_hook_notify?")
subprocess.check_call([sys.executable, os.path.join(here, "handlers_gen.py"), sys.argv[1], sys.argv[2], tmp, r"^(start_encounter\?|enc_hook_\d+\?)$", sys.argv[4], "closure"], env=env)
text = open(tmp).read()
os.remove(tmp)
text = re.sub(r"eax = clear_keys_\(g, [^;]*\);", "eax = 0;        // clear_keys? only keeps the music going here, which the front end does", text)
text = re.sub(r"eax = sub_20050\(g, [^;]*\);", "// sub_20050 would turn the video file name in eax into a path: q_open takes the name", text)
text = re.sub(r"eax = sub_412D0\(g, [^;]*\);", "// sub_412D0 fades the screen to black, waiting on the clock: the front end fades", text)
# the defeat question of start_encounter? ("try again / restore") is the front end's to ask
si = text.index("uint32_t start_encounter_(Game &g, uint32_t eax, uint32_t argp) {")
se = text.index("\n}\n", si)
body = text[si:se]
body = re.sub(r"eax = sub_2A1F0\(g, [^;]*\);", "g.hostRequest = Game::kQuit;\n  goto L_17C76;        // giving up: the lost result goes back to the caller (the front end shows the menu)", body)
body = re.sub(r"eax = g\.load_game_\(eax, \(sp - \d+\)\);", "g.restoreWanted = true;\n  g.hostRequest = Game::kRestore;\n  goto L_17C76;        // restoring ends the fight: the front end loads the saved game", body)
text = text[:si] + body + text[se:]
text = re.sub(r"eax = sub_23320\(g, eax, edx, (\(sp - \d+\))\);", "eax = g.drawFlic(eax, edx);", text)        # the FLC frame on the screen
text = text.replace("dispatch_by_address", "dispatch_combat_by_address")        # the hooks reached by address: a dispatcher of its own
text = re.sub(r"^void registerObjectHandlers\(Game &g\);\n", "", text, flags=re.M)
text = re.sub(r"(?ms)^void registerObjectHandlers\(Game &g\) \{.*?^\}\n", "", text)
text = re.sub(r"(?m)^static (int|void) (hook_\w+|adapt\w*)\(.*\n", "", text)
di = text.index("uint32_t dispatch_combat_by_address(Game &g, uint32_t addr, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t argp) {")
dispatcher = text[di:]
text = text[:di]
# drop what gen_objh.cpp defines
have = set()
for other in sys.argv[5:]:
    have |= set(re.findall(r"^uint32_t (\w+)\(Game &g[^;{]*\) \{", open(other).read(), re.M))
parts = re.split(r"(?m)^(?=// [^\n]* @ 0x[0-9A-F]+\n)", text)
out = [parts[0]]
for p in parts[1:]:
    m = re.search(r"^uint32_t (\w+)\(Game &g", p, re.M)
    if m and m.group(1) in have:
        continue
    out.append(p)
text = "".join(out) + dispatcher
if "update_room_light_(g" in text and "uint32_t update_room_light_(Game &g" not in text:
    text = text.replace("namespace Shannara {\n", "namespace Shannara {\n\nuint32_t update_room_light_(Game &g, uint32_t eax, uint32_t argp = 0);\n", 1)
open(sys.argv[3], "w", newline="\n").write(text)
print("written", sys.argv[3], len(text), "bytes; left out (already in gen_objh):", len(parts) - len(out))
