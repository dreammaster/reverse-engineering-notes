# yemu scripts behind the reference runs

Each script is run on the original game with, for example (PowerShell, from the repository root; `game_state2` is a copy of
`yendor1/game` whose `CURRGAME/PARTY.DAT` has byte 25h set to 2):

    src1/build/tools/yemu.exe <gameDir> SW.EXE --fonts src1/fonts --script <script> --out <dir> --dump <dir> --log62 <dir>/trace.txt

and the test named below is pointed at `<dir>` through its environment variable.

| script | game dir | test (variable) |
|---|---|---|
| `prog3_menu.txt` | party state 2 | `test_prog3` (`YENDOR1_REFP3_DIR`) |
| `new_game_to_menu_about.txt` | unmodified (new game) | `test_prog1`/`test_prog2`/`test_sw` (`YENDOR1_REF2_DIR`) |
| `prog6_bookmarker.txt` | party state 2 | `test_prog6` (`YENDOR1_REFP6_DIR`) |
| `prog0_save.txt`, `prog0_restore.txt` (game dir with differing current/saved game) | party state 2, `SAVEGAME.A\PARTY.DAT` original | `test_prog0` (`YENDOR1_REFP0_DIR`: before/after file copies, see the test) |
| `prog0_new_game.txt` | party state 1, saved game original | `test_prog0` |
| `prog5_create.txt` | party state 2 | `test_prog5` `create` (`YENDOR1_REFP5_DIR/create`: trace, snapshots, `in/` and `out/CURRGAME` party files) |
| `prog5_three_characters.txt` | party state 2 | makes the game used by the next ones (three characters AAA, BBB, CCC; "game_chars") |
| `prog5_assemble.txt` | game_chars | `test_prog5` `assemble`; its output is the "assembled" game (game_asm) |
| `prog5_view.txt`, `prog5_remove_assigned.txt` | game_asm | `test_prog5` `view`, `remove_assigned` |
| `prog5_remove.txt` | game_chars | `test_prog5` `remove` |

For the PROG5 runs add `--work <dir>` (its CURRGAME holds the files after the run) as well as `--dump`/`--log62`.

## PROG4 and the programs it starts (`test_prog4`, `YENDOR1_REFP4_DIR`)

`test_prog4` takes one directory per scenario under `$YENDOR1_REFP4_DIR`: `<name>/trace.txt`, `trace.txt.events`, `06_PROG4_start.ydmp` and
the party files before the run in `<name>/in/CURRGAME` (copy them from the game directory the run starts with). Make one with

    src1/build/tools/yemu.exe <game_asm> SW.EXE --fonts src1/fonts --script <script> --out <dir> --dump <dir> --log62 <dir>/trace.txt --work <workdir> --clock 4660

(`--clock 4660` makes INT 21h/2Ch return DX = 1234h so the random generator's seeds are the same in the port). `trace.txt.events` is written
by yemu next to the trace: every key it delivered with the number of driver calls made so far (pointer refreshes excluded); the test
delivers each key when the port has made as many calls. The comparison runs through the children PROG4 starts (their calls are in the trace
after PROG4's start marker). Scenarios: `idle` (script `wait 4, key 0D, wait 8, key 0D, wait 8, quit`), `walk` (`prog4_walk.txt`), `keys`
(`prog4_keys.txt`: every command letter once: look, spells, talk... reaches PROG11, PROG5 (in-game), PROG6, PROG8, PROG7). The game directory is
the "assembled" party of three characters (`game_asm`, see prog5_assemble above). `YENDOR1_ONLY=<name>` runs one scenario,
`YENDOR1_DUMP=<file>` writes the compared call lines of both sides, `CALL_LOG=1` prints every call to stderr.

Keys in the reference runs: yemu writes `K <program> <driver calls so far> <polls of the program since its last driver call> <byte>` to
`trace.txt.events` whenever a program reads a key with INT 21h/06h. A translated program (`Machine16`) is given each key at exactly that
poll (`System::pollKeyFor`), which matters because such programs count their waiting in loop iterations (PROG4's NPC sweeps); a hand-ported
program gets its next key once the port has made as many driver calls. `Shared::DefaultLauncher` tells the System which kind of program runs
(`programStarted/Ended`). `tests/test_game.cpp` replays a whole run from the start of SW.EXE this way (`YENDOR1_REFG_DIR`: `trace.txt`,
`trace.txt.events`, `in/CURRGAME`, `in/SAVEGAME.A`).

Mouse: `trace.txt.events` also holds `M <program> <driver calls so far> <polls since the last call> <P|D|U> <button> <x> <y>` lines for every mouse step of the
script (`moveto`/`move` = P, `click` = D then U). The replay applies them at the same poll; `prog4_mouse.txt` is a run with clicks
(`make_game_ref.ps1 -Name mouse -Script src1	ests
efs\prog4_mouse.txt -GameDir <game_asm>`, then `YENDOR1_REFG_DIR` for `test_game`).

Start places: `make_start_state.ps1 -From <game_asm> -To <dir> -Area <0|1|2> -X <x> -Y <y>` makes a game directory whose party starts somewhere else
than in the tavern. `prog4_mine.txt` runs in the mine at (32, 30) (`-Area 2 -X 32 -Y 30`); `prog15_chest.txt` starts in the world at (26, 14) facing up:
M finds the buried chest at (26, 13), U (use item) with the lock pick set and a click on the chest start PROG15, whose chest screen the script then
takes gold and iron ore from (`-Name chest`; `YENDOR1_REFG_DIR` for `test_game`, with `YENDOR1_GAME_DIR` the untouched game).

`prog10_win.txt` (name `win`): the ant fight of `prog10_ants.txt`, but won: the game directory is `game_asm` with `CURRGAME\NPC.DAT` record 351 (the ants' template, 32 bytes at offset 351 * 32) bytes 22-31 set to 1 (some of 22-26 makes an ant die after the first hits; see docs1/overview.md), so three attacks clear the field. The script then walks to the loot chest the fight leaves on the world map, uses the lock pick set (U) and clicks the chest (PROG11, PROG15 mode 1). Make it with `-GameDir <that directory>` and `-Max 100000000000`; it matches 6,304 of 6,304 driver calls (an earlier note said 5,635: that was the run cut off by yemu's default time limit, before PROG11).

`prog10_chestspell.txt` (name `chestspell`): the same won fight, then the cleric's Open Chest spell on the loot chest (PROG8, PROG15 mode 2) and ALL; 6,135 of 6,135 calls. Both fight runs are longer than `yemu`'s default 130 virtual seconds, so make them with `make_game_ref.ps1 -Max 100000000000` (without it the trace ends inside PROG10 and the comparison passes without ever reaching PROG11 / PROG8 / PROG15; look for `# start PROG15.EXE` in `trace.txt`). `prog10_win.txt` then has 6,304 calls.

`prog10_chesshand.txt` (name `chesshand`): the same won fight, the loot mode's hand icon (flip to the icon bar's page 1 with the back arrow *before* ending the turn with Enter, select the second icon, Enter, click the chest next to the member): PROG15 mode 0; 5,975 of 5,975 calls. Make it with `-Max 100000000000`.

`prog9_shop.txt` (name `shop`): the town's weapon shop (the merchant at (9, 40), NPC.DAT record 9, flag 40h). Game dir: `make_start_state.ps1 -From <game_asm> -To <dir> -Area 1 -X 9 -Y 42 -Facing 0x17` (two cells south of the merchant, facing up). The script presses T (talk), moves the cross-hair two cells up (it is clamped to two cells from the member, so the merchant has to be that close) and Enter: PROG4 starts PROG9, the conversation prompt "BUY or SELL?" takes the typed word `buy`, the list shows Bolts, Staff, Dagger ...; two Daggers are bought (quantity prompt: Enter = 1, then right arrow = 2), ESC leaves the list, `sell` shows the three daggers the party now has and sells them (Enter), an empty answer ends the conversation ("Thanks, come back soon.") and two steps right prove PROG4 is running again. 5,915 of 5,915 calls. The same start two cells from the NPC at (36, 54) (the tavern keeper, `ROOM`, `BOOK`, `ALE`, `WINE` keywords) is PROG9 too.

**Beware of `--work` directories:** `yemu` keeps the party files of a run in `<work>`; a second run with the same `--work` directory continues from the first run's party (bought items, position), so probe scripts must delete it first (`make_game_ref.ps1` does).

`prog10_wasps.txt` (name `wasps`): a random animal encounter in the east of the world: game dir = `make_start_state.ps1 -From <game_asm> -To <dir> -Area 0 -X 190 -Y 60 -Facing 0x21` with `CURRGAME\NPC.DAT` record 384 (wasp, offset 384 * 32) bytes 12-21 set to 01 00 01 00 01 00 01 00 01 00 so that a hit kills. Eight right/left pairs and one more right key make the 10% roll succeed (needs `--clock 4660`); then PROG10's turns: sword on the adjacent wasp, bow shots (icon at x = 235, then a click on the target) at others. Make it with `-Max 100000000000`; 16,315 of 16,315 calls. This run found the replay timing bug of timer ticks with 0 polls (see docs1/overview.md, 2026-12-03).

More PROG9 conversations (all from `make_start_state.ps1 -From <game_asm> -To <dir> -Area 1 -X <x> -Y <y> -Facing <f>`, two cells from the NPC, the talk cross-hair moved two cells with the arrow keys; NPC.DAT places are the merchants' starting places, they wander a cell or two):

- `prog9_tavern.txt` (name `tavern`): the tavern keeper, NPC.DAT record 3 (35, 43), start (33, 43) facing left (0x21). More - prompt (Enter), then the keywords `ale`, `wine`, `room` and Enters through the replies; 7,668 of 7,668 calls. (The stand-in keeper at (36, 54), record 2, speaks of `book`, `room`.)
- `prog9_stable.txt` (name `stable`): the stable master, record 18 (56, 11), start (54, 11) facing left; `horse`, `shoes`, `special`, `yes`. With the party's poor 150 gold the answer is "You don't have enough gold." (6,649 of 6,649 calls); with PARTY.DAT bytes 200-201 (the party's gold, a little-endian word) set to 88 13 (5,000) the same script runs the "buy a horse / new shoes" dialogue (`stable_rich`, 6,162 of 6,162).
- `prog9_mineshop.txt` (name `mine_shop`): the mining supply store, record 17 (57, 5), start (57, 3) facing down (0x03), cross-hair down twice: `buy` lists Mine Cart 125 / Mining Tools / Torches (quantity prompt, "You don't have enough gold."), `sell`; 3,938 of 3,938 calls. Its start state is at the east edge of the town, where PROG4's map view reads cells beyond its window: words of PROG4's data that hold the video context's segment (the original's ES = 0D7Fh, which is why `Machine16::kSegCtx` has that value) ended up as tile numbers, and the picture differed until the port's segment was the same (see docs1/overview.md, 2026-12-03).
- `prog9_armor.txt` (name `armor`): the armor shop, record 8 (22, 31) (it steps to (22, 32) after a while; a run starts when the key presses are in the same seconds), start (20, 31) facing right (0x21), cross-hair right twice; `buy` lists Wooden Shield 30 ... Steel Shield +1 (the weapon shop's script otherwise: one item bought, `sell`, leave, two steps right); 5,710 of 5,710 calls.
- `prog9_stable2.txt` (names `stable2`, `stable2r`): the second stable master, record 19 (home (54, 16), standing at (56, 21) when the game starts), start (56, 23) facing up (0x17), cross-hair up twice; the same dialogue as the first stable (`horse`, `shoes`, `special`, `yes`); 2,870 of 2,870 calls with the poor 150 gold, 3,652 of 3,652 with PARTY.DAT bytes 200-201 = 88 13 (`stable2r`).

(NPC records' positions in NPC.DAT are home places: ask `peek n19 D60 <1985h + 32 * record> 3` (x, y, flag) a few seconds into a run for where a merchant really is. The world map's records with flag 40h (33.., 46.., 149..) did not start PROG9 from the cells tried (records 33, 46, 149, four directions each): not investigated further.)

`prog10_look.txt` (name `look`): the wasp encounter again (same game directory as `prog10_wasps.txt`), but the fight bar's eye icon (x = 113) is used: icon, then a click on a wasp ("You see a wasp."), the party member, empty ground, the tree, the rock ("You see a large rock."), another wasp; then a sword attack. 11,370 of 11,370 calls. Make it with `-Max 100000000000`.


`prog10_lose.txt` (name `lose`): the ant fight with a party that cannot win. The game directory is `game_asm` with the HP words at +36h of the three party members set to 1 (PARTY.DAT records 10-12, byte `record * 100 + 54` = 1), so "BBB DIES." comes in the first round; the script is `prog10_ants.txt`'s walk, `waitpc 2E7B 30`, then sword-icon attacks (icon x = 152, then a click on a target) until the fight is lost: PROG10 exits with code 1, SW.EXE runs PROG0 in mode 3 (restore the saved game), `sub_1082E` (`flushPartyAndRefresh`) redraws the party strip and PROG4 starts again in the tavern. Make it with `-Max 100000000000`. **Matches 10,734 of 10,734 calls** (it needed `Shell::flushPartyAndRefresh`'s party strip port -- `sub_1082E` reads each of the six party slots' records and redraws them with `drawPartyStrip`, portraits, keyed tile copies, BATPIC.DAT records, `tileOp` AL=5 -- and the replay harness delivering a program's mouse events that came after its last poll when the program ends; see docs1/overview.md, 2026-12-04). Before: 5,964 calls, the gap right after PROG0's restore.

**Strip variants of `lose`** (same script `prog10_lose.txt`, game directory = the `lose` one with bytes of `CURRGAME\PARTY.DAT` changed by `edit_party.ps1 -From <game_lose> -To <dir> -Edits "off=val,..."`; make each with `make_game_ref.ps1 ... -Max 100000000000` like `lose`). They make `flushPartyAndRefresh` draw the strip code's other branches; all match call for call:
- `lose_equip` (`1064=22,1066=76,1164=63,1166=0,1167=1,1264=227`: armours 16h / 3Fh / E3h, weapons 4Ch / 100h / 24h -- the armour table at DS:1D86h, the +0A0h tile shift of armours and weapons >= 3Eh): 10,734.
- `lose_stat3` (`1027=8,1127=6,1227=0,1164=63,1166=0,1167=1`: an ailment (status 8: the layer pictures `(status-7)*16+4FFh`), a dead member (status 6: the plain 4x4 picture)): 10,757. `lose_stat4` (`1027=13,1127=14,1227=0`: status 0Dh, the last ailment, and 0Eh = gone): 10,605. `lose_stat8` (`1027=11,1127=9,1227=0`): 10,664. Status 7 cannot be reached this way (the fight does not end with a status-7 member: 5,698 calls only, no PROG0), nor can two living members be given any status: the fight must still be lost, so one member keeps status 0.
- `lose_flag10` (`50=16,1064=22,1164=63`: header byte 32h = 10h, the bare armour picture: `sub_10D3B`'s first branch), `lose_flag20` (`50=32,1064=22,1066=76`), `lose_flag30` (`50=48,1164=63,1027=8`: both bits): 10,671 / 10,731 / 10,718 calls.

- `lose_odd` (`1066=63,1164=32,1264=255`: weapon 3Fh, which is not in the DS:1B14h table -- no weapon layer --, armours 20h and FFh, which fall between / past the six armour groups): 10,758.

Not covered: `flushPartyAndRefresh` at start-up with a chosen party (game state 2 skips it, and a new game starts with an empty party), more than three members.


`prog10_party.txt` (name `party`, game directory `game_asm` like `prog10_ants.txt`): the ants fight; the fight bar's first icon (x = 70, the back arrow) switches to the main icon page, and the first icon there opens PROG5 (the party member sheet, started from PROG10), which is shown for a while. 5,691 of 5,691 calls.

`prog10_spells.txt` (name `spells`, same game directory): the cast icon (x = 194) opens the spell list (Heal at y = 133, Sleep at y = 147); Sleep cast on an ant ("The ant is ASLEEP." -- PROG8 runs), then Heal on a party member. 5,761 of 5,761 calls. Both with `-Max 100000000000`.

Not reached: a *won* fight (loot chest, experience, level-up). With a party of 250 HP (`edit_party.ps1` on `game_asm`: `1054=250,1055=0,1056=250,1057=0` and the same for 1154.. / 1254..) five of the seven ants die to sword attacks (icon x = 152 then a click on the ant) and the first one leaves a chest, but the last two ants then stop taking damage while the active member (the third) cannot act on them -- the turn order is not visible to a script, and the fight did not end in 40 further attacks.

More PROG10 runs (all with `-Max 100000000000`; game directories from `make_start_state.ps1 -From <game_asm> -To <dir> -Area 0 -X <x> -Y <y> -Facing 0x21`; the random animal encounter fires at the 17th step of the right/left key pairs from every start in the east of the world, with `--clock 4660`, and *which* animals depends on the place):
- `prog10_flee.txt` (name `flee`, the ants of `prog10_ants.txt`, `game_asm`): the fight bar's last icon (the book, x = 277) is *run away*: the fight ends, PROG4 starts again on the world map (an Esc and a click afterwards). 5,658 of 5,658 calls.
- `prog10_bow.txt` (name `bow`, same): the bow icon (x = 235), a click on an ant (258, 158), and again on another (320, 190); the arrow flies. 5,479 of 5,479 calls.
- `prog10_dragons.txt` (name `dragons`, start (230, 20)): two dragons on the rocky battlefield; look (eye, click on a dragon), then the cast icon. 19,015 of 19,015 calls.
- `prog10_desert.txt` (name `desert`, start (240, 90)): seven ants on a desert battlefield with cacti; look at an ant, sword and bow clicks. 2,920 of 2,920 calls (the fight then idles: the later clicks do nothing in the original either). Start (185, 30) gives wasps again.

**A won fight** -- `prog10_won.txt` (name `won`), game directory = `make_ants_won_game.ps1 -From <game_asm> -To <dir>` (250-HP party, ants with 1 hit point and defence 1, and *PROG10.EXE's formation table cut to one ant*: `test_game` must run with `YENDOR1_GAME_DIR` = that directory, because the translated PROG10 reads its data from the game's PROG10.EXE). The script is the ants walk, then arrow keys move the active member (the fight is turn based: an attack needs the ant in reach, otherwise the click is ignored and the engine keeps waiting -- why the earlier blind scripts stalled), three rounds of `select member, sword icon, click the ant`; the ant dies, PROG4 returns to the world, the loot list comes up (PROG11: 150 Gold Coins, 1 Lock Pick Set), then Esc, the fight bar's first icon (PROG5, variant 1 mode 2) and a click on the third member opens the character sheet (experience 1). 7,745 of 7,745 calls; with `-Max 100000000000`. Experience does not turn into a level by itself (a level stayed 1 with 161 experience points). A `moveto` directly followed by `click` used to make the replay diverge in PROG5's list: the port dropped the "pointer moved" bit on the press (fixed in `Video::mouseEvent`, see docs1/overview.md, 2026-12-22).

**Every other PROG9 conversation** (2026-12-22). PROG9 picks the conversation by the NPC.DAT record number (table in docs1/overview.md), so an NPC of another region is brought to the mining store keeper's place: `make_npc_game.ps1 -From <game_asm> -To <dir> -Npc <record> [-Edits <edit_party list>] [-Flags <byte>]`. All match call for call; the first line of each script repeats its setup. "rich" below is `200=0x50,201=0xC3` (50,000 gold).

| script | names: `make_npc_game.ps1` arguments -> what happens (calls) |
|---|---|
| `prog9_train.txt` | `train1`: 36, no edits (2474). `trA`: 36 `1130=0x10` + rich (2685). `trB`: 74 `1030=0x10` (2646). `trC`: 111 `1230=0x10` (2633). `trD`: 109, no eligible class (2299). `trE`: 36 `1130=0x10` without gold (2475). `trF`: 36 `1130=0x10,1230=0x10,1226=1`, two eligible members (2950). `trG`: 36 `1130=0x10,1128=16`, level too high (2474). `trK`: 36 `1130=0x10,1127=6`, an unconscious member (2495). `trH`/`trI`/`trJ`: level 3 to 4 (`1128=3` / `1028=3` / `1228=3` with the experience byte), promotion, PROG16 (3853, 3814, 3801) |
| `prog9_train_promo.txt` | `trP`: 111 `1230=0x10,1228=3` + rich: bonus points and the whole cutscene (5659) |
| `prog9_inn.txt` | `inn`: 2 (2382); `inn2` (2421) |
| `prog9_dorm.txt` | `dorm`: 149 (2680); the keeper answers `buy` with a goodbye, in the original too |
| `prog9_temple.txt` | `temple`: 49 (2331); `temple2`: 49 `1054=5,1154=5,1254=5,1127=8,1227=6` + rich: cure and heal, PROG7 (3246) |
| `prog9_enhance.txt` | `enh`: 122 (2350); `enh2`: `270=3` + rich: Dagger to Dagger +1 (2732) |
| `prog9_table.txt` | `table`: 163, blackjack through PROG18 (3035) |
| `prog9_guard.txt` | `guard`: 220 (2436) |
| `prog9_bury.txt` | `bury`: 293 `-Flags 0x40` (2388); `bury2`: also `104=1,1127=14` + rich: the burial chooser (2476) |
| `prog9_repair.txt` | track repair reward: the mine_shop game directory with `edit_party.ps1 -Edits "164=0xD0,165=0x07"` (`repair1`, 2617) |