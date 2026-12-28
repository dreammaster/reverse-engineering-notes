# Still to do

What is known to be missing from the port. The documents named hold the details.

## Pages of the engine's own (docs/panels.md)

* **The original help screens** (`QGGame` +0x27C, `sub_412960`, tree 162), opened from most rooms. The port has none; the Chief Thief contest's
  Help button shows the contest's rules instead.
* The page of trees 199 and 257 (+0x254, rooms 250 and 720).
* Room 390's two pages (+0x264, +0x268, tree 390).
* The page of rooms 420 and 470 (+0x278).
* The list of deeds done and to do, with the scores (+0x280, tree 161).

## Searching a creature

* The port has nothing for it. As far as the disassembly goes, `QGCharacter_OnClickEvent`, for verbs 0xD and 0xE on a creature in the right state,
  calls +0x2C (message 0x1C), which opens a page (`sub_46B910`) filled with items that depend on who is searched. Room 500 calls +0x2C itself.

## Fights (docs/combat.md)

* The spells made of particles (Frost Bite, Dragon Fire and the monsters'): the summoned dragon that breathes Dragon Fire is not drawn, the
  particles are the port's own, and only the hero's Frost Bite and Dragon Fire have been tried by casting them; the monsters' were tried by lending
  them to another creature.
* The dragon's battle has not been played through: rooms 735 and 740 were each entered directly, and the hero there is a new one.
* Monsters dodging what flies at them as the original times it (`QGMonster_IdleTick`, `sub_423530`).
* The projectiles' own effects: the port draws its own particles, and nothing flies for a thrown weapon or an arrow.

## The patcher's features (docs/options.md)

* Those the list there gives, room magic limits among them.

## Not tried

* The scene after winning the Chief Thief contest.
