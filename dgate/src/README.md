# Death Gate - the engine

A readable C++11 implementation of Legend Entertainment's *Death Gate* (1994), after the plan in `../docs/engine_plan.md`. The rules are those of
`../../xanth/src/README.md`: C++11 at most, no exceptions, no RTTI, platform code isolated, **no game data and no game text in the repository**, everything
checked against the original program.

## Layout

```
common/      types, byte streams, file lookup      copied from shannara/src at commit 770cda73, unchanged
legend/      messages, pictures, fonts, regions, surface, drawing, text window, FLIC, Q video, XMIDI      likewise
dgate/       the game; so far datafiles: music, object names, voices, container of the SVGA videos
tools/       export: writes text, pictures, sounds and tunes out for looking at them
tests/       ctest tests
docs/        milestones.md: what is done, and how it was checked
```

The shared code is a copy because `shannara/` is worked on elsewhere. Changes to it are listed here, so that the copies can be merged later: none yet.

## Build and test

```
cmake -S dgate/src -B temp/dgate/build -G Ninja
cmake --build temp/dgate/build
ctest --test-dir temp/dgate/build -j4
```

Tests that need the game's files look for them in `dgate/game` (`-DDGATE_GAME=<folder with DGATE and DGATEVGA>`) and are skipped if they aren't there.

`temp/dgate/build/export <game folder> pic 19 17 dgate/game_out/room472.bmp` and the like: see the top of `tools/export.cpp`. Keep the output in `game_out`, which
git ignores.
