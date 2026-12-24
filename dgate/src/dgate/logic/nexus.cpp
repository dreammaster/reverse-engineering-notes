#include "dgate/logic/logic.h"

namespace DGate {

// objh_468 0x52AB8: 482:Catacombs
int Logic::object468(int phase) {
	switch (phase) {
	case Phase::Look: {
		int count = 0;
		for (int i = 0; i < 4; i++)
			count += (mazeCell() & kMazeWays[i].bit) != 0;
		print(msg(30, 5), text(count > 1 ? 0x8195A /* Archways */ : msg(30, 6)), count > 1 ? "" : text(0x81963 /* s */));
		for (int i = 0, left = count; i < 4; i++) {
			if (!(mazeCell() & kMazeWays[i].bit))
				continue;
			print(text(0x81965 /* %sern */), text(kMazeWays[i].name));
			if (--left)
				print(left > 1 ? ", " : text(0x8196E /* and */));
		}
		print(text(0x81975 /* wall%s. */), count > 1 ? text(0x81963 /* s */) : "");
		break;
	}
	case Phase::Described: {
		_v.mazeVisited[_v.mazeRow] |= 1 << _v.mazeColumn;
		if (_v.playingAsDog ? !_v.trackingAsDog : !(_v.dogJoined && _v.dogTracking))
			break;
		if (scentDirection()) {
			print(_v.playingAsDog ? msg(30, 1) : msg(30, 0));
			printWay(scentDirection());
		} else
			print(_v.playingAsDog ? msg(30, 3) : msg(30, 2));
		break;
	}
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(30, 4));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x97549, 13);
	case Phase::Redrawn:
		_stage.hideOverlays(0x975E5, 4);
		break;
	}
	return 0;
}

// exit_fn_56 0x52D6A: 482:Catacombs n, 482:Catacombs s, 482:Catacombs e, 482:Catacombs w
int Logic::exit56(bool going) {
	if (_v.mazeRow == 1 && _v.mazeColumn == 4 && _direction == kSouth)
		return Obj::OutsideCatacombs;
	int way = -1;
	for (int i = 0; i < 4; i++) {
		if (kMazeWays[i].direction == _direction)
			way = i;
	}
	if (way < 0)
		return Obj::None;
	const bool open = (mazeCell() & kMazeWays[way].bit) != 0;
	if (!going)
		return open ? Obj::Catacombs : Obj::None;

	// Without the scent the player doesn't go in further
	if (!_v.dogJoined || _v.playingAsDog || !_v.dogTracking) {
		print(_v.playingAsDog ? msg(30, 7) : msg(30, 8));
		return Obj::None;
	}
	if (_v.mazeRow == 8 && _v.mazeColumn == 1 && _direction == kNorth)
		return Obj::ColossusRoom;
	if (!open) {
		print(msg(30, 9));
		return Obj::None;
	}
	switch (_direction) {
	case kNorth:
		_v.mazeRow++;
		break;
	case kSouth:
		_v.mazeRow--;
		break;
	case kEast:
		_v.mazeColumn++;
		break;
	default:
		_v.mazeColumn--;
		break;
	}
	_v.mazeVisited[_v.mazeRow] |= 1 << _v.mazeColumn;
	callObject(_v.currentRoom, Phase::Leaving);
	_w.move(kPlayer, _v.currentRoom);
	_v.previousRoom = _v.currentRoom;
	callObject(_v.currentRoom, Phase::Entered);
	callObject(_v.currentRoom, Phase::Visit);
	callObject(_v.currentRoom, Phase::Described);
	return Obj::Catacombs;
}

// objh_469 0x52F98: 483:cloth, 484:cloth
int Logic::object469(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj == Obj::Skull453)
				print(msg(30, 10));
			else
				print(msg(30, 11), name(kThe, _dobj));
			return 1;
		case Verb::LookAt:
			print(msg(30, 17));
			return 1;
		case Verb::Give:
		case Verb::Show:
		case Verb::Smell:
			{
				// The scent of the dead: the dog finds the way through the catacombs with it
				const bool self = _verb == Verb::Smell;
				if (!self && _iobj != Obj::Dog)
					return 0;
				if (self)
					_v.trackingAsDog = 1;
				else
					_v.dogTracking = 1;
				int direction;
				if (!scentHere(direction)) {
					print(self ? msg(30, 12) : msg(30, 14));
					return 1;
				}
				print(self ? msg(30, 13) : msg(30, 15));
				if (_v.currentRoom == Obj::OutsideCatacombs)
					print(text(0x8197E /* north. */));
				else if (_v.currentRoom == Obj::ColossusRoom)
					print(text(self ? 0x81985 /* lava pool. */ : msg(30, 16)));
				else
					printWay(direction);
				if (!_v.scoredClothScent) {
					_v.scoredClothScent = 1;
					addScore(15, true, false);
				}
				return 1;
			}
		default:
			return 0;
		}
	}
	return 0;
}

// objh_359 0x53262: 369:dog
int Logic::object359(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj != Obj::Steak && _dobj != Obj::Cloth483) {
				print(msg(30, 18), name(kThe, _dobj), name(kThe, _dobj));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.playerChained)
				print(msg(30, 22));
			else if (!_v.dogFed)
				print(msg(30, 19));
			else
				print(msg(30, 21));
			return 1;
		case Verb::LookAt: {
			int direction;
			if (_v.currentRoom == Obj::ColossusRoom)
				print(msg(30, 35));
			else if (!_v.playingAsDog && _v.colossusRuneFixed)
				print(msg(30, 36));
			else if (!_v.playingAsDog && _v.dogTracking) {
				if (!scentHere(direction))
					print(msg(30, 37));
				else {
					print(msg(30, 38));
					if (_v.currentRoom == Obj::OutsideCatacombs)
						print(text(0x8197E /* north. */));
					else
						printWay(direction);
				}
			} else if (_v.currentRoom == Obj::SecretCave)
				print(_w.isIn(Obj::HiddenTunnel, _v.currentRoom) ? msg(30, 40) : msg(30, 39));
			else {
				print(msg(30, 41));
				if (_v.dogHungry && !_v.dogFed && !_v.dogJoined)
					print(msg(30, 42));
				else if (!_v.dogJoined && !_s.eventPending(24))
					print(msg(30, 43));
			}
			return 1;
		}
		case Verb::CastPossession:
			if (!_v.dogFed && !_s.eventPending(30)) {
				print(msg(30, 27));
				return 1;
			}
			printChar('\v');
			showWindow(_v.scoredPossession ? msg(30, 28) : msg(30, 29));
			if (_v.currentRoom == Obj::OutsideCity) {
				_stage.stopAnimations();
				_stage.unloadPictures();
				_x.outsideCityLoaded = 0;
			}
			stashThings();
			_v.stashedWornItems = (int16)_w.first(kPlayer, 1);
			for (int i = _v.stashedWornItems; i; i = _w.next(i))
				_w.setLocation(i, 0);
			_w.setFirst(kPlayer, 1, 0);
			_w.move(Obj::Haplo, _v.currentRoom);
			if (_v.edmundJoined)
				leaveParty(Obj::Edmund);
			if (_v.dogJoined)
				leaveParty(Obj::Dog);
			if (_v.deadDwarfFollowing)
				leaveParty(Obj::DeadDwarf);
			if (_v.nannyFollowing)
				leaveParty(Obj::DeadNanny);
			_w.move(Obj::Dog, Obj::None);
			playAsDog(true);
			removeEvent(24);
			_w.move(Obj::Steak, Obj::None);
			_w.setFirst(kPlayer, 0, 0);
			_stage.clearHighlights();
			_stage.highlight(0x8419F);
			if (_v.currentRoom != Obj::Dungeon && _v.currentRoom != Obj::OutsideCity)
				joinParty(Obj::Haplo);
			if (!_v.scoredPossession)
				showWindow(msg(30, 30));
			else if (!_s.eventPending(30))
				showWindow(msg(30, 31));
			else {
				removeEvent(30);
				setEvent(31, 1);
				_stage.redraw(Stage::kRoom);
				showWindow(msg(30, 32));
				speak(1474);
				showWindow(msg(30, 33));
				addScore(25, false, false);
			}
			if (_v.currentRoom == Obj::SecretCave && !_v.caveIllusionTold) {
				showWindow(msg(30, 34));
				setDialogFlag(0x8071, 7, true);
				if (!_v.scoredTunnelSeen) {
					_v.scoredTunnelSeen = 1;
					addScore(5, false, false);
				}
			}
			if (!_v.scoredPossession) {
				_v.scoredPossession = 1;
				addScore(10, false, false);
			}
			return 1;
		case Verb::CastHunger:
			if (!_v.dogJoined) {
				if (!_v.dogHungry) {
					_v.dogHungry = 1;
					printChar(11);
					showWindow(msg(30, 25));
					if (_w.isIn(Obj::Steak, Obj::Dungeon)) {
						showWindow(msg(30, 26));
						_v.dogFed = 1;
						setEvent(24, 1);
					}
					addScore(5, false, false);
				} else
					print(msg(30, 24));
			} else
				print(msg(30, 23));
			return 1;
		case Verb::Pet:
			if (_v.playerChained && !_v.dogFed)
				print(msg(30, 19));
			else
				print(msg(30, 20));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// event_27 0x53852: timed event 27
int Logic::event27() {
	if (_v.catacombPursuitStep < 4) {
		if (_v.currentRoom == Obj::Catacombs || _v.currentRoom == Obj::ColossusRoom) {
			const int oldCatacombPursuitStep = _v.catacombPursuitStep;
			_v.catacombPursuitStep++;
			print(text(0x816CA /* %s. */), kPursuitMessages[oldCatacombPursuitStep]);
			setEvent(27, 6);
		}
	} else {
		if (_v.currentRoom == Obj::ColossusRoom) {
			printChar(11);
			if (!_v.playingAsDog) {
				speak(1354);
				showWindow(msg(30, 49));
				showWindow(msg(30, 50));
			} else
				showWindow(msg(30, 48));
		} else {
			printChar(11);
			if (!_v.playingAsDog) {
				speak(1355);
				showWindow(msg(30, 52));
				showWindow(msg(30, 50));
			} else
				showWindow(msg(30, 51));
		}
		gameOver();
	}
	return 1;
}

// event_28 0x53931: timed event 28
int Logic::event28() {
	if (_v.currentRoom == Obj::OutsideCatacombs) {
		if (_v.catacombGuardsStep == 0) {
			printChar(11);
			speak(1313);
			showWindow(msg(30, 56));
			_v.catacombGuardsStep++;
			setEvent(28, 2);
		} else {
			printChar(11);
			if (!_v.playingAsDog)
				showWindow(msg(30, 54));
			else
				showWindow(msg(30, 53));
			speak(1356);
			showWindow(msg(30, 55));
			gameOver();
		}
	} else if (_v.currentRoom == Obj::Catacombs) {
		printChar(11);
		speak(1314);
		showWindow(msg(30, 57));
		setEvent(27, 2);
	} else
		_v.catacombGuardsWaiting = 1;
	return 1;
}

} // namespace DGate
