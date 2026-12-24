#include "dgate/logic/logic.h"

namespace DGate {

// objh_383 0x48F9B: 394:Beach Landing
int Logic::object383(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(25, 1));
		break;
	case Phase::Described:
		if (!_w.hasAttr(Obj::Stone, kAttrOwn)) {
			_w.setAttr(Obj::Stone, kAttrOwn);
			print(msg(25, 0));
		}
		if (!_w.isIn(Obj::Scales, kPlayer)) {
			if (!_v.dogJoined) {
				_v.stoneGlow = 0;
				_w.setIcon(Obj::Stone, pic(1, 64));
			} else {
				_v.stoneGlow = 1;
				_w.setIcon(Obj::Stone, pic(1, 96));
			}
		} else {
			_v.stoneGlow = 2;
			_w.setIcon(Obj::Stone, pic(1, 97));
		}
		break;
	case Phase::Redrawn:
		_stage.hideOverlays(0x9680B, 1);
		break;
	}
	return 0;
}

// objh_384 0x490AC: 395:cave
int Logic::object384(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (_v.currentRoom == Obj::BeachLanding)
				print(msg(25, 2));
			else
				print(msg(25, 3));
			return 1;
		case Verb::Enter:
			goDirection(1);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_386 0x490F6: 397:water
int Logic::object386(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(25, 4), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(25, 5));
			return 1;
		case Verb::Put:
			if (!_v.bottleEmpty)
				print(msg(25, 9));
			else {
				_v.bottleEmpty = 0;
				print(msg(25, 10));
				_w.setIcon(Obj::Bottle388, pic(1, 89));
			}
			return 1;
		case Verb::LookAt:
			print(msg(25, 11));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(25, 6));
			return 1;
		case Verb::CastNullWater:
			print(msg(25, 8));
			return 1;
		case Verb::Drink87:
			print(msg(25, 7));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_405 0x49211: 417:Otherwhere
int Logic::object405(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(25, 12));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x96817, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x9682F, 1);
		break;
	}
	return 0;
}

// objh_387 0x4926A: 398:Sang-Drax Lair
int Logic::object387(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(25, 13));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		if (!_w.isIn(Obj::Scales, kPlayer) && !_w.isIn(Obj::Scales, _v.currentRoom)) {
			_v.stoneGlow = _w.isIn(Obj::Scales, _v.currentRoom);
			switch (_v.stoneGlow) {
			case 0:
				_w.setIcon(Obj::Stone, pic(1, 64));
				break;
			case 1:
				_w.setIcon(Obj::Stone, pic(1, 96));
				break;
			case 2:
				_w.setIcon(Obj::Stone, pic(1, 97));
				break;
			}
		} else {
			_v.stoneGlow = 2;
			_w.setIcon(Obj::Stone, pic(1, 97));
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x9683B, 1);
	case Phase::Redrawn:
		_stage.hideOverlays(0x96847, 1);
		break;
	}
	return 0;
}

// objh_389 0x4936B: 400:stone
int Logic::object389(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.currentRoom == Obj::OutsideCity) {
				print(msg(25, 14));
				take(Obj::Stone);
				if (!_v.scoredStoneTakenBack) {
					_v.scoredStoneTakenBack = 1;
					addScore(15, true, false);
				}
				_v.stoneOnRockPile = 0;
				return 1;
			}
			return 0;
		case Verb::Put:
			if (_iobj == Obj::RockPile) {
				if (!_w.isIn(Obj::Scales, Obj::RockPile))
					print(msg(25, 17));
				else {
					_w.move(Obj::Stone, Obj::RockPile, 1);
					_v.stoneGlow = 1;
					_w.setIcon(Obj::Stone, pic(1, 97));
					_v.stoneOnRockPile = 1;
					print(msg(25, 16));
				}
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(25, 24));
			switch (_v.stoneGlow) {
			case 0:
				print(msg(25, 25));
				return 1;
			case 1:
				print(msg(25, 26));
				return 1;
			case 2:
				print(msg(25, 27));
				return 1;
			case 3:
				print(msg(25, 28));
				return 1;
			default:
				return 1;
			}
		case Verb::CastIdentify:
			print(msg(25, 15));
			return 1;
		case Verb::Crush:
			if (_v.currentRoom == Obj::DragonCave) {
				_stage.stopAnimations();
				_stage.unloadPictures();
				_x.dragonCaveLoaded = 0;
				showWindow(msg(25, 19));
				showWindow(msg(25, 20));
				showWindow(msg(25, 21));
				showWindow(msg(25, 22));
				speak(1475);
				showWindow(msg(25, 23));
				removeEvent(36);
				removeEvent(29);
				_w.move(Obj::SangDrax, Obj::Vortex, 0);
				_w.move(Obj::Zifnab, _v.currentRoom, 0);
				_w.move(Obj::Dragon, _v.currentRoom, 0);
				_w.move(Obj::Bottle388, Obj::None, 0);
				_w.move(Obj::Stone, Obj::None, 0);
				addScore(20, false, false);
			} else
				print(msg(25, 18));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_388 0x495C6: 399:scales
int Logic::object388(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::Scales, Obj::RockPile))
				return 0;
			print(msg(25, 31));
			return 1;
		case Verb::LookAt:
			print(!_w.isIn(Obj::Scales, kPlayer) ? msg(25, 33) : msg(25, 32));
			return 1;
		case Verb::CastIdentify:
			print(msg(25, 30));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(25, 29));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_390 0x4971E: 401:Outside City
int Logic::object390(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(!_v.cityWardDispelled ? msg(25, 36) : msg(25, 35));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		if (!_w.isInside(Obj::Scales, _v.currentRoom)) {
			if (!_w.isIn(Obj::Scales, kPlayer) && _v.cityWardDispelled) {
				_v.stoneGlow = _w.isIn(Obj::Scales, kPlayer);
				switch (_v.stoneGlow) {
				case 0:
					_w.setIcon(Obj::Stone, pic(1, 64));
					break;
				case 1:
					_w.setIcon(Obj::Stone, pic(1, 96));
					break;
				case 2:
					_w.setIcon(Obj::Stone, pic(1, 97));
					break;
				}
			} else {
				_v.stoneGlow = 2;
				_w.setIcon(Obj::Stone, pic(1, 97));
			}
		} else {
			_v.stoneGlow = 1;
			_w.setIcon(Obj::Stone, pic(1, 96));
		}
		break;
	case Phase::Described:
		if (!_w.hasAttr(Obj::OutsideCity, kAttrOwn)) {
			_w.setAttr(Obj::OutsideCity, kAttrOwn);
			print(msg(25, 34));
		}
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.outsideCityLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (!_x.outsideCityLoaded && bottleFull()) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			_stage.loadAnimation(pic(58, 98), 7, 0, 0);
			_stage.loadAnimation(pic(58, 105), 13, 0, 1000);
			_x.outsideCityLoaded = 1;
		}
		return _stage.drawOverlays(0x96853, 8);
	case Phase::Redrawn:
		_stage.hideOverlays(0x968B3, 12);
		break;
	}
	return 0;
}

// objh_385 0x498F4: 396:seats
int Logic::object385(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(25, 37));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(25, 39));
			return 1;
		case Verb::SitOn:
			print(msg(25, 38));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_392 0x49942: 403:stalactites, 404:stalagmites
int Logic::object392(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(25, 40), name(kName, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_dobj == Obj::Stalagmites)
				print(msg(25, 41), text(0x81774 /* stalagmite */));
			else
				print(msg(25, 41), text(0x8177F /* stalactite */));
			return 1;
		case Verb::LookAt:
			print(msg(25, 42));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_391 0x499D3: 402:magic dome
int Logic::object391(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(25, 44));
			return 1;
		case Verb::CastIdentify:
			print(msg(25, 43));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_394 0x49A06: 406:Nexus city
int Logic::object394(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(25, 45));
			return 1;
		case Verb::LookAt:
			print(msg(25, 46));
			return 1;
		case Verb::GoTo:
			goDirection(3);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_393 0x49A51: 405:Sartan city
int Logic::object393(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(25, 45));
			return 1;
		case Verb::LookAt:
			print(msg(25, 47));
			return 1;
		case Verb::GoTo:
			goDirection(7);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_396 0x49A9C: 408:stand
int Logic::object396(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Globe)
				return 0;
			print(msg(25, 48), name(kA, _dobj), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(25, 49));
			return 1;
		case Verb::LookAt:
			if (_w.isIn(Obj::Globe, _v.currentRoom) && !_w.hasAttr(Obj::Globe, kAttrOwn))
				print(msg(25, 50));
			else
				print(msg(25, 51));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_395 0x49B7C: 407:rock pile
int Logic::object395(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Stone)
				return 0;
			if (_dobj == Obj::Scales) {
				showWindow(msg(25, 52));
				_w.move(Obj::Scales, Obj::RockPile, 1);
				_v.stoneGlow = 1;
				_w.setIcon(Obj::Stone, pic(1, 97));
			} else
				print(msg(25, 53), name(kName, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(25, 56));
			return 1;
		case Verb::LookAt:
			print(msg(25, 57));
			if (!_s.eventPending(30) && !_s.eventPending(31)) {
				if (!_w.isIn(Obj::Scales, Obj::RockPile)) {
					if (_v.stoneOnRockPile && !_w.isIn(Obj::Stone, kPlayer)) {
						if (!_w.hasAttr(Obj::RockPile, kAttrOwn)) {
							_w.setAttr(Obj::RockPile, kAttrOwn);
							printChar(11);
							showWindow(msg(25, 61));
						} else
							print(msg(25, 60));
					}
				} else {
					print(msg(25, 58));
					if (_v.stoneOnRockPile && !_w.isIn(Obj::Stone, kPlayer))
						print(msg(25, 59));
				}
			}
			return 1;
		case Verb::CastHeat:
			print(msg(25, 54));
			return 1;
		case Verb::CastCold:
			print(msg(25, 55));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_397 0x49D56: 409:city gate
int Logic::object397(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(25, 62), name(kThe, _dobj));
			return 1;
		case Verb::Transfer:
			return run(Verb::Transfer, _dobj, Obj::Spell);
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(25, 69));
			return 1;
		case Verb::LookAt:
			print(msg(25, 70));
			return 1;
		case Verb::Open:
			if (!_v.cityWardDispelled)
				print(msg(25, 66));
			else
				print(msg(25, 65));
			return 1;
		case Verb::Close:
			if (!_v.cityWardDispelled)
				print(msg(25, 68));
			else
				print(msg(25, 67));
			return 1;
		case Verb::CastIdentify:
			if (!_v.cityWardDispelled)
				print(msg(25, 64));
			else
				print(msg(25, 63));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_398 0x49E6D: 410:spell
int Logic::object398(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(25, 62), name(kThe, _dobj));
			return 1;
		case Verb::Transfer:
			if (_dobj != Obj::RuneBone348 && _dobj != Obj::RuneBone349 && _dobj != Obj::RuneBone350 && _dobj != Obj::RuneBone351) {
				print(msg(25, 71), name(kThe, _dobj));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(_v.cityWardDispelled ? msg(25, 73) : msg(25, 72));
			return 1;
		case Verb::CastIdentify:
			return run(Verb::CastIdentify, Obj::CityGate, Obj::None);
		default:
			return 0;
		}
	}
	return 0;
}

// objh_399 0x4A0BE: 411:Council Chamber
int Logic::object399(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(25, 77));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		_v.stoneGlow = 0;
		_w.setIcon(Obj::Stone, pic(1, 64));
		break;
	case Phase::Described:
		if (!_w.hasAttr(Obj::CouncilChamber, kAttrOwn)) {
			_w.setAttr(Obj::CouncilChamber, kAttrOwn);
			printChar('\v');
			showWindow(msg(25, 74));
			_w.move(Obj::WaterSealPiece, Obj::None);
			converse(905, pic(86, 136));
			playAsDog(false);
			_w.move(Obj::SteeringStone, Obj::None);
			_w.move(Obj::Dog, Obj::None);
			returnThings(false);
			_v.playingAsDog = 0;
			_w.move(Obj::AirSealPiece, Obj::None);
			_w.move(Obj::FireSealPiece, Obj::None);
			_w.move(Obj::StoneSealPiece, Obj::None);
			_stage.clearHighlights();
			_stage.highlight(0x8417F);
			_v.dogJoined = 0;
			_w.move(Obj::Haplo, Obj::None);
			print(msg(25, 75));
			learnSpell(Verb::CastNullWater);
			addScore(20, true, true);
			showWindow(msg(25, 76));
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x96943, 13);
	case Phase::Redrawn:
		_stage.hideOverlays(0x969DF, 6);
		break;
	}
	return 0;
}

// objh_401 0x4A2EA: 413:globe
int Logic::object401(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj < Obj::RuneBone348) {
				if (_dobj >= Obj::BookOfPryan && (_dobj <= Obj::BookOfPryan || _dobj == Obj::CrystalFragment278))
					print(msg(25, 78));
				else
					print(msg(25, 79), name(kThe, _dobj), name(kThe | kCapital | kVerb, _dobj, text(0x8178A /* slip */)), name(kObject, _dobj));
			} else if (_dobj > Obj::RuneBone351 && (_dobj < Obj::Pendant375 || (_dobj > Obj::Pendant375 && _dobj != Obj::Marker475)))
				print(msg(25, 79), name(kThe, _dobj), name(kThe | kCapital | kVerb, _dobj, text(0x8178A /* slip */)), name(kObject, _dobj));
			else
				print(msg(25, 78));
			return 1;
		case Verb::Transfer:
			return run(Verb::Transfer, _iobj, _dobj);
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::Globe, Obj::CouncilChamber))
				print(msg(25, 81), 0);
			else
				print(msg(25, 81), msg(25, 82));
			return 1;
		case Verb::Put:
			if (_v.currentRoom == Obj::CouncilChamber) {
				if (_iobj == Obj::Rug) {
					if (!_w.isIn(Obj::Globe, Obj::Rug)) {
						const int done = run(Verb::Push, Obj::Globe, Obj::None);
						return done;
					}
					return 0;
				}
				if (_iobj == Obj::Stand && (_w.hasAttr(Obj::Globe, kAttrOwn) || (_w.isIn(Obj::Globe, Obj::Rug) && _w.isIn(Obj::Rug,
						Obj::CouncilChamber)))) {
					const int done = run(Verb::Push, Obj::Globe, Obj::None);
					return done;
				}
				return 0;
			}
			if (_v.currentRoom == Obj::Otherwhere && _iobj == Obj::Tunnel19) {
				const int done = run(Verb::Push, Obj::Globe, Obj::None);
				return done;
			}
			return 0;
		case Verb::LookAt:
			switch (_v.currentRoom) {
			case Obj::CouncilChamber:
				if (!_w.hasAttr(Obj::Globe, kAttrOwn)) {
					if (!_w.isIn(Obj::Globe, Obj::Rug)) {
						if (!_v.globeRuneNexus)
							print(msg(25, 95), text(0x817B7 /* rune-covered */));
						else
							print(msg(25, 95), text(0x817AA /* featureless */));
					} else
						print(msg(25, 97));
				} else if (!_w.isIn(Obj::Globe, Obj::Rug))
					print(msg(25, 96));
				else
					print(msg(25, 97));
				break;
			case Obj::Otherwhere:
				print(msg(25, 98));
				break;
			case Obj::YourShip466:
				print(msg(25, 99), !_v.globeRuneNexus ? msg(25, 101) : msg(25, 100));
				break;
			}
			return 1;
		case Verb::Push:
			switch (_v.currentRoom) {
			case Obj::CouncilChamber:
				if (!_w.isIn(Obj::Rug, Obj::CouncilChamber)) {
					if (!_w.hasAttr(Obj::Globe, kAttrOwn)) {
						showWindow(msg(25, 90));
						_w.setAttr(Obj::Globe, kAttrOwn);
					} else {
						showWindow(msg(25, 91));
						_w.clearAttr(Obj::Globe, kAttrOwn);
					}
				} else if (!_w.isIn(Obj::Globe, Obj::Rug)) {
					if (!_w.hasAttr(Obj::Rug, kAttrOwn)) {
						showWindow(msg(25, 88));
						_w.move(Obj::Globe, Obj::Rug, 1);
					} else {
						showWindow(msg(25, 87));
						_w.move(Obj::Globe, Obj::Otherwhere, 0);
						if (dialogFlag(32907, 6)) {
							setDialogFlag(32907, 6, false);
							setDialogFlag(32907, 7, true);
						}
						if (dialogFlag(32907, 8)) {
							setDialogFlag(32907, 8, false);
							setDialogFlag(32907, 9, true);
						}
						if (dialogFlag(32907, 10)) {
							setDialogFlag(32907, 10, false);
							setDialogFlag(32907, 11, true);
						}
					}
				} else {
					showWindow(msg(25, 89));
					_w.move(Obj::Globe, Obj::CouncilChamber, 0);
				}
				break;
			case Obj::Otherwhere:
				if (!_w.isIn(Obj::Rug, Obj::CouncilChamber)) {
					showWindow(msg(25, 94));
					_w.move(Obj::Globe, Obj::YourShip466, 0);
					_w.addVerb(Obj::Globe, Verb::Use);
					addScore(20, false, false);
				} else
					showWindow(msg(25, 93));
				break;
			case Obj::YourShip466:
				print(msg(25, 92));
				break;
			}
			return 1;
		case Verb::CastIdentify:
			print(msg(25, 80));
			return 1;
		case Verb::Use:
			if (_v.currentRoom == Obj::YourShip466) {
				switch (_iobj) {
				case Obj::BookOfPryan:
					if (!_v.globeRuneNexus) {
						print(msg(25, 85), name(kThe | kCapital | kVerb, Obj::BookOfPryan, text(0x80652 /* are */)));
						print(text(0x8179C /* Pryan */));
						print(msg(25, 86));
					} else
						print(msg(25, 84));
					return 1;
				case Obj::CrystalFragment278:
					if (!_v.globeRuneNexus) {
						print(msg(25, 85), name(kThe | kCapital | kVerb, Obj::CrystalFragment278, text(0x80652 /* are */)));
						print(text(0x81793 /* Abarrach */));
						print(msg(25, 86));
					} else
						print(msg(25, 84));
					return 1;
				case Obj::Marker475:
					if (!_v.globeRuneNexus) {
						print(msg(25, 85), name(kThe | kCapital | kVerb, Obj::Marker475, text(0x80652 /* are */)));
						print(text(0x817A2 /* Arianus */));
						print(msg(25, 86));
					} else
						print(msg(25, 84));
					return 1;
				default:
					return run(Verb::Use, Obj::SteeringStone, _iobj);
				}
			}
			print(msg(25, 83));
			return 1;
		case Verb::Transfer:
			switch (_iobj) {
			case Obj::BookOfPryan:
				if (!_v.globeRuneNexus) {
					print(msg(25, 85), name(kThe | kCapital | kVerb, Obj::BookOfPryan, text(0x80652 /* are */)));
					print(text(0x8179C /* Pryan */));
					print(msg(25, 86));
				} else
					print(msg(25, 84));
				return 1;
			case Obj::CrystalFragment278:
				if (!_v.globeRuneNexus) {
					print(msg(25, 85), name(kThe | kCapital | kVerb, Obj::CrystalFragment278, text(0x80652 /* are */)));
					print(text(0x81793 /* Abarrach */));
					print(msg(25, 86));
				} else
					print(msg(25, 84));
				return 1;
			case Obj::Marker475:
				if (!_v.globeRuneNexus) {
					print(msg(25, 85), name(kThe | kCapital | kVerb, Obj::Marker475, text(0x80652 /* are */)));
					print(text(0x817A2 /* Arianus */));
					print(msg(25, 86));
				} else
					print(msg(25, 84));
				return 1;
			default:
				return run(Verb::Transfer, Obj::SteeringStone, _iobj);
			}
		default:
			return 0;
		}
	}
	return 0;
}

// objh_402 0x4A8E4: 414:rug
int Logic::object402(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(25, 102), name(kThe, _dobj));
			if (!_w.hasAttr(Obj::Rug, kAttrOwn))
				print(msg(25, 104), name(kObject, _dobj));
			else
				print(msg(25, 103), name(kThe | kCapital | kVerb, _dobj, text(0x813A2 /* pass */)), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::Globe, Obj::Rug)) {
				if (_v.currentRoom == Obj::CouncilChamber) {
					print(msg(25, 107));
					if (!_w.isIn(Obj::Globe, Obj::Otherwhere)) {
						if (!_w.hasAttr(Obj::CouncilChamber, kAttrOwn))
							print(msg(25, 109));
					} else if (!_w.hasAttr(Obj::CouncilChamber, kAttrOwn)) {
						_w.setAttr(Obj::CouncilChamber, kAttrOwn);
						speak(1469);
						print(msg(25, 108));
					}
					take(Obj::Rug);
					return 1;
				}
				return 0;
			}
			print(msg(25, 106));
			return 1;
		case Verb::Put:
			if (_iobj < Obj::YourShip466) {
				if (_iobj == Obj::CouncilChamber) {
					if (_w.isIn(Obj::Globe, _v.currentRoom) && _w.hasAttr(Obj::Globe, kAttrOwn))
						print(msg(25, 113));
					else {
						print(msg(25, 114));
						_w.move(Obj::Rug, Obj::CouncilChamber, 0);
					}
					return 1;
				}
				return 0;
			}
			if (_iobj > Obj::YourShip466 && _iobj != Obj::Beam)
				return 0;
			print(msg(25, 115));
			_w.move(Obj::Rug, Obj::Beam, 1);
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::Rug, kPlayer)) {
				if (_v.currentRoom == Obj::YourShip466) {
					if (!_w.isIn(Obj::Globe, Obj::Otherwhere))
						print(msg(25, 122), 0);
					else
						print(msg(25, 122), msg(25, 123));
				} else if (!_w.isIn(Obj::Globe, Obj::Otherwhere))
					print(msg(25, 124), 0);
				else
					print(msg(25, 124), msg(25, 123));
			} else if (!_w.isIn(Obj::Globe, Obj::Otherwhere))
				print(msg(25, 125), 0);
			else
				print(msg(25, 125), msg(25, 123));
			return 1;
		case Verb::Open:
			if (!_w.isIn(Obj::Rug, kPlayer))
				print(msg(25, 120));
			else
				print(msg(25, 121));
			return 1;
		case Verb::Enter:
			if (!_w.isIn(Obj::Rug, kPlayer)) {
				if (_v.currentRoom == Obj::CouncilChamber)
					showWindow(msg(25, 111));
				else
					showWindow(msg(25, 112));
				goToRoom(Obj::Otherwhere);
			} else
				print(msg(25, 110));
			return 1;
		case Verb::CastIdentify:
			if (!_w.hasAttr(Obj::Rug, kAttrOwn))
				return 0;
			print(msg(25, 105));
			return 1;
		case Verb::CastCreateRealityPocket:
			if (!_w.isIn(Obj::Rug, kPlayer)) {
				if (!_w.hasAttr(Obj::Rug, kAttrOwn)) {
					_w.setAttr(Obj::Rug, kAttrOwn);
					showWindow(msg(25, 118));
					if (!_w.isIn(Obj::Globe, Obj::Rug)) {
						if (_v.currentRoom == Obj::YourShip466) {
							_stage.selectPictureWindow(1);
							_stage.playSound(2505, 1, 0);
							if (!_w.isIn(Obj::Globe, Obj::Otherwhere))
								_stage.showPictures(-1, pic(58, 78), 20);
							else if (!_v.globeRunesShown)
								_stage.showPictures(-1, pic(58, 38), 20);
							else
								_stage.showPictures(-1, pic(58, 58), 20);
						} else if (_v.currentRoom == Obj::CouncilChamber) {
							if (!_w.isIn(Obj::Globe, Obj::Otherwhere)) {
								_stage.playSound(2505, 1, 0);
								_stage.selectPictureWindow(1);
								_stage.showPictures(-1, pic(57, 118), 25);
							}
						}
					} else {
						showWindow(msg(25, 119));
						_w.move(Obj::Globe, Obj::Otherwhere, 0);
						if (dialogFlag(32907, 6)) {
							setDialogFlag(32907, 6, false);
							setDialogFlag(32907, 7, true);
						}
						if (dialogFlag(32907, 8)) {
							setDialogFlag(32907, 8, false);
							setDialogFlag(32907, 9, true);
						}
						if (dialogFlag(32907, 10)) {
							setDialogFlag(32907, 10, false);
							setDialogFlag(32907, 11, true);
						}
					}
					_w.addVerb(Obj::Rug, Verb::Enter);
					setEvent(32, 10);
				} else
					print(msg(25, 117));
			} else
				print(msg(25, 116));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_403 0x4AE8A: 415:Samah
int Logic::object403(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj == Obj::Scales) {
				speak(1470);
				print(msg(25, 126));
			} else {
				speak(1471);
				print(msg(25, 127));
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(25, 133));
			return 1;
		case Verb::TalkTo:
			converse(937, pic(86, 136));
			return 1;
		case Verb::CastIdentify:
			print(msg(25, 128));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
		case Verb::CastHunger:
			speak(1472);
			print(msg(25, 129));
			return 1;
		case Verb::CastSwap:
			print(msg(25, 130));
			return 1;
		case Verb::CastPossession:
			print(msg(25, 131));
			return 1;
		case Verb::CastResurrection:
			speak(1473);
			print(msg(25, 132));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_404 0x4AFB3: 416:councilmen
int Logic::object404(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			print(msg(25, 134), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(25, 137));
			return 1;
		case Verb::CastIdentify:
		case Verb::CastHeat:
		case Verb::CastCold:
		case Verb::CastHunger:
		case Verb::CastResurrection:
			print(msg(25, 135));
			return 1;
		case Verb::CastSwap:
		case Verb::CastPossession:
			print(msg(25, 136));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_400 0x4B053: 412:Water Seal Piece
int Logic::object400(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(_dobj, Obj::WaterSpire))
				return 0;
			print(msg(25, 138));
			return 1;
		case Verb::LookAt:
			print(msg(25, 140));
			return 1;
		case Verb::CastIdentify:
			print(msg(25, 139));
			return 1;
		case Verb::CastRuneTransfer:
			postCommand(Verb::Transfer, _dobj, Obj::None);
			_stage.showCommand(0, Verb::Transfer, _dobj, Obj::None, Obj::None, Obj::None);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_37 0x4B10A: 394:Beach Landing n
int Logic::exit37(bool going) {
	if (!going)
		return Obj::SangDraxLair;
	if (!_s.eventPending(29) && _w.isIn(Obj::Scales, Obj::SangDraxLair)) {
		if (!_w.hasAttr(Obj::SangDraxLair, kAttrOwn)) {
			showWindow(msg(25, 141));
			_w.setAttr(Obj::SangDraxLair, kAttrOwn);
		} else
			print(msg(25, 142));
		return Obj::None;
	}
	return Obj::SangDraxLair;
}

// exit_fn_39 0x4B179: 401:Outside City w
int Logic::exit39(bool going) {
	if (!going) {
		if (!_v.cityWardDispelled)
			return Obj::None;
		return Obj::CouncilChamber;
	}
	if (_s.eventPending(31) && _v.playingAsDog) {
		removeEvent(31);
		printChar(11);
		showWindow(msg(25, 143));
		_v.stoneGlow = 0;
		_w.setIcon(Obj::Stone, pic(1, 64));
	}
	if (!_v.cityWardDispelled)
		return Obj::None;
	return Obj::CouncilChamber;
}

// exit_fn_38 0x4B1E1: 401:Outside City e
int Logic::exit38(bool going) {
	if (!going) {
		if (!_s.eventPending(31))
			return Obj::BeachLanding;
		return Obj::OutsideCity;
	}
	if (!_s.eventPending(31))
		return Obj::BeachLanding;
	if (!_v.playingAsDog)
		return Obj::OutsideCity;
	setEvent(31, 1);
	print(msg(25, 144));
	_v.stoneGlow = 0;
	_w.setIcon(Obj::Stone, pic(1, 64));
	if (!_s.eventPending(31))
		return Obj::BeachLanding;
	return Obj::OutsideCity;
}

// exit_fn_40 0x4B24F: 411:Council Chamber down
int Logic::exit40(bool going) {
	if (!going) {
		if (!_w.hasAttr(Obj::Portrait, kAttrOwn))
			return Obj::None;
		return Obj::Otherwhere;
	}
	if (_w.hasAttr(Obj::Portrait, kAttrOwn))
		run(Verb::Enter, Obj::Rug, Obj::None);
	return Obj::None;
}

// exit_fn_54 0x4B29A: 466:Your Ship w
int Logic::exit54(bool going) {
	if (!going) {
		if (!_w.hasAttr(Obj::Rug, kAttrOwn))
			return Obj::None;
		return Obj::Otherwhere;
	}
	if (_w.hasAttr(Obj::Rug, kAttrOwn))
		run(Verb::Enter, Obj::Rug, Obj::None);
	return Obj::None;
}

// exit_fn_41 0x4B2E5: 417:Otherwhere e
int Logic::exit41(bool going) {
	if (!going)
		return Obj::YourShip466;
	removeEvent(32);
	_w.clearAttr(Obj::Rug, kAttrOwn);
	_w.removeVerb(Obj::Rug, Verb::Enter);
	if (!_w.isInside(Obj::Rug, Obj::YourShip466)) {
		printChar(11);
		showWindow(msg(25, 146));
		return Obj::CouncilChamber;
	}
	print(msg(25, 145));
	return Obj::YourShip466;
}

// event_29 0x4B35C: timed event 29
int Logic::event29() {
	_v.partyCount = 1;
	_stage.drawParty(1, false);
	print(msg(25, 147));
	if (!_w.isIn(Obj::Scales, kPlayer)) {
		if (_v.currentRoom == Obj::SangDraxLair && _w.isIn(Obj::Scales, Obj::SangDraxLair)) {
			print(msg(25, 149));
			_x.noRoomText = 1;
			goToRoom(Obj::BeachLanding);
		}
	} else {
		printChar(11);
		showWindow(msg(25, 148));
		gameOver();
	}
	return 1;
}

// event_30 0x4B3EC: timed event 30
int Logic::event30() {
	const int oldDragonAttackStep = _v.dragonAttackStep;
	_v.dragonAttackStep++;
	switch (oldDragonAttackStep) {
	case 0:
		print(msg(25, 150));
		setEvent(30, 1);
		break;
	case 1:
		print(msg(25, 151));
		setEvent(30, 1);
		break;
	case 2:
		printChar(11);
		showWindow(msg(25, 152));
		gameOver();
		break;
	}
	return 1;
}

// event_31 0x4B449: timed event 31
int Logic::event31() {
	print(msg(25, 153));
	_stage.waitForInput(0);
	gameOver();
	return 1;
}

// event_32 0x4B467: timed event 32
int Logic::event32() {
	if (_v.currentRoom == Obj::Otherwhere)
		setEvent(32, 1);
	else {
		if (_w.isInside(Obj::Rug, _v.currentRoom))
			print(msg(25, 154));
		_w.removeVerb(Obj::Rug, Verb::Enter);
		_w.clearAttr(Obj::Rug, kAttrOwn);
	}
	return 1;
}

} // namespace DGate
