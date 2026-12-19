# The port compared with the original `GAME.EXE`

`u6 <dir> --original` (approximation 119) runs the programs themselves, so any state the keys reach can be set side by side with the port's. The headless flags make it a repeatable
comparison: `U6_NO_MUSIC=1 U6_SETTLE=8000 u6 u6/game --original --save <folder> --keys "..." --shot x.png` plays the original; the same folder given to `u6 u6/game --play --save <folder>`
loads what the original saved (control keys in a script are written `{^s}`: control-S is "Save game?", then `y`).

What was compared (Ultima VI, the throne room after the gypsy's character, 7-04-0161 08:24):

| What | Result |
| --- | --- |
| The saved game of the original (`OBJLIST`, `OBJBLK*`) in the port | loads; party of four, names, positions, hit points, the clock are the original's (`tests/test_dos_original_game.cpp`) |
| Map terrain and objects, the inside of the map (tiles, light, the animation of the tiles, the palette) | the same pixels (apart from the people, below) |
| The people on their squares | **fixed**: a loaded game's people were put under what lay on their square (the carpet hid the party until it moved); the original's actors are the objects 0-255, put on their squares last and so on top, now the same in `World::load` (`tests/test_dos_original_game.cpp`). What is left: the frame an actor shows (the original's drawn frame comes from the direction and the walking step, the port shows the saved one) |
| The edge of the map (the 8 pixels of the outermost tiles) | **fixed**: `redraw_screen` (12B12-12BC9) puts the eight frame tiles 0x1B0-0x1B7 over the ring of the 11 x 11 squares, colour 255 see-through, and copies only the inner 160 x 160 pixels; the port draws them last in `MapRenderer::composite` and no longer lets the things on the ring beyond the east and south edge spill their left / upper halves into the view (the original shows black there). The pixels of the whole ring are the original's (`tests/test_dos_original_game.cpp`) |
| The right panel | the original shows the party list (names, hit points) and, under the map, the row of the command icons (the mouse is installed); the port the stats page of the leader (approximation 40) |
| The mouse arrow | the original draws it (the machine has a mouse), the port only in its window |

`tests/test_dos_original_game.cpp` plays the original in all three games, saves with control-S in Ultima VI and has the port load the result.
