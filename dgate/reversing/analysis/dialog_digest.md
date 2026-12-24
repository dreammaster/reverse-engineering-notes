# The conversations

All 160 menus with their 919 lines and 1,147 pieces of text, extracted by `scripts/digest_dialogs.py` (a few seconds, after `digest_handlers.py`):

| File | Content |
|---|---|
| `dialog_digest.txt` | per menu, for reading |
| `dialog_lines.tsv` | one row per line: offered at first or not, message, voice line, what switches it on and off, effects, the texts that follow, where it leads |
| `dialog_texts.tsv` | one row per piece of text: message, what comes next, where it is used |
| `dialog_scenes.tsv` | where the game starts a conversation, with which picture and under which conditions |

The tables behind this are described in `object_model.md`, "Conversations".

## How a conversation runs

`play_scene?(id, picture)` goes from id to id until it finds 0xFFFF:

- **Below 0x8000**, a text: it is shown and spoken, then its `next` follows. The voice line is the text's own number if there is one,
  unless a function that chooses the text sets another one.
- **From 0x8000**, a menu: the lines that are switched on are offered. The chosen one is spoken, then the menu's function is called with
  (menu, line), then the line's `next` follows. What the function returns isn't used.

The only condition for a line is its switch, bit 0 of a byte in `dialog_item_flags`, which is in the savegame. Everything else (having an object,
having been told something) works by switching lines on and off when it happens. 194 lines are off at first.

## How to read `dialog_digest.txt`

    == 0x8003    ; dlgfn_004                  menu, and its function
    in     objh_016 (17:Limbeck); pic(80:109) who starts conversations that get here; picture
    from   scene 1, 0x8002.4                  what leads directly here: a start with that id, or line 4 of menu 0x8002
    line 1
        says   msg(0:27) voice 2048
        does   0x8010.1 off                   line 1 of menu 0x8010 is no longer offered
        then   29 msg(0:58), 0x8006           text 29, then menu 0x8006
        off by 0x8006.6 if ...                other places that switch this line

- `(off at first)`: only offered once something under `on by` has happened.
- `literal(0x80a4c)` is a text in the program itself, at that address of the SVGA build; those aren't in `DGATESTR.DAT`.
- `A if x / B if y`: a function (`dlgtext_NN`) chooses. Where it does something else as well, that stands in the same list.
- `new X`: the handler has changed X before this test, the condition is about the changed value; `old X` is the value before the change.
- Everything else as in `handler_digest.md`. Conditions in the tables are joined with `and`; several rows or entries for the same thing are alternatives.

## Findings

- 200 lines are switched on by something, 650 are switched off, mostly by being chosen. 88 are switched from outside of conversations,
  by handlers and timed events.
- Line 0x8081.0 is never offered: it is off and nothing switches it on. Nothing leads to the texts 176, 586, 1018 and 1065.
- Texts and menus have switches too, but all are on, and `dialog_set_flag` is only ever called for lines.
- The conversation tables are the same in the VGA build, only at other addresses.
- 32 texts exist only in the program, not in `DGATESTR.DAT`; a translation would have to look there as well.

## How far to trust it

`verify_dialogs.py` compares the tables with the machine code, in the emulator of `verify_digest.py` (under a minute):

- **Effects**: the function of every menu, for every line and random states of all switches: 1,692 cases agree, none differ.
- **Texts chosen by functions**: 392 cases agree, none differ.
- **Conditions of handlers and events** that start conversations or switch lines, evaluated as they are written in the tables: 5,363 cases agree, none differ;
  289 couldn't be compared. 252 of the 259 actions were seen happening. The other 7 (`event_05`, `event_06`, `event_11`, `objh_164`, `objh_229` twice, `objh_359`)
  weren't provoked, as they wait for a key or depend on lists or counters.
- **`play_scene?` itself** was only read for this. Since then it has been run in the emulator against the engine (`src/docs/milestones.md`, 3); the order described
  above holds. The tables haven't been compared with the running game.
