Command lists for `run_compare.ps1` (one game command per line).

* `start.txt` - first steps in the barracks and Heecheetown (35 commands, all match the original).
* `wander1.txt` - 160 random moves and looks (all match).
* `verbs1.txt` - every verb alone and with "card" (642 commands). Known differences (open issues, 2026-12-02):
  * `date`: the original prints the real date; the port needs `_time/_localtime/_gmtime` on the host.
  * words that are verb **and** noun/adjective (activate burn crack cut drop empty light moon move open patch pick, flags 3/5/7 in the vocabulary): after a question
    ("What do you want to drop?") the original reads the next line as the answer ("drop card" = noun phrase, "There doesn't seem to be any drop card here"), the port
    takes it as a new sentence. `move card` prints nothing in the port.
  * after `remove` the transcript of the original stops (a modal question), the rest of the list is not compared.
* `t1.txt` - small reproduction of the state problem above.
* Answers to questions (`take` / `card`, `open` / `drawer`) work since the byte `mul` fix; `t1.txt` and `t2.txt` match except where the original transcript ends.
* Remaining differences in `verbs1`: `date` (real clock), `move` (random), and the original's line wrapping (a lone `.` on its own line; the port does not wrap yet).
