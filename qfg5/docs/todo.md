# Still to do

What is known to be missing from the port. The documents named hold the details.

## Pages of the engine's own (docs/panels.md)

* **The original help screens** (`QGGame` +0x27C, `sub_412960`, tree 162), opened from most rooms. The port has none; the Chief Thief contest's
  Help button shows the contest's rules instead.
* The page of trees 199 and 257 (+0x254, rooms 250 and 720).
* Room 390's two pages (+0x264, +0x268, tree 390).
* The page of rooms 420 and 470 (+0x278).
* The list of deeds done and to do, with the scores (+0x280, tree 161).

## Fights (docs/combat.md)

* The dragon (model 100) taking to the air and landing, and choosing whom to breathe on (`QGMonster_IdleTick`).
* Posts (`QGCharacter` +0x54; rooms 460 and 735): going back to them, and attacking whoever comes near.
* Fights between creatures: in the dragon battle (room 740) the hero's companions attack the hero, as the port makes every fighter do.
* In room 735 the dragon's magic kills the hero soon after arrival (about 2550 damage), and the room's code faults on an access outside guest memory.
* Monsters dodging what flies at them as the original times it (`QGMonster_IdleTick`, `sub_423530`).
* The projectiles' own effects: the port draws its own particles, and nothing flies for a thrown weapon or an arrow.

## The patcher's features (docs/options.md)

* Those the list there gives, room magic limits among them.

## Not tried

* The scene after winning the Chief Thief contest.
