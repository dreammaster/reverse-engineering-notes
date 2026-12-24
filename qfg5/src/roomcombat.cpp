/*
 * Fights in RoomEngine: which characters are monsters, when they fight, how they move and strike, and what the hero's strikes, blocks and dodges
 * do to them. The figures and the damage rules are the game's (combat.h); the strikes land where the animations' timelines put them.
 *
 * The original's behaviour code (sub_427340 and what it calls) is a large state machine of character commands. What is here is much smaller and
 * only takes over its thresholds: a monster walks up until it is within reach, strikes at its interval, and between strikes now and then guards or
 * steps aside (sub_42C1A0). When a monster starts a fight unprovoked is the port's own rule (engage()). See docs/combat.md.
 */
#include "roomengine.h"
#include "npcseq.h"
#include <algorithm>
#include <math.h>
#include <stdio.h>

namespace {
enum {
	// sequence states of the fighters' classes
	kStateStand = 0, kStateDrawWeapon = 13, kStateAttack = 15, kStateGuard = 16, kStateUnguard = 17, kStateHit = 18, kStateDie = 22,
	kStateStepRight = 5, kStateStepLeft = 6, kStateCast = 8,
	// a character, from its first base: the room's callbacks (the engagement one is passed this pointer, the others the second base) and place
	kOnEngage = 0x330, kOnBlow = 0x334, kOnDeath = 0x33C, kCharPosition = 0x40,
	kBlowSize = 0x30, kObjSecondary = 0x10,
	kDeadWordFlag = 247,            // story word 0xAC, bit 23: character 0x45 has died
	kFirstAttackMs = 1500, kGuardMs = 1000, kStepMs = 900, kChoiceMs = 300, kActionTimeoutMs = 4000, kHeroLingerMs = 3000
};
const double kHeroRadius = 1.25, kHeroReach = 2.0, kHeroRun = 6.5, kReachSlack = 1.0;
// how near (feet) a hostile monster notices the hero: the port's choice
const double kNoticeRange = 60.0;
const uint32_t kHeroModels[3] = {10, 20, 25};   // fighter (and paladin), mage, thief: monsters 1 to 3 are the same figures

double along(const double a[3], const double b[3]) {
	return hypot(b[0] - a[0], b[1] - a[1]);
}

double facing(const double from[3], const double to[3]) {
	return atan2(to[1] - from[1], to[0] - from[0]);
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
	return combat::classData(npcSeqClass(model)).radius;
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
	f.monster = combat::makeMonster(p.model, npcSeqClass(p.model), combat::kDefaultDifficulty, blocksOf(a, kStateStepRight) > 0,
	                                (_stats.classFlags & Hero::kThief) != 0);
	f.health = f.monster.health;
	f.canAttack = blocksOf(a, kStateAttack) > 0;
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
void RoomEngine::settle(int actor, int *action, uint32_t *untilMs) {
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
	_world->seqStart(actor, kStateStand, 0);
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

/// The best piece of one type (2 weapon, 3 shield, 4 armour, 5 helm) the hero carries, 0 none.
int RoomEngine::equipped(int type) const {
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

bool RoomEngine::heroBusy() const {
	return _heroAction != 0 || _heroStrike != 0 || _heroSpell != 0;
}

bool RoomEngine::heroAttack(size_t index, bool second) {
	if (!_room || heroDead() || index >= _people.size() || heroBusy())
		return false;
	Foe *f = foeOf(_people[index].obj);
	if (!f || f->dead)
		return false;
	engage(*f);
	showHero();
	_heroTarget = f->obj;
	_heroStrike = second ? 2 : 1;       // made as soon as the foe is in reach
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
	const combat::SpellData *d = combat::spellData(spell);
	const bool ported = spell == combat::kForceBolt || spell == combat::kFlameDart || spell == combat::kLightningBall || spell == combat::kProtection;
	return d && ported && (_stats.classFlags & Hero::kMage) ? d->mageLevel : 0;
}

bool RoomEngine::heroCast(int spell, size_t index) {
	const combat::SpellData *d = combat::spellData(spell);
	if (!_room || heroDead() || heroBusy() || !spellLevel(spell) || _mana < d->cost)
		return false;
	if (spell != combat::kProtection) {
		Foe *f = index < _people.size() ? foeOf(_people[index].obj) : 0;
		if (!f || f->dead)
			return false;
		engage(*f);
		_heroTarget = f->obj;
	}
	showHero();
	_heroSpell = spell;
	useMana(d->cost);
	double hero[3], at[3], yaw;
	heroPosition(hero);
	Foe *target = foeOf(_heroTarget);
	if (spell != combat::kProtection && target && _world->actorPlace(target->actor, at, &yaw))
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
	const int level = spellLevel(spell);
	if (spell == combat::kProtection) {
		_protectedUntilMs = _clock + combat::spellData(spell)->factor * level;
		_combatLog.push_back("you are protected");
		return;
	}
	Foe *f = foeOf(_heroTarget);
	if (!f || f->dead)
		return;
	const combat::Blow blow = combat::spellBlow(spell, level, [this](uint32_t n) {
		return random(n);
	});
	damageFoe(*f, blow, "your spell hits %s for %d, %d left");
}

/* The pills and potions of QGHeroChar_OnClickEvent: what they give back. */
bool RoomEngine::useOnSelf(int item) {
	enum { kHealingPills = 0x18B09, kStaminaPills = 0x18B0B, kManaPills = 0x18B0C, kHealthPotion = 0x18B0D, kVitalityPotion = 0x18B0E,
	       kManaPotion = 0x18B0F
	     };
	if (heroDead() || !_inventory.find(item))
		return false;
	switch (item) {
	case kHealingPills:
	case kHealthPotion:
		if (_health >= maxStat(16))
			return false;
		hurtHero(item == kHealthPotion ? -1000 : -100);
		break;
	case kStaminaPills:
	case kVitalityPotion:
		if (_stamina >= maxStat(17))
			return false;
		useStamina(item == kVitalityPotion ? -maxStat(17) : -200);
		break;
	case kManaPills:
	case kManaPotion:
		if (_mana >= maxStat(18))
			return false;
		setHeroStat(18, _mana + (item == kManaPotion ? 1000 : 100));
		break;
	default:
		return false;
	}
	_inventory.add(item, -1);
	return true;
}

/// What a monster does while it waits to strike again: guard, step aside or just wait.
void RoomEngine::choose(Foe &f) {
	const int r = (int)random(255);
	if (r < f.monster.blockChance)
		act(f.actor, kStateGuard, 0, &f.action, &f.actionUntilMs);
	else if (r < f.monster.dodgeChance)
		act(f.actor, random(2) ? kStateStepRight : kStateStepLeft, 0, &f.action, &f.actionUntilMs);
	f.nextChoiceMs = _clock + kChoiceMs;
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
	combat::Blow blow = combat::makeBlow(mine, weapon, strength, 1);
	if (skillCheck(4, 0, 0))                    // Luck
		blow.attack += _stats.value[4] / 8;
	skillCheck(6, 300, 0);                      // Offense is practised
	if (_stats.value[10] > 0 && skillCheck(10, 0, -100))   // Acrobatics
		blow.attack += 25;
	blow.damage += (int)random(10);
	damageFoe(f, blow, "you hit %s for %d, %d left");
}

void RoomEngine::damageFoe(Foe &f, combat::Blow blow, const char *message) {
	const combat::Random rnd = [this](uint32_t n) {
		return random(n);
	};
	const uint32_t record = make(kVmNull, kBlowSize), animation = make(kVmNull, 4);
	write32(record, blow.kind);
	write32(record + 4, blow.damage);
	write32(record + 8, blow.attack);
	write32(record + 0x20, _player + kObjSecondary);
	write32(record + 0x24, blow.weapon);
	const uint32_t filter = read32(f.obj + kOnBlow);
	if (isCode(filter) && !(call(filter, 0, 3, f.obj + kObjSecondary, record, animation) & 0xFF))
		return;
	blow.damage = (int)read32(record + 4);      // the room may have changed it
	const bool physical = blow.kind == combat::kStrike || blow.kind == combat::kMissile;
	const bool guarded = physical && f.action == kStateGuard;
	const int damage = !physical ? combat::resistSpell(f.model, blow) :
	                   combat::canBeHurtBy(f.model, blow.weapon) ? combat::receiveBlow(f.monster.stats, blow, f.monster.armour, guarded, rnd) : 0;
	write32(record + 4, damage);
	f.health = std::max(0, f.health - damage);
	combatMessage(f, guarded ? "%s blocks: %d damage, %d left" : message, damage, f.health);
	double at[3], yaw;
	if (damage && _world->actorPlace(f.actor, at, &yaw)) {      // blood, or the spell's flash
		static const double kFireColour[3] = {1.0, 0.55, 0.1}, kBoltColour[3] = {0.55, 0.7, 1.0};
		at[2] += 4.0;
		_world->spawnBurst(at, physical ? 0 : blow.kind == combat::kFire ? kFireColour : kBoltColour, physical ? 40 : 200);
	}
	if (!f.health) {
		const uint32_t dying = read32(f.obj + kOnDeath);
		if (isCode(dying) && !(call(dying, 0, 1, f.obj + kObjSecondary) & 0xFF)) {
			f.health = 1;
			return;
		}
		kill(f, damage);
		return;
	}
	if (!damage)
		return;
	// does it flinch? Hardly while it blocks, less often while it strikes, and the tougher the more rarely
	const int toughness = f.monster.stats.value[0];
	int threshold = 20 + toughness / 4;
	if (f.action == kStateGuard)
		threshold = damage < 20 ? 255 : 20;
	else if (f.action == kStateAttack)
		threshold = 160 + toughness / 8;
	if (damage < 50)
		threshold += 25;
	const int variants = combat::classData(npcSeqClass(f.model)).hitVariants;
	if ((int)random(256) > threshold)
		act(f.actor, kStateHit, variants ? (int)random(variants) : 0, &f.action, &f.actionUntilMs);
}

void RoomEngine::kill(Foe &f, int damage) {
	f.dead = true;
	f.fighting = false;
	f.action = kStateDie;
	_world->stopActor(f.actor);
	_world->endIdleCycle(f.actor);
	// an overwhelming blow, or a creature with no dying animation: it comes apart
	if (damage > 200 || !blocksOf(_world->actors()[f.actor - 1], kStateDie))
		_world->killActor(f.actor);
	else
		_world->seqStart(f.actor, kStateDie, std::min(damage >= 40 ? 1 : 0, blocksOf(_world->actors()[f.actor - 1], kStateDie) - 1));
	const int skill = combat::killSkill(f.model);
	if (skill)
		useSkill(skill);
	if (f.model == 0x45)
		setFlag(kDeadWordFlag, true);
	combatMessage(f, "%s dies", 0, 0);
}

/// A monster's blow arrives (sub_42DB70 builds it; the hero takes it with sub_4C4300 and sub_4C2190).
void RoomEngine::strikeHero(Foe &f, int strength) {
	const combat::Random rnd = [this](uint32_t n) {
		return random(n);
	};
	combat::Blow blow = combat::makeBlow(f.monster.stats, f.monster.weapon,
	                                     combat::scaledStrength(strength, combat::kDefaultDifficulty), 1);
	if (skillCheck(4, 0, 0))                    // Luck
		blow.attack -= _stats.value[4] / 8;
	if (random(100) < 35 && skillCheck(7, 0, 0))   // a parry
		blow.attack -= _stats.value[7] / 2;
	blow.damage = std::max(1, blow.damage - (heroArmour() >> 1));
	combat::Stats mine = {};
	for (int i = 0; i < 16; i++)
		mine.value[i] = _stats.value[i];
	const bool guarded = _heroAction == kStateGuard;
	int damage = combat::receiveBlow(mine, blow, 0, guarded, rnd);
	if (damage && _clock < _protectedUntilMs)
		damage = std::max(1, damage / 2);
	hurtHero(damage);
	combatMessage(f, guarded ? "you block %s: %d damage, %d left" : "%s hits you for %d, %d left", damage, _health);
	if (!_health) {
		_combatLog.push_back("you have died");
		if (_heroActor)
			act(_heroActor, kStateDie, damage >= 40 ? 1 : 0, &_heroAction, &_heroUntilMs);
		_heroAction = kStateDie;
		_heroStrike = _heroSpell = 0;
		for (Foe &o : _foes)
			o.fighting = false;
	} else if (!guarded && !_heroStrike && (int)random(256) > 120 && _heroActor) {
		act(_heroActor, kStateHit, 0, &_heroAction, &_heroUntilMs);
	}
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
		if (s.second < 0) {
			if (s.first == _heroActor)
				releaseSpell();
			continue;
		}
		if (s.first == _heroActor) {
			Foe *f = foeOf(_heroTarget);
			if (f && !f->dead && !heroDead() && _world->actorPlace(f->actor, pos, &yaw) && f->action != kStateStepLeft && f->action != kStateStepRight &&
			        along(pos, hero) - f->radius() - kHeroRadius <= kHeroReach + kReachSlack)
				strikeFoe(*f, s.second);
			continue;
		}
		for (Foe &f : _foes) {
			if (f.actor != s.first || f.dead || !f.fighting || heroDead())
				continue;
			if (_heroAction == kStateStepLeft || _heroAction == kStateStepRight)
				combatMessage(f, "you step out of the way of %s", 0, 0);
			else if (_world->actorPlace(f.actor, pos, &yaw) && along(pos, hero) - f.radius() - kHeroRadius <= f.reach() + kReachSlack)
				strikeHero(f, s.second);
		}
	}

	for (Foe &f : _foes) {
		if (f.dead || !_world->actors()[f.actor - 1].present)
			continue;
		settle(f.actor, &f.action, &f.actionUntilMs);
		if (!_world->actorPlace(f.actor, pos, &yaw))
			continue;
		writePosition(f.obj, pos);
		// ASSUMPTION: who starts on their own: those not of the townsfolk's side, out in the wilds and the dungeons, not told to be calm
		if (!f.fighting && !f.calm && f.canAttack && !f.monster.side && _number >= 500 && along(pos, hero) <= kNoticeRange && !heroDead() && !locked())
			engage(f);
		if (!f.fighting || f.action || locked() || menuOpen())
			continue;
		const double gap = along(pos, hero) - f.radius() - kHeroRadius;
		const combat::ClassData &data = combat::classData(npcSeqClass(f.model));
		if (gap > f.reach()) {
			if (data.run <= 0)
				continue;                              // it waits to be come at
			const double to = facing(hero, pos), stand = f.radius() + kHeroRadius + f.reach() / 2;
			const double target[3] = {hero[0] + cos(to) *stand, hero[1] + sin(to) *stand, hero[2]};
			_world->approach(f.actor, target, data.run * 1000);
			continue;
		}
		_world->stopActor(f.actor);
		_world->placeActor(f.actor, pos, facing(pos, hero));
		if (f.canAttack && _clock >= f.nextAttackMs) {
			const int blocks = blocksOf(_world->actors()[f.actor - 1], kStateAttack);
			const int attacks = data.attacks > 0 ? std::min(data.attacks, blocks) : blocks;
			act(f.actor, kStateAttack, (int)random(attacks), &f.action, &f.actionUntilMs);
			f.nextAttackMs = _clock + combat::jitterTime(f.monster.attackSpec, [this](uint32_t n) {
				return random(n);
			});
		} else if (_clock >= f.nextChoiceMs) {
			choose(f);
		}
	}

	if (!_heroActor)
		return;
	if (!heroDead())
		settle(_heroActor, &_heroAction, &_heroUntilMs);
	if (!_heroAction && _heroSpell)
		releaseSpell();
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
	if (fighting() || heroDead() || _heroAction || _heroStrike || _clock < _protectedUntilMs)
		_heroLingerMs = _clock + kHeroLingerMs;
	else if (_clock >= _heroLingerMs) {
		_world->deleteActor(_heroActor);
		_heroActor = 0;
	}
}
