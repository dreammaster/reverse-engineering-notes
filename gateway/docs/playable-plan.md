# Plan: a playable C++ Gateway (and Gateway II)

Refocus (2026-11-30): the first goal is source that can *play* the games, even
if parts of the compiled game logic stay unidentified. Names and complete
identification come second; more implemented code should make the remaining
tables easier to understand.

## Status

* Done: scripted-input oracle (`oracle/`): the original runs under a patched
  DOSBox fed from a text file of commands, and its own `SCRIPT` transcript
  records the output as text. Verified with look / open drawer / take card /
  inventory / quit. See `oracle/README.md`.
* Done: Gateway II string file decoded (`HOMESTR.DAT`, section entries are
  6 bytes: u16 count + u32 size; Gateway uses 4 bytes: u16 count + u16 size).
  Same engine messages exist in both games under different ids, which lets
  functions and tables be matched across the games.
* Walkthroughs found: WalkthroughKing has prose walkthroughs for both games
  (`walkthroughking.com/text/gateway.aspx`, `.../gateway2.aspx`) and the hint
  book is on disk (`game/HINTBOOK.TXT`). They are prose, not command lists, so
  command scripts have to be written from them and checked against the
  oracle transcript. A random-command fuzz comparison (as done for Xanth) needs
  no walkthrough at all.

## Approach (same shape as the Xanth work)

1. Oracle: original game under DOSBox with scripted keys (done). Savegames
   (SAVE/RESTORE commands) can be driven from the key script, so a test can
   start from a milestone save instead of replaying from the start.
2. Hand-written engine core in `gateway/src` (C++11, platform code isolated, no
   game data or text in the repository): resource files (GATESTR.DAT string
   decoder, OBJECT.DAT, VOCAB.DAT, pictures, fonts), parser and vocabulary,
   text window and paging, SCRIPT transcript, save/restore with the original
   `SaveField` layout (so original saves load, and a milestone saved by the
   original can seed a test).
3. Game logic: 734 entities with compiled 8086 handlers. Reuse the Xanth
   pipeline idea: lift/decompile the handlers from the IDB listing to C++
   (structured decompiler), run them against an engine API, and compare against
   the oracle transcripts command by command. Unidentified data tables stay as
   raw arrays until their use shows up in decompiled code.
4. Text-only front end first (the game has a full-screen text mode on F4, so
   the transcript is the whole observable output); graphics later.
5. Gateway II: same engine, earlier version. Decode HOMEMAIN with
   `c:\dev\tools\rtlink_decode`, build an IDB, BinDiff against `gatemain.idb`
   and use identical message text to name shared functions and tables.

## Next steps

* Savegame format and the engine core (string decoder first, since every
  other layer prints through it).
* Convert the walkthrough prose into command scripts, one chapter at a time,
  recording oracle transcripts as golden files (kept outside the repository if
  they contain game text).
* Gateway II IDB and function matching.
