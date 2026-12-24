#include "dgate/logic/logic.h"

namespace DGate {

// objh_195 0x35E8E: 201:Elf Landing
int Logic::object195(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(18, 0));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94729, 1);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94735, 1);
		break;
	}
	return 0;
}

// objh_196 0x35F3B: 202:Clearing
int Logic::object196(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(18, 4));
		break;
	case Phase::Described:
		if (_w.isIn(Obj::ElfChild, Obj::Clearing202)) {
			printChar(11);
			speak(1271);
			showWindow(msg(18, 1));
			_v.clearingPathShown = 1;
			_w.move(Obj::ElfChild, Obj::Ledge217, 0);
		}
		if (!inParty(Obj::ElfPrince) && _v.princeJoined) {
			if (!_v.princessJoined)
				print(msg(18, 2), text(0x8146C /* joins */));
			else
				print(msg(18, 2), msg(18, 3));
			joinParty(Obj::ElfPrince);
			if (_v.princessJoined)
				joinParty(Obj::HumanPrincess);
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94741, 4);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94771, 4);
		break;
	}
	return 0;
}

// objh_197 0x36065: 203:far tree
int Logic::object197(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(18, 5), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 6));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Clearing202) {
				if (!_w.hasAttr(Obj::ClothesLine, kAttrOwn))
					print(msg(18, 7), 0);
				else
					print(msg(18, 7), msg(18, 8));
			} else
				print(msg(18, 9));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_198 0x36124: 204:garden
int Logic::object198(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::Clearing202)
				print(msg(18, 10));
			else if (_dobj < Obj::BlueFlowers192)
				print(msg(18, 12), name(kName, _dobj), name(kA, _dobj));
			else if (_dobj <= Obj::BlueFlowers192) {
				print(msg(18, 11), name(kThe, Obj::BlueFlowers192));
				_w.move(Obj::BlueFlowers192, Obj::None, 0);
			} else if (_dobj >= Obj::YellowFlowers195 && _dobj <= Obj::YellowPetals) {
				print(msg(18, 11), name(kThe, _dobj));
				_w.move(_dobj, Obj::None, 0);
			} else
				print(msg(18, 12), name(kName, _dobj), name(kA, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.currentRoom == Obj::Clearing202)
				print(msg(18, 13));
			else
				print(msg(18, 14));
			return 1;
		case Verb::LookAt:
			print(_v.currentRoom != Obj::Clearing202 ? msg(18, 16) : msg(18, 15));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_199 0x36256: 205:bushes
int Logic::object199(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::CastleWall)
				print(msg(18, 17), 0);
			else
				print(msg(18, 17), msg(18, 18));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 20));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::CastleWall)
				print(msg(18, 21));
			else if (_v.currentRoom == Obj::Clearing202)
				print(msg(18, 22), msg(18, 23));
			else
				print(msg(18, 22), 0);
			return 1;
		case Verb::Cut:
			print(msg(18, 19));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_200 0x3631F: 206:clothes line
int Logic::object200(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.hasAttr(Obj::ClothesLine, kAttrOwn)) {
				print(msg(18, 44));
				take(Obj::ClothesLine);
			} else
				print(msg(18, 43));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::ClothesLine, kPlayer)) {
				if (!_w.hasAttr(Obj::ClothesLine, kAttrOwn))
					print(msg(18, 46));
				else {
					switch (_v.currentRoom) {
					case Obj::Garden191:
						if (_v.currentRoom == _v.clothesLineRoom)
							print(msg(18, 50), msg(18, 48));
						else
							print(msg(18, 50), msg(18, 51));
						break;
					case Obj::DragonLair:
						print(msg(18, 52), _v.clothesLineRoom != Obj::Garden191 ? msg(18, 54) : msg(18, 53));
						break;
					case Obj::Clearing202:
						print(msg(18, 47), _v.currentRoom != _v.clothesLineRoom ? msg(18, 49) : msg(18, 48));
						break;
					}
				}
			} else
				print(msg(18, 45));
			return 1;
		case Verb::Pull:
			if (!_w.hasAttr(Obj::ClothesLine, kAttrOwn)) {
				if (!_w.isIn(Obj::ClothesLine, kPlayer))
					return run(Verb::Take, Obj::ClothesLine, Obj::None);
				return 0;
			}
			if (_v.currentRoom == Obj::DragonLair) {
				if (_v.clothesLineRoom == Obj::Clearing202) {
					_v.clothesLineRoom = Obj::Garden191;
					print(msg(18, 24));
				} else
					print(msg(18, 25));
				return 1;
			}
			return 0;
		case Verb::Tie:
			switch (_iobj) {
			case Obj::Zinger:
				print(msg(18, 36));
				return 1;
			case Obj::FarTree:
				print(msg(18, 42));
				return 1;
			case Obj::Branch207:
				if (!_w.hasAttr(Obj::ClothesLine, kAttrOwn)) {
					switch (_v.currentRoom) {
					case Obj::Garden191:
						print(msg(18, 40));
						break;
					case Obj::DragonLair:
						print(msg(18, 41));
						addScore(10, true, false);
						_w.setAttr(Obj::ClothesLine, kAttrOwn);
						_v.clothesLineRoom = Obj::Garden191;
						_w.addVerb(Obj::ClothesLine, Verb::Swing);
						_w.move(Obj::ClothesLine, Obj::DragonLair, 0);
						break;
					case Obj::Clearing202:
						print(msg(18, 39));
						break;
					}
				} else
					print(msg(18, 38));
				return 1;
			case Obj::ElfPrince:
				if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
					return run(Verb::Give, Obj::ClothesLine, Obj::ElfPrince);
				print(msg(18, 37));
				return 1;
			default:
				if (_w.type(_iobj) == 5) {
					print(msg(18, 37));
					return 1;
				}
				return 0;
			}
		case Verb::Swing:
			switch (_v.currentRoom) {
			case Obj::Garden191:
				if (_v.clothesLineRoom == Obj::Clearing202)
					print(msg(18, 27));
				else {
					print(msg(18, 28));
					print(msg(18, 29));
					print(msg(18, 30));
					if (_v.princeJoined) {
						if (!_v.princessJoined)
							print(msg(18, 31), text(0x8146C /* joins */));
						else
							print(msg(18, 31), msg(18, 3));
						joinParty(Obj::ElfPrince);
						if (_v.princessJoined)
							joinParty(Obj::HumanPrincess);
					}
					_stage.playSound(2567, 1, 0);
					_x.noRoomText = 1;
					_v.clothesLineRoom = Obj::Clearing202;
					goToRoom(Obj::Clearing202);
				}
				break;
			case Obj::DragonLair:
				print(msg(18, 26));
				break;
			case Obj::Clearing202:
				if (_v.clothesLineRoom == Obj::Garden191)
					print(msg(18, 32));
				else {
					print(msg(18, 33));
					print(msg(18, 29));
					print(msg(18, 30));
					if (_v.princeJoined) {
						if (!_v.princessJoined)
							print(msg(18, 34), text(0x81472 /* waits */));
						else
							print(msg(18, 34), msg(18, 35));
						leaveParty(Obj::ElfPrince);
						if (_v.princessJoined)
							leaveParty(Obj::HumanPrincess);
					}
					_stage.playSound(2567, 1, 0);
					_x.noRoomText = 1;
					_v.clothesLineRoom = Obj::Garden191;
					goToRoom(Obj::Garden191);
				}
				break;
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_201 0x36807: 207:branch
int Logic::object201(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::Clearing202) {
				print(msg(18, 55));
				return 1;
			}
			if (_v.currentRoom == Obj::Garden191) {
				print(msg(18, 56));
				return 1;
			}
			if (_dobj != Obj::ClothesLine && _dobj != Obj::BlackDisk) {
				speak(1552);
				print(msg(18, 57));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 58));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Clearing202) {
				if (!_w.hasAttr(Obj::ClothesLine, kAttrOwn))
					print(msg(18, 59), 0);
				else
					print(msg(18, 59), msg(18, 60));
			} else if (!_w.hasAttr(Obj::ClothesLine, kAttrOwn))
				print(msg(18, 61), 0);
			else
				print(msg(18, 61), msg(18, 62));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_211 0x36929: 217:Ledge
int Logic::object211(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
			print(msg(18, 66), msg(18, 67));
		else
			print(msg(18, 66), 0);
		break;
	case Phase::Described:
		if (!_w.hasAttr(Obj::Ledge217, kAttrOwn)) {
			_w.setAttr(Obj::Ledge217, kAttrOwn);
			printChar(11);
			showWindow(msg(18, 63));
			showWindow(msg(18, 64));
			speak(1272);
			showWindow(msg(18, 65));
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x947A1, 4);
	case Phase::Redrawn:
		_stage.hideOverlays(0x947D1, 5);
		break;
	}
	return 0;
}

// objh_212 0x36A1B: 218:children
int Logic::object212(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			print(msg(18, 68));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Ledge217)
				print(msg(18, 72));
			else
				print(msg(18, 73));
			print(msg(18, 74));
			return 1;
		case Verb::TalkTo:
			print(msg(18, 68));
			return 1;
		case Verb::CastHeat:
			speak(1281);
			print(msg(18, 71));
			return 1;
		case Verb::CastCold:
			speak(1280);
			print(msg(18, 70));
			return 1;
		case Verb::CastSwap:
			print(msg(18, 69));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_213 0x36AE0: 219:elf prince
int Logic::object213(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::LookAt:
			if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
				print(msg(18, 99), msg(18, 100));
			else
				print(msg(18, 99), 0);
			return 1;
		case Verb::TalkTo:
			if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
				converse(344, pic(83, 173));
			else if (_v.currentRoom == Obj::Ledge217) {
				if (!_v.princeJoined) {
					if (!_v.princeDistrustsYou) {
						if (!_v.princeOfferDeclined) {
							_v.princeOfferDeclined = _v.princeJoined;
							_v.princeDistrustsYou = _v.princeOfferDeclined;
							converse(353, pic(83, 173));
						} else {
							_v.princeOfferDeclined = _v.princeJoined;
							converse(387, pic(83, 173));
						}
					} else {
						_v.princeDistrustsYou = _v.princeJoined;
						converse(388, pic(83, 173));
					}
					if (!_v.princeDistrustsYou && !_v.princeOfferDeclined) {
						_w.move(Obj::ElfPrince, Obj::Campsite, 0);
						_w.move(Obj::ElfChild, Obj::Campsite, 0);
						_w.move(Obj::Children, Obj::Campsite, 0);
					}
				} else {
					converse(451, pic(83, 173));
					if (_v.princeFetchesCrystal) {
						_w.move(Obj::ElfPrince, Obj::TytansLair, 0);
						_stage.redraw(32);
						_stage.waitForInput(0);
						_v.princeFetchesCrystal = 0;
						showWindow(msg(18, 101));
						take(Obj::CrystalFragment278);
						_w.move(Obj::ElfPrince, Obj::None, 0);
						addScore(10, false, false);
					}
				}
			} else if (_v.currentRoom == Obj::Campsite) {
				if (!_v.princeJoined)
					converse(395, pic(83, 173));
				else {
					converse(451, pic(83, 173));
					if (_v.princeFetchesCrystal) {
						_w.move(Obj::ElfPrince, Obj::TytansLair, 0);
						_stage.redraw(32);
						_stage.waitForInput(0);
						_v.princeFetchesCrystal = 0;
						showWindow(msg(18, 101));
						take(Obj::CrystalFragment278);
						_w.move(Obj::ElfPrince, Obj::None, 0);
						addScore(10, false, false);
					}
				}
			} else {
				converse(451, pic(83, 173));
				if (_v.princeFetchesCrystal) {
					_w.move(Obj::ElfPrince, Obj::TytansLair, 0);
					_stage.redraw(32);
					_stage.waitForInput(0);
					_v.princeFetchesCrystal = 0;
					showWindow(msg(18, 101));
					take(Obj::CrystalFragment278);
					_w.move(Obj::ElfPrince, Obj::None, 0);
					addScore(10, false, false);
				}
			}
			return 1;
		case Verb::Give:
			if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn)) {
				if (_dobj == Obj::ClothesLine) {
					_w.setAttr(Obj::ElfPrince, kAttrOwn);
					addScore(10, false, true);
					showWindow(msg(18, 77));
					_v.princeDistrustsYou = 0;
					_v.princeOfferDeclined = 0;
					converse(353, pic(83, 173));
					if (!_v.princeDistrustsYou && !_v.princeOfferDeclined) {
						_w.move(Obj::ElfPrince, Obj::Campsite, 0);
						_w.move(Obj::ElfChild, Obj::Campsite, 0);
						_w.move(Obj::Children, Obj::Campsite, 0);
					}
				} else {
					speak(1428);
					print(msg(18, 75));
				}
			} else if (_dobj < Obj::ClothesLine) {
				switch (_dobj) {
				case Obj::PoetryBook:
					setDialogFlag(32841, 9, false);
					setDialogFlag(32841, 10, false);
					setDialogFlag(32841, 11, false);
					setDialogFlag(32841, 12, false);
					setDialogFlag(32841, 13, false);
					setDialogFlag(32841, 14, false);
					setDialogFlag(32841, 15, false);
					setDialogFlag(32841, 18, false);
					if (!_w.isIn(Obj::GoldStaff, Obj::ElfPrince)) {
						if (!_w.isIn(Obj::BlueFlowers192, Obj::ElfPrince)) {
							converse(418, pic(83, 173));
							setDialogFlag(32841, 14, true);
						} else {
							converse(421, pic(83, 173));
							setDialogFlag(32841, 10, true);
						}
					} else if (!_w.isIn(Obj::BlueFlowers192, Obj::ElfPrince)) {
						converse(427, pic(83, 173));
						setDialogFlag(32841, 12, true);
					}
					_w.move(Obj::PoetryBook, Obj::ElfPrince, 0);
					addScore(5, false, false);
					if (_w.isIn(Obj::GoldStaff, Obj::ElfPrince) && _w.isIn(Obj::BlueFlowers192, Obj::ElfPrince) && _w.isIn(Obj::PoetryBook,
							Obj::ElfPrince)) {
						printChar(11);
						showWindow(msg(18, 79));
						showWindow(msg(18, 80));
						showWindow(msg(18, 81));
						showWindow(msg(18, 82));
						showWindow(msg(18, 83));
						showWindow(msg(18, 84));
						converse(450, pic(83, 173));
						_v.princeJoined = 1;
						_w.move(Obj::ElfPrince, Obj::None, 0);
						joinParty(Obj::ElfPrince);
						_w.move(Obj::DwarfGirl, Obj::Forest267, 0);
						_w.move(Obj::Vines, Obj::Forest267, 0);
					}
					break;
				case Obj::BlueFlowers192:
					setDialogFlag(32841, 9, false);
					setDialogFlag(32841, 10, false);
					setDialogFlag(32841, 11, false);
					setDialogFlag(32841, 12, false);
					setDialogFlag(32841, 13, false);
					setDialogFlag(32841, 14, false);
					setDialogFlag(32841, 15, false);
					setDialogFlag(32841, 17, false);
					if (!_w.isIn(Obj::GoldStaff, Obj::ElfPrince)) {
						if (!_w.isIn(Obj::PoetryBook, Obj::ElfPrince)) {
							converse(419, pic(83, 173));
							setDialogFlag(32841, 13, true);
						} else {
							converse(420, pic(83, 173));
							setDialogFlag(32841, 10, true);
						}
					} else if (!_w.isIn(Obj::PoetryBook, Obj::ElfPrince)) {
						converse(424, pic(83, 173));
						setDialogFlag(32841, 10, true);
					}
					_w.move(Obj::BlueFlowers192, Obj::ElfPrince, 0);
					addScore(5, false, false);
					if (_w.isIn(Obj::GoldStaff, Obj::ElfPrince) && _w.isIn(Obj::BlueFlowers192, Obj::ElfPrince) && _w.isIn(Obj::PoetryBook,
							Obj::ElfPrince)) {
						printChar(11);
						showWindow(msg(18, 79));
						showWindow(msg(18, 80));
						showWindow(msg(18, 81));
						showWindow(msg(18, 82));
						showWindow(msg(18, 83));
						showWindow(msg(18, 84));
						converse(450, pic(83, 173));
						_v.princeJoined = 1;
						_w.move(Obj::ElfPrince, Obj::None, 0);
						joinParty(Obj::ElfPrince);
						_w.move(Obj::DwarfGirl, Obj::Forest267, 0);
						_w.move(Obj::Vines, Obj::Forest267, 0);
					}
					break;
				default:
					converse((_v.princeJoined) + 430, pic(83, 173));
					break;
				}
			} else if (_dobj <= Obj::ClothesLine) {
				speak(1429);
				print(msg(18, 78));
			} else if (_dobj < Obj::GoldStaff)
				converse((_v.princeJoined) + 430, pic(83, 173));
			else if (_dobj <= Obj::GoldStaff) {
				setDialogFlag(32841, 9, false);
				setDialogFlag(32841, 10, false);
				setDialogFlag(32841, 11, false);
				setDialogFlag(32841, 12, false);
				setDialogFlag(32841, 13, false);
				setDialogFlag(32841, 14, false);
				setDialogFlag(32841, 15, false);
				setDialogFlag(32841, 16, false);
				if (!_w.isIn(Obj::BlueFlowers192, Obj::ElfPrince)) {
					if (!_w.isIn(Obj::PoetryBook, Obj::ElfPrince)) {
						converse(428, pic(83, 173));
						setDialogFlag(32841, 15, true);
					} else {
						converse(425, pic(83, 173));
						setDialogFlag(32841, 12, true);
					}
				} else if (!_w.isIn(Obj::PoetryBook, Obj::ElfPrince)) {
					converse(422, pic(83, 173));
					setDialogFlag(32841, 11, true);
				}
				_w.move(Obj::GoldStaff, Obj::ElfPrince, 0);
				addScore(10, false, false);
				if (_w.isIn(Obj::GoldStaff, Obj::ElfPrince) && _w.isIn(Obj::BlueFlowers192, Obj::ElfPrince) && _w.isIn(Obj::PoetryBook,
						Obj::ElfPrince)) {
					printChar(11);
					showWindow(msg(18, 79));
					showWindow(msg(18, 80));
					showWindow(msg(18, 81));
					showWindow(msg(18, 82));
					showWindow(msg(18, 83));
					showWindow(msg(18, 84));
					converse(450, pic(83, 173));
					_v.princeJoined = 1;
					_w.move(Obj::ElfPrince, Obj::None, 0);
					joinParty(Obj::ElfPrince);
					_w.move(Obj::DwarfGirl, Obj::Forest267, 0);
					_w.move(Obj::Vines, Obj::Forest267, 0);
				}
			} else if (_dobj == Obj::CrystalFragment278 && _s.eventPending(16))
				print(msg(18, 76));
			else
				converse((_v.princeJoined) + 430, pic(83, 173));
			return 1;
		case Verb::CastIdentify:
			print(msg(18, 85));
			return 1;
		case Verb::CastHeat:
			if (!_v.princeJoined) {
				if (!_w.isInside(Obj::HumanPrincess, _v.currentRoom)) {
					if (_v.currentRoom == Obj::Campsite) {
						if (!_w.hasAttr(Obj::Campfire, kAttrOwn)) {
							speak(1433);
							print(msg(18, 91));
						} else {
							speak(1432);
							print(msg(18, 90));
						}
					} else if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn)) {
						speak(1435);
						print(msg(18, 93));
					} else {
						speak(1434);
						print(msg(18, 92));
					}
				} else {
					speak(1431);
					print(msg(18, 89));
				}
			} else if (!_v.princessJoined && !_w.isInside(Obj::HumanPrincess, _v.currentRoom)) {
				if (_v.currentRoom == Obj::Campsite) {
					if (!_w.hasAttr(Obj::Campfire, kAttrOwn)) {
						speak(1433);
						print(msg(18, 91));
					} else {
						speak(1432);
						print(msg(18, 90));
					}
				} else if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn)) {
					speak(1435);
					print(msg(18, 93));
				} else {
					speak(1434);
					print(msg(18, 92));
				}
			} else {
				speak(1431);
				print(msg(18, 89));
			}
			return 1;
		case Verb::CastCold:
			if (!_v.princeJoined) {
				if (!_w.isInside(Obj::HumanPrincess, _v.currentRoom)) {
					if (_v.currentRoom == Obj::Campsite) {
						if (!_w.hasAttr(Obj::Campfire, kAttrOwn)) {
							speak(1438);
							print(msg(18, 96));
						} else {
							speak(1437);
							print(msg(18, 95));
						}
					} else if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
						print(msg(18, 98));
					else
						print(msg(18, 97));
				} else {
					speak(1436);
					print(msg(18, 94));
				}
			} else if (!_v.princessJoined && !_w.isInside(Obj::HumanPrincess, _v.currentRoom)) {
				if (_v.currentRoom == Obj::Campsite) {
					if (!_w.hasAttr(Obj::Campfire, kAttrOwn)) {
						speak(1438);
						print(msg(18, 96));
					} else {
						speak(1437);
						print(msg(18, 95));
					}
				} else if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
					print(msg(18, 98));
				else
					print(msg(18, 97));
			} else {
				speak(1436);
				print(msg(18, 94));
			}
			return 1;
		case Verb::CastSwap:
			if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
				print(msg(18, 86));
			else if (!_v.princeJoined)
				print(msg(18, 88));
			else {
				speak(1430);
				print(msg(18, 87));
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
				print(msg(18, 99), msg(18, 100));
			else
				print(msg(18, 99), 0);
			return 1;
		case Verb::TalkTo:
			if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
				converse(344, pic(83, 173));
			else if (_v.currentRoom == Obj::Ledge217) {
				if (!_v.princeJoined) {
					if (!_v.princeDistrustsYou) {
						if (!_v.princeOfferDeclined) {
							_v.princeOfferDeclined = _v.princeJoined;
							_v.princeDistrustsYou = _v.princeOfferDeclined;
							converse(353, pic(83, 173));
						} else {
							_v.princeOfferDeclined = _v.princeJoined;
							converse(387, pic(83, 173));
						}
					} else {
						_v.princeDistrustsYou = _v.princeJoined;
						converse(388, pic(83, 173));
					}
					if (!_v.princeDistrustsYou && !_v.princeOfferDeclined) {
						_w.move(Obj::ElfPrince, Obj::Campsite, 0);
						_w.move(Obj::ElfChild, Obj::Campsite, 0);
						_w.move(Obj::Children, Obj::Campsite, 0);
					}
				} else {
					converse(451, pic(83, 173));
					if (_v.princeFetchesCrystal) {
						_w.move(Obj::ElfPrince, Obj::TytansLair, 0);
						_stage.redraw(32);
						_stage.waitForInput(0);
						_v.princeFetchesCrystal = 0;
						showWindow(msg(18, 101));
						take(Obj::CrystalFragment278);
						_w.move(Obj::ElfPrince, Obj::None, 0);
						addScore(10, false, false);
					}
				}
			} else if (_v.currentRoom == Obj::Campsite) {
				if (!_v.princeJoined)
					converse(395, pic(83, 173));
				else {
					converse(451, pic(83, 173));
					if (_v.princeFetchesCrystal) {
						_w.move(Obj::ElfPrince, Obj::TytansLair, 0);
						_stage.redraw(32);
						_stage.waitForInput(0);
						_v.princeFetchesCrystal = 0;
						showWindow(msg(18, 101));
						take(Obj::CrystalFragment278);
						_w.move(Obj::ElfPrince, Obj::None, 0);
						addScore(10, false, false);
					}
				}
			} else {
				converse(451, pic(83, 173));
				if (_v.princeFetchesCrystal) {
					_w.move(Obj::ElfPrince, Obj::TytansLair, 0);
					_stage.redraw(32);
					_stage.waitForInput(0);
					_v.princeFetchesCrystal = 0;
					showWindow(msg(18, 101));
					take(Obj::CrystalFragment278);
					_w.move(Obj::ElfPrince, Obj::None, 0);
					addScore(10, false, false);
				}
			}
			return 1;
		case Verb::CastIdentify:
			print(msg(18, 85));
			return 1;
		case Verb::CastHeat:
			if (!_v.princeJoined) {
				if (!_w.isInside(Obj::HumanPrincess, _v.currentRoom)) {
					if (_v.currentRoom == Obj::Campsite) {
						if (!_w.hasAttr(Obj::Campfire, kAttrOwn)) {
							speak(1433);
							print(msg(18, 91));
						} else {
							speak(1432);
							print(msg(18, 90));
						}
					} else if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn)) {
						speak(1435);
						print(msg(18, 93));
					} else {
						speak(1434);
						print(msg(18, 92));
					}
				} else {
					speak(1431);
					print(msg(18, 89));
				}
			} else if (!_v.princessJoined && !_w.isInside(Obj::HumanPrincess, _v.currentRoom)) {
				if (_v.currentRoom == Obj::Campsite) {
					if (!_w.hasAttr(Obj::Campfire, kAttrOwn)) {
						speak(1433);
						print(msg(18, 91));
					} else {
						speak(1432);
						print(msg(18, 90));
					}
				} else if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn)) {
					speak(1435);
					print(msg(18, 93));
				} else {
					speak(1434);
					print(msg(18, 92));
				}
			} else {
				speak(1431);
				print(msg(18, 89));
			}
			return 1;
		case Verb::CastCold:
			if (!_v.princeJoined) {
				if (!_w.isInside(Obj::HumanPrincess, _v.currentRoom)) {
					if (_v.currentRoom == Obj::Campsite) {
						if (!_w.hasAttr(Obj::Campfire, kAttrOwn)) {
							speak(1438);
							print(msg(18, 96));
						} else {
							speak(1437);
							print(msg(18, 95));
						}
					} else if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
						print(msg(18, 98));
					else
						print(msg(18, 97));
				} else {
					speak(1436);
					print(msg(18, 94));
				}
			} else if (!_v.princessJoined && !_w.isInside(Obj::HumanPrincess, _v.currentRoom)) {
				if (_v.currentRoom == Obj::Campsite) {
					if (!_w.hasAttr(Obj::Campfire, kAttrOwn)) {
						speak(1438);
						print(msg(18, 96));
					} else {
						speak(1437);
						print(msg(18, 95));
					}
				} else if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
					print(msg(18, 98));
				else
					print(msg(18, 97));
			} else {
				speak(1436);
				print(msg(18, 94));
			}
			return 1;
		case Verb::CastSwap:
			if (!_w.hasAttr(Obj::ElfPrince, kAttrOwn))
				print(msg(18, 86));
			else if (!_v.princeJoined)
				print(msg(18, 88));
			else {
				speak(1430);
				print(msg(18, 87));
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_214 0x37595: 220:Maw
int Logic::object214(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
		case Verb::Throw:
			if (_dobj == Obj::BlackDisk)
				return 0;
			print(msg(18, 102), name(kThe, _dobj), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(18, 104));
			return 1;
		case Verb::Jump:
			print(msg(18, 103));
			_stage.waitForInput(0);
			gameOver();
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_202 0x37659: 208:Kitchen
int Logic::object202(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(18, 106));
		break;
	case Phase::Described:
		if (!_v.kitchenWorkRefused) {
			if (!_w.hasAttr(Obj::Kitchen, kAttrOwn)) {
				printChar(11);
				_stage.waitForInput(0);
				showWindow(msg(18, 105));
				converse(315, pic(83, 72));
				_w.setAttr(Obj::Kitchen, kAttrOwn);
				if (!_v.kitchenWorkRefused)
					setEvent(10, 1);
				else
					goToRoom(Obj::Clearing202);
			} else if (!_w.isIn(Obj::ElfChild, _v.currentRoom)) {
				converse(343, pic(83, 72));
				goToRoom(Obj::Clearing202);
			}
		} else {
			printChar(11);
			_stage.waitForInput(0);
			_v.kitchenWorkRefused = 0;
			converse(339, pic(83, 72));
			if (!_v.kitchenWorkRefused)
				setEvent(10, 1);
			else
				goToRoom(Obj::Clearing202);
		}
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.kitchenLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (_x.kitchenLoaded == 0) {
			_stage.selectPictureWindow(1);
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.loadAnimation(pic(58, 0), 18, 0, 0);
			_stage.loadAnimation(pic(58, 33), 5, 0, 0);
			if (_w.isIn(Obj::ElfChild, Obj::Kitchen))
				_x.streetRatSlot = _stage.loadAnimation(pic(58, 18), 15, 0, 0);
			_x.kitchenLoaded = 1;
		}
		return _stage.drawOverlays(0x94811, 4);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94841, 6);
		break;
	}
	return 0;
}

// objh_203 0x37852: 209:cook
int Logic::object203(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			speak(1230);
			print(msg(18, 107), name(kA, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(18, 112));
			return 1;
		case Verb::TalkTo:
			if (!_s.eventPending(10))
				converse(343, pic(83, 72));
			else {
				speak(1233);
				print(msg(18, 111));
			}
			return 1;
		case Verb::CastHeat:
			speak(1231);
			print(msg(18, 109));
			return 1;
		case Verb::CastCold:
			speak(1232);
			print(msg(18, 110));
			return 1;
		case Verb::CastSwap:
			print(msg(18, 108));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_204 0x3796E: 210:serving girl
int Logic::object204(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			print(msg(18, 113), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(18, 117));
			return 1;
		case Verb::TalkTo:
			print(msg(18, 116));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(18, 115));
			return 1;
		case Verb::CastSwap:
			print(msg(18, 114));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_205 0x37A07: 211:elf child
int Logic::object205(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj < Obj::Doll) {
				if (_dobj == Obj::JarOfMarmalade) {
					speak(1274);
					print(msg(18, 119));
				} else {
					speak(1275);
					if (!_w.hasAttr(_dobj, kAttrPlural))
						print(msg(18, 120), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj), text(0x8147F /* This */), name(kVerb,
								_dobj, text(0x80652 /* are */)), name(kObject, _dobj));
					else
						print(msg(18, 120), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj), text(0x81479 /* These */), name(kVerb,
								_dobj, text(0x80652 /* are */)), name(kObject, _dobj));
				}
				return 1;
			}
			if (_dobj <= Obj::Doll)
				return 0;
			if (_dobj == Obj::GoldStaff) {
				speak(1273);
				print(msg(18, 118));
			} else {
				speak(1275);
				if (!_w.hasAttr(_dobj, kAttrPlural))
					print(msg(18, 120), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj), text(0x8147F /* This */), name(kVerb, _dobj,
							text(0x80652 /* are */)), name(kObject, _dobj));
				else
					print(msg(18, 120), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj), text(0x81479 /* These */), name(kVerb, _dobj,
							text(0x80652 /* are */)), name(kObject, _dobj));
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Kitchen)
				print(msg(18, 123));
			else if (_v.currentRoom == Obj::Ledge217)
				print(msg(18, 124));
			else if (_v.currentRoom == Obj::Campsite)
				print(msg(18, 125));
			return 1;
		case Verb::TalkTo:
			if (_v.currentRoom == Obj::Kitchen) {
				converse(553, pic(83, 121));
				return 1;
			}
			return 0;
		case Verb::CastHeat:
		case Verb::CastCold:
			if (_v.currentRoom == Obj::Kitchen)
				print(msg(18, 115));
			else
				print(msg(18, 122));
			return 1;
		case Verb::CastSwap:
			print(msg(18, 121));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_206 0x37BED: 212:insect
int Logic::object206(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(18, 126), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 127));
			_v.insectStings = 1;
			return 1;
		case Verb::LookAt:
			print(msg(18, 130));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 128));
			return 1;
		case Verb::CastCold:
			print(msg(18, 129));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_207 0x37C94: 213:counter
int Logic::object207(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(18, 131), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 132));
			return 1;
		case Verb::LookAt:
			print(msg(18, 133));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_208 0x37D09: 214:dough
int Logic::object208(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(18, 134), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 139));
			return 1;
		case Verb::LookAt:
			print(msg(18, 140));
			return 1;
		case Verb::Eat:
			print(msg(18, 135));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 138));
			return 1;
		case Verb::CastCold:
			print(msg(18, 137));
			return 1;
		case Verb::Knead:
			print(msg(18, 136));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_209 0x37DBC: 215:broken doll
int Logic::object209(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			speak(1277);
			print(msg(18, 144));
			return 1;
		case Verb::LookAt:
			print(msg(18, 145));
			return 1;
		case Verb::CastIdentify:
			print(msg(18, 142));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			speak(1276);
			print(msg(18, 141));
			return 1;
		case Verb::CastMotion:
			print(msg(18, 143));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_210 0x37E42: 216:oven
int Logic::object210(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(18, 146), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 147));
			return 1;
		case Verb::LookAt:
			print(msg(18, 153));
			return 1;
		case Verb::Open:
			print(msg(18, 148));
			return 1;
		case Verb::Close:
			print(msg(18, 149));
			return 1;
		case Verb::CastIdentify:
			print(msg(18, 152));
			return 1;
		case Verb::CastHeat:
			speak(1234);
			print(msg(18, 150));
			return 1;
		case Verb::CastCold:
			speak(1235);
			print(msg(18, 151));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_215 0x38015: 221:Maw
int Logic::object215(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_v.spiderDead)
			print(msg(18, 155), text(0x81488 /* sits patiently */));
		else
			print(msg(18, 155), text(0x81497 /* lies, dead */));
		break;
	case Phase::Described:
		if (_v.hiveBurning && !_w.isIn(Obj::GoldStaff, kPlayer) && !_w.isIn(Obj::GoldStaff, Obj::ElfPrince)) {
			print(msg(18, 154));
			if (!_w.isInside(Obj::YellowPetals, kPlayer) || (_w.hasAttr(Obj::Nut260, kAttrOwn) && _w.isIn(Obj::Nut260, kPlayer))) {
				_v.insectAttackTurns = 0;
				setEvent(14, 1);
			}
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94889, 10);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94901, 18);
		break;
	}
	return 0;
}

// objh_216 0x3813F: 222:ledge
int Logic::object216(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::BlackDisk)
				return 0;
			print(msg(18, 156));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 157));
			return 1;
		case Verb::LookAt:
			print(msg(18, 158));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_217 0x3819B: 223:corpse
int Logic::object217(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Salve)
				return 0;
			print(msg(18, 159), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 166));
			return 1;
		case Verb::LookAt:
			print(msg(18, 167));
			return 1;
		case Verb::Push:
			if (!_w.hasAttr(Obj::Corpse, kAttrOwn)) {
				print(msg(18, 165));
				_w.setAttr(Obj::Corpse, kAttrOwn);
				_w.move(Obj::Arrow, Obj::Maw221, 0);
				_w.move(Obj::Toadstools224, Obj::Maw221, 0);
			} else
				print(msg(18, 164));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 161));
			return 1;
		case Verb::CastCold:
			print(msg(18, 162));
			return 1;
		case Verb::CastSwap:
			print(msg(18, 160));
			return 1;
		case Verb::CastMotion:
			print(msg(18, 163));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_218 0x382EC: 224:toadstools
int Logic::object218(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(_w.isIn(Obj::Toadstools224, kPlayer) ? msg(18, 172) : msg(18, 171));
			return 1;
		case Verb::Eat:
			print(msg(18, 170));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 168));
			return 1;
		case Verb::CastCold:
			print(msg(18, 169));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_219 0x38362: 225:toadstools
int Logic::object219(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::Toadstools224, kPlayer)) {
				if (!_v.toadstoolsTaken) {
					print(msg(18, 175));
					take(Obj::Toadstools224);
					_v.toadstoolsTaken = 1;
					_w.setDefaultVerb(Obj::Toadstools225, Verb::LookAt);
				} else
					print(msg(18, 174));
			} else
				print(msg(18, 173));
			return 1;
		case Verb::LookAt:
			print(msg(18, 171));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 168));
			return 1;
		case Verb::CastCold:
			print(msg(18, 169));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_220 0x3842E: 226:arrow
int Logic::object220(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.chaodinDead) {
				print(msg(18, 185));
				take(Obj::Arrow);
			} else
				print(msg(18, 184));
			return 1;
		case Verb::Put:
			if (_iobj == Obj::Bow456) {
				print(msg(18, 177));
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(18, 186));
			if (_v.chaodinDead)
				print(msg(18, 187));
			return 1;
		case Verb::CastIdentify:
			print(msg(18, 176));
			return 1;
		case Verb::Shoot:
			if (!_v.chaodinDead) {
				if (_iobj < Obj::Cave395) {
					switch (_iobj) {
					case Obj::Trees:
						if (_v.currentRoom == Obj::NorthField) {
							if (!_v.vinesFrozen) {
								_stage.playSound(2542, 1, 0);
								print(msg(18, 182));
								return 1;
							}
							return 0;
						}
						if (_v.currentRoom == Obj::SouthField && !_v.vinesFrozen) {
							_stage.playSound(2542, 1, 0);
							print(msg(18, 182));
							return 1;
						}
						return 0;
					case Obj::Arrow:
						print(msg(18, 180));
						return 1;
					default:
						return 0;
					}
				}
				if (_iobj <= Obj::Cave395) {
					print(msg(18, 179));
					return 1;
				}
				if (_iobj < Obj::Chaodin)
					return 0;
				if (_iobj <= Obj::Chaodin) {
					_stage.playSound(2542, 1, 0);
					showWindow(msg(18, 181));
					_v.chaodinDead = 1;
					_w.move(Obj::Arrow, Obj::None, 0);
					addScore(10, false, false);
					return 1;
				}
				if (_iobj == Obj::Tracker && _v.currentRoom != Obj::Village) {
					speak(1492);
					print(msg(18, 183));
					return 1;
				}
				return 0;
			}
			print(msg(18, 178));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_221 0x385FE: 227:web
int Logic::object221(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 192));
			return 1;
		case Verb::Put:
			if (_dobj == Obj::Object259) {
				if (!_w.hasAttr(Obj::Object259, kAttrOwn)) {
					if (!_v.spiderDead)
						print(msg(18, 188), name(kThe, Obj::Object259), name(kThe, Obj::Object259));
					else
						print(msg(18, 189), name(kThe, Obj::Object259), name(kThe, Obj::Object259));
					return 1;
				}
				return 0;
			}
			if (!_v.spiderDead)
				print(msg(18, 188), name(kThe, _dobj), name(kThe, _dobj));
			else
				print(msg(18, 189), name(kThe, _dobj), name(kThe, _dobj));
			return 1;
		case Verb::LookAt:
			print(msg(18, 193));
			return 1;
		case Verb::Cut:
			if (!_v.spiderDead)
				print(msg(18, 190));
			else
				print(msg(18, 191));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 192));
			return 1;
		case Verb::LookAt:
			print(msg(18, 193));
			return 1;
		case Verb::Cut:
			if (!_v.spiderDead)
				print(msg(18, 190));
			else
				print(msg(18, 191));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_222 0x38717: 228:spider
int Logic::object222(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Object259) {
				if (!_w.hasAttr(Obj::Object259, kAttrOwn)) {
					if (!_v.spiderDead)
						print(msg(18, 195));
					else
						print(msg(18, 194));
					return 1;
				}
				return 0;
			}
			if (_dobj != Obj::Salve && _dobj != Obj::JarOfMarmalade) {
				if (!_v.spiderDead)
					print(msg(18, 195));
				else
					print(msg(18, 194));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.spiderDead)
				print(msg(18, 199));
			else
				print(msg(18, 198));
			return 1;
		case Verb::LookAt:
			if (!_v.spiderDead) {
				if (!_w.hasAttr(Obj::Spider, kAttrOwn))
					print(msg(18, 205));
				else
					print(msg(18, 204));
			} else
				print(msg(18, 203));
			return 1;
		case Verb::CastIdentify:
			print(msg(18, 202));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			if (!_v.spiderDead)
				print(msg(18, 201));
			else
				print(msg(18, 200));
			return 1;
		case Verb::Cut:
		case Verb::Attack:
			if (!_v.spiderDead) {
				showWindow(msg(18, 197));
				gameOver();
			} else
				print(msg(18, 196));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_223 0x3889D: 229:pod
int Logic::object223(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 206));
			return 1;
		case Verb::LookAt:
			print(msg(18, 214), !_w.hasAttr(Obj::Pod230, kAttrOwn) ? msg(18, 216) : msg(18, 215));
			return 1;
		case Verb::Open:
			if (!_v.spiderDead)
				print(msg(18, 209));
			else
				print(msg(18, 210));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 207));
			return 1;
		case Verb::CastCold:
			print(msg(18, 208));
			return 1;
		case Verb::Cut:
			if (!_s.eventPending(14)) {
				if (!_v.spiderDead)
					print(msg(18, 212));
				else
					print(msg(18, 213));
			} else
				print(msg(18, 211));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_224 0x38991: 230:pod
int Logic::object224(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 206));
			return 1;
		case Verb::LookAt:
			print(!_w.hasAttr(Obj::Pod230, kAttrOwn) ? msg(18, 225) : msg(18, 224));
			return 1;
		case Verb::Open:
			if (!_v.spiderDead)
				print(msg(18, 209));
			else if (!_w.hasAttr(Obj::Pod230, kAttrOwn))
				print(msg(18, 222));
			else
				print(msg(18, 223));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 217));
			return 1;
		case Verb::CastCold:
			print(msg(18, 218));
			return 1;
		case Verb::Cut:
			if (_iobj == Obj::Shear104) {
				if (!_w.hasAttr(Obj::Pod230, kAttrOwn)) {
					if (!_s.eventPending(14)) {
						if (!_v.spiderDead)
							print(msg(18, 220));
						else {
							showWindow(msg(18, 221));
							take(Obj::GoldStaff);
							addScore(10, false, false);
							_w.setAttr(Obj::Pod230, kAttrOwn);
						}
					} else
						print(msg(18, 211));
				} else
					print(msg(18, 219));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_225 0x38AF1: 231:hive
int Logic::object225(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Object259)
				return 0;
			print(msg(18, 226), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.hiveBurning)
				print(msg(18, 228));
			else
				print(msg(18, 227));
			return 1;
		case Verb::LookAt:
			print(!_v.hiveBurning ? msg(18, 234) : msg(18, 233));
			return 1;
		case Verb::CastHeat:
			if (!_v.hiveBurning)
				print(msg(18, 230));
			else
				print(msg(18, 229));
			return 1;
		case Verb::CastCold:
			if (!_v.hiveBurning)
				print(msg(18, 232));
			else
				print(msg(18, 231));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_226 0x38BEB: 232:gold staff
int Logic::object226(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::GoldStaff, Obj::Pod230)) {
				if (_w.isIn(Obj::GoldStaff, Obj::ElfPrince)) {
					speak(1439);
					print(msg(18, 238));
				}
				return 1;
			}
			if (!_v.spiderDead) {
				print(msg(18, 237));
				return 1;
			}
			return run(Verb::Open, Obj::Pod229, Obj::None);
		case Verb::LookAt:
			if (!_w.isIn(Obj::GoldStaff, Obj::Pod230)) {
				if (!_w.isIn(Obj::GoldStaff, kPlayer))
					print(msg(18, 241));
				else
					print(msg(18, 240));
			} else
				print(msg(18, 239));
			return 1;
		case Verb::CastIdentify:
			print(msg(18, 236));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(18, 235));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_227 0x38DE2: 233:Campsite
int Logic::object227(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(18, 244));
		break;
	case Phase::Described:
		if (!_w.hasAttr(Obj::Campsite, kAttrOwn) && _w.hasAttr(Obj::ElfPrince, kAttrOwn) && _w.isIn(Obj::ElfPrince, Obj::Campsite)) {
			_w.setAttr(Obj::Campsite, kAttrOwn);
			printChar(11);
			showWindow(msg(18, 242));
			speak(1278);
			showWindow(msg(18, 243));
			setEvent(11, 2);
		}
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopSound(2528);
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.campsiteLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (_x.campsiteLoaded == 0 && _v.campfireStep >= 4) {
			_stage.selectPictureWindow(1);
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.setAnimationCallback(_stage.loadAnimation(pic(55, 0), 54, 0, 0), 0x38DC1);
			_x.campsiteLoaded = 1;
		}
		return _stage.drawOverlays(0x949DD, 12);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94A6D, 15);
		break;
	}
	return 0;
}

// objh_228 0x38F71: 234:campfire
int Logic::object228(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj < Obj::PoetryBook) {
				if (_dobj >= Obj::Book109 && (_dobj <= Obj::Book109 || (_dobj >= Obj::BookOfPryan && _dobj <= Obj::Handbook147)))
					print(msg(18, 246));
				else
					print(msg(18, 247), name(kThe, _dobj));
			} else if (_dobj <= Obj::PoetryBook)
				print(msg(18, 246));
			else {
				switch (_dobj) {
				case Obj::Journal169:
					print(msg(18, 246));
					break;
				case Obj::Paper:
					print(msg(18, 245));
					_w.move(Obj::Paper, Obj::None, 0);
					break;
				default:
					print(msg(18, 247), name(kThe, _dobj));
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
			print(!_w.hasAttr(Obj::Campfire, kAttrOwn) ? msg(18, 251) : msg(18, 250));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 248));
			return 1;
		case Verb::CastCold:
			print(msg(18, 249));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_229 0x39086: 235:human princess
int Logic::object229(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (!_v.princessPlaying) {
				if (_dobj < Obj::GoldStaff) {
					if (_dobj < Obj::BookOfPryan) {
						if (_dobj == Obj::Salve && !_v.princessCured)
							return run(Verb::Apply, Obj::Salve, Obj::HumanPrincess);
						speak(1446);
						print(msg(18, 254));
						return 1;
					}
					if (_dobj <= Obj::BookOfPryan) {
						if (!_v.princeJoined) {
							speak(1445);
							print(msg(18, 257));
						} else {
							_w.move(Obj::BookOfPryan, Obj::HumanPrincess, 0);
							converse(569, pic(83, 208));
							startRoomMusic(_v.currentRoom);
							setDialogFlag(32861, 2, true);
							setDialogFlag(32861, 1, false);
							setDialogFlag(32861, 3, false);
							addScore(10, false, false);
						}
					} else {
						switch (_dobj) {
						case Obj::BlueFlowers192:
							speak(1444);
							print(msg(18, 256));
							break;
						case Obj::Toadstools224:
							if (!_v.princeJoined) {
								speak(1445);
								print(msg(18, 257));
							} else if (!_w.hasAttr(Obj::Herbs, kAttrOwn))
								print(msg(18, 258));
							else {
								print(msg(18, 260), name(kThe, Obj::Toadstools224), name(kObject, Obj::Toadstools224));
								_w.move(Obj::Toadstools224, Obj::None, 0);
								_v.princessHerbsEaten++;
								if (_v.princessHerbsEaten == 4) {
									print(msg(18, 261));
									setDialogFlag(32858, 6, false);
									setDialogFlag(32864, 7, false);
									_v.princessCured = 1;
									addScore(10, true, false);
								} else if (!_v.princessCured)
									addScore(5, true, false);
								else
									addScore(10, true, false);
							}
							break;
						default:
							speak(1446);
							print(msg(18, 254));
							break;
						}
					}
					return 1;
				}
				if (_dobj <= Obj::GoldStaff) {
					speak(1443);
					print(msg(18, 255));
				} else if (_dobj < Obj::NutMeat) {
					switch (_dobj) {
					case Obj::PinkPlant:
						if (!_v.princeJoined) {
							speak(1445);
							print(msg(18, 257));
						} else if (!_w.hasAttr(Obj::Herbs, kAttrOwn))
							print(msg(18, 258));
						else {
							print(msg(18, 260), name(kThe, Obj::PinkPlant), name(kObject, Obj::PinkPlant));
							_w.move(Obj::PinkPlant, Obj::None, 0);
							_v.princessHerbsEaten++;
							if (_v.princessHerbsEaten == 4) {
								print(msg(18, 261));
								setDialogFlag(32858, 6, false);
								setDialogFlag(32864, 7, false);
								_v.princessCured = 1;
								addScore(10, true, false);
							} else if (!_v.princessCured)
								addScore(5, true, false);
							else
								addScore(10, true, false);
						}
						break;
					case Obj::Nut260:
						if (!_v.princeJoined) {
							speak(1445);
							print(msg(18, 257));
						} else if (!_w.hasAttr(Obj::Herbs, kAttrOwn))
							print(msg(18, 258));
						else
							print(msg(18, 259));
						break;
					default:
						speak(1446);
						print(msg(18, 254));
						break;
					}
				} else if (_dobj <= Obj::NutMeat) {
					if (!_v.princeJoined) {
						speak(1445);
						print(msg(18, 257));
					} else if (!_w.hasAttr(Obj::Herbs, kAttrOwn))
						print(msg(18, 258));
					else {
						print(msg(18, 260), name(kThe, Obj::NutMeat), name(kObject, Obj::NutMeat));
						_w.move(Obj::NutMeat, Obj::None, 0);
						_v.princessHerbsEaten++;
						if (_v.princessHerbsEaten == 4) {
							print(msg(18, 261));
							setDialogFlag(32858, 6, false);
							setDialogFlag(32864, 7, false);
							_v.princessCured = 1;
							addScore(10, true, false);
						} else if (!_v.princessCured)
							addScore(5, true, false);
						else
							addScore(10, true, false);
					}
				} else if (_dobj < Obj::Herbs) {
					speak(1446);
					print(msg(18, 254));
				} else if (_dobj <= Obj::Herbs) {
					if (!_v.princeJoined) {
						speak(1445);
						print(msg(18, 257));
					} else if (!_w.hasAttr(Obj::Herbs, kAttrOwn))
						print(msg(18, 258));
					else {
						print(msg(18, 260), name(kThe, Obj::Herbs), name(kObject, Obj::Herbs));
						_w.move(Obj::Herbs, Obj::None, 0);
						_v.princessHerbsEaten++;
						if (_v.princessHerbsEaten == 4) {
							print(msg(18, 261));
							setDialogFlag(32858, 6, false);
							setDialogFlag(32864, 7, false);
							_v.princessCured = 1;
							addScore(10, true, false);
						} else if (!_v.princessCured)
							addScore(5, true, false);
						else
							addScore(10, true, false);
					}
				} else if (_dobj == Obj::CrystalFragment278 && _s.eventPending(16))
					print(msg(18, 253));
				else {
					speak(1446);
					print(msg(18, 254));
				}
				return 1;
			}
			print(msg(18, 252), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(18, 276));
			if (!_v.princessPlaying) {
				print(msg(18, 278));
				if (!_v.princessCured)
					print(msg(18, 279));
				else
					printChar(46);
			} else
				print(msg(18, 277));
			return 1;
		case Verb::TalkTo:
			if (!_v.princeJoined)
				converse(566, pic(83, 208));
			else if (!_v.princessPlaying) {
				if (!_w.hasAttr(Obj::HumanPrincess, kAttrOwn)) {
					converse(567, pic(83, 208));
					_w.setAttr(Obj::HumanPrincess, kAttrOwn);
				} else
					converse(568, pic(83, 208));
				if (_v.princessPlaying) {
					print(msg(18, 275));
					startRoomMusic(_v.currentRoom);
				}
			} else {
				converse(32859, pic(83, 208));
				startRoomMusic(_v.currentRoom);
				if (!_v.princessPlaying && (_v.currentRoom == Obj::Forest268 || _v.currentRoom == Obj::Forest269
						|| _v.currentRoom == Obj::Forest267 || _v.currentRoom == Obj::TytansLair)) {
					showWindow(msg(18, 272));
					if (!_w.isIn(Obj::CrystalFragment278, kPlayer))
						showWindow(msg(18, 274));
					else {
						setEvent(16, 3);
						startRoomMusic(_v.currentRoom);
						speak(1449);
						speak(1440);
						showWindow(msg(18, 273));
					}
					goToRoom(Obj::Clearing262);
				}
			}
			return 1;
		case Verb::Listen:
			if (!_v.princessPlaying)
				print(msg(18, 270));
			else
				print(msg(18, 269));
			return 1;
		case Verb::CastIdentify:
			print(msg(18, 271));
			return 1;
		case Verb::CastHeat:
			if (!_v.princessJoined)
				print(msg(18, 266));
			else
				print(msg(18, 265));
			return 1;
		case Verb::CastCold:
			if (!_v.princessJoined)
				print(msg(18, 268));
			else
				print(msg(18, 267));
			return 1;
		case Verb::CastSwap:
			speak(((!_v.princeJoined) + 1447));
			print(msg(18, 262), !_v.princeJoined ? msg(18, 264) : msg(18, 263));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_230 0x3966B: 236:gold sword
int Logic::object230(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			speak(1450);
			print(msg(18, 282));
			return 1;
		case Verb::LookAt:
			print(msg(18, 283));
			return 1;
		case Verb::CastIdentify:
			print(msg(18, 281));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(18, 280));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_231 0x396D6: 237:flute
int Logic::object231(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			speak(1451);
			print(msg(18, 285));
			return 1;
		case Verb::LookAt:
			print(msg(18, 286));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(18, 284));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_237 0x39734: 243:ember
int Logic::object237(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 291));
			return 1;
		case Verb::Put:
			if (_iobj == Obj::Object259)
				return run(Verb::TakeWith, Obj::Ember, Obj::Object259);
			return 0;
		case Verb::LookAt:
			print(msg(18, 292));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 288));
			return 1;
		case Verb::CastCold:
			print(msg(18, 287));
			return 1;
		case Verb::TakeWith:
			if (_iobj == Obj::Object259) {
				if (!_w.isIn(Obj::Ember, Obj::Object259)) {
					print(msg(18, 290));
					_w.setIcon(Obj::Object259, pic(1, 60));
					_w.removeVerb(Obj::Object259, Verb::Listen);
					_w.move(Obj::Ember, Obj::None, 0);
					_w.setAttr(Obj::Object259, kAttrOwn);
					addScore(5, true, false);
				} else
					print(msg(18, 289));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_234 0x39867: 240:hive
int Logic::object234(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 294));
			return 1;
		case Verb::LookAt:
			print(msg(18, 295));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 293));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_235 0x398AC: 241:twigs
int Logic::object235(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 297));
			return 1;
		case Verb::LookAt:
			print(msg(18, 298));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 296));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_236 0x398F1: 242:moss
int Logic::object236(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(18, 297));
			return 1;
		case Verb::LookAt:
			print(msg(18, 300));
			return 1;
		case Verb::CastHeat:
			print(msg(18, 299));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_21 0x39936: 202:Clearing e
int Logic::exit21(bool going) {
	if (!going) {
		if (!_v.clearingPathShown)
			return Obj::None;
		return Obj::Ledge217;
	}
	if (!_v.clearingPathShown) {
		print(msg(18, 301));
		return Obj::None;
	}
	return Obj::Ledge217;
}

// exit_fn_20 0x39963: 202:Clearing n
int Logic::exit20(bool going) {
	if (!going)
		return Obj::Garden191;
	if (_w.hasAttr(Obj::ClothesLine, kAttrOwn) && _v.clothesLineRoom == Obj::Clearing202) {
		print(msg(18, 33));
		print(msg(18, 29));
		print(msg(18, 302));
		if (_v.princeJoined) {
			if (!_v.princessJoined)
				print(msg(18, 303), text(0x81472 /* waits */));
			else
				print(msg(18, 303), msg(18, 35));
			leaveParty(Obj::ElfPrince);
			if (_v.princessJoined)
				leaveParty(Obj::HumanPrincess);
		}
		_v.clothesLineRoom = Obj::Garden191;
		_stage.playSound(2567, 1, 0);
		return Obj::Garden191;
	}
	print(msg(18, 304));
	return Obj::None;
}

// event_10 0x39A49: timed event 10
int Logic::event10() {
	printChar(11);
	_stage.waitForInput(0);
	printChar(11);
	_x.event10Running = 1;
	_stage.redraw(32);
	_stage.playSound(2546, 1, 0);
	showWindow(msg(18, 305));
	showWindow(msg(18, 306));
	_x.event10Running = 0;
	converse(332, pic(83, 72));
	return 1;
}

// event_11 0x39AD2: timed event 11
int Logic::event11() {
	// It begins when the player is there
	if (_v.campfireStep == 0 && _v.currentRoom != Obj::Campsite) {
		setEvent(11, 1);
		return 0;
	}
	const int oldCampfireStep = _v.campfireStep;
	_v.campfireStep++;
	switch (oldCampfireStep) {
	case 0:
		printChar(11);
		speak(1386);
		showWindow(msg(18, 307));
		speak(1387);
		showWindow(msg(18, 308));
		speak(1388);
		showWindow(msg(18, 309));
		setDialogFlag(32841, 22, true);
		setEvent(11, 2);
		return 1;
	case 1:
		if (_v.currentRoom == Obj::Campsite)
			print(msg(18, 310));
		setEvent(11, 2);
		return 1;
	case 2:
		if (_v.currentRoom == Obj::Campsite)
			print(msg(18, 311));
		setEvent(11, 1);
		return 1;
	case 3:
		if (_v.currentRoom == Obj::Campsite)
			print(msg(18, 312));
		_w.setAttr(Obj::Campfire, kAttrOwn);
		setEvent(11, 1);
		return 1;
	case 4:
		if (_v.currentRoom == Obj::Campsite)
			print(msg(18, 313));
		_w.move(Obj::Ember, Obj::Campsite, 0);
		setEvent(12, 4);
		return 1;
	default:
		return 1;
	}
}

// event_12 0x39C37: timed event 12
int Logic::event12() {
	if (_v.currentRoom == Obj::Campsite) {
		printChar(11);
		showWindow(msg(18, 314));
		showWindow(msg(18, 315));
		showWindow(msg(18, 316));
		_w.move(Obj::HumanPrincess, Obj::Campsite, 0);
		setEvent(13, 10);
		setDialogFlag(32841, 3, false);
		setDialogFlag(32841, 6, true);
	} else
		setEvent(12, 1);
	return 1;
}

// event_13 0x3A068: timed event 13
int Logic::event13() {
	if (_v.currentRoom == Obj::Campsite) {
		printChar(11);
		showWindow(msg(18, 327));
		_stage.playMusic(50, 0);
		_stage.playCutscene(0x94B21, 10, 0x39D64);
		_stage.setMusicVolume(2528, 100);
		startRoomMusic(_v.currentRoom);
		learnSpell(Verb::CastTransportation);
		print(msg(18, 328));
		setDialogFlag(32841, 21, false);
		setDialogFlag(32841, 0, true);
	} else
		setEvent(13, 1);
	return 1;
}

// event_14 0x3A112: timed event 14
int Logic::event14() {
	if (_v.currentRoom == Obj::Maw221) {
		if (!_w.isInside(Obj::YellowPetals, kPlayer) && (!_w.hasAttr(Obj::Nut260, kAttrOwn) || !_w.isIn(Obj::Nut260, kPlayer))) {
			const int oldInsectAttackTurns = _v.insectAttackTurns;
			_v.insectAttackTurns++;
			switch (oldInsectAttackTurns) {
			case 0:
				print(!_w.isInside(Obj::YellowFlowers195, kPlayer) ? msg(18, 331) : msg(18, 330));
				setEvent(14, 1);
				_v.insectStings = 1;
				break;
			case 1:
				print(msg(18, 332));
				setEvent(14, 1);
				break;
			case 2:
				print(msg(18, 333));
				_stage.waitForInput(0);
				gameOver();
				break;
			}
		} else
			print(msg(18, 329));
		return 1;
	}
	return 0;
}

} // namespace DGate
