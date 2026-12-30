# Options

Changes a player may make to the game, after the fan-made [QFG5Patcher](https://github.com/ubipred/QFG5Patcher). The patcher rewrites the
original's program and room files; the port has its own settings instead. Every option defaults to what the original does.

`roomwin` reads `qfg5-options.ini` from the folder it is run in, or the file named with `--options`. `--option name=value` sets one option over
the file and may be given more than once. A line beginning with `#` is a comment. `src/options.h` holds the settings, for ScummVM to offer as its
own later.

```ini
# new characters
creation_points = 150      # to spend when a character is made
learn_cost = 100           # points to learn a skill the class lacks
raise_cost = 10            # points for each step of 10
creation_max = 400         # how far a figure can be raised then
# Strength, Intelligence, Agility, Vitality, Luck, Honor, Offense, Defense, Magic, Climbing, Acrobatics, Throwing, Stealth, Lock Picking,
# Pickpocket, Swimming. A paladin brought over keeps its own.
fighter = 350,300,320,320,300,300,350,350,0,300,0,300,0,0,0,0
wizard = 250,350,300,300,300,300,300,300,350,0,0,0,0,0,0,0
thief = 250,300,350,250,300,250,300,320,0,350,300,300,300,300,0,0
keep_imported = no         # a character brought over keeps its figures as they are and gets no points
bank_money = 0             # in the bank at the start
cut_weapons = no           # start with a bow, the Ornate Shield and the Magic Staff, which no room sells or gives

# play
skill_cap = 500            # how far a skill grows by use
skill_cap_favoured = 550   # the same for the class's own skills
unlimited_health = no
unlimited_stamina = no
unlimited_mana = no
clock_speed = 1            # times the normal pace of the game's clock; below 0 it runs backwards
magnet_room = 300          # where the Mystic Magnet takes the hero (300 the inn's bedroom, 320 the magic shop)
magnet_anywhere = no       # the magnet works without its partner in the bedroom chest
more_rings = no            # the jeweller sells Hera's ring even to a hero who has one or is married
magic_limits = yes         # magic fails in the warded rooms (240 to 470 by tens, and 770; docs/combat.md)
deeds = earned             # the deeds page: earned, all (every deed done) or none; the score is not changed
deeds_not_done = won       # its list of deeds not done: once the game is won, always or never
weight = yes               # a load over what the hero can carry tires
hunger = yes               # meals come round, and a hero who misses them starves
save_both = no             # the price paid in Hades brings back both Erana and Katrina, not just the one chosen
```

Choices of the port's own: which arms count as cut (those in the item table that no room's code names, leaving out the paladin's sword), and that
they are handed out at the start. The magnet goes to entry point 4 of the chosen room, as it does in the original's bedroom; in another room that
point may be an odd place to arrive. With `save_both` the choice is still asked and the scene is the chosen one's, down to the line
commending the other to oblivion; the other is simply alive afterwards too. Refusing the price saves neither, as in the original.

## What the patcher has that the port does not

The patcher's repository holds only the built program, so none of its byte changes were read; the list is from its README and manual.

| patcher feature | why not here |
| --- | --- |
| start as Elsa or Magnum Opus | their figures and how the game treats them are not worked out |
| auto-disarm the Greek traps, deeds, marriage rules and jealousy | they belong to the story logic in the rooms, only begun (below) |
| crash and stuck-animation fixes | faults of the original program; the port logs a fault in room code and carries on |
| text in other languages, display modes, no-CD, debug information | not game rules: the port reads whatever data it is given |

The story flags of the rite in Hades (room 570), for reference: 436 and 437 are set as Erana or Katrina is chosen, 108 if no one is, 115
once the rite is over; 146 and 238 mean alive, and are set only if the price is paid. The world map shows their islands by them, and rooms
240, 520, 735 and 740 read them.

For whoever takes up the story features (the flags are named in `src/qfg5_flags.h`, the bit array at `QGGame` +0x90):

* Marriage: flags 286, 287, 288 (Elsa, Erana, Nawar); room 210 sets 288, rooms 240 and 735 read 286.
* Traps: flags 521 (the trap goes off) and 522 (given up) are read by rooms 230, 280, 340, 360, 370, 520 and 540; the trap's own text is tree
  140. Which traps the patcher calls Greek was not found (?).
