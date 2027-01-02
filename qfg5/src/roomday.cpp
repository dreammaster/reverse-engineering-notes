/*
 * The hero's day in RoomEngine: what QGHeroChar_Tick (0x4C6080) does once a second (stamina coming back, the strain of a heavy load, swimming
 * and drowning, sneaking practice, poison, meals, sleep and what has happened by a new morning), sleeping (slot +0xC8, 0x4C5C80), and what the
 * hero does to itself: the menu of walking, running, sneaking and resting, and the items used on oneself (QGHeroChar_OnClickEvent, 0x456FE0).
 * See docs/hero.md.
 *
 * The port does not walk the hero about, so "moving" is the few seconds after walked(): a change of view, room or entry point.
 */
#include "combat.h"
#include "roomengine.h"
#include <algorithm>

namespace {
enum {
	// words of the game object the rooms share: story flags, the swimming and breathing state, the bank
	kStoryA0 = 0xA0, kStory94 = 0x94, kStory9C = 0x9C, kMealFlags = 0xAC, kStoryA8 = 0xA8, kStoryB0 = 0xB0, kStoryB4 = 0xB4,
	kStoryBC = 0xBC, kStoryC0 = 0xC0, kStoryC8 = 0xC8, kStarveFlags = 0xCC, kStoryD0 = 0xD0, kStateD4 = 0xD4, kStoryDC = 0xDC,
	kStoryE8 = 0xE8, kCharStruct = 0x280, kQuestDay = 0x2F0, kBankSaved = 0x668, kStoryDay = 0x574, kBreath = 0x67C, kGameDayWord = 0x104,
	kGameRoom = 0x690,

	kStatStrength = 0, kStatVitality = 3, kStatMagic = 8, kStatStealth = 12, kStatSwimming = 15, kStatHealth = 16, kStatStamina = 17,
	kStatMana = 18,

	kHungry = 1, kStarving = 0x800,
	kSwimFlag = 0x227, kPoisonedFlag = 0x172, kPoisonedLine = 0x38,
	kWaterAmulet = 0x18B41, kMagicStaff = 0x18B75, kRing = 0x18B38, kBathedRing = 0x18B39, kEmptyAmphora = 0x18B11,
	kWalking = 0, kRunning = 2, kSwimming = 4, kSneaking = 7,
	kWalkMs = 3000,
	kPotionMs = 300000,          // the port's choice of how long a potion protects

	// system lines (tree 0, noun 1, verb 8)
	kLineSleptEnough = 40, kLineTired = 57, kLineExhausted = 58, kLineHungry = 59, kLineStarving = 60, kLineStillHungry = 61,
	kLineNotHungry = 62, kLineAte = 63, kLineSoggy = 81, kLineLearned = 102, kLineKnown = 103, kLineStarvingFight = 104,
	kLineHungryFight = 105, kLineOverloaded = 106, kLineCastAloft = 98, kLineAloft = 107, kLineEnemies = 109, kLineRingDrinks = 112, kLineRingNoBlood = 113,
	kLineRingAlready = 114, kLineRingDone = 115, kLineNonsense = 140,

	// sounds
	kSoundEat = 0xEDD6, kSoundHealth = 0xEE46, kSoundPills = 0xEE47, kSoundMana = 0xEDC9, kSoundChocolate = 0xEE50, kSoundDrown = 0xEB52
};

/// sub_4C6000: has the clock come to `mark`? Also just past midnight, for a mark late in the evening.
bool passed(double now, double mark) {
	const double d = now - mark;
	return (d >= 0 && d < 10000) || (now < 10000 && d <= -10000);
}
} // End of anonymous namespace

int RoomEngine::bankMoney() const {
	return (int)read32(_game + kGameBank);
}

void RoomEngine::setBankMoney(int amount) {
	write32(_game + kGameBank, (uint32_t)amount);
}

void RoomEngine::walked() {
	_walkMs = kWalkMs;
}

int RoomEngine::carriedWeight() const {
	int weight = 0;
	if (!_options.weight)
		return 0;
	for (const ItemStack &s : _inventory.items()) {
		const ItemInfo *info = Inventory::info(s.id);
		if (info)
			weight += info->weight * s.count;
	}
	return weight;
}

int RoomEngine::carryCapacity() const {
	return (_stats.value[kStatStrength] + 80) * 30;
}

void RoomEngine::setPosture(int posture) {
	_posture = posture;
	const uint32_t motion = read32(_player + kCharStruct);
	if (motion)
		write32(motion + 0x7C, (uint32_t)posture);
}

void RoomEngine::setRunsByDefault(bool run) {
	if (run == _runs)
		return;
	_runs = run;
	if (_posture == kWalking || _posture == kRunning)
		setPosture(run ? kRunning : kWalking);
}

void RoomEngine::heroSound(uint32_t id) {
	const uint32_t sound = newSound(id);
	if (sound)
		startSound(sound, 0);
}

/// A line about one of the hero's own doings (tree 0): all its parts.
bool RoomEngine::selfLine(int noun, int verb, int cond) {
	const QgmTree *t = _client->tree(0);
	bool said = false;
	for (int seq = 1; t; seq++) {
		const QgmNode *line = qgmFind(*t, noun, verb, cond, seq);
		if (!line)
			break;
		_combatLog.push_back(line->text);
		said = true;
	}
	return said;
}

/*------------------------------------------------------------------------ the tick -------------------------------------------------------------*/

void RoomEngine::heroTick(bool resting) {
	if (heroDead())
		return;
	const bool moving = !resting && _walkMs > 0;
	if (++_today.phase >= 3) {
		_today.phase = 0;
		heroRecover(resting, moving);
		poisonTick();
	}
	if (moving && _posture == kRunning) {
		_stats.awardStat(kStatVitality, 1);
		useStamina(3);
	}

	// the rest happens every 250 seconds of the game's clock
	const double now = timeOfDay();
	double next = _today.checkpoint;
	if (next > now + 300 || next < 0)
		next = now - 1;
	if (!passed(now, next)) {
		_today.checkpoint = next;
		return;
	}
	_today.checkpoint = now + 250;
	if ((read32(_game + kStory94) & 0x4000000) && !(read32(_game + kStory94) & 0x400000) && now >= 43200 && now < 64800)
		setBits(kStory94, 0x400000);
	if (read32(_game + kGameDayWord) != _today.lastDay) {
		newMorning(resting);
		_today.lastDay = read32(_game + kGameDayWord);
	}
	if (passed(now, _today.meal)) {
		mealTime();
		_today.meal = _today.meal == 21600 ? 64800 : 21600;
	}

	if (--_today.regen > 0)
		return;
	_today.regen = 5;
	if (_stats.value[kStatMagic] > 0)
		useMana(-1);
	const bool starving = (read32(_game + kStarveFlags) & kStarving) != 0;
	if (!starving) {
		if (!_today.tired)
			hurtHero(-1);
	} else if (!resting) {
		systemLine(fighting() ? kLineStarvingFight : kLineStarving);
		useStamina(15);
		hurtHero(10);
	}
}

/// The three-second part: what the hero is doing costs or restores stamina.
void RoomEngine::heroRecover(bool resting, bool moving) {
	if (resting) {
		useStamina(-2);
		return;
	}
	const int weight = carriedWeight(), capacity = carryCapacity();
	if (weight > capacity && moving) {
		int over = std::min(std::max(weight - capacity, 0x180), 0x600);
		if (_posture == kRunning)
			over *= 2;
		useStamina(over >> 7);
		_stats.awardStat(kStatStrength, 2);
		if (++_today.strain % 20 == 0)
			systemLine(kLineOverloaded);
		return;
	}
	if (flag(kSwimFlag)) {
		if (_inventory.find(kWaterAmulet)) {       // the port's choice: carried is worn, as with other gear
			if (moving && !skillCheck(kStatSwimming, 0, 100)) {
				_stats.awardStat(kStatVitality, 1);
				useStamina(3);
			}
		} else {
			holdBreath();
		}
		return;
	}
	if (read32(_game + kBreath)) {             // out of the water
		write32(_game + kBreath, 0);
		clearBits(kStateD4, 0x78000);
	} else if (_posture == kSneaking && moving) {
		skillCheck(kStatStealth, 400, 0);
	} else if (weight < capacity * 3 / 4 && _stamina < maxStat(kStatStamina)) {
		useStamina(_today.tired ? -1 : -2);
	}
}

/// Under water without the amulet: it tires, then it hurts, and at last it kills.
void RoomEngine::holdBreath() {
	const int effort = skillCheck(kStatSwimming, 100, 0) ? 20 : 30;
	useStamina(effort);
	const int breath = (int)read32(_game + kBreath) + effort;
	write32(_game + kBreath, (uint32_t)breath);
	if (!_stamina)
		hurtHero(effort);
	if (heroDead())
		return;
	if (breath >= 900) {
		hurtHero(maxStat(kStatHealth));
		return;
	}
	static const struct {
		int at;
		uint32_t bit;
		int line;
	} kStages[] = {{600, 0x40000, 149}, {420, 0x20000, 148}, {240, 0x10000, 146}, {90, 0x8000, 147}};
	for (const auto &stage : kStages) {
		if (breath < stage.at)
			continue;
		if (!(read32(_game + kStateD4) & stage.bit)) {
			setBits(kStateD4, stage.bit);
			systemLine(stage.line);
			if (stage.at == 600)
				heroSound(kSoundDrown);
		}
		break;
	}
}

void RoomEngine::poisonTick() {
	if (!flag(kPoisonedFlag))
		return;
	if (_poison <= 0) {
		_poison = _poisonDose = 0;
		setFlag(kPoisonedFlag, false);
		return;
	}
	const int dose = std::max(1, std::min(_poisonDose, _poison));
	_poison -= dose;
	const combat::Blow blow = {combat::kPoison, dose, combat::kNoRoll, 0};
	const int damage = wardOff(blow);
	heroHurtBy(damage, false);
	if (!heroDead() && damage >= maxStat(kStatHealth) / 5)
		systemLine(kPoisonedLine);
}

/// Breakfast or supper has come round (6:00 and 18:00): a hero still hungry from the last one starves.
void RoomEngine::mealTime() {
	if (!_options.hunger)
		return;
	if (read32(_game + kMealFlags) & kHungry) {
		setBits(kStarveFlags, kStarving);
		systemLine(fighting() ? kLineStarvingFight : kLineStarving);
		useStamina(30);
		hurtHero(20);
	} else if (read32(_game + kStoryA8) & 0x1000000) {
		clearBits(kStoryA8, 0x1000000);        // fed by someone else
	} else {
		setBits(kMealFlags, kHungry);
		systemLine(fighting() ? kLineHungryFight : kLineHungry);
	}
}

/// A new day: a night without sleep tells, and the story moves on.
void RoomEngine::newMorning(bool resting) {
	if (_today.slept >= 8) {
		_today.slept = std::max(0, _today.slept - 12);
	} else if (!resting) {
		++_today.tired;
		systemLine(_today.tired == 1 ? kLineTired : kLineExhausted);
	}

	auto word = [this](int at) {
		return read32(_game + at);
	};
	const uint32_t day = word(kGameDayWord), since = word(kStoryDay);
	const bool mage = (_stats.classFlags & Hero::kMage) != 0;
	// the bank is robbed
	if (day >= 3 && ((_stats.classFlags & Hero::kPaladin) || mage) && !(word(kStory94) & 0x4000000) && !(word(kStoryD0) & 2) &&
	        !(word(kStoryB4) & 0x4000000)) {
		setBits(kStoryB4, 0x4000000);
		write32(_game + kBankSaved, word(kGameBank));
		write32(_game + kGameBank, 0);
	}
	if ((word(kStory9C) & 0x400) && day > word(kQuestDay) + 4)
		setBits(kStory9C, 0x200);
	if ((word(kStoryC0) & 0x400) && !(word(kStoryC0) & 0x800) && day >= since + 2) {
		if (!(word(kMealFlags) & 0x600000))
			setBits(kMealFlags, 0x200000);
		else if (day >= since + 3 && !(word(kMealFlags) & 0x0C00))
			setBits(kMealFlags, 0x400);
		else if (day >= since + 4 && !(word(kStoryD0) & 0x18))
			setBits(kStoryD0, 8);
	} else if ((word(kStoryC0) & 0x8000000) && !(word(kStoryA0) & 0x20000000) && (day >= since + 3 || (word(kStoryC0) & 0x400000))) {
		setBits(kStoryA0, 0x20000000);
	} else if ((word(kStoryB0) & 0x1000) || ((word(kStoryC0) & 4) && !mage && (day >= since + 2 || (word(kStoryBC) & 0x40000000)))) {
		setBits(kStoryC8, 8);
	}
}

/*------------------------------------------------------------------------ sleep ----------------------------------------------------------------*/

/* sub_4C5E30: may the hero sleep here? Not with a hostile monster about; and, asked of a place (`anywhere` false), only in the wild. */
bool RoomEngine::canSleep(bool anywhere) const {
	for (const Foe &f : _foes)
		if (!f.dead && (!anywhere || !f.calm))
			return false;
	if (anywhere)
		return true;
	static const uint32_t kRooms[] = {260, 300, 470, 480, 700, 701, 702, 703, 704, 705, 720, 760, 761, 762, 763, 764, 765, 766, 767, 900};
	const uint32_t room = read32(_game + kGameRoom);
	return (room >= 580 && room <= 629) || std::find(std::begin(kRooms), std::end(kRooms), room) != std::end(kRooms);
}

/// Slot +0xC4: as after a good night.
void RoomEngine::fullyRested() {
	_today.tired = 0;
	_today.slept = 8;
}

/* Slot +0xC8 (0x4C5C80): sleep for `hours`. The clock runs, with everything that goes by it. */
void RoomEngine::sleep(int hours, bool announce) {
	if (heroDead())
		return;
	if (!canSleep(true)) {
		if (announce)
			systemLine(kLineEnemies);
		return;
	}
	_today.slept += hours;
	if (_today.slept >= 8 && _today.tired > 0) {
		_today.slept = std::max(0, _today.slept - 12);
		--_today.tired;
	}
	for (int i = 0; i < std::min(hours, 72) * 144 && !heroDead(); i++) {
		double now = timeOfDay() + 25;
		if (now >= 86400)
			write32(_game + kGameDayWord, read32(_game + kGameDayWord) + 1);
		setTimeOfDay(now);
		heroTick(true);
	}
	if (hours > 1 && _inventory.find(kMagicStaff))
		_inventory.remove(kMagicStaff);        // the summoned staff does not last
	restHero(hours / 12.0);
	if (announce)
		systemLine(kLineSleptEnough);
}

/*------------------------------------------------------------------------ what the hero does ---------------------------------------------------*/

bool RoomEngine::aloft() {
	if (!heroHas(combat::kLevitate))
		return false;
	systemLine(kLineAloft);
	return true;
}

/* The menu of a click on the hero (noun 4, verb 4 of tree 0; sub_458370). */
void RoomEngine::openSelfMenu() {
	if (heroDead() || locked() || menuOpen() || _posture == kSwimming || aloft())
		return;
	openMenu(0, 4, 4, 0, kSelfMenu);
}

bool RoomEngine::selfChoice(int cond, int phase) {
	enum { kWalk = 37, kRun = 38, kSneak = 39, kRest = 40, kSwim = 64 };
	if (phase == 1) {
		switch (cond) {
		case kWalk:
		case kRun:
			return true;
		case kSneak:
			return skillCheck(kStatStealth, 100, 0);
		case kSwim:
			return _number == 420;
		case kRest: {
			static const uint32_t kNoRest[] = {550, 560, 565, 570, 680, 681, 690, 691};
			return std::find(std::begin(kNoRest), std::end(kNoRest), read32(_game + kGameRoom)) == std::end(kNoRest);
		}
		default:
			return false;
		}
	}
	switch (cond) {
	case kWalk:
		setPosture(kWalking);
		break;
	case kRun:
		setPosture(kRunning);
		break;
	case kSneak:
		setPosture(kSneaking);
		break;
	case kSwim:
		setPosture(kSwimming);
		break;
	case kRest:
		sleep(1, true);
		break;
	default:
		break;
	}
	return false;      // nothing more is said
}

bool RoomEngine::eat(int amount) {
	if (!(read32(_game + kMealFlags) & kHungry) && _stamina >= maxStat(kStatStamina) - amount) {
		systemLine(kLineNotHungry);
		return false;
	}
	useStamina(-amount);
	if (read32(_game + kStarveFlags) & kStarving) {
		clearBits(kStarveFlags, kStarving);
		systemLine(kLineStillHungry);
	} else {
		systemLine(kLineAte);
		clearBits(kMealFlags, kHungry);
		heroSound(kSoundEat);
	}
	return true;
}

/* A scroll used on oneself teaches its spell, to whoever can read it. */
bool RoomEngine::readScroll(int verb) {
	static const struct {
		int verb, spell;
	} kScrolls[] = {{140, 21}, {141, 28}, {142, 25}, {197, 22}, {198, 23}, {199, 17}, {200, 15}, {201, 7}, {202, 19}, {203, 24}};
	if (!skillCheck(kStatMagic, 100, 0)) {
		systemLine(kLineNonsense);
		return false;
	}
	for (const auto &s : kScrolls) {
		if (s.verb != verb)
			continue;
		if (spellLevel(combat::kOpen + s.spell)) {
			systemLine(kLineKnown);
			return false;
		}
		_inventory.add(combat::kOpen + s.spell, 1);
		systemLine(kLineLearned);
		return true;
	}
	return false;
}

/* The items of QGHeroChar_OnClickEvent, told apart by their verbs. True if something came of it; `quiet` keeps refusals to itself. */
bool RoomEngine::useOnSelf(int item, bool quiet) {
	const ItemInfo *info = Inventory::info(item);
	if (heroDead() || !info || !_inventory.find(item))
		return false;
	const int verb = info->name;
	switch (verb) {
	case 11:                    // Sokolatak-ya
		break;
	case 12:
	case 13:
	case 14:
	case 15:
	case 16:                    // gyro and pizzas
	case 19:                    // fruit
		if (flag(kSwimFlag) && verb != 19) {
			systemLine(kLineSoggy);
			return false;
		}
		if (!eat(verb == 19 ? 25 : 100))
			return false;
		_inventory.add(item, -1);
		return true;
	case 39: {                  // the King's Ring: bathed in a paladin's blood
		if (_health >= maxStat(kStatHealth)) {
			systemLine(kLineRingNoBlood);
			return false;
		}
		if (!useSkill(0x297)) {
			systemLine(kLineRingAlready);
			return false;
		}
		if (!(read32(_game + kStoryDC) & 0x80000) || !(read32(_game + kStoryE8) & 0x10)) {
			systemLine(kLineRingDrinks);
			return true;
		}
		_inventory.add(kRing, -1);
		_inventory.add(kBathedRing, 1);
		setBits(kStoryD0, 0x4000);
		systemLine(kLineRingDone);
		return true;
	}
	case 40:                    // the drugged chocolates
		heroSound(kSoundChocolate);
		if (heroHas(combat::kPoisonCure)) {
			selfLine(4, verb, 121);
		} else {
			selfLine(4, verb, 0);
			showPage(0x6C, 0, later(0));
		}
		_inventory.add(item, -1);
		return true;
	case 41:
	case 42:                    // health potion, healing pills
		if (_health >= maxStat(kStatHealth)) {
			if (!quiet)
				selfLine(4, 42, 120);
			return false;
		}
		heroSound(verb == 41 ? kSoundHealth : kSoundPills);
		hurtHero(verb == 41 ? -1000 : -100);
		break;
	case 46:
	case 57:                    // Hippocrene water
	case 86:                    // stamina pills
	case 88:                    // vitality potion
		if (_stamina >= maxStat(kStatStamina)) {
			if (!quiet)
				selfLine(4, 46, 120);
			return false;
		}
		heroSound(verb == 88 ? kSoundHealth : kSoundPills);
		useStamina(verb == 88 ? -maxStat(kStatStamina) : -200);
		break;
	case 87:
	case 89:                    // mana pills, mana potion
		if (_mana >= maxStat(kStatMana)) {
			if (!quiet)
				selfLine(4, 87, 120);
			return false;
		}
		heroSound(kSoundMana);
		{
			static const double kBlue[3] = {0.0, 0.3, 1.0};
			double at[3];
			heroPosition(at);
			_world->emitParticles(0x84, at, kBlue);
		}
		setHeroStat(kStatMana, _mana + (verb == 89 ? 1000 : 100));
		break;
	case 85:                    // poison cure: it cures what is there, and guards against more for a while
		if (flag(kPoisonedFlag)) {
			setFlag(kPoisonedFlag, false);
			_poison = _poisonDose = 0;
		} else if (heroHas(item)) {
			return false;
		}
		_effects[item] = _clock + kPotionMs;
		break;
	case 90:                    // fire proofing
		if (heroHas(item))
			return false;
		_effects[item] = _clock + kPotionMs;
		break;
	case 96:                    // jalapeno
		heroSound(kSoundEat);
		break;
	case 122:                   // Handbook of Swimming
		if (flag(kSwimFlag)) {
			selfLine(4, verb, 100);
			return false;
		}
		if (!useSkill(0x2C6)) {
			selfLine(4, verb, 69);
			return false;
		}
		setHeroStat(kStatSwimming, _stats.value[kStatSwimming] + 100);
		break;
	case 124:
	case 125:                   // the Mystic Magnet
		useMagnet();
		return false;
	case 139:                   // water from the amphora, which stays
		_inventory.add(kEmptyAmphora, 1);
		break;
	case 140:
	case 141:
	case 142:
	case 197:
	case 198:
	case 199:
	case 200:
	case 201:
	case 202:
	case 203:
		if (!readScroll(verb))
			return false;
		_inventory.add(item, -1);
		return true;
	case 193:                   // Greek coffee
		useStamina(-100);
		break;
	default:
		if (!quiet && !selfLine(4, verb, 0))
			selfLine(4, 18, 0);        // "you can't use it that way"
		return false;
	}
	selfLine(4, verb, 0);
	_inventory.add(item, -1);
	return true;
}
