#include "hoboken/turn.h"

#include "hoboken/tables/turn.inc"

namespace Hoboken {

// variables of the saved state, by their address in the analysis database
static const uint32 kRoomVar = 0xA0610;
static const uint32 kTurnCount = 0xA0614;
static const uint32 kActingVar = 0xA0612;     // who carries out the command
static const uint32 kSelectedVar = 0xA0618;   // the selected hero
static const uint32 kTimeStep = 0xA0616;      // how much time the turn takes
static const uint32 kNesting = 0xA0606;       // commands given by handlers while carrying out a command
static const uint32 kRepeats = 0xA0608;
static const uint32 kPromptFlag = 0xA0600;
// the command being carried out, where the handlers read it
static const uint32 kVerbVar = 0x489BC, kDirectVar = 0x489BA, kIndirectVar = 0x489B8, kDirectType = 0x489B4, kIndirectType = 0x489B6;
static const uint32 kDirectionVar = 0x4DA4F;
static const uint32 kEnteredRoom = 0x489C2, kLeftRoom = 0x489C4;
static const uint32 kEntryFlag = 0x9E5B6;
static const uint32 kSilentLeave = 0xA1016;   // set: leaving a place is not announced
static const uint32 kTakeAlong = 0xA1017;     // set: where the player is (a vehicle) moves, not the player
static const uint32 kShortEntry = 0xA1280;    // set: a room is not described in full
static const uint32 kParty = 0x9E5C4;         // the heroes of the party, ids ended by 0, the player first
static const uint32 kPartyMoves = 0x9E5BC;    // how often the party has followed, counted up to 21
static const int kPartySize = 9;
static const uint32 kFollowMessage = 0xF0110000, kFollowMessageLast = 0xF0110001;
static const uint32 kInVehicle = 0xF0110027, kLeaving = 0xF0110028;
static const int kVehiclePlace = 0x10D;
// words in the executable's data segment
static const TextRef kOff = 0x2596, kOutOf = 0x2598, kWhereIn = 0x258E;
static const int kOnAttribute = 0x2F;

// attributes
static const int kVisited = 1;
static const int kAttribute6 = 6, kAttribute12 = 12;

// phases of an object handler
enum {
	kPhaseRoom = 1, kPhaseActor, kPhaseIndirectPlace, kPhaseIndirect, kPhaseDirectPlace, kPhaseDirect, kPhaseTurnEnd,
	kPhaseDescribeShort = 8, kPhaseDescribeFirst = 9, kPhaseDescribeAgain = 10,
	kPhaseEntering = 13, kPhaseEntered = 14, kPhaseLeave = 15
};

Turn::Turn(GameState &state, const GameText &text, TurnHost &host)
	: _state(state), _objects(state), _text(text), _host(host), _describer(state, text, host) {
}

int Turn::room() const {
	return _state.getWord(kRoomVar);
}

int Turn::actor() const {
	return _state.getWord(kSelectedVar);
}

void Turn::setActor(int actor) {
	_state.setWord(kSelectedVar, (uint16)actor);
	_state.setWord(kActingVar, (uint16)actor);
}

int Turn::actingAs() const {
	return _state.getWord(kActingVar);
}

void Turn::setActingAs(int hero) {
	_state.setWord(kActingVar, (uint16)hero);
}

int Turn::direction() const {
	return _state.getByte(kDirectionVar);
}

int Turn::verb() const {
	return _state.getWord(kVerbVar);
}

int Turn::directObject() const {
	return _state.getWord(kDirectVar);
}

int Turn::indirectObject() const {
	return _state.getWord(kIndirectVar);
}

int Turn::typeOf(int object) const {
	return _objects.valid(object) ? _objects.type(object) : 0;
}

uint32 Turn::plainVerbMessage(int verb) {
	for (size_t i = 0; i < sizeof(kPlainVerbs) / sizeof(kPlainVerbs[0]); i++)
		if (kPlainVerbs[i][0] == verb)
			return 0xF0000000u | ((uint32)kPlainVerbs[i][1] << 16) | kPlainVerbs[i][2];
	return 0;
}

void Turn::execute(int verb, int direct, int indirect) {
	setActingAs(actor());
	_state.setByte(kPromptFlag, 0);
	if (verb == kVerbWalk) {
		_state.setByte(kDirectionVar, (byte)direct);
		direct = 0;
	}
	_state.setWord(kVerbVar, (uint16)verb);
	_state.setWord(kDirectVar, (uint16)direct);
	_state.setWord(kIndirectVar, (uint16)indirect);
	_state.setWord(kDirectType, (uint16)typeOf(direct));
	_state.setWord(kIndirectType, (uint16)typeOf(indirect));
	_state.setWord(kNesting, 0);
	runCommand(verb, direct, indirect);
	_host.objectHandler(actor(), kPhaseTurnEnd);
	_host.objectHandler(room(), kPhaseTurnEnd);
	_host.advanceTime(0, _state.getWord(kTimeStep));
	_state.setWord(kTimeStep, 1);
	_state.setWord(kTurnCount, (uint16)(_state.getWord(kTurnCount) + 1));
	_state.setByte(kPromptFlag, 0);
}

int Turn::runCommand(int verb, int direct, int indirect) {
	int depth = (int16)(_state.getWord(kNesting) + 1);
	_state.setWord(kNesting, (uint16)depth);
	if (depth > 1 && verb == this->verb() && direct == directObject() && indirect == indirectObject()) {
		_state.setWord(kRepeats, (uint16)(_state.getWord(kRepeats) + 1));
		if ((int16)_state.getWord(kRepeats) > 4) {
			_host.repeatedCommand();
			return 2;
		}
	} else {
		_state.setWord(kRepeats, 0);
	}
	int oldVerb = this->verb(), oldDirect = directObject(), oldIndirect = indirectObject();
	_state.setWord(kVerbVar, (uint16)verb);
	_state.setWord(kDirectVar, (uint16)direct);
	_state.setWord(kDirectType, (uint16)typeOf(direct));
	_state.setWord(kIndirectVar, (uint16)indirect);
	_state.setWord(kIndirectType, (uint16)typeOf(indirect));
	int result = askCommand();
	_state.setWord(kVerbVar, (uint16)oldVerb);
	_state.setWord(kDirectVar, (uint16)oldDirect);
	_state.setWord(kIndirectVar, (uint16)oldIndirect);
	_state.setWord(kNesting, (uint16)(_state.getWord(kNesting) - 1));
	return result;
}

// the order of the original; the first non-zero answer ends it
int Turn::askCommand() {
	int r = _host.objectHandler(room(), kPhaseRoom);
	if (r)
		return r;
	if (actor() != actingAs() && (r = _host.objectHandler(actor(), kPhaseRoom)) != 0)
		return r;
	int place = _objects.location(actingAs());
	if (place != room() && (r = _host.objectHandler(place, kPhaseRoom)) != 0)
		return r;
	if ((r = _host.objectHandler(actingAs(), kPhaseActor)) != 0)
		return r;
	if ((verb() == 0x12 || verb() == 0x1A || verb() == 0x2F) && (r = _host.specialVerb(verb())) != 0)
		return r;
	if (indirectObject()) {
		place = _objects.location(indirectObject());
		if (place && (r = _host.objectHandler(place, kPhaseIndirectPlace)) != 0)
			return r;
		if ((r = _host.objectHandler(indirectObject(), kPhaseIndirect)) != 0)
			return r;
	}
	if (directObject()) {
		place = _objects.location(directObject());
		if (place && (r = _host.objectHandler(place, kPhaseDirectPlace)) != 0)
			return r;
		if ((r = _host.objectHandler(directObject(), kPhaseDirect)) != 0)
			return r;
	}
	return _host.defaultVerb(verb());
}

// replaces "%c" and "%s" in turn with the arguments
static std::string format(const std::string &form, char c, const std::string &first, const std::string &second) {
	std::string out;
	int strings = 0;
	for (size_t i = 0; i < form.size(); i++) {
		if (form[i] == '%' && i + 1 < form.size()) {
			if (form[++i] == 'c')
				out += c;
			else
				out += strings++ ? second : first;
		} else {
			out += form[i];
		}
	}
	return out;
}

// a room record: +12 number of exits, +14 the first one (1-based)
static const unsigned short *exitsOf(const byte *record, int &count) {
	int first = record[14] | (record[15] << 8);
	count = first ? record[12] : 0;
	return first ? kExits[first - 1] : nullptr;
}

int Turn::moveDirection(int direction, int phase) {
	int count = 0;
	const unsigned short *exit = _objects.type(room()) == kRoom ? exitsOf(_state.record(room()), count) : nullptr;
	if (!exit) {
		_host.cannotGo();
		return 0;
	}
	int target = 0;
	bool handled = false;
	for (int i = 0; i < count; i++, exit += 3) {
		if (exit[0] != direction)
			continue;
		_state.setByte(kDirectionVar, (byte)direction);
		if (exit[1] == 1) {
			target = exit[2];
		} else if (exit[1] == 4) {
			int r = exit[2] < kExitFunctionCount ? _host.exitFunction(exit[2], phase) : 0;
			if (!r)
				handled = true;
			else if (r <= _objects.count())
				target = r;
		}
		break;
	}
	if (!target && !handled && phase == kMoveNow)
		_host.cannotGo();
	return target;
}

int Turn::exitMask() {
	int count = 0, mask = 0;
	const unsigned short *exit = _objects.type(room()) == kRoom ? exitsOf(_state.record(room()), count) : nullptr;
	for (int i = 0; i < count; i++, exit += 3) {
		int bit = exit[0] >= 1 && exit[0] <= 10 ? 1 << (exit[0] - 1) : 0;
		if (exit[1] == 1 || exit[1] == 3) {
			mask |= bit;
		} else if (exit[1] == 4) {
			int old = this->direction();
			_state.setByte(kDirectionVar, (byte)exit[0]);
			int r = exit[2] < kExitFunctionCount ? _host.exitFunction(exit[2], 1) : 0;
			_state.setByte(kDirectionVar, (byte)old);
			if (r && r <= _objects.count())
				mask |= bit;
		}
	}
	return mask;
}

bool Turn::goToRoom(int target) {
	if (!_objects.valid(target))
		return false;
	_state.setWord(kEnteredRoom, (uint16)target);
	if (_host.objectHandler(room(), kPhaseLeave))
		return false;
	_describer.setActor(actor());
	int place = _objects.location(kPlayer);
	if (!_state.getByte(kSilentLeave) && place != room()) {
		std::string name = _describer.describe(kTheName, place);
		std::string off = _text.get(_objects.hasAttribute(place, kOnAttribute) ? kOff : kOutOf);
		_host.print(format(_text.get(kLeaving), 0, off, name));
	}
	int previous = room();
	_state.setWord(kLeftRoom, (uint16)previous);
	_state.setWord(kRoomVar, (uint16)target);
	if (previous == place || !_state.getByte(kTakeAlong))
		_objects.move(kPlayer, target, 0);
	else
		_objects.move(place, target, 0);
	_state.setByte(kSilentLeave, 0);
	_state.setByte(kTakeAlong, 0);
	_host.objectHandler(room(), kPhaseEntering);
	_host.print(_describer.describe(0x80 | kCapital | kNameOnly, room()) + ".");
	sayVehicle();
	_host.roomEntered(room());
	int phase = _state.getByte(kShortEntry) ? kPhaseDescribeShort
	            : _objects.hasAttribute(room(), kAttribute6) ? kPhaseDescribeAgain : kPhaseDescribeFirst;
	if (phase != kPhaseDescribeAgain)
		_host.print(" ");
	if (!_host.objectHandler(room(), phase)) {
		std::string contents;
		_describer.list(room(), true, true, contents);
		if (!contents.empty())
			_host.print(contents);
	}
	bringParty();
	_host.objectHandler(room(), kPhaseEntered);
	if (!_objects.hasAttribute(room(), kAttribute6) && _objects.hasAttribute(room(), kAttribute12))
		_objects.setAttribute(room(), kAttribute6);
	_state.setByte(kEntryFlag, 0);
	_objects.setAttribute(room(), kVisited);
	return true;
}

void Turn::sayVehicle() {
	int place = _objects.location(kPlayer);
	if (place == kVehiclePlace)
		_host.print(_text.get(kInVehicle));
	else if (place != room()) {
		std::string name = _describer.describe(kTheName, place);
		_host.print(format(_text.get(kWhereIn), _objects.hasAttribute(place, kOnAttribute) ? 'o' : 'i', name, name));
	}
}

void Turn::bringParty() {
	if (!_state.getWord(kParty + 2))        // the player is alone
		return;
	for (int i = 0; i < kPartySize; i++) {
		int hero = _state.getWord(kParty + 2 * i);
		if (!hero)
			break;
		if (hero != kPlayer)
			_objects.move(hero, room(), 0);
	}
	int moves = _state.getWord(kPartyMoves);
	if (moves < 21) {
		_state.setWord(kPartyMoves, (uint16)++moves);
		_host.print(_text.get(kFollowMessage));
		if (moves == 20)
			_host.print(_text.get(kFollowMessageLast));
	}
}

} // namespace Hoboken
