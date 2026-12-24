# Combat

Ported: the figures (monsters, weapons, attack spells), the damage rules, the animations' strike timing, deaths, the rooms' say in them,
and playing it in the viewer (`src/combat.cpp` the rules, `src/roomcombat.cpp` the fights, `tools/gen_combat.py` the tables).
Not ported: the original's behaviour state machine, throwing, most spells, the paladin's abilities, poison and timed effects, fire and
drains from monsters. Items marked (?) are inferences.

## The blow

A hit is a record handed to the character's second base, slot +0xA8 (`QGCharacter_TakeBlow`, 0x42D0E0, character command 0x45):

| offset | meaning |
|---|---|
| +0x00 | kind: 1 strike, 0x80 missile; 2, 4, 0x10 fire and other elements; 0x20 exhaustion |
| +0x04 | damage |
| +0x08 | attack roll that defence works against; 10000 none |
| +0x10, +0x18 | direction (two doubles) |
| +0x20 | who struck (second base), 0 nobody |
| +0x24 | weapon, item or spell id |

## Figures

Every character carries a statistics object (primary base +0x608): the 16 stats, then maximum health, health, stamina and mana.

* **Monsters** (`QGMonster_SetupStats` 0x429C30): `g_monsterOfModel[model]` gives a number, its record of 17 words the side (1 townsfolk
  and arena fighters), strength, intelligence, agility, vitality, a caution figure, offense, defense, armour and weapon. With
  d = difficulty + 40 (20 less for a thief): Strength = record * (d + 75) / 128, Vitality = d * record / 64, Luck 200,
  health = (Strength + 2 Vitality) / 3.
* **Weapons** (table 0x5102E0): item id, attack bonus, power.
* **Animation classes** (table 0x556AA0): radius, reach, running speed, number of attacks and of flinches, whether they fight with skill.

## Damage

* Built (`QGStats_ComputeAttack`): attack = Offense + (Int + 2 Str + 4 Agi) / 7; damage = the animation's strength + weapon power +
  Str / 30. A monster's strength is first scaled by (difficulty + 100) / 128. The hero adds Luck/8 on a luck check, 25 on an
  acrobatics check and Random(10).
* The hero taking it (`QGHeroChar_ReceiveBlow`): attack - Luck/8 on a luck check; 35 times in 100, a passed Defense check parries
  (attack - Defense/2); half the armour comes off (an eighth for a missile).
* Then anyone (`QGStats_ReceiveBlow`): a monster's armour comes off the same way; if there is an attack roll,
  v = (13 Agi + 3 Int + 16 Defense) / 32, e = clamp(attack - v + 250, 0, 550), damage = damage * (e + 430) / 1024; then
  twice that, plus or minus up to half, less half. A blocked blow from in front does a quarter. Creatures 67, 77, 83-85 are only hurt
  by the weapons at 0x510548.
* Element blows skip armour and defence: 67 and 77 are immune, 100 and 114 are immune to fire (100 takes half of the rest).
* A survivor flinches if Random(255) passes a threshold that grows with its Strength, and more while it blocks or strikes.
* Death: the room is asked first; then the dying animation (command 0x12), or above 200 damage the body comes apart (0x1A). The table
  at 0x508570 (character, skill) credits the hero; creature 0x45 also sets story flag 247.

## Strikes and their timing

An attack is sequence state 15, one block per attack. Its timeline carries opcode 0x3FE with the blow's strength at the frame where the
weapon lands; casting (state 8) carries 0x402 where the spell goes. Blocking is state 16 and lowering the guard 17, a flinch 18, dying 22,
steps aside 5 and 6, drawing a weapon 13. The hero's attack block follows the weapon (`QGHero_ChooseAttack` 0x4B0340).

## Monsters' behaviour

The original (`QGMonster_ThinkFight` 0x42C1A0 and the commands it posts) attacks when it is in reach and its interval has passed, and
otherwise now and then, if it faces the hero, raises its guard or steps aside, with chances from intelligence, agility and caution. The
port keeps those chances and intervals but replaces the rest: it walks straight up to the hero, attacks at random among its attacks,
and chooses every 300 ms.

## The rooms' side

A character's second base takes: +0xE8 attitude (0 calms, 3 or more fights), +0xA0 fight, +0xA4 stop. Rooms install callbacks in it,
and do so in most monster rooms: +0x320 `(character, target)` may refuse a fight (passed the primary pointer), +0x324
`(character, blow, arg)` may swallow or change a blow, +0x32C `(character)` may refuse a death (both passed the second base).

## Spells and potions

Spell records (0x55E778, 32 bytes): id, cost, cost per level, levels, factor. `QGHeroChar_SpellStrength` gives damage and duration; for
the attack spells damage is level / factor + Random(20), Protection lasts factor * level ms and halves what is taken. A new mage's
levels are at 0x556698. Which id is which spell is inferred from the manual's descriptions: 0x18C80 Flame Dart (cheapest, no use under
water), 0x18C82 Lightning Ball, 0x18C7F Force Bolt (?), 0x18C8A Protection. Which kind of blow each makes is assumed.

Pills and potions (`QGHeroChar_OnClickEvent`): healing 100 or 1000, stamina 200 or all of it, mana 100 or 1000; refused when full.

## Choices the port makes (?)

* The difficulty is 50; the setting's default was not traced.
* Who starts a fight unprovoked: monsters not of the townsfolk's side, in rooms 500 and up, within 60 feet, unless the room calms them.
* The hero wears the best weapon, armour, shield and helm carried: there is no equipment screen.
* The hero is drawn only during a fight, and walks only to reach a foe.
* A dead monster is back when the room is entered again, unless the room's own flags keep it away.
