# Porting rename rows between the two games

Adds a batch of new rename rows (functions and `ds:` globals) to **both** tables: the rows are
written for the Cadaver 1 database and found again in the Cadaver 2 database by matching code.
Used for the second round of `renames/` (the verb handlers, save/load, `ds:` globals ...).

```
 candidates.json ──extract.py──▶ rows_src.json ──┐          (IDA, source db, -NoExport)
 dump_insns.py ───────────────▶ insns_src.json ──┼─match.py─▶ match.json   (IDA, target db, -NoExport)
                                                 └──────────────────────┐
                                     tools/port_rows.py ◀───────────────┘  (plain Python, edits renames/*.tsv)
```

The work files live in `ida_scripts/port/work/` (ignored by git) or wherever `CADAVER_WORK` points.

## 1. Write `work/candidates.json`

A list; one entry per name you want to add (`ea`: number or "0x..." string, the linear IDA address in the *source*
database, `ea = seg*16 + off`; `ds:XXX` = data segment base + XXX):

```json
[
 {"ea": "0x132B5", "kind": "func", "new": "verb_drink", "comment": "Verb 9: queues event 5 ..."},
 {"ea": "0x1F3AA", "kind": "data", "new": "energy", "comment": "Player energy.", "size": 2}
]
```

| key | |
|---|---|
| `ea`, `kind` (`func` / `data`), `new`, `comment` | as in the tables (`renames/README.md`); the evidence goes in `comment` |
| `size` | data only: bytes (default: the widest direct access found in the code, else 1) |
| `skip_target` | do not look for it in the other game |
| `target_note` | text appended to the other game's comment |

Only add things you have read the evidence for (the docs line, a trace); every row is written as `likely`.
A `func` row may point at code IDA has not made a function yet - `apply_renames.py` creates it.

## 2. Run the IDA steps

Close IDA first. `CADAVER_WORK` is optional (and inherited by idat from the shell):

```powershell
.\ida_scripts\run_ida_script.ps1 -Idb cadaver1\cad  -ScriptName ida_scripts\port\extract.py     -NoExport
.\ida_scripts\run_ida_script.ps1 -Idb cadaver1\cad  -ScriptName ida_scripts\port\dump_insns.py   -NoExport
.\ida_scripts\run_ida_script.ps1 -Idb cadaver2\game -ScriptName ida_scripts\port\match.py        -NoExport
```

(`-NoExport` skips the `.asm`/`.idc` export; the scripts do not change the database.)
For other pairs of databases set `CADAVER_SRC_TABLE` / `CADAVER_DST_TABLE` to their tables for `match.py`.

`work/match.json` says what was found; routines that did not match (they differ between the builds, or the
masked pattern hit several places) are listed by `port_rows.py`. For those you can look at both listings,
find the target address by hand and give it in `work/manual.json`:

```json
{"0x11043": "0x11052"}
```
then run `match.py` again. **Check the odd ones**: compare the two listings, and the size of the routine in
both exports (a match inside the *next* function looks plausible but is off by a few bytes).

## 3. Write the rows and apply them

```powershell
python tools\port_rows.py --dry      # shows what would be added, what has no evidence
python tools\port_rows.py
.\ida_scripts\run_ida_script.ps1 -Idb cadaver1\cad  -ScriptName apply_renames.py
.\ida_scripts\run_ida_script.ps1 -Idb cadaver2\game -ScriptName apply_renames.py
```

Data rows of the target are only written on evidence (see the docstring of `tools/port_rows.py`);
a variable it cannot place stays a source-only row until some code that uses it has been matched.
