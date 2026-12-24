# start_room? is set when play begins; current_room has its value from the start.
# From the start of the program to the first room (472, Xar's Room): Esc ends the title, the credits and the introduction
4000 key ESC
+3000 shot credits.dgs
+100 key ESC
+3000 shot introduction.dgs
+100 key ESC
+3000 waitmem @start_room? d801 5000
+0 shot room.dgs
+0 state room.state
