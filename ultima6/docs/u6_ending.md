# Ultima VI — the ending (`END.EXE`)

`GAME.EXE` starts the ending with `start_ending` (`116CE`): it works out how long the game has been played — the current game date
(`game_day` `4049E` 1-28, `game_month` `4049F` 1-13, `game_year` `404A0`; they are bytes `+0x1BF5`, `+0x1BF6` and the word `+0x1BF7` of
the `objlist` globals) minus the date a new game starts on (**day 4, month 7, year 161**), borrowing 28 days or 13 months where a
field goes negative — formats years, months and days as decimal strings and `execl`s `END.EXE` with them.

`END.EXE` (`u6/u6_end`) therefore insists on `argc == 5` in `_main`: `argv[1]` is the hardware configuration string `GAME.EXE`'s `make_config_string`
(`1166B`) builds from the current settings (a video-mode letter, `M` or `K` for mouse or keyboard, a sound-device letter and, for
devices that have them, three digits of port/IRQ — the same information `CONFIG.U6` holds), and `argv[2..4]` are the years, months and days,
read with `_atol`. It reads `CONFIG.U6`, loads the video driver and `U6.SET`, the pictures of
`END.*` (`END.SHP` here: 13 full-screen shapes, see `u6_graphics.md`) and the music (`MIDI.DAT`, `END.M`), seeds the generator with the time,
and plays the scenes: the text pages (`show_ending_text` `10BFA`, which includes the scene where the Avatar hands Lord British the lens) and
the closing credits screen, in which the time played is spelled out in words (`number_to_words`, `12D1C`, "twenty-eight", ...).
It then waits for a key and exits.

Dates and the clock are the same in all three games' save files only in layout terms; the day/month/year fields start at `+0x1BF5`
of the Ultima VI `objlist`.

Not analysed: the scene scripting (palette fades, the animations between pages), which is presentation code driven through the graphics
driver like the introduction.

## Implementation (src/ultima6/ending.*)

`Ending` shows the 11 text pages of END.EXE (`ending_text.inc`, file offsets 35179-37202) over END.SHP pictures (7 chamber, 3 red gate, 8 characters, 9 close-up,
2 Codex, 10 parchment strip) with the ENDPAL.LBM palette (CMAP >> 2), then the congratulations with the time played in words (`number_to_words`). It starts from
the Vortex Cube in the inventory (Enter) when the Codex and both lenses are in place, or alone with `u6 <dir> --ending`. Scene choices are guesses: approximations 49-50.

## Running END.EXE itself

The stand-alone game runs `END.EXE` unchanged on the emulated PC (`DosEnding`, see `u6_intro.md`): the command tail is the `CONFIG.U6` string, then the years, months and days
played; the program draws the portal, the chamber, the parchment pages and the credits with the time in words through its own video driver code, and plays `BRIT.M` through `U6ADLIB.DRV`.
`u6 <dir> --ending` plays it for one year, two months and three days; `U6_OWN_MENU=1` brings the hand-made `Ending` back.
