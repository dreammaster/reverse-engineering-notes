#include "dgate/logic/logic.h"

namespace DGate {

// objh_147 0x321A9: 152:Plaza
int Logic::object147(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_v.hughBanished) {
			print(msg(16, 8));
			if (_w.isIn(Obj::StreetRat, Obj::Plaza)) {
				if (!_w.isIn(Obj::Doll, Obj::Plaza)) {
					if (_w.isIn(Obj::Doll, Obj::Alley178))
						print(msg(16, 10));
				} else
					print(msg(16, 9));
			}
		}
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		if (!_w.isIn(Obj::Doll, Obj::Plaza) && !_w.isIn(Obj::Doll, Obj::Alley178) && !_w.isIn(Obj::StreetRat, Obj::Net) && !_v.ratLairOpen)
			_w.move(Obj::StreetRat, Obj::Plaza, 0);
		break;
	case Phase::Described:
		if (!_w.isIn(Obj::Doll, Obj::Plaza)) {
			if (!_w.isIn(Obj::Doll, Obj::Alley178) && !_w.isIn(Obj::StreetRat, Obj::Net) && !_v.ratLairOpen) {
				print(msg(16, 0));
				_v.streetRatLostDoll = 1;
				_w.move(Obj::StreetRat, Obj::None, 0);
				_stage.animate(0);
			} else if (_v.hughBanished) {
				printChar(11);
				speak(1455);
				showWindow(msg(16, 1));
				_x.noRoomText = 1;
				goToRoom(Obj::ShipDeck);
				printChar(11);
				_stage.redraw(32);
				showWindow(msg(16, 2));
				_v.shipAtCity = 0;
				_stage.choosePlace(1, 4, 0);
				speak(1456);
				showWindow(msg(16, 3));
				_w.move(Obj::Lockpick, Obj::None, 0);
				_w.move(Obj::Prybar, Obj::None, 0);
				_w.clearAttr(Obj::Necklace, kAttrOwn);
				if (_w.isIn(Obj::Necklace, kPlayer))
					_w.setAttr(Obj::Necklace, kAttrOwn);
				_w.move(Obj::Necklace, Obj::None, 0);
				if (_w.isIn(Obj::Treasure150, kPlayer))
					_w.setAttr(Obj::Treasure150, kAttrOwn);
				_w.move(Obj::Treasure150, Obj::None, 0);
				_x.noRoomText = 1;
				goToRoom(Obj::Dock);
				if (!_w.hasAttr(Obj::Necklace, kAttrOwn)) {
					if (!_w.hasAttr(Obj::Treasure150, kAttrOwn))
						showWindow(msg(16, 7));
					else
						showWindow(msg(16, 6));
				} else if (!_w.hasAttr(Obj::Treasure150, kAttrOwn))
					showWindow(msg(16, 5));
				else
					showWindow(msg(16, 4));
				_v.shipDeparted = 1;
			}
		} else
			setEvent(5, 1);
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.plazaLoaded = 0;
		_stage.stopSound(2512);
		break;
	case Phase::DrawRoom:
		if (_x.plazaLoaded == 0) {
			_stage.selectPictureWindow(1);
			_stage.stopAnimations();
			_stage.unloadPictures();
			if (!_w.isIn(Obj::Doll, Obj::Plaza))
				_x.plazaSlot = -1;
			else {
				_x.plazaSlot = _stage.loadAnimation(pic(53, 0), 66, 0, 0);
				_stage.setAnimationCallback(_x.plazaSlot, 0x32134);
			}
			_stage.setAnimationCallback(_stage.loadAnimation(pic(53, 160), 37, 0, 0), 0x3218F);
			_x.plazaLoaded = 1;
			_x.plazaRoundDone = 0;
		}
		return _stage.drawOverlays(0x944DA, 4);
	case Phase::Redrawn:
		_stage.hideOverlays(0x9450A, 4);
		break;
	}
	return 0;
}

// objh_175 0x325C8: 181:street rat
int Logic::object175(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_v.currentRoom == Obj::Plaza) {
				speak(1457);
				print(msg(16, 11));
				return 1;
			}
			if (_v.currentRoom == Obj::Alley178 && _s.eventPending(6)) {
				print(msg(16, 12));
				return 1;
			}
			if (_dobj < Obj::Money) {
				switch (_dobj) {
				case Obj::JewelSack:
					speak(1458);
					print(msg(16, 13));
					break;
				case Obj::Amulet:
					speak(1459);
					print(msg(16, 14));
					break;
				default:
					speak(1462);
					print(msg(16, 18));
					break;
				}
				return 1;
			}
			if (_dobj <= Obj::Money)
				return 0;
			switch (_dobj) {
			case Obj::Doll:
				speak(1460);
				print(msg(16, 16));
				break;
			case Obj::Prybar:
				print(msg(16, 15));
				break;
			case Obj::Lockpick:
			case Obj::Paper:
				speak(1461);
				print(msg(16, 17));
				break;
			default:
				speak(1462);
				print(msg(16, 18));
				break;
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_w.isIn(Obj::StreetRat, Obj::Plaza)) {
				if (!_w.isIn(Obj::StreetRat, Obj::Net))
					print(msg(16, 33));
				else
					print(msg(16, 32));
			} else
				print(!_v.streetRatLostDoll ? msg(16, 31) : msg(16, 30));
			return 1;
		case Verb::TalkTo:
			if (_v.currentRoom == Obj::Plaza) {
				if (!_w.isIn(Obj::Doll, Obj::Plaza))
					converse(182, pic(82, 49));
				else {
					speak(1452);
					print(msg(16, 19));
				}
			} else if (_v.currentRoom == Obj::Alley178) {
				if (!_w.isIn(kPlayer, Obj::Net))
					converse(183, pic(82, 118));
				else {
					speak(1453);
					print(msg(16, 20));
				}
			} else if (!_v.jewelsSold) {
				if (!_v.streetRatMet) {
					converse(195, pic(82, 0));
					_v.streetRatMet = 1;
				} else if (!_v.streetRatDealMade)
					converse(210, pic(82, 0));
				else
					converse(211, pic(82, 0));
			} else if (!_w.isIn(Obj::Money, kPlayer))
				converse(222, pic(82, 0));
			else {
				converse(219, pic(82, 0));
				_w.move(Obj::Money, Obj::None, 0);
				_w.move(Obj::StreetRat, Obj::None, 0);
				setDialogFlag(32815, 4, false);
				setDialogFlag(32818, 4, false);
				setEvent(7, 5);
			}
			return 1;
		case Verb::CastHeat:
			if (_v.currentRoom == Obj::Plaza) {
				if (!_v.streetRatLostDoll)
					print(msg(16, 22));
				else
					print(msg(16, 21));
			} else {
				speak(1463);
				print(msg(16, 23));
			}
			return 1;
		case Verb::CastCold:
			if (_v.currentRoom == Obj::Plaza) {
				if (!_v.streetRatLostDoll)
					print(msg(16, 25));
				else
					print(msg(16, 24));
			} else {
				speak(1464);
				print(msg(16, 26));
			}
			return 1;
		case Verb::CastSwap:
			if (_v.currentRoom == Obj::Alley178 && _w.isIn(kPlayer, Obj::Net)) {
				print("\v");
				showWindow(msg(16, 27));
				removeEvent(6);
				_w.move(kPlayer, Obj::Alley178, 0);
				_w.move(Obj::StreetRat, Obj::Net, 1);
				_stage.redraw(64);
				_stage.waitForInput(0);
				converse(184, pic(82, 118));
				_w.setDefaultVerb(Obj::Net, Verb::Take);
				addScore(20, false, false);
			} else if (!_w.isIn(Obj::StreetRat, Obj::Plaza)) {
				speak(1465);
				print(msg(16, 29));
			} else
				print(msg(16, 28));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_173 0x32A85: 179:doll
int Logic::object173(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Transfer:
			print(msg(16, 34), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.currentRoom == Obj::Plaza) {
				print(msg(16, 42));
				return 1;
			}
			return 0;
		case Verb::LookAt:
			if (!_w.isIn(Obj::Doll, kPlayer))
				print(msg(16, 44));
			else {
				print(msg(16, 43));
				if (!_w.hasAttr(Obj::Doll, kAttrOwn)) {
					_w.setAttr(Obj::Doll, kAttrOwn);
					print(msg(16, 36));
					learnSpell(Verb::CastMotion);
				}
			}
			return 1;
		case Verb::Give:
			if (_iobj == Obj::ElfChild) {
				_stage.removeAnimation(_x.streetRatSlot);
				printChar(11);
				showWindow(msg(16, 40));
				speak(1279);
				showWindow(msg(16, 41));
				_w.move(Obj::Doll, Obj::None, 0);
				_w.move(Obj::BrokenDoll, Obj::None, 0);
				_w.move(Obj::ElfChild, Obj::Clearing202, 0);
				addScore(5, false, false);
				return 1;
			}
			return 0;
		case Verb::CastIdentify:
			print(msg(16, 35));
			if (!_w.hasAttr(Obj::Doll, kAttrOwn)) {
				_w.setAttr(Obj::Doll, kAttrOwn);
				print(msg(16, 36));
				learnSpell(Verb::CastMotion);
			}
			return 1;
		case Verb::CastMotion:
			print(msg(16, 39));
			return 1;
		case Verb::Drop:
			if (_v.currentRoom == Obj::Kitchen)
				print(msg(16, 37), msg(16, 38));
			else
				print(msg(16, 37), 0);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_148 0x32CBD: 153:alley
int Logic::object148(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(16, 45));
			return 1;
		case Verb::Enter:
			goDirection(7);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_184 0x32CF9: 190:statue
int Logic::object184(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 46), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 48));
			return 1;
		case Verb::LookAt:
			print(msg(16, 49));
			return 1;
		case Verb::CastMotion:
			print(msg(16, 47));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_183 0x32D7D: 189:window
int Logic::object183(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 50), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 51));
			return 1;
		case Verb::LookAt:
			print(msg(16, 57));
			return 1;
		case Verb::Open:
			print(msg(16, 55));
			return 1;
		case Verb::Close:
			print(msg(16, 54));
			return 1;
		case Verb::Enter:
			print(msg(16, 56));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(16, 52));
			return 1;
		case Verb::Break:
			print(msg(16, 53));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_182 0x32E39: 188:Skurvash
int Logic::object182(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 58), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 59));
			return 1;
		case Verb::LookAt:
			print(msg(16, 60));
			return 1;
		case Verb::GoTo:
			goDirection(1);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_149 0x32EC3: 154:brotherhood tower
int Logic::object149(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 61), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 62));
			return 1;
		case Verb::LookAt:
			print(msg(16, 64));
			return 1;
		case Verb::Open:
		case Verb::Enter:
			print(msg(16, 63));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_150 0x32F4D: 155:tavern
int Logic::object150(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 65), name(kThe | kCapital, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 66));
			return 1;
		case Verb::LookAt:
			print(msg(16, 67));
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

// objh_151 0x32FF2: 156:sign
int Logic::object151(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 68), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 69));
			return 1;
		case Verb::LookAt:
		case Verb::Read:
			print(msg(16, 72));
			return 1;
		case Verb::CastHeat:
			print(msg(16, 70));
			return 1;
		case Verb::CastCold:
			print(msg(16, 71));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_152 0x3308F: 157:buildings
int Logic::object152(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 73), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 74));
			return 1;
		case Verb::LookAt:
			print(msg(16, 75));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_153 0x33132: 158:Outside House
int Logic::object153(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(16, 76));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x9453A, 3);
	case Phase::Redrawn:
		_stage.hideOverlays(0x9455E, 6);
		break;
	}
	return 0;
}

// objh_154 0x3318B: 159:door
int Logic::object154(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Prybar) {
				const int done = run(Verb::Break, Obj::Door159, Obj::Prybar);
				return done;
			}
			if (_dobj == Obj::Lockpick) {
				const int done = run(Verb::Put, Obj::Lockpick, Obj::Lock160);
				return done;
			}
			if (!_v.houseDoorUnlocked)
				print(msg(16, 78), name(kThe, _dobj));
			else
				print(msg(16, 77), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 79));
			return 1;
		case Verb::LookAt:
			if (!_v.houseDoorUnlocked)
				print(msg(16, 86));
			else
				print(msg(16, 85));
			return 1;
		case Verb::Open:
			if (!_v.houseDoorUnlocked)
				print(msg(16, 84));
			else if (_v.currentRoom == Obj::OutsideHouse)
				goDirection(3);
			else
				goDirection(7);
			return 1;
		case Verb::Close:
			if (!_v.houseDoorUnlocked)
				print(msg(16, 83));
			else
				print(msg(16, 82));
			return 1;
		case Verb::Break:
			if (!_v.houseDoorUnlocked)
				print(msg(16, 81));
			else
				print(msg(16, 80));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_155 0x33309: 160:lock
int Logic::object155(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Lockpick)
				return 0;
			return run(Verb::Unlock, Obj::Lock160, _dobj);
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 87));
			return 1;
		case Verb::LookAt:
			print(msg(16, 93));
			return 1;
		case Verb::Open:
			return run(Verb::Open, Obj::Door159, _iobj);
		case Verb::Close:
			return run(Verb::Close, Obj::Door159, _iobj);
		case Verb::CastIdentify:
			print(msg(16, 91));
			return 1;
		case Verb::CastHeat:
			if (!_v.houseDoorUnlocked) {
				print(msg(16, 89));
				return 1;
			}
			return 0;
		case Verb::CastCold:
			if (!_v.houseDoorUnlocked) {
				print(msg(16, 90));
				return 1;
			}
			return 0;
		case Verb::Break:
			print(msg(16, 88));
			return 1;
		case Verb::Unlock:
			if (_iobj == Obj::Lockpick)
				return run(Verb::Put, Obj::Lockpick, Obj::Lock160);
			print(msg(16, 92), name(kThe | kCapital | kVerb, _iobj, text(0x80652 /* are */)));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_156 0x33461: 161:house
int Logic::object156(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 94), name(kThe | kCapital, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 95));
			return 1;
		case Verb::LookAt:
			print(msg(16, 96));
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

// objh_157 0x3356A: 162:Merchant House
int Logic::object157(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(16, 97));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		_w.removeVerb(Obj::Portrait, Verb::Enter);
		if (_s.eventPending(8))
			_w.addVerb(Obj::Portrait, Verb::Enter);
		break;
	case Phase::Leaving:
		if (_direction == 1)
			return run(Verb::Enter, Obj::Portrait, Obj::None);
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x945A6, 6);
	case Phase::Redrawn:
		_stage.hideOverlays(0x945EE, 6);
		break;
	}
	return 0;
}

// objh_158 0x3362F: 163:fireplace
int Logic::object158(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 98), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 99));
			return 1;
		case Verb::LookAt:
			print(msg(16, 102));
			return 1;
		case Verb::CastHeat:
			print(msg(16, 100));
			return 1;
		case Verb::CastCold:
			print(msg(16, 101));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_159 0x336C2: 164:clock
int Logic::object159(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 103));
			return 1;
		case Verb::LookAt:
			print(msg(16, 104));
			if (!_w.isIn(Obj::HiddenCompartment, _v.currentRoom)) {
				printChar(11);
				_stage.waitForInput(0);
				if (_stage.clockPuzzle() == 0)
					print(msg(16, 106));
				else {
					print(msg(16, 105));
					_stage.showPictures(-1, pic(56, 218), 9);
					addScore(15, true, false);
					_w.move(Obj::HiddenCompartment, _v.currentRoom, 0);
					_w.move(Obj::Journal169, Obj::HiddenCompartment, 1);
				}
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_162 0x337B6: 167:amulet
int Logic::object162(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(16, 117));
			return 1;
		case Verb::Give:
			if (_iobj == Obj::Hugh) {
				_w.move(Obj::Amulet, Obj::None, 0);
				speak(1329);
				showWindow(msg(16, 109));
				_x.noRoomText = 1;
				goToRoom(Obj::Plaza);
				showWindow(msg(16, 110));
				_x.noRoomText = 1;
				goToRoom(Obj::HandHall);
				_stage.waitForInput(1000);
				speak(1330);
				showWindow(msg(16, 111));
				_x.noRoomText = 1;
				goToRoom(Obj::InitiateRoom);
				_stage.waitForInput(1000);
				speak(1331);
				showWindow(msg(16, 112));
				addScore(10, false, false);
				take(Obj::Salve);
				setEvent(37, 80);
				return 1;
			}
			return 0;
		case Verb::Remove:
			if (!_w.isIn(Obj::Amulet, kPlayer, 1))
				print(msg(16, 113));
			else {
				_w.move(Obj::Amulet, kPlayer, 0);
				print(msg(16, 114));
			}
			return 1;
		case Verb::Wear:
			if (!_w.isIn(Obj::Amulet, kPlayer, 1)) {
				_w.move(Obj::Amulet, kPlayer, 1);
				print(msg(16, 116));
			} else
				print(msg(16, 115));
			return 1;
		case Verb::CastIdentify:
			print(msg(16, 108));
			return 1;
		case Verb::CastHeat:
			if (!_w.isIn(Obj::Amulet, kPlayer, 1))
				return 0;
			print(msg(16, 107));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_160 0x339A7: 165:poetry book
int Logic::object160(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(_w.isIn(Obj::PoetryBook, kPlayer) ? msg(16, 122) : msg(16, 121));
			return 1;
		case Verb::Open:
		case Verb::Read:
			if (!_w.isIn(Obj::PoetryBook, kPlayer))
				print(msg(16, 120));
			else {
				_stage.readBook(2, -1);
				print(msg(16, 119));
			}
			return 1;
		case Verb::Close:
			print(msg(16, 118));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_161 0x33A4A: 166:portrait
int Logic::object161(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 123), name(kThe, _dobj));
			if (!_w.hasAttr(Obj::Portrait, kAttrOwn))
				print(msg(16, 125), name(kThe, _dobj));
			else
				print(msg(16, 124), name(kThe | kCapital | kVerb, _dobj, text(0x813A2 /* pass */)), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 126));
			return 1;
		case Verb::LookAt:
			if (!_w.hasAttr(Obj::Portrait, kAttrOwn)) {
				if (!_v.portraitAmuletTaken)
					print(msg(16, 135), msg(16, 136));
				else
					print(msg(16, 135), 0);
			} else
				print(msg(16, 134));
			return 1;
		case Verb::Open:
			print(msg(16, 127));
			return 1;
		case Verb::Enter:
			if (!_v.portraitAmuletTaken) {
				print(msg(16, 132));
				_x.amuletWasTaken = _v.portraitAmuletTaken;
				_stage.waitForInput(0);
				converse(232, pic(82, 221));
				setDialogFlag(32805, 4, true);
				if (!_v.portraitAmuletTaken) {
					if (!_x.amuletWasTaken)
						_stage.playSound(2535, 1, 0);
				} else
					take(Obj::Amulet);
				setDialogFlag(32823, 5, true);
				_w.clearAttr(Obj::Portrait, kAttrOwn);
				_w.removeVerb(Obj::Portrait, Verb::Enter);
				removeEvent(8);
				print(msg(16, 133));
				if (_v.portraitAmuletTaken)
					addScore(15, true, false);
			} else
				print(msg(16, 131));
			return 1;
		case Verb::CastIdentify:
			if (!_w.hasAttr(Obj::Portrait, kAttrOwn))
				return 0;
			print(msg(16, 128));
			return 1;
		case Verb::CastCreateRealityPocket:
			if (!_w.hasAttr(Obj::Portrait, kAttrOwn)) {
				_stage.playSound(2505, 1, 0);
				if (!_v.portraitAmuletTaken) {
					_stage.showPictures(-1, pic(56, 193), 25);
					showWindow(msg(16, 130));
				} else
					showWindow(msg(16, 130));
				_w.setAttr(Obj::Portrait, kAttrOwn);
				_w.addVerb(Obj::Portrait, Verb::Enter);
				setEvent(8, 15);
			} else
				print(msg(16, 129));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_163 0x33D50: 168:hidden compartment
int Logic::object163(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			switch (_dobj) {
			case Obj::Parchment15:
				print(msg(16, 137), name(kThe, Obj::Parchment15), name(kObject, Obj::Parchment15));
				break;
			case Obj::Cork:
				print(msg(16, 137), name(kThe, Obj::Cork), name(kObject, Obj::Cork));
				break;
			case Obj::Book109:
				print(msg(16, 137), name(kThe, Obj::Book109), name(kObject, Obj::Book109));
				break;
			case Obj::PoetryBook:
				print(msg(16, 137), name(kThe, Obj::PoetryBook), name(kObject, Obj::PoetryBook));
				break;
			case Obj::Journal169:
				print(msg(16, 137), name(kThe, Obj::Journal169), name(kObject, Obj::Journal169));
				break;
			case Obj::Doll:
				print(msg(16, 137), name(kThe, Obj::Doll), name(kObject, Obj::Doll));
				break;
			case Obj::Paper:
				print(msg(16, 137), name(kThe, Obj::Paper), name(kObject, Obj::Paper));
				break;
			default:
				print(msg(16, 138), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
				break;
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_w.isIn(Obj::Journal169, Obj::HiddenCompartment))
				print(msg(16, 141), 0);
			else
				print(msg(16, 141), msg(16, 142));
			return 1;
		case Verb::Open:
			print(msg(16, 140));
			return 1;
		case Verb::Close:
			print(msg(16, 139));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_164 0x33E75: 169:journal, 170:journal
int Logic::object164(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj == Obj::HiddenCompartment) {
				print(msg(16, 143));
				_w.move(Obj::Journal169, Obj::HiddenCompartment, 1);
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(16, 145));
			return 1;
		case Verb::Open:
		case Verb::Read:
			if (!_w.isIn(_dobj, kPlayer))
				print(msg(16, 144), name(kThe, _dobj));
			else {
				_stage.readBook(1, -1);
				print(msg(16, 119));
				setDialogFlag(32806, 4, true);
				_w.setAttr(Obj::Journal169, kAttrOwn);
			}
			return 1;
		case Verb::Close:
			print(msg(16, 118));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_165 0x33F89: 171:Tavern
int Logic::object165(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(16, 146));
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.tavernLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (_x.tavernLoaded == 0) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			_stage.loadAnimation(pic(57, 143), 6, 0, 0);
			_stage.loadAnimation(pic(57, 149), 4, 0, 0);
			_stage.loadAnimation(pic(57, 165), 12, 0, 0);
			_stage.loadAnimation(pic(57, 153), 12, 0, 0);
			_x.tavernLoaded = 1;
		}
		break;
	case Phase::Redrawn:
		_stage.hideOverlays(0x9463A, 1);
		break;
	}
	return 0;
}

// objh_166 0x34078: 172:bar
int Logic::object166(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Money) {
				const int done = run(Verb::Give, Obj::Money, Obj::Bartender);
				return done;
			}
			if (_dobj == Obj::JewelSack) {
				const int done = run(Verb::Give, Obj::JewelSack, Obj::Bartender);
				return done;
			}
			speak(1221);
			print(msg(16, 147), name(kThe, _dobj), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			speak(1222);
			print(msg(16, 148));
			return 1;
		case Verb::LookAt:
			print(msg(16, 149));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_167 0x34162: 173:bartender
int Logic::object167(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			switch (_dobj) {
			case Obj::JewelSack:
				return 0;
			case Obj::Amulet:
				speak(1223);
				print(msg(16, 150));
				return 1;
			case Obj::Money:
				return run(Verb::TalkTo, Obj::Bartender, Obj::None);
			default:
				speak(1224);
				print(msg(16, 151), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj));
				return 1;
			}
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(16, 156));
			return 1;
		case Verb::TalkTo:
			if (_w.isIn(Obj::JewelSack, kPlayer))
				setDialogFlag(32812, 6, true);
			setDialogFlag(32812, 0, true);
			setDialogFlag(32812, 2, true);
			setDialogFlag(32812, 1, false);
			setDialogFlag(32812, 3, false);
			converse(259, pic(82, 175));
			if (!_v.bartenderDrinkBought) {
				if (_w.hasAttr(Obj::Tavern171, kAttrOwn)) {
					setDialogFlag(32815, 4, true);
					setDialogFlag(32818, 4, true);
					_v.jewelsSold = 1;
					_w.clearAttr(Obj::Tavern171, kAttrOwn);
					addScore(10, false, true);
					take(Obj::Money);
					showWindow(msg(16, 155));
					converse(289, pic(83, 0));
					_w.move(Obj::JewelSack, Obj::None, 0);
				}
			} else {
				_stage.playSound(2545, 1, 0);
				gameOver();
			}
			return 1;
		case Verb::CastHeat:
			print(msg(16, 153));
			return 1;
		case Verb::CastCold:
			speak(1225);
			print(msg(16, 154));
			return 1;
		case Verb::CastSwap:
			print(msg(16, 152));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_168 0x343F6: 174:Hugh
int Logic::object168(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj < Obj::Amulet) {
				if (_dobj == Obj::JewelSack) {
					speak(1333);
					print(msg(16, 158));
				} else if (!_s.eventPending(9)) {
					if (!_v.jewelsSold) {
						speak(1336);
						print(msg(16, 161));
					} else {
						speak(1335);
						print(msg(16, 160), name(kThe, _dobj));
					}
				} else {
					speak(1334);
					print(msg(16, 159));
				}
				return 1;
			}
			if (_dobj <= Obj::Amulet)
				return 0;
			if (_dobj == Obj::Journal169) {
				speak(1332);
				print(msg(16, 157));
			} else if (!_s.eventPending(9)) {
				if (!_v.jewelsSold) {
					speak(1336);
					print(msg(16, 161));
				} else {
					speak(1335);
					print(msg(16, 160), name(kThe, _dobj));
				}
			} else {
				speak(1334);
				print(msg(16, 159));
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_s.eventPending(9))
				print(msg(16, 171));
			else
				print(msg(16, 170));
			return 1;
		case Verb::TalkTo:
			if (!_s.eventPending(9)) {
				if (!_v.jewelsSold) {
					converse((_w.hasAttr(Obj::Hugh, kAttrOwn)) + 287, pic(83, 0));
					_w.setAttr(Obj::Hugh, kAttrOwn);
					return 1;
				}
				converse(304, pic(83, 0));
				if (!_v.hughOfferedAmulet)
					return 1;
				return run(Verb::Give, Obj::Amulet, Obj::Hugh);
			}
			speak(1338);
			print(msg(16, 169));
			return 1;
		case Verb::CastIdentify:
			print(msg(16, 166));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			if (_v.currentRoom == Obj::TreasureRoom) {
				speak(1337);
				print(msg(16, 164));
			} else
				print(msg(16, 165));
			return 1;
		case Verb::CastSwap:
			if (_v.currentRoom == Obj::TreasureRoom)
				print(msg(16, 162));
			else
				print(msg(16, 163));
			return 1;
		case Verb::Cut:
		case Verb::Attack:
			if (!_w.isIn(Obj::Amulet, kPlayer, 1))
				showWindow(msg(16, 167));
			else
				showWindow(msg(16, 168));
			gameOver();
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_171 0x346A4: 177:toughs
int Logic::object171(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			speak(1315);
			print(msg(16, 172));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(16, 177));
			return 1;
		case Verb::TalkTo:
			print(msg(16, 176));
			return 1;
		case Verb::CastHeat:
			print(msg(16, 174));
			return 1;
		case Verb::CastCold:
			print(msg(16, 173));
			return 1;
		case Verb::CastSwap:
			print(msg(16, 175));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_169 0x3473B: 175:tables
int Logic::object169(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Amulet)
				return run(Verb::Give, Obj::Amulet, Obj::Hugh);
			print(msg(16, 178), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj), name(kObject, _dobj), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 179));
			return 1;
		case Verb::LookAt:
			print(msg(16, 180));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_170 0x34836: 176:money
int Logic::object170(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(16, 182));
			return 1;
		case Verb::Give:
			if (_iobj == Obj::StreetRat) {
				converse((_v.streetRatDealMade) + 230, pic(82, 0));
				_v.streetRatDealMade = 1;
				addScore(10, false, false);
				_w.move(Obj::Money, Obj::None, 0);
				_w.move(Obj::StreetRat, Obj::None, 0);
				setDialogFlag(32815, 4, false);
				setDialogFlag(32818, 4, false);
				setEvent(7, 10);
				return 1;
			}
			if (_iobj == Obj::Bartender)
				return run(Verb::TalkTo, Obj::Bartender, Obj::None);
			return 0;
		case Verb::CastCold:
			print(msg(16, 181));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_172 0x34993: 178:Alley
int Logic::object172(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(16, 185));
		break;
	case Phase::Described:
		if (_v.streetRatLostDoll && !_v.ratLairOpen && !_w.isIn(Obj::StreetRat, Obj::Net)) {
			if (!_v.streetRatRobbedYou) {
				_stage.waitForInput(0);
				_stage.playSound(2536, 1, 0);
				showWindow(msg(16, 183));
				take(Obj::Doll);
				_w.addVerb(Obj::Doll, Verb::Drop);
			} else {
				_stage.playSound(2536, 1, 0);
				showWindow(msg(16, 184));
			}
			_w.move(Obj::Net, Obj::Alley178, 0);
			_w.move(kPlayer, Obj::Net, 1);
			_w.move(Obj::StreetRat, Obj::Alley178, 0);
			setEvent(6, 1);
			_stage.redraw(64);
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94646, 3);
	case Phase::Redrawn:
		if (!_s.eventPending(6))
			_stage.hideOverlays(0x9466A, 5);
		else
			_stage.hideOverlays(0x946A6, 2);
		break;
	}
	return 0;
}

// objh_174 0x34B11: 180:net
int Logic::object174(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Open:
		case Verb::Push:
		case Verb::Pull:
			if (!_w.isIn(Obj::StreetRat, Obj::Net)) {
				print(msg(16, 191));
				return 1;
			}
			print("\v");
			showWindow(_v.streetRatRobbedYou ? msg(16, 189) : msg(16, 190));
			_w.move(Obj::StreetRat, Obj::RatLair);
			_w.move(Obj::Net, Obj::None);
			_v.ratLairOpen = 1;
			for (int i = _v.stashedInventory; i;) {
				const int next = _w.next(i);
				take(i);
				i = next;
			}
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::StreetRat, Obj::Net)) {
				if (!_w.isIn(kPlayer, Obj::Net))
					print(msg(16, 192), 0, 0);
				else
					print(msg(16, 192), msg(16, 193), 0);
			} else if (!_w.isIn(kPlayer, Obj::Net))
				print(msg(16, 192), 0, msg(16, 194));
			else
				print(msg(16, 192), msg(16, 193), msg(16, 194));
			return 1;
		case Verb::Close:
			print(msg(16, 188));
			return 1;
		case Verb::Cut:
			if (!_w.isIn(Obj::StreetRat, Obj::Net))
				print(msg(16, 187));
			else {
				speak(1466);
				print(msg(16, 186));
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_176 0x34C9E: 182:Rat Lair
int Logic::object176(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(16, 195));
		break;
	case Phase::Described:
		if (_v.streetRatReportDue) {
			converse(221, pic(82, 0));
			setDialogFlag(32804, 4, false);
			setDialogFlag(32804, 5, true);
			_w.clearVerbs(Obj::Lockpick);
			take(Obj::Lockpick);
			take(Obj::Paper);
			_v.streetRatReportDue = 0;
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x946BE, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x946D6, 2);
		break;
	}
	return 0;
}

// objh_177 0x34D85: 183:trash
int Logic::object177(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 196), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 197));
			return 1;
		case Verb::LookAt:
			print(msg(16, 198));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_178 0x34DFA: 184:junk
int Logic::object178(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(16, 199), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 200));
			return 1;
		case Verb::LookAt:
			print(msg(16, 201));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_179 0x34E83: 185:prybar
int Logic::object179(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(16, 202));
			take(Obj::Prybar);
			return 1;
		case Verb::LookAt:
			print(msg(16, 203));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_180 0x34ECF: 186:lockpick
int Logic::object180(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Remove:
			if (!_w.isIn(Obj::Lockpick, Obj::Lock132) && !_w.isIn(Obj::Lockpick, Obj::Lock160))
				return 0;
			print(msg(16, 212));
			_w.clearVerbs(Obj::Lockpick);
			take(Obj::Lockpick);
			_v.towerLockStep = 0;
			_v.houseLockStep = 0;
			return 1;
		case Verb::Put:
			if (_iobj == Obj::Lock81) {
				print(msg(16, 213));
				return 1;
			}
			if (_iobj != Obj::Door131 && _iobj != Obj::Lock132) {
				if (_iobj != Obj::Door159 && _iobj != Obj::Lock160)
					return 0;
				if (!_w.isIn(Obj::Lockpick, Obj::Lock160)) {
					if (!_v.houseDoorUnlocked) {
						print(msg(16, 218), _v.houseLockExamined ? msg(16, 220) : msg(16, 219));
						_v.houseLockExamined = 1;
						_w.move(Obj::Lockpick, Obj::Lock160, 1);
						_v.houseLockStep = 0;
						_w.clearAttr(Obj::Lock160, kAttrOwn);
						_w.addVerb(Obj::Lockpick, Verb::Remove);
						_w.addVerb(Obj::Lockpick, Verb::Jiggle);
						_w.addVerb(Obj::Lockpick, Verb::Turn);
						_w.addVerb(Obj::Lockpick, Verb::Push);
					} else
						print(msg(16, 217));
				} else
					print(msg(16, 214));
				return 1;
			}
			if (!_w.isIn(Obj::Lockpick, Obj::Lock132)) {
				if (!_v.handHallDoorUnlocked) {
					print(msg(16, 216));
					_w.move(Obj::Lockpick, Obj::Lock132, 1);
					_v.houseLockStep = 0;
					_w.clearAttr(Obj::Lock132, kAttrOwn);
					_w.addVerb(Obj::Lockpick, Verb::Remove);
					_w.addVerb(Obj::Lockpick, Verb::Twist);
					_w.addVerb(Obj::Lockpick, Verb::Tilt);
					_w.addVerb(Obj::Lockpick, Verb::Shake);
					_w.addVerb(Obj::Lockpick, Verb::Pull);
				} else
					print(msg(16, 215));
			} else
				print(msg(16, 214));
			return 1;
		case Verb::LookAt:
			print(msg(16, 221));
			return 1;
		case Verb::CastIdentify:
			print(msg(16, 204));
			return 1;
		case Verb::Push:
		case Verb::Jiggle:
		case Verb::Turn:
			if (_v.currentRoom == Obj::OutsideHouse && movePick(Obj::Lock160, _v.houseLockStep, kHouseLockMoves)) {
				_w.setAttr(Obj::Door159, kAttrOpen);
				_v.houseDoorUnlocked = 1;
				take(Obj::Lockpick);
				_x.partyChanged = 1;
				_stage.redraw(Stage::kRoom);
				print(msg(16, 210));
				addScore(10, true, true);
				_stage.waitForInput(0);
				_w.clearVerbs(Obj::Lockpick);
				_v.houseLockStep = 0;
				return run(Verb::Open, Obj::Door159, Obj::None);
			}
			return 1;
		case Verb::Twist:
		case Verb::Tilt:
		case Verb::Shake:
		case Verb::Pull:
			if (_v.currentRoom == Obj::HandHall && movePick(Obj::Lock132, _v.towerLockStep, kTowerLockMoves)) {
				print(msg(16, 208));
				addScore(20, true, false);
				_v.handHallDoorUnlocked = 1;
				_w.clearVerbs(Obj::Lockpick);
				take(Obj::Lockpick);
				_v.towerLockStep = 0;
				_w.setDefaultVerb(Obj::Door131, Verb::Open);
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_181 0x3595F: 187:paper
int Logic::object181(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(16, 223));
			return 1;
		case Verb::Read:
			print(msg(16, 222));
			_stage.waitForInput(0);
			_stage.fullScreenPicture(pic(5, 25));
			_stage.waitForInput(0);
			_stage.redraw(Stage::kEverything);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_17 0x35A46: 178:Alley nw
int Logic::exit17(bool) {
	if (!_v.ratLairOpen)
		return Obj::None;
	return Obj::RatLair;
}

// exit_fn_18 0x35A59: 178:Alley w
int Logic::exit18(bool going) {
	if (!going)
		return Obj::Alley178;
	print(msg(16, 224));
	return Obj::None;
}

// exit_fn_15 0x35A74: 158:Outside House e
int Logic::exit15(bool going) {
	if (!going)
		return Obj::MerchantHouse;
	if (!_v.houseDoorUnlocked) {
		print(msg(16, 225));
		return Obj::None;
	}
	return Obj::MerchantHouse;
}

// exit_fn_16 0x35A8F: 162:Merchant House n
int Logic::exit16(bool going) {
	if (!going) {
		if (!_w.hasAttr(Obj::Portrait, kAttrOwn))
			return Obj::None;
		return Obj::MerchantHouse;
	}
	if (_w.hasAttr(Obj::Portrait, kAttrOwn))
		run(Verb::Enter, Obj::Portrait, Obj::None);
	return Obj::None;
}

// event_05 0x35B20: timed event 5
int Logic::event05() {
	if (_v.currentRoom == Obj::Plaza) {
		print("\v");
		_stage.selectPictureWindow(1);
		_stage.busyPointer();
		if (_x.roomHidden == 0)
			_stage.animateUntil(_x.plazaRoundDone);
		else
			_x.plazaRoundDone = 1;
		_x.plazaRobberyDone = 0;
		_stage.pauseAnimation(_x.plazaSlot);
		_stage.setAnimationCallback(_stage.loadAnimation(pic(53, 66), 94, 0, 0), 0x35B14);
		if (_x.roomHidden == 0)
			_stage.animateUntil(_x.plazaRobberyDone);
		else
			_x.plazaRobberyDone = 1;
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.plazaLoaded = 0;
		_x.plazaSlot = -1;
		_w.move(Obj::Doll, Obj::Alley178);
		_v.streetRatLostDoll = 1;
		_stage.redraw(Stage::kRoom);
		showWindow(msg(16, 226));
		converse(177, pic(82, 49));
	}
	return 1;
}

// event_06 0x35C47: timed event 6
int Logic::event06() {
	if (!_v.streetRatRobbedYou) {
		stashThings();
		_v.streetRatRobbedYou = 1;
		setDialogFlag(32799, 2, true);
		print(msg(16, 227));
		_v.robberyStage = 1;
		_w.setAttr(Obj::StreetRat, kAttrOwn);
		setEvent(6, 1);
		_stage.redraw(Stage::kPicture);
		return 1;
	}
	if (!_v.robberyStage) {
		speak(1454);
		print(msg(16, 228));
		_v.robberyStage = 1;
		_v.robberyFoundNothing = 1;
		setEvent(6, 1);
		_stage.redraw(Stage::kPicture);
		return 1;
	}
	speak(_v.robberyFoundNothing ? 1467 : 1468);
	print(_v.robberyFoundNothing ? msg(16, 229) : msg(16, 230));
	_v.robberyStage = 0;
	_v.robberyFoundNothing = 0;
	_w.move(kPlayer, _v.currentRoom);
	_w.move(Obj::Net, Obj::None);
	_w.move(Obj::StreetRat, Obj::Plaza);
	_v.streetRatLostDoll = 0;
	return 1;
}

// event_07 0x35DBE: timed event 7
int Logic::event07() {
	if (_v.currentRoom == Obj::RatLair) {
		_w.move(Obj::StreetRat, Obj::RatLair, 0);
		converse(220, pic(82, 0));
		setDialogFlag(32804, 4, false);
		setDialogFlag(32804, 5, true);
		_w.clearVerbs(Obj::Lockpick);
		take(Obj::Lockpick);
		take(Obj::Paper);
	} else {
		_w.move(Obj::StreetRat, Obj::RatLair, 0);
		_v.streetRatReportDue = 1;
	}
	return 1;
}

// event_08 0x35E50: timed event 8
int Logic::event08() {
	_w.clearAttr(Obj::Portrait, kAttrOwn);
	_w.removeVerb(Obj::Portrait, Verb::Enter);
	if (_v.currentRoom == Obj::MerchantHouse)
		print(msg(16, 231));
	return 1;
}

} // namespace DGate
