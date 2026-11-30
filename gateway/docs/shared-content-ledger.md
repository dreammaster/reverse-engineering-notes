# Shared-content ledger

Target (user, 2026-11-30): once several games are reversed completely, merge into one codebase with a namespace per game
(`Gateway`, `Gateway2`, `Xanth`, `Shannara`, ...) plus namespaces for shared content: `Early` (text-parser generation) and `Later`
(Xanth / Shannara / Death Gate generation), with neutral utilities in `Common`.

This ledger records, per component, what was verified in which games, so the split can be made from evidence. Add a row whenever a
component is compared against another game. "Verified" means checked on real data from that game, not assumed.

| component | Gateway | Gateway II | Xanth | Shannara | verdict / namespace |
|---|---|---|---|---|---|
| Huffman string coding with phrase table (`*STR.DAT`) | verified (2026-11-30) | verified (2026-11-30) | verified (existing `Legend::MessageFile`) | same decoder reported | shared by all; block-size width differs (u16 in Gateway, u32 in the others) - `Common` or `Later`+adapter |
| Message id scheme | `(section<<10)\|index` | same | `0xF0BBIIII` | ? | **Early**: sections/index; **Later**: 0xF0BBIIII |
| Picture codec | LZ77+Huffman hybrid, per-video-mode blits | not checked | DCL | LHA -lh4- | different by generation (Early vs Later) |
| Savegame | header + 734 entity records + 261 fields + queue, verified | same mechanism (`synchronize_save` / `save_game` / `prompt_for_filename`, table driven, `_queueCount` queue) but different layout: entity table, a field table, then 5 extra fixed blobs (2026-11-30, from the disassembly; not yet decoded) | own format (xanth saved regions) | ? | per game; the *mechanism* (table driven field list) may be Early-shared |
| Transcript command (`SCRIPT`) | present | not checked | ? | ? | likely **Early** (parser games) |
| Parser / vocabulary (`VOCAB.DAT`) | documented in `file-formats.md` | not checked | none (verb menu) | none | **Early** only |
| Game logic | compiled 8086 per entity, handler table | not checked | object handlers + conversations | ? | game specific |
| Fonts (`*.FNT`), regions (`*.RGN`), sound/music | documented for Gateway | not checked | Xanth code exists (`xanth/src/legend`) | ? | to compare |

Open comparisons, in order of value: (1) Gateway II code via a flattened HOME exe + IDB and BinDiff against `gatemain.idb`, which will settle
how much of the Early engine is identical; (2) fonts and regions between Gateway and Xanth's `legend/font.cpp`, `rgn.cpp`;
(3) the savegame mechanism in Gateway II.

## Result of the first BinDiff comparison (2026-11-30)

`gatemain.idb` (3448 functions) against `homemain.idb` (2907 functions, built from the flattened HOMEMAIN.EXE, `gateway2/`): 2719 functions
matched, 397 of them with similarity >= 0.9. The overlay manager (`rtlink_thunk`) is identical code. 274 function names and 25 global names
were carried over (`gateway2/ida_scripts/names_from_gateway.tsv`, `data_names_from_gateway.tsv`); `gateway2/analysis/data_correspondence.tsv` pairs 494
Gateway II globals with their Gateway counterparts. Whole-program similarity is only 33% because the per-entity game logic differs in
every function; the engine layer (parser, text, window, memory, sound, save/undo) is the shared part.
