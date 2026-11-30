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
| Savegame | header + 734 entity records + 261 fields + queue, verified | not checked (HOME tables to dump) | own format (xanth saved regions) | ? | per game; the *mechanism* (table driven field list) may be Early-shared |
| Transcript command (`SCRIPT`) | present | not checked | ? | ? | likely **Early** (parser games) |
| Parser / vocabulary (`VOCAB.DAT`) | documented in `file-formats.md` | not checked | none (verb menu) | none | **Early** only |
| Game logic | compiled 8086 per entity, handler table | not checked | object handlers + conversations | ? | game specific |
| Fonts (`*.FNT`), regions (`*.RGN`), sound/music | documented for Gateway | not checked | Xanth code exists (`xanth/src/legend`) | ? | to compare |

Open comparisons, in order of value: (1) Gateway II code via a flattened HOME exe + IDB and BinDiff against `gatemain.idb`, which will settle
how much of the Early engine is identical; (2) fonts and regions between Gateway and Xanth's `legend/font.cpp`, `rgn.cpp`;
(3) the savegame mechanism in Gateway II.
