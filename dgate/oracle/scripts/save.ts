# Two savegames of the original, with the state at each: after the first command, and one command later
include first_room.ts
+100 key F2
+1000 type s
+1500 shot dialog.dgs
+100 type first
+500 key ENTER
+1500 shot saved.dgs
+0 state first.state
+100 move 30 88
+300 click
+500 move 370 125
+300 click
+1500 key F2
+1000 type s
+1500 type second
+500 key ENTER
+1500 shot second.dgs
+0 state second.state
+1 exit
