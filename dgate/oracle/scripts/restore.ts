# Restores the only savegame there is: python oracle/run.py --save DGATE000.SAV oracle/scripts/restore.ts
# With a savegame in its folder the game asks "Restore?" instead of starting in the first room
4000 key ESC
+3100 key ESC
+3100 key ESC
+3000 shot question.dgs
+100 type y
+2000 shot dialog.dgs
+100 key ENTER
+4000 shot restored.dgs
+0 state restored.state
+1 exit
