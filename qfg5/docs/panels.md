# Pages that rooms open

A few `QGGame` slots open a page of the engine's own over the game. The port describes each as a `RoomPanel` (src/roompanel.h: a title, lines
of text, a number to type, buttons), filled by `RoomEngine` (src/roompanels.cpp) and drawn by the front end on the original's background
(HDN graphic 120044). What the buttons do is the original's; where things lie on the page is the port's.

## The bank (`QGGame` +0x25C, `sub_401BF0`, room 340)

Arguments: a room function called when the page is left, the room's tree (340) and the tree of the labels (345, lines `22/8/n`).

* Money moves between the purse (item 0x18B47) and the account (`game+0x560`). The amount is typed, or stepped by a tenth of the most that
  can be moved; it starts on Deposit when the purse holds more than the account.
* **The King's Rite** takes the 1,000 drachma entry fee of the Rites of Rulership: from the purse if it holds that much, else from the
  account first. It sets story flag 390 (`game+0xC0` bit 6) and the banker congratulates the hero (`1/8/32` of the room's tree).

## The news board (`QGGame` +0x24C, `sub_40B620`, room 220, noun 2)

Tree 227, in four sections. Line `1/8/(5+s)` names section `s`, `1/8/(40+s)/n` is the headline of its story `n` and `1/8/(9+s)/n` the story
itself (its first line the headline again): the Rites of Rulership (9), the islands (10), Silmaria (11) and the Rites' current events (12).
Which stories have happened is a matter of story flags (`sub_4095D0`); the board shows each section's latest, and reading one can step back
and forth among those that happened.

Under a current event the contestants' standings follow (`sub_40AB10`), made of lines `1/8/20..36` (their names, "tied", "winner of this
Rite"), with the hero's name put in: a starting order set by how the Rite of Freedom and Conquest went, then each later Rite's winner moving
up a place (flags of `game+0xC0`; Gort's disqualification is flag `game+0xC4` bit 22).

## The bulletin board (`QGGame` +0x260, `sub_4143D0`, room 380, noun 23)

The same kind of board for the notices of tree 387, again in four sections (`6/8/9..12` name them, `6/8/8` the board): Help Wanted, Potion
Ingredients Needed, the Wanted posters and Announcements. The notices are `2/8/(1..4)/n` and their headlines `2/8/(20..23)/n`; which are up
follows from story flags (`sub_413040`). A few notices are only put up in the multiplayer game, which the port does not have.

## The Science Academy (room 400, tree 405)

* **Posters** (+0x26C `(which)`, `sub_40CBB0`, noun 20): a pizza and its parts, lines `41/8/75..86`.
* **Aptitude test** (+0x274, `sub_40D760`, nouns 22 and 25): five multiple-choice questions, question `n/29/c` and answers `n/8/3..6`, the
  right one always condition 3. The first test's questions go by the hero's trade, two more tests follow a failure, and a third failure ends
  it. Passing uses skill 349 and picks one of five passwords (`game+0x570` the line holding the word, `+0x572` the line that tells it).
* **Access panel** (+0x270 `(done)`, `sub_40F330`): a telephone pad of letters. Any keys whose letters spell the word are taken, and
  `done(1)` or `done(0)` is called. Without a passed test the word is "@", which cannot be typed.

## Pages not ported yet

| Slot | Rooms | What it is |
|---|---|---|
| +0x254 | 250, 720 | a page of trees 199 and 257 (`sub_4050D0`) |
| +0x258 | 280 | the Thieves' Guild's Chief Thief contest (`sub_4110F0`): the rivals' takings are simulated day by day (`sub_40FEB0`), and it sets flags |
| +0x264, +0x268 | 390 | two pages of tree 390 (`sub_40BE80`, `sub_40C7F0`) |
| +0x278 | 420, 470 | `sub_41A9A0` |
| +0x27C | most rooms | the help screens of tree 162 (`sub_412960`) |
| +0x280 | 240, 280, 470 | the list of deeds done and to do, with the scores, tree 161 (`sub_40E970`) |
