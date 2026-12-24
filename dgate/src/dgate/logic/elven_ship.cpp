#include "dgate/logic/logic.h"

namespace DGate {

// objh_063 0x2AF56: 66:Ship Deck
int Logic::object063(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_v.shipAtCity)
			print(msg(13, 1), msg(13, 2));
		else
			print(msg(13, 1), text(0x81320));
		break;
	case Phase::Described:
		if (_v.previousRoom == Obj::Plaza) {
			if (!_v.hughBanished)
				print(msg(13, 0));
		}
		_w.removeVerb(Obj::ElfShip, Verb::GoTo);
		_w.setDefaultVerb(Obj::ElfShip, Verb::LookAt);
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x93DE3, 3);
	case Phase::Redrawn:
		if (!_v.shipAtCity)
			_stage.hideOverlays(0x93E07, 5);
		else
			_stage.hideOverlays(0x93E43, 1);
		break;
	}
	return 0;
}

// objh_064 0x2B03C: 67:rope ladder
int Logic::object064(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(13, 3));
			return 1;
		case Verb::LookAt:
			print(msg(13, 4));
			return 1;
		case Verb::Climb:
			if (!_v.shipAtCity)
				goDirection(5);
			else
				goDirection(1);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_065 0x2B097: 68:stairs
int Logic::object065(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(13, 5), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(13, 6));
			if (_v.currentRoom < Obj::DragonLair)
				goDirection(9);
			else if (_v.currentRoom <= Obj::DragonLair)
				goDirection(10);
			else if (_v.currentRoom >= Obj::OutsideCatacombs && _v.currentRoom > Obj::OutsideCatacombs && _v.currentRoom == Obj::Gateway)
				goDirection(1);
			else
				goDirection(9);
			return 1;
		case Verb::LookAt:
			switch (_v.currentRoom) {
			case Obj::ShipDeck:
				print(msg(13, 8));
				break;
			case Obj::Galley:
				print(msg(13, 7));
				break;
			case Obj::Garden191:
				print(msg(13, 9));
				break;
			case Obj::DragonLair:
				print(msg(13, 10));
				break;
			case Obj::Foyer:
				print(msg(13, 12));
				break;
			case Obj::Gateway:
				print(msg(13, 11));
				break;
			default:
				print(msg(13, 13));
				break;
			}
			return 1;
		case Verb::Climb:
			if (_v.currentRoom < Obj::DragonLair)
				goDirection(9);
			else if (_v.currentRoom <= Obj::DragonLair)
				goDirection(10);
			else if (_v.currentRoom >= Obj::OutsideCatacombs && _v.currentRoom > Obj::OutsideCatacombs && _v.currentRoom == Obj::Gateway)
				goDirection(1);
			else
				goDirection(9);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_067 0x2B1F0: 70:angry dwarves
int Logic::object067(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
		case Verb::Give:
			print(msg(13, 14));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Open:
		case Verb::Close:
			print(msg(13, 14));
			return 1;
		case Verb::LookAt:
			print(msg(13, 18));
			return 1;
		case Verb::CastHeat:
			print(msg(13, 15));
			return 1;
		case Verb::CastCold:
			print(msg(13, 16));
			return 1;
		case Verb::CastSwap:
			print(msg(13, 17));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_066 0x2B283: 69:escaping elves
int Logic::object066(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
		case Verb::Give:
			print(msg(13, 19));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Open:
		case Verb::Close:
			print(msg(13, 19));
			return 1;
		case Verb::LookAt:
			print(msg(13, 23));
			return 1;
		case Verb::CastHeat:
			print(msg(13, 20));
			return 1;
		case Verb::CastCold:
			print(msg(13, 21));
			return 1;
		case Verb::CastSwap:
			print(msg(13, 22));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_068 0x2B3E3: 71:Galley
int Logic::object068(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(_v.shipAtCity ? msg(13, 27) : msg(13, 26));
		break;
	case Phase::Described:
		if (!_w.hasAttr(Obj::Galley, kAttrOwn)) {
			_w.setAttr(Obj::Galley, kAttrOwn);
			printChar(11);
			_stage.animate(0);
			showWindow(msg(13, 24));
		}
		break;
	case Phase::Leaving:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.galleyLoaded = 0;
		if (_direction == 9) {
			if (_s.eventPending(4)) {
				print("\v");
				speak(1383);
				showWindow(msg(13, 25));
				gameOver();
			}
		} else if (_direction == 3 && _s.eventPending(4)) {
			print("\v");
			speak(1383);
			showWindow(msg(13, 25));
			gameOver();
		}
		break;
	case Phase::DrawRoom:
		if (_x.galleyLoaded == 0 && _w.isIn(Obj::Slaves, Obj::Galley)) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			_stage.loadAnimation(pic(51, 214), 10, 0, 0);
			_x.galleySlot = _stage.loadAnimation(pic(51, 103), 18, 0, 2500);
			_stage.setAnimationCallback(_x.galleySlot, 0x2B384);
			_x.galleyLoaded = 1;
		}
		return _stage.drawOverlays(0x93E53, 1);
	case Phase::Redrawn:
		_stage.hideOverlays(0x93E5F, 9);
		break;
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.galleyLoaded = 0;
		break;
	}
	return 0;
}

// objh_069 0x2B59E: 72:slaves
int Logic::object069(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			print(msg(13, 28), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(13, 30));
			return 1;
		case Verb::LookAt:
			print(msg(13, 33));
			return 1;
		case Verb::TalkTo:
			print(msg(13, 32));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(13, 31));
			return 1;
		case Verb::CastSwap:
			showWindow(msg(13, 29));
			gameOver();
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_070 0x2B667: 73:Duke
int Logic::object070(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj == Obj::Ring) {
				speak(1237);
				print(msg(13, 34));
			} else {
				speak(1238);
				print(msg(13, 35));
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(13, 39));
			return 1;
		case Verb::LookAt:
			print(msg(13, 38));
			return 1;
		case Verb::TalkTo:
			if (!_s.eventPending(4)) {
				if (!_v.dukeTalkBegun) {
					if (!_w.isIn(Obj::Ring, kPlayer)) {
						converse((_w.hasAttr(Obj::Duke, kAttrOwn)) + 128, pic(81, 0));
						_w.setAttr(Obj::Duke, kAttrOwn);
					} else {
						setDialogFlag(32793, 5, true);
						converse(130, pic(81, 0));
					}
				} else {
					if (_w.isIn(Obj::Ring, kPlayer))
						setDialogFlag(32793, 5, true);
					converse(130, pic(81, 0));
				}
				if (_v.dukeGivesRing && !_w.isIn(Obj::Ring, kPlayer) && !_v.kingMet) {
					_w.setAttr(Obj::CastleLanding, kAttrLanding);
					take(Obj::Ring);
					_stage.choosePlace(1, 2, 1);
				}
			} else
				converse(148, pic(81, 0));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(13, 37));
			return 1;
		case Verb::CastSwap:
			speak(1239);
			showWindow(msg(13, 36));
			gameOver();
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_071 0x2B864: 74:ring
int Logic::object071(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_w.type(_iobj) == 5)
				return run(Verb::Give, Obj::Ring, _iobj);
			return 0;
		case Verb::LookAt:
			print(msg(13, 41));
			return 1;
		case Verb::Wear:
			print(msg(13, 40));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_072 0x2B8D1: 75:seats
int Logic::object072(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_v.elvesDefeated)
				print(msg(13, 42), name(kThe, _dobj));
			else
				print(msg(13, 43), name(kThe, _dobj), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::SitOn:
			print(msg(13, 44));
			return 1;
		case Verb::LookAt:
			print(msg(13, 45));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_073 0x2B993: 76:oars
int Logic::object073(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(13, 46));
			return 1;
		case Verb::LookAt:
			print(msg(13, 47));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_074 0x2BA14: 77:Storage Room
int Logic::object074(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_s.eventPending(38))
			print(msg(13, 48), 0);
		else
			print(msg(13, 48), msg(13, 49));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x93ECB, 5);
	case Phase::Redrawn:
		_stage.hideOverlays(0x93F07, 9);
		break;
	}
	return 0;
}

// objh_075 0x2BA81: 78:portholes
int Logic::object075(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(13, 50), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(13, 53));
			return 1;
		case Verb::Open:
			print(msg(13, 51));
			return 1;
		case Verb::Close:
			print(msg(13, 52));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_076 0x2BB05: 79:supplies
int Logic::object076(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(13, 54), name(kThe, _dobj), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Open:
			print(msg(13, 57));
			return 1;
		case Verb::LookAt:
			if (_w.hasAttr(Obj::Box82, kAttrOpen) && !_w.isIn(Obj::Zinger, kPlayer))
				print(msg(13, 58), msg(13, 59));
			else
				print(msg(13, 58), msg(13, 60));
			return 1;
		case Verb::Close:
			print(msg(13, 56));
			return 1;
		case Verb::CastCold:
			print(msg(13, 55));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_077 0x2BC13: 80:strongbox
int Logic::object077(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj != Obj::JewelSack && _dobj != Obj::TPipe) {
				if (!_w.hasAttr(Obj::Strongbox, kAttrOpen))
					print(msg(13, 61), name(kThe, _dobj));
				else
					print(msg(13, 62), name(kThe, _dobj), name(kObject, _dobj));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(13, 65));
			return 1;
		case Verb::LookAt:
			if (!_w.hasAttr(Obj::Lock81, kAttrOwn))
				print(msg(13, 73));
			else if (!_w.hasAttr(Obj::Strongbox, kAttrOpen))
				print(msg(13, 75));
			else {
				print(msg(13, 74));
				if (countContents(Obj::Strongbox, 1) == 0)
					print(text(0x81350));
				else
					describeContents(Obj::Strongbox, false, false);
			}
			return 1;
		case Verb::Open:
			if (!_w.hasAttr(Obj::Lock81, kAttrOwn))
				print(msg(13, 66));
			else if (!_w.hasAttr(Obj::Strongbox, kAttrOpen)) {
				print(msg(13, 68));
				if (countContents(Obj::Strongbox, 1) == 0)
					printChar(46);
				else {
					print(text(0x8132F /* to reveal */));
					if (!_w.isIn(Obj::JewelSack, Obj::Strongbox)) {
						if (_w.isIn(Obj::TPipe, Obj::Strongbox))
							print(msg(13, 69));
					} else {
						print(text(0x8133B));
						if (_w.isIn(Obj::TPipe, Obj::Strongbox)) {
							print(text(0x810F4 /* and */));
							print(msg(13, 69));
						}
					}
					printChar(46);
				}
				_w.setAttr(Obj::Strongbox, kAttrOpen);
				_w.setDefaultVerb(Obj::Strongbox, Verb::Close);
			} else
				print(msg(13, 67));
			return 1;
		case Verb::Close:
			if (!_w.hasAttr(Obj::Strongbox, kAttrOpen))
				print(msg(13, 70));
			else {
				print(msg(13, 71));
				_w.clearAttr(Obj::Strongbox, kAttrOpen);
				_w.setDefaultVerb(Obj::Strongbox, Verb::Open);
			}
			return 1;
		case Verb::CastHeat:
			print(msg(13, 63));
			return 1;
		case Verb::CastCold:
			print(msg(13, 64));
			return 1;
		case Verb::Break:
			if (!_w.hasAttr(Obj::Lock81, kAttrOwn))
				return run(Verb::Break, Obj::Lock81, _iobj);
			print(msg(13, 72));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_078 0x2BF44: 81:lock
int Logic::object078(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(_w.hasAttr(Obj::Lock81, kAttrOwn) ? msg(13, 81) : msg(13, 80));
			return 1;
		case Verb::LookAt:
			print(_w.hasAttr(Obj::Lock81, kAttrOwn) ? msg(13, 87) : msg(13, 86));
			return 1;
		case Verb::CastHeat:
			if (!_w.hasAttr(Obj::Lock81, kAttrOwn)) {
				print(msg(13, 77));
				return 1;
			}
			return 0;
		case Verb::CastCold:
			if (!_w.hasAttr(Obj::Lock81, kAttrOwn)) {
				print(msg(13, 76));
				return 1;
			}
			return 0;
		case Verb::Break:
			if (_iobj == Obj::Prybar) {
				if (!_w.hasAttr(Obj::Lock81, kAttrOwn)) {
					print(msg(13, 83));
					addScore(10, true, false);
					_w.setAttr(Obj::Lock81, kAttrOwn);
				} else
					print(msg(13, 82));
				return 1;
			}
			if (_iobj == Obj::LongPipe) {
				print(msg(13, 84));
				return 1;
			}
			if (_iobj == Obj::Shear104) {
				print(msg(13, 85));
				return 1;
			}
			return 0;
		case Verb::Unlock:
			if (!_w.hasAttr(Obj::Lock81, kAttrOwn)) {
				if (_iobj == Obj::Prybar)
					return run(Verb::Break, Obj::Lock81, Obj::Prybar);
				print(msg(13, 79), name(kThe | kCapital | kVerb, _iobj, text(0x81146 /* do */)));
				return 1;
			}
			print(msg(13, 78));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_079 0x2C137: 82:box
int Logic::object079(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_w.hasAttr(Obj::Box82, kAttrOpen))
				print(msg(13, 89), name(kThe, _dobj));
			else
				print(msg(13, 88), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.hasAttr(Obj::Box82, kAttrOpen))
				print(msg(13, 91));
			else
				print(msg(13, 90));
			return 1;
		case Verb::LookAt:
			print(_w.hasAttr(Obj::Box82, kAttrOpen) ? msg(13, 97) : msg(13, 96));
			return 1;
		case Verb::Open:
			if (!_w.hasAttr(Obj::Box82, kAttrOpen)) {
				print(msg(13, 93));
				_w.setAttr(Obj::Box82, kAttrOpen);
				_w.move(Obj::Zinger, _v.currentRoom, 0);
			} else
				print(msg(13, 92));
			return 1;
		case Verb::Close:
			print(!_w.hasAttr(Obj::Box82, kAttrOpen) ? msg(13, 95) : msg(13, 94));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_080 0x2C45D: 83:zinger
int Logic::object080(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj != Obj::Robe && _dobj != Obj::Skull453) {
				print(msg(13, 100), name(kThe, _dobj));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::Zinger, kPlayer)) {
				_w.setDefaultVerb(Obj::Zinger, Verb::Activate);
				if (!_w.isIn(Obj::Zinger, Obj::SouthField)) {
					print(msg(13, 110));
					take(Obj::Zinger);
				} else if (!_v.vinesFrozen)
					print(msg(13, 108));
				else {
					print(msg(13, 109));
					take(Obj::Zinger);
				}
				return 1;
			}
			return 0;
		case Verb::Put:
			if (_iobj != Obj::ChokeVines && _iobj != Obj::Spires && _iobj != Obj::SouthField && _iobj != Obj::NorthField) {
				if (_iobj == Obj::Box82) {
					print(msg(13, 107));
					return 1;
				}
				return 0;
			}
			return run(Verb::ThrowAt, Obj::Zinger, Obj::ChokeVines);
		case Verb::LookAt:
			print(msg(13, 128), !_w.hasAttr(Obj::Zinger, kAttrOwn) ? msg(13, 130) : msg(13, 129));
			if (!_w.isIn(Obj::Skull453, Obj::Zinger)) {
				if (_w.isIn(Obj::Robe, Obj::Zinger))
					print(msg(13, 132));
			} else if (!_w.isIn(Obj::Robe, Obj::Zinger))
				print(msg(13, 133));
			else
				print(msg(13, 131));
			return 1;
		case Verb::CastIdentify:
			print(msg(13, 102));
			return 1;
		case Verb::CastHeat:
			if (!_w.hasAttr(Obj::Zinger, kAttrOwn))
				return 0;
			print(msg(13, 101));
			return 1;
		case Verb::Activate:
			if (!_w.isIn(Obj::Zinger, kPlayer))
				print(msg(13, 111));
			else if (!_w.hasAttr(Obj::Zinger, kAttrOwn)) {
				_w.setAttr(Obj::Zinger, kAttrOwn);
				if (_v.currentRoom == Obj::StorageRoom) {
					if (_v.storeroomRevealed && !_v.elvesDefeated) {
						_x.redrawAfterCutscene = 0;
						_stage.playCutscene(0x93F73, 2, 0x2C29F);
						_stage.stopSound(-1);
						_stage.playMusic(29, 0);
						_x.dialogRedrawRoom = 0;
						converse(1115, pic(81, 106));
						const int oldCurrentRoom = _v.currentRoom;
						_v.currentRoom = Obj::ShipDeck;
						const int place = _w.location(kPlayer);
						const int result = _w.slot(kPlayer);
						_w.move(kPlayer, Obj::ShipDeck, 0);
						_v.elvesDefeated = 1;
						_v.shipAtCity = 1;
						_w.setIcon(Obj::Zinger, pic(1, 32));
						_stage.choosePlace(1, 4, 2);
						_v.currentRoom = oldCurrentRoom;
						_w.move(kPlayer, place, result);
						_w.move(Obj::ShipWizard, Obj::None, 0);
						_w.move(Obj::Duke, Obj::None, 0);
						_w.move(Obj::Slaves, Obj::None, 0);
						_x.noRoomText = 1;
						goToRoom(Obj::ShipDeck);
						removeEvent(38);
						addScore(10, false, false);
					} else if (!_w.isIn(Obj::Skull453, Obj::Zinger)) {
						print(msg(13, 122));
						if (!_w.isIn(Obj::Robe, Obj::Zinger))
							_w.setIcon(Obj::Zinger, pic(1, 32));
						else
							_w.setIcon(Obj::Zinger, pic(1, 112));
					} else if (!_w.isIn(Obj::Robe, Obj::Zinger)) {
						showWindow(msg(13, 123));
						take(Obj::Skull453);
						if (!_w.isIn(Obj::Robe, Obj::Zinger))
							_w.setIcon(Obj::Zinger, pic(1, 32));
						else if (!_w.isIn(Obj::Skull453, Obj::Zinger))
							_w.setIcon(Obj::Zinger, pic(1, 112));
						else
							_w.setIcon(Obj::Zinger, pic(1, 114));
					} else {
						print(msg(13, 122));
						_w.setIcon(Obj::Zinger, pic(1, 114));
					}
				} else if (_v.currentRoom == Obj::Village && _w.isIn(Obj::TigerMen, Obj::Village)) {
					if (!_w.isIn(Obj::Robe, Obj::Zinger)) {
						if (!_w.isIn(Obj::Skull453, Obj::Zinger)) {
							showWindow(msg(13, 113));
							_w.setIcon(Obj::Zinger, pic(1, 32));
						} else {
							showWindow(msg(13, 114));
							showWindow(msg(13, 115));
							take(Obj::Skull453);
							_w.removeVerb(Obj::Zinger, Verb::Strip);
							if (!_w.isIn(Obj::Robe, Obj::Zinger))
								_w.setIcon(Obj::Zinger, pic(1, 32));
							else if (!_w.isIn(Obj::Skull453, Obj::Zinger))
								_w.setIcon(Obj::Zinger, pic(1, 112));
							else
								_w.setIcon(Obj::Zinger, pic(1, 114));
						}
					} else if (!_w.isIn(Obj::Skull453, Obj::Zinger)) {
						showWindow(msg(13, 116));
						showWindow(msg(13, 117));
						_w.setIcon(Obj::Zinger, pic(1, 112));
					} else {
						showWindow(msg(13, 118));
						showWindow(msg(13, 119));
						showWindow(msg(13, 120));
						showWindow(msg(13, 121));
						setEvent(39, 40);
						removeEvent(40);
						_w.move(Obj::Zinger, Obj::None, 0);
						_w.move(Obj::TigerMen, Obj::None, 0);
						_w.move(Obj::Tracker, Obj::Village, 0);
						_w.move(Obj::Headman, Obj::Village, 0);
						_w.move(Obj::Healer, Obj::Village, 0);
						_w.move(Obj::Shield, Obj::None, 0);
						addScore(20, false, false);
						if (!_w.isIn(Obj::Robe, Obj::Zinger))
							_w.setIcon(Obj::Zinger, pic(1, 32));
						else if (!_w.isIn(Obj::Skull453, Obj::Zinger))
							_w.setIcon(Obj::Zinger, pic(1, 112));
						else
							_w.setIcon(Obj::Zinger, pic(1, 114));
					}
				} else if (!_w.isIn(Obj::Skull453, Obj::Zinger)) {
					print(msg(13, 122));
					if (!_w.isIn(Obj::Robe, Obj::Zinger))
						_w.setIcon(Obj::Zinger, pic(1, 32));
					else
						_w.setIcon(Obj::Zinger, pic(1, 112));
				} else if (!_w.isIn(Obj::Robe, Obj::Zinger)) {
					showWindow(msg(13, 123));
					take(Obj::Skull453);
					if (!_w.isIn(Obj::Robe, Obj::Zinger))
						_w.setIcon(Obj::Zinger, pic(1, 32));
					else if (!_w.isIn(Obj::Skull453, Obj::Zinger))
						_w.setIcon(Obj::Zinger, pic(1, 112));
					else
						_w.setIcon(Obj::Zinger, pic(1, 114));
				} else {
					print(msg(13, 122));
					_w.setIcon(Obj::Zinger, pic(1, 114));
				}
			} else
				print(msg(13, 112));
			return 1;
		case Verb::ThrowAt:
			if (!_w.isIn(Obj::Zinger, kPlayer)) {
				print(msg(13, 103));
				return 1;
			}
			if (_iobj == Obj::ChokeVines) {
				if (!_v.vinesFrozen) {
					printChar(11);
					if (!_w.hasAttr(Obj::Zinger, kAttrOwn))
						showWindow(msg(13, 105));
					else
						showWindow(msg(13, 106));
					_w.move(Obj::Zinger, Obj::SouthField, 0);
					_w.clearAttr(Obj::Zinger, kAttrOwn);
					if (!_w.isIn(Obj::Skull453, Obj::Zinger)) {
						if (!_w.isIn(Obj::Robe, Obj::Zinger))
							_w.setIcon(Obj::Zinger, pic(1, 33));
						else
							_w.setIcon(Obj::Zinger, pic(1, 111));
					} else if (!_w.isIn(Obj::Robe, Obj::Zinger))
						_w.setIcon(Obj::Zinger, pic(1, 109));
					else
						_w.setIcon(Obj::Zinger, pic(1, 113));
					if (!_v.scoredZingerThrown) {
						addScore(10, false, false);
						_v.scoredZingerThrown = 1;
					}
				} else
					print(msg(13, 104));
				return 1;
			}
			return 0;
		case Verb::Strip:
			if (!_w.isInside(Obj::Zinger, kPlayer))
				print(msg(13, 124));
			else {
				if (!_w.isIn(Obj::Robe, Obj::Zinger)) {
					print(msg(13, 127));
					take(Obj::Skull453);
				} else {
					if (!_w.isIn(Obj::Skull453, Obj::Zinger))
						print(msg(13, 126));
					else {
						print(msg(13, 125));
						take(Obj::Skull453);
					}
					take(Obj::Robe);
				}
				_w.setIcon(Obj::Zinger, (!_w.hasAttr(Obj::Zinger, kAttrOwn)) + 288);
				_w.removeVerb(Obj::Zinger, Verb::Strip);
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_082 0x2CCA6: 85:jewel sack
int Logic::object082(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(13, 134), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::JewelSack, kPlayer)) {
				print(msg(13, 136));
				take(Obj::JewelSack);
				take(Obj::TPipe);
				return 1;
			}
			return 0;
		case Verb::Put:
			if (_iobj == Obj::Bar172)
				return run(Verb::Give, Obj::JewelSack, Obj::Bartender);
			if (_iobj == Obj::Strongbox) {
				if (!_w.hasAttr(Obj::Strongbox, kAttrOpen))
					print(msg(13, 137));
				else {
					print(msg(13, 138));
					_w.move(Obj::JewelSack, Obj::Strongbox, 1);
					_w.move(Obj::TPipe, Obj::Strongbox, 1);
				}
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(13, 142));
			return 1;
		case Verb::Open:
			print(msg(13, 140));
			return 1;
		case Verb::Close:
			print(msg(13, 141));
			return 1;
		case Verb::Give:
			if (_iobj == Obj::Bartender) {
				converse(32813, pic(82, 175));
				setDialogFlag(32815, 4, true);
				setDialogFlag(32818, 4, true);
				addScore(10, false, true);
				showWindow(msg(13, 139));
				converse(289, pic(83, 0));
				_v.jewelsSold = 1;
				take(Obj::Money);
				_w.move(Obj::JewelSack, Obj::None, 0);
				return 1;
			}
			return 0;
		case Verb::CastHeat:
			print(msg(13, 135));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_083 0x2CECB: 86:T pipe
int Logic::object083(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::JewelSack, kPlayer)) {
				print(msg(13, 136));
				take(Obj::JewelSack);
				take(Obj::TPipe);
				return 1;
			}
			return 0;
		case Verb::Put:
			switch (_iobj) {
			case Obj::LongPipe:
				print(msg(13, 145), name(kThe | kCapital, _dobj), name(kThe, Obj::LongPipe));
				return 1;
			case Obj::ElbowPipe28:
				print(msg(13, 145), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe28));
				return 1;
			case Obj::ElbowPipe34:
				print(msg(13, 145), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe34));
				return 1;
			case Obj::ElbowPipe55:
				print(msg(13, 145), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe55));
				return 1;
			case Obj::Strongbox:
				if (!_w.hasAttr(Obj::Strongbox, kAttrOpen))
					print(msg(13, 137));
				else if (!_w.isIn(Obj::JewelSack, kPlayer))
					print(msg(13, 144));
				else {
					print(msg(13, 138));
					_w.move(Obj::JewelSack, Obj::Strongbox, 1);
					_w.move(Obj::TPipe, Obj::Strongbox, 1);
				}
				return 1;
			default:
				return 0;
			}
		case Verb::LookAt:
			print(msg(13, 146));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(13, 143));
			switch (_iobj) {
			case Obj::LongPipe:
				print(msg(13, 145), name(kThe | kCapital, _dobj), name(kThe, Obj::LongPipe));
				return 1;
			case Obj::ElbowPipe28:
				print(msg(13, 145), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe28));
				return 1;
			case Obj::ElbowPipe34:
				print(msg(13, 145), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe34));
				return 1;
			case Obj::ElbowPipe55:
				print(msg(13, 145), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe55));
				return 1;
			case Obj::Strongbox:
				if (!_w.hasAttr(Obj::Strongbox, kAttrOpen))
					print(msg(13, 137));
				else if (!_w.isIn(Obj::JewelSack, kPlayer))
					print(msg(13, 144));
				else {
					print(msg(13, 138));
					_w.move(Obj::JewelSack, Obj::Strongbox, 1);
					_w.move(Obj::TPipe, Obj::Strongbox, 1);
				}
				return 1;
			default:
				return 0;
			}
		default:
			return 0;
		}
	}
	return 0;
}

// objh_084 0x2D05E: 87:Wizard Quarters
int Logic::object084(int phase) {
	switch (phase) {
	case Phase::Look:
		print(msg(13, 149));
		break;
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_v.elvesDefeated)
			print(msg(13, 147), 0);
		else
			print(msg(13, 147), msg(13, 148));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		if (!_stage.isSoundPlaying(2558))
			_stage.playSound(2558, 0, 0);
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopSound(2558);
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x93F97, 5);
	case Phase::Redrawn:
		_stage.hideOverlays(0x93FD3, 4);
		break;
	}
	return 0;
}

// objh_085 0x2D139: 88:figurines
int Logic::object085(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj != Obj::WhiteShirt && _dobj != Obj::BlackShirt) {
				print(msg(13, 150), name(kThe, _dobj), name(kSubject | kCapital, _dobj), name(kVerb, _dobj, text(0x812E7 /* fall */)));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(13, 154));
			return 1;
		case Verb::LookAt:
			print(msg(13, 155));
			return 1;
		case Verb::CastIdentify:
			print(msg(13, 153));
			return 1;
		case Verb::CastHeat:
			speak(1284);
			print(msg(13, 151));
			return 1;
		case Verb::CastCold:
			print(msg(13, 152));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_086 0x2D23D: 89:wine jug
int Logic::object086(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Cork)
				print(msg(13, 156));
			else
				print(msg(13, 157), name(kThe | kCapital, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::WineJug, Obj::Bench))
				return 0;
			print(msg(13, 162));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::WineJug, Obj::Bench))
				print(msg(13, 164));
			else
				print(msg(13, 163));
			return 1;
		case Verb::CastHeat:
			print(msg(13, 158));
			return 1;
		case Verb::CastCold:
			print(msg(13, 159));
			return 1;
		case Verb::Drink:
			if (!_w.isIn(Obj::WineJug, kPlayer))
				print(msg(13, 160));
			else
				print(msg(13, 161));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_087 0x2D351: 90:ship wizard
int Logic::object087(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			print(msg(13, 165));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Wake:
			printChar(11);
			speak(1385);
			_stage.stopSound(2558);
			showWindow(msg(13, 170));
			gameOver();
			return 1;
		case Verb::LookAt:
			print(msg(13, 171));
			return 1;
		case Verb::CastIdentify:
			print(msg(13, 169));
			return 1;
		case Verb::CastHeat:
			print(msg(13, 167));
			return 1;
		case Verb::CastCold:
			print(msg(13, 168));
			return 1;
		case Verb::CastSwap:
			print(msg(13, 166));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_088 0x2D425: 91:furniture
int Logic::object088(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			switch (_v.currentRoom) {
			case Obj::WizardQuarters:
				print(msg(13, 173), name(kThe, _dobj));
				return 1;
			case Obj::Foyer:
				print(msg(13, 172), name(kThe, _dobj));
				return 1;
			case Obj::Study:
				print(msg(13, 174), name(kThe, _dobj));
				return 1;
			default:
				return 0;
			}
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(13, 175));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom < Obj::Foyer) {
				if (_v.currentRoom == Obj::WizardQuarters)
					print(msg(13, 176));
				else
					print(msg(13, 178));
			} else if (_v.currentRoom > Obj::Foyer && _v.currentRoom != Obj::Study)
				print(msg(13, 178));
			else
				print(msg(13, 177));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_089 0x2D52E: 92:wizard stuff
int Logic::object089(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(13, 179), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(13, 180));
			return 1;
		case Verb::LookAt:
			print(msg(13, 181));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_06 0x2D5A3: 77:Storage Room e
int Logic::exit06(bool going) {
	if (!going)
		return Obj::Galley;
	if (_v.storeroomRevealed && !_v.elvesDefeated) {
		print("\v");
		speak(1384);
		showWindow(msg(13, 182));
		gameOver();
		return Obj::None;
	}
	return Obj::Galley;
}

// exit_fn_03 0x2D5F1: 66:Ship Deck up
int Logic::exit03(bool going) {
	if (!going)
		return Obj::WizardQuarters;
	if (!_v.elvesDefeated) {
		if (!_s.eventPending(3))
			return Obj::WizardQuarters;
		print("\v");
		showWindow(msg(13, 184));
		gameOver();
		return Obj::None;
	}
	print(msg(13, 183));
	return Obj::None;
}

// exit_fn_04 0x2D642: 66:Ship Deck n
int Logic::exit04(bool) {
	if (!_v.shipAtCity)
		return Obj::None;
	return Obj::Plaza;
}

// exit_fn_02 0x2D654: 66:Ship Deck s
int Logic::exit02(bool going) {
	if (!going) {
		if (!_v.shipAtCity)
			return Obj::Dock;
		return Obj::None;
	}
	if (!_v.shipAtCity) {
		if (!_s.eventPending(3)) {
			if (!_v.alarmActive) {
				print(msg(13, 187));
				return Obj::None;
			}
			print(msg(13, 186));
			return Obj::Dock;
		}
		print("\v");
		showWindow(msg(13, 185));
		gameOver();
		return Obj::None;
	}
	return Obj::None;
}

// exit_fn_05 0x2D6C1: 71:Galley w
int Logic::exit05(bool going) {
	if (!going) {
		if (!_v.storeroomRevealed)
			return Obj::None;
		return Obj::StorageRoom;
	}
	if (!_v.storeroomRevealed) {
		print(msg(13, 189));
		return Obj::None;
	}
	if (!_w.hasAttr(Obj::StorageRoom, kAttrMentioned))
		print(msg(13, 188));
	return Obj::StorageRoom;
}

// event_03 0x2D70D: timed event 3
int Logic::event03() {
	if (_v.currentRoom == Obj::ShipDeck) {
		print("\v");
		showWindow(msg(13, 190));
		gameOver();
		return 1;
	}
	if (_v.currentRoom == Obj::Galley) {
		print("\v");
		speak(1242);
		showWindow(msg(13, 191));
	}
	_v.storeroomRevealed = 1;
	setEvent(4, 1);
	return 0;
}

// event_04 0x2D785: timed event 4
int Logic::event04() {
	if (_v.currentRoom == Obj::Galley) {
		print("\v");
		showWindow(msg(13, 192));
		gameOver();
	} else {
		print("\v");
		showWindow(msg(13, 193));
		addScore(5, false, false);
		setEvent(38, 30);
	}
	return 1;
}

// event_38 0x2D7EB: timed event 38
int Logic::event38() {
	printChar(11);
	showWindow(msg(13, 194));
	gameOver();
	return 1;
}

} // namespace DGate
