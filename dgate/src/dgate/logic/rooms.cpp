#include "dgate/logic/logic.h"

namespace DGate {

// What keeps the player from leaving a room; returns the message, 0 if nothing does
static uint32 heldBack(const GameState &s, const World &w) {
	const SavedVars &v = s.vars;
	switch (v.currentRoom) {
	case Obj::Alley178:
		return w.isIn(kPlayer, Obj::Net) ? msg(4, 19) : 0;
	case Obj::Dungeon:
		if (v.playingAsDog)
			return 0;
		return v.playerChained ? msg(4, 20) : s.eventPending(23) ? msg(4, 21) : 0;
	case Obj::Catacombs:
		return v.playingAsDog && w.isIn(Obj::Haplo, Obj::Catacombs) ? msg(4, 22) : 0;
	case Obj::OutsideCity:
		return s.eventPending(30) ? msg(4, 23) : 0;
	case Obj::Kitchen:
		return s.eventPending(10) ? msg(4, 24) : 0;
	default:
		return 0;
	}
}

int Logic::goToRoom(int room) {
	if (room <= 0 || room > Tables::kObjectCount)
		return 0;
	if (const uint32 why = heldBack(_s, _w)) {
		if (_v.currentRoom == Obj::Kitchen)
			speak(1229);
		print(why);
		return 1;
	}

	// Get up first
	const int seat = _w.location(kPlayer);
	if (seat != _v.currentRoom && !_w.hasAttr(seat, kAttrVehicle)) {
		const std::string words = name(kThe, seat);
		print(msg(4, 25), text(_w.hasAttr(seat, kAttrSurface) ? 0x80981 /* off */ : 0x80985 /* out */), words);
		_w.move(kPlayer, _v.currentRoom);
	}
	_dobj = room;
	if (callObject(_v.currentRoom, Phase::Leaving))
		return 0;

	if (!_v.nannyFollowing && _w.isIn(Obj::DeadNanny, _v.currentRoom))
		leaveParty(Obj::DeadNanny);
	if (_v.nannyFollowing && _w.isIn(Obj::DeadNanny, _v.currentRoom) && !inParty(Obj::DeadNanny) &&
			!(_v.currentRoom == Obj::TowerBottom && room == Obj::ClockTower293))
		joinParty(Obj::DeadNanny);
	if (_v.playingAsDog && inParty(Obj::Haplo))
		leaveParty(Obj::Haplo);

	_v.previousRoom = _v.currentRoom;
	_v.currentRoom = (int16)room;
	int mover = kPlayer;
	while (_w.hasAttr(_w.location(mover), kAttrVehicle))
		mover = _w.location(mover);
	_w.move(mover, _v.currentRoom);
	updateLight(false);
	startRoomMusic(_v.currentRoom);
	callObject(_v.currentRoom, Phase::Entered);
	if (_x.noRoomText)
		_stage.redraw(Stage::kRoom);
	else
		describeRoom(_w.hasAttr(_v.currentRoom, kAttrDone) ? Phase::Visit : Phase::FirstVisit);
	if (_w.isInside(Obj::DeadNanny, _v.currentRoom) && _v.nannyReading)
		_stage.onSoundEnd(0x3E58F);
	callObject(_v.currentRoom, Phase::Described);
	if (!_w.hasAttr(_v.currentRoom, kAttrDone)) {
		if (_w.points(_v.currentRoom)) {
			addScore(_w.points(_v.currentRoom), true, false);
			_w.setPoints(_v.currentRoom, 0);
		}
		_w.setAttr(_v.currentRoom, kAttrDone);
	}

	if (_v.followerObj && !_w.isIn(_v.followerObj, _v.currentRoom)) {
		_w.move(_v.followerObj, _v.currentRoom);
		if (!callObject(_v.followerObj, Phase::Followed) && !_x.noRoomText)
			print(text(0x80990 /* %s you. */), name(kThe | kCapital | kVerb, _v.followerObj, text(0x80989 /* follow */)));
	}

	// The dead worker comes along as long as it hears the rhyme
	if (_v.workerFollowing && _w.isInside(Obj::DeadNanny, _v.currentRoom) && _v.nannyReading &&
			!(_v.currentRoom == Obj::Cave312 && _v.rhymePage == 5) && !_v.playingAsDog) {
		print(msg(4, 26), text(_v.rhymePage == 5 ? msg(4, 27) : 0), text(_v.currentRoom == Obj::Field304 ? msg(4, 28) : 0x80999 /* wanders off */));
		removeEvent(22);
		_v.workerForgetting = 0;
		leaveParty(Obj::DeadWorker);
		_v.workerFollowing = 0;
		if (_v.currentRoom != Obj::Field304)
			_w.move(Obj::DeadWorker, Obj::Field304);
	}
	if (_w.isIn(Obj::Haplo, _v.currentRoom) && _v.playingAsDog && _v.currentRoom != Obj::Dungeon) {
		print(msg(4, 29));
		joinParty(Obj::Haplo);
	}
	if (_w.isIn(Obj::DeadNanny, _v.currentRoom) && !_v.nannyFollowing && !_v.playingAsDog && _v.currentRoom != Obj::Cave312) {
		print(msg(4, 30));
		joinParty(Obj::DeadNanny);
	}
	_x.noRoomText = 0;
	return 1;
}

void Logic::describeRoom(int phase) {
	if (roomPicture(_v.currentRoom) != _shownPicture && (_x.roomHidden == 0 || _x.roomHidden == 1))
		_stage.redraw(Stage::kRoom);
	callObject(_v.currentRoom, phase);
}

int Logic::roomPicture(int room) const {
	if (room == Obj::ShipDeck && _v.shipAtCity)
		return 0x304;
	if (room == Obj::YourShip466 && !shipLampLit())
		return 0x1302;
	if (room == Obj::Alley178 && _s.eventPending(6))
		return 0x515;
	if (room == Obj::Dungeon && _v.playingAsDog)
		return 0xE16;
	for (int i = 0; i < kRoomPictureCount; i++) {
		if (kRoomPictures[i].room == room)
			return kRoomPictures[i].picture;
	}
	return -1;
}

int Logic::goDirection(int direction) {
	for (int i = 0; i < kExitCount; i++) {
		const Exit &exit = kExits[i];
		if (exit.room != _v.currentRoom || exit.direction != direction)
			continue;
		_direction = direction;                   // rooms look at it when the player leaves
		if (exit.kind == kMessageExit) {
			print(text(0x809E0));                // there is only one
			return 1;
		}
		int target = exit.target;
		if (exit.kind == kFunctionExit) {
			target = exitTo(exit.target, true, direction);
			if (target == 0 || target == _v.currentRoom)
				return 1;                        // the function has said why not
			if (target < 0 || target > Tables::kObjectCount)
				break;
		}
		goToRoom(target);
		return 1;
	}
	print(text(_program.isVga() ? 0x18D82 : 0x18D77 /* You can't */));
	return 0;
}

int Logic::exitTo(int function, bool going, int direction) {
	const int saved = _direction;
	_direction = direction;
	const int target = (this->*kExitFunctions[function])(going);
	_direction = saved;
	return target;
}

uint32 Logic::exitDirections() {
	uint32 out = 0;
	for (int i = 0; i < kExitCount; i++) {
		const Exit &exit = kExits[i];
		if (exit.room != _v.currentRoom)
			continue;
		if (exit.kind == kFunctionExit) {
			const int target = exitTo(exit.target, false, exit.direction);
			if (target <= 0 || target > Tables::kObjectCount)
				continue;
		}
		out |= 1u << (exit.direction - 1);
	}
	return out;
}

std::vector<Logic::MapExit> Logic::mapExits(int room) {
	std::vector<MapExit> out;
	for (int i = 0; i < kExitCount; i++) {
		const Exit &exit = kExits[i];
		if (exit.room != room)
			continue;
		MapExit e = {exit.direction, 0};
		if (exit.kind == kRoomExit)
			e.target = exit.target;
		else if (exit.kind == kFunctionExit)
			e.target = exitTo(exit.target, false, exit.direction);
		out.push_back(e);
	}
	return out;
}

int Logic::opposite(int direction) const {
	static const uint8 kOpposites[] = {0, kSouth, kSouthwest, kWest, kNorthwest, kNorth, kNortheast, kEast, kSoutheast, kDown, kUp};
	return direction > 0 && direction <= kDown ? kOpposites[direction] : 0;
}

void Logic::startRoomMusic(int room) {
	for (int i = 0; i < kRoomMusicCount; i++) {
		if (kRoomMusic[i].room == room) {
			if (kRoomMusic[i].function)
				(this->*kRoomMusic[i].function)();
			else
				_stage.playMusic(kRoomMusic[i].tune, 0);
			return;
		}
	}
}

int Logic::updateLight(bool tell) {
	class Finder : public ObjectVisitor {
	public:
		explicit Finder(const World &w) : found(0), _depth(9999), _w(w) {}
		bool visit(int obj, int depth, int) override {
			if (!_w.hasAttr(obj, kAttrLight) || depth >= _depth)
				return false;
			found = obj;
			_depth = depth;
			return depth == 0;
		}
		int found;

	private:
		int _depth;
		const World &_w;
	};
	Finder finder(_w);
	_w.walk(_v.currentRoom, true, finder);
	const int before = _v.lightSource;
	if (finder.found != before) {
		_v.lightSource = (int16)finder.found;
		if (tell && !before)
			print(text(0x80C40 /* It's light. */));
		else if (tell && !finder.found)
			print(text(0x80C4C /* It's dark. */));
	}
	return _v.lightSource;
}

} // namespace DGate
