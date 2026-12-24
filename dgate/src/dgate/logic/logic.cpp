#include "dgate/logic/logic.h"

namespace DGate {

Logic::Logic(World &world, Text &text, const ProgramText &program, Random &random, Stage &stage)
	: _w(world), _s(world.state()), _v(world.state().vars), _text(text), _program(program), _random(random), _stage(stage), _verb(0), _dobj(0), _iobj(0),
	  _direction(0), _depth(0), _repeats(0), _turnLength(1), _currentEvent(0), _shownPicture(0) {
}

// ---- commands

void Logic::command(int verb, int dobj, int iobj) {
	_stage.turnStarts();
	_verb = verb;
	_dobj = dobj;
	_iobj = iobj;
	if (_verb == Verb::Go) {
		_direction = _dobj;
		_dobj = 0;
	}
	_stage.selectPictureWindow(1);
	_depth = 0;
	run(_verb, _dobj, _iobj);
	callObject(kPlayer, Phase::After);
	callObject(_v.currentRoom, Phase::After);
	advanceTime(false, _turnLength);
	_turnLength = 1;
	_v.turnCount++;
	_stage.redraw(Stage::kRoom);
	printChar('\v');
	_stage.turnEnds();
}

int Logic::run(int verb, int dobj, int iobj) {
	_depth++;
	if (_depth > 1 && verb == _verb && dobj == _dobj && iobj == _iobj) {
		if (++_repeats > 4) {
			print(text(0x8052C));
			return 2;
		}
	} else
		_repeats = 0;
	if (_depth > kDeepest) {             // two objects that pass a transfer on to each other: the original never comes back
		_depth--;
		return 1;
	}

	const int oldVerb = _verb, oldDobj = _dobj, oldIobj = _iobj;
	_verb = verb;
	_dobj = dobj;
	_iobj = iobj;

	int done = callObject(_v.currentRoom, Phase::RoomBefore);
	if (!done && !_w.isIn(kPlayer, _v.currentRoom))
		done = callObject(_w.location(kPlayer), Phase::RoomBefore);
	if (!done)
		done = callObject(kPlayer, Phase::ActorBefore);
	if (!done)
		done = beforeObjects();
	if (!done && _iobj) {
		done = callObject(_w.location(_iobj), Phase::HolderOfIndirect);
		if (!done)
			done = callObject(_iobj, Phase::Indirect);
	}
	if (!done && _dobj) {
		done = callObject(_w.location(_dobj), Phase::HolderOfDirect);
		if (!done)
			done = callObject(_dobj, Phase::Direct);
	}
	if (!done) {
		for (int i = 0; i < kVerbDefaultCount; i++) {
			if (kVerbDefaults[i].verb == _verb) {
				done = (this->*kVerbDefaults[i].function)();
				break;
			}
		}
	}

	_verb = oldVerb;
	_dobj = oldDobj;
	_iobj = oldIobj;
	_depth--;
	return done;
}

int Logic::callObject(int obj, int phase) {
	const int i = _w.handler(obj);
	return i > 0 && i <= kObjectFunctionCount && kObjectFunctions[i - 1] ? (this->*kObjectFunctions[i - 1])(phase) : 0;
}

// Rules that come before those of the objects, whatever the objects are
int Logic::beforeObjects() {
	switch (_verb) {
	case Verb::Take:
		if (_v.playingAsDog) {
			// Haplo's body is still in the cell: only what a dog can carry, one thing at a time
			switch (_dobj) {
			case Obj::SilverKey:
			case Obj::KeyRing:
			case Obj::Pendant375:
			case Obj::Dishes:
			case Obj::Chair380:
			case Obj::Bar386:
			case Obj::Bottle387:
			case Obj::Bottle388:
			case Obj::Bottle389:
			case Obj::Bottle390:
			case Obj::Bottle391:
			case Obj::Bottle392:
			case Obj::Tablecloth:
			case Obj::SangDrax:
				if (countContents(kPlayer, 0) != 0) {
					print(msg(6, 26));
					return 1;
				}
				break;
			case Obj::Water:
				return run(Verb::Drink87, Obj::Water, Obj::None);
			default:
				if (_w.type(_dobj) == kCharacter)
					print(msg(6, 24));
				else
					print(msg(6, 25), name(kThe, _dobj));
				return 1;
			}
		}
		if (!_w.isIn(_dobj, kPlayer, 0))
			return 0;
		print(msg(6, 27), name(kThe, _dobj));
		return 1;
	case Verb::Put: {
		if (_dobj == Obj::Bucket && _iobj == Obj::Hook && _w.hasAttr(Obj::Hook, kAttrOwn)) {
			print(msg(6, 15), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
			return 1;
		}
		if (_w.type(_dobj) == kCharacter) {
			print(msg(6, 16), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)),
					name(kSubject | kVerb, _dobj, text(0x8119E /* want */)));
			return 1;
		}
		// These can be put there without having them
		if (_w.isInside(_dobj, kPlayer) || _dobj == Obj::Candle || _dobj == Obj::Water || (_dobj == Obj::Ember && _iobj == Obj::Object259) ||
				(_dobj == Obj::Globe && (_iobj == Obj::Stand || _iobj == Obj::Rug)))
			return 0;
		const bool in = _w.hasAttr(_iobj, kAttrContainer) || _w.hasAttr(_iobj, kAttrMassNoun) || _w.type(_iobj) == kCharacter;
		print(msg(6, 17), name(kThe, _dobj), name(kObject, _dobj), in ? 'i' : 'o', name(kThe | kPeriod, _iobj));
		return 1;
	}
	case Verb::TalkTo:
		if (!_v.playingAsDog)
			return 0;
		_stage.playSound(2526, 1, 0);
		print(text(0x81268 /* "Ruff." */));
		return 1;
	case Verb::Give:
		if (_w.isInside(_dobj, kPlayer))
			return 0;
		print(msg(6, 3), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
		return 1;
	case Verb::UseMagicOn:
		return useMagic();
	case Verb::Drop:
		if (_w.isIn(_dobj, kPlayer))
			return 0;
		print(msg(6, 28), name(kThe, _dobj));
		return 1;
	case Verb::Shoot:
		if (_w.isIn(Obj::Bow456, kPlayer))
			return 0;
		print(msg(5, 66));
		return 1;
	default:
		return 0;
	}
}

int Logic::useMagic() {
	_x.pathSpellCast = 0;
	if (!_w.hasAttr(_dobj, kAttrMagicTarget)) {
		print(msg(5, 9), name(kThe, _dobj));
		return 1;
	}
	_v.chosenSpell = _x.pathSpell = _stage.chooseSpell();
	if (_v.chosenSpell == 0) {
		print(msg(5, 7));
		return 1;
	}
	if (_v.chosenSpell < 0) {
		print(msg(5, 8));
		_x.pathSpellCast = 1;
		return 1;
	}
	if (_v.chosenSpell == Verb::CastRuneTransfer) {
		// This spell needs a second object. For some it takes no time to get to that question.
		switch (_dobj) {
		case 61:
		case 146:
		case 278:
		case 348:
		case 349:
		case 351:
		case 363:
		case 375:
		case 412:
		case 413:
		case 470:
		case 473:
		case 475:
			_turnLength = 0;
			break;
		default:
			break;
		}
		_verb = Verb::Transfer;
	}
	return run(_v.chosenSpell, _dobj, _iobj);
}

int Logic::take(int obj) {
	if (_w.checkFit(obj, kPlayer, 0) == World::kInsideItself)
		return 0;
	_w.move(obj, kPlayer, 0);
	if (_w.points(obj)) {
		addScore(_w.points(obj), true, false);
		_w.setPoints(obj, 0);
	}
	_w.setAttr(obj, kAttrDone);
	_w.clearAttr(obj, kAttrTakeOffered);
	_w.setAttr(obj, kAttrPortable);
	_w.setAttr(obj, kAttrMentioned);
	return 1;
}

// ---- time

void Logic::setEvent(int id, int turns) {
	int i = 0;
	while (i < _s.eventCount && _s.events[i].id != id)
		i++;
	if (i >= GameState::kMaxEvents)
		return;                                  // the original prints an error; it can't happen in the game
	_s.events[i].id = (uint8)id;
	_s.events[i].turns = (int16)turns;
	if (i >= _s.eventCount)
		_s.eventCount = i + 1;
}

void Logic::removeEvent(int id) {
	for (int i = 0; i < _s.eventCount; i++) {
		if (_s.events[i].id == id) {
			for (int j = i; j + 1 < _s.eventCount; j++)
				_s.events[j] = _s.events[j + 1];
			if (i <= _currentEvent)
				_currentEvent--;
			_s.eventCount--;
			return;
		}
	}
}

int Logic::turnsLeft(int id) const {
	for (int i = 0; i < _s.eventCount; i++) {
		if (_s.events[i].id == id)
			return _s.events[i].turns;
	}
	return kNeverHappens;
}

int Logic::fireEvent(int id) {
	return id > 0 && id < kEventFunctionCount && kEventFunctions[id] ? (this->*kEventFunctions[id])() : 0;
}

void Logic::advanceTime(bool untilSomething, int turns) {
	const int savedEvent = _currentEvent;
	for (int turn = 0; turn < turns; turn++) {
		bool happened = callObject(_v.currentRoom, Phase::Turn) != 0;
		for (_currentEvent = 0; _currentEvent < _s.eventCount; _currentEvent++) {
			TimedEvent &event = _s.events[_currentEvent];
			if (event.turns > 0) {
				event.turns--;
				continue;
			}
			// It is time. An event with -1 turns happens every turn. The function can remove its own event and others, or set a new time.
			const int id = event.id, before = event.turns;
			if (fireEvent(id))
				happened = true;
			if (_turnLength > 1) {
				turns = std::max(turns, _turnLength);
				_turnLength = 1;
				untilSomething = false;
			}
			if (_currentEvent < 0 || _s.events[_currentEvent].id != id)
				continue;
			const int now = _s.events[_currentEvent].turns;
			if (now == 0 && before == 0) {
				for (int i = _currentEvent; i + 1 < _s.eventCount; i++)
					_s.events[i] = _s.events[i + 1];
				_s.eventCount--;
				_currentEvent--;
			} else if (now != -1 && before <= 0)
				_currentEvent--;                 // look at it again: this turn counts
		}
		_v.minuteOfDay++;
		_v.dayNumber += _v.minuteOfDay / 1440;
		_v.minuteOfDay %= 1440;
		if (untilSomething && happened)
			break;
	}
	_currentEvent = savedEvent;
}

// ---- the people who come along

void Logic::showParty(int count, bool always) {
	_v.partyCount = count;
	_stage.drawParty(count, always);
}

// The original looks one place further than the last in the list, which is empty or has the one who left last
bool Logic::inParty(int obj) const {
	for (int i = 0; i <= _v.partyCount; i++) {
		if (_v.partyList[i].object == obj)
			return true;
	}
	return false;
}

void Logic::joinParty(int obj) {
	const int n = _v.partyCount;
	if (n == 4)
		return;
	_v.partyList[n].picture = _w.icon(obj);
	_v.partyList[n].object = obj;
	showParty(n + 1, n + 1 == 3);
	_x.partyChanged = 1;
}

void Logic::leaveParty(int obj) {
	int i = 0;
	while (i <= _v.partyCount && _v.partyList[i].object != obj)
		i++;
	if (i > _v.partyCount)
		return;
	for (; i <= _v.partyCount && i < 4; i++)
		_v.partyList[i] = _v.partyList[i + 1];
	const int n = _v.partyCount - 1;
	_v.partyList[n].picture = 0;
	_v.partyList[n].object = 0;
	showParty(n, n == 2);
	_x.partyChanged = 1;
}

void Logic::playAsDog(bool on) {
	_v.playingAsDog = on;
	if (on) {
		showParty(0, false);
		_v.partyList[0].picture = 0;
		_v.partyList[0].object = 0;
	} else
		showParty(1, false);
}

// While the player is somebody else, or has been robbed, the things keep their order in lists of their own

void Logic::stashThings() {
	_v.stashedInventory = (int16)_w.first(kPlayer, 0);
	for (int i = _v.stashedInventory; i; i = _w.next(i))
		_w.setLocation(i, 0);
	_w.setFirst(kPlayer, 0, 0);
}

void Logic::returnThings(bool wearThem) {
	for (int i = _v.stashedInventory; i;) {
		const int next = _w.next(i);
		_w.move(i, Obj::Stuff, 1);
		i = next;
	}
	while (_w.first(Obj::Stuff, 1))
		take(_w.first(Obj::Stuff, 1));
	for (int i = _v.stashedWornItems; i;) {
		const int next = _w.next(i);
		take(i);
		if (wearThem)
			_w.move(i, kPlayer, 1);
		i = next;
	}
}

// ---- conversations

bool Logic::dialogFlag(int id, int item) const {
	if (id < 0x8000)
		return id < (int)sizeof(_v.dialogNodeFlags) && (_v.dialogNodeFlags[id] & 1);
	id -= 0x8000;
	if (id >= kDialogMenuCount)
		return false;
	return (item < 0 || item >= kDialogMenus[id].count ? _v.dialogMenuFlags[id] : _v.dialogItemFlags[kDialogMenus[id].first + item]) & 1;
}

void Logic::setDialogFlag(int id, int item, bool on) {
	uint8 *flag;
	if (id < 0x8000) {
		if (id >= (int)sizeof(_v.dialogNodeFlags))
			return;
		flag = &_v.dialogNodeFlags[id];
	} else {
		id -= 0x8000;
		if (id >= kDialogMenuCount)
			return;
		flag = item < 0 || item >= kDialogMenus[id].count ? &_v.dialogMenuFlags[id] : &_v.dialogItemFlags[kDialogMenus[id].first + item];
	}
	*flag = (uint8)(on ? *flag | 1 : *flag & ~1);
}

// ---- magic

int Logic::learnSpell(int verb) {
	for (int i = 0; i < kSpellCount; i++) {
		if (kSpells[i].verb == verb) {
			if (!_v.spellsKnown[i]) {
				_v.spellsKnown[i] = 1;
				for (int j = 0; j < kSpells[i].runeCount; j++)
					_v.runesKnown[kSpells[i].runes[j] - 1] = 1;
			}
			return i;
		}
	}
	return -1;
}

int Logic::spellPage(int book, int page) const {
	for (int i = 0; i < 3 && _v.bookPagesRead[i][0] != -1; i++) {
		if (_v.bookPagesRead[i][0] == book && _v.bookPagesRead[i][1] == page)
			return _v.bookPagesRead[i][2] ? i + 1 : -(i + 1);
	}
	return 0;
}

} // namespace DGate
