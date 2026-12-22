# The port compared with the original `GAME.EXE`

`u6 <dir> --original` (approximation 119) runs the programs themselves, so any state the keys reach can be set side by side with the port's. The headless flags make it a repeatable
comparison: `U6_NO_MUSIC=1 U6_SETTLE=8000 u6 u6/game --original --save <folder> --keys "..." --shot x.png` plays the original; the same folder given to `u6 u6/game --play --save <folder>`
loads what the original saved (control keys in a script are written `{^s}`: control-S is "Save game?", then `y`).

What was compared (Ultima VI, the throne room after the gypsy's character, 7-04-0161 08:24):

| What | Result |
| --- | --- |
| The saved game of the original (`OBJLIST`, `OBJBLK*`) in the port | loads; party of four, names, positions, hit points, the clock are the original's (`tests/test_dos_original_game.cpp`) |
| Map terrain and objects, the inside of the map (tiles, light, the animation of the tiles, the palette) | the same pixels (apart from the people, below) |
| The things and people on the squares | **fixed**: the port drew a square's things as it went through the squares; the original builds a chain of tiles for every square of the 11 x 11 (the pieces of a tall or wide thing go into the neighbours' chains, tiles with flags3 0x20 become the terrain, a thing put first is drawn last) and a loaded game's actors are the objects 0-255, first in the list and so on top. `MapRenderer::drawU6View` is that machinery: the party was hidden under the carpet, Lord British was hidden by his throne; both are now the original's pixels (`tests/test_dos_original_game.cpp`). What is left is time: the people's idle frames change from redraw to redraw in the original (a guard's frame was 13 in the saved game and 12 on the screen), so only still things compare |
| The edge of the map (the 8 pixels of the outermost tiles) | **fixed**: `redraw_screen` (12B12-12BC9) puts the eight frame tiles 0x1B0-0x1B7 over the ring of the 11 x 11 squares, colour 255 see-through, and copies only the inner 160 x 160 pixels; the port draws them last in `MapRenderer::composite` and no longer lets the things on the ring beyond the east and south edge spill their left / upper halves into the view (the original shows black there). The pixels of the whole ring are the original's (`tests/test_dos_original_game.cpp`) |
| The right panel | **fixed for Ultima VI**: the party list with the sky (moons, sun, hills) is the default and the original's pixels (`tests/test_dos_original_game.cpp`); **fixed for Martian Dreams and Savage Empire** too: the party lists with the pillars, pictures, names and hit points (with a poisoned and a hurt member and the psychic icons too, the stats pages and the inventory pages of both, approximations 121 and 122; the message window below y 112 is at the original's place with its prompt `Tesla>`, approximation 123; the texts of the commands are still Ultima VI's) |
| The mouse arrow | the original draws it (the machine has a mouse), the port only in its window |

What was compared (Martian Dreams after Dr. Freud's questions, in the cabin of the space bullet; Savage Empire after Intanya's questions, in the shaman's hut; both saved with control-S, then the port's screen against the original's):

| What | Result |
| --- | --- |
| The map window | **fixed**: both games show 160 x 144 pixels of the map (rows 16 to 159 of the screen); the port drew 160 x 160 from row 8, over the frame's top strip (the sky) and bottom strip (Savage Empire's ornament under the map). Now the same pixels (Martian Dreams: none different; Savage Empire: only the squares of people) |
| The idle frames of people | not a difference of the port: in Savage Empire the original shows a person in frame 8 where the saved game has 9 (the idle animation moves on between the save and the screen) |
| The sky strip (Martian Dreams: a window of a 302 x 11 picture that moves 16 pixels an hour; Savage Empire: tiles 0x160-0x17B across the top, the sun and moon moving with the clock, `draw_sky` = `sub_38E06`) | **fixed**: `Game::drawSky`; the strip is the original's pixels in both games (approximation 120) |
| The right panel and the mouse arrow | the party list is the original's pixels (approximation 121); the mouse arrow is drawn by the original only |

Compared later by walking the party (control-S before the first key, then the same keys in the original and, from the saved game, in the port; Savage Empire in the shaman's hut, Martian Dreams in the space bullet):

| What | Result |
| --- | --- |
| The positions of the leader after each step | the same in the port and the original (Savage Empire, six keys) |
| The wall tiles of the map | **fixed**: Savage Empire (`refresh_view`) and Martian Dreams (`sub_21882`) choose them by their own base tiles and tables (approximation 126); the view grid read from the original's memory equals the port's |
| The map's wall overhangs | **fixed**: both games are drawn by the routine of `draw_map_view` (approximation 125) |
| The people's facing | **fixed** for the people of both games (`sub_242E4`, `sub_27240`); the leader's frame also moves on with time in the original (the idle fidgets, now ported: `idleAnimation`, approximation 129); the other creatures of both games are still turned by Ultima VI's table |
| Followers in Martian Dreams | **fixed**: the follow routine did not put the leader into the first slot of the formation table (the original's holds the leader, read from its memory), so seated members were moved; now they stay in their chairs as in the original (positions equal after four steps) |
| Sleepers under a wide tile (the skin in the shaman's hut) | not a difference: compared pixel by pixel after the cells of the map chain were ported (`draw_map_view`), the sleeper and the skin are drawn the same; what differs is the sleeper's breathing frame (8 in the original, 9 in the saved game) and the flame of the torch |
| Control-S (all three games) | **fixed**: the original echoes the capital letter ("Save game? Y" / "N") and says nothing else (no "Yes", no "Game saved."); any other key is left waiting; Martian Dreams' message window is empty afterwards |
| Ultima VI: the combat flag (`byte_40512`, `globals[0x78]` of the saved game) | **fixed**: a game saved in a fight loads in it (the new game's saved state is one: the first Combat key says "Break off combat!", Rest says "Not while in Combat!"); checked by saving out of combat and loading in a fresh original ("Begin combat!") |
| Ultima VI: "Attack with sword-" (no article), the flickering ankh of the text cursor (glyphs 5, 6, 7 of the font) | **fixed** (the cursor's order is pseudo-random, APPROX 123) |
| Ultima VI: keys the original answers with "what?" (the letters that are no command, in the running original) | **fixed** (E F H J K N O P Q S V W X Y Z; the port keeps I for the inventory, which the original does not know) |
| Ultima VI: Look and Attack at the cursor (Escape/Space hide the cross, other keys answer "what?", the command's own key = Enter), Get/Use/Move/Talk ignore Escape and Space; looking at a member says "Thou dost see Paul" (no article); Attack names the target on the line ("Attack with sword-pass.") | **fixed** (compared with the running original) |
| Ultima VI: Drop-: the cross moves over the member's page by a grid that starts on the first place of the pack (doll, pack, name and buttons rows), Enter or D takes what lies there ("Drop-nothing" from an empty place), other keys "Drop-what?"; "Location:" answers "Not possible" to Escape-then-a-key and to other keys; the names have no article ("Drop-Orb of the Moons") | **fixed** (every sequence compared with the running original) |
| Ultima VI: Get, Use and Move act at once on a direction (diagonals too), Enter and the own key are the member's square, a digit that member's; Talk waits at a cross like Look and names its target ("Talk-Shamino", "Talk-nothing!"); "Use-carpet", "Move-Shamino"; a blank line between "Get-a carpet" and "Not possible" | **fixed** (compared with the running original) |
| Ultima VI: after Drop (and after "Drop-what?") the original leaves the member's page in the right panel; the page has the drawn figure, "E:" and "I:" before the weights and a row of buttons | open: the port goes back to the party list and draws none of the three |
| The keys of the cursor of Look, Get, Talk and Attack, and of the prompt (Savage Empire and Martian Dreams, run in both) | **fixed**: the command's own key (L for Look) and Enter choose, a digit chooses the party member of that number, Escape and the space bar take the cross away (the command goes on waiting) and then every other key gives up with "what?", and so does any other key (letters, punctuation, Tab); at the prompt Enter, punctuation and the digits that are no member's number answer "what?" (`sub_17811` of Savage Empire; `tests/test_se_cursor_keys.cpp`) |
| The message window of Martian Dreams | **fixed**: its text fills from the bottom (a window with few lines has the empty space above), Savage Empire's from the top |
| Ultima VI: the leader's walk from the first room (random walks of 30 keys, five seeds, after the saved game of the new character) | the leader's positions and the direction of its frame are equal in all 150 steps; the phase of the frame differs in about 60% of the steps, which is what the random idle fidget of `animate_tiles` (1 in 31 per redraw, about 24 redraws in the 3 seconds that wait for a step) gives, not the turning routine; the followers are not comparable there (the party starts inside a battle: the members fight on their own) |

`tests/test_dos_original_game.cpp` plays the original in all three games, saves with control-S in Ultima VI and has the port load the result.
