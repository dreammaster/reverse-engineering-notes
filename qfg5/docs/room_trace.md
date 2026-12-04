# Room trace host

`src/tools/roomtrace.cpp` is a 32-bit Windows program that `LoadLibrary`s one of the original room DLLs
(`WData\Rooms\RoomNNN.dll`), hands its `Constructor()` a **fake `QGGame`** and logs every engine call the room makes
while running `Init()`. It is the dynamic counterpart of the static survey in `room_api.md`: instead of guessing what an
argument means from the disassembly, we see the values rooms really pass.

```
/c/mingw32/bin/g++ -O1 -static -o build/roomtrace.exe src/tools/roomtrace.cpp   # needs the i686 MinGW (mingw64 is 64-bit only)
build/roomtrace.exe "d:/GOG Games/Quest for Glory 5/WData/Rooms/Room791.dll" 1    # 0 = ctor only, 1 = +Init (default), 2 = +Cleanup
sh tools/trace_all.sh            # all 65 rooms -> ida/trace/RoomNNN.txt (gitignored)
python tools/aggregate_traces.py # -> docs/room_trace_calls.tsv
python tools/trace_crash.py Room580   # last calls + disassembly around the first missing-mock crash
```

## How the mock engine is built

`tools/gen_trace_stubs.py` reads `ida/QfG5.asm` and writes `src/tools/roomtrace_stubs.inc`: for every engine vtable a table of
`__thiscall` stubs (QGGame 162 slots, QGScript 135, QGSound 23, QGMessageTree 3, QGCharacter 64, QGPage, QGEffect, QGApp,
QGHeroChar 57, QGInventory, QGTalkMgr, QGPlayer and its secondary vtable). The number of stack arguments of each stub is the
`retn N` of the original slot function (MSVC `__thiscall` is callee-pops, so a wrong count would unbalance the stack).
Objects returned to the room are mocks of the right class (`NewScript` -> QGScript, `NewSound`/`GetSound` -> QGSound,
`NewMessageTree` -> QGMessageTree, `NewCharacter*` and `FindObject` -> QGCharacter, `NewQGPage`/`NewQGEffect`), so the room's
follow-up calls go through the real slot layout and are logged with the class and slot name.

Limits: the mock engine is only as complete as the fields rooms read directly. Currently 30 of the 65 rooms run `Init()` to
the end; the others stop at the first object field the mock lacks (their traces still cover everything before it). The usual
cause is a pointer field of QGPlayer, g_app or a returned object that the room dereferences (`trace_crash.py` shows where).
Add the field to `main()` / `mkObj()` and rerun.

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
* Rooms still stopping early typically dereference a field of an actor/page/effect mock (`[obj+0x20]`, `[obj+0x2C]`, `[obj+0x54]`)
  that is expected to hold a sub-object; see `tools/trace_crash.py <Room>`.
