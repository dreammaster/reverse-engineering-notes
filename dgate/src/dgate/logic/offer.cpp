/* The command line: what the player can do with the things that are chosen so far, and how that is called (original: verb_offered? 0x18174). */
#include "dgate/logic/logic.h"

#include <algorithm>

#include "dgate/tables/screen.h"

namespace DGate {

using namespace Tables;

const Logic::Overlay *Logic::overlays(uint32 table) {
	for (int i = 0; i < kOverlayTableCount; i++) {
		const OverlayTable &t = kOverlayTables[i];
		if (table >= t.address && table < t.address + 12u * t.count)
			return &kOverlays[t.first + (table - t.address) / 12];
	}
	return nullptr;
}

bool Logic::overlayVisible(const Overlay &o) const {
	if (o.condition && !overlayCondition(o.condition))
		return false;
	if (o.object && !o.place && !o.condition && !o.attribute && !canSee(o.object))
		return false;
	if (o.place && !_w.isIn(o.object, o.place))
		return false;
	return !o.attribute || _w.hasAttr(o.object, o.attribute);
}

bool Logic::canSee(int obj) const {
	if (obj == kPlayer || obj == _v.currentRoom)
		return true;
	// The player and what is around him, up to the first thing that can't be looked out of
	std::vector<int> around;
	int visible = -1;
	for (int o = kPlayer; o; o = _w.location(o)) {
		if (visible < 0 && _w.location(o) && !_w.contentsVisible(_w.location(o), _w.slot(o)))
			visible = (int)around.size();
		around.push_back(o);
	}
	// From the object outwards until something is there that has the player in it too
	for (int o = obj; o;) {
		for (size_t i = 0; i < around.size(); i++) {
			if (around[i] == o)
				return visible < 0 || (int)i < visible;
		}
		const int slot = _w.slot(o);
		o = _w.location(o);
		if (o && _w.type(o) != kRoom && !_w.contentsVisible(o, slot))
			break;
	}
	return false;
}

std::string Logic::verbName(int verb) const {
	for (int i = 0; i < kVerbCount; i++) {
		if (kVerbs[i].verb == verb)
			return _program.string(kVerbs[i].name);
	}
	return std::string();
}

/** Things that are always offered to be opened and closed. */
static bool canOpen(int obj) {
	static const uint16 kThings[] = {Obj::InkJug, Obj::Valve, Obj::Box33, Obj::Window101, Obj::Shutter102, Obj::Strongbox, Obj::Lock81, Obj::Net, Obj::Door84, Obj::Door159, Obj::Door131, Obj::Door130, Obj::Shutter140, Obj::Window139, Obj::Pod229, Obj::Pod230, Obj::Door359, Obj::Vise, Obj::Doors323, Obj::LabyrinthGate,
		Obj::Coffins, Obj::Compartment, Obj::Gate, Obj::CitadelDoor};
	for (size_t i = 0; i < sizeof(kThings) / sizeof(kThings[0]); i++) {
		if (kThings[i] == obj)
			return true;
	}
	return false;
}

/** Would it make sense? Asks the objects, then general rules. */
bool Logic::makesSense(int verb, int obj, int obj2, bool otherwise) {
	_verb = verb;
	_dobj = obj;
	_iobj = obj2;
	int answer = callObject(obj, Phase::OfferedDirect);
	if (!answer && obj2)
		answer = callObject(obj2, Phase::OfferedIndirect);
	if (answer)
		return answer != 2;
	if (obj2) {
		if (verb == Verb::Smell)
			return true;
		const bool canMove = _w.hasAttr(obj, kAttrPortable) || _w.hasAttr(obj, kAttrTakeOffered);
		if (verb == Verb::Put) {
			if (obj2 == Obj::BrokenPipe && (obj == Obj::ElbowPipe55 || obj == Obj::ElbowPipe28 || obj == Obj::ElbowPipe34 || obj == Obj::TPipe || obj == Obj::LongPipe))
				return true;
			if (canMove && (_w.hasAttr(obj2, kAttrContainer) || _w.hasAttr(obj2, kAttrSurface)))
				return true;
			if ((obj == Obj::Shear104 && obj2 == Obj::Shear433) || (obj == Obj::Shear433 && obj2 == Obj::Shear104) || (obj == Obj::JarOfMarmalade && obj2 == Obj::Spider))
				return true;
		}
		if (verb == Verb::Give && _w.hasAttr(obj, kAttrPortable) && _w.type(obj2) == kCharacter)
			return true;
		return otherwise;
	}
	switch (verb) {
	case Verb::Open:
	case Verb::Close:
		if ((_w.hasAttr(obj, kAttrContainer) && _w.hasAttr(obj, kAttrCanOpen)) || canOpen(obj))
			return true;
		break;
	case Verb::Put:
		if (obj == Obj::Ember)
			return true;
		break;
	case Verb::LookAt:
	case Verb::TalkTo:
		return true;
	case Verb::Take:
		if (_w.hasAttr(obj, kAttrPortable))
			return true;
		break;
	default:
		break;
	}
	return _w.hasAttr(obj, kAttrTakeOffered) || otherwise;
}

Logic::Offer Logic::offer(int verb, int obj, int obj2) {
	Offer out;
	bool complete = false, sensible = false;
	if (!verb) {
		for (int i = 0; i < kSpecialCommandCount && !complete; i++) {
			if (kSpecialCommands[i].obj == obj && kSpecialCommands[i].obj2 == obj2) {
				verb = kSpecialCommands[i].verb;
				complete = sensible = true;
			}
		}
		if (complete) {
		} else if (obj2) {
			if (_w.type(obj2) == kCharacter || obj2 == Obj::Animal)
				verb = Verb::Give;
			else if (obj2 == Obj::Maw220)
				verb = Verb::Throw;
			else if (obj2 == Obj::Window337 || obj2 == Obj::ChokeVines)
				verb = Verb::ThrowAt;
			else
				verb = Verb::Put;
			for (int i = 0; i < kSpecialCommandCount && !complete; i++) {
				if (kSpecialCommands[i].obj == obj2 && kSpecialCommands[i].obj2 == obj) {
					verb = kSpecialCommands[i].verb;
					std::swap(obj, obj2);
					complete = sensible = true;
				}
			}
		} else if (_w.hasAttr(obj, kAttrPortable) && !_w.isIn(obj, kPlayer))
			verb = Verb::Take;
		else if (_w.defaultVerb(obj)) {
			verb = _w.defaultVerb(obj);
			complete = sensible = true;
		} else
			verb = _w.hasAttr(obj, kAttrCanTalk) ? Verb::TalkTo : Verb::LookAt;
	} else {
		if (verb == Verb::UseMagicOn && !obj)
			out.useMagic = true;
		else if ((verb == Verb::UseMagicOn || verb == Verb::Transfer) && _w.hasAttr(obj, kAttrMagicTarget))
			complete = sensible = true;
		if (verb == Verb::Look && obj)
			verb = Verb::LookAt;
		int objects = 0;
		for (int i = 0; i < kVerbCount; i++) {
			if (kVerbs[i].verb == verb) {
				objects = kVerbs[i].objects;
				break;
			}
		}
		if (verb == _w.defaultVerb(obj) && objects != 2)
			complete = sensible = true;
		else {
			const std::vector<int> menu = _w.verbMenu(obj);
			for (size_t i = 0; i < menu.size(); i++)
				sensible = sensible || menu[i] == verb;
			for (int i = 0; i < kSpecialCommandCount; i++) {
				if (kSpecialCommands[i].verb == verb && kSpecialCommands[i].obj == obj && kSpecialCommands[i].obj2 == obj2)
					complete = sensible = true;
			}
		}
	}

	const VerbEntry *entry = nullptr;
	for (int i = 0; i < kVerbCount && !entry; i++) {
		if (kVerbs[i].verb == verb)
			entry = &kVerbs[i];
	}
	if (entry) {
		if (entry->objects == 0)
			complete = sensible = true;
		else if ((entry->objects == 1 && obj) || (entry->objects == 2 && obj && obj2))
			complete = true;
	}
	if (obj)
		sensible = makesSense(verb, obj, obj2, sensible);

	// The words
	std::string &t = out.text;
	std::string preposition;
	if (entry) {
		t = _program.string(entry->name);
		if (verb == Verb::UseMagicOn47)
			t += _program.string(0x80951 /*  into */);
		else if (verb == Verb::Listen)
			t += _program.string(0x80957 /*  to */);
		else if (verb == Verb::Drink)
			t += _program.string(0x8095B /*  from */);
		else if (verb == Verb::Swing)
			t += _program.string(0x80961 /*  on */);
		if (entry->preposition) {
			preposition = _program.string(entry->preposition);
			const std::string on = _program.string(0x806E6 /* on */), in = _program.string(0x80965 /* in */);
			if (verb == Verb::Put) {
				if (_w.type(obj2) == kCharacter)
					preposition = on;
				else if (obj2 == Obj::Nut260 || obj2 == Obj::Maw220 || obj2 == Obj::Water || obj2 == Obj::Portal || obj2 == Obj::BurialCave447 || (obj2 == Obj::Coffins && _w.isIn(Obj::CrystalGlobe, Obj::Statue59)) ||
						((obj2 == Obj::ElbowPipe55 || obj2 == Obj::ElbowPipe28 || obj2 == Obj::ElbowPipe34 || obj2 == Obj::BrokenPipe) && obj == Obj::Cork))
					preposition = in;
			}
			if (preposition == on && obj2 && (_w.hasAttr(obj2, kAttrContainer) || _w.hasAttr(obj2, kAttrMassNoun)))
				preposition = in;
		}
	}
	const std::string space = _program.string(0x80968), the = _program.string(0x8096A /*  the */);
	if (obj) {
		t += _w.hasAttr(obj, kAttrProperName) ? space : the;
		out.name = t.size();
		t += _text.displayName(obj);
		out.nameEnd = t.size();
	}
	if (!preposition.empty())
		t += space + preposition;
	if (obj2) {
		t += _w.hasAttr(obj2, kAttrProperName) ? space : the;
		out.name2 = t.size();
		t += _text.displayName(obj2);
		out.name2End = t.size();
	}
	out.command = Command{verb, obj, obj2};
	out.state = !complete ? Offer::kNo : sensible ? Offer::kYes : Offer::kUnusual;
	return out;
}

} // namespace DGate
