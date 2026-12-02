Command lists for `run_compare.ps1` / `run_port.sh` (one game command per line; lines like `{ESC}{NOENTER}` are keys).

| list | commands | state (2026-12-02) |
|---|---|---|
| `start.txt` | 35 | all match the original |
| `wander1.txt` | 160 random moves/looks | all match |
| `t1.txt`..`t5.txt` | 8-17 | questions/answers, throw, date, quit, commset (ESC closes it): all match |
| `fuzz1.txt` / `fuzz2.txt` | 200 / 500 random verb noun | fuzz1 matches; fuzz2 differs once after `o him` (oops), see below |
| `verbs1.txt` | 642 (every verb alone and with "card") | matches except `date` (clock) and `move card` (random); the original transcript ends at `remove card`, the rest has no reference |

`make_fuzz.py <vocabulary dump> <seed> <count>` writes a random list. `GW_TIME=<seconds>` fixes the clock of the port (wall clock as UTC).

Known differences:
* `o <word>` (oops) followed by a command: the port parses the line twice after the second command and adds "[There seems to be a verb missing in that sentence.]".
* Dates/random texts cannot be compared.
