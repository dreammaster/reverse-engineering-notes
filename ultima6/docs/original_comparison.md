# The port compared with the original `GAME.EXE`

`u6 <dir> --original` (approximation 119) runs the programs themselves, so any state the keys reach can be set side by side with the port's. The headless flags make it a repeatable
comparison: `U6_NO_MUSIC=1 U6_SETTLE=8000 u6 u6/game --original --save <folder> --keys "..." --shot x.png` plays the original; the same folder given to `u6 u6/game --play --save <folder>`
loads what the original saved (control keys in a script are written `{^s}`: control-S is "Save game?", then `y`).

What was compared (Ultima VI, the throne room after the gypsy's character, 7-04-0161 08:24):

| What | Result |
| --- | --- |
| The saved game of the original (`OBJLIST`, `OBJBLK*`) in the port | loads; party of four, names, positions, hit points, the clock are the original's (`tests/test_dos_original_game.cpp`) |
| Map terrain and objects, the inside of the map (tiles, light, the animation of the tiles, the palette) | the same pixels (apart from the people, below) |
| The people (party and the others) in the first frames | the port shows the avatar only after the first turn and the followers only after the party has moved once: **open**, not yet traced (the saved game of the original has the followers on worktype 3 and movement flags 0x80 / 0x85, the port's own saves 1 and 0) |
| The edge of the map (the 8 pixels of the outermost tiles) | the original frays it into the frame (a stipple of the frame's colours), the port draws the whole tile: **open**, the stipple is not in the port (the drawing is in the video driver's tile call, `video_driver_call` 0x42) |
| The right panel | the original shows the party list (names, hit points) and, under the map, the row of the command icons (the mouse is installed); the port the stats page of the leader (approximation 40) |
| The mouse arrow | the original draws it (the machine has a mouse), the port only in its window |

`tests/test_dos_original_game.cpp` plays the original in all three games, saves with control-S in Ultima VI and has the port load the result.
