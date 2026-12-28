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

## The Chief Thief contest (+0x258, `sub_4110F0`, room 280, src/roomcontest.cpp)

A betting game of the Thieves' Guild against five thieves, one turn a day. The words are lines `20/8/n` of tree 285, the rivals' initials come from
tree 199 (nouns 21, 9, 20, 38, 39), and the widgets stand where the exe's table at 0x551010 puts them.

* **Joining** costs a fee of 200 plus a fifth of the pot, paid in cash, and is skill 143 (which flags it).
* **A turn** is a call (the least bet) or a raise (arrows in steps of 10, or typed digits); either adds the whole bet to the pot. **Fold** drops
  out (flag 173); the hero may join again for a new fee.
* **The rivals** move when the page is next opened, once for each day since (`sub_40FEB0`): who moves goes by the day of a week of seven, the
  first of which puts the bet back to 50. A raise of more than 50 by the hero is answered by some with 80 to 400 more, or up to 800.
* **Dropping out** goes by the pot and by the hero's last bet: past 3000 (or a bet over 300) and 6000 (600) one goes each, story flags keep two
  others away, and past 10000 all go and flag 170 is set, which the rooms act on (room 240).

Help opens help screen 4 (below). Which rivals have folded is
not saved, as in the original.

## Deeds and scores (+0x280 `(done)`, `sub_40E970`, rooms 240, 280 and 470, src/roomdeeds.cpp)

The page of tree 161: the Experience (`+0x3A8`) and Puzzle Points (`+0x3A0`), their total and the highest total there has been. **Deeds** lists
what has been done, and after the end of the game (flag 142) **To Do** what has not. The deeds are the entries of the table of points
(`g_skillTable`, src/hero_skills.inc) open to the hero's trade; the last word of each is the line `1/8/n` that names it.

`done` is called, with the total, when the page is put away. A page opened with one ends a game: the original keeps the high score then, in
`Fizbang5.qfg`, and asks whether to save the character for another game. The port keeps it in `highscore.txt` and does not ask, as it writes no
characters. The port has two arrows where the original has a scroll bar, and no multiplayer scores.

## Help screens (+0x27C `(which)`, `sub_412960`, src/roomhelp.cpp)

Screen 0 is the on-line manual (the control panel's Manual button); 1 to 3 are the rules of the games of chance (tree 257) and 4 those of the
Chief Thief contest (tree 285, its Help button). Each is an outline: a line lists the voice file names of the lines under it, and a file name
gives a line's tree key (`Atttnnvv.ccs`, base 36). The page shows thirteen rows from the topic scrolled to, each indented by its depth; a click
on a topic shows what is right under it, or hides all of it. The manual first shows only its headings (`g_helpContents`, 0x5537A0) and has
**Search**, which opens the outline down to the next line holding what is typed, minding case. Its table of keys (tree 163) has two further
columns, outlines of the same shape walked alongside (lines `1/8/24` and `1/8/26`).

The port has arrows where the original has a scroll bar, and no hint that appears over a closed topic.

## The box of the Wizard's Whirl (+0x278 `(done)`, `sub_41A9A0`, rooms 420 and 470)

Five pairs of lips turning on the walls of a box (graphics 143000 to 143005). The page does no more than that: a click in the box outside them
gets the player's "Drat." (tree 420, line `1/8/68`), one on them nothing, and Done puts it away. No play is worked out in the exe.

## The notice at the foot of Science Island (+0x264 `() -> usual`, `sub_40BE80`, room 390)

Graphic 120071 with a title and a text from tree 390 (noun 26, verb 8) and Done. While one of the Rites is under way it is one notice from
half past six to six (60/11) and another by night (68/12); otherwise it goes by three story flags and then the day (up to 33, up to 67, later).
The answer tells the room whether it is business as usual.

## The Academy of Science's quiz (+0x268 `(react) -> resume`, `sub_40C7F0`, room 390)

Tree 390. Question nouns 49 to 55, 70 and 71 in that order: node `(noun,0,25)` lists what is asked, which lists the node of the choices, and
`(noun,0,54)` lists the reply to each choice in the same order. The right choice is always condition 21. A right answer counts one (sound
0xEE3D), a wrong one takes one back (0xEE3C); five pass, the third wrong one fails. After each reply the page goes away, the room's `react(state)`
plays (0 right, 1 wrong, 2 passed, 3 failed) and ends by calling `resume`, which brings the page back. Passing sets `0x10000000` of the flags
at +0xB4. Leaving calls `react(2)` when passed, else `react(3)`.

## Message boxes (+0x150 `(text, button, button, button, fn, arg)`, `sub_481C40`)

The rooms' questions and notices: graphic 120042 at (150,150) over whatever is open, with up to three buttons at x 376, 276 and 176, y 274. The
object returned keeps which was pressed at +0x4C0 (1, 2 or 3 in that order; 0 after Escape; Enter is the first), and `fn(object + 0x40, arg)` is
called. The engine's own pages use the same box.

## The arena's tote board (+0x254, `sub_4050D0`, room 250, src/roomarena.cpp)

Tree 257 has the words and tree 199 the names. Thirty matches in six weeks of five (table at 0x53FC38: two fighters with their strengths, the
opening odds, and for five matches a second pair of odds): the week's champion against a challenger on each of four days and against whoever
challenges (the hero, for 100 drachmas) on the fifth; matches 25 to 29 are the contest of champions, which the room offers after day 25 (500
drachmas, story flag 106, the day kept at game+0x2F0). Flags 102, 103, 104, 100 and 101 say that the challenge of weeks 1 to 5 was taken up.

* Kept in the game object, one int for each match: tallies of the two sides (+0x110, +0x188), the bet (+0x200; negative on the second
  fighter), and the result (+0x278: 2 or -2 fought but not yet seen, 1 or -1 seen). Results between others are drawn at random, weighted by
  strength, when the board is first looked at. The odds drift by random bets of 90 when the day has changed or two hours have gone.
* Opening the board reveals the results of days gone by and pays: a winning bet returns `(x+y)/x` of itself, x:y being nine tenths of the pool
  less the loser's share over that share, both brought to small numbers. A challenge of the hero's not fought on its day is forfeit.
* A bet is up to 1000 and cannot be lowered. Books close at eight in the evening for the day's match. Betting on the other side of one's own
  fight sets flag 514 and costs 100 points; betting on oneself exercises skill 0x254.
* Paying takes the purse (leaving at least 50), else the bank, else both.
* The results of the hero's own fights are written into the same words by the arena room (720).

As the original has it: the odds on the betting page go by the row instead of the match, so after the first week they are those of the first
week's matches; a lost bet on the second fighter is reported as a negative sum; in the contest only the first day's absence is marked; after
closing time on the fifth day the question is taken away rather than the button.

**Typing the amount** (`QGArenaBet_Typing`, 0x405410): digits and rub-out work at a caret, which left and right move; up and down change the amount
by 10. The port marks the caret with `_` when it is not at the end.

**Hints.** The pictures and buttons of the board, the bet and the Chief Thief contest have a line of their tree that shows when the mouse rests on
them (the widgets' third text, +0x40; `QGArena_SetTooltip` changes it, for the last day's challenger and a forfeited match). The port puts the box
below what it belongs to, after 250 ms; the arena's lines are 1/8/45 to 62 and 146 to 159 of tree 257, the contest's 20/8/54 to 66 of tree 285.
