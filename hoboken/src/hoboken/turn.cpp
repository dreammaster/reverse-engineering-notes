#include "hoboken/turn.h"

#include "hoboken/tables/turn.inc"

namespace Hoboken {

// variables of the saved state, by their address in the analysis database
static const uint32 kRoomVar = 0xA0610;
static const uint32 kTurnCount = 0xA0614;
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
	: _state(state), _objects(state), _text(text), _host(host), _describer(state, text, host), _actor(kPlayer), _actingAs(0), _verb(0), _direct(0), _indirect(0), _direction(0),
	  _previousRoom(0), _timeStep(1), _depth(0), _repeats(0) {
}

int Turn::room() const {
	return _state.getWord(kRoomVar);
}

uint32 Turn::plainVerbMessage(int verb) {
	for (size_t i = 0; i < sizeof(kPlainVerbs) / sizeof(kPlainVerbs[0]); i++)
		if (kPlainVerbs[i][0] == verb)
			return 0xF0000000u | ((uint32)kPlainVerbs[i][1] << 16) | kPlainVerbs[i][2];
	return 0;
}

void Turn::execute(int verb, int direct, int indirect) {
	_actingAs = _actor;
	if (verb == kVerbWalk) {
		_direction = direct & 0xFF;
		direct = 0;
	}
	_depth = 0;
	runCommand(verb, direct, indirect);
	_host.objectHandler(_actor, kPhaseTurnEnd);
	_host.objectHandler(room(), kPhaseTurnEnd);
	_host.advanceTime(0, _timeStep);
	_timeStep = 1;
	_state.setWord(kTurnCount, (uint16)(_state.getWord(kTurnCount) + 1));
}

int Turn::runCommand(int verb, int direct, int indirect) {
	_depth++;
	if (_depth > 1 && verb == _verb && direct == _direct && indirect == _indirect) {
		if (++_repeats > 4) {
			_host.repeatedCommand();
			return 2;
		}
	} else {
		_repeats = 0;
	}
	int oldVerb = _verb, oldDirect = _direct, oldIndirect = _indirect;
	_verb = verb;
	_direct = direct;
	_indirect = indirect;
	int result = askCommand();
	_verb = oldVerb;
	_direct = oldDirect;
	_indirect = oldIndirect;
	_depth--;
	return result;
}

// the order of the original; the first non-zero answer ends it
int Turn::askCommand() {
	int r = _host.objectHandler(room(), kPhaseRoom);
	if (r)
		return r;
	if (_actor != _actingAs && (r = _host.objectHandler(_actor, kPhaseRoom)) != 0)
		return r;
	int place = _objects.location(_actingAs);
	if (place != room() && (r = _host.objectHandler(place, kPhaseRoom)) != 0)
		return r;
	if ((r = _host.objectHandler(_actingAs, kPhaseActor)) != 0)
		return r;
	if ((_verb == 0x12 || _verb == 0x1A || _verb == 0x2F) && (r = _host.specialVerb(_verb)) != 0)
		return r;
	if (_indirect) {
		place = _objects.location(_indirect);
		if (place && (r = _host.objectHandler(place, kPhaseIndirectPlace)) != 0)
			return r;
		if ((r = _host.objectHandler(_indirect, kPhaseIndirect)) != 0)
			return r;
	}
	if (_direct) {
		place = _objects.location(_direct);
		if (place && (r = _host.objectHandler(place, kPhaseDirectPlace)) != 0)
			return r;
		if ((r = _host.objectHandler(_direct, kPhaseDirect)) != 0)
			return r;
	}
	return _host.defaultVerb(_verb);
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
		_direction = direction;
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
			int old = _direction;
			_direction = exit[0];
			int r = exit[2] < kExitFunctionCount ? _host.exitFunction(exit[2], 1) : 0;
			_direction = old;
			if (r && r <= _objects.count())
				mask |= bit;
		}
	}
	return mask;
}

bool Turn::goToRoom(int target) {
	if (!_objects.valid(target))
		return false;
	if (_host.objectHandler(room(), kPhaseLeave))
		return false;
	_describer.setActor(_actor);
	int place = _objects.location(kPlayer);
	if (!_state.getByte(kSilentLeave) && place != room()) {
		std::string name = _describer.describe(kTheName, place);
		std::string off = _text.get(_objects.hasAttribute(place, kOnAttribute) ? kOff : kOutOf);
		_host.print(format(_text.get(kLeaving), 0, off, name));
	}
	_previousRoom = room();
	_state.setWord(kRoomVar, (uint16)target);
	if (_previousRoom == place || !_state.getByte(kTakeAlong))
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
