#include "dgate/logic/logic.h"

namespace DGate {

// objh_245 0x3B345: 251:Citadel Landing
int Logic::object245(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(19, 0));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		if (_v.previousRoom == Obj::OutsideCitadel) {
			_w.removeVerb(Obj::Citadel255, Verb::Enter);
			_w.addVerb(Obj::Citadel255, Verb::GoTo);
			_w.setDefaultVerb(Obj::Citadel255, Verb::GoTo);
		}
		break;
	case Phase::Leaving:
		if (_direction == 7) {
			_w.addVerb(Obj::Citadel255, Verb::Enter);
			_w.removeVerb(Obj::Citadel255, Verb::GoTo);
			_w.setDefaultVerb(Obj::Citadel255, Verb::Enter);
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94C5E, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94C76, 2);
		break;
	}
	return 0;
}

// objh_238 0x3B42F: 244:Citadel
int Logic::object238(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(19, 1));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		_w.removeVerb(Obj::Citadel255, Verb::Enter);
		_w.removeVerb(Obj::Citadel255, Verb::GoTo);
		_w.setDefaultVerb(Obj::Citadel255, Verb::LookAt);
		break;
	case Phase::Leaving:
		_w.removeVerb(Obj::Citadel255, Verb::GoTo);
		_w.addVerb(Obj::Citadel255, Verb::Enter);
		_w.setDefaultVerb(Obj::Citadel255, Verb::Enter);
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94C8E, 1);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94C9A, 1);
		break;
	}
	return 0;
}

// objh_239 0x3B501: 245:Fire Seal Piece
int Logic::object239(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(19, 3));
			return 1;
		case Verb::CastIdentify:
			print(msg(19, 2));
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

// objh_240 0x3B59B: 246:Outside Citadel
int Logic::object240(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(19, 4));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94CA6, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94CBE, 5);
		break;
	}
	return 0;
}

// objh_241 0x3B5F4: 247:citadel door
int Logic::object241(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::GoldStaff)
				return run(Verb::Put, Obj::GoldStaff, Obj::StaffRecess);
			if (!_w.isIn(Obj::Stone, kPlayer))
				print(msg(19, 6), name(kName, _dobj));
			else
				print(msg(19, 5), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 7));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::Stone, kPlayer))
				print(msg(19, 16));
			else
				print(msg(19, 15));
			return 1;
		case Verb::Open:
			if (!_w.isIn(Obj::Stone, kPlayer))
				print(msg(19, 10));
			else
				print(msg(19, 9));
			return 1;
		case Verb::Close:
			if (!_w.isIn(Obj::Stone, kPlayer))
				print(msg(19, 12));
			else
				print(msg(19, 11));
			return 1;
		case Verb::Enter:
			goDirection(5);
			return 1;
		case Verb::CastIdentify:
			print(msg(19, 14));
			return 1;
		case Verb::CastHeat:
			print(msg(19, 8));
			return 1;
		case Verb::CastCold:
			print(msg(19, 13));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_242 0x3B791: 248:hammer recess
int Logic::object242(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(19, 17), name(kA, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(19, 18));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_243 0x3B7F1: 249:staff recess
int Logic::object243(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::GoldStaff)
				print(msg(19, 19));
			else
				print(msg(19, 20), name(kA, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(19, 21));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_244 0x3B86F: 250:sword recess
int Logic::object244(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(19, 22), name(kA, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(19, 23));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_246 0x3B8CF: 252:pink plant
int Logic::object246(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 28));
			take(Obj::PinkPlant);
			return 1;
		case Verb::LookAt:
			print(msg(19, 26));
			return 1;
		case Verb::Eat:
			print(msg(19, 27));
			return 1;
		case Verb::CastHeat:
			print(msg(19, 25));
			return 1;
		case Verb::CastCold:
			print(msg(19, 24));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_247 0x3B94E: 253:Grove
int Logic::object247(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(19, 30));
		break;
	case Phase::Entered:
		if (!_w.hasAttr(Obj::Grove, kAttrOwn)) {
			print(msg(19, 29));
			_w.setAttr(Obj::Grove, kAttrOwn);
		}
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.groveLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (_x.groveLoaded == 0) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			_stage.loadAnimation(pic(56, 145), 25, 0, 0);
			_x.groveLoaded = 1;
		}
		return _stage.drawOverlays(0x94CFE, 3);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94D22, 3);
		break;
	}
	return 0;
}

// objh_248 0x3BA51: 254:tree
int Logic::object248(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 31));
			return 1;
		case Verb::LookAt:
			print(msg(19, 33));
			return 1;
		case Verb::Climb:
			print(msg(19, 32));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_249 0x3BA93: 255:citadel
int Logic::object249(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(text(0x814B8 /* Not likely. */));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Citadel244)
				print(msg(19, 36));
			else
				print(msg(19, 37));
			return 1;
		case Verb::Enter:
			if (_v.currentRoom == Obj::OutsideCitadel)
				goDirection(5);
			else if (_v.currentRoom == Obj::Citadel244)
				print(msg(19, 34));
			else
				print(msg(19, 35));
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

// objh_250 0x3BB43: 256:animal
int Logic::object250(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj == Obj::NutMeat)
				print(msg(19, 38));
			else if (_dobj == Obj::Nut260) {
				if (!_w.hasAttr(Obj::Nut260, kAttrOwn)) {
					showWindow(msg(19, 41));
					_stage.playSound(2531, 1, 0);
					showWindow(msg(19, 42));
					_w.move(Obj::Nut260, _v.currentRoom, 0);
				} else {
					showWindow(msg(19, 39));
					_stage.playSound(2531, 1, 0);
					showWindow(msg(19, 40));
					_w.move(Obj::NutMeat, _v.currentRoom, 0);
					_w.move(Obj::Nut260, Obj::None, 0);
					_w.setDefaultVerb(Obj::Nut257, Verb::Take);
					_v.animalFed = 1;
					if (!_v.hiveBurning)
						_v.animalFedHiveWhole = 1;
					addScore(10, false, false);
				}
			} else
				print(msg(19, 43), name(kThe | kVerb, _dobj, text(0x81146 /* do */)), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 44));
			return 1;
		case Verb::LookAt:
			print(msg(19, 48));
			return 1;
		case Verb::CastHeat:
			if (!_w.hasAttr(Obj::Animal, kAttrOwn)) {
				print(msg(19, 45));
				_w.setAttr(Obj::Animal, kAttrOwn);
			} else {
				print(msg(19, 46));
				_stage.waitForInput(0);
				gameOver();
			}
			return 1;
		case Verb::CastCold:
			print(msg(19, 47));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_251 0x3BD53: 257:nut
int Logic::object251(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::Nut260, kPlayer)) {
				if (!_v.animalFed) {
					print(msg(19, 50));
					take(Obj::Nut260);
					_w.setDefaultVerb(Obj::Nut257, Verb::LookAt);
				} else
					print(msg(19, 49));
			} else
				print(msg(19, 51));
			return 1;
		case Verb::LookAt:
			print(msg(19, 52));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_252 0x3BDED: 258:shell
int Logic::object252(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj < Obj::Salve) {
				if (_dobj == Obj::JarOfMarmalade)
					print(msg(19, 55));
				else
					print(msg(19, 56), name(kThe, _dobj));
				return 1;
			}
			if (_dobj <= Obj::Salve) {
				print(msg(19, 54));
				return 1;
			}
			if (_dobj < Obj::Ember) {
				print(msg(19, 56), name(kThe, _dobj));
				return 1;
			}
			if (_dobj <= Obj::Ember)
				return 0;
			if (_dobj == Obj::NutMeat)
				print(msg(19, 53));
			else
				print(msg(19, 56), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::Object259, kPlayer)) {
				if (!_v.hiveBurning) {
					print(msg(19, 58));
					take(Obj::Object259);
					_w.setDefaultVerb(Obj::Shell, Verb::LookAt);
				} else
					print(msg(19, 57));
			} else
				print(msg(19, 59));
			return 1;
		case Verb::LookAt:
			print(msg(19, 60));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_253 0x3BF0E: 259:
int Logic::object253(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj < Obj::Salve) {
				if (_dobj == Obj::JarOfMarmalade)
					print(msg(19, 55));
				else
					print(msg(19, 62), name(kThe, _dobj));
				return 1;
			}
			if (_dobj <= Obj::Salve) {
				print(msg(19, 61));
				return 1;
			}
			if (_dobj < Obj::Ember) {
				print(msg(19, 62), name(kThe, _dobj));
				return 1;
			}
			if (_dobj <= Obj::Ember)
				return 0;
			if (_dobj == Obj::NutMeat)
				print(msg(19, 53));
			else
				print(msg(19, 62), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj == Obj::Shell) {
				if (!_w.hasAttr(Obj::Object259, kAttrOwn)) {
					_w.move(Obj::Object259, Obj::None, 0);
					print(msg(19, 69));
				} else
					print(msg(19, 68));
				return 1;
			}
			if (!_w.hasAttr(Obj::Object259, kAttrOwn))
				return 0;
			if (_iobj < Obj::ElfChild) {
				if (_iobj < Obj::PoetryBook) {
					if (_iobj >= Obj::Book109 && (_iobj <= Obj::Book109 || (_iobj >= Obj::BookOfPryan && _iobj <= Obj::Handbook147))) {
						print(msg(19, 76));
						return 1;
					}
					return 0;
				}
				if (_iobj <= Obj::PoetryBook) {
					print(msg(19, 76));
					return 1;
				}
				if (_iobj < Obj::Paper) {
					if (_iobj == Obj::Journal169) {
						print(msg(19, 76));
						return 1;
					}
					return 0;
				}
				if (_iobj <= Obj::Paper) {
					print(msg(19, 75));
					_w.move(Obj::Paper, Obj::None, 0);
					return 1;
				}
				if (_iobj < Obj::Cook)
					return 0;
				print(msg(19, 79), name(kThe | kCapital | kVerb, _iobj, text(0x814C7 /* shy */)));
				return 1;
			}
			if (_iobj <= Obj::ElfChild) {
				speak(1381);
				print(msg(19, 80));
				return 1;
			}
			switch (_iobj) {
			case Obj::Children:
				print(msg(19, 81));
				return 1;
			case Obj::ElfPrince:
				print(msg(19, 79), name(kThe | kCapital | kVerb, Obj::ElfPrince, text(0x814C7 /* shy */)));
				return 1;
			case Obj::Web:
				print(msg(19, 77));
				return 1;
			case Obj::Spider:
				print(msg(19, 78));
				return 1;
			case Obj::Hive231:
				showWindow(msg(19, 70));
				_w.move(Obj::Ember, Obj::None, 0);
				_w.move(Obj::Object259, Obj::None, 0);
				_w.setIcon(Obj::Object259, pic(1, 59));
				_v.hiveBurning = 1;
				_stage.playSound(2548, 1, 0);
				if (!_w.isInside(Obj::YellowPetals, kPlayer)) {
					setEvent(14, 1);
					if (_w.hasAttr(Obj::Spider, kAttrOwn)) {
						showWindow(msg(19, 71));
						_v.spiderDead = 1;
					}
					addScore(10, false, false);
				} else if (_w.isIn(Obj::Nut260, kPlayer) && _w.hasAttr(Obj::Nut260, kAttrOwn)) {
					setEvent(14, 1);
					if (_w.hasAttr(Obj::Spider, kAttrOwn)) {
						showWindow(msg(19, 71));
						_v.spiderDead = 1;
					}
					addScore(10, false, false);
				} else {
					showWindow(msg(19, 72));
					if (!_w.hasAttr(Obj::Spider, kAttrOwn))
						showWindow(msg(19, 74));
					else {
						showWindow(msg(19, 73));
						_v.spiderDead = 1;
					}
				}
				return 1;
			case Obj::HumanPrincess:
				print(msg(19, 79), name(kThe | kCapital | kVerb, Obj::HumanPrincess, text(0x814C7 /* shy */)));
				return 1;
			default:
				return 0;
			}
		case Verb::LookAt:
			if (!_w.hasAttr(Obj::Object259, kAttrOwn))
				print(msg(19, 66), 0);
			else
				print(msg(19, 66), msg(19, 67));
			return 1;
		case Verb::Listen:
			print(msg(19, 65));
			return 1;
		case Verb::CastHeat:
			if (!_w.hasAttr(Obj::Object259, kAttrOwn))
				return 0;
			print(msg(19, 63));
			return 1;
		case Verb::CastCold:
			if (!_w.hasAttr(Obj::Object259, kAttrOwn))
				return 0;
			print(msg(19, 64));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_254 0x3C30C: 260:nut
int Logic::object254(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::YellowPetals)
				return 0;
			if (_dobj == Obj::Salve)
				print(msg(19, 82), text(0x814CB /* salve */));
			else if (_dobj == Obj::JarOfMarmalade)
				print(msg(19, 82), text(0x814D1 /* marmalade */));
			else if (!_w.isIn(Obj::Nut260, kPlayer))
				print(msg(19, 83), name(kThe, _dobj));
			else
				print(msg(19, 84), name(kThe | kCapital | kVerb, _dobj, text(0x81146 /* do */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 85));
			take(Obj::Nut260);
			return 1;
		case Verb::LookAt:
			print(msg(19, 87), _w.hasAttr(Obj::Nut260, kAttrOwn) ? msg(19, 89) : msg(19, 88));
			return 1;
		case Verb::Open:
			print(msg(19, 86));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_255 0x3C448: 261:nut meat
int Logic::object255(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(19, 94));
			return 1;
		case Verb::Eat:
			print(msg(19, 93));
			return 1;
		case Verb::CastHeat:
			print(msg(19, 90));
			return 1;
		case Verb::CastCold:
			print(msg(19, 91));
			return 1;
		case Verb::Smell:
			print(msg(19, 92));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_256 0x3C4E3: 262:Clearing
int Logic::object256(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(19, 98));
		break;
	case Phase::Described:
		if (_v.previousRoom == Obj::Forest267 && _w.isIn(Obj::CrystalFragment278, kPlayer) && !_s.eventPending(16)) {
			printChar(11);
			showWindow(msg(19, 95));
			_v.princessPlaying = 0;
			setEvent(16, 3);
			_w.removeVerb(Obj::HumanPrincess, Verb::Listen);
			startRoomMusic(_v.currentRoom);
			speak(1442);
			speak(1440);
			showWindow(msg(19, 96));
		}
		break;
	case Phase::Leaving:
		if (_direction == 1 && _v.citadelOpen) {
			print(msg(19, 97));
			return 1;
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94D46, 4);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94D76, 7);
		break;
	}
	return 0;
}

// objh_257 0x3C62C: 263:stump
int Logic::object257(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::CrystalFragment278)
				return 0;
			if (!_w.hasAttr(Obj::Stump, kAttrOpen))
				print(msg(19, 99), name(kThe, _dobj));
			else
				print(msg(19, 100));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 101));
			return 1;
		case Verb::LookAt:
			print(!_w.hasAttr(Obj::Stump, kAttrOpen) ? msg(19, 109) : msg(19, 108));
			return 1;
		case Verb::Open:
			if (!_v.dwarfGirlFreed)
				print(msg(19, 105));
			else if (!_w.hasAttr(Obj::Stump, kAttrOpen)) {
				print(msg(19, 107));
				_w.setAttr(Obj::Stump, kAttrOpen);
				_w.addVerb(Obj::Stump, Verb::Enter);
			} else
				print(msg(19, 106));
			return 1;
		case Verb::Close:
			if (!_w.hasAttr(Obj::Stump, kAttrOpen))
				print(msg(19, 103));
			else {
				print(msg(19, 104));
				_w.clearAttr(Obj::Stump, kAttrOpen);
				_w.removeVerb(Obj::Stump, Verb::Enter);
			}
			return 1;
		case Verb::Enter:
			print(msg(19, 102));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_258 0x3C7D8: 264:branch
int Logic::object258(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 110));
			return 1;
		case Verb::LookAt:
			print(msg(19, 111));
			return 1;
		case Verb::Open:
		case Verb::Pull:
			return run(Verb::Open, Obj::Stump, _iobj);
		case Verb::Close:
		case Verb::Push:
			return run(Verb::Close, Obj::Stump, _iobj);
		default:
			return 0;
		}
	}
	return 0;
}

// objh_259 0x3C85D: 265:forest
int Logic::object259(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(19, 112));
			if (!_v.citadelOpen && _v.currentRoom != Obj::TytansLair) {
				if (!_s.eventPending(16) && !_s.eventPending(17))
					print(msg(19, 114));
				else
					print(msg(19, 113));
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_260 0x3C8C8: 266:tytans
int Logic::object260(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj < Obj::Shear104) {
				print(msg(19, 120), name(kThe | kCapital, _dobj));
				return 1;
			}
			if (_dobj <= Obj::Shear104)
				return run(Verb::Attack, Obj::Tytans, Obj::None);
			if (_dobj == Obj::Arrow)
				print(msg(19, 119));
			else
				print(msg(19, 120), name(kThe | kCapital, _dobj));
			return 1;
		case Verb::Give:
			if (_v.currentRoom == Obj::Clearing262)
				print(msg(19, 115), name(kThe, _dobj));
			else if (!_v.princessPlaying) {
				if (_v.currentRoom == Obj::Citadel244)
					print(msg(19, 117), name(kThe, _dobj));
				else
					print(msg(19, 118), name(kThe, _dobj));
			} else
				print(msg(19, 116), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 123));
			return 1;
		case Verb::LookAt:
			if (!_s.eventPending(16) && !_s.eventPending(17)) {
				if (_v.currentRoom == Obj::TytansLair)
					print(msg(19, 131));
				else if (_v.currentRoom == Obj::Citadel244)
					print(msg(19, 132));
				else if (!_v.princessPlaying)
					print(msg(19, 134));
				else
					print(msg(19, 133));
			} else
				print(msg(19, 130));
			return 1;
		case Verb::CastIdentify:
			print(msg(19, 129));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			if (!_s.eventPending(16) && !_s.eventPending(17))
				print(msg(19, 128));
			else
				print(msg(19, 127));
			return 1;
		case Verb::CastSwap:
			if (_v.currentRoom == Obj::Citadel244)
				print(msg(19, 124));
			else if (!_s.eventPending(16) && !_s.eventPending(17))
				print(msg(19, 126));
			else
				print(msg(19, 125));
			return 1;
		case Verb::Cut:
		case Verb::Attack:
			if (!_v.princessPlaying)
				print(msg(19, 122));
			else
				print(msg(19, 121));
			_stage.waitForInput(0);
			gameOver();
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_261 0x3CC4D: 267:Forest
int Logic::object261(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_v.dwarfGirlFreed && _w.isIn(Obj::DwarfGirl, Obj::Forest267))
			print(msg(19, 135), msg(19, 136));
		else
			print(msg(19, 135), 0);
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94DCA, 7);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94E1E, 9);
		break;
	}
	return 0;
}

// objh_262 0x3CCCC: 268:Forest
int Logic::object262(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(19, 137));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		_v.tytansAttacking = 0;
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94E8A, 7);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94EDE, 9);
		break;
	}
	return 0;
}

// objh_263 0x3CD3E: 269:Forest
int Logic::object263(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(19, 138));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94F4A, 7);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94F9E, 9);
		break;
	}
	return 0;
}

// objh_264 0x3CD97: 270:tree
int Logic::object264(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 139));
			return 1;
		case Verb::LookAt:
			print(msg(19, 141));
			if (_v.princeJoined)
				print(!_v.dwarfGirlFreed ? msg(19, 143) : msg(19, 142));
			return 1;
		case Verb::Climb:
			print(msg(19, 140));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_267 0x3CE10: 273:herbs
int Logic::object267(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(19, 144));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_265 0x3CE35: 271:vines
int Logic::object265(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_v.dwarfGirlFreed && _dobj == Obj::Shear104)
				return run(Verb::Cut, Obj::Vines, Obj::Shear104);
			print(msg(19, 145), name(kThe | kCapital, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.dwarfGirlFreed && !_v.princessPlaying) {
				_v.tytansAttacking = 1;
				_stage.redraw(32);
				showWindow(msg(19, 153));
				_v.tytansAttacking = _v.dwarfGirlFreed;
			} else
				print(!_v.dwarfGirlFreed ? msg(19, 155) : msg(19, 154));
			return 1;
		case Verb::LookAt:
			print(_v.dwarfGirlFreed ? msg(19, 157) : msg(19, 156));
			return 1;
		case Verb::CastHeat:
			if (!_v.dwarfGirlFreed) {
				print(msg(19, 146));
				return 1;
			}
			return 0;
		case Verb::CastCold:
			if (!_v.dwarfGirlFreed) {
				print(msg(19, 147));
				return 1;
			}
			return 0;
		case Verb::Cut:
			if (!_v.dwarfGirlFreed) {
				if (!_v.princessPlaying) {
					_v.tytansAttacking = 1;
					_stage.redraw(32);
					_stage.waitForInput(0);
					showWindow(msg(19, 149));
					_v.tytansAttacking = 0;
				} else {
					addScore(10, false, true);
					showWindow(msg(19, 150));
					showWindow(msg(19, 151));
					_v.princessPlaying = 0;
					startRoomMusic(_v.currentRoom);
					_x.noRoomText = 1;
					_w.move(Obj::DwarfGirl, Obj::Clearing262, 0);
					goToRoom(Obj::Clearing262);
					_stage.waitForInput(0);
					converse(587, pic(84, 125));
					if (dialogFlag(32845, 1))
						setDialogFlag(32845, 2, true);
					setDialogFlag(32845, 1, false);
					showWindow(msg(19, 152));
					setEvent(18, 3);
					_v.dwarfGirlFreed = 1;
					_w.addVerb(Obj::Branch264, Verb::Pull);
					_w.addVerb(Obj::Branch264, Verb::Push);
					_w.setDefaultVerb(Obj::Branch264, Verb::Pull);
					_w.move(Obj::DwarfGirl, Obj::None, 0);
					_w.removeVerb(Obj::HumanPrincess, Verb::Listen);
					removeEvent(15);
				}
			} else
				print(msg(19, 148));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_266 0x3D10D: 272:dwarf girl
int Logic::object266(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			speak(1243);
			print(msg(19, 158));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(19, 165));
			return 1;
		case Verb::TalkTo:
			speak(586);
			print(msg(19, 166));
			return 1;
		case Verb::CastHeat:
			if (!_v.dwarfGirlFreed) {
				speak(1245);
				print(msg(19, 161));
			} else
				print(msg(19, 162));
			return 1;
		case Verb::CastCold:
			if (!_v.dwarfGirlFreed) {
				speak(1246);
				print(msg(19, 163));
			} else
				print(msg(19, 164));
			return 1;
		case Verb::CastSwap:
			if (!_v.dwarfGirlFreed) {
				speak(1244);
				print(msg(19, 159));
			} else
				print(msg(19, 160));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_268 0x3D233: 274:Tytan's Lair
int Logic::object268(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(19, 167), !_w.isIn(Obj::CrystalFragment278, Obj::Tree275) ? msg(19, 169) : msg(19, 168));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		if (_w.isIn(Obj::CrystalFragment278, Obj::Tree275))
			setDialogFlag(32845, 4, true);
		break;
	case Phase::Leaving:
		setDialogFlag(32845, 4, false);
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x9500A, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x95022, 4);
		break;
	}
	return 0;
}

// objh_269 0x3D2FF: 275:tree
int Logic::object269(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 170));
			return 1;
		case Verb::LookAt:
			print(msg(19, 172), !_w.isIn(Obj::CrystalFragment278, Obj::Tree275) ? msg(19, 174) : msg(19, 173));
			return 1;
		case Verb::Climb:
			print(msg(19, 171));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_270 0x3D375: 276:branch
int Logic::object270(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 175));
			return 1;
		case Verb::LookAt:
			print(msg(19, 176));
			return 1;
		case Verb::Climb:
			return run(Verb::Climb, Obj::Tree275, Obj::None);
		default:
			return 0;
		}
	}
	return 0;
}

// objh_271 0x3D3CC: 277:high branch
int Logic::object271(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 175));
			return 1;
		case Verb::LookAt:
			print(!_w.isIn(Obj::CrystalFragment278, Obj::Tree275) ? msg(19, 178) : msg(19, 177));
			return 1;
		case Verb::Climb:
			return run(Verb::Climb, Obj::Tree275, Obj::None);
		default:
			return 0;
		}
	}
	return 0;
}

// objh_272 0x3D43D: 278:crystal fragment, 279:crystal fragment
int Logic::object272(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(19, 186));
			return 1;
		case Verb::Put:
			if (_iobj != Obj::Tree275 && _iobj != Obj::HighBranch) {
				if (_iobj == Obj::Stump) {
					if (!_v.citadelOpen) {
						if (!_w.hasAttr(Obj::Stump, kAttrOpen))
							print(msg(19, 181));
						else {
							removeEvent(16);
							showWindow(msg(19, 182));
							_w.move(Obj::CrystalFragment278, Obj::None, 0);
							setEvent(17, 2);
							_stage.redraw(32);
							if (!_v.princessPlaying)
								showWindow(msg(19, 184));
							else
								showWindow(msg(19, 183));
							showWindow(msg(19, 185));
							addScore(10, false, false);
						}
					} else
						print(msg(19, 180));
					return 1;
				}
				return 0;
			}
			print(msg(19, 179));
			return 1;
		case Verb::LookAt:
			print(msg(19, 187));
			return 1;
		case Verb::CastRuneTransfer:
			postCommand(Verb::Transfer, _dobj, Obj::None);
			_stage.showCommand(0, Verb::Transfer, _dobj, Obj::None, Obj::None, Obj::None);
			return 1;
		case Verb::Transfer:
			if (_iobj == Obj::SteeringStone)
				return run(Verb::Transfer, Obj::SteeringStone, Obj::CrystalFragment278);
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_25 0x3D5F8: 267:Forest n
int Logic::exit25(bool going) {
	if (!going)
		return Obj::Forest268;
	if (!_v.princessPlaying) {
		print(msg(19, 189));
		return Obj::None;
	}
	return Obj::Forest268;
}

// exit_fn_24 0x3D61C: 262:Clearing n
int Logic::exit24(bool going) {
	if (!going)
		return Obj::Forest267;
	if (!_s.eventPending(17)) {
		if (!_s.eventPending(16))
			return Obj::Forest267;
		showWindow(msg(19, 190));
		gameOver();
		return Obj::None;
	}
	if (!_s.eventPending(16))
		showWindow(msg(19, 191));
	else {
		showWindow(msg(19, 190));
		gameOver();
	}
	return Obj::None;
}

// exit_fn_23 0x3D676: 262:Clearing s
int Logic::exit23(bool going) {
	if (!going)
		return Obj::OutsideCitadel;
	if (!_s.eventPending(16))
		return Obj::OutsideCitadel;
	speak(1382);
	print(msg(19, 192));
	return Obj::None;
}

// exit_fn_22 0x3D6B3: 246:Outside Citadel s
int Logic::exit22(bool going) {
	if (!going)
		return Obj::Citadel244;
	if (!_v.citadelOpen) {
		print(msg(19, 193));
		return Obj::None;
	}
	return Obj::Citadel244;
}

// event_15 0x3D6E0: timed event 15
int Logic::event15() {
	_v.princessPlaying = 0;
	startRoomMusic(_v.currentRoom);
	_w.removeVerb(Obj::HumanPrincess, Verb::Listen);
	if (_w.isInside(Obj::HumanPrincess, _v.currentRoom) || inParty(Obj::HumanPrincess)) {
		speak(2566);
		print(msg(19, 194));
	}
	if (_v.currentRoom == Obj::Forest269 || _v.currentRoom == Obj::Forest268 || _v.currentRoom == Obj::Forest267) {
		print(msg(19, 195));
		_x.noRoomText = 1;
		goToRoom(Obj::Clearing262);
	}
	return 1;
}

// event_16 0x3D788: timed event 16
int Logic::event16() {
	printChar(11);
	showWindow(msg(19, 196));
	gameOver();
	return 1;
}

// event_17 0x3D7A6: timed event 17
int Logic::event17() {
	if (_v.currentRoom == Obj::OutsideCitadel) {
		printChar(11);
		converse(638, pic(84, 125));
		showWindow(msg(19, 197));
		if (_x.roomHidden == 0) {
			_stage.selectPictureWindow(1);
			_stage.showPictures(-1, pic(56, 170), 10);
			_stage.waitForInput(0);
			showWindow(msg(19, 198));
			_x.noRoomText = 1;
		} else {
			showWindow(msg(19, 198));
			_x.noRoomText = 1;
		}
		goToRoom(Obj::Citadel244);
		speak(1441);
		showWindow(msg(19, 199));
		showWindow(msg(19, 200));
		showWindow(msg(19, 201));
		_stage.playMusic(50, 0);
		converse(520, pic(84, 0));
		startRoomMusic(_v.currentRoom);
		leaveParty(Obj::ElfPrince);
		leaveParty(Obj::HumanPrincess);
		_v.princeJoined = 0;
		_v.princessJoined = 0;
		take(Obj::CrystalFragment278);
		take(Obj::Stone);
		_w.move(Obj::ElfPrince, Obj::Citadel244, 0);
		_w.move(Obj::HumanPrincess, Obj::Citadel244, 0);
		_v.citadelOpen = 1;
		addScore(25, false, false);
		return 1;
	}
	setEvent(17, 1);
	return 0;
}

// event_18 0x3D8FE: timed event 18
int Logic::event18() {
	if (_v.currentRoom == Obj::Clearing262) {
		print(msg(19, 202), !_w.hasAttr(Obj::Stump, kAttrOpen) ? msg(19, 204) : msg(19, 203));
		_stage.waitForInput(0);
		_v.dwarfGirlReturned = 1;
		converse(633, pic(84, 125));
		showWindow(msg(19, 205));
		_w.clearAttr(Obj::Stump, kAttrOpen);
		_w.removeVerb(Obj::Stump, Verb::Enter);
		return 1;
	}
	setEvent(18, 1);
	return 0;
}

} // namespace DGate
