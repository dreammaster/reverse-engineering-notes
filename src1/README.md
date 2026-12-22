# Book I, Chapter 1 reimplementation

C++ reimplementation of Chapter 1, intended to be ported to ScummVM once
complete and validated. Chapter 1 uses a different engine from Chapters 2/3
(see [`docs1/README.md`](../docs1/README.md)), so it lives here rather than in
[`src23/`](../src23) (which is C).

Each original executable is its own namespace under `Yendor1` (`Yendor1::Sw`,
`Yendor1::Prog0` � `Yendor1::Prog18`), alongside the shared `Yendor1::Vid`,
`Yendor1::Data` and `Yendor1::Shared` layers. Programs never depend on each
other's namespaces. See [`docs1/strategy.md`](../docs1/strategy.md).

## Playing it

    cmake -S src1 -B src1/build -G Ninja && cmake --build src1/build
    src1/build/tools/sdl_yendor1 yendor1/game src1/fonts [saveDir] [scale]

`sdl_yendor1` runs SW.EXE's shell and every program on the SDL2 backend (hand ports where they exist, otherwise the translations in
`gen/`); the party files live in `saveDir` (created from the game directory's CURRGAME and SAVEGAME.A on the first run). The original
game files and the fonts (`tools/fon2raw.py`) are not part of the repository. Not every program has been checked in play against the
original yet (see docs1/overview.md): PROG4 and its children, the conversations, the casino and the cutscenes have.

Closing the window stops at once (nothing further is written to the party files). With more than one `SAVEGAME.x` in `saveDir` a new
game starts with the original's text chooser. The keypad works as the cursor keys with NumLock off, and Shift-Tab steps backwards.
