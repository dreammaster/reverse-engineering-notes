# Combat: what is known

Nothing of combat is ported. This records the way in, read from the executable, for whoever ports it. Items marked (?) are inferences.

## The blow

A hit is a record handed to the character's second base, slot +0xA8 (`QGCharacter_TakeBlow`, 0x42D0E0; the engine also calls it
character command 0x45), with the animation to use:

| offset | meaning |
|---|---|
| +0x00 | kind; 0x20 is what `UseStamina` builds for exhaustion, 0x10 skips the hit reaction (?) |
| +0x04 | damage |
| +0x20 | who struck, 0 or the hero (?) |
| +0x24 | item or spell id (0x18C7C and up: key items and spells) |

## What the character does with it (offsets from the second base)

* `+0x324`: a callback of the room's, `(character, blow, arg)`; returning 0 swallows the blow.
* `+0x5F8`: the object holding the character's condition (?). Without one, item 0x18C95 kills (command 0x1A) and nothing else
  does anything. Its slot +0x1C takes the blow and says whether the character survives.
* `+0x32C`: a second callback, asked when the character does not survive; 0 keeps the death from going further.
* On death the table of 16-bit pairs at 0x508570 (character number, skill id) gives the hero a `UseSkill`; character 0x45 also
  sets story flag word 0xAC bit 23. Damage above 200 kills outright (command 0x1A), otherwise a death animation is chosen by
  whether the damage reaches 40 (command 0x12) (?).
* Surviving, it plays a reaction chosen by the damage and its state.

## The hero's side

The hero's own condition is ported (`src/roomhero.cpp`): current health, stamina and mana, `Damage` (slot +0x1C, the blow's
second word), the skill check and resting. What worn equipment adds (slot +0x00) is not.

## Still to find

* how an attack click (event 12) becomes a blow: the approach, the weapon animation, the hit and damage rolls;
* the condition object at `+0x5F8` and the monsters' figures;
* the monster behaviour (the classes whose tables share slot +0xA8), and where rooms start a fight.
