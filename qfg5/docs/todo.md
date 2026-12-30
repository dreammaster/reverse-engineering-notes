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

* The script spots of rooms 250, 370, 420, 440, 530, 760 and 762 (which did nothing until the port passed the player to them) have each been
  stepped on in a new game, and most of the branches that wait for something forced: no fault, and those that leave for another room or the map
  do. What they look like when the story gets there has not been played.
* A hero killed in each room that sets a say in it dies without a fault. Several rooms set one only during a fight or a scene, so theirs have
  not been asked; 570's alone has been played to a life given back.
* Script steps not carried out, met on those spots: 0x05 (walk to whoever is being fought), 0x09, 0x11 (a command 1 to a character) and 0x3C.

## The patcher's features (docs/options.md)

* Those the list there gives: the story ones (marriage, jealousy, the Greek traps) need the rooms' logic worked out.

