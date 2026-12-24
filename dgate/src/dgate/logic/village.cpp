#include "dgate/logic/logic.h"

namespace DGate {

// objh_433 0x4E346: 445:clearing
int Logic::object433(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(27, 1), !_w.isIn(Obj::TigerMen, _v.currentRoom) ? msg(27, 3) : msg(27, 2));
		break;
	case Phase::Described:
		if (_w.isIn(Obj::TigerMen, _v.currentRoom)) {
			printChar(11);
			showWindow(msg(27, 0));
			setEvent(33, 1);
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x96E1F, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x96E37, 3);
		break;
	}
	return 0;
}

// objh_434 0x4E41B: 446:tiger men
int Logic::object434(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_v.currentRoom == Obj::Village)
				print(msg(27, 4));
			else
				print(msg(27, 5), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Village)
				print(msg(27, 17));
			else if (_v.currentRoom == Obj::SouthField)
				print(msg(27, 18));
			else
				print(msg(27, 19));
			return 1;
		case Verb::CastIdentify:
			print(msg(27, 6));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			if (_v.currentRoom < Obj::Clearing445) {
				if (_v.currentRoom == Obj::Village)
					print(msg(27, 8));
			} else if (_v.currentRoom <= Obj::Clearing445 || _v.currentRoom == Obj::SouthField)
				print(msg(27, 7));
			return 1;
		case Verb::CastSwap:
		case Verb::CastPossession:
			print(msg(27, 9));
			return 1;
		case Verb::CastHunger:
			if (_v.currentRoom == Obj::Village)
				print(msg(27, 10));
			else
				print(msg(27, 11));
			return 1;
		case Verb::CastResurrection:
			print(msg(27, 12));
			return 1;
		case Verb::Cut:
		case Verb::Attack:
			if (_v.currentRoom == Obj::Village) {
				if (!_w.isIn(Obj::Shear104, kPlayer))
					showWindow(msg(27, 14));
				else
					showWindow(msg(27, 13));
			} else if (!_w.isIn(Obj::Shear104, kPlayer))
				showWindow(msg(27, 16));
			else
				showWindow(msg(27, 15));
			gameOver();
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_435 0x4E616: 447:burial cave
int Logic::object435(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Skull453)
				print(msg(27, 21));
			else
				print(msg(27, 20));
			return 1;
		case Verb::Shoot:
			print(msg(27, 22));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(27, 25));
			return 1;
		case Verb::Open:
			print(msg(27, 23));
			return 1;
		case Verb::Close:
			print(msg(27, 24));
			return 1;
		case Verb::Enter:
			goDirection(3);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_436 0x4E6B2: 448:skull
int Logic::object436(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.hasAttr(Obj::Skull448, kAttrOwn)) {
				if (!_w.isIn(Obj::TigerMen, _v.currentRoom)) {
					print(msg(27, 28));
					take(Obj::Skull453);
					_w.setAttr(Obj::Skull448, kAttrOwn);
					_w.setDefaultVerb(Obj::Skull448, Verb::LookAt);
				} else
					print(msg(27, 27));
			} else
				print(msg(27, 26));
			return 1;
		case Verb::LookAt:
			print(msg(27, 30));
			return 1;
		case Verb::CastResurrection:
			print(msg(27, 29));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_438 0x4E77D: 450:rocks
int Logic::object438(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(27, 31), name(kThe, _dobj), name(kSubject | kVerb, _dobj, text(0x812E7 /* fall */)), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(27, 35));
			return 1;
		case Verb::LookAt:
			print(msg(27, 34));
			return 1;
		case Verb::SitOn:
			if (!_w.isIn(Obj::TigerMen, _v.currentRoom))
				print(msg(27, 33));
			else
				print(msg(27, 32));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_437 0x4E864: 449:bones
int Logic::object437(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(27, 36), name(kA, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			switch (_v.currentRoom) {
			case Obj::SangDraxLair:
				print(msg(27, 39));
				break;
			case Obj::BurialCave452:
				if (!_w.isIn(Obj::Bone, kPlayer))
					print(msg(27, 40), msg(27, 41));
				else
					print(msg(27, 40), text(0x81899 /* T */));
				break;
			}
			return 1;
		case Verb::LookAt:
			switch (_v.currentRoom) {
			case Obj::SangDraxLair:
				print(msg(27, 37));
				break;
			case Obj::BurialCave452:
				print(msg(27, 38));
				break;
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_439 0x4E951: 451:fire pit
int Logic::object439(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(27, 42), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(27, 43));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_440 0x4E9DD: 452:Burial Cave
int Logic::object440(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(27, 44));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		_w.setAttr(Obj::BurialCave452, kAttrOwn);
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x96E5B, 1);
	case Phase::Redrawn:
		_stage.hideOverlays(0x96E67, 2);
		break;
	}
	return 0;
}

// objh_441 0x4EA5A: 453:skull
int Logic::object441(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::TigerMen, _v.currentRoom)) {
				print(msg(27, 28));
				take(Obj::Skull453);
			} else
				print(msg(27, 27));
			return 1;
		case Verb::Put:
			if (_iobj == Obj::Robe)
				return run(Verb::Put, Obj::Robe, Obj::Skull453);
			if (_iobj == Obj::Zinger) {
				if (!_w.isIn(Obj::Zinger, kPlayer))
					print(msg(27, 46));
				else {
					print(msg(27, 47));
					_w.move(Obj::Skull453, Obj::Zinger, 1);
					if (!_w.isIn(Obj::Robe, Obj::Zinger))
						_w.setIcon(Obj::Zinger, (_w.hasAttr(Obj::Zinger, kAttrOwn)) + 365);
					else
						_w.setIcon(Obj::Zinger, (_w.hasAttr(Obj::Zinger, kAttrOwn)) + 369);
					_w.addVerb(Obj::Zinger, Verb::Strip);
				}
				return 1;
			}
			if (_iobj == Obj::Poles454) {
				print(msg(27, 48));
				_w.move(Obj::Skull453, Obj::None, 0);
				_w.clearAttr(Obj::Skull448, kAttrOwn);
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(27, 30));
			return 1;
		case Verb::TalkTo:
			speak(2456);
			print(msg(27, 45));
			return 1;
		case Verb::CastResurrection:
			print(msg(27, 29));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_442 0x4EC2C: 454:poles
int Logic::object442(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Skull453)
				return 0;
			print(msg(27, 49), name(kA, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(27, 50));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::Skull453, Obj::Poles454))
				print(msg(27, 51), 0);
			else
				print(msg(27, 51), msg(27, 52));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_443 0x4ECD3: 455:bone
int Logic::object443(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(27, 56));
			return 1;
		case Verb::CastHeat:
			if (!_w.isIn(Obj::Bone, kPlayer))
				return 0;
			print(msg(27, 53));
			return 1;
		case Verb::CastCold:
			if (!_w.isIn(Obj::Bone, kPlayer))
				return 0;
			print(msg(27, 54));
			return 1;
		case Verb::CastResurrection:
			print(msg(27, 55));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_444 0x4ED53: 456:bow, 457:bow
int Logic::object444(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Shoot:
			print(msg(27, 57));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(27, 58));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_445 0x4ED93: 458:cord
int Logic::object445(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj == Obj::Bone) {
				print(msg(27, 61));
				_w.move(Obj::Cord, Obj::None, 0);
				_w.move(Obj::Bone, Obj::None, 0);
				take(Obj::Bow456);
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(27, 62));
			return 1;
		case Verb::CastHeat:
			print(msg(27, 59));
			return 1;
		case Verb::CastCold:
			print(msg(27, 60));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_446 0x4EE3B: 459:cave painting
int Logic::object446(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(27, 63), name(kThe | kVerb, _dobj, text(0x81146 /* do */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(27, 65));
			return 1;
		case Verb::LookAt:
			print(msg(27, 66));
			return 1;
		case Verb::CastCreateRealityPocket:
			printChar(11);
			showWindow(msg(27, 64));
			gameOver();
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_447 0x4F156: 460:North Field
int Logic::object447(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(27, 68));
		break;
	case Phase::Leaving:
		if (_direction == 2 && _s.eventPending(33)) {
			printChar(11);
			showWindow(msg(27, 67));
			gameOver();
			return 1;
		}
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.northVinesLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (!_x.northVinesLoaded && !_v.vinesFrozen && _x.noAnimations == 0) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			_stage.loadAnimation(pic(52, 0), 5, 0, 0);
			_stage.loadAnimation(pic(52, 5), 5, 0, 0);
			_stage.loadAnimation(pic(52, 10), 5, 0, 0);
			_stage.loadAnimation(pic(52, 15), 5, 0, 0);
			_stage.loadAnimation(pic(52, 20), 5, 0, 0);
			_x.northVinesLoaded = 1;
		}
		return _stage.drawOverlays(0x96E7F, 16);
	case Phase::Redrawn:
		_stage.hideOverlays(0x96F3F, 11);
		break;
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.northVinesLoaded = 0;
		break;
	}
	return 0;
}

// objh_448 0x4F2C4: 461:South Field
int Logic::object448(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_v.vinesFrozen)
			print(msg(27, 70), text(0x818A5 /* writhing */));
		else
			print(msg(27, 70), text(0x8189E /* frozen */));
		break;
	case Phase::Leaving:
		if (!_s.eventPending(33)) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_x.southVinesLoaded = 0;
			return 0;
		}
		printChar(11);
		if (_direction == 1)
			showWindow(msg(27, 67));
		else
			showWindow(msg(27, 69));
		gameOver();
		return 1;
	case Phase::DrawRoom:
		if (!_x.southVinesLoaded && !_v.vinesFrozen && _x.noAnimations == 0) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			_stage.loadAnimation(pic(52, 25), 5, 0, 0);
			_stage.loadAnimation(pic(52, 30), 5, 0, 0);
			_stage.loadAnimation(pic(52, 35), 5, 0, 0);
			_stage.loadAnimation(pic(52, 40), 5, 0, 0);
			_x.southVinesLoaded = 1;
		}
		return _stage.drawOverlays(0x96FC3, 16);
	case Phase::Redrawn:
		_stage.hideOverlays(0x97083, 10);
		break;
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.southVinesLoaded = 0;
		break;
	}
	return 0;
}

// objh_449 0x4F438: 462:spires
int Logic::object449(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Zinger)
				return 0;
			print(msg(27, 72), name(kThe, _dobj));
			return 1;
		case Verb::Shoot:
			if (!_v.vinesFrozen) {
				print(msg(27, 71));
				_w.move(Obj::Arrow, Obj::Stuff, 1);
				_w.move(Obj::Stuff, Obj::SouthField, 0);
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(27, 75));
			return 1;
		case Verb::CastIdentify:
			print(msg(27, 73));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(27, 74));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_450 0x4F532: 463:remains
int Logic::object450(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Shoot:
			if (!_v.vinesFrozen) {
				print(msg(27, 76));
				_w.move(Obj::Arrow, Obj::Stuff, 1);
				_w.move(Obj::Stuff, Obj::SouthField, 0);
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.vinesFrozen)
				print(msg(27, 77));
			else
				print(msg(27, 78));
			return 1;
		case Verb::LookAt:
			print(msg(27, 80));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(27, 74));
			return 1;
		case Verb::CastResurrection:
			print(msg(27, 79));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_452 0x4F60A: 465:stuff
int Logic::object452(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(27, 81), name(kThe, _dobj));
			return 1;
		case Verb::Shoot:
			print(msg(27, 82));
			_w.move(Obj::Arrow, Obj::Stuff, 1);
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.vinesFrozen)
				print(msg(27, 83));
			else {
				print(msg(27, 84));
				while (_w.first(Obj::Stuff, 1))
					take(_w.first(Obj::Stuff, 1));
				_w.move(Obj::Stuff, Obj::None);
			}
			return 1;
		case Verb::LookAt:
			print(msg(27, 85));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_451 0x4F712: 464:choke vines
int Logic::object451(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
		case Verb::ThrowAt:
			if (!_v.vinesFrozen) {
				if (_dobj == Obj::Zinger)
					return 0;
				print(msg(27, 89), name(kThe, _dobj), name(kThe, _dobj), name(kThe, _dobj), name(kSubject | kVerb, _dobj, text(0x80668 /* have */)));
				_w.move(_dobj, Obj::Stuff, 1);
				_w.move(Obj::Stuff, Obj::SouthField, 0);
				return 1;
			}
			print(msg(27, 88), name(kThe, _dobj), name(kThe, _dobj));
			return 1;
		case Verb::Shoot:
			if (!_v.vinesFrozen) {
				print(msg(27, 86));
				_w.move(Obj::Arrow, Obj::Stuff, 1);
				_w.move(Obj::Stuff, Obj::SouthField, 0);
			} else
				print(msg(27, 87));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.vinesFrozen)
				print(msg(27, 93));
			else
				print(msg(27, 94));
			return 1;
		case Verb::LookAt:
			if (!_v.vinesFrozen) {
				if (_v.currentRoom == Obj::NorthField)
					print(msg(27, 105), text(0x818B3 /* the gate */));
				else
					print(msg(27, 105), text(0x818BC /* the forest */));
			} else
				print(msg(27, 104));
			if (!_w.hasAttr(Obj::ChokeVines, kAttrOwn)) {
				_w.setAttr(Obj::ChokeVines, kAttrOwn);
				if (!_v.vinesFrozen) {
					printChar(11);
					showWindow(msg(27, 106));
				}
			}
			return 1;
		case Verb::CastIdentify:
			print(msg(27, 95));
			return 1;
		case Verb::CastHeat:
			if (!_v.vinesFrozen)
				print(msg(27, 100));
			else {
				showWindow(msg(27, 101));
				if (_w.isIn(Obj::TigerMen, Obj::SouthField)) {
					showWindow(msg(27, 102));
					showWindow(msg(27, 103));
					_w.move(Obj::TigerMen, Obj::Village, 0);
					removeEvent(33);
					addScore(15, false, false);
				}
				_v.vinesFrozen = 0;
			}
			return 1;
		case Verb::CastCold:
			if (!_v.vinesFrozen) {
				_stage.stopAnimations();
				_stage.unloadPictures();
				_x.northVinesLoaded = _v.vinesFrozen;
				_x.southVinesLoaded = _x.northVinesLoaded;
				showWindow(msg(27, 99));
				if (!_v.scoredVinesFrozen) {
					_v.scoredVinesFrozen = 1;
					addScore(10, false, false);
				}
				_v.vinesFrozen = 1;
			} else
				print(msg(27, 98));
			return 1;
		case Verb::CastPossession:
			if (!_v.vinesFrozen) {
				showWindow(msg(27, 90));
				showWindow(msg(27, 91));
				gameOver();
			} else
				print(msg(27, 92));
			return 1;
		case Verb::Cut:
			if (!_v.vinesFrozen)
				print(msg(27, 97));
			else
				print(msg(27, 96));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_52 0x4FAC2: 461:South Field n
int Logic::exit52(bool going) {
	if (!going)
		return Obj::NorthField;
	if (!_v.vinesFrozen) {
		print(msg(27, 107));
		return Obj::None;
	}
	if (!_w.isIn(Obj::TigerMen, Obj::NorthField))
		return Obj::NorthField;
	print(msg(27, 108));
	_stage.waitForInput(0);
	gameOver();
	return Obj::None;
}

// exit_fn_51 0x4FB17: 460:North Field s
int Logic::exit51(bool going) {
	if (!going)
		return Obj::SouthField;
	if (!_v.vinesFrozen) {
		print(msg(27, 109));
		return Obj::None;
	}
	return Obj::SouthField;
}

// exit_fn_50 0x4FB3B: 445:clearing e
int Logic::exit50(bool going) {
	if (!going)
		return Obj::BurialCave452;
	if (!_w.isIn(Obj::TigerMen, Obj::Clearing445))
		return Obj::BurialCave452;
	print(msg(27, 110));
	return Obj::None;
}

// exit_fn_49 0x4FB6C: 445:clearing nw
int Logic::exit49(bool going) {
	if (!going)
		return Obj::Village;
	if (!_w.isIn(Obj::TigerMen, Obj::Clearing445))
		return Obj::Village;
	print(msg(27, 111));
	return Obj::None;
}

// event_33 0x4FB9D: timed event 33
int Logic::event33() {
	switch (_v.currentRoom) {
	case Obj::Clearing445:
		printChar(11);
		showWindow(msg(27, 112));
		gameOver();
		break;
	case Obj::NorthField:
		if (!_w.isIn(Obj::TigerMen, Obj::Clearing445)) {
			printChar(11);
			showWindow(msg(27, 112));
			gameOver();
		} else {
			print(msg(27, 113));
			_w.move(Obj::TigerMen, Obj::NorthField, 0);
		}
		break;
	case Obj::SouthField:
		if (!_w.isIn(Obj::TigerMen, Obj::NorthField)) {
			printChar(11);
			showWindow(msg(27, 112));
			gameOver();
		} else {
			printChar(11);
			showWindow(msg(27, 114));
			_w.move(Obj::TigerMen, Obj::SouthField, 0);
		}
		break;
	}
	setEvent(33, 1);
	return 1;
}

} // namespace DGate
