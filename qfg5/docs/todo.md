# Still to do

What is known to be missing from the port. The documents named hold the details.

## Fights (docs/combat.md)

* The dragon's battle has been played to the dragon's death by all three classes, but only with every figure at 1000 and health, stamina and
  mana that do not run out (the fighter's first half is won with about a minute to spare, the second leaves little slack; the mage's route was
  played again on the original's particles as far as the Frost Bites landing). Not tried: a hero with a real game's figures; the sacrifices and
  Erana and Katrina's part (with no story flags only Toro and Gort stand with the hero in room 735, and none of their menus offers one; room 735
  sets flag 428 for a sacrifice in four places, one of them a choice offered with flag 286); and what room 240 does after it with the story
  flags of a real game (with none set it holds the audience from the start of the Rites; with flag 142, the crowning).
* Particle effects not ported: the bolts' own (the port draws trails and bursts in their colours), the spells' flashes and rooms' emitters
  (`Particles` slots +0x08 to +0x20, +0x48, +0x54 to +0x90; shapes 3 and 4, the turning and dragging motions).

## Rooms

* Script spots that look who stepped on them did nothing until the walker passed was the player: in rooms 250, 370, 420, 440, 530, 570, 760
  and 762. Only the rite in 570 has been walked through since; what the others now start has not been looked at.
* Likewise a room's say in the hero's death (rooms 230, 370, 440, 510, 565, 735, 740 and others) is now asked. Only 570's has been played to
  its end, and 735's runs as far as the sweep of the rooms goes.

## The patcher's features (docs/options.md)

* Those the list there gives: the story ones (marriage, jealousy, the Greek traps) need the rooms' logic worked out.

