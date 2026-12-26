# Stand-alone C++ engine — status

Directory `engine/` (CMake, C++20, no external dependencies; Windows front-end uses plain Win32/GDI + winmm).

| Piece | Files | State |
|---|---|---|
| LZSS, archive TOC, map, script bank, tiles, font, GLOBALS/WEAPONS/ARCHTYPE/PACKETS/SERVICES/HDSPCT | `lzss`, `archive`, `map`, `script`, `gfx`, `data` | done, verified against the real data |
| Save state (`Disk1`, party `Member`), save/load files | `state`, `savegame` | done (`DISK<n>` as the original; `MAPS<n>` is our container for changed maps) |
| World (stats, items, map load + live map cache, persistent map changes, RNG, time/upkeep, encounters, monster movement, loot) | `world` | done; RNG is a port of KEH `rngByte` |
| Script VM (`doScript`, 76 opcodes) | `vm` | all opcodes implemented; second pass verified against the disassembly for stats/compare/IF/skill checks/damage/hazards/monster ops |
| Combat (`runCombat`, rollAttack/resolveAttack, enemy AI, flee/stun/shriek/reload/unjam/doctor/trade, XP, level-ups) | `combat`, `combat_fight`, `progress` | ported, with KEH's combat screen and command menu (`combat_ui`) |
| Party handling (item menu, ingest, trade, ammo, unjam, doctor) | `party` | ported |
| Shops and paid services | `shop` | ported |
| Screens: main map view, dialog window, character sheet (3 pages), roster (reorder/banish) | `screen`, `charsheet`, `game` | done |
| Field commands (use item / skill / weapon on a cell), loot pickup, monster conversations (hire/attack/leave/use), scripted fights | `game`, `vm` | done |
| FOD.EXE: title picture, party creation (add/remove/edit/play) | `creator` | done, checked against FOD.EXE |
| PC-speaker sound effects | `sound`, `sounddata.h` | rendered to PCM, played by the Win32 front-end |
| Front-ends | `src/fod/platform/win32_main.cpp` (`fodplay`), `src/fod/tools/fodtool.cpp` (`fodrun`) | working |

Run: `cmake -G Ninja -S engine -B engine/build && ninja -C engine/build`, then
`engine/build/src/fod/fodplay.exe fod/game [savedir] [--new] [--default-party]`
(arrows move, ESC waits, E engage, A roster, F1-F5 character sheets, Q quit/save).
Without a save the FOD party creator runs first.

Test commands (`fodrun <gamedir> ...`): `maps`, `render`, `script`, `run`, `screen`, `sim <png> <keys>`
(U/D/L/R arrows, a-e = F1-F5, `_` space, `!` ESC), `creator <png> <keys>`, `duel`, `fight <map> [seed]`,
`shop <map> <idx> <keys>`, `scriptall` (runs every script of every map), `savetest`, `pict <file> <png>`,
`borders <n> <png>`, `items|weapons|professions|enemies`.

Also done: animated KANI/FANI/DANI portraits (shops, services, NPC talk, combat with up to three enemies), ending
screens (op 74), the GANI welcome portrait, hourly mutation events, combat-time skill/item use.

Blast weapons (grenade, plastic explosives, TNT, enemy equivalents) cannot miss, may halve their damage on a good
roll (as KEH does), then hit the rest of the target's group and every enemy within their radius. Plastic explosives thrown
at three clowns give the same messages and targets as the original; grenades, TNT, radii that leave someone out and
enemy blasts were not compared on screen.

### Combat rules in lockstep (`tools/lockstep.py`)

`python engine/src/fod/tools/lockstep.py fod/game <workdir> 1 1000` makes a random party per seed, starts a fight in
KEH, gives random orders for up to three rounds (`--rounds`), and lets the engine play each round from KEH's memory with
the same dice. It compares the party, enemies, map, save block and random number state at the end of each round and again
when the next round's table is built. `--monsters` puts single monsters (NPC records) next to the party and angers them.
`--levelup` starts the party near its next rank, runs away in the last round and also compares the experience awards,
level-ups and attribute points.

Last results: enemy groups 189 of 189 fights; single monsters 174 of 176; with `--levelup` 151 of 151 fights (129 of
them to the end of the level-ups), and 38 of 38 with monsters (32 to the end). The two monster misses are fights where
KEH reads an item number past the end of its item table.

Covered: attack (single, burst, full auto), evade, load, unjam, ready another weapon, get closer, flee, use / drop /
trade an item, field and active skills including heal and cure, one to four members, enemy groups at five places, single
monsters on three maps. Not covered: losing experience for attacking a peaceful monster, fights that end with every
enemy dead in a `--levelup` run that had rounds left, and more than three rounds.

KEH's own quirks are reproduced, because they change the outcome:

- Ties in turn order follow the Microsoft C `qsort` (`msqsort.h`).
- A member's burst usually stops at its first hit: the shot counter doubles as the loop variable for weapon skills. The
  rounds-left count can also wrap below zero.
- Armour and damage sums are unsigned, so a negative strength bonus can get through armour.
- A fallen member of an enemy group is marked "must reload" if the last attack was full auto.
- A monster's range comes from item [readied slot], but its AI is handed item [2 x readied slot].
- Using something redraws the map, which stamps monsters killed earlier in the round back onto it.
- Losing the even roll to run away still leaves the luck roll.

Not reproduced:

- After a bare-handed attack KEH decrements a byte far outside the member's record.
- Experience lost for killing a bystander is added to the next-rank figure of the last member who acted, not of the one
  who lost it.

## Comparing with the original (`fodemu`)

Party creation: the title picture, menu, both refusals, profession list, the creation screen (changing profession,
attributes, sex and name), switching member with F1-F2, editing again, removing and a full party match, apart from the
rolled hit points and the cursor's blink phase. The `DISK1` written on P)lay matches except for the hit points. The
creator shows the welcome picture without animating it, as FOD.EXE does. To capture it, use a game directory whose
`DISK1` is 0xEC0 zero bytes (save counter 0); ESC, not Enter, finishes a character. Not checked: typing in the window
front-end.

Combat: the command menu, both Run choices, the flee direction prompt, the target list, confirming and redoing
commands, the weapon list, equipping, reloading, "not reloadable" and the character sheet (all three pages) match, apart
from the timing of the picture animations (every picture window matches some frame of the original). To compare a fight,
`fodrun <gamedir> fightsim <png> <keys> <dump>` takes the enemies from a `fodemu` memory dump made at the command menu,
since the two programs roll different encounters (`^X` in the keys types the letter X). In the clown and viper fights
used, an encounter starts after waiting (ESC) on maps 16 and 1.

The firing-mode menu, the empty-weapon and no-ammunition notices, unjam, bare hands, the character sheet from Use and
single and burst targeting also match (VGA, three-member party).

The out-of-range notice, choosing Stun from the sheet, its target and the command summary, the "Heal whom?" window
over the sheet and the item menu during a fight match too (apart from the portrait's animation frame).

Shriek, an ordinary skill aimed at the map, two and three kinds of enemy at once and the two ending pictures the maps
use also match. The round messages were compared as text: `fodemu`'s `text <seg:off>` prints every string passed to
KEH's `writeStringAt` (1000:DE40), set against what `fodrun round` prints for the same lockstep fight. That found the
affliction's own name ("has become Envenomed!"), splash hits judging a kill by the first target's hit points, and the
farewell on a party wipe, all now as KEH.

Over 51 random fights and 26 with named monsters the text is identical, apart from a skill-gain line the port did not
show at all, since added: KEH puts "now has a ... level of N." in the combat log, in the message strip after a script's
skill check, and in place of the unjam message (doctoring gains are silent). Unjamming from the item menu matches on
screen.

The text after a fight (experience, level-up and attribute distribution) matches over 23 fights; the experience line
is dismissed by any key, the level-up line by Space. A skill raised by a script check, the stagger line and the long
service messages match on screen. The message scroll speed is an estimate (250 ms a line).

`fodplay` was played by hand: title picture, creating a member (typing a name), walking, character sheet, quit menu,
save and reload. Every new game starts in VGA; `--video` overrides it.

`fodemu` (`src/fod/tools/fodemu.cpp`) runs the original `FOD.EXE`, which starts `KEH.EXE`, in the 8086 interpreter and
writes screenshots. It never writes the game directory: saves go to a scratch directory. `gfx 0..3` selects CGA,
Tandy, EGA or VGA.

```
fodemu fod/game/FOD.EXE fod/game <scratch> gfx 3 run 60 key 4d00 run 15 shot original.png
fodrun fod/game savesim ours.png R        # our engine from the same save with the same keys
```

Keys are `scancode<<8 | ascii` in hex for `fodemu` (4800 up, 5000 down, 4b00 left, 4d00 right). In VGA, the start screen
and one step in each direction from the shipped save match pixel for pixel, as does the first conversation (Ignatz Krebs) and the screen after it; where
pages differ it is only the portrait's animation frame. Nothing else has been compared yet. Shop and service screens match
too: entering, the buy, sell and service lists, a purchase, a sale, both refusals tried and leaving. Lists of more
than eight items, switching member with F1-F5 and the equipped and jammed marks match too. Not compared: messages too long for one line
(ours wraps them by words; the wrap point is not checked against KEH). To start the original next to a shop, copy the game
directory and change the map position (DISK1-3 offsets 0x0A/0x0C, map number at 0x12 + the byte at 0x30).

Member menus and level-up (VGA): the item menu, trade, ingest, heal and cure member lists, the affliction list, the
healing message, returning to the item menu, the level-up message, the attribute list at each point and the closing
"Good work!" list all match pixel for pixel. The only difference in the level-up captures is the clock, which the
emulator's title-skipping keys advance.

Loot, ammo and roster lists (VGA) also match apart from the clock and, on the roster, one member's condition number
(again the extra time): the loot list with its two pages, F1-F5, taking items and closing; "Load Which Ammo?" from the
item menu; "Pick a Player:" and "Banish whom:" with "Really banish". The combat ammo list matches too.

The message window beside the clock (VGA): KEH keeps its text until the next step, "Which way?" prompt or full-screen
view. A script's plain text (opcode 23) goes to whichever window is current: this one after a step or a weapon aimed at
the map, the pop-up window once a menu, message or question has opened it (or in an NPC conversation). Text longer
than the three rows pauses for a key (not seen in the game's data, so not compared). The welcome message, "That has no
effect.", the map-edge messages, the quit menu over it, the "no ammo" / "empty weapon" notices, text from walking into
walls and shrubs and firing a weapon at a window match apart from the clock.

Conversations and mutation events (VGA): talking to Ignatz Krebs to the end and both answers to Junior match apart from
the portrait's animation frame.

NPC conversation menus (VGA, BL Astor and Enrique Ochoa placed next to the party): the menu with its
`H)ire A)ttack U)se  L)eave` line, both outcomes of hiring, "I am not interested...", attacking (up to the combat
screen), using an item on the NPC (the character sheet) and leaving match apart from the clock. Script menus without
an NPC carry `L)eave` on the same row.

The six mutation
messages, their pictures and "acting up again" match. One difference: the original leaves the top bar as it was, so a
member who has just mutated is not highlighted there until the screen is redrawn; ours highlights the name at once.

## Video modes

All the art is stored in 16 colours and every mode shows the same pixels, so a mode is only a colour mapping
(`videoColour` in `gfx.cpp`). The save's video mode byte selects it (0 CGA, 1 Tandy, 2 EGA, 3 VGA);
`fodplay --video cga|tandy|ega|vga` overrides it.

| Mode | Original | Ours |
|---|---|---|
| VGA | own 16-colour palette | same |
| Tandy | standard RGBI colours, 320x200 | same; matches |
| EGA | standard RGBI colours, 640x200 with pixels doubled | same, output at 320x200; matches |
| CGA | `FOD.EXE` only: each colour is a 2x2 dither of black/cyan/magenta/grey (palette 1) | that dither on every screen |

Compared in Tandy, EGA and VGA: the title, creator menu, profession list, creation screen, full party, map and character
sheet, and every list and level-up screen under "Member menus and level-up" and "Loot, ammo and roster lists" (same
results as VGA). Other screens go through the same mapping and were not captured in Tandy or EGA.

CGA differences from the original, both deliberate:

- `KEH.EXE` has no CGA drawing code (its table gives mode 0 the EGA routine, so nothing appears after the launch). Our
  CGA main game is `FOD.EXE`'s dither applied to KEH's screens; there is nothing to compare it with.
- `FOD.EXE`'s CGA screen copy places each window at half its horizontal position, which cuts the welcome picture in half.
  We draw it in the right place. The title and the windows at the left edge match.

Note: this machine's antivirus deletes freshly linked dynamically linked test
executables; the CMake files link statically and use neutral target names.

Layout: `engine/src/shared` (byte reader, file reading, RGB image + PNG writer: used by both games), `engine/src/fod`
(Fountain of Dreams: library, `tools/`, `platform/`), `engine/src/wasteland1` (Wasteland 1: library `wl`, tools incl. the
recompiler, front-end). The games depend on `shared` only. Binaries land in `engine/build/src/<game>/`.
