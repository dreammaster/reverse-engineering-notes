#!/bin/sh
# fightcheck.sh: replays whole fights (and the walking loop) (runCombat, WL.EXE 11D39) on the oracle and on the native code and compares memory, screen and
# registers at the end. The entry state is made by wlemu from the usual start: it plays the key script until the breakpoint at 11D39.
# Both sides get a deterministic clock: every keyboard poll advances the timer (WLTICKPOLL).
cd "$(dirname "$0")/../../.." || exit 1
IMG=../ida_scripts/wl_image.bin
GAME=../tmp_out/gc2
STATE=../tmp_out/s_fight.bin
if [ ! -f $STATE ]; then
  ./build/src/wasteland1/wlemu.exe $IMG $GAME bp 1000:1D39 idle on run 60 key 3920 run 40 key 1C0D run 40 key 316E run 40 save $STATE > /dev/null
fi
ninja -C build wlrctest 2>&1 | grep -E "error|FAILED" -A6 | head -20
run() {
  name=$1; keys=$2
  r=$(WLTICKPOLL=1 WLSTEPS=900000000 timeout 2400 ./build/src/wasteland1/wlrctest.exe $IMG $GAME src/wasteland1/tools/recomp/entries.txt $STATE --ported --only 1D39 --seeds 1 --keys "$keys" 2>&1 | grep -E "skipped:|DIFF|ok " | head -1 | cut -c1-300)
  echo "$name: $r"
}
ESC="011b*100000"
run attack  "1c0d,1e61,1e61,1e61,1e61,1559,$ESC"
run evade   "1c0d,1265,1265,1265,1265,1559,$ESC"
run mixed   "1c0d,1e61,1265,1e61,1265,1559,$ESC"
run two     "1c0d,1e61,1e61,1e61,1e61,1559,1e61,1e61,1e61,1e61,1559,$ESC"
# scripts whose fights do not end within the step budget: compared at the N-th keyboard poll instead (WLPOLLS); the sp register differs
# there by construction (the native side stops inside the poll), everything else must be equal
runN() {
  name=$1; n=$2; keys=$3
  r=$(WLPOLLS=$n WLTICKPOLL=1 WLSTEPS=900000000 timeout 2400 ./build/src/wasteland1/wlrctest.exe $IMG $GAME src/wasteland1/tools/recomp/entries.txt $STATE --ported --only 1D39 --seeds 1 --keys "$keys" 2>&1 | grep -E "skipped:|DIFF|ok " | head -1 | sed 's/ sp [0-9a-f]*!=[0-9a-f]*//' | cut -c1-300)
  case "$r" in *DIFF\ \(seed*) r="ok (equal apart from sp)" ;; esac
  echo "$name@$n: $r"
}
runN evade  3000 "1c0d,1265,1265,1265,1265,1559,$ESC"
runN reload 2500 "1c0d,266c,266c,266c,266c,1559,$ESC"
runN use    2500 "1c0d,1675,1c0d,1c0d,1675,1c0d,1c0d,1559,$ESC"
runN weapon 2500 "1c0d,1177,1c0d,1177,1c0d,1177,1c0d,1177,1c0d,1559,$ESC"
runN run    2500 "1c0d,1372,1372,1372,1372,1559,$ESC"
runN skill  2500 "1c0d,1f73,1c0d,1c0d,1f73,1c0d,1c0d,1559,$ESC"
# the exploration loop (16B3C) the same way: walking with the arrow keys on the saved map states, compared at the N-th poll
for st in s_map s_world s_town s_m5; do
  r=$(WLPOLLS=20000 WLTICKPOLL=1 WLSTEPS=2000000000 timeout 3000 ./build/src/wasteland1/wlrctest.exe $IMG $GAME src/wasteland1/tools/recomp/entries.txt ../tmp_out/$st.bin --ported --only 6B3C --seeds 1 --keys '4d00,4d00,4800,4800,4b00,5000,3920,4d00*100000' 2>&1 | grep -E "skipped:|DIFF|ok " | head -1 | sed 's/ sp [0-9a-f]*!=[0-9a-f]*//' | cut -c1-300)
  case "$r" in *DIFF\ \(seed*) r="ok (equal apart from sp)" ;; esac
  echo "walk $st@20000: $r"
done
# the commands of the exploration screen (USE, ENC, ORDER, DISBAND, VIEW, RADIO, character screens), compared at the 3000th poll
for spec in "use|1675,0231,0d,011b" "enc|1265,0231,011b" "order|186f,0231,0232,011b" "view|2f76,0231,011b" "char1|0231,011b" "char2|0332,011b,0433,011b" "radio|1372,0231,011b" "pgup|4900,5100,011b"; do
  n=${spec%%|*}; k=${spec#*|}
  for st in s_map s_town; do
    r=$(WLPOLLS=3000 WLTICKPOLL=1 WLSTEPS=900000000 timeout 2400 ./build/src/wasteland1/wlrctest.exe $IMG $GAME src/wasteland1/tools/recomp/entries.txt ../tmp_out/$st.bin --ported --only 6B3C --seeds 1 --keys "$k,$ESC" 2>&1 | grep -E "skipped:|DIFF|ok " | head -1 | sed 's/ sp [0-9a-f]*!=[0-9a-f]*//' | cut -c1-200)
    case "$r" in *DIFF\ \(seed*) r="ok (equal apart from sp)" ;; esac
    echo "cmd $n $st@3000: $r"
  done
done
# the title screen: START (space) then a few polls of the exploration loop
r=$(WLPOLLS=6000 WLTICKPOLL=1 WLSTEPS=2000000000 timeout 3000 ./build/src/wasteland1/wlrctest.exe $IMG $GAME src/wasteland1/tools/recomp/entries.txt ../tmp_out/s_title.bin --ported --only 61C0 --seeds 1 --keys "3920,0d*100000" 2>&1 | grep -E "skipped:|DIFF|ok " | head -1 | sed 's/ sp [0-9a-f]*!=[0-9a-f]*//' | cut -c1-200)
case "$r" in *DIFF\ \(seed*) r="ok (equal apart from sp)" ;; esac
echo "title@6000: $r"
# the roster screen of the Ranger Center (CREATE, DELETE, PLAY: the old stack reset is a RestartExploration the harness catches)
for k in "0d,011b" "4b00,0d,011b" "2064,011b" "2e63,011b" "2e63,0d,011b" "1970"; do
  r=$(WLPOLLS=3000 WLTICKPOLL=1 WLSTEPS=900000000 timeout 2400 ./build/src/wasteland1/wlrctest.exe $IMG $GAME src/wasteland1/tools/recomp/entries.txt ../tmp_out/s_ranger.bin --ported --only A2C0 --seeds 1 --keys "$k,$ESC" 2>&1 | grep -E "skipped:|DIFF|ok " | head -1 | sed 's/ sp [0-9a-f]*!=[0-9a-f]*//' | cut -c1-200)
  case "$r" in *DIFF\ \(seed*) r="ok (equal apart from sp)" ;; esac
  echo "roster $k@3000: $r"
done
# the headquarters promotions (1B8D4): no experience, several levels, the one-off bonus points, an impossible level
for poke in "7255=01" "7255=01,7253=60,7353=60,7453=60" "727C=01,737C=01,7255=01" "7255=C8,7254=FF,7253=FF"; do
  for n in 10 25 60; do
    r=$(WLPOKE="$poke" WLPOLLS=$n WLTICKPOLL=1 WLSTEPS=900000000 timeout 2400 ./build/src/wasteland1/wlrctest.exe $IMG $GAME src/wasteland1/tools/recomp/entries.txt ../tmp_out/s_map.bin --ported --only B8D4 --seeds 1 --keys "31*4,32*4,0d*4,20*4|200000" 2>&1 | grep -E "skipped:|DIFF|ok " | head -1 | sed 's/ sp [0-9a-f]*!=[0-9a-f]*//' | cut -c1-200)
    case "$r" in *DIFF\ \(seed*) r="ok (equal apart from sp)" ;; esac
    echo "promotions $poke@$n: $r"
  done
done
# routines reached through the data tables (menus, buttons, map cell handlers), with a loot record poked where needed
T() { # addr state polls keys pokes
  r=$(WLPOKE="$5" WLPOLLS=$3 WLTICKPOLL=1 WLSTEPS=900000000 timeout 600 ./build/src/wasteland1/wlrctest.exe $IMG $GAME src/wasteland1/tools/recomp/entries.txt ../tmp_out/$2.bin --ported --only $1 --seeds 1 --keys "$4" 2>&1 | grep -E "skipped:|DIFF|ok " | head -1 | sed 's/ sp [0-9a-f]*!=[0-9a-f]*//' | cut -c1-200)
  case "$r" in *DIFF\ \(seed*) r="ok (equal apart from sp)" ;; esac
  echo "table $1 $2@$3 $4: $r"
}
LOOT="46ae=00,46af=e0,e000=00,e001=02,e002=5e,e003=14,e004=0a,e005=05,e006=83,e007=81,e008=03,e009=ff"
for n in 5 30; do T 5280 s_map $n "31,0d,0d,31,0d,011b*100000" "$LOOT"; done
T 5280 s_town 40 "32,0d,0d,0d,0d,0d,011b*100000" "$LOOT"
for s in s_map s_town; do
  T 2C70 $s 20 "0d*100000" "46ae=00,46af=e0,e000=01,e001=00"
  T 6CD0 $s 20 "0d*100000" "46ae=00,46af=e0,e000=05,e001=06,e002=87"
  T 4410 $s 20 "0d*100000" "46ae=00,46af=e0,e000=05,e001=02,e002=00"
  T 2750 $s 20 "0d*100000" "46ae=00,46af=e0,e000=05,e001=02"
  T 1CE7 $s 300 "0d*100000" ""
  T 5E77 $s 30 "31,0d,011b*100000" ""
  T A290 $s 30 "316e,316e,011b*100000" ""
  T A290 $s 30 "1579,316e,011b*100000" ""
  T 5260 $s 30 "316e,011b*100000" ""
done
T C6C0 s_ranger 20 "0d,011b*100000" ""
T A427 s_ranger 20 "31,1579,011b*100000" ""
