/*
 * Fights in RoomEngine: which characters are monsters, when they fight, how they move and strike, and what the hero's strikes, blocks and dodges
 * do to them. The figures and the damage rules are the game's (combat.h); the strikes land where the animations' timelines put them.
 *
 * The original's behaviour code (sub_427340 and what it calls) is a large state machine of character commands. What is here is much smaller and
 * only takes over its thresholds: a monster walks up until it is within reach, strikes at its interval, and between strikes now and then guards or
 * steps aside (sub_42C1A0); those that can cast or shoot sometimes do that instead. When a monster starts a fight unprovoked is the port's own rule (engage()). See docs/combat.md.
 */
#include "roomengine.h"
#include "npcseq.h"
#include <algorithm>
#include <iterator>
#include <math.h>
#include <stdio.h>

namespace {
enum {
	// sequence states of the fighters' classes
	kStateStand = 0, kStateDrawWeapon = 13, kStateAttack = 15, kStateGuard = 16, kStateUnguard = 17, kStateHit = 18, kStateDie = 22,
	kStateStepRight = 5, kStateStepLeft = 6, kStateCast = 8, kStateThrow = 11,
	kStateBreath = 21, kStateTakeOff = 26, kStateLand = 27,   // the dragon's own
	// a character, from its first base: the room's callbacks (the engagement one is passed this pointer, the others the second base) and place
	kOnEngage = 0x330, kOnBlow = 0x334, kOnDeath = 0x33C, kCharPosition = 0x40,
	kBlowSize = 0x30, kObjSecondary = 0x10,
	kDeadWordFlag = 247,            // story word 0xAC, bit 23: character 0x45 has died
	kUnderWaterFlag = 551,          // a blow taken there is halved
	kRingOfBlows = 0x18B3B,         // the ring that adds to every blow and throw; here carrying it is wearing it
	kFirstAttackMs = 1500, kGuardMs = 1000, kStepMs = 900, kActionTimeoutMs = 4000, kHeroLingerMs = 3000,
	kTickMs = 1000, kCastPauseMs = 2500,
	kStatHonor = 5, kStatThrowing = 11, kStatHealth = 16, kStatStamina = 17, kStatMana = 18,
	kWraith = 83, kDrainer = 85, kLearnedLevel = 200,
	kDragon = 100,
	kFlyingBlock = 4,               // the block of the standing sequence, and the posture, of a creature in the air
	kFlyingAnim = 17
};
const double kHeroRadius = 1.25, kHeroReach = 2.0, kHeroRun = 6.5, kReachSlack = 1.0;
// how near (feet) a hostile monster notices the hero: the port's choice
const double kNoticeRange = 60.0;
const double kPi = 3.14159265358979323846;
// the monsters' distances and angle: near enough to circle rather than charge, the reach of a shot, and what counts as before them
const double kCloseRange = 6.0, kShotRange = 50.0, kFacingArc = 3 * kPi / 8;
/* The dragon (QGMonster_IdleTick): how high it flies (the sequences' 0x3FD entries raise and lower it by as much), how long it stays on the ground,
 * and what it looks for when it breathes: those within kBreathNear are counted to either side, those out to kBreathFar may be aimed at. */
const double kFlightHeight = 8.4, kBreathNear = 8.0, kBreathFar = 30.0, kBreathArc = 1.5, kBreathSweep = 0.5;
const double kShrunk = 0.4;                 // what Shrink leaves of a creature's size (0x5108C8)
const uint32_t kPerchSpec = 0x40008CA0;     // 36 seconds, a quarter either way
const uint32_t kNever = 0xFFFFFFFF;
const double kGiveUpRange = 150.0;   // further off than this a creature that keeps its distance does nothing
const uint32_t kWalkLimitMs = 10000; // ours: a walk that gets nowhere is given up
// a guard: how far it sees and to either side, how near it takes a weapon amiss and how far round, how far it turns to follow the hero
const double kSightRange = 50.0, kSightArc = 1.0, kWarnRange = 8.0, kWarnArc = 1.178, kWatchRange = 20.0, kWatchSlack = 0.589;
/* One with a post: how far from it it lets itself be drawn (and how far off the hero must be before it goes back), how near it must be to have got
 * back, and how far off the hero it still turns to watch (sub_42B580). */
const double kPostRange = 25.0, kPostSlack = 0.5, kPostWatch = 30.0;
// an area attacker's four attacks, by the way each goes from the way it faces, and how wide each is to either side
const double kAttackCentres[4] = {-kPi / 8, kPi / 8, 2.35, -2.35}, kAttackArc = kPi / 3;
const int kWarningTree = 160, kWarningNoun = 175, kWarningVerb = 8, kWarningCond = 110;   // the guard's line
// how far a thrown weapon carries, how close Boom and the whirlwind take people, and how close the undead must be to drain
const double kThrowRange = 40.0, kBoomRange = 20.0, kWhirlwindRange = 10.0, kDrainRange = 15.0;
// what can be thrown, the first carried goes first
const int kThrowables[] = {0x18AF6, 0x18AF7, 0x18AF8, 0x18AF9, 0x18AFD, 0x18AFE, 0x18AFF, 0x18B00};
const int kCombatSpells[] = {
	combat::kForceBolt, combat::kFlameDart, combat::kFrostBite, combat::kLightningBall, combat::kDazzle, combat::kCalm, combat::kHide,
	combat::kReversal, combat::kProtection, combat::kResistance, combat::kAura, combat::kZap, combat::kWhirlwind, combat::kAugment,
	combat::kBoom, combat::kFascination, combat::kThermonuclear, combat::kDragonFire, combat::kFirstAid, combat::kShrink,
	combat::kHeal, combat::kHonorShield, combat::kMagicWard, combat::kDestroyUndead, combat::kPeace, combat::kHolyStrength, combat::kAwe,
	combat::kOpen, combat::kFetch, combat::kTrigger, combat::kGlide, combat::kDetectMagic, combat::kLevitate, combat::kJugglingLights,
	combat::kSummonStaff
};
const uint32_t kHeroModels[3] = {10, 20, 25};   // fighter (and paladin), mage, thief: monsters 1 to 3 are the same figures
const double kBoltSpeed = 0.06;                 // feet per ms (0x5098C8)
const double kBoltHeight = 4.45;                // above the feet of who casts it (0x5098B8)
const uint32_t kWatchEveryMs = 200, kDodgeWithinMs = 350;
const double kThrowSpeed = 0.1;                 // feet per ms, what is thrown or shot (0x50EF78, +0xE8)
const double kThrowSpin = 0.02;                 // radians per ms it turns over (0x50EC88); an arrow does not
const int kArrow = 0x18C93, kArrowModel = 712, kItemModels = 0x18A24;
const int kFirstBomb = 0x18B1A, kLastBomb = 0x18B1F;      // thrown, they burst
const int kDustDevil = 0x18D4B;                           // the monsters' whirlwind

/// Daggers, stones and the like turn over as they fly; spears and arrows go point first.
bool spins(int item) {
	return (item >= 0x18AF6 && item <= 0x18AF9) || item == 0x18B4D || (item >= 0x18B1A && item <= 0x18B1F);
}

/// The colour of a bolt: the one the original bursts it in where it lands.
const double *boltColour(int spell) {
	static const double kForce[3] = {0.25, 0.4, 0.5}, kFlame[3] = {0.5, 0.5, 0.2}, kLightning[3] = {0.2, 0.8, 1.0}, kFrost[3] = {0.6, 0.75, 0.9}, kBlaze[3] = {1.0, 0.5, 0.1};
	if (spell == combat::kFrostBite)
		return kFrost;
	if (spell == combat::kDragonFire || spell == 0x18D47 || spell == 0x18D48 || spell == 0x18D4E)
		return kBlaze;
	return spell == combat::kFlameDart ? kFlame : spell == combat::kLightningBall ? kLightning : kForce;
}

/* The spells made of particles. QGSpell_Execute makes an effect for each, which pours particles from its caster for as long as the spell lasts
 * (Particles slots +0x24 to +0x44); Particles_Update burns whoever one of them is near and still coming closer. */
enum StreamAim {
	kCone,              ///< from just ahead of its caster, at where its target stood when it began, turning with it
	kFromModel,         ///< from one point of its caster's model towards another
	kFromAfar           ///< the same from the dragon the spell calls up, short of the target
};
struct StreamKind {
	int spell;
	uint32_t delayMs, forMs;     ///< before it begins; how long it lasts, 0 as long as the spell
	StreamAim aim;
	int part;                    ///< of the model, and the two points in that part's own units
	double from[3], to[3];
	double up;                   ///< a cone: how high it starts
};
const StreamKind kStreams[] = {
	{combat::kFrostBite, 600, 0, kCone, 0, {0, 0, 0}, {0, 0, 0}, 6.0},
	{combat::kDragonFire, 426, 3000, kFromAfar, 0, {0, 0.5, -0.4}, {0, -0.5, -0.85}, 0},
	{0x18D44, 0, 0, kFromModel, 20, {1.0, -0.7, 0.35}, {0, -0.9, 0.35}, 0},
	{0x18D45, 0, 0, kFromModel, 7, {1.0, -0.7, 0.35}, {0, -0.9, 0.35}, 0},
	{0x18D46, 0, 0, kFromModel, 33, {1.0, -0.7, 0.35}, {0, -0.9, 0.35}, 0},
	{0x18D47, 0, 0, kFromModel, 10, {0, 0.5, -0.4}, {0, -0.5, -0.9}, 0},
	{0x18D48, 426, 3000, kFromAfar, 0, {0, 0.5, -0.4}, {0, -0.5, -0.85}, 0},
	{0x18D4C, 0, 0, kFromModel, 3, {0, 0, -30.0}, {0, -1.0, -30.0}, 0},
	{0x18D4D, 0, 0, kFromModel, 10, {0, 0.5, -0.4}, {0, -0.5, -0.7}, 0},
	{0x18D4E, 0, 0, kCone, 0, {0, 0, 0}, {0, 0, 0}, 5.0}
};
const StreamKind *streamKind(int spell) {
	for (const StreamKind &k : kStreams)
		if (k.spell == spell)
			return &k;
	return 0;
}
// a burning particle's reach (Particles_Update): this far from the middle of a body, that high, while the distance is still closing
const double kBurnReach = 10.0, kBurnCentre = 5.0, kBurnClosing = -0.05;
const double kConeAhead = 0.4, kAimAt = 4.5, kAimAtHero = 4.0;
const uint32_t kStreamStepMs = 33;     // ASSUMPTION: the original emits once a frame; the port takes 30 frames a second
/* The dragon Dragon Fire calls up (QGDragonFire_Tick): model 694, 20 ft short of the target and 8 up. It appears over 250 ms, half see-through,
 * draws its head back a frame every 8 ms, breathes while it goes on to frame 50, and fades again. */
const uint32_t kSummonedModel = 694, kSummonedFrameMs = 8, kSummonedBreathing = 50, kSummonedFadeMs = 250;
const double kSummonedBack = 20.0, kSummonedUp = 8.0, kSummonedScale = 0.03, kSummonedFade = 0.002;

double along(const double a[3], const double b[3]) {
	return hypot(b[0] - a[0], b[1] - a[1]);
}

double facing(const double from[3], const double to[3]) {
	return atan2(to[1] - from[1], to[0] - from[0]);
}

/// The bolts that fly at one target, which Reversal can send back.
bool isProjectile(int spell) {
	return spell == combat::kForceBolt || spell == combat::kFlameDart || spell == combat::kLightningBall;
}

/// The attack of state 15 the hero makes with `weapon` (sub_4B0340); `second` is the other of the two.
int heroAttackBlock(int weapon, bool second) {
	if (weapon >= 0x18AF6 && weapon <= 0x18AF9)
		return second ? 2 : 1;
	if ((weapon >= 0x18AFD && weapon <= 0x18B00) || weapon == 0x18B06)
		return second ? 4 : 3;
	if (weapon >= 0x18B01 && weapon <= 0x18B05)
		return second ? 2 : 0;
	if (weapon == 0x18B07 || weapon == 0x18B08 || weapon == 0x18B5E)
		return second ? 8 : 7;
	if (weapon == 0x18B75)
		return second ? 1 : 0;
	return second ? 10 : 9;
}

int blocksOf(const GameActor &a, int state) {
	return a.seq.states && a.seq.states[state].blocks ? a.seq.states[state].numBlocks : 0;
}
} // End of anonymous namespace

double Foe::radius() const {
	return (roomRadius > 0 ? roomRadius : combat::classData(npcSeqClass(model)).radius) * (effects.count(combat::kShrink) ? kShrunk : 1);
}

double Foe::reach() const {
	return combat::classData(npcSeqClass(model)).reach;
}

const Foe *RoomEngine::foe(size_t index) const {
	if (index >= _people.size())
		return 0;
	for (const Foe &f : _foes)
		if (f.obj == _people[index].obj)
			return &f;
	return 0;
}

Foe *RoomEngine::foeOf(uint32_t obj) {
	for (Foe &f : _foes)
		if (f.obj == obj || f.obj + kObjSecondary == obj)
			return &f;
	return 0;
}

/* The object at QGCharacter +0x608 (sub-vtable slot +0xD8): sixteen statistics from +8, the health limit at +0x48, health at +0x4C and, at +0x158,
 * the character it belongs to, which is left empty here: rooms only test it before working the limit out again. */
uint32_t RoomEngine::statsOf(uint32_t character) {
	const Foe *f = foeOf(character);
	uint32_t &object = _statsObjects[character];
	if (!object) {
		object = make(kVmVoice, 0x160);
		for (int i = 0; i < 16; i++)
			write32(object + 8 + 4 * i, f ? (uint32_t)f->monster.stats.value[i] : 300);
		write32(object + 0x48, f ? (uint32_t)f->monster.health : 300);
	}
	write32(object + 0x4C, f ? (uint32_t)f->health : 300);
	return object;
}

bool RoomEngine::setStatsHealth(uint32_t object, int health) {
	for (const std::pair<const uint32_t, uint32_t> &entry : _statsObjects) {
		if (entry.second != object)
			continue;
		const int limit = (int)read32(object + 0x48);
		health = std::max(0, std::min(health, limit));
		write32(object + 0x4C, (uint32_t)health);
		if (Foe *f = foeOf(entry.first)) {
			f->monster.health = limit;
			f->health = health;
			if (!health && f->monster.side) {    // a companion that did not live through it: the room lays them out
				f->dead = true;
				f->fighting = false;
			}
		}
		return true;
	}
	return false;
}

std::vector<std::string> RoomEngine::takeCombatLog() {
	std::vector<std::string> log;
	log.swap(_combatLog);
	return log;
}

bool RoomEngine::fighting() const {
	for (const Foe &f : _foes)
		if (f.fighting && !f.dead)
			return true;
	return false;
}

/// A character has been made: if its model is a monster's, it can fight.
void RoomEngine::addFoe(const RoomPerson &p) {
	if (!combat::monsterNumber(p.model))
		return;
	const GameActor &a = _world->actors()[p.actor - 1];
	Foe f = Foe();
	f.obj = p.obj;
	f.actor = p.actor;
	f.model = p.model;
	f.monster = combat::makeMonster(p.model, npcSeqClass(p.model), _difficulty, blocksOf(a, kStateStepRight) > 0,
	                                (_stats.classFlags & Hero::kThief) != 0);
	f.health = f.monster.health;
	f.canAttack = blocksOf(a, kStateAttack) > 0;
	f.spell = 0;
	f.verse = kGraveVerse;
	f.sightArc = kSightArc;
	_foes.push_back(f);
}

/// Start a fight. The room may refuse (its callback).
void RoomEngine::engage(Foe &f) {
	if (f.fighting || f.dead)
		return;
	const uint32_t fn = read32(f.obj + kOnEngage);
	if (isCode(fn) && !(call(fn, 0, 2, f.obj, _hero + kObjSecondary) & 0xFF))
		return;
	f.fighting = true;
	f.calm = false;
	f.nextAttackMs = _clock + kFirstAttackMs;
	_world->endIdleCycle(f.actor);
	if (f.canAttack)
		act(f.actor, kStateDrawWeapon, 0, &f.action, &f.actionUntilMs);
	showHero();
}

/// Play state `state` of an actor's class; false if it has none.
bool RoomEngine::act(int actor, int state, int block, int *action, uint32_t *untilMs) {
	const GameActor &a = _world->actors()[actor - 1];
	const int blocks = blocksOf(a, state);
	if (!blocks)
		return false;
	_world->stopActor(actor);
	_world->seqStart(actor, state, std::min(block, blocks - 1));
	*action = state;
	*untilMs = _clock + kActionTimeoutMs;
	return true;
}

/// An action that has run out returns the actor to standing.
void RoomEngine::settle(int actor, int *action, uint32_t *untilMs, int stance) {
	if (!*action || *action == kStateDie)
		return;
	const GameActor &a = _world->actors()[actor - 1];
	const uint32_t startMs = *untilMs - kActionTimeoutMs;
	bool over = a.seq.speed == 0 || a.seq.state != *action || _clock >= *untilMs;
	if (*action == kStateGuard)                 // the guard stays up a while, holding its last frame
		over = _clock >= startMs + kGuardMs;
	else if (*action == kStateStepLeft || *action == kStateStepRight)   // the step's frames go round until it is stopped
		over = _clock >= startMs + kStepMs;
	if (!over)
		return;
	if (*action == kStateGuard && act(actor, kStateUnguard, 0, action, untilMs))
		return;
	_world->seqStart(actor, kStateStand, stance);
	*action = 0;
}

/// The hero is only drawn while there is a fight.
void RoomEngine::showHero() {
	if (_heroActor || !_world)
		return;
	const uint32_t model = kHeroModels[(_stats.classFlags & Hero::kMage) ? 1 : (_stats.classFlags & Hero::kThief) ? 2 : 0];
	double pos[3];
	heroPosition(pos);
	_heroActor = _world->spawnActor(model, -1);
	_world->setActorClass(_heroActor, npcSeqClass(model));
	_world->setActorPresent(_heroActor, true);
	_world->placeActor(_heroActor, pos, 0);
	_world->seqStart(_heroActor, kStateStand, 0);
	_heroAction = 0;
}

uint32_t RoomEngine::heroModel() const {
	return _heroActor ? _world->actors()[_heroActor - 1].objId : 0;
}

void RoomEngine::heroPosition(double pos[3]) const {
	for (int i = 0; i < 3; i++)
		pos[i] = readDouble(_player + kCharPosition + 8 * i);
}

bool RoomEngine::wear(int item) {
	const ItemInfo *info = Inventory::info(item);
	if (!info || info->type < 2 || info->type > 5 || !_inventory.find(item))
		return false;
	_worn[info->type - 2] = item;
	return true;
}

bool RoomEngine::isWorn(int item) const {
	const ItemInfo *info = Inventory::info(item);
	return info && info->type >= 2 && info->type <= 5 && equipped(info->type) == item;
}

/// The piece of one type (2 weapon, 3 shield, 4 armour, 5 helm) the hero has on: the one chosen, else the best carried; 0 none.
int RoomEngine::equipped(int type) const {
	for (const ItemStack &s : _inventory.items())
		if (s.id == _worn[type - 2])
			return s.id;
	int best = 0, bestPower = -1;
	for (const ItemStack &s : _inventory.items()) {
		const ItemInfo *info = Inventory::info(s.id);
		if (info && info->type == type && info->power > bestPower) {
			best = s.id;
			bestPower = info->power;
		}
	}
	return best;
}

/// What the hero's gear takes off a blow (sub_4C4230).
int RoomEngine::heroArmour() const {
	int bonus, power, armour = 5;
	const int worn = equipped(4);
	if (worn) {
		combat::weaponData(worn, &bonus, &power);
		armour = power ? power : 5;
	}
	for (int type : {
	            3, 5
	        }) {
		combat::weaponData(equipped(type), &bonus, &power);
		armour += power;
	}
	return armour;
}

/* A flinch does not hold the hero up: the command for it has the priority of the others (byte_5083F0), so the next one replaces it. */
bool RoomEngine::heroBusy() const {
	return (_heroAction != 0 && _heroAction != kStateHit) || _heroStrike != 0 || _heroSpell != 0 || _heroThrown != 0;
}

bool RoomEngine::heroHas(int spell) const {
	const auto it = _effects.find(spell);
	return it != _effects.end() && _clock < it->second;
}

bool RoomEngine::underSpell(const Foe &f, int spell) const {
	const auto it = f.effects.find(spell);
	return it != f.effects.end() && _clock < it->second;
}

bool RoomEngine::heroAttack(size_t index, bool second) {
	// a blow may also be struck out of a guard or a step aside, though not out of another blow (QGCharacter_OnClickEvent)
	const bool loose = (_heroAction == kStateGuard || _heroAction == kStateUnguard || _heroAction == kStateStepLeft ||
	                    _heroAction == kStateStepRight) && !_heroStrike && !_heroSpell && !_heroThrown;
	if (!_room || heroDead() || index >= _people.size() || (heroBusy() && !loose))
		return false;
	Foe *f = foeOf(_people[index].obj);
	if (!f || f->dead)
		return false;
	if (loose || _heroAction == kStateHit)
		_heroAction = 0;
	_effects.erase(combat::kHide);
	engage(*f);
	showHero();
	_heroTarget = f->obj;
	_heroStrike = second ? 2 : 1;       // made as soon as the foe is in reach
	return true;
}

bool RoomEngine::heroThrow(size_t index) {
	if (!_room || heroDead() || index >= _people.size() || heroBusy())
		return false;
	Foe *f = foeOf(_people[index].obj);
	double hero[3], at[3], yaw;
	heroPosition(hero);
	if (!f || f->dead || !_world->actorPlace(f->actor, at, &yaw) || along(hero, at) > kThrowRange)
		return false;
	int item = 0;
	for (int id : kThrowables)
		if (!item && _inventory.find(id))
			item = id;
	if (!item)
		return false;
	_effects.erase(combat::kHide);
	engage(*f);
	showHero();
	_heroTarget = f->obj;
	_heroThrown = item;
	_inventory.add(item, -1);
	_world->placeActor(_heroActor, hero, facing(hero, at));
	if (!act(_heroActor, kStateThrow, 0, &_heroAction, &_heroUntilMs))
		_world->strikes.push_back(std::make_pair(_heroActor, 0));      // no animation for it: it is thrown at once
	return true;
}

bool RoomEngine::heroGuard() {
	if (!_room || heroDead() || heroBusy())
		return false;
	showHero();
	return act(_heroActor, kStateGuard, 0, &_heroAction, &_heroUntilMs);
}

bool RoomEngine::heroDodge(bool left) {
	if (!_room || heroDead() || heroBusy())
		return false;
	showHero();
	return act(_heroActor, left ? kStateStepLeft : kStateStepRight, 0, &_heroAction, &_heroUntilMs);
}

int RoomEngine::spellLevel(int spell) const {
	const combat::Ability *a = combat::ability(spell);
	if (a) {
		// each comes with its story flag, set by Honor (paladinGifts)
		return (_stats.classFlags & Hero::kPaladin) && flag(a->flag) ? 1 : 0;
	}
	const combat::SpellData *d = combat::spellData(spell);
	if (!d || std::find(std::begin(kCombatSpells), std::end(kCombatSpells), spell) == std::end(kCombatSpells))
		return 0;
	// a learned spell is one the pack holds (the port's way of saying it); a new mage starts with some
	bool learned = false;
	for (const ItemStack &item : _inventory.items())
		learned |= item.id == spell;
	if (learned)
		return std::max((int)kLearnedLevel, d->mageLevel);
	return (_stats.classFlags & Hero::kMage) ? d->mageLevel : 0;
}

std::vector<int> RoomEngine::knownSpells() const {
	std::vector<int> known;
	for (int spell : kCombatSpells)
		if (spellLevel(spell))
			known.push_back(spell);
	return known;
}

/*
 * QGClick_KeyItemCheck: no casting while levitating. Detect Magic and the paladin's abilities always work; other magic fails in a warded room
 * (the list at 0x50A260) and with a weapon bigger than a dagger in hand, but for the Zap spell, which is for that weapon, and with the Magic
 * Staff. The port takes "in hand" to be a weapon the player has chosen.
 */
bool RoomEngine::magicRefused(int spell) {
	const int kWarded[] = {240, 250, 270, 280, 290, 310, 340, 350, 355, 370, 380, 400, 470, 770};
	const int kLargestDagger = 0x18AF9, kMagicStaff = 0x18B75;
	if (heroHas(combat::kLevitate)) {
		systemLine(98);
		return true;
	}
	if (spell == combat::kDetectMagic || combat::ability(spell))
		return false;
	if (_options.magicLimits && std::find(std::begin(kWarded), std::end(kWarded), _number) != std::end(kWarded)) {
		systemLine(73);
		return true;
	}
	if (_worn[0] > kLargestDagger && _worn[0] != kMagicStaff && spell != combat::kZap && equipped(2) == _worn[0]) {
		systemLine(68);
		return true;
	}
	return false;
}

bool RoomEngine::heroCastAt(int spell, int noun, int index) {
	if (!_room || heroDead() || heroBusy() || !spellLevel(spell) || combat::ability(spell) || combat::isSelfSpell(spell) ||
	        combat::isAreaSpell(spell))
		return false;
	const bool person = index >= 0 && index < (int)_people.size();
	const int cost = combat::spellData(spell)->cost;
	if ((!person && noun <= 0) || _mana < cost)
		return false;
	if (magicRefused(spell))
		return false;
	_effects.erase(combat::kHide);
	showHero();
	_heroSpell = spell;
	_heroSpellCost = cost;
	_spellNoun = person ? 0 : noun;
	_spellPerson = person ? _people[index].obj : 0;
	useMana(cost);
	double hero[3], at[3], yaw;
	heroPosition(hero);
	if (person && _world->actorPlace(_people[index].actor, at, &yaw))
		_world->placeActor(_heroActor, hero, facing(hero, at));
	if (!act(_heroActor, kStateCast, 0, &_heroAction, &_heroUntilMs))
		spellArrives(spell);
	return true;
}

/// The spell has reached the thing it was cast at: to the room it is the spell's item used there.
void RoomEngine::spellArrives(int spell) {
	const int noun = _spellNoun;
	const uint32_t person = _spellPerson;
	_heroSpell = _spellNoun = 0;
	_spellPerson = 0;
	for (size_t i = 0; person && i < _people.size(); i++)
		if (_people[i].obj == person) {
			if (!useItemOn(i, spell) && spell == combat::kFetch && _people[i].item)
				clickPerson(i, 13);       // fetched is taken (the port's reading)
			return;
		}
	if (noun <= 0 || useItem(spell, noun))
		return;
	// the room leaves it to the words
	const int number = contextTree();
	const QgmTree *t = number ? _client->tree(number) : 0;
	if (t)
		sayLine(number, noun, qgmFind(*t, noun, itemVerb(spell), 0, 1) ? itemVerb(spell) : 0xB5, 0, later(0));
}

bool RoomEngine::heroCast(int spell, size_t index) {
	if (!_room || heroDead() || heroBusy() || !spellLevel(spell) || (combat::isUtilitySpell(spell) && !combat::isBodySpell(spell)))
		return false;
	if (heroHas(combat::kLevitate) && spell == combat::kLevitate) {       // the port's way down
		_effects.erase(spell);
		_combatLog.push_back("you settle to the ground");
		return true;
	}
	if (magicRefused(spell))
		return false;
	_spellNoun = 0;
	_spellPerson = 0;
	const bool able = combat::ability(spell) != 0;
	const int cost = able ? combat::abilityCost(spell, _stamina, maxStat(kStatHealth) - _health, _stats.value[kStatHonor]) :
	                 combat::spellData(spell)->cost;
	if (cost < 0 || (spell == combat::kHeal && !cost) || (!able && _mana < cost))
		return false;
	Foe *target = 0;
	if (!combat::isSelfSpell(spell) && !combat::isAreaSpell(spell) && !combat::isBodySpell(spell)) {
		target = index < _people.size() ? foeOf(_people[index].obj) : 0;
		if (!target || target->dead)
			return false;
		if (spell == combat::kDestroyUndead && (target->model < kWraith || target->model > kDrainer))
			return false;
		_heroTarget = target->obj;
	}
	if (!combat::isSelfSpell(spell) && spell != combat::kCalm && spell != combat::kPeace && spell != combat::kAwe) {
		_effects.erase(combat::kHide);
		if (target)
			engage(*target);
	}
	showHero();
	_heroSpell = spell;
	_heroSpellCost = cost;
	if (able)
		useStamina(cost);
	else
		useMana(cost);
	double hero[3], at[3], yaw;
	heroPosition(hero);
	if (target && _world->actorPlace(target->actor, at, &yaw))
		_world->placeActor(_heroActor, hero, facing(hero, at));
	if (!act(_heroActor, kStateCast, 0, &_heroAction, &_heroUntilMs))
		releaseSpell();                         // no casting animation: it happens at once
	return true;
}

/// The casting animation has come to the point where the spell goes.
void RoomEngine::releaseSpell() {
	const int spell = _heroSpell;
	_heroSpell = 0;
	if (!spell)
		return;
	if (_spellNoun || _spellPerson) {
		if (!sendSpell(spell))
			spellArrives(spell);
		return;
	}
	const combat::Random rnd = [this](uint32_t n) {
		return random(n);
	};
	combat::SpellStrength s;
	if (combat::ability(spell)) {
		s = combat::abilityStrength(spell, _heroSpellCost, _stamina, _stats.value[kStatHonor]);
	} else {
		s = combat::spellStrength(spell, spellLevel(spell), _difficulty, rnd);
		if (_augment && spell != combat::kAugment) {
			s.value += _augment;
			_augment = 0;
		}
	}

	double own[3];
	heroPosition(own);
	// those that show where the hero stands: above their head, or at the middle of them
	if (spell == combat::kHonorShield)
		spellFlash(spell, own, 3.5);
	else if (spell == combat::kReversal || spell == combat::kZap)
		spellFlash(spell, own, kAimAtHero);

	switch (spell) {
	case combat::kFirstAid:
	case combat::kHeal: {
		static const double kAid[3] = {1.0, 0.5, 0.5}, kHealing[3] = {1.0, 0.5, 1.0};
		_world->emitParticles(0x84, own, spell == combat::kHeal ? kHealing : kAid);
		hurtHero(-s.value);
		_combatLog.push_back("you feel better");
		return;
	}
	case combat::kZap:
		_heroCharge = s.value;
		_combatLog.push_back("your weapon crackles");
		return;
	case combat::kAugment:
		_augment = s.value;
		_combatLog.push_back("your magic swells");
		return;
	case combat::kHide:
		_effects[spell] = _clock + s.durationMs;
		for (Foe &f : _foes)
			f.fighting = false;
		_combatLog.push_back("you are hidden");
		return;
	case combat::kLevitate:
	case combat::kJugglingLights:
		_effects[spell] = _clock + s.durationMs;
		if (spell == combat::kJugglingLights)
			juggle(s.durationMs);
		_combatLog.push_back(spell == combat::kLevitate ? "you rise from the ground" : "lights dance about you");
		return;
	default:
		break;
	}
	if (combat::isSelfSpell(spell)) {
		_effects[spell] = _clock + s.durationMs;
		_combatLog.push_back(spell == combat::kProtection || spell == combat::kHonorShield ? "you are protected" : "the spell settles on you");
		return;
	}

	if (streamKind(spell)) {
		// at the nearest creature fighting, else the nearest there is (the port's choice of where the hero looks)
		double from[3], at[3], unused, best = 0;
		uint32_t target = 0;
		bool angry = false;
		heroPosition(from);
		for (const Foe &f : _foes) {
			if (f.dead || f.monster.side || !_world->actors()[f.actor - 1].present || !_world->actorPlace(f.actor, at, &unused))
				continue;
			const double d = along(at, from);
			if (!target || (f.fighting && !angry) || (f.fighting == angry && d < best)) {
				target = f.obj;
				angry = f.fighting;
				best = d;
			}
		}
		const Foe *o = foeOf(target);
		if (o && _world->actorPlace(o->actor, at, &unused))
			_world->placeActor(_heroActor, from, facing(from, at));
		startStream(spell, s, 0, target);
		return;
	}

	Foe *aimed = foeOf(_heroTarget);
	if (!combat::isAreaSpell(spell)) {
		if (!aimed || aimed->dead)
			return;
		if (isProjectile(spell)) {
			launchBolt(spell, s, 0, aimed->obj);
			return;
		}
		spellOnFoe(*aimed, spell, s);
		if (spell != combat::kWhirlwind)
			return;
	}
	if (spell == combat::kThermonuclear) {     // it goes off where it gets to, a few seconds on
		double from[3], to[3], unused;
		beforeHero(1.5, 4.5, 0, from);
		beforeHero(30.0, 4.0, 0, to);
		double hero[3], best = 0;
		heroPosition(hero);
		for (const Foe &f : _foes) {
			double at[3];
			if (f.dead || f.monster.side || !_world->actors()[f.actor - 1].present || !_world->actorPlace(f.actor, at, &unused))
				continue;
			if (!best || along(at, hero) < best) {
				best = along(at, hero);
				memcpy(to, at, sizeof to);
				to[2] += 4.0;
			}
		}
		_world->addEffect(effects::blast(from, to, [this, spell, s]() {
			areaSpell(spell, s, 0);
		}));
		return;
	}
	areaSpell(spell, s, aimed);
}

/// A spell on everyone it reaches: the creatures, and whoever else has joined the fight. `aimed` is whom a whirlwind is sent at.
void RoomEngine::areaSpell(int spell, const combat::SpellStrength &s, const Foe *aimed) {
	double hero[3], at[3], centre[3], yaw;
	heroPosition(hero);
	if (spell == combat::kWhirlwind && !_world->actorPlace(aimed->actor, centre, &yaw))
		return;
	if (spell == combat::kWhirlwind)        // a whirlwind of dust as long as the spell (sub_447690)
		_world->emitParticles(0x6C, centre, 0, 0, s.durationMs);
	for (Foe &f : _foes) {
		if (f.dead || !_world->actors()[f.actor - 1].present || (f.monster.side && !f.fighting) || !_world->actorPlace(f.actor, at, &yaw))
			continue;
		if ((spell == combat::kBoom && along(at, hero) > kBoomRange) ||
		        (spell == combat::kWhirlwind && (&f == aimed || along(at, centre) > kWhirlwindRange)))
			continue;
		spellOnFoe(f, spell, s);
	}
	if (spell == combat::kThermonuclear) {     // it takes its caster too
		const int damage = wardOff(combat::spellBlow(spell, s.value));
		char text[64];
		snprintf(text, sizeof text, "the blast takes you for %d, %d left", damage, std::max(0, _health - damage));
		_combatLog.push_back(text);
		heroHurtBy(damage, combat::spellBlow(spell, s.value).kind);
	}
}

void RoomEngine::calmFoe(Foe &f, int durationMs, const char *message) {
	f.effects[combat::kCalm] = _clock + durationMs;
	f.fighting = false;
	_world->stopActor(f.actor);
	combatMessage(f, message, 0, 0);
}

/*
 * A creature watches for what flies at it (QGMonster_IdleTick, every 200 ms). Something that has been 200 ms on its way and will reach it
 * within 350 ms (sub_423530) gets one choice: half the time it steps aside, otherwise it takes it.
 */
void RoomEngine::watchMissiles(Foe &f) {
	if (_clock < f.nextWatchMs)
		return;
	f.nextWatchMs = _clock + kWatchEveryMs;
	if (!f.fighting || f.action || underSpell(f, combat::kDazzle) || underSpell(f, combat::kWhirlwind) || underSpell(f, combat::kFascination))
		return;
	const auto soon = [&](uint32_t target, uint32_t startMs, uint32_t hitMs) {
		return target == f.obj && _clock - startMs > kWatchEveryMs && hitMs > _clock && hitMs - _clock < kDodgeWithinMs;
	};
	uint32_t hitMs = 0;
	for (const SpellBolt &b : _bolts)
		if (soon(b.target, b.startMs, b.hitMs))
			hitMs = b.hitMs;
	for (const ThrownThing &t : _thrown)
		if (soon(t.target, t.startMs, t.hitMs))
			hitMs = t.hitMs;
	if (!hitMs)
		return;
	const uint32_t left = hitMs - _clock;
	if (random(255) > 128) {
		f.nextWatchMs = hitMs + 100;
	} else if (act(f.actor, random(2) ? kStateStepRight : kStateStepLeft, 0, &f.action, &f.actionUntilMs)) {
		f.nextWatchMs = _clock + left + kWatchEveryMs;
		combatMessage(f, "%s steps out of the way", 0, 0);
	}
}

/* Shrink (in sub_4CB050): the creature's record says whether it is resisted, puts the creature to flight, or only makes it smaller, and one made
 * smaller is put to flight by the next. */
void RoomEngine::shrinkFoe(Foe &f, const combat::SpellStrength &s) {
	const int kLineTree = 0, kShrinkVerb = 188, kFlees = 151, kResisted = 152;
	const int noun = f.monster.side ? 3 : 7;     // there is a line of its own for trying it on a friend
	newMessageTree(kLineTree);
	if (!f.monster.shrinks) {
		sayLine(kLineTree, noun, kShrinkVerb, kResisted, later(0));
		return;
	}
	if (f.monster.shrinks == 1 || f.effects.count(combat::kShrink)) {
		sayLine(kLineTree, noun, kShrinkVerb, kFlees, later(0));
		rout(f);
		return;
	}
	engage(f);
	const combat::Blow blow = {combat::kElemental, 1, 10000, combat::kShrink};     // a blow of one point that nothing turns
	damageFoe(f, blow, 0);
	if (f.dead)
		return;
	f.effects[combat::kShrink] = _clock + s.durationMs;
	for (RoomPerson &p : _people)
		if (p.obj == f.obj)
			p.size = (p.size > 0 ? p.size : 1) * kShrunk;
	combatMessage(f, "%s shrinks", 0, 0);
}

/* It flees in terror (command 0x103): gone with no body left, and the room told as when one dies. */
void RoomEngine::rout(Foe &f) {
	f.dead = f.apart = true;
	f.fighting = false;
	f.action = 0;
	_world->stopActor(f.actor);
	_world->endIdleCycle(f.actor);
	_world->setActorPresent(f.actor, false);
	rememberGone(f.obj);
	const uint32_t dying = read32(f.obj + kOnDeath);
	if (isCode(dying))
		call(dying, 0, 1, f.obj + kObjSecondary);
}

/* A spell of the hero's reaching a creature (QGCharacter_UseItemOn and the monster's override sub_4CB050). */
void RoomEngine::spellOnFoe(Foe &f, int spell, const combat::SpellStrength &s) {
	double pos[3], yaw;
	if ((spell == combat::kCalm || spell == combat::kDazzle) && _world->actorPlace(f.actor, pos, &yaw))
		spellFlash(spell, pos, spell == combat::kCalm ? 3.5 : kAimAt);
	switch (spell) {
	case combat::kCalm:
	case combat::kPeace:
		if (f.health == f.monster.health)          // only one that has not been hurt can be talked down
			calmFoe(f, s.durationMs, "%s grows calm");
		return;
	case combat::kAwe:
		calmFoe(f, s.durationMs, "%s cowers");
		return;
	case combat::kDazzle:
		engage(f);
		f.effects[spell] = _clock + s.durationMs;
		combatMessage(f, "%s is dazzled", 0, 0);
		return;
	case combat::kFascination:
		f.effects[spell] = _clock + 6000;
		_world->stopActor(f.actor);
		fascinate(f, 6000);
		combatMessage(f, "%s is spellbound", 0, 0);
		return;
	case combat::kShrink:
		shrinkFoe(f, s);
		return;
	case combat::kWhirlwind:
		engage(f);
		f.effects[spell] = _clock + s.durationMs;
		combatMessage(f, "the whirlwind takes %s", 0, 0);
		return;
	default:
		break;
	}
	const combat::Blow blow = combat::spellBlow(spell, s.value);
	const combat::MonsterMagic *magic = combat::monsterMagic(f.model);
	if (magic) {
		for (int i = 0; i < magic->count; i++)
			if (magic->spells[i].spell == spell && blow.kind == combat::kElemental) {
				combatMessage(f, "%s is unharmed by its own magic", 0, 0);
				return;
			}
		if (magic->reversal && isProjectile(spell)) {
			combatMessage(f, "your spell comes back off %s", 0, 0);
			launchBolt(spell, s, f.obj, 0);
			return;
		}
	}
	engage(f);
	damageFoe(f, blow, "your spell hits %s for %d, %d left");
}

/// What the hero's wards leave of a blow that is no strike (QGHeroChar_ReceiveBlow).
int RoomEngine::wardOff(const combat::Blow &blow) {
	int damage = blow.damage;
	if (blow.kind == combat::kPoison)
		return heroHas(combat::kPoisonCure) ? 0 : damage;
	if (blow.kind == combat::kFire && heroHas(combat::kFireProofing))
		damage = blow.weapon == 0x18D47 ? damage * 2 / 5 : damage / 4;
	if (heroHas(combat::kResistance) && combat::resistanceCovers(blow.weapon))
		damage = (int)(damage * (spellLevel(combat::kResistance) * 0.0015));    // (sic) a better spell lets more through
	if (heroHas(combat::kMagicWard)) {
		const int budget = 2 * _stamina;
		if (budget >= damage) {
			setHeroStat(kStatStamina, _stamina - damage / 2);
			return 0;
		}
		damage -= budget;
		setHeroStat(kStatStamina, 0);
		_effects.erase(combat::kMagicWard);
	}
	return damage;
}

int RoomEngine::heroReceive(combat::Blow blow, bool guarded) {
	const combat::Random rnd = [this](uint32_t n) {
		return random(n);
	};
	const bool physical = blow.kind == combat::kStrike || blow.kind == combat::kMissile;
	if (blow.kind != combat::kExhaust && skillCheck(4, 0, 0))                    // Luck
		blow.attack -= _stats.value[4] / 8;
	if (physical) {
		if (random(100) < 35 && skillCheck(7, 0, 0))   // a parry
			blow.attack -= _stats.value[7] / 2;
		if (blow.damage > 0)
			blow.damage = std::max(1, blow.damage - (heroArmour() >> (blow.kind == combat::kMissile ? 2 : 1)));
		if (heroHas(combat::kProtection) || heroHas(combat::kHonorShield))
			blow.damage /= blow.kind == combat::kMissile ? 4 : 2;
	} else {
		blow.damage = wardOff(blow);
	}
	if (flag(kUnderWaterFlag))
		blow.damage /= 2;
	if (!physical)
		return blow.damage;
	combat::Stats mine = {};
	for (int i = 0; i < 16; i++)
		mine.value[i] = _stats.value[i];
	return combat::receiveBlow(mine, blow, 0, guarded, rnd);
}

void RoomEngine::roomBlow(uint32_t record, int verse) {
	const combat::Blow blow = {(int)read32(record), (int)read32(record + 4), (int)read32(record + 8), (int)read32(record + 0x24)};
	if (!blow.kind || heroDead())
		return;
	const bool guarded = (blow.kind == combat::kStrike || blow.kind == combat::kMissile) && _heroAction == kStateGuard;
	const int damage = heroReceive(blow, guarded);
	write32(record + 4, damage);
	if (damage > 0)
		showHero();
	heroHurtBy(damage, guarded ? 0 : blow.kind, verse);
}

/// Take the damage off the hero, and see whether that was the end. `kind` is the blow's, 0 for one that is not to make them flinch.
void RoomEngine::heroHurtBy(int damage, int kind, int verse) {
	if (!heroDead())
		_deathVerse = verse;
	hurtHero(damage);
	if (!_health) {
		_combatLog.push_back("you have died");
		if (_heroActor)
			act(_heroActor, kStateDie, damage >= 40 ? 1 : 0, &_heroAction, &_heroUntilMs);
		_heroAction = kStateDie;
		_heroStrike = _heroSpell = _heroThrown = 0;
		for (Foe &o : _foes)
			o.fighting = false;
	} else if (_heroActor && !_heroStrike && !_heroSpell && !_heroThrown && _heroAction != kStateHit) {
		/* sub_42D860: any blow or shot that hurts makes the hero flinch, which breaks off the blow they were striking; magic only
		   when it hurts enough, and a bolt half the time */
		const bool body = kind == combat::kStrike || kind == combat::kMissile;
		if (body ? damage > 0 : kind && kind <= 4 && damage > 10 && (kind != 4 || random(256) > 128))
			act(_heroActor, kStateHit, 0, &_heroAction, &_heroUntilMs);
	}
}

void RoomEngine::spellOnHero(Foe &f, int spell, const combat::SpellStrength &s) {
	if (heroDead())
		return;
	combat::Blow blow = combat::spellBlow(spell, s.value);
	if (heroHas(combat::kReversal) && isProjectile(spell)) {
		combatMessage(f, "the spell turns back on %s", 0, 0);
		damageFoe(f, blow, "it hits %s for %d, %d left");
		return;
	}
	showHero();
	if (spell == kDustDevil) {
		double at[3];
		heroPosition(at);
		_world->emitParticles(0x6C, at, 0, 0, s.durationMs);
	}
	const int damage = wardOff(blow);
	heroHurtBy(damage, blow.kind);
	combatMessage(f, "magic from %s hits you for %d, %d left", damage, _health);
}

/// A creature's spell goes (sub_42E5C0).
void RoomEngine::releaseFoeSpell(Foe &f) {
	const int spell = f.spell;
	f.spell = 0;
	const combat::MonsterMagic *magic = combat::monsterMagic(f.model);
	if (!spell || !magic || f.dead || !f.fighting || heroDead() || (f.monster.side && !f.against))
		return;
	for (int i = 0; i < magic->count; i++)
		if (magic->spells[i].spell == spell) {
			const int level = (_difficulty + 0xDD) * magic->spells[i].level >> 8;
			const combat::SpellStrength s = combat::spellStrength(spell, level, _difficulty, [this](uint32_t n) {
				return random(n);
			});
			if (streamKind(spell))
				startStream(spell, s, f.obj, f.against);
			else if (isProjectile(spell))
				launchBolt(spell, s, f.obj, f.against);
			else if (!f.against)
				spellOnHero(f, spell, s);
			return;
		}
}

void RoomEngine::launchBolt(int spell, const combat::SpellStrength &s, uint32_t caster, uint32_t target) {
	SpellBolt b = {spell, s, caster, target, {0, 0, 0}, {0, 0, 0}, _clock, _clock, _clock, 0};
	b.id = ++_boltIds;
	Foe *from = caster ? foeOf(caster) : 0, *to = target ? foeOf(target) : 0;
	double hero[3], yaw;
	heroPosition(hero);
	for (int i = 0; i < 3; i++)
		b.from[i] = b.to[i] = hero[i];
	if (from)
		_world->actorPlace(from->actor, b.from, &yaw);
	if (to) {
		_world->actorPlace(to->actor, b.to, &yaw);
		engage(*to);
	}
	b.from[2] += kBoltHeight;
	b.to[2] += kBoltHeight;
	const double gap = hypot(along(b.from, b.to), b.to[2] - b.from[2]);
	b.hitMs = _clock + std::max(1u, (uint32_t)(gap / kBoltSpeed));
	_bolts.push_back(b);
	boltEffects(b);
}

void RoomEngine::startStream(int spell, const combat::SpellStrength &s, uint32_t caster, uint32_t target) {
	const StreamKind &kind = *streamKind(spell);
	Foe *by = foeOf(caster), *at = foeOf(target);
	double pos[3], goal[3], yaw = 0, unused;
	if (!_world->actorPlace(by ? by->actor : _heroActor, pos, &yaw))
		return;
	SpellStream b = SpellStream();
	b.caster = caster;
	b.spell = b.burnsAs = spell;
	b.value = s.value;
	b.id = ++_castings;
	b.stepMs = _clock;
	b.fromMs = _clock + kind.delayMs;
	b.endMs = b.fromMs + (kind.forMs ? kind.forMs : s.durationMs);
	heroPosition(goal);
	goal[2] += kAimAtHero;
	if (at && _world->actorPlace(at->actor, goal, &unused))
		goal[2] += kAimAt;
	else if (!by) {          // the hero with nobody to aim at casts straight ahead
		goal[0] = pos[0] + cos(yaw) * kSummonedBack;
		goal[1] = pos[1] + sin(yaw) * kSummonedBack;
		goal[2] = pos[2] + (kind.aim == kCone ? kind.up : kAimAt);
	}

	// a cone keeps its direction as its caster sees it, and so turns with it
	const double start[3] = {pos[0] + cos(yaw) *kConeAhead, pos[1] + sin(yaw) *kConeAhead, pos[2] + kind.up};
	const double d[3] = {goal[0] - start[0], goal[1] - start[1], goal[2] - start[2]};
	const double length = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
	b.aim[0] = length > 0 ? (d[0] * cos(yaw) + d[1] * sin(yaw)) / length : 1;
	b.aim[1] = length > 0 ? (d[1] * cos(yaw) - d[0] * sin(yaw)) / length : 0;
	b.aim[2] = length > 0 ? d[2] / length : 0;

	// the dragon hangs short of the target, on the caster's side of it
	const double gap = hypot(goal[0] - pos[0], goal[1] - pos[1]);
	b.way[0] = gap > 0 ? (goal[0] - pos[0]) / gap : cos(yaw);
	b.way[1] = gap > 0 ? (goal[1] - pos[1]) / gap : sin(yaw);
	for (int a = 0; a < 2; a++)
		b.from[a] = goal[a] - b.way[a] * kSummonedBack;
	b.from[2] = goal[2] + kSummonedUp;
	b.turn = by ? by->sweep : 0;
	_streams.push_back(b);
	_world->burnHook = [this](const Particle & p, uint32_t dt) {
		burnNear(p, dt);
	};
}

bool RoomEngine::summonedDragon(const SpellStream &b, uint32_t at, GameFlyer &d) const {
	if (at >= b.endMs + kSummonedFadeMs)
		return false;
	d = GameFlyer();
	d.objId = kSummonedModel;
	for (int a = 0; a < 3; a++)
		d.pos[a] = b.from[a];
	d.yaw = atan2(b.way[1], b.way[0]);
	d.unitsPerFoot = 1 / kSummonedScale;
	d.atOrigin = true;
	const uint32_t since = at - (b.fromMs - streamKind(b.spell)->delayMs);
	if (at >= b.endMs) {
		d.frame = kSummonedBreathing + (at - b.endMs) / kSummonedFrameMs;
		d.clear = 0.5 + kSummonedFade * (at - b.endMs);
	} else if (since < kSummonedFadeMs) {
		d.clear = 1.0 - kSummonedFade * since;
	} else {
		d.frame = std::min((since - kSummonedFadeMs) / kSummonedFrameMs, kSummonedBreathing);
		d.clear = 0.5;
	}
	return true;
}

void RoomEngine::pourStream(SpellStream &b, const double pos[3], double yaw) {
	const StreamKind &kind = *streamKind(b.spell);
	particles::Pool &pool = _world->particlePool();
	const size_t first = pool.size();
	double from[3], to[3], dir[3];
	if (kind.aim == kCone) {
		from[0] = pos[0] + cos(yaw) * kConeAhead;
		from[1] = pos[1] + sin(yaw) * kConeAhead;
		from[2] = pos[2] + kind.up;
		dir[0] = b.aim[0] * cos(yaw) - b.aim[1] * sin(yaw);
		dir[1] = b.aim[0] * sin(yaw) + b.aim[1] * cos(yaw);
		dir[2] = b.aim[2];
		particles::cone(pool, _world->particleRandom(), b.spell, from, dir, b.value, kStreamStepMs >> 2);
	} else {
		bool placed = false;
		GameFlyer dragon;
		if (kind.aim == kFromAfar)
			placed = summonedDragon(b, b.stepMs, dragon) && _world->flyerPoint && _world->flyerPoint(dragon, kind.part, kind.from, from) &&
			         _world->flyerPoint(dragon, kind.part, kind.to, to);
		else {
			const Foe *f = foeOf(b.caster);
			const int actor = f ? f->actor : _heroActor;
			placed = _world->actorPoint && _world->actorPoint(actor, kind.part, kind.from, from) && _world->actorPoint(actor, kind.part, kind.to, to);
		}
		if (!placed) {       // with no models to go by (the headless checks): from in front of whoever it is, level
			const double way = kind.aim == kFromAfar ? atan2(b.way[1], b.way[0]) : yaw;
			for (int a = 0; a < 3; a++)
				from[a] = kind.aim == kFromAfar ? b.from[a] : pos[a];
			if (kind.aim != kFromAfar)
				from[2] += kBurnCentre;
			to[0] = from[0] + cos(way);
			to[1] = from[1] + sin(way);
			to[2] = from[2] - (kind.aim == kFromAfar ? 0.3 : 0.0);
		}
		for (int a = 0; a < 3; a++)
			dir[a] = to[a] - from[a];
		if (kind.aim == kFromModel && b.turn != 0) {   // a breath swept to one side
			const double x = from[0] - pos[0], y = from[1] - pos[1], c = cos(b.turn), s = sin(b.turn), dx = dir[0];
			from[0] = pos[0] + x * c - y * s;
			from[1] = pos[1] + x * s + y * c;
			dir[0] = dx * c - dir[1] * s;
			dir[1] = dx * s + dir[1] * c;
		}
		particles::spray(pool, _world->particleRandom(), b.spell, from, dir, b.value, kStreamStepMs >> 1);
	}
	for (size_t i = first; i < pool.size(); i++)
		pool[i].owner = b.id;
}

void RoomEngine::burnNear(const Particle &p, uint32_t dt) {
	SpellStream *b = 0;
	for (SpellStream &s : _streams)
		if (s.id == p.owner)
			b = &s;
	if (!b || heroDead())
		return;
	b->burnsAs = p.spell;
	const auto reaches = [&p](const double at[3]) {
		const double d[3] = {p.pos[0] - at[0], p.pos[1] - at[1], p.pos[2] - at[2] - kBurnCentre};
		return d[0] * d[0] + d[1] * d[1] + d[2] * d[2] <= kBurnReach * kBurnReach &&
		       d[0] * p.vel[0] + d[1] * p.vel[1] + d[2] * p.vel[2] < kBurnClosing;
	};
	double at[3], unused;
	heroPosition(at);
	if (reaches(at)) {
		_heroBurn += p.damage * dt;
		_heroBurnBy = p.owner;
	}
	for (Foe &o : _foes) {
		if (o.obj == b->caster || o.dead || !_world->actors()[o.actor - 1].present || (o.monster.side && !o.fighting) ||
		        !_world->actorPlace(o.actor, at, &unused) || !reaches(at))
			continue;
		o.burn += p.damage * dt;
		o.burnBy = p.owner;
	}
}

/* What has burnt a creature is taken off as a blow, which its room may change and its own kind of magic does not do at all. */
void RoomEngine::burnFoe(uint32_t obj, SpellStream &stream) {
	Foe *f = foeOf(obj);
	if (!f || f->dead)
		return;
	const combat::Blow blow = combat::spellBlow(stream.burnsAs, (int)(f->burn >> 16));
	f->burn &= 0xFFFF;
	const combat::MonsterMagic *magic = combat::monsterMagic(f->model);
	for (int i = 0; magic && i < magic->count; i++)
		if (magic->spells[i].spell == stream.burnsAs && blow.kind == combat::kElemental)
			return;
	const Foe *by = foeOf(stream.caster);
	if (!by || by->monster.side)
		engage(*f);
	stream.burnt[obj] += damageFoe(*f, blow, 0, by);
}

/* It pours from its caster for as long as the spell lasts. A particle burns whoever it is near while it is still coming closer; what has burnt is
 * taken off as whole points, each time as a blow of its own for the wards to work on. */
void RoomEngine::updateStreams() {
	for (size_t i = 0; i < _streams.size();) {
		SpellStream &b = _streams[i];
		const StreamKind &kind = *streamKind(b.spell);
		double pos[3] = {0, 0, 0}, yaw = 0;
		Foe *f = foeOf(b.caster);
		const bool cast = b.caster ? f && !f->dead && _world->actorPlace(f->actor, pos, &yaw) : _world->actorPlace(_heroActor, pos, &yaw);
		for (; b.stepMs <= _clock && !heroDead(); b.stepMs += kStreamStepMs)
			if (cast && b.stepMs >= b.fromMs && b.stepMs < b.endMs)
				pourStream(b, pos, yaw);
		std::vector<uint32_t> burning;
		for (const Foe &o : _foes)
			if (o.burnBy == b.id && o.burn >= 0x10000 && !o.dead)
				burning.push_back(o.obj);
		for (uint32_t obj : burning)
			burnFoe(obj, b);
		if (_heroBurnBy == b.id && _heroBurn >= 0x10000 && !heroDead()) {
			const int damage = wardOff(combat::spellBlow(b.burnsAs, (int)(_heroBurn >> 16)));
			_heroBurn &= 0xFFFF;
			if (damage > 0) {
				showHero();
				heroHurtBy(damage, b.burnt.count(0) ? 0 : combat::spellBlow(b.burnsAs, damage).kind);
				b.burnt[0] += damage;
			}
		}
		bool leaving = false;
		GameFlyer dragon;
		if (kind.aim == kFromAfar && cast && !heroDead() && summonedDragon(b, _clock, dragon)) {
			_world->flyers.push_back(dragon);
			leaving = true;
		}
		bool spent = true;          // none of its particles is still in the air
		for (const Particle &p : _world->particles())
			spent = spent && p.owner != b.id;
		if (heroDead() || (spent && !leaving && (!cast || _clock >= b.endMs))) {
			for (const auto &hurt : b.burnt) {
				const Foe *o = foeOf(hurt.first);
				if (!hurt.first && f)
					combatMessage(*f, "magic from %s burns you for %d, %d left", hurt.second, _health);
				else if (o)
					combatMessage(*o, b.caster ? "%s is burnt for %d, %d left" : "your spell burns %s for %d, %d left", hurt.second, o->health);
			}
			if (b.burnt.empty() && f)
				combatMessage(*f, "the magic of %s does not reach you", 0, 0);
			else if (b.burnt.empty())
				_combatLog.push_back("your spell reaches nobody");
			_streams.erase(_streams.begin() + i);
		} else
			i++;
	}
}

/*
 * A thing thrown or shot flies to where its target stands as it leaves and takes effect there. ASSUMPTION: a throw of the hero's lands on a
 * Throwing check and is otherwise figured like a strike with what was thrown.
 */
void RoomEngine::launchThrown(int item, uint32_t thrower, uint32_t target, int strength) {
	ThrownThing t = {item, thrower, target, strength, {0, 0, 0}, {0, 0, 0}, _clock, _clock};
	Foe *from = thrower ? foeOf(thrower) : 0, *to = target ? foeOf(target) : 0;
	double yaw;
	heroPosition(t.from);
	heroPosition(t.to);
	if (from)
		_world->actorPlace(from->actor, t.from, &yaw);
	if (to) {
		_world->actorPlace(to->actor, t.to, &yaw);
	}
	t.from[2] += kBoltHeight;
	t.to[2] += kBoltHeight;
	const double gap = hypot(along(t.from, t.to), t.to[2] - t.from[2]);
	t.hitMs = _clock + std::max(1u, (uint32_t)(gap / kThrowSpeed));
	t.trailMs = _clock;
	_thrown.push_back(t);
}

void RoomEngine::landThrown(const ThrownThing &t) {
	if (t.item >= kFirstBomb && t.item <= kLastBomb)
		_world->emitParticles(0x90, t.to);
	Foe *to = t.target ? foeOf(t.target) : 0;
	if (t.target && (!to || to->dead))
		return;
	const bool aside = to ? to->action == kStateStepLeft || to->action == kStateStepRight :
	                   _heroAction == kStateStepLeft || _heroAction == kStateStepRight;
	if (t.thrower) {                  // a creature's shot
		Foe *from = foeOf(t.thrower);
		if (!from || heroDead())
			return;
		if (to)
			strikeCreature(*from, *to, t.strength, combat::kMissile, t.item);
		else if (aside)
			combatMessage(*from, "you step out of the way of %s", 0, 0);
		else
			strikeHero(*from, t.strength, combat::kMissile, t.item);
		return;
	}
	if (!to || aside)
		return;
	if (!skillCheck(kStatThrowing, 0, 0)) {
		combatMessage(*to, "your throw misses %s", 0, 0);
		return;
	}
	combat::Stats mine = {};
	for (int i = 0; i < 16; i++)
		mine.value[i] = _stats.value[i];
	combat::Blow blow = combat::makeBlow(mine, t.item, t.strength, combat::kMissile);
	if (skillCheck(4, 0, 0))                    // Luck
		blow.attack += _stats.value[4] / 8;
	if (_inventory.find(kRingOfBlows))
		blow.damage += 5;
	damageFoe(*to, blow, "your throw hits %s for %d, %d left");
}

void RoomEngine::updateThrown() {
	std::vector<ThrownThing> arrived;
	_world->flyers.clear();
	for (size_t i = 0; i < _thrown.size();) {
		ThrownThing &t = _thrown[i];
		if (_clock >= t.hitMs) {
			arrived.push_back(t);
			_thrown.erase(_thrown.begin() + i);
			continue;
		}
		const double part = (double)(_clock - t.startMs) / (t.hitMs - t.startMs);
		GameFlyer f;
		f.objId = (uint32_t)(t.item == kArrow ? kArrowModel : t.item - kItemModels);
		for (int k = 0; k < 3; k++)
			f.pos[k] = t.from[k] + (t.to[k] - t.from[k]) * part;
		f.yaw = facing(t.from, t.to);
		f.tumble = spins(t.item) ? (_clock - t.startMs) * kThrowSpin : 0;
		f.frame = ~0u;
		f.unitsPerFoot = 12;
		_world->flyers.push_back(f);
		if (t.item == kArrow && _clock > t.trailMs) {   // an arrow burns behind it (QGThrown_Tick)
			static const double kOrange[3] = {1.0, 0.6, 0.0};
			const uint32_t ms = _clock - t.trailMs;
			double vel[3], from[3];
			for (int k = 0; k < 3; k++) {
				vel[k] = (t.to[k] - t.from[k]) / (t.hitMs - t.startMs);
				from[k] = f.pos[k] + (k == 2 ? 0.4 : 0.0);
			}
			_world->emitParticles(0x48, from, vel, kOrange, (int)(ms >> 2), 0, ms);
			t.trailMs = _clock;
		}
		i++;
	}
	// what they do may change the room, and with it the list
	for (const ThrownThing &t : arrived)
		landThrown(t);
}

/* Force Bolt and Flame Dart splash where they hit (sub_4B1460, sub_4B2120), Lightning Ball throws sparks (sub_4B2E30). */
void RoomEngine::boltBursts(int spell, const double at[3], const double vel[3]) {
	if (spell == combat::kForceBolt || spell == combat::kFlameDart)
		_world->emitParticles(0x68, at, vel, boltColour(spell));
	else if (spell == combat::kLightningBall) {
		static const double kSpark[3] = {0.2, 0.8, 1.0};
		_world->emitParticles(0x08, at, kSpark, 0, 200, 3.0);
	} else
		_world->spawnBurst(at, boltColour(spell), 200);
}

/// The one particle a spell shows where it is cast or lands (QGSpell_Execute), `up` feet above someone's place.
void RoomEngine::spellFlash(int spell, const double pos[3], double up) {
	const double at[3] = {pos[0], pos[1], pos[2] + up};
	particles::Pool &pool = _world->particlePool();
	switch (spell) {
	case combat::kHonorShield:
		particles::flash(pool, Particle::kGlow, at, 1, 1, 0, 0.1, 1, 400);
		break;
	case combat::kCalm:
		particles::flash(pool, Particle::kGlow, at, 0.6, 0.2, 1.0, 0.1, 1, 350);
		break;
	case combat::kDazzle:
		particles::flash(pool, Particle::kRing, at, 0.8, 0.8, 0.8, 0.5, 8, 1100, 750);
		break;
	case combat::kReversal:
		particles::flash(pool, Particle::kRing, at, 0.8, 0.8, 0.8, 0.5, 8, 400);
		break;
	case combat::kZap:
		particles::flash(pool, Particle::kGlow, at, 1, 1, 1, 0.1, 1, 200);
		break;
	default:
		break;
	}
}

void RoomEngine::updateBolts() {
	std::vector<SpellBolt> arrived;
	for (size_t i = 0; i < _bolts.size();) {
		SpellBolt &b = _bolts[i];
		const uint32_t now = std::min(_clock, b.hitMs);
		double pos[3], vel[3];
		for (int k = 0; k < 3; k++) {
			vel[k] = (b.to[k] - b.from[k]) / (b.hitMs - b.startMs);
			pos[k] = b.from[k] + vel[k] * (now - b.startMs);
		}
		if (now > b.trailMs) {
			// each bolt leaves its own: a blue coil, smoke, or else the plain trail, which takes half the frame time
			const uint32_t ms = now - b.trailMs;
			if (b.spell == combat::kForceBolt)
				_world->emitParticles(0x5C, pos, vel, 0, (int)ms, 0, ms);
			else if (b.spell == combat::kFlameDart)
				_world->emitParticles(0x54, pos, vel, 0, (int)(ms >> 2), 0, ms);
			else
				_world->spawnTrail(pos, vel, (ms + 1) / 2, boltColour(b.spell));
		}
		b.trailMs = now;
		if (_clock >= b.hitMs) {
			arrived.push_back(b);
			_bolts.erase(_bolts.begin() + i);
		} else
			i++;
	}
	// what they do may change the room, and with it the list
	for (const SpellBolt &b : arrived) {
		double vel[3];
		for (int k = 0; k < 3; k++)
			vel[k] = (b.to[k] - b.from[k]) / (b.hitMs - b.startMs);
		if (b.target) {
			Foe *f = foeOf(b.target);
			if (!f || f->dead)
				continue;
			if (f->action == kStateStepLeft || f->action == kStateStepRight) {
				if (b.spell == combat::kForceBolt)
					particles::fizzle(_world->particlePool(), _world->particleRandom(), b.to);
				continue;
			}
			boltBursts(b.spell, b.to, vel);
			if (const Foe *from = b.caster ? foeOf(b.caster) : 0) {     // one creature's at another
				engage(*f);
				damageFoe(*f, combat::spellBlow(b.spell, b.strength.value), "%s is hit for %d, %d left", from);
			} else {
				spellOnFoe(*f, b.spell, b.strength);
			}
		} else {
			Foe *f = foeOf(b.caster);
			if (!f || heroDead())
				continue;
			if (_heroAction == kStateStepLeft || _heroAction == kStateStepRight) {
				combatMessage(*f, "you step out of the way of %s", 0, 0);
				continue;
			}
			boltBursts(b.spell, b.to, vel);
			spellOnHero(*f, b.spell, b.strength);
		}
	}
}

/* Once a second (sub_4C2AE0): the whirlwind batters what it holds, and the undead close by sap the hero unless Aura keeps them off. */
void RoomEngine::tickEffects() {
	if (_clock < _effectTickMs)
		return;
	_effectTickMs = _clock + kTickMs;
	double hero[3], at[3], yaw;
	heroPosition(hero);
	for (Foe &f : _foes) {
		if (f.dead || !_world->actors()[f.actor - 1].present)
			continue;
		if (underSpell(f, combat::kWhirlwind)) {
			const combat::Blow blow = {combat::kWind, 10, combat::kNoRoll, combat::kWhirlwind};
			damageFoe(f, blow, "the whirlwind batters %s for %d, %d left");
		}
		if (!f.dead && (f.model == kWraith || f.model == kDrainer) && !heroDead() && !heroHas(combat::kAura) &&
		        _world->actorPlace(f.actor, at, &yaw) && along(at, hero) < kDrainRange) {
			useStamina(f.model == kWraith ? 8 : 4);
			combatMessage(f, "%s drains you", 0, 0);
		}
	}
}

/* The Mystic Magnet (QGHeroChar_OnClickEvent, 0x457503): to the inn's bedroom, entry point 4, unless the hero is there already. Its partner has to
   have been left in the chest there. */
void RoomEngine::useMagnet() {
	enum { kEntry = 4, kSound = 0xEA90, kFirstUseSkill = 0x2CF, kAlreadyThere = 0x61, kNoPartner = 0x52, kMagnet = 0x18B4A, kPartner = 0x18B4B };
	if (!_options.magnetAnywhere && !_inventory.find(kPartner, 1) && !_inventory.find(kMagnet, 1)) {
		systemLine(kNoPartner);
		return;
	}
	if (_number == _options.magnetRoom) {
		systemLine(kAlreadyThere);
		return;
	}
	useSkill(kFirstUseSkill);
	const uint32_t sound = newSound(kSound);
	if (sound)
		startSound(sound, 0);
	const RoomExitRequest exit = {_options.magnetRoom, 0, kEntry};
	_exits.push_back(exit);
}

/* The monsters' decisions (QGMonster_ThinkFight, 0x42C1A0) and how their commands run (QGMonster_TickCommand). */
void RoomEngine::liftFoe(Foe &f, double by) {
	double pos[3], yaw;
	if (!_world->actorPlace(f.actor, pos, &yaw))
		return;
	pos[2] += by;
	_world->placeActor(f.actor, pos, yaw);
	writePosition(f.obj, pos);
}

/* Whom it breathes on (QGMonster_IdleTick, kind 6): the hero if within kBreathFar and not right by it, or whichever of those after it is more
 * nearly ahead. It turns to that one; on the ground it may instead, or must with nobody to aim at, sweep its head to the side where more are
 * close by. */
bool RoomEngine::dragonBreath(Foe &f, const double pos[3], double yaw) {
	const combat::MonsterMagic *magic = combat::monsterMagic(f.model);
	if (!magic || !magic->count)
		return false;
	int left = 0, right = 0;
	bool aimed = false;
	uint32_t target = 0;
	double best = kPi, way = 0;
	const auto look = [&](const double at[3], double radius, uint32_t who) {
		const double gap = along(pos, at) - f.radius() - radius, to = facing(pos, at), rel = remainder(to - yaw, 2 * kPi);
		if (gap < kBreathNear) {
			(rel > 0 ? left : right)++;
		} else if (gap < kBreathFar && (!who || (fabs(rel) < best && fabs(rel) < kBreathArc && (!aimed || target || best > 2.0)))) {
			aimed = true;
			target = who;
			best = fabs(rel);
			way = to;
		}
	};
	double hero[3];
	heroPosition(hero);
	if (!heroDead())
		look(hero, kHeroRadius, 0);
	for (const Foe &o : _foes) {
		double at[3], unused;
		if (&o != &f && !o.dead && o.fighting && o.against == f.obj && _world->actorPlace(o.actor, at, &unused))
			look(at, o.radius(), o.obj);
	}
	const bool flying = f.flight == Foe::kFlying;
	int block = 0;
	f.sweep = 0;
	if (aimed && (!target || flying || (int)random(255) > 64)) {
		_world->stopActor(f.actor);
		_world->placeActor(f.actor, pos, way);
		f.against = target;
		block = flying ? 0 : 1;
	} else if (!flying) {
		_world->stopActor(f.actor);
		// those two swing the head as far to one side and the other (the world is the mirror of the model's space)
		block = left > right ? 3 : 2;
		f.sweep = left > right ? kBreathSweep : -kBreathSweep;
	} else {
		return false;
	}
	f.spell = magic->spells[0].spell;
	if (!act(f.actor, kStateBreath, block, &f.action, &f.actionUntilMs))
		releaseFoeSpell(f);
	return true;
}

/* It begins on the ground, fighting with teeth and tail. After half a minute or so it takes to the air, swoops two or three times as the other
 * flyers do, breathing as it draws off, and comes down again (the states 4, 8 and 0 at +0x5EC). Called only when it is free to decide. */
bool RoomEngine::dragonThink(Foe &f, const double hero[3], const double pos[3], double yaw) {
	const combat::MonsterMagic *magic = combat::monsterMagic(f.model);
	const combat::Random rnd = [this](uint32_t n) {
		return random(n);
	};
	const uint32_t spec = f.monster.attackSpec;
	switch (f.flight) {
	case Foe::kTakingOff:            // the climb is done: up it is
		f.flight = Foe::kFlying;
		liftFoe(f, kFlightHeight);
		_world->seqStart(f.actor, kStateStand, kFlyingBlock);
		f.swoops = 2 + (int)random(2);
		f.breathAtMs = kNever;
		return true;
	case Foe::kLanding:
		f.flight = Foe::kGrounded;
		f.perchUntilMs = _clock + combat::jitterTime(kPerchSpec, rnd);
		f.breathAtMs = _clock + combat::jitterTime(spec, rnd);
		return true;
	case Foe::kFlying:
		if (f.swoops <= 0) {
			_world->stopActor(f.actor);
			liftFoe(f, -kFlightHeight);       // the landing's frames begin up there
			f.flight = Foe::kLanding;
			if (!act(f.actor, kStateLand, 0, &f.action, &f.actionUntilMs))
				f.flight = Foe::kGrounded;
			return true;
		}
		if (magic && _clock >= f.breathAtMs && dragonBreath(f, pos, yaw)) {
			f.breathAtMs = kNever;
			return true;
		}
		thinkHitAndRun(f, hero, pos, yaw);
		return true;
	default:
		break;
	}
	if (!f.perchUntilMs)
		f.perchUntilMs = _clock + combat::jitterTime(kPerchSpec, rnd);
	// ASSUMPTION: its interval is shorter than a breath takes, so it is counted from when the breath is done, leaving room for a strike between
	if (!f.breathAtMs || f.breathAtMs == kNever)
		f.breathAtMs = _clock + combat::jitterTime(spec, rnd);
	if (_clock >= f.perchUntilMs) {
		_world->stopActor(f.actor);
		if (act(f.actor, kStateTakeOff, 0, &f.action, &f.actionUntilMs)) {
			f.flight = Foe::kTakingOff;
			return true;
		}
	}
	if (magic && _clock >= f.breathAtMs && dragonBreath(f, pos, yaw)) {
		f.breathAtMs = kNever;
		return true;
	}
	return false;
}

void RoomEngine::think(Foe &f, const double hero[3], double pos[3], double yaw) {
	const int kind = combat::monsterKind(f.model);
	// A guard with no post to keep does not strike back (sub_42B580).
	if (kind == combat::kGuardian) {
		const RoomPerson *p = personAt(f.obj);
		if (!p || !p->posted) {
			_world->stopActor(f.actor);
			return;
		}
	}
	const combat::MonsterMagic *magic = combat::monsterMagic(f.model);
	const combat::ClassData &data = combat::classData(npcSeqClass(f.model));
	// The class record its animation controller points to (+0x280, +0x8C in that) is the room's to write on; ours holds only what a room put there
	const uint32_t record = read32(read32(f.obj + 0x280) + 0x8C);
	f.roomRadius = record ? readDouble(record + 8) : 0;
	const combat::Random rnd = [this](uint32_t n) {
		return random(n);
	};
	const double gap = along(pos, hero) - f.radius() - kHeroRadius;
	const double towards = facing(pos, hero), off = remainder(towards - yaw, 2 * kPi);   // how far round it has to turn
	const bool inReach = f.canAttack && gap <= f.reach(), due = _clock >= f.nextAttackMs;
	const bool shoots = (magic && f.model != kDragon) || f.monster.thrown;
	if (f.model == kDragon && dragonThink(f, hero, pos, yaw))
		return;
	// an area attacker lashes out at whatever side the hero is on, without turning to it
	if (kind == combat::kAreaCaster && due && f.canAttack) {
		const int block = attackReaching(f, hero, pos, yaw);
		if (block >= 0) {
			_world->stopActor(f.actor);
			attack(f, block);
			f.nextAttackMs = _clock + combat::jitterTime(f.monster.attackSpec, rnd);
			return;
		}
	}
	const auto stand = [&]() {                   // where it is, facing the hero
		_world->stopActor(f.actor);
		_world->placeActor(f.actor, pos, towards);
	};

	// a spell or a shot: from beyond arm's length, or whenever it has nothing else to fight with
	if (due && shoots && (!f.canAttack || (gap > kCloseRange && gap < kShotRange))) {
		stand();
		f.nextAttackMs = _clock + kCastPauseMs + combat::jitterTime(f.monster.attackSpec, rnd);
		f.lastAttackMs = _clock;
		if (magic) {
			f.spell = magic->spells[random(magic->count)].spell;
			if (!act(f.actor, kStateCast, 0, &f.action, &f.actionUntilMs))
				releaseFoeSpell(f);
		} else if (!act(f.actor, kStateThrow, 0, &f.action, &f.actionUntilMs)) {
			launchThrown(f.monster.thrown, f.obj, f.against && foeOf(f.against) ? f.against : 0, 0);
		}
		return;
	}

	if ((kind == combat::kHighHitAndRun || kind == combat::kLowHitAndRun) && f.canAttack) {
		thinkHitAndRun(f, hero, pos, yaw);
		return;
	}

	if (!inReach) {
		if (!f.canAttack && shoots && gap < kShotRange) {      // a caster waits where it is for its next turn
			stand();
			return;
		}
		// close by: it circles for an opening until its attack is due, then closes in
		if (f.canAttack && gap <= kCloseRange && !due && fabs(off) <= 2.0 && data.walk > 0) {
			f.command = Foe::kCircle;
			f.circling = off < 0 ? -1 : 1;
			f.commandEndMs = f.nextAttackMs;
			f.movedMs = _clock;
			return;
		}
		if (data.run <= 0)
			return;                                            // it waits to be come at
		// it does not crowd one of its own that is just ahead of it
		for (const Foe &o : _foes) {
			double at[3], was;
			if (&o == &f || o.dead || !o.fighting || !_world->actorPlace(o.actor, at, &was))
				continue;
			const double ahead = gap - (along(at, hero) - o.radius() - kHeroRadius);
			if (ahead > 0 && ahead < f.radius() + o.radius() + 1.5 && fabs(remainder(facing(hero, at) - facing(hero, pos), 2 * kPi)) < kPi / 8) {
				stand();
				return;
			}
		}
		const double to = facing(hero, pos), keep = f.radius() + kHeroRadius + f.reach() / 2;
		const double target[3] = {hero[0] + cos(to) *keep, hero[1] + sin(to) *keep, hero[2]};
		_world->approach(f.actor, target, data.run * 1000);
		return;
	}

	stand();
	if (due) {
		if (fabs(off) > kFacingArc)    // it turns to the hero first
			return;
		attack(f);
		f.nextAttackMs = _clock + combat::jitterTime(f.monster.attackSpec, rnd);
		return;
	}
	// between attacks: with the hero before it, its character decides; with the hero at its side it may step round; behind, it turns
	int r = 256;
	if (fabs(off) < kFacingArc)
		r = (int)random(255);
	else if (f.monster.dodgeChance && fabs(off) < 3 * kPi / 4 && random(3))
		r = f.monster.dodgeChance - 1;
	uint32_t spec;
	if (r < f.monster.blockChance) {
		f.command = Foe::kGuard;
		spec = 0x400003E8;
		act(f.actor, kStateGuard, 0, &f.action, &f.actionUntilMs);
	} else if (r < f.monster.dodgeChance && data.walk > 0) {
		f.command = Foe::kCircle;
		spec = 0x400004B0;
		f.circling = off < 0 ? -1 : 1;
	} else if (r < f.monster.holdChance) {
		f.command = Foe::kHold;
		spec = 0x330004B0;
		if (_clock - f.lastAttackMs < 2000)   // having just struck, it takes its time
			f.nextAttackMs = _clock + combat::jitterTime(f.monster.attackSpec, rnd) + 1000;
	} else {
		f.command = Foe::kPause;
		spec = 0x4000012C;
	}
	uint32_t lasts = combat::jitterTime(spec, rnd);
	if (f.nextAttackMs > _clock && lasts > f.nextAttackMs - _clock)
		lasts = f.nextAttackMs - _clock;
	f.commandEndMs = _clock + lasts;
	f.movedMs = _clock;
}

void RoomEngine::attack(Foe &f, int block) {
	const combat::ClassData &data = combat::classData(npcSeqClass(f.model));
	const int blocks = blocksOf(_world->actors()[f.actor - 1], kStateAttack);
	const int attacks = data.attacks > 0 ? std::min(data.attacks, blocks) : blocks;
	f.strikeBlock = block >= 0 && block < blocks ? block : (int)random(attacks);
	if (f.flight == Foe::kFlying) {      // the flying attacks follow the others; each swoop uses one up
		if (data.attacks + data.guardAttacks <= blocks && data.guardAttacks > 0)
			f.strikeBlock = data.attacks + (int)random(data.guardAttacks);
		f.swoops--;
	}
	act(f.actor, kStateAttack, f.strikeBlock, &f.action, &f.actionUntilMs);
	f.lastAttackMs = _clock;
}

/* sub_42B580, kind 6: it counts its enemies in front to either side and behind to either side, and attacks where most are. */
int RoomEngine::attackReaching(const Foe &f, const double hero[3], const double pos[3], double yaw) const {
	const combat::ClassData &data = combat::classData(npcSeqClass(f.model));
	const double d = along(pos, hero), rel = remainder(facing(pos, hero) - yaw, 2 * kPi);
	const double radii = f.radius() + kHeroRadius;
	// with only the hero to count, the first sector that holds it is the fullest
	if (fabs(rel) <= kPi / 2) {
		if (fabs(rel) >= kPi / 4 || d >= radii + data.reach)
			return -1;
		return rel < kPi / 8 ? 0 : 1;
	}
	if (d >= radii + data.back)
		return -1;
	return rel > 0 || rel < kAttackCentres[3] ? 2 : 3;
}

bool RoomEngine::attackCatches(const Foe &f, const double hero[3], const double pos[3], double yaw) const {
	const combat::ClassData &data = combat::classData(npcSeqClass(f.model));
	const double centre = kAttackCentres[f.strikeBlock % 4];
	const double reach = fabs(centre) > kPi / 2 ? data.back : data.reach;
	return along(pos, hero) - f.radius() - kHeroRadius <= reach + kReachSlack &&
	       fabs(remainder(facing(pos, hero) - yaw - centre, 2 * kPi)) <= kAttackArc;
}

bool RoomEngine::armed() const {
	// ASSUMPTION: the hero's weapon is out once the player has taken one up from the pack
	return _worn[0] && equipped(2) == _worn[0];
}

/* sub_42B580, kind 3 with nothing to fight: it raises its guard at a drawn weapon, and otherwise turns to keep the hero in view. */
void RoomEngine::watch(Foe &f, const double hero[3], const double pos[3], double yaw) {
	const double gap = along(pos, hero) - f.radius() - kHeroRadius;
	const double towards = facing(pos, hero), off = fabs(remainder(towards - yaw, 2 * kPi));
	if (gap >= kSightRange)
		f.aware = false;
	else if (off < f.sightArc)
		f.aware = true;
	const bool warns = f.aware && gap < kWarnRange && off < kWarnArc && armed();
	if (f.action == kStateGuard) {
		if (warns)
			f.actionUntilMs = _clock + kActionTimeoutMs;    // it stays up
		else
			act(f.actor, kStateUnguard, 0, &f.action, &f.actionUntilMs);
		return;
	}
	if (f.action || !f.aware)
		return;
	if (warns) {
		if (act(f.actor, kStateGuard, 0, &f.action, &f.actionUntilMs)) {
			newMessageTree(kWarningTree);   // it may not have been asked for yet
			sayLine(kWarningTree, kWarningNoun, kWarningVerb, kWarningCond, later(0));
		}
	} else if (gap < kWatchRange && off > kWatchSlack) {
		_world->placeActor(f.actor, pos, towards);
	}
}

/*
 * sub_42B580 for a creature the room has given a post (room 460's two tritons and their queen): it goes for whoever comes within its reach; drawn too
 * far from its post it walks back; near it, it takes on a hero it has noticed and stands within 20 ft, watches one within 30, and otherwise turns the
 * way the post faces. False if it is to fight as it would anyway.
 */
bool RoomEngine::keepPost(Foe &f, const RoomPerson &p, const double hero[3], const double pos[3], double yaw) {
	// no room posts a guard: one that has not been provoked is left to watch()
	if (!f.fighting && combat::monsterKind(f.model) == combat::kGuardian)
		return false;
	const double gap = along(pos, hero) - f.radius() - kHeroRadius, away = along(pos, p.post);
	const double towards = facing(pos, hero);
	if (f.fighting || (gap < kSightRange && fabs(remainder(towards - yaw, 2 * kPi)) < f.sightArc))
		f.aware = true;                          // and it does not forget
	// one under the Calm spell still keeps to its post and watches, but starts nothing
	const bool calm = underSpell(f, combat::kCalm);
	if (gap <= f.reach() && !calm) {
		engage(f);
		return false;
	}
	if (away > kPostRange || (away > kPostSlack && gap > kPostRange)) {
		const GameActor &a = _world->actors()[f.actor - 1];
		if (!a.walking || a.path.empty() || hypot(a.path.back().x - p.post[0], a.path.back().y - p.post[1]) > kPostSlack) {
			// round what is in the way if it has a walk to show, else straight there
			const combat::ClassData &data = combat::classData(npcSeqClass(f.model));
			if (!_world->walkActorTo(f.actor, p.post, 0))
				_world->approach(f.actor, p.post, (data.walk > 0 ? data.walk : data.run) * 1000);
		}
		return true;
	}
	if (f.aware && gap < kWatchRange && !calm) {
		engage(f);
		return false;
	}
	double to = p.postYaw;
	if (f.aware && gap <= kPostWatch)
		to = towards;
	else if (f.aware && f.fighting) {           // the hero has got well away: it lets the fight go
		f.fighting = false;
		endCommand(f);
	}
	_world->stopActor(f.actor);
	if (fabs(remainder(to - yaw, 2 * kPi)) > 0.01)
		_world->placeActor(f.actor, pos, to);
	return true;
}

bool RoomEngine::walkFoe(Foe &f, const double pos[3], const double to[3], double speed) {
	const bool flying = f.flight == Foe::kFlying;      // it goes where the ground would let it walk
	const int region = _world->nav().findRegion(pos[0], pos[1], pos[2] - (flying ? kFlightHeight : 0), 1.0);
	if (region < 0 || !_world->nav().walkStraight(region, pos[0], pos[1], to[0], to[1]))
		return false;
	_world->approach(f.actor, to, speed, flying ? f.model * 100 + kFlyingAnim : 0);
	return true;
}

/* sub_42B580, the case of those that keep their distance: they run in, strike once and draw off again. */
void RoomEngine::thinkHitAndRun(Foe &f, const double hero[3], const double pos[3], double yaw) {
	const double gap = along(pos, hero) - f.radius() - kHeroRadius;
	const double towards = facing(pos, hero);
	if (gap > kGiveUpRange) {
		_world->stopActor(f.actor);
		return;
	}
	const bool low = combat::monsterKind(f.model) == combat::kLowHitAndRun || f.model == kDragon;
	f.keep = random(255) / 60.0 + (low ? 10 : 15);
	f.commandEndMs = _clock + kWalkLimitMs;
	f.movedMs = _clock;
	f.circling = remainder(yaw - towards, 2 * kPi) > 0 ? 1 : -1;

	if (gap > f.keep + 3) {
		f.command = Foe::kClose;
		return;
	}
	if (gap > 8) {
		// how often it flies past and how often it wheels round, rather than striking: the first of them on the hero is bolder
		bool first = !low;
		for (const Foe &o : _foes)
			if (&o != &f && !o.dead && o.fighting)
				first = false;
		const int passes = first ? 64 : 30, wheels = first ? 128 : 80;
		const int r = (int)random(255);
		if (r < passes) {
			f.command = Foe::kPass;
		} else if (r < wheels) {
			f.command = Foe::kOrbit;
			f.circling = random(255) < 128 ? -1 : 1;
			f.commandEndMs = _clock + combat::jitterTime(0x66001388, [this](uint32_t n) {
				return random(n);
			});
		} else {
			f.command = Foe::kDive;
		}
		return;
	}
	// close by: having just struck it draws off, otherwise it goes in
	if (_clock - f.lastAttackMs > 2000) {
		f.command = Foe::kDive;
		return;
	}
	f.command = Foe::kRetreat;
	if (f.model == kDragon)
		f.breathAtMs = _clock;        // once it has drawn off it breathes (the port's moment for it)

	// away to one side, or straight on if the hero is behind it
	const double rel = remainder(towards - yaw, 2 * kPi);
	double heading = yaw;
	if (fabs(rel) <= kPi / 2) {
		double turn = random(1023) * (kPi / 4) / 1024 + 1.7;
		if (fabs(rel) < 0.2 ? random(255) < 128 : rel > 0)
			turn -= rel;
		heading += turn;
	}
	// where that is no way to go, the best of the headings about it
	static const double kOthers[] = {0, -kPi / 4, kPi / 4, kPi / 2, -kPi / 2};
	const int region = _world->nav().findRegion(pos[0], pos[1], pos[2] - (f.flight == Foe::kFlying ? kFlightHeight : 0), 1.0);
	double best = -1;
	for (int i = 0; i < 3; i++)
		f.goal[i] = pos[i];
	const double away = f.model == kDragon ? f.keep + f.radius() : f.keep;   // clear of its own bulk, to where it can breathe
	for (double other : kOthers) {
		const double to[3] = {pos[0] + cos(heading + other) *away, pos[1] + sin(heading + other) *away, pos[2]};
		if (region < 0 || !_world->nav().walkStraight(region, pos[0], pos[1], to[0], to[1]) || along(to, hero) <= best)
			continue;
		best = along(to, hero);
		for (int i = 0; i < 3; i++)
			f.goal[i] = to[i];
		if (!other)
			break;
	}
	f.commandEndMs = _clock + 2500 + (uint32_t)(100 * f.keep);
}

/* The movement commands 0x111 to 0x116 (QGMonster_TickCommand). */
bool RoomEngine::carryOnHitAndRun(Foe &f, const double hero[3], const double pos[3], double yaw) {
	const combat::ClassData &data = combat::classData(npcSeqClass(f.model));
	const double speed = (data.walk > 0 ? data.walk : data.run) * 1000;
	const double d = along(hero, pos), gap = d - f.radius() - kHeroRadius;
	if (speed <= 0 || d <= 0)
		return false;
	// a caster breaks off its approach or its wheeling when its next spell is due
	if ((f.command == Foe::kClose || f.command == Foe::kOrbit) && f.model != kDragon && combat::monsterMagic(f.model) && _clock >= f.nextAttackMs &&
	        gap > kCloseRange && gap < kShotRange)
		return false;

	const double out = facing(hero, pos), reach = f.radius() + kHeroRadius + f.reach() / 2;
	const bool flying = f.flight == Foe::kFlying;
	const double target[3] = {hero[0] + cos(out) *reach, hero[1] + sin(out) *reach, hero[2] + (flying ? kFlightHeight : 0)};
	const uint32_t anim = flying ? f.model * 100 + kFlyingAnim : 0;
	switch (f.command) {
	case Foe::kClose:
		if (gap <= f.keep + 2)
			return false;
		_world->approach(f.actor, target, speed, anim);
		return true;
	case Foe::kDive:
		if (gap <= f.reach()) {
			_world->stopActor(f.actor);
			_world->placeActor(f.actor, pos, facing(pos, hero));
			attack(f);
			return false;
		}
		_world->approach(f.actor, target, speed, anim);
		return true;
	case Foe::kPass: {
		if (gap < 7) {           // it has come by close enough: the next decision is to draw off
			f.lastAttackMs = _clock;
			return false;
		}
		const double course = facing(pos, hero) + 0.4 * f.circling, step = speed / 2;
		const double to[3] = {pos[0] + cos(course) *step, pos[1] + sin(course) *step, pos[2]};
		return walkFoe(f, pos, to, speed);
	}
	case Foe::kOrbit: {
		const double bearing = out + f.circling * (speed / 2) / d;   // half a second ahead on the circle
		const double to[3] = {hero[0] + cos(bearing) *d, hero[1] + sin(bearing) *d, pos[2]};
		if (walkFoe(f, pos, to, speed))
			return true;
		f.circling = -f.circling;   // something is in the way
		return true;
	}
	default:
		return gap < f.keep - 2 && along(pos, f.goal) > 0.5 && walkFoe(f, pos, f.goal, speed * 1.5);
	}
}

bool RoomEngine::carryOn(Foe &f, const double hero[3], const double pos[3], double yaw) {
	if (_clock >= f.commandEndMs)
		return false;
	if (f.command >= Foe::kClose)
		return carryOnHitAndRun(f, hero, pos, yaw);
	const double gap = along(pos, hero) - f.radius() - kHeroRadius;
	if (f.command == Foe::kHold)
		return gap <= kCloseRange;    // it holds only while the hero stays near
	if (f.command != Foe::kCircle)
		return true;
	const combat::ClassData &data = combat::classData(npcSeqClass(f.model));
	const double d = along(hero, pos);
	if (d <= 0 || gap > kCloseRange + 1)
		return false;
	const double bearing = facing(hero, pos) + f.circling * data.walk * (_clock - f.movedMs) / d;
	const double to[3] = {hero[0] + cos(bearing) *d, hero[1] + sin(bearing) *d, pos[2]};
	f.movedMs = _clock;
	const int region = _world->nav().findRegion(pos[0], pos[1], pos[2], 1.0);
	if (region < 0 || !_world->nav().walkStraight(region, pos[0], pos[1], to[0], to[1]))
		return false;    // something is in the way
	const GameActor &a = _world->actors()[f.actor - 1];
	const int state = f.circling > 0 ? kStateStepRight : kStateStepLeft;
	if (a.seq.state != state && blocksOf(a, state))
		_world->seqStart(f.actor, state, 0);
	_world->placeActor(f.actor, to, facing(to, hero));
	return true;
}

void RoomEngine::endCommand(Foe &f) {
	if (f.command == Foe::kCircle && !f.action && !f.dead)
		_world->seqStart(f.actor, kStateStand, 0);
	if (f.command >= Foe::kClose)
		_world->stopActor(f.actor);
	f.command = Foe::kNone;
}

void RoomEngine::combatMessage(const Foe &f, const char *format, int a, int b) {
	const RoomPerson *p = 0;
	for (const RoomPerson &r : _people)
		if (r.obj == f.obj)
			p = &r;
	char who[64], text[160];
	if (p && !p->name.empty())
		snprintf(who, sizeof who, "%.60s", p->name.c_str());
	else
		snprintf(who, sizeof who, "creature %d", f.model);
	snprintf(text, sizeof text, format, who, a, b);
	_combatLog.push_back(text);
}

/// The hero's blow arrives (the hero's override sub_4C4100, the monster's sub_4C2190 and QGCharacter's handler 0x42D0E0).
void RoomEngine::strikeFoe(Foe &f, int strength) {
	const combat::Random rnd = [this](uint32_t n) {
		return random(n);
	};
	const int weapon = equipped(2);
	combat::Stats mine = {};
	for (int i = 0; i < 16; i++)
		mine.value[i] = _stats.value[i];
	if (heroHas(combat::kHolyStrength))
		mine.value[0] += _stamina / 2;
	combat::Blow blow = combat::makeBlow(mine, weapon, strength, combat::kStrike);
	if (skillCheck(4, 0, 0))                    // Luck
		blow.attack += _stats.value[4] / 8;
	skillCheck(6, 300, 0);                      // Offense is practised
	if (_heroCharge) {                          // Zap goes off with the blow
		blow.damage += _heroCharge;
		_heroCharge = 0;
	} else {
		if (_stats.value[10] > 0 && skillCheck(10, 0, -100))   // Acrobatics
			blow.attack += 25;
		blow.damage += (int)random(10);
	}
	if (_inventory.find(kRingOfBlows))
		blow.damage += 5;
	damageFoe(f, blow, "you hit %s for %d, %d left");
}

int RoomEngine::damageFoe(Foe &f, combat::Blow blow, const char *message, const Foe *by) {
	const combat::Random rnd = [this](uint32_t n) {
		return random(n);
	};
	const uint32_t record = make(kVmNull, kBlowSize), animation = make(kVmNull, 4);
	write32(record, blow.kind);
	write32(record + 4, blow.damage);
	write32(record + 8, blow.attack);
	write32(record + 0x20, by ? by->obj + kObjSecondary : _player + kObjSecondary);
	write32(record + 0x24, blow.weapon);
	const uint32_t filter = read32(f.obj + kOnBlow);
	if (isCode(filter) && !(call(filter, 0, 3, f.obj + kObjSecondary, record, animation) & 0xFF))
		return 0;                               // the room will not have it: nothing has happened
	if (!by)
		f.turned = true;
	blow.damage = (int)read32(record + 4);      // the room may have changed it
	const bool physical = blow.kind == combat::kStrike || blow.kind == combat::kMissile;
	const bool guarded = physical && f.action == kStateGuard;
	const int damage = !physical ? combat::resistSpell(f.model, blow) :
	                   combat::canBeHurtBy(f.model, blow.weapon) ? combat::receiveBlow(f.monster.stats, blow, f.monster.armour, guarded, rnd) : 0;
	write32(record + 4, damage);
	f.health = std::max(0, f.health - damage);
	if (message)
		combatMessage(f, guarded ? "%s blocks: %d damage, %d left" : message, damage, f.health);
	double at[3], yaw;
	if (message && damage && _world->actorPlace(f.actor, at, &yaw)) {      // blood, or the spell's flash
		static const double kFireColour[3] = {1.0, 0.55, 0.1}, kBoltColour[3] = {0.55, 0.7, 1.0};
		at[2] += 4.0;
		_world->spawnBurst(at, physical ? 0 : blow.kind == combat::kFire ? kFireColour : kBoltColour, physical ? 40 : 200);
	}
	if (!f.health) {
		const uint32_t dying = read32(f.obj + kOnDeath);
		if (isCode(dying) && !(call(dying, 0, 1, f.obj + kObjSecondary) & 0xFF)) {
			f.health = 1;
			return damage;
		}
		kill(f, damage, !by);
		return damage;
	}
	if (!damage || !message || f.flight != Foe::kGrounded || f.action == kStateHit || blow.kind == combat::kWind)
		return damage;
	// does it flinch? Hardly while it blocks, less often while it strikes, and the tougher the more rarely
	const int toughness = f.monster.stats.value[0];
	int threshold = 20 + toughness / 4;
	if (f.action == kStateGuard)
		threshold = damage < 20 ? 255 : 20;
	else if (f.action == kStateAttack)
		threshold = (blow.kind == combat::kMissile ? 185 : 160) + toughness / 8;
	else if (blow.kind == combat::kElemental)
		threshold = damage < 10 ? 227 : 175 + toughness / 8;
	if (damage < 50)
		threshold += 25;
	const int variants = combat::classData(npcSeqClass(f.model)).hitVariants;
	if ((int)random(256) > threshold)
		act(f.actor, kStateHit, variants ? (int)random(variants) : 0, &f.action, &f.actionUntilMs);
	return damage;
}

void RoomEngine::kill(Foe &f, int damage, bool byHero) {
	f.dead = true;
	f.fighting = false;
	f.action = kStateDie;
	_world->stopActor(f.actor);
	_world->endIdleCycle(f.actor);
	if (f.flight == Foe::kFlying || f.flight == Foe::kTakingOff) {
		liftFoe(f, f.flight == Foe::kFlying ? -kFlightHeight : 0);
		f.flight = Foe::kGrounded;
	}
	// an overwhelming blow, or a creature with no dying animation: it comes apart
	f.apart = damage > 200 || !blocksOf(_world->actors()[f.actor - 1], kStateDie);
	if (f.apart)
		_world->killActor(f.actor);
	else
		_world->seqStart(f.actor, kStateDie, std::min(damage >= 40 ? 1 : 0, blocksOf(_world->actors()[f.actor - 1], kStateDie) - 1));
	const int skill = byHero ? combat::killSkill(f.model) : 0;
	if (skill)
		useSkill(skill);
	if (f.model == 0x45)
		setFlag(kDeadWordFlag, true);
	if (!f.apart)
		keepBody(f);
	rememberGone(f.obj);
	combatMessage(f, "%s dies", 0, 0);
}

void RoomEngine::layBodies() {
	for (size_t i = _bodies.size(); i--;) {
		const Body &b = _bodies[i];
		if (b.room != _number)
			continue;
		for (const RoomPerson &p : _people) {
			Foe *f = p.id == (uint32_t)b.id && !p.hidden ? foeOf(p.obj) : 0;
			if (!f)
				continue;
			if (f->health > 0) {          // the room has made it whole again
				f->dead = false;
				_gone.erase((uint32_t)b.id);
				_bodies.erase(_bodies.begin() + i);
				break;
			}
			f->fighting = false;
			f->action = kStateDie;
			_world->stopActor(f->actor);
			_world->endIdleCycle(f->actor);
			_world->placeActor(f->actor, b.pos, b.yaw);
			writePosition(f->obj, b.pos);
			_world->seqStart(f->actor, kStateDie, 0);
			_world->seqSkip(f->actor);
			break;
		}
	}
}

/* The original has no sides: a creature goes for whoever goes for it, nearest and most ahead first, and for the hero if none does
 * (QGMonster_IdleTick). ASSUMPTION: in the port the townsfolk's side fights the wild creatures for as long as the hero has not hurt them, which is how
 * the dragon's battle goes. */
Foe *RoomEngine::opponentOf(const Foe &f) {
	double pos[3], at[3], hero[3], yaw;
	if (f.turned || !_world->actorPlace(f.actor, pos, &yaw))
		return 0;
	heroPosition(hero);
	Foe *best = 0;
	double nearest = f.monster.side ? HUGE_VAL : along(pos, hero);
	for (Foe &o : _foes) {
		if (&o == &f || o.dead || !o.monster.side == !f.monster.side || !_world->actors()[o.actor - 1].present)
			continue;
		if (!f.monster.side && (!o.fighting || o.against != f.obj))    // only those that are after it
			continue;
		if (_world->actorPlace(o.actor, at, &yaw) && along(pos, at) < nearest) {
			nearest = along(pos, at);
			best = &o;
		}
	}
	return best;
}

void RoomEngine::opponentPlace(const Foe *o, const double pos[3], const double hero[3], double out[3]) {
	double yaw;
	if (!o || !_world->actorPlace(o->actor, out, &yaw)) {
		for (int i = 0; i < 3; i++)
			out[i] = hero[i];
		return;
	}
	const double d = along(pos, out), k = d > 0 ? std::max(0.0, d - o->radius() + kHeroRadius) / d : 0;
	if (o->flight == Foe::kFlying)
		out[2] -= kFlightHeight;      // those after it make for the ground under it
	for (int i = 0; i < 3; i++)
		out[i] = pos[i] + (out[i] - pos[i]) * k;
}

void RoomEngine::strikeCreature(Foe &from, Foe &to, int strength, int kind, int weapon) {
	const combat::Blow blow = combat::makeBlow(from.monster.stats, weapon, combat::scaledStrength(strength, _difficulty), kind);
	engage(to);
	damageFoe(to, blow, to.monster.side ? "%s is hit for %d, %d left" : "a companion hits %s for %d, %d left", &from);
}

/// A monster's blow or shot arrives (sub_42DB70 builds it; the hero takes it with sub_4C4300 and sub_4C2190).
void RoomEngine::strikeHero(Foe &f, int strength, int kind, int weapon) {
	combat::Blow blow = combat::makeBlow(f.monster.stats, weapon, combat::scaledStrength(strength, _difficulty), kind);
	if (underSpell(f, combat::kShrink))
		blow.damage /= 2;
	const bool guarded = _heroAction == kStateGuard;
	const int damage = heroReceive(blow, guarded);
	heroHurtBy(damage, guarded ? 0 : kind, f.verse);
	combatMessage(f, guarded ? "you block %s: %d damage, %d left" : kind == combat::kMissile ? "%s's shot hits you for %d, %d left" :
	              "%s hits you for %d, %d left", damage, _health);
}

/// Move the characters' own positions (what rooms measure with) to where their actors are.
void RoomEngine::writePosition(uint32_t obj, const double pos[3]) {
	for (int i = 0; i < 3; i++)
		writeDouble(obj + kCharPosition + 8 * i, pos[i]);
}

void RoomEngine::updateCombat() {
	if (!_world)
		return;
	if (_foes.empty() && !_heroActor) {
		_world->strikes.clear();   // other characters' sequences make them too
		return;
	}
	double hero[3], pos[3], yaw;
	heroPosition(hero);
	if (_heroActor && _world->actorPlace(_heroActor, pos, &yaw)) {
		if (_world->actors()[_heroActor - 1].walking) {
			writePosition(_hero, pos);
			writePosition(_player, pos);
			for (int i = 0; i < 3; i++)
				hero[i] = pos[i];
		} else if (along(pos, hero) > 0.1) {       // the room has moved the hero
			_world->placeActor(_heroActor, hero, yaw);
		}
	}

	// what has struck since the last time
	const std::vector<std::pair<int, int> > strikes = _world->strikes;
	_world->strikes.clear();
	for (const std::pair<int, int> &s : strikes) {
		if (s.second < 0) {                         // where a casting animation lets the spell go
			if (s.first == _heroActor)
				releaseSpell();
			for (Foe &f : _foes)
				if (f.actor == s.first)
					releaseFoeSpell(f);
			continue;
		}
		bool breathed = false;
		for (Foe &f : _foes)
			if (f.actor == s.first && f.action == kStateBreath) {
				releaseFoeSpell(f);
				breathed = true;
			}
		if (breathed)
			continue;
		if (s.first == _heroActor) {
			Foe *f = foeOf(_heroTarget);
			const int thrown = _heroThrown;
			_heroThrown = 0;
			if (!f || f->dead || heroDead() || !_world->actorPlace(f->actor, pos, &yaw))
				continue;
			const bool aside = f->action == kStateStepLeft || f->action == kStateStepRight;
			if (thrown) {
				launchThrown(thrown, 0, f->obj, s.second);
			} else if (!aside && along(pos, hero) - f->radius() - kHeroRadius <= kHeroReach + kReachSlack) {
				strikeFoe(*f, s.second);
			}
			continue;
		}
		for (Foe &f : _foes) {
			if (f.actor != s.first || f.dead || !f.fighting || heroDead() || !_world->actorPlace(f.actor, pos, &yaw))
				continue;
			const bool shot = f.action == kStateThrow;
			const bool aside = _heroAction == kStateStepLeft || _heroAction == kStateStepRight;
			if (!shot && combat::monsterKind(f.model) == combat::kAreaCaster) {   // it catches everyone in its way
				if (attackCatches(f, hero, pos, yaw)) {
					if (aside)
						combatMessage(f, "you step out of the way of %s", 0, 0);
					else
						strikeHero(f, s.second, combat::kStrike, f.monster.weapon);
				}
				for (Foe &o : _foes) {
					double at[3];
					opponentPlace(&o, pos, hero, at);
					if (!o.dead && o.fighting && o.against == f.obj && attackCatches(f, at, pos, yaw))
						strikeCreature(f, o, s.second, combat::kStrike, f.monster.weapon);
				}
				continue;
			}
			Foe *o = f.against ? foeOf(f.against) : 0;
			if (f.against && (!o || o->dead))
				continue;
			double at[3];
			opponentPlace(o, pos, hero, at);
			if (shot)
				launchThrown(f.monster.thrown, f.obj, o ? f.against : 0, s.second);
			else if (!o && aside)
				combatMessage(f, "you step out of the way of %s", 0, 0);
			else if (along(pos, at) - f.radius() - kHeroRadius <= f.reach() + kReachSlack) {
				if (o)
					strikeCreature(f, *o, s.second, combat::kStrike, f.monster.weapon);
				else
					strikeHero(f, s.second, combat::kStrike, f.monster.weapon);
			}
		}
	}
	tickEffects();
	updateBolts();
	updateThrown();
	updateStreams();

	for (Foe &f : _foes) {
		if (f.dead || !_world->actors()[f.actor - 1].present)
			continue;
		settle(f.actor, &f.action, &f.actionUntilMs, f.flight == Foe::kFlying ? kFlyingBlock : 0);
		if (!_world->actorPlace(f.actor, pos, &yaw))
			continue;
		writePosition(f.obj, pos);
		watchMissiles(f);
		// ASSUMPTION: who starts on their own: those not of the townsfolk's side, out in the wilds and the dungeons, not told to be calm
		const combat::MonsterMagic *magic = combat::monsterMagic(f.model);
		const bool hidden = heroHas(combat::kHide);
		if (!f.fighting && !f.calm && !f.passive && !underSpell(f, combat::kCalm) && !hidden && (f.canAttack || magic) && !f.monster.side && _number >= 500 &&
		        along(pos, hero) <= kNoticeRange && !heroDead() && !locked())
			engage(f);
		const bool held = underSpell(f, combat::kDazzle) || underSpell(f, combat::kWhirlwind) || underSpell(f, combat::kFascination);
		const bool struck = f.action && f.action != kStateGuard && f.action != kStateUnguard;   // flinching, or stepping aside
		Foe *o = f.fighting ? opponentOf(f) : 0;
		if (f.fighting && !o && f.against && f.monster.side && !f.turned) {   // a companion with nothing left to fight
			f.fighting = false;
			_world->stopActor(f.actor);
		}
		f.against = o ? o->obj : 0;
		double at[3];
		opponentPlace(o, pos, hero, at);
		if (f.command != Foe::kNone && (!f.fighting || held || struck || locked() || menuOpen() || (hidden && !o) || !carryOn(f, at, pos, yaw)))
			endCommand(f);
		if (!f.fighting && !f.calm && !held && !locked() && !menuOpen() && !hidden && combat::monsterKind(f.model) == combat::kGuardian && !heroDead()) {
			const RoomPerson *p = personAt(f.obj);
			if (p && p->route.empty())
				watch(f, hero, pos, yaw);
		}
		const RoomPerson *keeper = personAt(f.obj);
		if (keeper && keeper->posted && !f.calm && !o && !held && !f.action && f.command == Foe::kNone && !locked() && !menuOpen() && !hidden && !heroDead() &&
		        combat::monsterKind(f.model) != combat::kAreaCaster && keepPost(f, *keeper, hero, pos, yaw))
			continue;
		if (!f.fighting || f.action || f.command != Foe::kNone || locked() || menuOpen() || (hidden && !o))
			continue;
		if (held) {
			_world->stopActor(f.actor);
			continue;
		}
		think(f, at, pos, yaw);
	}

	if (!_heroActor)
		return;
	if (!heroDead())
		settle(_heroActor, &_heroAction, &_heroUntilMs);
	if (!_heroAction && _heroSpell)
		releaseSpell();
	if (!_heroAction && _heroThrown && _world->strikes.empty())
		_heroThrown = 0;                        // the animation had no moment for it
	Foe *target = foeOf(_heroTarget);
	if (_heroStrike && !_heroAction) {
		if (!target || target->dead || !_world->actorPlace(target->actor, pos, &yaw)) {
			_heroStrike = 0;
		} else if (along(hero, pos) - target->radius() - kHeroRadius > kHeroReach) {
			const double to = facing(pos, hero), stand = target->radius() + kHeroRadius + kHeroReach / 2;
			const double at[3] = {pos[0] + cos(to) *stand, pos[1] + sin(to) *stand, pos[2]};
			_world->approach(_heroActor, at, kHeroRun);
		} else {
			_world->stopActor(_heroActor);
			_world->placeActor(_heroActor, hero, facing(hero, pos));
			const int blocks = blocksOf(_world->actors()[_heroActor - 1], kStateAttack);
			const int block = std::min(heroAttackBlock(equipped(2), _heroStrike == 2), blocks - 1);
			_heroStrike = 0;
			act(_heroActor, kStateAttack, block, &_heroAction, &_heroUntilMs);
		}
	} else if (!_heroAction && target && !target->dead && _world->actorPlace(target->actor, pos, &yaw) && !_world->actors()[_heroActor - 1].walking) {
		_world->placeActor(_heroActor, hero, facing(hero, pos));
	}

	// the hero goes out of sight again once it is over
	if (fighting() || heroDead() || _heroAction || _heroStrike)
		_heroLingerMs = _clock + kHeroLingerMs;
	else if (_clock >= _heroLingerMs) {
		_world->deleteActor(_heroActor);
		_heroActor = 0;
	}
}
