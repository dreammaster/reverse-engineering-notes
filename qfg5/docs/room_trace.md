# Room trace host

`src/tools/roomtrace.cpp` is a 32-bit Windows program that `LoadLibrary`s one of the original room DLLs
(`WData\Rooms\RoomNNN.dll`), hands its `Constructor()` a **fake `QGGame`** and logs every engine call the room makes
while running `Init()`. It is the dynamic counterpart of the static survey in `room_api.md`: instead of guessing what an
argument means from the disassembly, we see the values rooms really pass.

```
/c/mingw32/bin/g++ -O1 -static -fno-omit-frame-pointer -o build/roomtrace.exe src/tools/roomtrace.cpp src/x86.cpp   # needs the i686 MinGW (mingw64 is 64-bit only)
build/roomtrace.exe "d:/GOG Games/Quest for Glory 5/WData/Rooms/Room791.dll" 1    # 0 = ctor only, 1 = +Init (default), 2 = +Cleanup
sh tools/trace_all.sh            # all 65 rooms -> ida/trace/RoomNNN.txt (gitignored)
python tools/aggregate_traces.py # -> docs/room_trace_calls.tsv
python tools/trace_crash.py Room580   # last calls + disassembly around the first missing-mock crash
```

## How the mock engine is built

`tools/gen_trace_stubs.py` reads `ida/QfG5.asm` and writes `src/tools/roomtrace_stubs.inc`: for every engine vtable a table of
`__thiscall` stubs. The number of stack arguments of each stub is the `retn N` of the original slot function (MSVC `__thiscall` is
callee-pops, so a wrong count unbalances the stack). Objects returned to the room are mocks of the right class, so the room's follow-up
calls go through the real slot layout and are logged with the class and slot name.

`Init()` completes in 58 of the 65 room DLLs (rooms 250, 390, 520, 720 and 760-762 stop early).

## What the mock engine has to get right

A call to a method with the wrong argument count does not fail there: the stack is left shifted and the room crashes later, typically by
jumping to a small number (an id it had pushed) when `Init()` returns. `QFG5_STACK=1` logs the caller's return address and stack depth with
every call, which shows where it shifted.

* `Init` takes one argument, `restoring` (0 on entering a room).
* One kind of object has several classes behind it, each with its own vtable: scripts come as `QGScript` (slot +0x2C), a subclass with 180
  slots (+0x30) and a further one with 214 (+0x34); sounds, scripts and graphics have a two-slot secondary vtable at `+0x10`
  (`{destructor, SetCallback(fn, arg)}`), not their primary one.
* World objects carry a 3-D model instance (vtable 0x50DAE0) at `+0x30`; `QGCharacter_sub` slot +0xD8 returns the object at `+0x608`
  (vtable 0x5108D0); some rooms call the cached subsystems (`g_resMgr`, `g_navMgr`, `g_sys_5687A0`, `g_sys_566540`) directly.
* `FindObject` (QGGame +0x04) results are used two ways: some call sites use the pointer as it is, others subtract 0x10 first and treat it
  as the `+0x10` subobject of a `QGCharacter`. The mock looks for that subtraction right after the call and returns the matching pointer.
* Crashes are caught by a vectored exception handler (a damaged stack defeats the ordinary one) and hangs by a watchdog thread; both
  resume after `Init()` in probe mode.

## What the traces showed (see `room_trace_calls.tsv` for all counts and argument values)

* `NewSound(resId, flag)`: flag is 1 in 59 of 66 calls, 0 otherwise. Then `SetLoop(-1)`, `SetPosition(0, 0)`, `Load()`,
  `FadeTo(vol, ms, 0)` where `vol` is a **double passed as two dwords** (`0, 0x3FE00000` = 0.5, `0, 0x3FF00000` = 1.0) and
  the third argument a duration in ms (`0x3C`, `0x1F4`).
* `StartMusic(track, fadeMs, fadeMs2)`: `(9 or 0..0x11, 1000, 1000)` almost always; `StopMusic(fadeMs)` uses 1000/2000/4000.
* `NewMessageTree(id)`: 180 calls; id 199 (`0xC7`) is loaded by 51 of the 65 rooms (a shared tree), `0x280` by 10 rooms, the rest are
  room numbers. `QGMessageTree_GetValue(noun, 4, 1, 1)` is how rooms read per-noun values at Init (verb 4, cond 1, seq 1).
* `NewCharacterD4(objId, 0, slot, handler)`: the third argument is the index in the room's object table (1..0xB), the fourth a
  function pointer **inside the room DLL** (the character's event handler) or 0. Each character is followed by
  `QGCharacter_Set_cmd0D(tree, noun)` which binds a message tree and a noun id to it.
* `NewQGEffect` takes 9+ arguments including doubles (`0x2E48E8A7 / 0x3FF921FF` = pi/2 in 23 of 63 calls); `NewQGFreeModel(id, ?, 0x55555555, 0x3FB55555)`
  (the repeated pair is a double 0.0833 = 1/12 scale?).
* `Game+0x184 SetRoomContext` is called by 61 of 65 rooms with `(tree, roomIndex, &room data in the DLL, 0)`.
* `QGScript` helpers: `AddAtom(flags, delay, ...)` with `flags` 0xC0000000 / 0xE0000000 / 0 (first argument of every step helper);
  `SetCallback(fn)` takes a function in the room DLL; `Say(flags, delayMs, tree, noun, ...)`.
* Rooms keep `&QGPlayer->secondary` (`g_app+0x144`, +0x10) in a global and call its vtable (`+0xE4(6)`, `+0xF4(0)`, ...);
  `[secondary+0x20]` is another object whose `+0x4C(vecA, vecB, 1)` takes two double[3] vectors and whose `+0xA8/+0xC0` hold vec3s
  (camera/look-at: `Camera LookAt` in the traces).

## Script step helpers (verified by the traces)

Every `QGScript` step helper starts with `(when, delay, ...)`:

* `QGScript_AddAtom(when, delay, type, target, p48, p50, p58, p68, p70)` stores `when` in the atom (+0x18 and +0x08); `when == 0`
  means "derive it from `delay`" via `Time_ApplyJitter` (`delay` is packed: low 24 bits ms, high 8 bits a random jitter
  fraction). Rooms pass `0`, `0xC0000000` (most helpers) or `0xE0000000` for `when`, so these are symbolic start anchors
  (the exact distinction is still open).
* The helpers (`+0x40`...) are thin wrappers around `QGScript_AddStep(when, delay, type, target, params[6]*, extra)`
  (0x4B7880), e.g. slot `+0x54` = step type 4 with `(when, delay, target, n)`.
* `target` arguments are engine objects (the mock QGCharacter pointers show up as `a3`), not ids.
* `QGScript_SetCallback(fn)` takes a function **inside the room DLL**; `NewScript(n)` takes a small int (3, 5, 0xF, 0x32 ...).

## Open

* `NewQGEffect`/`NewObj` factories take many double arguments (pairs of dwords); their semantics (position, scale, speed) are not named yet.
* The seven rooms that still stop early each need something of their own; see `tools/trace_crash.py <Room>`.

## Argument layouts decoded from the traces + disassembly

* `QGGame_Say(tree, noun, verb, cond, onDone, ctx, text, p68, p70)` (slot +0x134, 9 args): the script step 0x28 stores
  `p48 = tree`, `p50 = noun<<24 | verb<<12 | cond` (the `seq` of the message key is chosen by `QGMessageTree_NextIndex`),
  `p58 = text` (optional 0x400 byte copy) and calls it with `onDone = QGScript_StepDone`, `ctx = atom`. `QGGame_Say` resets the
  talk manager, keeps `onDone/ctx` in `QGGame+0x3C/+0x40` and `p68/p70` in `+0x4C/+0x50`, then `QGGame_SayImpl(tree, noun, verb, cond, text)`
  finds the node and speaks it; `p68 != 0` selects the character-speech path (speaker's `+0x264` object) instead of the caption path (?).
* `QGGame_NewQGEffect(graphicId, angle, d2, d3, d4)`: one int and four doubles (9 stack dwords). `graphicId` is a QGGraphic resource
  id whose decimal digit `(id/100)%10` selects the layer in the current room; `angle` (0 or pi/2 in traces) feeds `cos/sin`
  for the direction, so this is a directional scrolling/particle effect.
* The character setters seen in traces (`QGCharacter_Set_cmd06/02/00/01/03/04/08/07/11`, plus the earlier 0A..1C) all post
  `{room, obj, cmd, len, value}` through `QGNet_Post`; they sit in the *secondary* vtable (`+0x10`) of QGCharacter and QGPlayer, which is why
  `mkObj()` builds a second table for them. Script step types 0x12/0x13 call `Set_cmd06/11` on their target.
* `QGScript_AddStep` / `Time_ApplyJitter`: see above.

## Probe mode (callback sweeps)

`QFG5_PROBE=<file of 'tree noun verb cond' lines> QFG5_PROBE_CB=<hex RVA> [QFG5_PROBE_MODE=<arg>] roomtrace.exe RoomNNN.dll 0` skips `Init()` and calls the room callback at that RVA (cdecl `(node, mode)`) for each line with the room's globals pointed at mock objects, once with the game flag bytes `0x90..0x110` and the room context zeroed and once all-ones. It prints the return values, the game bytes the callback changed, and, if the two returns differ, the single flag bits that flip the result. See formats.md "The room's message-line callback".

## Click probe (hotspot handlers of every room)

`QFG5_CHARCLICK=index,event` calls the click callback of the index'th character the room created (event 9 look, 13 talk; see docs/formats.md
"Clicking characters"). The functions that the handler's script steps would call are run too, and the menu it opens is printed
(`== Menu tree noun verb cond`); `QFG5_PICK="noun.verb.cond ..."` then picks choices and `QFG5_ASK="noun.verb.cond ..."` asks which are offered.

`QFG5_CLICK=noun,verb,type roomtrace.exe RoomNNN.dll 1` runs `Init()` (continuing if the mock engine stops it early) and then calls the room object's
`OnEvent` (vtable +0x20; Room210's is at rva 0x48C0) with a click message `{+0 context tree, +0xC noun, +0xE verb, +0x14 type}`, logging the engine calls
it makes. A **nonzero return means "not handled"**: the engine then speaks the context tree's line itself; 0 means the room handled the click.

`python tools/probe_clicks.py` sweeps every outlined noun of every room with look (verb 1, event 9) and act (verb 4, event 13) into
`docs/room_click_probe.tsv`: 4618 probes, 4067 default, 425 handled (mostly `Say` with the room's own key, scripts with control lock, dialog pages
and room changes) and 126 crashed in the mock engine. 546 probes ran after a partial `Init()`, so room globals that `Init` sets late may be
missing there: treat those rows as hints. The probes run with all story flags zero at noon, i.e. a first visit by day (`QFG5_HOUR` sets
another hour, `QFG5_RESTORING=1` takes the saved-game path of `Init`).

`python tools/probe_triggers.py` does the same for the script trigger polygons of the region data (the room object's vtbl +0x24, called with
the hero and the trigger id), once per hero class at noon and again at 22:00 where noon leads nowhere (some ways open only at night, such
as room 210 to 250), into `docs/room_trigger_probe.tsv`: 495 probes, 405 ran. Both sweeps record the room changes a handler asks for
(column `change`: `room.view.entry`), either the engine call or the script step that makes it later.

## Running the room code without an x86 processor

The room DLLs are the game's scripts: about 50 KB of code each, over an engine reached only through vtables. `src/x86.cpp` is an interpreter
for the instructions they are made of (32-bit integer, string and x87 code as MSVC 6 emits it, plus the `fs:` accesses of exception frames),
so that a port can run the rooms as they are, on any host, and need not translate them by hand. It works like this:

* Guest memory is the host's memory at `base + address`. A port maps the DLL's sections and everything the room can see (engine object
  stand-ins, their vtables, a stack, 64 bytes for `fs:`) into one arena; the trace host, a 32-bit x86 program itself, uses `base` 0 and
  shares memory with the code it runs.
* Only addresses inside the room's code section are interpreted. A call that leaves it goes to the host (`X86::Host::external`), which finds
  the arguments on the guest stack, does the work, pops what a `__thiscall` slot pops and returns. The system imports of the DLLs are C
  run-time plumbing.
* `X86::call` enters a room function (`__cdecl` or `__thiscall`), and may be used again from inside the host, which is how menu callbacks and
  `CallFn` script steps get back into the room.

`QFG5_EMU=1` makes the trace host run the room this way, and `python tools/emu_check.py` compares the two logs of engine calls for room
setup, every probed panorama click and trigger, and a look and a talk on every character. Of 5564 runs 5559 log exactly the same calls; in the
other 5 the only difference is above bit 15 of a 16-bit argument, which MSVC pushes as a whole register and which so
holds whatever was there before. This covers the paths of a first visit with all story flags zero; an instruction that only other paths use
would be reported as unsupported.

The host gives each room its number from the DLL's name (`QFG5_ROOM` selects another room the same DLL serves).

### The engine on guest memory

The port runs the rooms the same way, with an engine behind the calls:

* `src/roomvm.cpp` loads a DLL into a guest arena, provides the Windows imports, and gives every engine class a vtable of traps. The number
  of arguments of each slot comes from the exe (`tools/gen_trace_stubs.py` -> `src/roomvm_slots.inc`); a wrong number unbalances the room's
  stack, so an unknown slot is an error.
* `src/roomengine.cpp` answers the calls with objects in the layouts the room code reads, and drives the port's `Game`: characters and their
  sequences, speech, walk regions, graphics, timers, scripts (the script objects and their steps live in guest memory, because rooms write
  in them), conversation menus, the inventory and room changes. `src/tools/helpermap.cpp` finds what each of the many script helper slots
  puts in a step, by running it (`src/roomvm_helpers.inc`).
* The `QGGame` object, the hero and the other singletons live as long as the story, so the flags rooms keep in them persist;
  `saveState` / `restoreState` write and read them.

`build/vmcheck <DATA dir> [-v] [-k] [room ...]` runs all 109 rooms through this and tries what a player can do on a first visit. One room
faults (629, which indexes past the end of one of its own tables). `-v` lists the engine calls that did nothing.

Characters are turned by two orders on their second base: +0x94 (command 0x10D, a heading in radians) and +0x98 (command 0x10E, someone
to face), the script steps 0x0E and 0x0F. `-v` counts what is still dropped: mostly the rooms' own 3-D models (`QGModel`, `QGFreeModel`),
items lying in a scene (`QGGame_FindSceneItem`), which the port does not draw, and who is talking (`QGTalkMgr_GetCurrentTalker`).

Room 629 is not a room of the game. The DLL that serves rooms 621 to 629 keeps a table of one object per room with eight entries, 621 to 628;
for 629 the object is stored past the end of it, over the index itself, and the original would read through a wild pointer just as the
interpreter reports. There is a panorama of that number, but no exit, trigger or click leads to it.
