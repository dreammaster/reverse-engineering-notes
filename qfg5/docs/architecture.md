# QfG5 engine – what we know so far

QfG5 is **not** a SCI game and shares no code with the earlier Quest for Glory titles. It is a native Win32 C++
program (MSVC 6, static CRT, exceptions + RTTI, `std::` iostream bits linked in). The exe contains RTTI only for
the exception classes (`QG::Fatal`, `QG::BadRoomNumber`, `QG::ResNotFound`, `QG::MemoryException`,
`QGNoSound`, `G2::TooManySounds`), so class names come from strings instead. Two layers are visible:

* `G2` – the reusable Sierra engine layer (sound, heap, 3-D world).
* `QG`/`QG*` – the Quest for Glory game layer (`QGApp`, `QGCharacter`, `QGScript`, `QGMessageTree`,
  `QGWorldMgr`, `QGFreeModel`, `QG2DObject`, `QGInventoryItem`, `QGEffect`, `QGGraphic`, `QGElement`, `QGPage`,
  `QGTimer`, `QGFileInfo`...).

## Start-up (all names in `annotations/`)

```
WinMain (0x41F5D0)
  CreateMutex QFG5AutorunMutex / QFG5Mutex  (single instance)
  RegisterClass "Quest for Glory V"; new QGApp (0x608 bytes) -> g_app (0x5665B8); QGApp_ctor
  CreateWindow (full screen, 640x480), DirectDrawCreate, QGApp_InitDirectX (DDraw/DInput by LoadLibrary)
  cmdline: "sigs" = started from the Sierra Network lobby, first char 'a' = autorun
  QGApp_Run (0x41EBC0): allocate buffers, main loop, catches QG::BadRoomNumber / MemoryException
```

Display is 640x480 (`g_app+0x90/0x94`). Colour depth not yet determined (type 8 SPK resources look like 15-bit `7FFF` pixels).

## Memory

All allocation goes through the `TheHeap` allocator (`Heap_Alloc`, 0x4818A0): every block has a 0x20 byte header,
`operator_new`/`operator_delete` (0x481C00/0x481C20) return/take the pointer after the header. Several classes
have private heaps created by static initialisers (`QGFileInfo`, `QGEffect`, `QGGraphic`, `QGElement`, `QGPage`,
`QGInventoryItem`, `QGTimer`...) via `Heap_ctor` (0x4817D0, size and name).

## Resources and content

* `DATA\*.SPK` archives – format fully decoded, see `formats.md`.
* Cut scenes – QuickTime `.MOV` files (needs a QuickTime-compatible decoder in the port).
* Audio – plain RIFF WAVE inside the SPKs.
* Gameplay logic – one native x86 DLL per room (`Constructor` export), loaded on demand. This is the single biggest
  reverse-engineering cost: ~65 DLLs, 4.9 MB of code, written against an engine API that has to be recovered from
  `QfG5.exe` first. Rooms get the engine pointer as the only argument to `Constructor`.
* A 3-D world layer ("regions", path finding, `QGWorldMgr`, `QGFreeModel`, line-of-sight, projectiles) lives around
  0x487000-0x493FFF and 0x4D6xxx-0x4D7xxx. Messages include `PathTo`, `MoveTo`, `InLineOfSight`.

## Multiplayer

Rooms 260 ("Bedroom for Multiplayer Game") and `.MP5` saves belong to a Sierra Network (SIGS) multiplayer mode; the
exe loads `SierraNW.DLL`/`SNWValidate` and has its own WinSock/UDP code (0x4BBC40-0x4BEB60). Out of scope for a
first port.

## Suggested order of work

1. **Engine API surface used by room DLLs** – find the vtable(s)/object layout passed to `Constructor`; name the
   slots; this is what ScummVM must provide.
2. Name the generic C++ machinery (container classes, string class at 0x4CD1E0/0x4CD270, exception throw helpers).
3. Decode the per-type SPK payloads: type 4 (`QFG5` header), type 5 / `.QGM` (message trees), `.RGD`
   (regions), then the graphics formats (`TRIM`, `VOX8`, 16-bit images).
4. Disassemble all room DLLs (`tools/ida.py` can be pointed at them) and name the shared engine calls.
5. Cut-scene decoding (identify the codec in the `.MOV` files; ScummVM already has a QuickTime demuxer).
