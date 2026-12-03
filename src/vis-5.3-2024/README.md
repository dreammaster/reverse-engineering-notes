# Engine 5.3, build 1238 (builds of 2024 and 2025)

| | |
|---|---|
| Engine release | 5.3 (5.3.2 for Nine Noir Lives, 5.3.5 for Dude, Where Is My Beer?) |
| Build number | 1238 (0x4D6) for 5.3; 1243 for 5.3.2; 1247 for 5.3.5 |
| Build date | Not Another Weekend: **15 Jan 2024** (the one this tree follows); Nine Noir Lives: 19 Jul 2024; Dude, Where Is My Beer?: Jun 2025. The folder carries 2024, the earliest build year of a game of this release (`/CLAUDE.md`) |
| Project format version | 205 (0xCD); the project is the `VBIN` of 5.0.x with the marker `0x06054AB6` (`/VERSIONS.md`, "Engine 5.3.x") |
| Container | `VIS5` (`/tools/vis5.py`; the password is the player's own, `AGAME4VISPL4`) |
| Compiler / Lua | GCC 7.3.1 `-O3`; Lua 5.4 (`third_party/lua54`) |
| Games of this release | **Not Another Weekend** (Linux, GOG 1.10.70832, executable `visplayer`; the one with data here: everything in `naw.vis`), Nine Noir Lives (5.3.2; its data is in `.vis`, `.vc`, `.vs`, `.vt`, `.vi`, `.vv` files), Dude, Where Is My Beer? (5.3.5, stripped) |
| Compare with | `../vis-5.0.3-2023` (the tree it was copied from) |

**State:** a copy of the 5.0.3 tree with the VIS5 container (`baselib/composedfile`, the manager), the 5.3 project stream (`BinaryLoad`) and
the 5.3 schema (`vstables/`, 46 classes, 673 fields; the new `TTCurve` and `TTComponent`) and the callbacks of the records that changed. It loads
Weekend's project (`tests/vis/vbin53test.cpp`). The rest is still the 5.0.3 code; the work to do is listed in `VERSIONS.md` (the component model
first).

`manifest/` has the 5.3 data model, made from Weekend's executable: `xml_names.tsv` (899 names; `tools/extract_xml_names53.py`),
`schema_groups.tsv` and `schema_fields.tsv` (46 classes, 673 fields; `tools/extract_schema53.py`), in the layout `tools/gen_records.py`,
`gen_field_ids.py` and `gen_xml_names.py` read to make `vstables/records.*`, `fieldIds.h` and `xmlNamesData.h`.

Build: `SDL=1 tools/build.sh 5.3` (the same recipe as 5.0.3, with Lua 5.4). The data of Weekend is read with `tools/vis5.py` and
`tools/vbin.py`; `VERSIONS-ninenoirlives.md` has what was found in the executable of Nine Noir Lives (a notes-only folder before the
5.3 tree existed).
