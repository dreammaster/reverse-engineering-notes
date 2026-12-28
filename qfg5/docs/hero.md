# The hero's day (src/roomday.cpp)

`QGHeroChar_Tick` (0x4C6080, once a second; its argument says the hero is asleep), sleeping (slot +0xC8, 0x4C5C80) and what the hero does
to itself (`QGHeroChar_OnClickEvent`, 0x456FE0). The words quoted as +0xNN are the game object's, which holds the story flags; the port
saves the block 0x90..0x690, as the original does.

## Every third second

Asleep: 2 stamina back, and the poison's dose. Awake, the first that applies:

| state | effect |
|---|---|
| carrying more than (Strength + 80) * 30, and moving | stamina by the excess, taken as 0x180..0x600, doubled when running, / 128; Strength practice; a warning every 20th time |
| under water (flag 0x227) with the Water Breathing Amulet, and moving | a Swimming check, else 3 stamina |
| under water without it | 20 or 30 stamina by a Swimming check; the breath count (+0x67C) grows by it; lines at 90, 240, 420, 600 (bits 0x8000..0x40000 of +0xD4), death at 900; with no stamina left it costs health |
| just out of the water | the count and its bits are cleared |
| sneaking and moving | a Stealth check (practice) |
| carrying less than 3/4 of the limit | 2 stamina back, 1 when short of sleep |

Then the poison's dose. Every second while running and moving: 3 stamina, Vitality practice.

The original's "carried weight" adds up one field of each item record (`ItemInfo::weight`, long taken for a price).

## Every 250 seconds of the game's clock

- A new day: a night's sleep is 8 hours, else the hero is a day more tired. Then what the story does by itself overnight (the bank is robbed
  from the third day on for a mage or paladin: +0x560 moved to +0x668; several flags counted from the day in +0x574).
- A meal at 6:00 and 18:00: still hungry from the last one, the hero starves (+0xCC bit 0x800): 30 stamina and 20 health. Else it is hungry
  (+0xAC bit 1), unless someone else has fed it (+0xA8 bit 0x1000000).
- Every fifth time: 1 mana back; 1 health back if neither tired nor starving; 15 stamina and 10 health lost if starving.

Days are counted from 1.

## Sleep

Each hour is 144 ticks of 25 seconds, then a rest of hours / 12 of a full night. Eight hours slept take away a day of tiredness. More than an
hour and the summoned staff is gone. No sleep with a hostile monster about; asked about a place (slot +0xD0 with 0), only in rooms 580..629
and a short list of others.

## The hero's own menu

Noun 4, verb 4 of tree 0 (handler 0x458370): Walk, Run, Sneak (after a Stealth check), Swim (room 420), Rest (an hour; not in rooms 550..570
and 680..691). In the viewer: the `U` key, or `self` in a script.

## Items used on oneself

By the item's verb: food (not when full; it ends starving first, hunger next), pills and potions, the King's Ring, the drugged chocolates,
the swimming handbook, the amphora, the Mystic Magnet, and the scrolls, which need a Magic check and give the spell (counted from Open,
0x18C7C). Anything else gets its own line, or the one that says it cannot be used so.

## The port's choices

- The hero is not walked about: it counts as moving for three seconds after a change of view, room or entry point.
- Gear is not put on: the amulet counts when carried.
- How long Poison Cure and Fire Proofing guard is the port's figure (5 minutes).
- Left out: the sounds and screen effects of drowning but one.
- Left out: a second way of resting in slot +0xCC (`sub_4C8830`; rooms call only +0xC8). When the word +0x6C of the object at 0x569198 is set,
  it runs the clock from a loop of its own (`sub_4D2330`, which goes by the hours 20:00 and 4:30) before sleeping; what that shows is not worked
  out.
