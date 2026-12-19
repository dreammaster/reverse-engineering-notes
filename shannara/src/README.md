# Shannara - standalone source

A readable, hand-written C++11 implementation of Legend Entertainment's *Shannara* (1995, CD version), following the same rules and layout as
`../../xanth/src` (read its README): C++11 at most, no exceptions/RTTI, platform code isolated, **no game data and no game text in the repository**
(engine text from the exe is the exception decided for Xanth; apply the same rule here only after asking), verified against the original code.

Where this differs from Xanth:

* The exe is a 32-bit DOS/4GW (Watcom) program, not a 16-bit RTLink one. The oracle is therefore not a lifted 16-bit host but the **statically recompiled
  whole game** (`../port/`, `shannara_win.exe`, `full_tool.exe`) and the unicorn oracle (`../reversing/scripts/retail_game.py`). `../port/` stays as the
  reference/oracle; this folder is the readable engine.
* Pictures are raw 8 bpp (+ XOR sprites), strings are Huffman + phrase dictionary (`SHANSTR.DAT`), music is XMIDI, cutscenes are `.Q` and `.FLC` video,
  voices are MP3. Format readers exist in `../port/src` (C++17, differentially tested) and are being brought down to C++11 here.
* Combat exists only in Shannara.

## Layout

```
common/      types, byte streams, file lookup           (copied from xanth/src/common)
legend/      Later-engine shared code: PIC container (raw pixels, `compressed=false`; DCL kept for the Xanth-compatible path), font, regions, surface, draw, text window   (copied from xanth/src/legend, formats verified for Shannara too)
shannara/    the game: data files, game state + savegame, object world, print_obj; tables/ = initial values generated from the exe by tools/gen_tables.py
docs/        milestones.md
tests/       ctest tests
```

Shared code is **copied, not moved**: `xanth/` is worked on elsewhere. When both games are finished it is merged into one `later/` tree.
