# Roadmap

Check items off and add notes as they are resolved. See [overview.md](overview.md) for the layout and tooling.

## 1. Disassembly infrastructure

- [x] Headless IDA pipeline (`ida_scripts/`), databases for all eight game executables, `.asm`/`.idc` exported.
- [x] Unpack Ultima VI's EXEPACKed `GAME.EXE` (`tools/unexepack.py`) so it can be analysed.
- [x] Martian Dreams `GAME.EXE` overlays: IDA's loader already loads all 17 (`stub079-095`, `ovr079-095`); verified 95-100%
      function coverage and correct relocation, format documented in overview.md. (The first version of this item wrongly
      claimed nothing was loaded.)
- [x] Databases for the ten `*.DRV` drivers (LZW-compressed raw code), entries named: `u6_drivers.md`
- [ ] Databases for `INSTALL.EXE`/`MAKEMODE.EXE` and the small `*.BIN` loaders (low priority).
- [ ] Per-database `apply_renames_*.py` / struct scripts as functions are identified.

## 2. Analysis of Ultima VI (using `nuvie/` as the reference)

Suggested order: file formats and loaders first (they can be verified against the data), then the game loop, then the scripted
parts that Nuvie moved into Lua/C++ (usecode, conversations, intro, character creation, ending).

- [x] Origin run-time layer (DOS file I/O, bump allocator, disk prompt) named in `GAME.EXE`, `U.EXE`, `END.EXE`
- [x] `GAME.EXE`: ANIMDATA, TILEFLAG, BASETILE, U6PAL, SCHEDULE and `objlist` layouts verified against the code (C++ readers in `src/files/`)
- [x] `GAME.EXE`: MAP/CHUNKS lookup and caching, `objblk*` loading and saving, object arrays, LZW (C++ in `src/files/`, checked against the shipped files)
- [ ] `GAME.EXE`: object list ordering (`sub_1BE84`), egg/NPC spawning, `objlist` globals block, new-game set-up (`U.EXE`)
- [x] `U.EXE`: menu flow, character creation (gypsy quiz, new-game objlist patch), see `u6_intro.md`; C++ in `src/ultima6/gypsy.*`
- [ ] `U.EXE`: drawing/animation of the title, introduction and gypsy scenes, story text pages, character transfer formats, music loading
- [x] Conversation script files and opcode table: `u6_conversation.md`, `src/files/converse.*` (evaluator and text codes still open)
- [ ] `GAME.EXE`: main loop, commands, combat, magic, usecode handlers, conversation evaluator
- [x] Graphics/text data formats (tiles, shapes, archives, fonts, palettes, descriptions): `u6_graphics.md`, `src/files/` (graphics drivers still to disassemble)
- [x] Music: `*.M` track format and the AdLib player: `u6_music.md`, `src/files/music.*`
- [x] `END.EXE`: how it is started (arguments, time played), structure; see `u6_ending.md` (scene scripting not analysed)

## 3. Stand-alone C++ implementation (`src/`)

- [x] Skeleton: engine namespace `Ultima6` with `Ultima6::Ultima6`, `Ultima6::MartianDreams` and `Ultima6::SavageEmpire`
      for game-specific code (main menu, intro, character creation, ending), game detection, tests, MinGW Makefile.
- [x] `src/files/`: readers for ANIMDATA, TILEFLAG, BASETILE, U6PAL, SCHEDULE and `objlist` with tests against the real data.
- [x] `src/files/`: `lzwDecompress`, `MapData` (MAP + CHUNKS), `ObjBlock`.
- [x] `src/files/`: `LibN`, `Shape`, `TileSet`, `LookData`, `Font`, `IntroPalettes`.
- [x] `src/ultima6/gypsy.*`, `src/engine/random.h`: the gypsy quiz, Borland generator and the new-game character patch.
- [x] `src/ultima6/`: `World` (all data, objects, inventories), `MapRenderer`, `Movement` (port of sub_25D7F), `TextWindow`, `stats_view` (party panel), `Conversation`
      (interpreter for the original scripts) and `Talk`, `ActorManager` (hourly schedules, walking), `Game` (key handler, clock, Talk/Look/Get/Rest, party follows);
      `src/engine/`: framebuffer, headless and Win32 backends. `build/u6.exe <gamedir>` plays the start of the shipped game. See `u6_screen.md`.
- [x] Also: `Combat`, `Creatures` (eggs, hunting), `Magic` (spell table, spellbook, reagents, first spells), inventory view, light and darkness, save/load, front end
      with character creation, containers, skiffs and rafts. See [u6_systems.md](u6_systems.md) for the state of each system.
- [x] Since then: the Use command (`use.cpp`), Move, moon gates and the Orb, books and signs, shrines, fountains, buckets, fishing, the ending, the introduction (slide show), more spells.
- [x] Also since: wind and rafts/balloons, combat mode (key B), retreat/guard/work/tangle worktypes, field/Peer/Tremor and other spells (about 85 % of the 64 listed), gems, telescope, crystal ball, silver horn, cannon, Drop.
- [ ] Not yet (U6): everything that was listed here earlier is ported since (the drawbridge, ships and cannons, the combat worktypes, the walking worktype, the spells, alcohol, the sound effects); what remains is
      the original's mouse interface (the party panel's buttons, clicking people to give things), the ship turning broadside, the scene songs, the animated introduction and title sequence, and replacing every
      entry of [approximations.md](approximations.md) (see its numbered list) and the items of section 8.

## 4. Martian Dreams and Savage Empire

- [x] First findings: `spinoffs.md` — world data formats are shared and verified on both games' files.
- [x] LZC archives decoded (`LibN::get`), tile sets, palettes, frames and WOU fonts load; the shared `World` / `Game` draw both games' maps with their message windows (`build/u6.exe md/game/MARTIAN`).
- [x] Martian Dreams' front end: menu, animated introduction, credits, ending (scripts of the original's routines replayed by `MdIntro`), the creation of a character (Freud's questions, `MdCreation`), the rotate-and-scale
      video driver run on an 8086 interpreter (`MdDriver`, approximations 89-93, `u6_drivers.md`).
- [x] Martian Dreams' music for the AdLib: the songs of `MDD_MUS.LZC` through the game's sequencer and the driver of `STRAX.DRV` (approximation 94). The game's own music (MUSIC.LZC, chosen by level, combat and hour as GAME.EXE's sub_2FD00 does) too. The sound effects (notes of the AdLib timbres on the music's voice 2) too. The music and sound keys (Ctrl-A, Ctrl-Z) and the morning song (`MdMusic::morning`, called after a dream) too. Still to do: the systems that make the remaining sounds, Roland.
- [x] Martian Dreams' dream machines: the machine's use, the Avatar's dream on level 2 / 3 with the portals and the waking, the sleep of a companion until dawn, the end of a scene and the wake of the call sites that end one (approximation 95). Done too: the scenes of the squares (4, 5, 0x20, 0x25, 0x40, 0x44, 0x60, 0x85, 0xA1). Still to do: the dream panels at the start and the transitions.
- [x] Martian Dreams' own mechanics in the engine (approximations 96-99): the story levers and scenes, the hazards of time (air, cold, lamps, radium, daylight), the ray guns, every worktype of `actor_worktype_act` (the vine, the sand and burrowing worms, the oxium thief, the cave worm, the stoker ...), the barges of the canals, the conveyor belt, the teleporting pads, the people the story keeps alive, the deaths that forbid saving, the awakening after the Avatar's death, the ammunition of the weapons and the saving of a dream. Still to do: the displays (dream panels, fades, steam jets, the barge lever list is done), the damage to objects (pods, ice) and the details named in the approximations.
- [x] Savage Empire's front end (`SeFrontEnd`, `tools/gen_se_front.py`, approximation 105): the menu of CREATE.LZC, the Introduction, the Acknowledgements, Intanya's questions (character creation), the opening (Lord British presents, the savannah and its scroll) and the ending (ENDGAME.LZC), read by hand from SAVAGE.EXE and checked pixel for pixel against the original run in DOSBox; `--ending [--elapsed d,b,y,A|T]` plays the ending alone and destroying the dark moonstone (0x93) ends the game with it. The title sequence (TITLE.LZC) is the original's own code run by `SeTitle` on `Cpu8086`. The control panel scene is done (#106) and the ending's Aiela / Tristia pages follow the talk flags of actors 2 and 0x33. Still to do: the scene songs of the game (approximation 107 plays the place's songs).
- [x] Savage Empire's own mechanics in the engine (approximations 80-85): the worktype dispatcher's table (`docs/se_worktypes.md`) with its idle worktypes, exit rule, target choice and the worktypes 7, 9, 10, 11, 14, 19, 154; the hazard squares (webs, fire, lava: `Game::seHazards`); the awakening in Intanya's hut; the weapons' own ammunition and the flintlock. The fighter and the berserk fighter (`sub_2C86D`, `sub_2CE85`, `sub_2CBA9`: approximation 100) and the ladders (#83) are done too. Worktype 4 (`sub_2CBA9`) too. Still to do: the vine (`sub_2D8F9`) with their grenade logic, the endings (the panel `sub_2DED4`, the dark moonstone `sub_2E34E`), the creature objects 0x124 / 0x11A (`sub_2A3F0`), fires (#84) and the totem displays (#85).
- [ ] Per-game tables from each executable (movement classes, creatures, usable objects, spells, texts), `TALK.LZC` scripts, portraits (`MDFACES.LZC`, `FACES.LZC`), party panel layout and graphics, menus, intros,
      character creation, endings, Martian Dreams' own mechanics (oxygen, flight) and Savage Empire's (tribal rules), the LZC items whose use is still unknown.

## 5. ScummVM integration, 6. Nuvie replacement

- [ ] Not started.

## 5. State after the fifth autonomous stretch (2026-11-05)

- [x] Ultima VI: combat start (B key only), Drop, Move, horses (dismount), Talk refusals and keyword matching, the inventory doll with Ready / Unready, Look at a person, music (AdLib driver
      and an OPL2 model through waveOut), PC-speaker effects (hits, glass, spells), three path searches a turn.
- [x] Martian Dreams / Savage Empire: the party panel as MD's `sub_30B61` lays it out.
- [ ] Open for Ultima VI: the animated title / BOOTUP sequence (U.EXE `title_sequence`), the other ~50 sound-effect call sites, the hand logic of the equipment slots (#72), the horse's second
      sprite part, solo mode, `cmd_look` darkness and the rest of the partial entries of [approximations.md](approximations.md).
- [x] Martian Dreams' command levers (MDSCREEN.LZC item 2, the lowered lever of the command in progress), the prompt that names the member in control, Look at a person (the portrait panel of sub_149EB with the name and "You see Spector", a key, then the prompt; the Avatar is "Yourself"), and the arrow keys of Get and Move that choose the next square at once (each compared frame by frame with the running original).
- [x] The inventory page of Martian Dreams and Savage Empire compared with the running originals by mouse clicks (the probe takes `@x,y` clicks): a click on a container of the pack (MD: the 15 types of ds:0D60, "Locked!" for a frame 2; SE: the 9 of ds:1122) opens it, Ready and Unready print the name without article or quantity ("Ready-arrow"; "Ready-" and the name are two strings, so the name wraps by itself), and Savage Empire's panel events end with the prompt "Tesla:" and '>' on the next line. Still open: the leader's walking frame in Savage Empire (it changes with time in the original, approximation 125).
- [x] Clicks on the map and the party list of the spin-offs (compared with the running originals): Savage Empire's party rows end at y 27, 43, 59 ... and its inventory icon is x 185-200 (stats from 201); a click is read in pixels from the middle of the map window (sub_323E2: within 24 pixels the 3 x 3 squares, farther a diagonal unless one distance is twice the other), and a diagonal step made by a click that is blocked slides along the wall towards the clicked square (party_move 255B3-2570A). Open: the original goes on stepping while the button is held (the port steps once per click); the same slide in Martian Dreams (`sub_28167`) was not checked.
- [x] Look of both spin-offs on a grid of squares around the party (`build/lookgrid.sh`): the cursor's target is what `target_at_square` finds (spill of wide and tall tiles included, things whose tile has bit 0x10 of flags3 passed over), a bare square is named and not searched (that is Ultima VI's), and Savage Empire's Look at a party member names him and shows his portrait. This settles the open spill rule for Look and Martian Dreams' Look; Martian Dreams' Get (`mdThingAt`) still takes only the things standing on the square.
- [x] Get, Use, Move and Talk of both spin-offs by a click on a square (`build/clickgrid.sh md|se key`, grids of 3x3 and 5x5 squares compared with the running originals): the click chooses the square at once; Martian Dreams' Get, Use and Move take the cursor's target with spill (`seTargetAt`), the reach of its Use is measured to the clicked square, a thing that is not usable is named without article twice ("porthole / porthole can't be used."), an empty square is "nothing!"; Savage Empire's Use of a thing that is not usable is "Not possible." wherever it stands, other terrain "nothing!", Talk to oneself comes before every refusal. Open: the hatch/doorway frame phase of Martian Dreams. (Compare with `PRESAVE=1`: without it the original has already done the command when the port loads its save.)
- [x] Attack of both spin-offs by a click on a square (grid compared with the running originals): the square is named as the cursor's target (target_at_square with spill) by object_name alone, so no article ("couch.", "shaman.", "bamboo wall."), the ground too. Open: whether a bare-handed blow on a member of the party (Martian Dreams, Spector) prints a hit line (the original printed none in one run).
- [x] The direction asked by the second half of Move ("Where?" / "To"), the wish of the Wind and digging in the spin-offs takes a click: it is measured as walking is (`sub_323E2`), but for Move from the pixel of the thing being moved (`cmd_move` sets byte_41666/41667 there), and the diagonal keys of the click (Page Up, Page Down, End, Home) are directions too (compared with the running original of Martian Dreams, Savage Empire).
- [x] What a member of Martian Dreams or Savage Empire picks up goes to the head of his pack (the running original of Savage Empire after Get: the skin before the knife): `World::inventory` lists the objects that came into hands after the first look newest first (`noteLocations`, a stamp per object). Open: the same for the contents of containers, and for Ultima VI (unchecked; Nuvie adds at the head too).
- [x] The inventory page that Drop opens stays on the panel of the spin-offs after the object is chosen (`_invShown`: Savage Empire's original keeps it through the location click, Look, a step and Escape; a click on it takes it over). Open: the page's weight line is already updated at the "Location:" prompt in the original; the dropped knife is drawn above the skin it lands on in both (checked square by square: the chain of the square is [skin part, knife] and the port draws the knife last; the original frame differs only by the glint of the knife's animation, so this is not a draw order difference).
- [ ] Open for Martian Dreams / Savage Empire: their own mechanics (barges, heat and cold, oxium and fuel lamps, dreams, the drawbridge text, powered levers: the strings of MD's `GAME.EXE`
      from file offset 0x33000 list them), usable-object lists, panel colours, music (MD.TIM / MUSIC.LZC, Roland and AdLib), intros and endings.
- [x] Goal 5 is started: the engine runs inside ScummVM as the sub-engine `ultima6new` (see `docs/scummvm.md`); goal 6 (removing `nuvie/`, replacing every approximation) is not.

## 6. State after the sixth autonomous stretch (2026-11-05)

- [x] Ultima VI: PC-speaker effects at the call sites of the original (the blow noise, the refused step, spells, glass, locks, instruments, the rubber ducky ...), those held (dragged under) struggle
      (`sub_26D19`), `perform_attack` with `sub_2BB89`'s missiles (arrows, bolts, flasks of oil, thrown weapons, wands, shots that miss or are stopped), "interferes!", the glass sword,
      animated tiles (ANIMDATA) and the cycling palette, line of sight and light exactly as `sub_18F86` / `sub_18DB1` / `sub_1CB82` compute them (`view.cpp`), outlines for invisible, protected and
      cursed people, solo mode (digits 1-8, '0' for party mode), a fuzz test over all three games.
- [ ] Open for Ultima VI: the animated title / introduction (`title_sequence`, 3700 lines in U.EXE), the object draw order of `sub_1BE84` and the window frames of `sub_1CB82`, the equipment hand logic (#72), the triple crossbow, spell charges in `perform_attack`, the boomerang, the gem view, the rest of the
      partial entries of [approximations.md](approximations.md).
- [ ] Open for Martian Dreams / Savage Empire: everything of section 5, plus their own command functions (`sub_23C1A` is MD's command loop: look is `sub_14ED4`, with the clock, the ore
      and the machines' states; get `sub_15BFE`; the use command has not been located; they all still run on Ultima VI's rules).
- [x] Goal 5 is started: the engine runs inside ScummVM as the sub-engine `ultima6new` (see `docs/scummvm.md`); goal 6 (removing `nuvie/`, replacing every approximation) is not.

## 7. Blockers and next steps (2026-11-06)

- Martian Dreams Use: the dispatch and 9 of 75 actions are ported (#76); the rest need the plot-flag globals (`byte_469xx`), the cutscene calls (`sub_3F864`) and the digging helpers.
- Savage Empire Use: the table of 80 types and the handler list are extracted ([spinoffs.md](spinoffs.md)); the handlers are inline blocks whose pairing with the types needs checking before porting.
- Goal 5: done for a first version, see `docs/scummvm.md` for what is checked and what is open.
- Goal 6 (replace every approximation) is tracked entry by entry in [approximations.md](approximations.md).

## 8. To revisit at the end (kept up to date as items are found)

- ~~Ship turning broadside when it fires its cannons.~~ **Settled from the disassembly (no change needed):** `actor_frame_for_direction` (263D4) turns a ship (type 0x19C) only when `word_3EFF3` is not 0 (268A3: otherwise it jumps to the
  generic tail that leaves a ship alone and resets the flag at 26CB6). The flag is set to 1 only in `party_move` (twice), `followers_take_places`, `actor_step` and `diagonal_step`, directly before the
  call, and every exit clears it, so `perform_attack`'s call (2D24F-2D293) leaves the ship as it is. `Game::attackAt`, which skips the turn for weapon 0x19C, is therefore exact.
- ~~Skiffs and rafts stowed in the party's ship are not saved.~~ Done: `World::stowed` is saved as things carried by actor 0 and found again by `load` (`tests/test_save.cpp`).
- ~~Blows at the party's ship: the original passes some on to other party members.~~ Settled: `actor_dies` (2C2E5) does that for the types 0x19E / 0x19F (a raft or skiff the party is aboard), a ship (0x19C) takes the hit points itself and sinks into a raft with 10; the port does both.
- The boomerang's return flight and the missiles' animations (`fly_missile`) are not drawn (#18).
- The remaining unnamed `sub_` routines of GAME.EXE (about 190) are to be named in the IDB as they are identified.
- ~~Get towards the sleeping Triolo in Savage Empire says "a skin" in the original.~~ Settled from the disassembly and the running original: `object_next_at` (SE 1AA18) counts a thing whose wide (flags2 0x80) or tall (0x40) tile spills over a square as being on it (east, south, south-east neighbours, after the things standing on it); `target_at_square` takes the first seen thing, an awake person before it, and `cmd_get` replaces a person by `main_part_of_object` (the first other thing on his square, spill included: the skin the sleeper lies on), a person alone is "nothing!". `Game::seGetAt` does this; Use, Move and Talk of Savage Empire now take the same lookup (`seTargetAt`, `seMainPart`: a non-party person is named by his type, "shaman"); still open: the same spill rule for Look and Martian Dreams' Get.
- Open, found comparing the commands (Martian Dreams, after loading the first save): the port's `Game` constructor hatches the eggs near the party (two "You hear something to the East / Southeast!" lines and five new things) when it loads the save that the original wrote at the start of the game; the three eggs near the party have status 0 in that save, so the original had not looked at them (`egg_near_party` only when the map cache is made again). Settled by loading the same save in the running original (`DosOriginalGame` through the front end's menu): its object table holds no hatched thing near the party and the message window is empty, so a loaded Martian Dreams game does not look at its eggs until the map cache is made again; the `Game` constructor no longer does (Savage Empire's hatched nothing at load). Settled from the running originals and ported: in Savage Empire Get, Use, Move and Talk take Enter as the leader's own square (Talk says the name and "Talking to yourself?"), Escape and the space bar do nothing at those prompts and at Attack's, Escape does nothing at the cursor of Look, Get and Talk in both games, Use and Move name a thing without an article (`object_name` alone). Settled: a fighter without a ranged weapon ("has no ranged weapons!", worktype 4 and the ranged fighter of both spin-offs) spends no moves itself, the dispatcher spends ten (the port spent five, so Triolo said it twice after Begin combat). Ported from the same comparison: Ctrl-V, Ctrl-E / Ctrl-Q, Ctrl-R, SE Ctrl-Z; the prompt comes after the turns' messages. Settled by the same comparison and ported: the eggs of Martian Dreams and Savage Empire are looked at only when the map cache is made again (check_eggs / sub_26CAE: the party leaves the 8 x 8 block `(x - 16) & 0x3F8`, `(y - 16) & 0x3F8`, or the level changes), not on every move; the unload (sub_1BCF7) clears the used-up bit of the eggs farther than twenty squares; a loaded game baselines the cache without looking (the first Pass in Martian Dreams no longer says "You hear something to the East").
- [ ] Compare the port with the original run (`--original`, [original_comparison.md](original_comparison.md)): found and fixed so far, the people of a loaded game hidden under the carpet, the frayed edge of the map window and the order of the tiles on a square (`drawU6View`); open: the idle frames of people (they change with time in the original), Martian Dreams and Savage Empire compared: the map window is now the original's 160 x 144 pixels; the sky strip across the top is drawn as the originals draw it (`Game::drawSky`) and so are their party lists (`drawPartyListView`).
- [x] The conversation screen of Savage Empire and Martian Dreams (`Game::drawConversationSE`): the map window is taken over (colour 0x48 / 0xDC) by the conversation's text window (column 2, row 3, 18 x 16 characters, "You say:" and the typed text in blue, "Press any key..." at the end), the right panel is the frame (BKGRND.LZC item 0 at (183, 6) / MDSCREEN.LZC item 1 at (184, 2)) with the portrait and the name centred on the plate; Savage Empire's Talk is a cursor command (`seTalk`, with the refusals of sub_21998 in order). Compared with the running originals frame by frame.
- [x] Martian Dreams followers walking behind the leader now match the running original step for step (random walks of 60 steps over twelve seeds, `build/framecmp.sh`: 0 differences in position and frame of the party): (1) the formation takes its heading from the movement flags of the leader, which every step sets to the direction stepped (`Game::stepParty`; sitting down on a chair changes the frame but not the flags), not from the leader's frame; (2) the followers may step onto each other's squares (word_40EE3 = 1, `sub_27A46` leaves it as it is); (3) a person sits when the square he steps onto holds a seat (0x196, 0x121, 0xD8, 0x197 with a frame) or the second half of a sofa (the seat lies on the square to the east), and a 0x197 chair with frame 1 or 2 is a seat (sitting frame dir * 4 + 3). Savage Empire's positions match too; its walking frames differ in phase only (approximation 125). Not ported: the mutual-reachability test of `sub_27968` (edge walls between an earlier member and the square) and the `word_40EDA` / `word_4094C/E` scores (none changed a result in the walks).
