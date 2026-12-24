#include "dgate/logic/logic.h"

namespace DGate {

// objh_192 0x3A20D: 198:Dragon Lair
int Logic::object192(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(17, 1));
		break;
	case Phase::Described:
		if (!_w.hasAttr(Obj::DragonLair, kAttrOwn)) {
			printChar(11);
			_stage.waitForInput(0);
			showWindow(msg(17, 0));
			converse(459, pic(84, 0));
			if (_v.zifnabInsulted)
				gameOver();
			_w.setAttr(Obj::DragonLair, kAttrOwn);
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94BA0, 3);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94BC4, 5);
		break;
	}
	return 0;
}

// objh_193 0x3A2E3: 199:dragon
int Logic::object193(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_v.currentRoom == Obj::DragonLair)
				print(msg(17, 2), name(kThe, _dobj));
			else
				print(msg(17, 3), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (_v.currentRoom == Obj::DragonLair)
				print(msg(17, 10));
			else
				print(msg(17, 11));
			return 1;
		case Verb::TalkTo:
			print(msg(17, 5));
			return 1;
		case Verb::CastIdentify:
			print(msg(17, 9));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(17, 6));
			return 1;
		case Verb::CastSwap:
			print(msg(17, 8));
			return 1;
		case Verb::CastPossession:
			print(msg(17, 7));
			return 1;
		case Verb::Tie:
			print(msg(17, 4));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_194 0x3A3EB: 200:Zifnab
int Logic::object194(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			speak(1553);
			print(msg(17, 12), name(kThe, _dobj), name(kObject, _dobj), name(kName, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(17, 17));
			return 1;
		case Verb::TalkTo:
			switch (_v.currentRoom) {
			case Obj::DragonLair:
				converse(462, pic(84, 0));
				if (_v.zifnabInsulted)
					gameOver();
				break;
			case Obj::VortexEntrance:
				if (!_v.zifnabMetAtVortex) {
					_v.zifnabMetAtVortex = 1;
					converse(540, pic(84, 0));
				} else
					converse(541, pic(84, 0));
				break;
			case Obj::DragonCave:
				_w.move(Obj::Dragon, Obj::VortexEntrance, 0);
				_w.move(Obj::Zifnab, Obj::VortexEntrance, 0);
				_w.move(Obj::BlueFlowers192, Obj::None, 0);
				_w.move(Obj::YellowFlowers195, Obj::None, 0);
				_w.move(Obj::YellowPetals, Obj::None, 0);
				_w.move(Obj::RuneBone348, Obj::None, 0);
				_w.move(Obj::RuneBone349, Obj::None, 0);
				_w.move(Obj::RuneBone350, Obj::None, 0);
				_w.move(Obj::RuneBone351, Obj::None, 0);
				_w.move(Obj::Bucket, Obj::None, 0);
				_w.move(Obj::KeyRing, Obj::None, 0);
				_w.move(Obj::Rug, Obj::None, 0);
				_w.move(Obj::Paper, Obj::None, 0);
				_x.dialogRedrawRoom = 0;
				converse(529, pic(84, 0));
				_stage.playSound(2549, 1, 0);
				_v.previousRoom = _v.currentRoom;
				_v.currentRoom = Obj::VortexEntrance;
				_w.move(kPlayer, Obj::VortexEntrance, 0);
				_stage.redraw(16);
				_v.currentRoom = _v.previousRoom;
				_w.move(kPlayer, _v.currentRoom, 0);
				goToRoom(Obj::VortexEntrance);
				break;
			}
			return 1;
		case Verb::CastIdentify:
			print(msg(17, 16));
			return 1;
		case Verb::CastHeat:
			speak(1555);
			print(msg(17, 14));
			return 1;
		case Verb::CastCold:
			speak(1556);
			print(msg(17, 15));
			return 1;
		case Verb::CastSwap:
			speak(1554);
			print(msg(17, 13));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_233 0x3A6E1: 239:black disk
int Logic::object233(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(17, 18), name(kThe, _dobj), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(17, 21));
			_w.addVerb(Obj::BlackDisk, Verb::Drop);
			if (!_w.hasAttr(Obj::BlackDisk, kAttrOwn)) {
				converse(519, pic(84, 0));
				_w.setAttr(Obj::BlackDisk, kAttrOwn);
			}
			take(Obj::BlackDisk);
			_v.blackDiskPlace = kPlayer;
			return 1;
		case Verb::Put:
		case Verb::Throw:
			if (_iobj == Obj::Maw220) {
				print(msg(17, 20));
				addScore(10, true, false);
				_w.removeVerb(Obj::BlackDisk, Verb::Drop);
				_w.move(Obj::BlackDisk, Obj::Maw221, 0);
				_v.blackDiskPlace = Obj::Maw221;
				return 1;
			}
			if (_iobj == Obj::Ledge222) {
				if (_v.currentRoom != Obj::Maw221 && (_w.type(_iobj) != 1 || _v.currentRoom != _iobj))
					return 0;
				const int done = run(Verb::Drop, Obj::BlackDisk, Obj::None);
				return done;
			}
			if (_w.type(_iobj) == 1 && _v.currentRoom == _iobj) {
				const int done = run(Verb::Drop, Obj::BlackDisk, Obj::None);
				return done;
			}
			return 0;
		case Verb::LookAt:
			print(msg(17, 23));
			return 1;
		case Verb::CastIdentify:
			print(msg(17, 19));
			return 1;
		case Verb::CastTransportation:
			if (_v.blackDiskPlace == kPlayer)
				print(msg(17, 24));
			else {
				if (_v.blackDiskPlace == Obj::Campsite)
					showWindow(msg(17, 25));
				else
					showWindow(msg(17, 26));
				goToRoom(Obj::Campsite);
				if (_v.princeJoined) {
					if (!_v.princessJoined)
						print(msg(17, 27), text(0x8146C /* joins */));
					else
						print(msg(17, 27), msg(17, 28));
					joinParty(Obj::ElfPrince);
					if (_v.princessJoined)
						joinParty(Obj::HumanPrincess);
				}
			}
			return 1;
		case Verb::Drop:
			print(msg(17, 22));
			_w.removeVerb(Obj::BlackDisk, Verb::Drop);
			_w.move(Obj::BlackDisk, _v.currentRoom, 0);
			_v.blackDiskPlace = _v.currentRoom;
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_232 0x3A9B6: 238:white disk
int Logic::object232(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(17, 29), name(kThe, _dobj), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(17, 30));
			return 1;
		case Verb::LookAt:
			print(msg(17, 33));
			return 1;
		case Verb::CastIdentify:
			print(msg(17, 19));
			return 1;
		case Verb::CastTransportation:
			if (_v.blackDiskPlace == kPlayer)
				print(msg(17, 31));
			else {
				if (!_v.scoredWhiteDisk) {
					addScore(10, false, true);
					_v.scoredWhiteDisk = 1;
				}
				if (_v.blackDiskPlace == Obj::Campsite) {
					showWindow(msg(17, 25));
					if (!inParty(Obj::ElfPrince)) {
						if (!inParty(Obj::HumanPrincess))
							goToRoom(Obj::Campsite);
						else {
							leaveParty(Obj::HumanPrincess);
							goToRoom(_v.blackDiskPlace);
						}
					} else {
						leaveParty(Obj::ElfPrince);
						if (inParty(Obj::HumanPrincess))
							leaveParty(Obj::HumanPrincess);
						goToRoom(_v.blackDiskPlace);
					}
				} else {
					showWindow(msg(17, 32));
					if (inParty(Obj::ElfPrince))
						leaveParty(Obj::ElfPrince);
					if (inParty(Obj::HumanPrincess))
						leaveParty(Obj::HumanPrincess);
					goToRoom(_v.blackDiskPlace);
				}
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_185 0x3AB10: 191:Garden
int Logic::object185(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(17, 34));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94C00, 3);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94C24, 4);
		break;
	}
	return 0;
}

// objh_187 0x3AB69: 193:blue flowers
int Logic::object187(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj < Obj::BlueFlowers192)
				print(msg(17, 36), name(kName, _dobj), name(kA, _dobj));
			else if (_dobj <= Obj::BlueFlowers192) {
				print(msg(17, 35), name(kThe, Obj::BlueFlowers192));
				_w.move(Obj::BlueFlowers192, Obj::None, 0);
			} else if (_dobj >= Obj::YellowFlowers195 && _dobj <= Obj::YellowPetals) {
				print(msg(17, 35), name(kThe, _dobj));
				_w.move(_dobj, Obj::None, 0);
			} else
				print(msg(17, 36), name(kName, _dobj), name(kA, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::BlueFlowers192, kPlayer)) {
				if (!_w.isIn(Obj::BlueFlowers192, Obj::ElfPrince)) {
					print(msg(17, 39));
					take(Obj::BlueFlowers192);
					_w.setDefaultVerb(Obj::BlueFlowers193, Verb::LookAt);
				} else
					print(msg(17, 38));
			} else
				print(msg(17, 37));
			return 1;
		case Verb::LookAt:
			print(msg(17, 40));
			return 1;
		case Verb::CastHeat:
			return run(Verb::CastHeat, Obj::BlueFlowers192, Obj::None);
		case Verb::CastCold:
			return run(Verb::CastCold, Obj::BlueFlowers192, Obj::None);
		default:
			return 0;
		}
	}
	return 0;
}

// objh_186 0x3ACE3: 192:blue flowers
int Logic::object186(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(17, 40));
			return 1;
		case Verb::CastHeat:
			if (!_w.hasAttr(Obj::BlueFlowers192, kAttrOwn)) {
				print(msg(17, 42));
				_w.setAttr(Obj::BlueFlowers192, kAttrOwn);
			} else
				print(msg(17, 43));
			return 1;
		case Verb::CastCold:
			if (!_w.hasAttr(Obj::BlueFlowers192, kAttrOwn)) {
				print(msg(17, 44));
				_w.setAttr(Obj::BlueFlowers192, kAttrOwn);
			} else
				print(msg(17, 43));
			return 1;
		case Verb::Smell:
			print(msg(17, 41));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_188 0x3AD96: 194:yellow flowers
int Logic::object188(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj < Obj::BlueFlowers192)
				print(msg(17, 36), name(kName, _dobj), name(kA, _dobj));
			else if (_dobj <= Obj::BlueFlowers192) {
				print(msg(17, 35), name(kThe, Obj::BlueFlowers192));
				_w.move(Obj::BlueFlowers192, Obj::None, 0);
			} else if (_dobj >= Obj::YellowFlowers195 && _dobj <= Obj::YellowPetals) {
				print(msg(17, 35), name(kThe, _dobj));
				_w.move(_dobj, Obj::None, 0);
			} else
				print(msg(17, 36), name(kName, _dobj), name(kA, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::YellowFlowers195, kPlayer) && !_w.isIn(Obj::YellowPetals, kPlayer) && (!_w.isIn(Obj::Nut260, kPlayer)
					|| !_w.hasAttr(Obj::Nut260, kAttrOwn))) {
				if (!_w.isIn(Obj::GoldStaff, Obj::Pod230))
					print(msg(17, 46));
				else {
					print(msg(17, 47));
					take(Obj::YellowFlowers195);
					_w.setDefaultVerb(Obj::YellowFlowers194, Verb::LookAt);
				}
			} else
				print(msg(17, 45));
			return 1;
		case Verb::LookAt:
			print(msg(17, 49));
			return 1;
		case Verb::CastHeat:
			return run(Verb::CastHeat, Obj::YellowFlowers195, Obj::None);
		case Verb::CastCold:
			return run(Verb::CastCold, Obj::YellowFlowers195, Obj::None);
		case Verb::Smell:
			print(msg(17, 48));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_189 0x3AF59: 195:yellow flowers
int Logic::object189(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj == Obj::Nut260) {
				print(msg(17, 53));
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(17, 49));
			return 1;
		case Verb::CastHeat:
			print(msg(17, 50));
			return 1;
		case Verb::CastCold:
			if (!_w.isIn(Obj::YellowFlowers195, kPlayer))
				print(msg(17, 51));
			else
				print(msg(17, 52));
			return 1;
		case Verb::Crush:
			_stage.playSound(2557, 1, 0);
			print(msg(17, 54));
			if (_v.currentRoom == Obj::Maw221 && _s.eventPending(14)) {
				removeEvent(14);
				print(msg(17, 55));
			}
			_w.move(Obj::YellowFlowers195, Obj::None, 0);
			take(Obj::YellowPetals);
			if (!_v.scoredPetalsCrushed) {
				addScore(5, true, false);
				_v.scoredPetalsCrushed = 1;
			}
			return 1;
		case Verb::Smell:
			print(msg(17, 48));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_190 0x3B0AF: 196:yellow petals
int Logic::object190(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj == Obj::Nut260) {
				_w.setAttr(Obj::Nut260, kAttrOwn);
				_w.move(Obj::YellowPetals, Obj::None, 0);
				print(msg(17, 58));
				_w.setIcon(Obj::Nut260, pic(1, 63));
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(17, 60));
			return 1;
		case Verb::CastHeat:
			print(msg(17, 57));
			return 1;
		case Verb::CastCold:
			print(msg(17, 56));
			return 1;
		case Verb::Smell:
			print(msg(17, 59));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_191 0x3B16D: 197:flowers
int Logic::object191(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj < Obj::BlueFlowers192)
				print(msg(17, 36), name(kName, _dobj), name(kA, _dobj));
			else if (_dobj <= Obj::BlueFlowers192) {
				print(msg(17, 35), name(kThe, Obj::BlueFlowers192));
				_w.move(Obj::BlueFlowers192, Obj::None, 0);
			} else if (_dobj >= Obj::YellowFlowers195 && _dobj <= Obj::YellowPetals) {
				print(msg(17, 35), name(kThe, _dobj));
				_w.move(_dobj, Obj::None, 0);
			} else
				print(msg(17, 36), name(kName, _dobj), name(kA, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(17, 63));
			return 1;
		case Verb::LookAt:
			print(msg(17, 64));
			return 1;
		case Verb::CastHeat:
			print(msg(17, 62));
			return 1;
		case Verb::CastCold:
			print(msg(17, 61));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_19 0x3B27D: 191:Garden s
int Logic::exit19(bool going) {
	if (!going)
		return Obj::Clearing202;
	if (_w.hasAttr(Obj::ClothesLine, kAttrOwn) && _v.clothesLineRoom == Obj::Garden191) {
		print(msg(17, 65));
		if (_v.princeJoined) {
			if (!_v.princessJoined)
				print(msg(17, 66), text(0x8146C /* joins */));
			else
				print(msg(17, 66), msg(17, 67));
			joinParty(Obj::ElfPrince);
			if (_v.princessJoined)
				joinParty(Obj::HumanPrincess);
		}
		_v.clothesLineRoom = Obj::Clearing202;
		_stage.playSound(2567, 1, 0);
		return Obj::Clearing202;
	}
	print(msg(17, 68));
	return Obj::None;
}

} // namespace DGate
