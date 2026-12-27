#include "room200.h"

static const double kOpenAt = 23400.0;    // 06:30
static const double kCloseAt = 64800.0;   // 18:00

static bool isClosedAt(double t) {
	return t < kOpenAt || t >= kCloseAt;
}

void Room200Market::init(Game &game) {
	static const uint32_t ids[3] = {200098, 200099, 200097};
	for (int i = 0; i < 3; i++) {
		_gfx[i] = game.newGraphic(ids[i]);
		game.viewAddGraphic(_gfx[i]);
	}
	static const int objs[4][2] = {{0x24, 4}, {0x25, 3}, {0x26, 0x16}, {0x27, 1}};   // object id, nav entry slot (NewCharacterD4 args in Room200)
	for (int i = 0; i < 4; i++) {
		_npc[i] = game.spawnActor(objs[i][0], objs[i][1]);
		game.setActorPresent(_npc[i], false);
	}
	// Rest poses are the controller's state 0 (class tables 4..7): vendor WELCOME frame 0, juggler FOLD1 frame 20, musician END_SONG last frame, dog DRINK1 (posture 1).
	// Only the juggler has the idle timer (net message 7: wait 5000 ms +-50%, active 6000 ms +-40%); its active/end animations are inferred from the state 0x17/0x18 sequences (FOLD1 reversed, ENDJUG1)
	// and the animation names (JUGGLE4 while active).
	for (int i = 0; i < 4; i++)
		game.setActorClass(_npc[i], 4 + i);
	game.setActorRest(_npc[0], 3600, 0);
	game.setActorRest(_npc[1], 3701, 20);
	game.setActorRest(_npc[2], 3801, 27);
	game.setActorRest(_npc[3], 3900, 0);
	game.setActorPosture(_npc[3], 1);   // the dog: net message 6 (SetState) with 1 = block 1 of its rest chain, DRINK1
	game.setActorIdleCycle(_npc[1], 0x80001388, 0x66001770, 3702, 3700);
	_created = true;
	apply(game, isClosedAt(game.timeOfDay()));
}

void Room200Market::update(Game &game) {
	if (!_created)
		return;
	bool c = isClosedAt(game.timeOfDay());
	if (c != _closed)
		apply(game, c);
}

uint32_t Room200Market::killedBit(int index) {
	// Init order of the NPC blocks: 0x25 -> 0x1000000, 0x26 -> 0x2000000, 0x24 -> 0x4000000, 0x27 -> 0x8000000 (index = object - 0x24)
	static const uint32_t bits[4] = {0x4000000, 0x1000000, 0x2000000, 0x8000000};
	return bits[index & 3];
}

Room200Market::SayKey Room200Market::killLine(int index) {
	// Say(tree, noun, verb = 8 (kill), cond) as pushed by the handler; texts: 201/1/8/95 "Your spell has extremely gruesome results." (0x25 juggler), 201/25/8/95 "You utterly destroy the poor, innocent musician." (0x26),
	// 203/1/8/87 "You disintegrate this doggy." (0x27); the vendor's call is Say(202, 8, 8, 84), whose key is not in the tree (the Katta line is 202/13/8/84: "You completely obliterate this kind Katta.")
	static const SayKey keys[4] = {{202, 8, 8, 84}, {201, 1, 8, 95}, {201, 25, 8, 95}, {203, 1, 8, 87}};
	return keys[index & 3];
}

void Room200Market::killed(Game &game, int index) {
	if (index < 0 || index >= 4)
		return;
	game.setSessionFlagsAC(killedBit(index), true);
	game.killActor(_npc[index]);   // command 0x1A: the body flies apart
	SayKey k = killLine(index);
	// FIXME: the original asks for noun 8 for the vendor, which the message tree does not have (the Katta line is noun 13); the original probably reports a missing line, we speak the intended one.
	if (!game.say(k.tree, k.noun, k.verb, k.cond) && index == 0)
		game.say(k.tree, 13, k.verb, k.cond);
}

bool Room200Market::musicianEvent(Game &game, int event, int verb) {
	if (_npc[2] < 1 || _npc[2] > (int)game.actors().size() || !game.actors()[_npc[2] - 1].present)
		return false;
	const int kTree = 201, kNoun = 25, kObj = 0x26, kState = 25;
	if (event == 9 || event == 13) {   // look / touch: noun 25, verb 1 or 4, cond 0 (Say via QGGame +0x128)
		game.say(kTree, kNoun, event == 9 ? 1 : 4, 0);
		return true;
	}
	if (event != 14)
		return false;
	if (verb == 9 || verb == 0x2F) {
		if (verb == 9) {
			inventory.add(0x18B2A, -1);   // the flower is used up
		} else if (!inventory.pay(1)) {   // verb 0x2F gives a drachma (QGGame+0x1D8)
			game.say(160, 80, 4, 1);          // "You don't have enough money."
			return true;
		}
		if (++_gifts % 10 == 1)
			hero.awardPoints(50);                           // (every 10th gift the original also calls hero slot +0x80(50))
		Script &s = game.newScript();
		if (_bubble) {
			// the bubble already exists: she plays "thanks" (PLAYTHNX, block 7) after 500 ms, then PLAY loops (block 2)
			s.addAtom(0, 500, 0, kObj, kState, 7);
			s.addAtom(0xC0000000, 0, 0, kObj, kState, 2);
		} else {
			// first gift: the bubble appears (1500 ms), THANKS (block 6), then she starts playing again (block 3)
			_bubble = true;
			s.addAtom(0, 0, 0, kObj, kState, 6);
			s.addAtom(0xC0000000, 0, 0, kObj, kState, 3);
		}
		game.say(kTree, kNoun, verb, 0);
		return true;
	}
	if (verb == 0x61)
		return false;
	game.say(kTree, kNoun, 0x10, 0);   // refuses
	return true;
}

bool Room200Market::jugglerEvent(Game &game, int event, int verb) {
	const int kTree = 201;
	if (event == 9) {
		game.say(kTree, 23, 1, 0);
		return true;
	}
	if (event == 13) {
		// greeting state from the story flags (room +0x100)
		if (story.shopBusy)
			_conv = 5;
		else if ((story.flagsA4 & 0x20000) && !(story.flagsB0 & 0x10000000))
			_conv = 3;
		else if ((story.flagsC0 & 0x400) && !(story.flagsC0 & 0x800) && !(story.flagsB0 & 0x8000000))
			_conv = 2;
		else if (!(story.flagsB0 & 0x4000000))
			_conv = 1;
		else
			_conv = 4;
		// the greeting lines (noun, verb 8, cond); the follow-up menu page (Ask about ...) is not ported
		switch (_conv) {
		case 1:
			game.say(kTree, 3, 8, 8);
			break;
		case 2:
			game.say(kTree, 12, 8, 0x42);
			break;
		case 3:
			game.say(kTree, 13, 8, 0x43);
			break;
		case 4:
			game.say(kTree, 14, 8, story.soundPlaying ? 0x48 : 0x0D);
			break;
		case 5:
			if (story.heroType == 10)
				game.say(kTree, 15, 8, 0x49);
			else if (story.heroType == 20)
				game.say(kTree, 15, 8, 0x4A);
			else if (story.heroType == 25)
				game.say(kTree, 15, 8, 0x4B);
			break;
		}
		return true;
	}
	if (event != 14)
		return false;
	if (verb == 0x11) {
		inventory.add(0x18B1E, -1);   // the given item is used up
		game.say(kTree, 1, 0x11, 0);
		if (!(story.flagsB0 & 0x20000000)) {
			story.flagsB0 |= 0x20000000;   // first time: hero slot +0x80(100)
			hero.awardPoints(100);
		}
		return true;
	}
	if (verb == 0x17) {
		if (story.flagsC8 & 0x100)
			return false;
		story.flagsC8 |= 0x100;
		// the balloon picture: the line cycles through its sub-messages (Game::nextSeq); when it ends callback 0x1000A240 clears the counter and opens the food stand dialog
		++talkCounter;
		game.say(kTree, 1, 0x17, 0, [this]() {
			talkCounter = 0;
			int mode;
			std::vector<TradeEntry> wares = jugglerWaresList(&mode);
			if (openTrade)
				openTrade(wares, mode);
		});
		return true;
	}
	if (verb == 0x61)
		return false;
	game.say(kTree, 1, 8, 1);   // refuses the gift (three variants by sequence)
	return true;
}

static int dialogMode(const Room200Market::Story &st) {
	int mode = 2;
	if ((st.flagsC8 & 0x200) || (st.flagsA4 & 0x20000))
		mode = 1;
	if ((st.flagsC8 & 0x200) && (st.flagsA4 & 0x20000))
		mode = 0;
	return mode;
}

std::vector<Room200Market::TradeEntry> Room200Market::jugglerWaresList(int *mode) {
	std::vector<TradeEntry> l;
	*mode = 1;
	l.push_back({0x18B20, 1, -1, -1});    // fruit
	l.push_back({0x18B17, 5, -1, -1});
	l.push_back({0x18B1D, 10, -1, -1});   // artichoke pizza
	l.push_back({0x18B1A, 15, -1, -1});
	l.push_back({0x18B18, 20, -1, -1});
	if ((story.flagsC8 & 0x100) && !(story.flags98 & 0x400))
		l.push_back({0x18B59, 100, 1, 0x4A});
	return l;
}

std::vector<Room200Market::TradeEntry> Room200Market::vendorBuyList(int *mode) {
	std::vector<TradeEntry> l;
	*mode = dialogMode(story);
	l.push_back({0x18B35, 10, -1, -1});     // bead necklace
	l.push_back({0x18B42, 40, -1, -1});     // jewelry
	if (!(story.flags98 & 0x4000))
		l.push_back({0x18B3C, 200, 1, 0x4E});   // good luck charm
	if (!inventory.find(0x18B37) && !(story.flagsB0 & 0xC0000000u) && !(story.flagsB4 & 1))
		l.push_back({0x18B37, 500, 1, -1});     // Hera's ring
	return l;
}

std::vector<Room200Market::TradeEntry> Room200Market::vendorSellList(int *mode) {
	std::vector<TradeEntry> l;
	*mode = dialogMode(story);
	// the original adds each entry with count -1 and then removes what the hero does not own (FindItem fails): same result
	struct {
		int item, price, count, aux;
	} wares[] = {{0x18B35, 5, -1, -1}, {0x18B42, 20, -1, -1}, {0x18B3C, 100, 1, 0x1E4}, {0x18B37, 250, -1, -1}, {0x18B5A, 1, -1, -1}};
	for (auto &w : wares) {
		if (inventory.find(w.item))
			l.push_back({w.item, w.price, w.count, w.aux});
	}
	return l;
}

std::vector<Room200Market::TradeEntry> Room200Market::dogWaresList(int *mode) {
	std::vector<TradeEntry> l;
	*mode = 2;
	if ((story.flagsB8 & 4) || inventory.find(0x18B55))
		*mode = 1;
	if ((story.flagsB8 & 4) && inventory.find(0x18B55))
		*mode = 0;
	l.push_back({0x18B11, 20, -1, -1});     // amphora
	l.push_back({0x18B45, 50, 1, 0x28E});   // map
	l.push_back({0x18B55, 100, 1, 0x251});  // balloon painting
	if ((story.flagsD8 & 8) && !(story.flagsD8 & 0x400000))
		l.push_back({0x18B66, 100, 1, 0x256});   // imitation blackbird
	return l;
}

bool Room200Market::confirmTrade(Game &game, TradeEntry &e, int qty, bool buying) {
	int total = e.price * qty;
	if (buying) {
		if (!inventory.payTrade(total, savings)) {
			game.say(160, 0x74, 0, qty > 1 ? 0x6D : 0);
			return false;
		}
		inventory.add(e.item, qty);
	} else {
		if (!inventory.find(e.item))
			return false;
		inventory.pay(-total);
		if (e.item < Inventory::kFirstKeyItem)
			inventory.add(e.item, -qty);
	}
	if (e.count != -1)
		e.count -= qty;
	if (e.aux != -1) {
		if (!hero.useSkillId(e.aux))
			hero.setFlag(e.aux, true);
	}
	return true;
}

bool Room200Market::lineChosen(int tree, int noun, int verb, int cond) {
	enum { kThiefKit = 0x18B28 };
	if (tree == 205) {   // the hero's own choices at the stands
		if (verb == 4 && cond == 3 && (noun == 14 || noun == 0x1E || noun == 0x1F || noun == 0x20 || noun == 0x21 || noun == 0x41 || noun == 0x14))
			return true;   // 'Steal ...': the original asks a game object's HasSize() predicate, true in a running game
		if (verb == 4 && cond == 11 && noun == 3)   // 'Pick the Lock': a thief, or anyone carrying the thief kit
			return (hero.classFlags & 4) || inventory.find(kThiefKit);
		if (verb == 4 && cond == 11 && noun == 25)   // the same for stat 13 > 0
			return hero.value[13] > 0 || inventory.find(kThiefKit);
		return true;
	}
	if (cond == 79 || cond == 91) {   // 'Make Thief Sign' (79 vendor / dog, 91 juggler): hidden once it was used (lineDone)
		uint32_t bit = tree == 201 ? 0x800000 : tree == 202 ? 0x10000000 : 0x40000000;
		return !(story.flagsD0 & bit);
	}
	if (tree == 203 && noun == 1 && verb == 29 && cond == 48)   // 'Tell about your Balloon'
		return (story.flags94 & 0x400) && !(story.flags98 & 0x20);
	if (tree == 203 && noun == 1 && verb == 29 && cond == 52)   // 'Ask about Invaders'
		return (story.flagsC0 & 0x400) && !story.roomField8;
	if (tree == 203 && noun == 1 && verb == 29 && cond == 53)   // 'Ask about Rites of Rulership'
		return (story.flagsC0 & 0x400) != 0;
	switch (tree) {
	case 201:   // the juggler
		if (cond == 15)
			story.flagsB0 |= 0x4000000;
		else if (cond == 68)
			story.flagsB0 |= 0x8000000;
		else if (cond == 69)
			story.flagsB0 |= 0x10000000;
		break;
	case 202:   // the vendor
		if (cond == 9)
			story.flagsC4 |= 0x8000;
		else if (cond == 18)
			story.flagsC4 |= 0x10000;
		else if (cond == 26)
			story.flagsC4 |= 0x20000;
		break;
	case 203:   // the dog
		if (cond == 23)
			story.flagsD4 |= 0x80000000u;
		else if (cond == 16)
			story.flagsD4 |= 0x40000000u;
		else if (cond == 30)
			story.flagsD8 |= 1;
		else if (cond == 37)
			story.flagsD8 |= 2;
		else if (cond == 44)
			story.flagsD8 |= 4;
		break;
	}
	return true;
}

bool Room200Market::lineDone(int tree, int cond) {
	if (cond != 0x4F && cond != 0x5B)
		return false;
	if (tree == 201)
		story.flagsD0 |= 0x800000;
	else if (tree == 202)
		story.flagsD0 |= 0x10000000;
	else if (tree == 203)
		story.flagsD0 |= 0x40000000;
	return false;
}

bool Room200Market::vendorEvent(Game &game, int event, int verb) {
	const int kTree = 202;
	if (event == 9) {
		game.say(kTree, 8, 1, 0);
		return true;
	}
	if (event != 14 || _closed || (story.flagsAC & 0x800000))
		return false;
	switch (verb) {
	case 9:
		if (!(story.flagsC4 & 0x40000)) {
			story.flagsC4 |= 0x40000;
			hero.awardPoints(100);
		}
		inventory.add(0x18B2A, -1);
		game.say(kTree, 8, verb, 0);
		break;
	case 0x11:
		if (!(story.flagsC4 & 0x80000)) {
			story.flagsC4 |= 0x80000;
			hero.awardPoints(100);
		}
		inventory.add(0x18B1E, -1);
		game.say(kTree, 8, verb, 0);
		break;
	case 0x12:
		hero.awardPoints(100);
		inventory.add(0x18B4F, -1);
		hero.useSkill(0xB1);
		game.say(kTree, 8, 0x12, 0);   // (the original runs this in a locked-controls script, with an unexplained atom 0x6E after it)
		break;
	case 0x0A:
	case 0x0B:
	case 0x0C:
	case 0x0D:
	case 0x0E:
	case 0x0F:
	case 0x10:
		game.say(kTree, 8, verb, 0);
		break;
	case 0x61:
		game.say(kTree, 14, 8, 0x52);
		break;
	case 0x34:
	case 0x86:
		break;   // the trade dialog (QGGame slot +0x80) is not ported
	default:
		game.say(kTree, 8, 8, 0x2A);
		break;
	}
	return false;   // the original returns 0 for all of these (the line is spoken by the handler itself)
}

bool Room200Market::dogEvent(Game &game, int event, int *verb) {
	const int kTree = 203;
	if (event == 9) {
		game.say(kTree, 1, 1, 0);
		return true;
	}
	if (event == 13) {
		if (story.shopBusy)
			_conv = 7;
		else if ((story.flagsD8 & 8) && !(story.flagsD8 & 0x400000) && !(story.flagsD8 & 4))
			_conv = 5;
		else if ((story.flags98 & 0x20) && !(story.flagsD8 & 2))
			_conv = 4;
		else if ((story.flagsC0 & 4) && !(story.flagsD8 & 1))
			_conv = 3;
		else if ((story.flagsAC & 0x40) && !(story.flagsD4 & 0x80000000u))
			_conv = 2;
		else if (!(story.flagsD4 & 0x40000000))
			_conv = 1;
		else
			_conv = 6;
		static const int kConds[8] = {0, 3, 0x12, 0x19, 0, 0x27, 0x2E, 0};
		int cond = kConds[_conv];   // states 1-3, 5, 6; 4 and 7 depend on a flag / the hero type
		if (_conv == 4)
			cond = (story.flagsD8 & 0x80) ? 0x21 : 0x20;
		else if (_conv == 7)
			cond = story.heroType == 10 ? 0x36 : story.heroType == 20 ? 0x37 : story.heroType == 25 ? 0x38 : 0;
		if (cond)
			game.say(kTree, 1, 8, cond);
		return true;
	}
	if (event != 14)
		return false;
	switch (*verb) {
	case 0x0F:
		if (!(story.flagsD8 & 0x20)) {
			story.flagsD8 |= 0x20;   // first gift: hero slot +0x80(50)
			hero.awardPoints(50);
		}
		inventory.add(0x18B1D, -1);   // the given item is used up
		game.say(kTree, 1, 0x0F, 0);
		return true;
	case 0x13:
		if (!(story.flagsD8 & 0x10)) {
			story.flagsD8 |= 0x10;
			hero.awardPoints(50);
		}
		inventory.add(0x18B20, -1);   // the given item is used up
		game.say(kTree, 1, 0x13, 0);
		return true;
	case 0x6E:
		if (!(story.flagsD8 & 8)) {
			hero.useSkill(0x243);   // the statue
			inventory.add(0x18B32, -1);   // the given item is used up
			game.say(kTree, 1, 0x6E, 0);
		} else {
			*verb = 0xB9;   // already done: the verb is replaced and the default handler runs
			game.say(kTree, 1, 0xB9, 0);
		}
		return true;
	case 0x61:
		return false;   // the hero's own line (200-tree noun 0x40, cond 0x15) is not spoken here
	case 0x0C:
		game.say(kTree, 1, 0x0C, 0);
		return true;
	default:
		game.say(kTree, 1, 0x12, 0);
		return true;
	}
}

void Room200Market::dismiss(Game &game, int index) {
	if (index >= 0 && index < 4) {
		game.deleteActor(_npc[index]);
		_npc[index] = 0;
	}
}

void Room200Market::apply(Game &game, bool closed) {
	static const int kStallRegions[] = {0x32, 0x0E, 0x33, 0x34, 0x14, 0x42, 0x4F};
	_closed = closed;
	for (int i = 0; i < 4; i++) {
		// Vendors are out only during opening hours and are spawned once per visit, unless already killed (bit set in QGGame+0xAC, not cleared again)
		if (closed) {
			game.setActorPresent(_npc[i], false);
			_spawned[i] = false;
		} else if (!_spawned[i] && !(game.sessionFlagsAC() & 0x800000) && !(game.sessionFlagsAC() & killedBit(i))) {
			_spawned[i] = true;
			game.setActorPresent(_npc[i], true);
		}
	}
	for (int i = 0; i < 3; i++)
		game.graphicDraw(_gfx[i], closed);
	if (closed) {
		for (size_t i = 0; i < sizeof(kStallRegions) / sizeof(kStallRegions[0]); i++)
			game.setRegionState(kStallRegions[i], 1);
	} else {
		for (size_t i = 0; i < sizeof(kStallRegions) / sizeof(kStallRegions[0]); i++)
			game.setRegionState(kStallRegions[i], 0);
		game.setRegionState(0x50, 0);
		game.setRegionState(0x51, 0);
	}
}
