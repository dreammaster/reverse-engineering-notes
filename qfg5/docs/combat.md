# Combat

Ported: the figures (monsters, weapons, attack spells), the damage rules, the animations' strike timing, deaths, the rooms' say in them,
and playing it in the viewer (`src/combat.cpp` the rules, `src/roomcombat.cpp` the fights, `tools/gen_combat.py` the tables).
Also the spells, the paladin's gifts, throwing and the monsters' magic, shots and drains.
Poison, too. Not ported: some creatures' own behaviour (below). Items marked (?) are inferences.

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
  A character's animation controller (+0x280) points to its class's record at +0x8C, and a room may write on it (radius at +8, reach at +0x10):
  room 530 sets the Hydra's radius, 18.4 in the table, to 9, 9.5 or 12.5 feet by which part of the cave the hero stands in, and the
  character's own radius (+0xA0) with it. The port takes such a figure over the table's.

## Damage

* Built (`QGStats_ComputeAttack`): attack = Offense + (Int + 2 Str + 4 Agi) / 7; damage = the animation's strength + weapon power +
  Str / 30. A monster's strength is first scaled by (difficulty + 100) / 128. The hero adds Luck/8 on a luck check, 25 on an
  acrobatics check and Random(10), with blows and throws alike taking the Luck bonus. The ring 0x18B3B, worn, adds 5 damage.
* The hero taking it (`QGHeroChar_ReceiveBlow`): attack - Luck/8 on a luck check; 35 times in 100, a passed Defense check parries
  (attack - Defense/2); half the armour comes off (an eighth for a missile).
* Then anyone (`QGStats_ReceiveBlow`): a monster's armour comes off the same way; if there is an attack roll,
  v = (13 Agi + 3 Int + 16 Defense) / 32, e = clamp(attack - v + 250, 0, 550), damage = damage * (e + 430) / 1024; then
  twice that, plus or minus up to half, less half. A blocked blow from in front does a quarter. Creatures 67, 77, 83-85 are only hurt
  by the weapons at 0x510548.
* Element blows skip armour and defence: 67 and 77 are immune, 100 and 114 are immune to fire (100 takes half of the rest).
* A monster flinches (`QGCharacter_TakeBlow`, command 0x0F) if Random(255) passes a threshold that grows with its Strength, and more
  while it blocks or strikes. The hero (`QGPlayer_TakeBlow` 0x42D860) flinches from every blow or shot that hurts and was not blocked,
  and from magic of kinds 1 to 4 doing more than 10 (a bolt half the time). Not while flinching already.
* Death: the room is asked first; then the dying animation (command 0x12), or above 200 damage the body comes apart (0x1A). The table
  at 0x508570 (character, skill) credits the hero; creature 0x45 also sets story flag 247.

## Strikes and their timing

An attack is sequence state 15, one block per attack. Its timeline carries opcode 0x3FE with the blow's strength at the frame where the
weapon lands; casting (state 8) carries 0x402 where the spell goes. A swing with a sword is 16 frames of 66 ms, landing at the eighth.
A new command replaces the current one if its priority is no lower (table 0x5083F0; blows, guard and flinch are all 50), so the hero
may strike out of a flinch or a guard at once; only another blow is refused while one is being struck (the controller's +0x88). Blocking is state 16 and lowering the guard 17, a flinch 18, dying 22,
steps aside 5 and 6, drawing a weapon 13. The hero's attack block follows the weapon (`QGHero_ChooseAttack` 0x4B0340).

## Monsters' behaviour

When a monster is free, `QGMonster_Decide` (0x42B580) chooses by its kind (+0x2EC, set by model in 0x425970; `combat::monsterKind`), and
`QGMonster_TickCommand` (0x428A20) runs the command posted:

| kind | models | what it does |
|---|---|---|
| 4 | 30 and up, apart from those below | trades blows: `QGMonster_ThinkFight` (0x42C1A0) |
| 7 | 81, 82 | hit and run, keeping 15 to 19 ft off |
| 8 | 95, 96 (the bats of room 730), 114 | hit and run, keeping 10 to 14 ft off |
| 3 | 69 | stands guard |
| 6 | 100 (the dragon) | picks its attack by where its enemies stand |

Kind 4, ported (`RoomEngine::think` / `carryOn`):

* **Within reach, attack due**: it turns to the hero first if the hero is more than 67.5 degrees off, then strikes; the next strike is due after its jittered
  interval.
* **Within reach, between attacks**: r = random 0..255 (with the hero before it; with the hero to its side a dodger may take "circle"; behind it, it only
  turns). r < guard threshold: raise the guard (1 s); r < circle threshold: circle the hero (1.2 s); r < hold threshold: hold its ground (1.2 s, cut short if
  the hero leaves 6 ft; if it struck within the last 2 s its next strike is put back by an interval and a second); else pause (0.3 s). Each lasts a jittered
  time, never past the moment the next strike is due.
* **Out of reach**: within 6 ft it circles until its strike is due, then closes; farther, one that shoots or casts does so (up to 50 ft), the rest come up,
  but not crowding a fellow just ahead in the same direction.

The thresholds come from `QGMonster_SetupStats` (`combat::makeMonster`): swordsmen guard by int/4 - caution/4 + 40, circle skill/64 + 10 above that and hold
skill/8 above that (skill = intelligence + 2 agility, at most 250); the others that have step animations circle below skill/16 and hold below twice that
+ 60 - caution/4; the rest only hold (100).

**Hit and run** (kinds 7 and 8; `thinkHitAndRun` / `carryOnHitAndRun`), by the gap to the hero, "keep" being the distance drawn above at each decision:

| gap | choice (command) |
|---|---|
| over 150 ft | nothing |
| over keep + 3 | close up to keep + 2 (0x111) |
| over 8 ft | r = 0..254: fly past (0x115), wheel round the hero for about 5 s (0x114), else run in and strike (0x112). The shares are 64 / 64 / rest for a kind 7 that is first on the hero, 30 / 50 / rest for the others |
| up to 8 ft | having struck within 2 s, draw off (0x116); else run in and strike |

A pass turns into a retreat at 7 ft. A retreat veers off to one side of the hero (straight on if the hero is behind), takes the walkable heading that ends
farthest away, goes half as fast again, and stops at keep - 2 ft or after 2.5 s + keep / 10 s. Casters among them (81, 114) still cast from range, and
break off an approach to do so (?). The original turns these creatures at a limited rate, so their paths curve; the port steers them straight.

**Guard** (kind 3; `watch`). It never strikes back unless the room has given it a post (`QGCharacter` +0x54). With nothing to fight and no round to walk,
once it has seen the hero (within 50 ft and a radian of where it faces, `Monster_Detect`, 0x42CAC0):

* a drawn weapon within 8 ft and 67.5 degrees: it raises its guard, and the line "the guard sees your drawn weapon" (tree 160, 175/8/110) is said;
* otherwise a raised guard is lowered;
* otherwise within 20 ft and more than 34 degrees off, it turns to face the hero.

The port takes the weapon as drawn once the player has taken one up from the pack (?). No room stands a guard within 8 ft of where the hero is put, so the
warning was only seen with that range widened.

**Area attacker** (kind 6; `attackReaching` / `attackCatches`). When its attack is due it looks where its enemies are, without turning, and uses the attack
for the fullest quarter; with none in a quarter it fights as kind 4. Each attack catches what lies within 60 degrees of its own direction
(`sub_424600`), those to the rear reaching twice as far (10 ft, the class record's +0x18).

| attack | way, from where it faces | counts an enemy |
|---|---|---|
| 0 | -22.5 degrees | within 45 degrees, below 22.5 |
| 1 | +22.5 degrees | within 45 degrees, above -22.5 |
| 2 | +135 degrees | behind: above 0 or below -135 |
| 3 | -135 degrees | behind: below 0 or above 135 |

Choosing, the port counts only the hero; the attack it makes catches whoever stands in its way.

**Whom it goes for.** The original has no sides. `QGMonster_IdleTick` looks through the characters for those whose target it is and takes the nearest
and most ahead as its own (+0x4A4), else the hero. The port's rule (?) for who is after whom (`opponentOf`): a creature of the townsfolk's side that
the hero has not hurt fights the wild creatures of the room, and stands down when none is left; a wild creature goes for the nearest of the hero and
those after it. This is how the dragon's battle (rooms 735 and 740) goes. There the rooms' blow filters take what the companions do to the dragon
down to nothing, and keep some of them on their feet. A companion whose health a room sets to 0 (one that did not live through the first half) stays
down.

**What the battle asks of the port.** Each of these stopped it when played through:

* A character's click handler hears of a click twice (see "Searching a body"). The companions open their menus at the first.
* The dragon pillar counts who is heaving at it by the sequence each was last told to play (the structure at +0x280, +0x50 in it): 25 one
  companion, 27 the other, 28 the hero, and it wants three. It then rises by the frame's length (`g_app` +0x118, ms), which sets flag 614;
  until then no blow harms the dragon.
* Room 735 times the fight by the clock at `g_app` +0xEC (ms): 120 s (140 s at one stage) from ten seconds after it begins, and the dragon is
  gone.
* Until a sacrifice is made (flag 428) blows do half. At half its health the dragon leaves for room 740; a move in the scene between is timed
  by `GetTickCount`.
* In room 740 the blow that takes the last of its health sets flag 611, and the room goes on to room 240.
* A blow the filter turns down has not happened. The companions' filters turn down everything that is not the dragon's, so a hero whose spell
  catches them does not make enemies of them.
* A companion who falls with no potion left loses the battle: the script ends on the death screen ("the Dragon would arise"), and the dragon
  can no longer be finished.

**Who can win it** (played in the viewer with unlimited health, stamina and mana, statistics of 1000, the pillar raised first):

* Fighter and thief by attacking; the thief meets a weaker dragon.
* A mage with Frost Bite. The other attack spells do about 5 a cast (the room quarters some and the dragon halves what is left; fire does
  nothing), too little for the time there is. Frost Bite lands as many particles and takes 80 to 190 a cast. It burns whoever stands in it.
* In room 740 the dragon starts 140 ft away, where a cast does little: the mage has to close. In the port an attack walks the hero up.

**Death screens.** Every page `QGGame` slot +0x1F8 puts up (a script's step 0x14, a room calling it, the hero's own death) is one
(`QGDeathPage`, 0x43ABA0; with a gesture, the hero makes it first). The game is over whatever the hero's health.

* The picture is graphic 130000, or the caller's; the verse is line 2/8/cond of tree 109, or 0x39's, the hero's grave's, and is spoken.
* Three buttons (graphic 130001, at y 365), named by tree 160: **Restore** (x 165) loads `DATA\Autosave.QG5`, **Load Game** (273) the player's
  pick, **Quit** (381) ends the program.
* The music (`sub_43AD00`): the sounds are stopped over two seconds; the first story flag of the table at 0x5095B0 that is set names the rooms of
  a quest (0x111CC there); else 0x111CC in rooms 730..740, 0x111CB in 355 and 0x11236 elsewhere.

The port does this as one of the room pages (`showPage`); the host carries the buttons out.

**The statistics object** (`QGStats`, `QGCharacter` +0x608, sub-vtable slot +0xD8). Rooms read and set health through it: sixteen statistics from +8,
the limit at +0x48, health at +0x4C, the owner at +0x158, and `SetHealth` at slot +4. Room 735 puts the dragon at nine tenths, and keeps everyone's
health for room 740 in its numbers.

**The dragon in the air** (`QGMonster_IdleTick`; its state at +0x5DC there: 4 on the ground, 8 flying, 0 climbing, 0xD turning to breathe). On the
ground it fights as kind 6. After 36 s (a quarter either way) it takes off (sequence state 26) and is 8.4 ft up, the fourth posture (stand block 4,
animation 17). There it fights as kind 8 does, with the two flying attacks (blocks 4 and 5 of state 15), and comes down (state 27) after two or
three strikes. Sequence entry 0x3FD n moves the character n tenths of a foot down: the take-off ends with 84, the landing begins with -84. The
sequence table of its class is the only one with states 26 to 28.

**Its breath** comes when the cast interval (its attack interval, 1.4 s) is up. It looks at the hero and at those whose target it is: nearer than 8
ft they are counted by side, out to 30 ft it may aim at one (the hero, or the one more nearly ahead). Aiming, it turns and breathes (state 21, block
1 on the ground, 0 in the air), though on the ground one time in four it leaves off for anyone but the hero. Otherwise, on the ground, it sweeps its
head to the side with more of them (blocks 2 and 3). In the air it breathes once it has drawn off from a strike.

The port does this in `dragonThink` / `dragonBreath`. Its choices: the flying state does the lifting that the 0x3FD entries do; the ground breath's
interval is counted from the end of the last breath, which leaves room for a strike; in the air it retreats its own radius further, or it would
never be far enough off to breathe; the sweeping stream is turned 0.5 rad to its side. The model is made in feet, where the other characters' are in
inches (the viewer draws it so; where the original sets that scale was not found). Room 735's fixed view does not take the dragon in: its flight
was looked at with the viewer's limit on turning lifted for the purpose.

**A post** (`QGCharacter` +0x54: heading +0, position +0x10; +0x50 forgets it). Room 460 gives one to the queen and her two tritons, and room 735
to the dragon, whose kind never looks at it. A monster with a post and nothing running is decided by `QGMonster_Decide` as follows, `dt` being the
gap to the hero and `dp` its distance from the post:

| when | it |
|---|---|
| `dt` within its reach (class record +0x10) | starts a fight with the hero and fights |
| `dp` over 25 ft, or over 0 with `dt` over 25 | goes back: walking (0x104), backwards if `dt` is under 10 (0x108), by a path where the navigation mesh has one (0x100) |
| it has noticed the hero, `dt` under 20 | fights, starting the fight if there is none |
| noticed, `dt` 30 or under | faces the hero (0x10E) |
| noticed, farther | lets the fight go and turns the way the post faces (0x10D) |
| not noticed | turns the way the post faces |

Room 460 puts both tritons on one entry point, has one of them keep the other side of the throne, and sets their kind to 0 (below), so they stay
where they were put until the room gives them a kind again. The port does not walk them backwards.

**The attitude** (slot +0xE8 of the second base, message 0x11) sets the monster's kind, +0x2EC, which the model set when the character was made (0 for
the people, 3 the guard, 7 and 8 the hit-and-run ones, 6 the dragon, 4 the rest). At 0 nothing is decided for it: no post, no watching, no attack.
Unprovoked fights are started by the world update (`QGGame_ThinkMonsters`, 0x41D750): of those that have noticed the hero, are of kind 4 or more,
have no post and no one to fight and are of group 0 (+0x35C), the nearest goes for the hero, and only so many at once. The port's reading: at 0 it is
inert; from 1 to 3 it starts nothing on its own; at 4 or more it goes for the hero at once, unless it has a post to keep. It does not follow the
other differences between the kinds a room sets (5, 8, 9, 10).

**What else the rooms set.** The character's other setters work the same way: each sends a message that `QGCharacter_ApplyCommand` takes to a field.
The port follows these:

| Call | Sets | Rooms |
|---|---|---|
| second base +0xEC | the group, +0x35C: the side of the record, changed. Those of group 0 start on the hero | 230, 350, 355, 550, 735, 740 |
| +0x34 | the pause between attacks, +0x520 (1600 ms for one in room 530) | 530 |
| +0x68 (`QGCharacter_StandFast`) | no dodging or holding off (+0x528, +0x52C); a swordsman guards 160 times in 256, others never (+0x524); 1200 ms | 460, 530, 735 |
| second base +0x9C | to an entry point, the back turned to its heading if asked (as +0x0C does) | 550 |
| +0x18 | a word of the creature's copy of its record: (word, value, added to it). Room 500 sets word 12, Shrink's, to 1 | 500 |
| +0x3C | +0x560, the death screen's line (tree 109) should its blow be the end of the hero; 0x39, the verse on a hero's grave, otherwise | 230, 370, 450 to 570, 780 |
| +0x48 | two doubles, +0x598 how far to the side it sees (1.0 by default, 1.5 in room 530) and +0x5A0, the same for height; 0 leaves one alone. The port follows the first | 530 |

Rooms also call these, which the port does not follow: +0x30 (+0x554, the wait before it turns
to face again, rooms 500, 530, 740), +0x38 (+0x558, the distance it reckons to a foe on another level, rooms 735 and 740), +0x60 (what one of the
dragon's battle holds in its hands, rooms 735 and 740), +0x70 (a slot of its own, room 530) and second base +0xF0 and +0xF4 (+0x2E4 and +0x2E8,
bearing on how it moves). The offsets are from the object's first base; `QGCharacter_ApplyCommand` writes them from the second, 0x10 further on.

**Shrink** (in `QGMonster_UseItemOn`, 0x4CB050). Word 12 of the record decides, and the lines are tree 0's, verb 188 (noun 3 for the townsfolk's
side, 7 for the others):

* 0: "the spell is resisted" (cond 152), and nothing else;
* 1: it "begins to flee in terror" (151): command 0x103, which takes it out of the room with no body and calls what the room gave for its death;
* 2: it takes a blow of one point, and its radius and height become 0.4 of what they were; Shrink again puts it to flight as for 1. The goons are
  among these.

**When a room hurts the hero.** 22 room DLLs call the player's slot +0xA8 of the second base (`QGPlayer_TakeBlow`, 0x42D860) themselves: a blow
record (+0 kind, +4 damage, +8 the attack roll, +0x20 attacker, +0x24 weapon) and the death screen's line. It goes through
`QGHeroChar_ReceiveBlow` like a creature's: Luck (not for exhaustion), a parry and armour and protection for blows and shots, the wards for the
rest, halved under water, then `QGStats_ReceiveBlow`.

**What flies at a monster.** Every 200 ms `QGMonster_IdleTick` looks through the room's projectiles that have been more than 200 ms on their way
and times each (`sub_423530`). One that will arrive within 350 ms is a choice of command 0x11B: a byte above 128 and it looks again only when
the thing has landed, otherwise it steps. The port does this for bolts and thrown things aimed at the creature; one that is stepping aside when
they arrive is missed. (The same code has a command 0x118 for a monster numbered 250 or above, and there is none.)

## Searching a body

A character's click handler (+0xE0, `(second base, event, message)`, 0 when it has dealt with the click) is set by rooms after the character is
made: `QGCharacter_OnClickEvent` calls it first. It is called twice for one click (`QGClick_Dispatch`), with event 1 to 7 (look, attack, act, item,
key item among them) and then 8 more than that. It is how a fallen companion in the dragon's battle takes a healing potion. After it, the hand or an
ordinary item (events 13 and 14) on a creature lying dead goes through the body; one that came apart leaves no body. `QGCharacter_Search` (slot
+0x2C, message 0x1C) does the rest, and a room may call it: `QGCharacter_ApplyCommand` opens the page (`QGSearchPage_ctor`, 0x46B910) when the last word of the creature's record is set and it has not been
gone through (+0x5B8), and otherwise says line 121 of message tree 160 (175/8), or 122 for one still in a fighting posture. Either way it is then
marked, and takes no more clicks.

The page holds, by model, a sum of money and up to a few things, some of them by chance, and then what the creature carries. All of it is the hero's
as the page is made, up to nine entries; its one button (line 1 of the tree) only puts it away. The port lists it as the rows of a menu
(`src/roomsearch.cpp`). The body then fades from sight over three seconds (the model's slot +0x44).

**Bodies after leaving.** A search clears the field that keeps the creature in the world (+0x390, as fleeing does; (?)), so its body is gone on return.
The others stay: `QGRoom_dtor` (0x49F2B0) only takes things of kind 2, and only in the sixteen rooms of the table at 0x50E298, out of the world
when a room is left, not characters.

The port does the same for the world's creatures (`keepBody`, `layBodies`): where one fell is remembered and saved (state version 14), and on
entering the room it is made again, dead before the room's code sees it, and laid there on the last frame of its dying once that code has run. A
room that gives it health again has it up and alive. Creatures the rooms make for themselves are left to the rooms.

## The rooms' side

A character's second base takes: +0xE8 attitude (see **The attitude**), +0xA0 fight, +0xA4 stop. Rooms install callbacks in it,
and do so in most monster rooms: +0x320 `(character, target)` may refuse a fight (passed the primary pointer), +0x324
`(character, blow, arg)` may swallow or change a blow, +0x32C `(character)` may refuse a death (both passed the second base).

The hero has the same say, set on the player (`g_app` +0x144, +0x33C from its first base): several rooms put one there. It is asked as the
hero's fall ends, just before the death screen (`QGAnimCtl_Execute`), so whatever took the last of the health. 1 is the usual screen; 0 means
the room has seen to it, with a screen of its own (room 565), a scene that ends on one (room 735) or no death at all: in Hades (room 570) the
price of a life is the hero's own, after which the room halves their Vitality and gets them up, working the new health out from the figures it
reads in the hero's condition object (16 stats from +8, the maximum health at +0x48).

The hero has the same say, set on the player (`g_app` +0x144, +0x33C from its first base): several rooms put one there. It is asked as the
hero's fall ends, just before the death screen (`QGAnimCtl_Execute`), so whatever took the last of the health. 1 is the usual screen; 0 means
the room has seen to it, with a screen of its own (room 565), a scene that ends on one (room 735) or no death at all: in Hades (room 570) the
price of a life is the hero's own, after which the room halves their Vitality and gets them up, working the new health out from the figures it
reads in the hero's condition object (16 stats from +8, the maximum health at +0x48).

## Spells

Spells and paladin abilities are items (type 10), so the pack can hold them and their names are among the item texts (tree 101).
Ids: 18C7C Open, 7D Fetch, 7E Trigger, 7F Force Bolt, 80 Flame Dart, 81 Frost Bite, 82 Lightning Ball, 83 Dazzle, 84 Calm, 85 Hide,
86 Glide, 87 Detect Magic, 88 Levitate, 89 Reversal, 8A Protection, 8B Resistance, 8C Aura, 8D Juggling Lights, 8E Summon Staff,
8F Zap, 90 Whirlwind, 91 Augment, 92 RIP, 93 Boom, 94 Fascination, 95 Thermonuclear Blast, 96 Dragon Fire, 97 First Aid, 98 Shrink;
18CE0 Heal, CE1 Honor Shield, CE2 Magic Ward, CE3 Destroy Undead, CE4 Peace, CE5 Sense Aura, CE6 Holy Strength, CE7 Awe.

Spell records (0x55E778, 32 bytes, from 0x18C7B): id, cost, cost per level, levels, factor. A new mage's levels are at 0x556698.
`QGHeroChar_SpellStrength` (0x4C4B90) gives the value and duration of each, `QGHeroChar_CanCast` (0x4C48F0) the cost of the paladin's
abilities. `sub_44DA50` carries a cast out, `sub_4CB860` hands the spell to one target or to everyone, and the target takes it in
`QGCharacter_UseItemOn` (0x4CA120) or, for monsters, `sub_4CB050`.

| Spell | What it does |
|---|---|
| Force Bolt, Flame Dart, Lightning Ball | a bolt at one target; Reversal sends it back |
| Frost Bite, Dragon Fire | hurt every creature (?: where the original applies the damage was not found) |
| Boom | hurts those within 20 ft |
| Thermonuclear Blast | 20000 to everyone, the caster too |
| Dazzle, Fascination, Whirlwind | hold the target; the whirlwind also does 10 a second, to those within 10 ft of it too |
| Calm, Peace | a creature that has not been hurt stops fighting |
| Awe | creatures stop for a while, longer the more honourable the hero (?: the original has them cower or flee) |
| Shrink | by the record's word 12: resisted, flight, or a smaller creature that hits half as hard (below) |
| Hide | creatures lose sight of the hero until a blow or a spell |
| Zap | charges the weapon: the next blow does that much more |
| Augment | the next spell is that much stronger |
| First Aid, Heal | give health back |
| Destroy Undead | a blow to models 83-85 only |
| Protection, Honor Shield | halve what is taken (quarter, from a shot) |
| Resistance, Magic Ward | against elemental blows: scale them down; spend stamina instead of health |
| Reversal, Aura | send bolts back; keep the undead from draining |
| Holy Strength | adds half the stamina to Strength |

Open, Fetch, Trigger, Glide, Detect Magic, Levitate, Juggling Lights and Summon Staff do nothing by themselves. They are aimed at a thing, and
when the casting is done the room hears of it as it hears of a key item used there (the spell's item: verb = its name's number, event 15), so the
room's code or its lines say what comes of it. A fighting spell aimed at something that is no foe does the same.

Levitate and Juggling Lights cast at nothing work on the hero, as timed effects the rooms can ask about (hero slot +0x50; +0x4C sets one). A
levitating hero can only look: walking, handling things and fighting say line 107, casting line 98 (`QGClick_Dispatch`, `QGClick_KeyItemCheck`).
The original's way down was not found (the effect lasts some 16 minutes); in the port casting Levitate again sets the hero down (?). The hero is
not drawn, so the viewer circles the lights before the eyes.

In the port a mage knows the spells the original gives a new one; any spell item carried counts as learned (?).

## The paladin's gifts

Puzzle points raise Honor, and `QGHeroChar_AwardPoints` then walks a table (0x510468, 20 bytes: item, Honor needed, story flag, two
words naming the lines that announce it (tree 0, noun 1, verb 8), stamina): what is reached is given, what is no longer reached is
taken back, the ability item deleted.

| Honor | Gift | Flag |
|---|---|---|
| 250 | the paladin's sword in place of the plain one | 0x145 |
| 275 | Heal | 0x146 |
| 300 | a sense of danger (a flag only) | 0x14C |
| 325 | Honor Shield | 0x148 |
| 350 | Magic Ward | 0x149 |
| 375 | Destroy Undead | 0x144 |
| 400 | Peace | 0x14A |
| 425 | Sense Aura | 0x14B |
| 450 | Holy Strength | 0x147 |
| 475 | Awe | 0x143 |

The port also walks it when a new paladin is made (?), who with 300 Honor starts with the sword, Heal and the sense of danger.

## Monsters' magic, shots and drains

A monster record's word 14 points to what it casts: count, whether it reverses bolts, and up to three (spell, level). Its level is
scaled by (difficulty + 221) / 256 (`sub_42E5C0`) and its strength follows the hero's formula. Monsters are unharmed by the elemental
spells of their own list. Word 15 is what it throws or shoots. It casts or shoots when due from between 6 and 50 ft; up close only if it has no blow of its own.

The hero's wards (`QGHeroChar_ReceiveBlow`, 0x4C4300): Fire Proofing against fire, Resistance, Magic Ward, Poison Cure against poison.

Once a second (`sub_4C2AE0`) the whirlwind batters what it holds, and models 83 and 85 within 15 ft of a hero without Aura drain
stamina (8 and 4).

**Where magic fails** (`QGClick_KeyItemCheck`, 0x456C10). Not while levitating. Detect Magic and the paladin's abilities always work. Anything
else is refused in the rooms listed at 0x50A260 (240, 250, 270, 280, 290, 310, 340, 350, 355, 370, 380, 400, 470, 770), and with a weapon past the
daggers in hand (items over 0x18AF9, the Magic Staff 0x18B75 apart), except for Zap. ?: the port counts a weapon as in hand when the player chose it.

**Spells made of particles.** The area spells 0x18C81 (Frost Bite), 0x18C96 (Dragon Fire), 0x18D44 to 0x18D48, 0x18D4C, 0x18D4D and 0x18D4E
do nothing when cast: `QGSpell_Execute` makes an effect that pours out particles every frame (`Particles` slots +0x24 to +0x44), a few of which carry
damage. `Particles_Update` adds each such particle's damage for every millisecond it is within 10 ft of a point 5 ft up a character and still
coming closer (+0x350, in 65536ths of a point; the closing test is d·v < -0.05), and the whole points are taken off as a blow (`sub_421A00`). So
whoever is in the way burns, friend or foe.

| spell | begins | lasts | emitter | from and towards |
|---|---|---|---|---|
| 18C81 Frost Bite | after 600 ms | the spell's time | +0x24 (+0x28 the same) | 0.4 ft ahead and 6 up, at the target's aim point |
| 18D4E | at once | the spell's time | +0x2C | the same from 5 up |
| 18D44, 45, 46 | at once | the spell's time | +0x30 | part 20, 7, 33 of the caster: (1, -0.7, 0.35) to (0, -0.9, 0.35) |
| 18D47 (the dragon's breath) | at once | the spell's time | +0x34 | part 10: (0, 0.5, -0.4) to (0, -0.5, -0.9) |
| 18D4C | at once | the spell's time | +0x40 | part 3: (0, 0, -30) to (0, -1, -30) |
| 18D4D | at once | the spell's time | +0x44 | part 10: (0, 0.5, -0.4) to (0, -0.5, -0.7) |
| 18C96 Dragon Fire, 18D48 | after 426 ms | 3 s | +0x38, +0x3C | the summoned dragon: (0, 0.5, -0.4) to (0, -0.5, -0.85) |

The points are in the part's own units, placed by model slot +0x1C. The aim point is 4.5 ft above a creature's feet, 4 above the hero's. A cone
keeps its direction as its caster sees it, and turns with it. Every frame a cone gets `dt >> 2` as its count and a spray `dt >> 1`.

**The particle** (`g_sys_5687A0`, 1024 records of 0x108 bytes): shape at +4 (0 one pixel, written opaque; 1 a line from where it was to where it
is; 2 a glow of the radius at +0xB8 feet, weight 1 - (d/r)²; 3 and 4 rings), motion at +5 (1 turning about an axis, 2 drag, 3 burning), fade at +6,
life in ms at +8, colour +0x10, place +0x28, velocity +0x40, acceleration +0x58 (feet and ms). Lines and glows are added to the picture; all are
tested against the depth map, and none is drawn within 5 ft of the eye.

**The emitters** draw their numbers from `QGApp` slot +0x0C (0 to n inclusive). All the spells' start up to 1.275 of the direction ahead and live
1 to 1.5 s; one particle in 32 rounds carries the damage. A cone is a white (+0x2C: yellow) dot and a glow a round, at 0.03 (dir + spread) ft/ms;
+0x34 to +0x44 a dot, a line and two glows at 30 ft/s the way of the direction, scattered by 3e-5 ft/ms a part; +0x30 a green dot and glow that
also fall (5e-5 ft/ms²).

**The other emitters** (vtable slots; p a place, v a velocity or direction):

| slot | (arguments) | what | used by |
|---|---|---|---|
| +0x00, +0x04 | (p, [rgb], n) | a burst of dots and glows | blows, effect 0xC8 |
| +0x08, +0x0C | (p, rgb, double, n) | sparks every way; +0x08's fall | Lightning Ball's hit; rooms, effects |
| +0x10 | (p, n) | sand | |
| +0x14, +0x1C | (p, [v], n) | bubbles: rising and dragged; every way | animations |
| +0x18 | (p, n) | motes drifting up | |
| +0x20 | (p, n, rgb) | a shower of sparks | rooms 210, 760 to 762 |
| +0x48 | (p, v, rgb, n) | a wake of glows that go out | a thrown 0x18C93, in orange |
| +0x4C, +0x50 | (p, v, [rgb], n) | a trail | fragments |
| +0x54 | (p, v, n) | smoke | Flame Dart |
| +0x58, +0x5C | (p, v, n) | a coil about a flight, yellow or blue | Force Bolt (+0x5C) |
| +0x60 | (p, v, n) | bubbles in a wake | |
| +0x64 | (p, v, 4 doubles) | 64 dots winding about a line | |
| +0x68 | (p, v, rgb) | streaks round a ring across a flight | Force Bolt's and Flame Dart's hits |
| +0x6C, +0x70 | (p, ms) | a whirlwind of dust, or of bubbles | Whirlwind (0x18C90, 0x18D4B) |
| +0x74 | (p, v, n) | falling drops | |
| +0x78, +0x7C | (p, rgb) | a burst of magic; an implosion | |
| +0x80 | (p) | twinkles | |
| +0x84 | (actor, rgb) | a shower of twinkles over someone | First Aid (1, .5, .5), Heal (1, .5, 1), a mana potion (0, .3, 1) |
| +0x88 | (from, to, -, n) | dots along a line | Fetch |
| +0x8C | (p, rgb, n) | falling glows | |
| +0x90 | (p) | an explosion | thrown 0x18B1A to 0x18B1F |

Some spells show a single particle, still and growing as it goes out, made in `QGSpell_Execute`: Calm and Honor Shield a glow 3.5 ft above
their subject, Dazzle (after 750 ms) and Reversal a grey ring, Zap (`sub_44D4E0`) a white glow at the weapon.

**Update.** A particle waits out its delay (+0xC), unmoved and undrawn. Fade 1 takes its strength (+0xB0) down over the last 200 ms, 2 reads
it from a table at a place (+0xC0) that runs 0.256 a millisecond (1, up to 11 around 128: a twinkle), 3 is 1 with the size growing 0.025 ft a
millisecond. Motion 1 turns place and velocity about an axis (+0x70, +0x88) at +0xA0 radians a millisecond, 2 slows the velocity across the
ground by +0xA8 parts a millisecond. A ring (shape 3) adds `1 - |d²/size² - 1/2| * phase` where that is positive, `d` being how near the line of
sight passes its middle; shape 4 is the same half as wide.

`src/particles.cpp` has every emitter, and `tools/particles_check.py` compares them, as made and after some frames, number for number with the
original's, run under the unicorn emulator by `tools/particles_probe.py`. Rooms call them through `QGGame` +0x6C (`particleCall`).

**Effects over time** (`src/effects.cpp`, stepped once a frame from `Game::update`; what spells and rooms ask for is in `src/roomfx.cpp`). The
particles they shed live on their own; those they hold in place are made anew every frame.

| what | original | in the port |
|---|---|---|
| Fascination, Juggling Lights: three lights circling with a trail each, bursting at the end | `sub_441CA0`, `sub_4426A0` | over the creature 6 s; over the hero |
| Lightning Ball: eight short arcs about the ball; a flash at the staff | `sub_4B2530`, `sub_443110` | the flash needs item 0x151 carried |
| Fetch: a line out to the thing in a second and back | `sub_447C10` | the thing is taken as it turns |
| Open: a green ring where it lands, after 750 ms | `sub_448AE0` | |
| Thermonuclear Blast: a ball of sparks flies out, draws lightning and goes off | `sub_44AA20` | its damage comes with the blast |
| a dodged Force Bolt: 16 blue glows | `ForceBolt_Fizzle` | only when a creature dodges |
| rooms: glows, shells, arcs, drops (`QGGame` +0x204..+0x228; script slots 0x168, 0x1B4, 0x1B8, 0x1EC) | `sub_444870`, `sub_445060`, `sub_441B20` | |

The port's choices: the arcs and trails are drawn as streak particles; the circling lights are glows (the original draws small models, object
800, with ribbons); the shake of an arc is simpler; `QGGame` +0x21C always puts up the wide shell (the original picks the tall one by a
condition).

Not ported: the splash of a thrown thing in water or lava (the port's thrown things never land on the ground); the wake of bubbles or sand
behind monsters' missiles; 0x18D49's sparks (the port never casts it); the shells about a hero under a lasting spell (not seen in first
person); Lightning Ball's ribbon; the sparks of Levitate and Hide.

The dragon Dragon Fire calls up (`QGDragonFire_Tick`, 0x446F70; `QGDragonFire2_Tick`) is model 694, the head and neck of one, at 0.03 ft a unit,
20 ft short of the target's aim point on the caster's side and 8 ft above it. It appears over 250 ms, fading in to half see-through, draws back
through its frames at one every 8 ms, breathes for 3 s from frame 22 on, holding frame 50, and fades again as it plays the rest.

The port does this in `startStream` / `updateStreams` / `pourStream` (table `kStreams`) and `burnNear`. Its choices: it emits every 33 ms (the
original once a frame, so how much a spell does depends on the frame rate (?)); only creatures of the other side, or fighting, burn; the hero with
no target of their own aims at the nearest creature that is fighting; a breath swept to one side (below) is the spray turned about the dragon;
without the models (the headless checks) a spray leaves from 5 ft up, level. A creature is unharmed by the elemental spells of its own list.

## Poison and the hero's tick

Poisoning is the hero's method +0xDC (0x4C5F00): an amount and a dose, adding up in the hero with story flag 0x172; a Poison Cure
effect is used up instead. No monster's blow was found to do it, but the room scripts call it: with 0 to ask whether the hero is
poisoned, and room 230 once with all of the hero's health. Rooms read health (+0x4C) and stamina (+0x50) straight from the hero object. The hero's own tick (`sub_4C6080`,
every third second) takes the dose off as a poison blow until the amount is used up. Taking the Poison Cure pill clears the flag and
guards for a while. The rest of that tick (stamina, loads, swimming, meals, sleep) is in [hero.md](hero.md).

## Throwing

A dagger or spear from the pack is thrown (`Y` in the viewer) and used up, up to 40 ft. Whether it lands is a Throwing check, its
damage that of a blow with the thing thrown (?: both).

What is thrown or shot, the hero's and the monsters' alike, flies as the model of the item (the class at vtable 0x50EF78): 100 ft a second
(+0xE8), from 4.45 ft above the thrower's feet to where the target stood (?: the height). Daggers 0x18AF6..0x18AF9 and items 0x18B1A..0x18B1F
and 0x18B4D turn over at 0.02 radians a millisecond (0x50EC88, `sub_4B4040`); spears go point first. An arrow (0x18C93) is model 712.
It takes effect when it arrives.

## Potions and gear

Pills and potions (`QGHeroChar_OnClickEvent`): healing 100 or 1000, stamina 200 or all of it, mana 100 or 1000; refused when full.
Poison Cure and Fire Proofing last five minutes (?).

The hero wears the best weapon, shield, armour and helm carried, or what was chosen: pick one from the pack and click on the empty
scene. Saved games keep the choice (save version 6).

## Choices the port makes (?)

* The difficulty starts at 35, the default of the game's preferences (config +0xC0); the control panel changes it.
* Who starts a fight unprovoked: monsters not of the townsfolk's side, in rooms 500 and up, within 60 feet, unless the room gives them a kind below
  4 (the original's own rule is under **The attitude**: the port neither waits to be noticed nor limits how many).
* The hero is drawn only during a fight, and walks only to reach a foe.
* A dead monster is back when the room is entered again, unless the room's own flags keep it away.
* Force Bolt, Flame Dart and Lightning Ball fly, at the original's 60 feet a second (0x5098C8) from 4.45 feet above the caster's feet, and
  take effect when they arrive. A creature decides whether to step aside as the bolt leaves; the hero avoids one by being in a side step when
  it lands. Force Bolt winds a blue coil as it goes and Flame Dart smokes, and both splash where they hit; Lightning Ball, whose arcs the port
  does not draw, has the port's plain trail and ends in the original's sparks.
