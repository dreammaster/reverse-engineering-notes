# Engine classes behind the top QGGame slots

Second-level survey: for every object a room DLL obtains from a `QGGame` factory slot, which of *its* vtable slots and
fields the room uses (`tools/ida_obj_uses.py` per DLL, `tools/survey_rooms.py` runs all 65, aggregated into
[`room_object_usage.tsv`](room_object_usage.tsv) by `tools/aggregate_object_survey.py`). Names and vtables are applied
by `tools/gen_class_ann.py` (`annotations/23_classes.tsv`) and exported to [`src/qfg5_classes.h`](../src/qfg5_classes.h).
`(?)` marks unverified names.

| Game slot | Object | Class | Room uses of the object's slots |
|---|---|---|---|
| +0x2C `NewScript(n)` | 0x3C bytes, vtbl 0x50F0E0, 135 slots | **QGScript** | +0xD0 (182 uses), +0x28 (146), +0x3C (46), +0x08 (42), +0x54, +0x1F8, +0x118, +0x13C … |
| +0xB4 `NewSound(a,b)` | 0x28 bytes, vtbl 0x50F468, 23 slots | **QGSound** | +0x48 (66), +0x2C (60), +0x44 (45), +0x40 (31), +0x00 (14), +0x58 (14); also reads `impl+0x4A` directly (50×) |
| +0x11C `NewMessageTree(id)` | vtbl 0x510BE8, 3 slots | **QGMessageTree** | +0x04 (65), +0x00 (60) |
| +0x04 `FindObject(id)` | various | world objects | +0x3C (35), +0xE8, +0x38; fields +0xE0, +0x334, +0x33C, +0x50, +0x10 |
| +0xD4/+0xD8/+0xDC `NewCharacter` | 0x620 bytes, vtbl 0x508C58 | **QGCharacter** | +0x3C (19), +0xE8, +0x38; fields +0x2EC, +0x33C, +0x10 |

## G2Node – common base

`QGScript`, `QGSound` and `QGCharacter` start with the same header: `+0 vtbl`, `+4 prev`, `+8 next`, `+0xC owner`
(owner = list header with `+4 head`, `+8 tail`). Vtable slot 1 (`sub_45EC00`, `G2Node_Unlink`) removes the node from its
list. The list of *active scripts* is at `g_app+0x158` (QGScript_Start appends to it).

## QGScript / QGScriptAtom – the room script engine

A `QGScript` is a list of up to `n` **atoms** (0x78 bytes each, array at `+0x28`, capacity `+0x30`, count `+0x34`).
Atoms are timed commands; `QGScript_Update` (slot +0x24) fires every due atom and then calls the **callback** installed
with `SetCallback` (slot +0x28, the most used slot after +0xD0): a plain function pointer
`int (*)(QGScriptAtom *)` that lives in the room DLL, so room logic is a state machine driven by script callbacks.

* Slot +0x3C `AddAtom(time, delay, type, p48, p50, p58, p68, p70)` creates an atom; the other ~120 slots are thin
  typed helpers that call it with a constant `type` (0x00..0x62) – see [`script_step_types.tsv`](script_step_types.tsv),
  which also lists, per type, what `QGScriptAtom_Execute` (0x4B9910, a 99 case switch) touches.
* [`script_step_types.tsv`](script_step_types.tsv) names the types verified so far (helper names in the asm are
  `QGScript_<Name>`; source of truth `tools/script_types.py`). Execution model of `QGScriptAtom_Execute`: each case either
  acts directly or builds a *command* `{code, params}` and posts it to the target object (`target->vtbl[0x70](&cmd, 0)`,
  completion handler `sub_4BB630` stored in `target+0x318/+0x31C`) and returns status `0xB0000000` (pending) until that
  handler finishes the atom. Direct cases: `Say` (0x28, calls `QGGame_Say`), `CallFn1/CallFn2` (0x37/0x38: **call a function
  pointer in the room DLL**, 1 = done), `SetFlag/ClearFlag/ToggleFlag` (0x3D-0x3F), `SetVar` (0x40), `SetRegionState`
  (0x5E, navMgr), `GameLock` (0x33), `LockControls/UnlockControls` (0x31/0x32), `NewCharacter` (0x49/0x4A), `ShowDialogPage` (0x47).
  Only about 12 helper slots are used by rooms (see `room_object_usage.tsv`); the other helpers are used by the engine itself.
* **Story flags**: `SetFlag` etc. show that flag *n* is bit `n & 31` of the dword at `g_game + 0x90 + (n >> 5) * 4`.
* Verified: type 0x31 (slot +0xD0, `LockControls`) increments the input-lock counter at `*(g_app+0x144)+0x58C`
  and type 0x32 (+0xD4, `UnlockControls`) decrements it. Rooms bracket every cutscene with them.
* `QGScriptAtom_Cancel` (0x4BB8A0) undoes an atom that never ran (input locks, objects it created).
* Field `+0x08` of an atom is the remaining time; `0x80000000` means finished and `0x88/0x90/0x98/0xA0/0xA8/0xB0/0xC0/0xE0..`
  select special timing modes in `QGScript_Update`.

## QGMessageTree – dialog text index (.QGM)

A binary search tree. Node = 0x2E4 bytes, left child `+0x2DC`, right child `+0x2E0`, key = four shorts
`(noun, verb, cond, seq)` (compared by `sub_4D6460`), value at `+0x2D8`. `+0xC` is the selection mode (0 = sequential
wrapping to 0, 1 = sequential wrapping to 1, 2 = random), `+0xE` the entry count, `+0x2C8` the current index.
`GetValue(noun, verb, cond, seq)` (slot +4) returns the value, `NextIndex(noun, verb, cond, short *mode)` (slot +8)
advances/picks the sub-message. This is what `QGGame_Say` (+0x134) uses to look up conversation lines.

Step type 0x06 (command 0x102) is how a room makes a character **walk** to an entry point: case 0x102 copies the pending speed and falls
into case 0x100 (`sub_423E50`, `QGCharacter_PathMove`). Step 0x03 (command 0x107) does not path: the character is turned or put
there. The port walks characters for 0x06 (`Game::walkActor`, along the walk mesh, playing the model's `WALK` cycle) and places
them for 0x03.

## Hero statistics

`QGHeroChar` slots rooms use: +0x28 `GetStat(n)`, +0x58 class word (+0x160: fighter 1, magic user 2, thief 4, paladin 8),
+0x78 `AwardStat`, +0x80 `AwardPoints`, +0x90 the paladin bit, +0x98 / +0xC0 `UseSkill`. Stat `n` is named by message tree 160
noun 101 cond `n + 8`: 0 Strength, 1 Intelligence, 2 Agility, 3 Vitality, 4 Luck, 5 Honor, 6 Offense, 7 Defense, 8 Magic,
9 Climbing, 10 Acrobatics, 11 Throwing, 12 Stealth, 13 Lock Picking, 14 Pickpocket, 15 Swimming, 16 Health, 17 Stamina,
18 Mana. Stats 0..15 are stored levels; `SetStat` (+0x2C) keeps 16..18 separately, as current values whose limits are
Health (Strength + 2 Vitality) / 3, Stamina (Agility + Vitality) / 2, Mana (Intelligence + 2 Magic) / 3 (0 without Magic).

`g_heroPresets` (0x547E50) holds 4 classes (fighter, magic user, paladin, thief) x 8 stages of the story x 16 stats; the
first row of each class is taken as a new hero's values. No code reading the table was found, so that is an inference.

Spending and checks: `UseStamina` (+0x18) and `UseMana` (+0x10) practise Vitality, or Intelligence and Magic; a stamina shortfall
costs up to 5 health. `Rest(nights)` (+0x20) gives back 8 x the stamina limit, the health limit and the mana limit per night.
The skill check (+0x68: stat, difficulty, bonus) draws a difficulty of 100..499 when none is given, costs
`difficulty * 3 / (2 * effort) + 1` stamina (effort 100, 200 or 400 by stat; none for Intelligence, Luck, Honor), adds Random(50)
from Magic on when a Luck check passes, succeeds when skill >= difficulty, and teaches the stat and its base stats either way.

## Clock, distances, positions

`QGGame` +0x1D0 / +0x1D4 get and set day (+0x104), hour, minute, second (the double at +0xF8 is the seconds of the day).
+0x1E4 / +0x1E8 / +0x1EC are 3-D distances (object to point, object to object, point to point; z is up), the second base's
+0xC8 / +0xCC ground distances. An object's position is three doubles at +0x30 of its second base. +0x104 asks whether the
model of an item (model number = item id - 0x18A24) lies in the room; the port places none and answers no.

## QGSound

0x28 bytes: G2Node base, `+0x1C` pointer to an *impl* (0x200 bytes via `sub_4BEE00`, or 0x174 via `sub_4BED10`; DirectSound
buffer wrapper) whose byte `+0x4A` is the playing flag – rooms test it directly. Most slots forward to the impl:
+0x08 / +0x14 `IsPlaying`, +0x2C `Load` (reads the resource through `QGFile` and plays it), +0x30 play after `ms`,
+0x34 `Play`, +0x40 `SetLoop(count)` (-1 for ever), +0x44 `SetVolume(double)` (0 to 1), +0x48 `FadeTo(double volume, int ms,
bool stopAfter)`, +0x58 the resource played after this one. A callback set on the secondary base (`+0x10`, slot +4) is called
when the sound has been played. The resources are the `RIFF` entries (type 11) of `HDN.SPK`.

### Music

`QGGame` +0xC0 `StartMusic(track, fadeInMs, fadeOutMs)` (0x47C700) does nothing if that track is playing; otherwise it fades
the old `QGSound` (at `QGGame+0x24`) out and makes a new one. Tracks 1 to 13 and 15 to 18 are one resource each, looped (10 and
12 have an introduction followed by the looping part). Track 0 (the countryside and town) and track 14 are playlists chosen by
`sub_47C2C0` each time a piece ends, with a few seconds of silence between: track 0 draws from two lists by turns, one pair for
day (15900 to 68700 seconds after midnight) and one for night, and in the town (rooms 200 to 230) plays a theme at dawn and at
dusk. The whole table is in `src/music.cpp`.

## QGCharacter and the network session (`g_net`)

`QGCharacter` (0x620 bytes, ctor `sub_42DFC0`) setters in slots +0x2C..+0x64 do not change anything directly: each posts
`(objectId = this+0x24, cmd, size, payload)` to `g_net` (`QGNet_Post`, `sub_4963C0`), which builds a message
`{short room (g_app+0xBC)->+8, short obj, short cmd, short len, data[]}` and sends it. `g_net` (QGGame+0x64, ctor
`sub_493D50`, 0xE4 bytes) is the **multiplayer session** (Sierra Network): its strings are "Connection lost.", the version
mismatch messages and `qfg5.exe sigs`. The receiving side `QGNet_HandleMessage` (0x494C90) switches on 29 message types
([`net_messages.tsv`](net_messages.tsv)); 0x0A creates a world object. A game of one is its own server
(`Menu_PlayGame`: own id -2, server flag set), and `QGNet_SendMessage` hands a message for itself or for the server straight to
`QGNet_HandleMessage`: **the setters do take effect**. Type 0x13 finds the object and calls slot +0x18 of its second base with the command and data
(`QGCharacter_ApplyCommand`, 0x426A80, for the characters). Commands seen from character setters: 0x0A, 0x0C..0x14, 0x1A, 0x1C.

`QGCharacter::ExecuteCommand` (0x422840) is the order interpreter the script step types `PostCmd*` feed: codes below 0x100
go through a virtual handler (+0x44), codes 0x100..0x12D are a 46-case switch
([`character_commands.tsv`](character_commands.tsv)): 0x100 walk to a point (?), 0x101 walk to the target object (?),
0x102/0x107 set the facing from the pending heading (?). It is reached through the vtable slot +0x70 of the *secondary*
vtable embedded at +0x10 of `QGPlayer`/`QGCharacter` objects.

## QGTalkMgr (`g_talkMgr`, QGGame+0x5C) - the target of `Say`

0xCB8 bytes, vtbl 0x50AC68 (13 slots), ctor `sub_46F180`. It is the **conversation/caption UI**: a set of `QGGraphic` panels
(`+0xC..+0x28`, caption area 0x1A0 pixels high), lists of active nodes (`+0x9C`, `+0xA8`, `+0xB4`), the *current message
node* (`+0xA48`) and *speaker* (`+0xA4C`), and a table of **9 talkers** at `+0xC7C` (current index `+0xCA0`).

`QGGame_Say` (slot +0x134) is a wrapper: `g_talkMgr->sub_471FB0()` then `QGGame_SayImpl` (0x47DC40), which finds the
node in the `QGMessageTree` (noun/verb/cond/seq), maps the speaker code letters `F..I` (0x46..0x49), stores node and
speaker in the manager, shows the line (`Reset` slot +0x00, `Show` slot +0x04, `ShowText` slot +0x14) and starts the
voice-over `QGSound`. `ShowText(text, double rgb[3])` measures the string with the font manager (`g_fontMgr`,
QGGame+0x68, 0x458 bytes), centres the rectangle at `+0xF8..+0x104` and keeps the text at `+0x548`.
Slots +0x24/+0x28/+0x2C: find talker slot / current talker / clear current talker. This matches the engine's own message
"Dialog page interrupted talker(s)" (`RunDialogPage`, +0x13C).

## QGPlayer and QGHeroChar (the hero)

* `g_app+0x144` is a **QGPlayer** (0x5B0 bytes, ctor `QGPlayer_ctor` 0x4AFA30, base `sub_4AB280`): input-lock counters
  `+0x58C/+0x590` (what `QGScript_LockControls` bumps), the hero's name at `+0xC0`, and at `+0x588` the character object.
  Its secondary vtable (at `+0x10`) slot +0xD8 simply returns that object.
* **`QGGame+0x80`** (the field rooms use most: 210 accesses in 27 DLLs) is that object, a **QGHeroChar**
  (0x448 bytes, ctor `sub_4C2D90`, vtbl 0x50A420, 57 slots; set in `sub_4305C0`). Room usage
  ([`room_engine_subobjects.tsv`](room_engine_subobjects.tsv), path `E+80`): slots +0x98 (65), +0x68 (43), +0x94 (29), +0x80 (23),
  +0x90 (18), +0xC0 (9).
  * **+0x98 `UseSkill(id)`** (verified): looks `id` up in the 0x10-byte-stride table `g_skillTable` (0x50F510), uses a game
    flag bit (`g_game+0x90` bitfield) to detect first use, adds the table's points to the running skill total at `+0x3A0`
    (capped at 1000), calls slot +0x78 and plays a sound. This is QfG's "learn by doing" mechanic. +0xC0 wraps it and
    notifies the state log.
  * +0x80 is `QGHeroChar_AwardPoints(n)` (awards experience to stat 5, then the milestone table; the first guess "AddInventoryItem" was wrong), +0x78 is `QGHeroChar_AwardStat` - see formats.md "The hero".
&
  * +0x8C/+0x90/+0x94 are tiny base-class (`QGActor`, ctor `sub_4C1E40`) predicates over the state word at `+0x160`.

## World objects (`FindObject()` results)

`QGGame_FindObject` (+0x04) looks an id up in `g_worldMgr` and returns a world object. `QGWorldMgr_CreateObject` (0x4D7C60,
used by the network receive path) shows the object *kinds*: 0 = QGCharacter (0x620 bytes), 2 = a 0x78 byte item-like object
(`sub_4745E0`), 3 = QG2DObject (0x88, own heap), 4 = QGFreeModel (0x78, own heap), 5 = 0x20 bytes, 6 = 0x90 bytes (near the
effect code), 7 = 0x210 bytes. Rooms mostly find their characters; slot +0x3C (35 uses / 10 DLLs) is the QGCharacter
setter that posts network command 0x0C.

## QGApp (`g_app`, QGGame+0x54) services used by rooms

`room_engine_subobjects.tsv` (`E+54`): vtable slots +0x08 `Random(n)` (43 uses / 16 DLLs), +0x10 `Autosave` (26 / 17),
+0x0C `RandomInclusive(n)` (21 / 10); fields `+0x144` = the `QGPlayer` (104 uses!), `+0xBC` = current `QGRoom`, `+0xC0`, `+0x114`.

**The random number generator** (needed for a faithful port): four state words `g_rngA..D` (0x566CAC..0x566CB8), seeded at
startup from `GetTickCount()` (A = -tick, B = tick + 1, C = D = 0), so it is *not* deterministic. One step:

```
A = A * 0x16DA7C95 + 1;   B = 1 - B * 0x7058C113;   C = C * 0x562EF535 + 1;   D = 1 - D * 0x44BF19D3;
r = (((A + B + C + D) >> 16) * n) >> 16      // uint32 arithmetic; Random(n) -> [0, n), RandomInclusive(n) uses n + 1
```

## QGInventory (`g_inventory`, QGGame+0x60)

0x30 bytes, vtbl 0x50D5D0 (8 slots), ctor `sub_474750`. Rooms use `FindItem(id, kind)` (+0x18, 31 uses / 13 DLLs) and
`AddItem` (+0x10, 21 / 9). Items are `QGInventoryItem` objects on a linked list at `+8`; item ids start at 0x18AED and index a
0x14-byte-stride table at 0x50ACA8 (`GetItemInfo`, +0x0C).

## Objects whose class is still open

* `QGGame+0x6C` (`g_sys_5687A0`, 0x1810 bytes, 37 slots) and `+0x70` (`g_resMgr`) sub-objects used by rooms.
* (`QGGame+0x24` is solved: the current music `QGSound`, slots +0xC0 `StartMusic` / +0xC4 `StopMusic`.)

## g_sys_566540 and the survey's sub-object counts (open)

* `g_sys_566540` (QGGame+0x88, 0x50 bytes, ctor `sub_41D060`, vtbl `0x508338`) is a **container**: slots 2..7 loop over the child
  list at `+0x08` (`child->vtbl[+0x30/+0x40/...]`), and slot 0/1 (`sub_41D160`/`sub_41D1D0`, reached through `QGGame` slots +0x3C/+0x40
  with `(1, entryPointId, 0)`) turn an entry-point id into a record (`QGEntryPoint_Init`: heading double at +0, region at +8, position
  double[3] at +0x10) and insert it into a list of 0x38-byte nodes at `+0x20` sorted by doubles. What the nodes are (waypoints? markers?) is not known yet.
* Caution about `room_engine_subobjects.tsv`: the second-level survey follows registers linearly, so some `E+xx` rows are false
  attributions. Example: the `E+70` `+0x1C`/`+0x20` accesses in Room220 are really `QGSound->+0x1C` (the sound impl, byte +0x4A cleared before a fade)
  and a plain getter, not `g_resMgr`. Treat low counts there as unverified; the room trace host (docs/room_trace.md) is the reliable source.

## QGScript interpreter (C++ port: `src/script.h`, `src/script.cpp`, test `scripttest`)

Derived from `QGScript_AddAtom` (0x4B77D0), `QGScript_Update` (0x4B73C0), `QGScriptAtom_Execute` (0x4B9910) and `QGScript_StepDone` (0x4BB640):

* **AddAtom(timeCode, delay, type, p48, p50, p58, p68, p70)**: atom `+0x18` = timeCode (flags), `+0x08` (time) = timeCode if nonzero, else `Time_ApplyJitter(delay)` (low 24 bits = ms; the top byte is a jitter
  percentage, `rand` based - not applied in the port), `+0x0C` = delay, `+0x3C` = type, `+0x48..+0x70` = the five parameters.
* **Atom time/status** (`+0x08`): >= 0 = ms remaining; `0x80000000` done; `0x88/0x98/0xA8000000` wait on `QGScript_EvalPosition(0/1/2)` (movie/sound position, not decoded); `0x90000000` hold; `0xA0000000` wait until the atom
  referenced by `+0x0C` is done; `0xB0000000` pending (an action was posted, `QGScript_StepDone` writes `0x80000000`); `0xC0000000` **chain**: wait for the first atom of the preceding run of atoms flagged `0x04000000`,
  then count down `delay`; `0xE0000000` count down `delay` unconditionally; `0x20000000` accumulate only.
* **Update(relative)**: walk the atoms in order. Done atoms are skipped; a pending atom does not block anything; a due atom (time 0 after subtracting the elapsed ms, `g_app+0x114`) fires: if the script has a **callback** (`SetCallback`, a
  room DLL function) it is called with the atom, and its result is the new status (1 = done); otherwise `QGScriptAtom_Execute` runs (it returns `0x80000000` or `0xB0000000`). A callback that needs the default behaviour calls
  the atom's Execute itself. An atom that is still waiting does **not** stop the script: it only makes the atoms chained to it (timing codes with bit `0x40000000`) be skipped, unless it carries flag `0x04000000`.
  When the last atom is done the script's completion function (`+0x18`) runs and the script frees itself.
* `Script::executeAtom` implements the directly handled steps (lock/unlock controls, game lock, CallFn1/2, cancel/rewind, set/clear/toggle flag, SetVar, SetRegionState) and forwards the rest (Say, character commands, effects,
  object creation) to `ScriptHost::execute`, which returns done or pending. `ScriptHost` is where `Nav`, the world objects and the sound/talk managers plug in. `scripttest` checks the timeline semantics (chains, pending atoms,
  callbacks overriding execution).
* Unverified: `QGScript_Rewind` (the port re-times pending atoms), the jitter, the `+0x34` "waiting" handler called for status 0/0x20000000/0xB0000000, SetRegionState's second parameter (p50 assumed; the engine reads it from the atom).

## Game host (C++: `src/game.h`, `src/game.cpp`, demo `gamedemo`)

`Game` implements `ScriptHost` and is the seed of the engine's world: story flags (bit `n` of 64 dwords, as at `g_game+0x90`), room variables (SetVar), input-lock and game-busy counters, a `Nav` (RGD walk mesh +
entry points + region switches), room `QgmTree`s, world objects (`createObject` = NewCharacter*, `findObject` = `QGGame_FindObject`, `placeAtEntry`, `walkTo` along `Nav::findPath`), the active scripts, and a clock
(`update(ms)` advances scripts, walking and speech). `Say` (step 0x28) decodes `tree = p48`, `noun = p50>>24`, `verb = (p50>>12)&0x3FF`, `cond = p50&0x3FF`, looks the line up in the QGM tree and records a `DialogLine`
with the voice file name (`qgm_voice_name`) and finishes the pending atom when the speech time is over.
`gamedemo CDN.SPK [set from to]` runs a scripted scene on room set 200: lock controls -> hero walks entry 0 -> entry 7 (86 ft) -> chained `Say` ("Ohee, efhareesto. I cannot accept gifts while I am on duty.", tree 200)
-> set flag -> unlock, with the chain/pending semantics of the interpreter (the Say starts 200 ms after the walk atom is finished).
**Assumptions to verify** (marked in the header): walking speed 6 ft/s (`walkSpeed`), speech duration 60 ms/char + 0.5 s (the real one comes from the voice WAV length in CDA.SPK, type 10), and the meanings of the
`PostCmd` steps 0x03/0x06 (placing the target at entry point p58) and 0x04 (walking to it) - these follow the names `PostCmd107/102_EntryPoint` and `PostCmd100_Nav` and the character command table, not a verified decode of
`QGCharacter_ExecuteCommand`. Every other step type is recorded in `Game::unhandled()` and completes immediately.

## QGCharacter movement (partly decoded: `sub_4225F0`/`QGCharacter_ExecuteCommand` 0x422840, `sub_423E50`, `sub_424170`)

* `ExecuteCommand(cmd*, arg)`: `cmd` = `{u32 code; u32 ?; u32/f64 ...}` (code at +0, 0x10-byte header, position data from `+0x10`). Codes below 0x100 are generic and go through the virtual handler +0x44; 0x100..0x12D are a 46-case
  switch ([`character_commands.tsv`](character_commands.tsv)). The current command is kept at `+0x278`.
* **Walk (0x100 / 0x101)**: `sub_423E50(pos double[3], region)` starts a walk: if the region is negative it asks `g_navMgr->vtbl[0x0C]` (`FindRegionAt`, args: pos, character fields `+0x98/+0x9C`, a flag that is 1 when `+0x2D8` is 0)
  for the region of the target; then, unless the target is within a tolerance (`dbl_5085E8`) of the current position `(+0x30, +0x38)`, `sub_48F520` / `sub_48F670` on `g_navMgr` compute a **polyline of (x, y) points**
  stored at `+0x458` (16 bytes per point, count `+0x460`, current index `+0x464`, the first point is overwritten with the current position, the walk-state flag `+0x37C` = 1). `sub_424170` advances to the next
  waypoint every time one is reached (`+0x464++`), copies it to the steering target `+0x438`, and when the last one is reached finishes with `sub_423C40(0)`, switches the command code (`+0x278`) to 0x10D (stand) /
  0x10E, and calls the completion callback at `+0x32C` (a room function, `callback(character)`).
* Entry point commands (`PostCmd107/102_EntryPoint`, 0x107/0x102) copy `(+0x2B8, +0x2BC)` to `(+0x2C0, +0x2C4)` first (a saved heading), i.e. they place/turn the character rather than walk.
* Speed: not a constant - see "ANM frame time" in formats.md (in-place animations, per-animation scale). The port keeps a per-object `walkSpeed` (7 ft/s for the hero walk).
* Still undecoded: `FindRegionAt` / turning rates, the animation selection per state, the follow commands.

## Nav manager path planner (ported: `src/navplan.cpp`)

`g_navMgr` vtable at 0x50DF20: +0 `sub_487E20`, +4 `sub_485CB0`, +8 `sub_48A7E0` (PathTo variant used by `sub_48F670`), **+0x0C `sub_4864F0` FindRegion**, **+0x10 `sub_487FB0` PathTo** (used by `sub_48F520`; the character walk
start `sub_423E50` calls it through these forwarders), +0x14 `sub_487A70`, +0x1C `sub_487530`, +0x18 ceiling height of a region at a point, +0x20 floor height, +0x28 `sub_48A9D0`, +0x2C `sub_48A0A0` StraightPathTo, +0x30 `sub_48EC80`.

PathTo takes three distances (0.3 headroom, 0.8 step up, 1.6 drop) and two flags, and runs in four steps.

1. **Route** (`sub_488500`). Raw legs: start point, centre of the start region, centre of its hub (if it is not one), then for each hub step the middle of the portal edge (moved 1e-4 back into the hub being left) and the centre of the next
   hub, then the centre of the end region (if it is not the end hub) and the end point. "Centre" is the area centroid of the outline. A start or end region that is not a hub takes the nearest one (`sub_488B30`: distance from the point, taken at
   height 0, to the hub's centre on its floor) that can be walked to straight from the region's centre (for the end: from the hub, and the hub table must lead there from the start's hub). The walk test there (`sub_487B50`) compares floor heights only.
2. **Check** (`sub_488F70`). `StraightPathTo` on every consecutive pair of legs; the first that fails ends the route at the point where it was barred ("PathTo cut short!").
3. **Smoothing** (`sub_489140`). The step is t = clamp(length / 30, 2, m) feet, with m = 2.5, or 6 when the detail setting (`g_config+0xD0`) is under 50, or 9 for paths over 900 feet. A walker starts on the first point. It tries the path's points from
   the far end: the point itself, then points 2t, 3t ... back along the leg that ends there (each step of that must itself be walkable), and takes the first it can walk to straight, dropping what lies between. It then moves t along its leg, or onto
   the next point when t would pass it, and tries again. At most 2 x legs + 19 points.
4. **Copy** (`sub_488430`), removing repeated points.

**StraightPathTo** (`sub_48A0A0` -> `sub_48A450` -> `sub_48A500`) walks region to region along the line **in space**: the two ends carry heights, and the line's height at a crossing is interpolated between them (`sub_487480`). A neighbour is taken if it
is open, has 0.3 of headroom, and its floor is at most 0.8 above the floor being left **or** at most 0.8 above the line there. There is no drop limit with the flags zero. This is what carries paths up stairs and ramps. The first neighbour of the edge
that qualifies is taken. A far end on the edge of the region reached counts as inside it. The smoothing keeps the walker's height as a value of its own (it is not recomputed from the region when the walker reaches a path point).

### Planner tables (verified on all 111 RGD files; `RgdFile::special/hop/link`, `navtest` with `CHECK_TABLES=1`)
* `hdr[17]` (nav `+0x100C`) = "basis tables valid" (set in 110 of 111 files). `hdr[18]` = n hubs, `hdr[21]` = the hub region ids, `hdr[19]` = **hop matrix** (nav `+0x40`), `hdr[20]` = **link matrix** (nav `+0x2C`), both n x n int32.
* **Hubs are exactly the regions whose flag word has bit 1 set** (1545 of 1545 over all files).
* **Link matrix** `link[next][cur]` (indexed target-major): -1 on the diagonal, -2 for unrelated pairs; a non-negative value means hub `next` is adjacent to hub `cur`, and the value is the index into `cur`'s polygon edge list of the shared edge.
* **Hop matrix** `hop[target][cur]`: the next hub to head for from hub `cur` on the way to hub `target`. Consecutive hubs need not touch; the leg between their centres is then left to the check and the smoothing.

### Checking the port against the original
`src/tools/navtrace.cpp` (32-bit MinGW, not in CMake) maps QfG5.exe at 0x400000, builds the real nav manager and calls the original PathTo; `navtrace <exe> <CDN.SPK> <set> hubs` prints every hub-to-hub path, and
`COMPARE=<that output> navtest <CDN.SPK> <set>` compares them point for point with `Nav::planPath` (`VERBOSE=1` shows the differences; `TRACE_STRAIGHT=1` on the harness logs each walk test). With `NOENABLE=1` (regions as the files have them):
**35,128 of 35,166 paths over all room sets are the same to 0.01 foot**; 27 of the rest are in set 720.

`Nav::findPath` returns the planner's path when it reaches the destination. When it does not (the original then walks part of the way) or finds no route, it falls back to a shortest path over the region graph, because the port still asks for some
walks that the original may make differently (characters sent across closed regions).

## QGScript's two subclasses

`QGGame` +0x30 makes a `QGScript` subclass for one character (vtable 0x50DBF0, 180 slots) and +0x34 a second one derived from it (vtable 0x508F40,
214 slots). The second argument is the character; it is kept at script +0x3C/+0x40. Their `Update` (0x484170, 0x432480) and `Execute`
(0x4850D0, 0x432D90) differ from QGScript's:

* every step type below 0x25 gets the script's character as its `p48`, whatever it was given;
* the extra helpers (slots +0x21C to +0x354) make steps without naming the character, and several more kinds of step:

| type | what it does |
|------|--------------|
| 0x51 | a number (often a field of an earlier step, found by its type) goes to a target over time |
| 0x62 | the character's height does |
| 0x63 | moves it: mode 0 at a velocity, 1 gathering speed and shaking, 4 shaking |
| 0x64 | turns it, at rates or gathering speed |
| 0x66 | bobs it about where it was, `p70` times a second |
| 0x67 | circles it about a character or point |
| 0x69 | moves it, gathering speed |
| 0x6C | the script takes another character |
| 0x65, 0x68, 0x6A, 0x6D | other changes the port does not show (no room DLL calls the helpers that make them) |

A step that answers 0x20000000 runs again next frame while the seconds it has run add up at +0x40. `SetRepeat(0, ms)` ends such a step after `ms`
(sub_4B7660). `src/tools/helpermap.cpp` reads what each helper puts into a step out of the executable (`src/roomvm_subhelpers.inc`);
`src/roommotion.cpp` runs them.

## Close-up pages

`QGGame` +0x1F8 (cond, graphic, gesture) fills the middle of the view with a picture (graphic 130000 unless another is given; an ordinary picture
stored by rows, not a panorama overlay) and reads out line `(noun 2, verb 8, cond)` of message tree 109 inside it. Step 0x14 does the same:
`p48` 0 is the default page (cond 0x39, the verse on a hero's grave, also shown when the hero dies), 1 the page `p50` with picture `p58`, 2 a text
the caller's with the buttons Restart, Restore and Quit (`+0x1F4`). Only `QGScript` +0xB0 makes that kind of step and no room DLL was found
calling it, so the port does not show it.

## Patrols

`QGCharacter` +0x58 `(entry, ms)` appends a place to a character's round (list at +0x544, count +0x548, next +0x54C), +0x5C forgets it (standing
the character up unless its argument is set) and +0x20 gives the entry of the current leg. While the character has no command (`sub_427340`) it
takes the entry point's heading, waits `ms` and walks there, as a one-shot script; a round of one place is done once.

## Clicks on what is in a room

Whatever can be clicked has a flag (+0x68 of the clickable base, +0x78 of a `QGCharacter`), set by the constructors. A room clears it to let clicks
through to the scenery: the market does so for Sarra, whose menu belongs to noun 79 of the panorama behind. A click on a model that is no
character goes to the room's `OnEvent` with the object at message +8.

## Triggers and gestures

`QGRoom` +0x04 `(function, position, radius, flat)` puts a trigger on the room's list: each frame, `function(trigger, 1)` when the hero comes
within the radius (flat: along the floor only), and `function(trigger, 0)` when the hero leaves (`QGTrigger_Update`). Rooms 560, 565 and 720
make them.

`QGGame` +0x148 `(tree, noun, verb, cond, function, argument)` is a small script of the engine's own: controls locked, the hero's gesture
(animation 52), controls back, the line said, then the room's function. Rooms use it for what people say when spoken to.

The `Set_cmd` slots of characters (+0x2C to +0x60, and +0xEC to +0xF4 on their second base) post a message (`QGNet_Post`) that comes back to the
character itself in a game of one (above), so they set what their command number says. The commands
below 0x1F go to the animation controller (`QGCharacter_ForwardCommand`), as those of script step 0x11 do (docs/world.md): of the slots on
the second base the port plays 0 (stand), 1, 2 and 6 (sequence 23, the datum its block).

## Props

`QGGame` +0x10C `NewQGFreeModel(model, entry point, scale)` puts a 3-D model that is no character into the scene (a ferry, a lever): `scale` is a
double, feet per model unit (characters are 1/12). It is animated like a character, from animation `model * 100`, and takes the same orders.

A room may also colour anything it has placed through its model object. A model has two colours, each a vector of three doubles (red, green,
blue): what it has unlit, at `QGModel` +0xA8 (0.6 each to start with), and what the light adds, at +0xC0 (1). `sub_4DFD40` builds from them 17
shades of the model's palette, colour * (ambient + light * max(level/8 - 1, 0)). +0x4C (ambient, light, apply) sets the two; +0x50 sets a
third vector that multiplies both. Rooms use them for the light a figure stands in (blue under water in the 790s, firelight in 250), and read
+0xA8 and +0xC0 back to multiply what is there. Neither changes the size: the port once took +0x50 for a scale and drew those figures small.
The port keeps its own shading and applies each colour relative to the default (`RoomEngine::tint`).

The model object also changes how a character or prop looks (`modelCall` in `src/roomengine.cpp`):

| slot | does |
|------|------|
| +0x30, +0x34 | take 1 from, or add 1 to, the count of a part (`sub_4DFAE0`, `sub_4DFB10`); every count starts at 1 and a part is drawn while its count is above 0 |
| +0x38, +0x3C | the same for every part |
| +0x40 | (double) how solid it is from now on: the two wraiths of rooms 565 and 570 are half see-through |
| +0x44 | (ms, double) fade to that over that time; a searched body goes this way over 3 s |

Room 480's two Sibyls are one model, each showing its own half of the parts (flesh or stone). +0x0C picks one of the model's animations (number
`model * 100 + n`, `sub_4DF850`) and +0x10 poses the model at a frame of it (`sub_4DF910`): room 290 makes a second copy of Gnome Ann with every
part hidden, posed at the last frame of her setting down the tray, so that showing part 7 later leaves the tray on the table.

`QGGame` +0x240 (character) sets `+0x70` of its second base to -1, "which walk region it is in is not known" (rooms 560 to 570 call it after moving
their wraiths), and +0x244 looks it up again if so. The port keeps no such record.
