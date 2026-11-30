# gateway/src - playable C++ Gateway

Rules: C++11 at most, no exceptions, no RTTI, platform code isolated, no game data or game text in the repository, verified against the original
(see `../oracle/README.md` and `../docs/playable-plan.md`).

## Two engine generations

Legend's games came from two clearly separate engines, and shared code should be filed under the generation it belongs to:

| generation | games | interface |
|---|---|---|
| **Early** | Spellcasting 101/201/301, Timequest, Gateway, Gateway II, Eric the Unready | text parser plus a graphics window (menus/buttons are only a front end for the parser) |
| **Later** | Companions of Xanth, Shannara, Death Gate (Superhero League of Hoboken) | picture view driven by verb menu and clicking, no parser |

Where the code lives:

| location | generation | status |
|---|---|---|
| `xanth/src/common` | neutral (files, streams, basic types) | shared by everyone; owned by the Xanth work, **do not change incompatibly** |
| `xanth/src/legend` | **Later** (DCL pictures, Xanth/Shannara resource formats, text window ...) | owned by the Xanth work, read-only from Gateway |
| `gateway/src/early` | **Early** shared code (candidates for Spellcasting, Timequest, Eric) | this directory; may move to a top-level Early library later |
| `gateway/src/gateway` | Gateway only (savegame entity/field tables, entity logic) | |

Differences already found between the generations (evidence for the split):

* Message files: both use the same Huffman string coding with a phrase table, so the decoder is shared (`Legend::MessageFile`). Early ids are
  `(section << 10) | index` (Gateway: u16 section sizes; Gateway II: u32, the same as the Later games), Later ids are `0xF0BBIIII`.
* Pictures: Gateway uses an LZ77+Huffman hybrid with per-video-mode blits (`docs/file-formats.md`), the Later games use DCL / LHA `-lh4-` pictures.
* Game logic: Early games are compiled 8086 code per entity reached through a handler table; the Later games differ (Xanth: object handlers plus
  conversation tables).
* Gateway II sits between the two on the file-format side (u32 section sizes) and is the earlier Early-engine build on the code side.

Anything not yet checked against a second game is generation-specific by default: put it under `early/` or `gateway/`, not in shared code.
