# Startup, menus and character creation

What `QfG5.exe` does before the first room, and what the port ([src/frontend.cpp](../src/frontend.cpp)) does with it. Positions are in the
game's 640x480 screen. Graphics are SPK type 2 (HDN), labels come from message tree 160 (`DATA/Qgm/160.QGM`, a loose file).

## Order

`QGApp_Run` plays films 2 and 3 (`QG_PlayMovie`, `DATA/MOV/NN.MOV`), then `MainMenu_Run`. Film 1 is the introduction, on a menu button.
Films 4 to 6 belong to the story; where the game plays them has not been traced.

## Main menu

| Graphic | What | Where |
|---------|------|-------|
| 120075 | background, 640x480 | 0,0 |
| 120074 | burning title, 31 pictures of 430x70 | 103,81 |
| 120001 | button, 152x28: plain, pointed at, pressed | x 244; Play y 236, Load 270, Introduction 304, Quit 338 |

The original also has a Multiplayer button (hidden under Load) and a 63x63 button (graphic 120066) at 290,410, neither ported. Music is HDN
type 11: 60986, then 70000, 70173, 70158 and 70008 in turn. Sounds 60870 (pointer on a button) and 60871 (click).

## Character creation

Frame 101000 at 80,80; banner 120016; portrait box 120048; class plate 120025 with arrows 120006/120007; points box 120046 with arrows
120004/120005; buttons 120000 (Import, Cancel, Play).

Rules (`CharacterPage_OnEvent`):

- 150 points to spend. A step is 10 points. A skill at 0 costs 100 and starts at 100; only a Wizard starts with Magic, and buying it brings
  the spells of `g_startSpellsOther`. No skill goes above 400.
- A figure cannot go below the class's start (`g_classStartStats`); taking back a bought skill returns the 100.
- Health = (Strength + 2 Vitality)/3, Stamina = (Agility + Vitality)/2, Mana = (Intelligence + 2 Magic)/3.
- Play with points left asks first.
- The classes offered are Fighter, Wizard and Thief. A Paladin comes only by importing a character of Quest for Glory IV (not ported).

Then `QGApp_GiveStartingKit` hands out arms, money and spells, and `QGApp_EnterStartRoom` goes to room 420, view 0, entry 0.

## The bar below the view

The view is 640x416; the strip below is graphic 121000 which holds the message box and the pack, with
the portrait (121006) and the action button (100004) on it. The port draws those three and its own figures in the middle box: health, stamina and mana, the day and time, the chosen spell and
the money. A click on the portrait shows the hero's sheet, on the action button chooses the next spell, on the pack opens the pack's list.
Where the original's other pieces (121003, 121004, 121007, 121008, 100005, 100006, 120063) go has not been traced.

## Panels

The control panel (Esc: Save Game, Restore, Quit to the menu, Game Difficulty), the hero's sheet and the list of saved games are the port's
own layout in the game's art. The original's control panel also has volumes and brightness, which the port does not have.

## Films

QuickTime files: Cinepak (`cvid`) pictures and `twos` (16-bit big-endian PCM) sound, decoded by [src/movie.cpp](../src/movie.cpp).
`movdump file.mov [seconds...]` writes pictures of one.
