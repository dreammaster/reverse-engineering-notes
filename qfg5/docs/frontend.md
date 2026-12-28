# Startup, menus and character creation

What `QfG5.exe` does before the first room, and what the port ([src/frontend.cpp](../src/frontend.cpp)) does with it. Positions are in the
game's 640x480 screen. Graphics are SPK type 2 (HDN), labels come from message tree 160 (`DATA/Qgm/160.QGM`, a loose file).

## Order

`QGApp_Run` plays films 2 and 3 (`QG_PlayMovie`, `DATA/MOV/NN.MOV`), then `MainMenu_Run`. Film 1 is the introduction, on a menu button.
Films 4 to 6 belong to the story: a room calls `QGGame` +0x238 (film number, function to call afterwards), as Room520, Room735 and Room740
do. The port pauses the game, plays the film over it and calls the function; which film each of those rooms asks for, and when, has not been
checked by playing up to it.

## Main menu

| Graphic | What | Where |
|---------|------|-------|
| 120075 | background, 640x480 | 0,0 |
| 120074 | burning title, 31 pictures of 430x70 | 103,81 |
| 120001 | button, 152x28: plain, pointed at, pressed | x 244; Play y 236, Load 270, Introduction 304, Quit 338 |

A 63x63 button (graphic 120066) at 290,410 rolls the credits. The original also has a Multiplayer button (hidden under Load), not ported. Music is HDN
type 11: 60986, then 70000, 70173, 70158 and 70008 in turn. Sounds 60870 (pointer on a button) and 60871 (click).

## The credits (`sub_4CECE0`, src/frontcredits.cpp)

Lines rising over black, 20 pixels every 550 ms, to music 70205; when it ends, or at a click or a key, the main menu. The 426 rows are the
exe's table at `0x55ED20`, each naming up to two lines of tree 997 (`(noun,0,0,sequence)`): the first stands to the left of the middle, or in
it when it is alone, the second to the right. A sequence of 0 or less makes the first a heading in the largest lettering; a line break in either
puts the rest on the next row. Lines fade above y 44 and below 444.

A room ends the game by changing to room -2 (the credits, as after the Chief Thief ceremony in room 280) or -1 (the main menu).

## Character creation

Frame 101000 at 80,80; banner 120016; portrait box 120048; class plate 120025 with arrows 120006/120007; points box 120046 with arrows
120004/120005; buttons 120000 (Import, Cancel, Play).

Rules (`CharacterPage_OnEvent`):

- 150 points to spend. A step is 10 points. A skill at 0 costs 100 and starts at 100; only a Wizard starts with Magic, and buying it brings
  the spells of `g_startSpellsOther`. No skill goes above 400.
- A figure cannot go below the class's start (`g_classStartStats`); taking back a bought skill returns the 100.
- Health = (Strength + 2 Vitality)/3, Stamina = (Agility + Vitality)/2, Mana = (Intelligence + 2 Magic)/3.
- Play with points left asks first.
- The classes offered are Fighter, Wizard and Thief. A Paladin comes only by importing a character of an earlier game.

Then `QGApp_GiveStartingKit` hands out arms, money and spells, and `QGApp_EnterStartRoom` goes to room 420, view 0, entry 0.

## Import

The export of Quest for Glory IV (`IMPORTS/Paladin.sav` is one) is three lines: a title, the character's name and 208 characters. Those are 52
figures of four characters, two hexadecimal bytes each (hundreds and units). Each figure is stored XORed with the one before it, the first
with 0x53. Figure 46 is 208 plus the even-numbered figures below 44, figure 47 the sum of the odd ones. Figure 0 is the class (fighter,
wizard, thief, paladin); from figure 4 on, 34 figures go to the statistics and spells of the table at 0x50A5B0 as three quarters of their
value (below 50 is nothing). Then each class has least values (0x50A6E0, 0x50A810, 0x50A880, and 0x50A7C0 for magic), a paladin an Honor of
at least 345, nothing exceeds 400, and the creation page rounds up to tens. A paladin has no points to spend.

[src/import.cpp](../src/import.cpp) reads this form, from the game's `IMPORTS` folder and the current one. The sample file's two sums match;
it is the only file the reader has been tried on. The original also reads the shorter exports of the earlier games (86 characters,
`sub_4648B0`; 104, `sub_464A00`) and saved games of this one, none of which the port does.

## Autosave

Rooms call `QGApp` +0x10 where the game saves itself; the port writes `autosave.sav` then.

## The bar below the view

The view is 640x416; the strip below is graphic 121000 which holds the message box and the pack, with
the portrait (121006) and the action button (100004) on it. The port draws those three and its own figures in the middle box: health, stamina and mana, the day and time, the chosen spell and
the money. A click on the portrait shows the hero's sheet, on the action button chooses the next spell, on the pack opens the pack's list.
Where the original's other pieces (121001, 121002, 121004, 121007, 100005, 100006, 120063) go has not been traced. With a bordered view
(see Controls) the frame takes the bar's place.

## Panels

The control panel (Esc: Save Game, Restore, Quit to the menu, Controls), the hero's sheet and the list of saved games are the port's own
layout in the game's art.

### Controls

This page is laid out as the original's, which is not built in code but read from a table at 0x54A0C8: records of 23 dwords (type, flag, x, y,
..., widget pointer, graphic, ..., message tree pointer, noun), with tree 160 for the words. It has sliders for Game Difficulty (ends Easy and
Hard), Dialogue Volume, Sound Effects Volume and Music Volume (ends Off and Loud), and Cancel, Defaults and Okay. The sliders are graphic
120060 of CDN.SPK (frame 0 the track, 1 and 2 the arrows, 3 the knob), and sound 60940 is heard when a volume is changed.
`QGPrefs_SetDefaults` gives the defaults: difficulty 35, the volumes 100, Detail 50, Full Screen, Walk and no compass. The original keeps
them in `WDATA\QFG5.PRF` (the preferences are at `+0xC0` difficulty, `+0xC4..+0xCC` volumes, `+0xD0` detail, `+0xD4` screen size, 1 full,
`+0xD8` movement, 1 run, `+0xDC` compass); the port keeps all but the difficulty, which goes with the game, in `qfg5.ini` in the current folder.

The sliders are followed by three choices between two, drawn with the radio button of HDN graphic 120011:

* **Detail** (Minimum to Maximum). The original compares it with 33 (the water ripple), 50 (smoothing of the hero's path) and 66 (made when
  a view is loaded). The port has the first: at 33 or less the water does not move.
* **Screen Size** (Full Screen, Bordered Window). Bordered draws the view at 480x320 from (80, 80), the angle across it unchanged
  (`sub_461D60`), inside HDN graphic 121003, a frame with the portrait, the compass, the two buttons and the message box in it.
* **Default Movement** (Walk, Run): how a hero who is neither sneaking nor swimming goes, which running's drain on stamina follows
  (docs/hero.md).
* **Show Compass** (Yes, No). Over a full view the compass is HDN graphic 121008 at (556, 2); its needle is one of 36 sub-frames,
  `heading * 36 / 2pi` counted anticlockwise from east (`QGTalkMgr_Draw`; so the world's +y is north and its +x west). The bordered view
  always has a compass, the small one (121005), in its frame.

There is no brightness setting, although tree 160 has a label for one.

## Films

QuickTime files: Cinepak (`cvid`) pictures and `twos` (16-bit big-endian PCM) sound, decoded by [src/movie.cpp](../src/movie.cpp).
`movdump file.mov [seconds...]` writes pictures of one.
