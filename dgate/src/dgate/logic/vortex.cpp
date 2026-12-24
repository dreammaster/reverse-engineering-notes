#include "dgate/logic/logic.h"

namespace DGate {

// objh_423 0x4D2FC: 435:Dragon Cave
int Logic::object423(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_w.isIn(Obj::SangDrax, Obj::DragonCave))
			print(msg(28, 0), 0);
		else
			print(msg(28, 0), msg(28, 1));
		break;
	case Phase::Described:
		if (_w.isIn(Obj::SangDrax, Obj::DragonCave))
			setEvent(36, 1);
		if (!_v.scoredDragonCave) {
			_v.scoredDragonCave = 1;
			addScore(10, true, false);
		}
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.dragonCaveLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (!_x.dragonCaveLoaded && _w.isIn(Obj::SangDrax, Obj::DragonCave)) {
			_stage.selectPictureWindow(1);
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.loadAnimation(pic(57, 206), 29, 0, 0);
			_x.dragonCaveLoaded = 1;
		}
		return _stage.drawOverlays(0x96D11, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x96D29, 3);
		break;
	}
	return 0;
}

// objh_424 0x4D458: 436:Sang-Drax
int Logic::object424(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj == Obj::Stone) {
				speak(1484);
				print(msg(28, 2));
			} else {
				speak(1485);
				print(msg(28, 3), name(kThe, _dobj));
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.playingAsDog) {
				print(msg(28, 4));
				return 1;
			}
			return run(Verb::Attack, Obj::SangDrax, Obj::None);
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Circle) {
				switch (_v.vortexStage) {
				case 1:
					print(msg(28, 11));
					return 1;
				case 2:
					print(msg(28, 12));
					return 1;
				case 3:
					print(msg(28, 13));
					return 1;
				case 4:
					print(msg(28, 14));
					return 1;
				default:
					return 1;
				}
			}
			print(msg(28, 15));
			return 1;
		case Verb::TalkTo:
			if (_v.currentRoom == Obj::DragonCave) {
				print(msg(28, 10));
				return 1;
			}
			return 0;
		case Verb::CastIdentify:
			print(msg(28, 5));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
		case Verb::CastHunger:
		case Verb::CastResurrection:
			speak(1486);
			print(msg(28, 6));
			return 1;
		case Verb::CastSwap:
		case Verb::CastPossession:
			print(msg(28, 7));
			return 1;
		case Verb::Cut:
		case Verb::Attack:
			if (_v.currentRoom == Obj::OutsideCity && _v.playingAsDog) {
				showWindow(msg(28, 8));
				gameOver();
			} else
				print(msg(28, 9));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_425 0x4D680: 437:Cave Entrance
int Logic::object425(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(28, 16));
		break;
	case Phase::Described:
		_v.stoneGlow = 1;
		_w.setIcon(Obj::Stone, pic(1, 96));
		break;
	case Phase::Leaving:
		if (_direction == 5) {
			_v.stoneGlow = 0;
			_w.setIcon(Obj::Stone, pic(1, 64));
		} else {
			_v.stoneGlow = 3;
			_w.setIcon(Obj::Stone, pic(1, 98));
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x96D4D, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x96D65, 3);
		break;
	}
	return 0;
}

// objh_426 0x4D752: 438:chaodin
int Logic::object426(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_v.chaodinDead)
				print(msg(28, 17), name(kThe, _dobj));
			else
				print(msg(28, 18), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.chaodinDead)
				print(msg(28, 31));
			else
				print(msg(28, 30));
			return 1;
		case Verb::LookAt:
			print(!_v.chaodinDead ? msg(28, 33) : msg(28, 32));
			return 1;
		case Verb::CastIdentify:
			print(msg(28, 26));
			return 1;
		case Verb::CastHeat:
			if (!_v.chaodinDead)
				print(msg(28, 21));
			else
				print(msg(28, 19));
			return 1;
		case Verb::CastCold:
			if (!_v.chaodinDead)
				print(msg(28, 21));
			else
				print(msg(28, 20));
			return 1;
		case Verb::CastSwap:
		case Verb::CastPossession:
			if (!_v.chaodinDead)
				print(msg(28, 24));
			else
				print(msg(28, 25));
			return 1;
		case Verb::CastResurrection:
			if (!_v.chaodinDead)
				print(msg(28, 22));
			else
				print(msg(28, 23));
			return 1;
		case Verb::Cut:
		case Verb::Attack:
			if (!_v.chaodinDead) {
				showWindow(msg(28, 28));
				showWindow(msg(28, 29));
				gameOver();
			} else
				print(msg(28, 27));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_428 0x4D948: 440:Village
int Logic::object428(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_w.isIn(Obj::TigerMen, Obj::Village))
			print(msg(28, 35), _v.trackerHealed ? msg(28, 37) : msg(28, 36));
		else
			print(msg(28, 34));
		break;
	case Phase::Described:
		if (_w.isIn(Obj::TigerMen, _v.currentRoom) && !_s.eventPending(40))
			setEvent(40, 45);
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x96D89, 5);
	case Phase::Redrawn:
		_stage.hideOverlays(0x96DC5, 7);
		break;
	}
	return 0;
}

// objh_429 0x4DA2D: 441:shelters
int Logic::object429(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::TigerMen, Obj::Village))
				print(msg(28, 40));
			else
				print(msg(28, 38));
			return 1;
		case Verb::LookAt:
			print(msg(28, 41));
			return 1;
		case Verb::Enter:
			if (!_w.isIn(Obj::TigerMen, Obj::Village))
				print(msg(28, 39));
			else
				print(msg(28, 38));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_430 0x4DAC0: 442:healer
int Logic::object430(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			print(msg(28, 42), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(28, 49));
			return 1;
		case Verb::TalkTo:
			print(msg(28, 48));
			return 1;
		case Verb::CastIdentify:
			print(msg(28, 47));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			speak(1317);
			print(msg(28, 43));
			return 1;
		case Verb::CastSwap:
		case Verb::CastPossession:
			speak(1318);
			print(msg(28, 45));
			return 1;
		case Verb::CastHunger:
			speak(1317);
			print(msg(28, 44));
			return 1;
		case Verb::CastResurrection:
			print(msg(28, 46));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_431 0x4DBD2: 443:headman
int Logic::object431(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			speak(1319);
			print(msg(28, 50));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_v.trackerHealed)
				print(msg(28, 58), msg(28, 59));
			else
				print(msg(28, 58), 0);
			return 1;
		case Verb::TalkTo:
			if (!_v.headmanTrustsYou) {
				if (!_w.hasAttr(Obj::Headman, kAttrOwn)) {
					_w.setAttr(Obj::Headman, kAttrOwn);
					converse(971, pic(86, 171));
				} else
					converse(972, pic(86, 171));
			} else
				converse(973, pic(86, 171));
			return 1;
		case Verb::CastIdentify:
			print(msg(28, 51));
			return 1;
		case Verb::CastHeat:
			speak(1320);
			showWindow(msg(28, 52));
			showWindow(msg(28, 53));
			gameOver();
			return 1;
		case Verb::CastCold:
			speak(1320);
			showWindow(msg(28, 54));
			showWindow(msg(28, 53));
			gameOver();
			return 1;
		case Verb::CastSwap:
		case Verb::CastPossession:
			speak(1321);
			print(msg(28, 55));
			return 1;
		case Verb::CastHunger:
			speak(1322);
			print(msg(28, 56));
			return 1;
		case Verb::CastResurrection:
			print(msg(28, 57));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_432 0x4DD81: 444:tracker
int Logic::object432(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (!_v.trackerHealed)
				print(msg(28, 60));
			else {
				switch (_dobj) {
				case Obj::Arrow:
					speak(1493);
					print(msg(28, 61));
					break;
				case Obj::Bow456:
					speak(1494);
					print(msg(28, 62));
					break;
				default:
					speak(1495);
					print(msg(28, 63));
					break;
				}
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_v.trackerHealed)
				print(msg(28, 75), msg(28, 76));
			else
				print(msg(28, 75), 0);
			return 1;
		case Verb::TalkTo:
			if (!_v.trackerJoined) {
				if (!_v.trackerHealed)
					print(msg(28, 74));
				else
					converse(991, pic(86, 209));
			} else
				converse(1001, pic(86, 209));
			return 1;
		case Verb::CastIdentify:
			print(msg(28, 64));
			return 1;
		case Verb::CastHeat:
			if (!_v.trackerHealed) {
				speak(1323);
				print(msg(28, 66));
			} else {
				speak(1496);
				print(msg(28, 67));
			}
			return 1;
		case Verb::CastCold:
			if (!_v.trackerHealed) {
				speak(1323);
				print(msg(28, 65));
			} else {
				speak(1496);
				print(msg(28, 67));
			}
			return 1;
		case Verb::CastSwap:
		case Verb::CastPossession:
			if (!_v.trackerHealed) {
				speak(1324);
				print(msg(28, 68));
			} else {
				speak(1497);
				print(msg(28, 69));
			}
			return 1;
		case Verb::CastHunger:
			if (!_v.trackerHealed) {
				speak(1323);
				print(msg(28, 70));
			} else
				print(msg(28, 71));
			return 1;
		case Verb::CastResurrection:
			if (!_v.trackerHealed)
				print(msg(28, 72));
			else
				print(msg(28, 73));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_427 0x4DFCC: 439:shield
int Logic::object427(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(28, 77));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Open:
		case Verb::Close:
			print(msg(28, 77));
			return 1;
		case Verb::LookAt:
			print(msg(28, 80));
			return 1;
		case Verb::CastIdentify:
			print(msg(28, 79));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(28, 78));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_48 0x4E045: 440:Village n
int Logic::exit48(bool going) {
	if (!going)
		return Obj::CaveEntrance;
	if (!_w.isIn(Obj::TigerMen, Obj::Village)) {
		if (!_v.trackerJoined) {
			if (!_w.hasAttr(Obj::CaveEntrance, kAttrOwn)) {
				if (!_w.hasAttr(Obj::Village, kAttrOwn)) {
					printChar(11);
					showWindow(msg(28, 82));
				} else
					print(msg(28, 83));
				return Obj::None;
			}
			print(msg(28, 85));
			return Obj::CaveEntrance;
		}
		if (!_w.hasAttr(Obj::CaveEntrance, kAttrOwn)) {
			_w.setAttr(Obj::CaveEntrance, kAttrOwn);
			printChar(11);
			showWindow(msg(28, 84));
			_v.previousRoom = _v.currentRoom;
			_v.currentRoom = Obj::CaveEntrance;
			_w.move(kPlayer, Obj::CaveEntrance, 0);
			_w.move(Obj::Tracker, Obj::None, 0);
			_v.trackerJoined = 0;
			leaveParty(Obj::Tracker);
			converse(1002, pic(86, 209));
			_v.currentRoom = _v.previousRoom;
			_w.move(kPlayer, _v.currentRoom, 0);
		} else
			print(msg(28, 85));
		return Obj::CaveEntrance;
	}
	print(msg(28, 81));
	return Obj::None;
}

// exit_fn_45 0x4E18B: 435:Dragon Cave s
int Logic::exit45(bool going) {
	if (!going)
		return Obj::CaveEntrance;
	if (!_s.eventPending(36))
		print(msg(28, 86), msg(28, 87));
	else
		print(msg(28, 86), 0);
	return Obj::None;
}

// exit_fn_47 0x4E1BE: 437:Cave Entrance s
int Logic::exit47(bool going) {
	if (!going)
		return Obj::Village;
	print(msg(28, 88));
	return Obj::Village;
}

// exit_fn_46 0x4E1D6: 437:Cave Entrance n
int Logic::exit46(bool going) {
	if (!going)
		return Obj::DragonCave;
	if (!_v.chaodinDead) {
		print(msg(28, 89));
		return Obj::None;
	}
	if (!_s.eventPending(29)) {
		print(msg(28, 90));
		return Obj::None;
	}
	return Obj::DragonCave;
}

// event_39 0x4E20F: timed event 39
int Logic::event39() {
	printChar(11);
	if (_v.currentRoom == Obj::Village)
		showWindow(msg(28, 91));
	else
		showWindow(msg(28, 92));
	gameOver();
	return 1;
}

// event_40 0x4E238: timed event 40
int Logic::event40() {
	if (_v.currentRoom == Obj::Village) {
		printChar(11);
		showWindow(msg(28, 93));
		gameOver();
	} else
		setEvent(40, 1);
	return 1;
}

// event_36 0x4E288: timed event 36
int Logic::event36() {
	_v.dragonCaveStep++;
	switch (_v.dragonCaveStep) {
	case 1:
		printChar(11);
		speak(1487);
		showWindow(msg(28, 94));
		setEvent(36, 1);
		return 1;
	case 2:
		printChar(11);
		speak(1488);
		showWindow(msg(28, 95));
		setEvent(36, 1);
		return 1;
	case 3:
		printChar(11);
		speak(1489);
		showWindow(msg(28, 96));
		setEvent(36, 1);
		return 1;
	case 4:
		printChar(11);
		showWindow(msg(28, 97));
		gameOver();
		return 1;
	default:
		return 1;
	}
}

} // namespace DGate
