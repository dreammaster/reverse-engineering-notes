#include "dgate/logic/logic.h"

namespace DGate {

// objh_112 0x2F644: 116:Hand Hall
int Logic::object112(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_v.handHallWallOpen)
			print(msg(15, 0), msg(15, 1));
		else
			print(msg(15, 0), text(0x813EB /* n opening */));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x94192, 5);
	case Phase::Redrawn:
		_stage.hideOverlays(0x941CE, 17);
		break;
	}
	return 0;
}

// objh_114 0x2F6B3: 118:salve
int Logic::object114(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(15, 2), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
		case Verb::Apply:
			switch (_iobj) {
			case Obj::Statue134:
				print(msg(15, 8));
				return 1;
			case Obj::Corpse:
				print(msg(15, 9));
				return 1;
			case Obj::Spider:
				if (!_v.spiderDead)
					return 0;
				print(msg(15, 10));
				return 1;
			case Obj::HumanPrincess:
				if (!_v.princessCured) {
					print(msg(15, 7));
					return 1;
				}
				return 0;
			case Obj::DeadWorker:
				print(msg(15, 16), name(kThe | kCapital, Obj::DeadWorker), text(0x805D4 /* his */), text(0x805BF /* he */), text(0x805E1 /* him */));
				return 1;
			case Obj::DeadDwarf:
				print(msg(15, 16), name(kThe | kCapital, Obj::DeadDwarf), text(0x805D4 /* his */), text(0x805BF /* he */), text(0x805E1 /* him */));
				return 1;
			case Obj::DeadButler:
				print(msg(15, 16), name(kThe | kCapital, Obj::DeadButler), text(0x805D4 /* his */), text(0x805BF /* he */), text(0x805E1 /* him */));
				return 1;
			case Obj::DeadNanny:
				print(msg(15, 16), name(kThe | kCapital, Obj::DeadNanny), text(0x805D0 /* her */), text(0x805BB /* she */), text(0x805D0 /* her */));
				return 1;
			case Obj::Edmund:
				if (!_v.edmundCured) {
					print(msg(15, 17));
					return 1;
				}
				return 0;
			case Obj::Tracker:
				showWindow(msg(15, 13));
				showWindow(msg(15, 14));
				showWindow(msg(15, 15));
				removeEvent(39);
				addScore(10, false, false);
				_v.trackerHealed = 1;
				_w.move(Obj::Salve, Obj::None, 0);
				_w.move(Obj::Healer, Obj::None, 0);
				_w.move(Obj::Cord, Obj::Village, 0);
				if (dialogFlag(32913, 2)) {
					setDialogFlag(32913, 2, false);
					setDialogFlag(32913, 3, true);
				}
				setDialogFlag(32913, 5, false);
				return 1;
			case Obj::TigerMen:
				if (_v.currentRoom == Obj::Village)
					print(msg(15, 12));
				else
					print(msg(15, 11));
				return 1;
			case Obj::Remains463:
				print(msg(15, 6));
				return 1;
			default:
				return 0;
			}
		case Verb::LookAt:
			print(msg(15, 22));
			return 1;
		case Verb::CastIdentify:
			print(msg(15, 5));
			return 1;
		case Verb::CastHeat:
			print(msg(15, 3));
			return 1;
		case Verb::CastCold:
			print(msg(15, 4));
			return 1;
		case Verb::Use:
			if (!_s.eventPending(23)) {
				if (!_v.wristsChafed) {
					if (!_v.insectStings) {
						if (!_v.playerWounded)
							print(msg(15, 21));
						else {
							print(msg(15, 20));
							_v.playerWounded = _v.insectStings;
						}
					} else {
						print(msg(15, 19));
						_v.insectStings = 0;
					}
				} else {
					_v.wristsChafed = 0;
					print(msg(15, 18));
				}
			} else {
				print(msg(15, 17));
				if (!_v.insectStings) {
					if (!_v.playerWounded)
						print(msg(15, 21));
					else {
						print(msg(15, 20));
						_v.playerWounded = _v.insectStings;
					}
				} else {
					print(msg(15, 19));
					_v.insectStings = 0;
				}
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_146 0x2FA5E: 151:guard
int Logic::object146(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			print(msg(15, 23), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(15, 29));
			return 1;
		case Verb::TalkTo:
			print(msg(15, 28));
			return 1;
		case Verb::CastHeat:
			print(msg(15, 24));
			return 1;
		case Verb::CastCold:
			print(msg(15, 25));
			return 1;
		case Verb::CastSwap:
			print(msg(15, 26));
			return 1;
		case Verb::Cut:
		case Verb::Attack:
			showWindow(msg(15, 27));
			gameOver();
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_113 0x2FB27: 117:
int Logic::object113(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_v.handHallWallOpen)
				print(msg(15, 31), name(kThe, _dobj), name(kObject, _dobj));
			else
				print(msg(15, 30), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.handHallWallOpen)
				print(msg(15, 39));
			else
				print(msg(15, 38));
			return 1;
		case Verb::LookAt:
			if (!_v.handHallWallOpen)
				print(msg(15, 41));
			else
				print(msg(15, 40));
			return 1;
		case Verb::Open:
			if (!_v.handHallWallOpen)
				print(msg(15, 37));
			else
				print(msg(15, 36));
			return 1;
		case Verb::Close:
			if (!_v.handHallWallOpen)
				print(msg(15, 35));
			else
				print(msg(15, 34));
			return 1;
		case Verb::Enter:
		case Verb::GoThru:
			if (!_v.handHallWallOpen)
				print(msg(15, 32));
			else if (_v.currentRoom == Obj::HandHall)
				goDirection(1);
			else
				goDirection(5);
			return 1;
		case Verb::CastIdentify:
			print(msg(15, 33));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_115 0x2FCA6: 119:bloodstone hand
int Logic::object115(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 42));
			return 1;
		case Verb::LookAt:
			print(msg(15, 43));
			return 1;
		case Verb::Push:
			pressHand(_dobj);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_116 0x2FCF4: 120:umber hand
int Logic::object116(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 42));
			return 1;
		case Verb::LookAt:
			print(msg(15, 44));
			return 1;
		case Verb::Push:
			pressHand(_dobj);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_117 0x2FD42: 121:yew hand
int Logic::object117(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 42));
			return 1;
		case Verb::LookAt:
			print(msg(15, 45));
			return 1;
		case Verb::Push:
			pressHand(_dobj);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_118 0x2FD90: 122:topaz hand
int Logic::object118(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 42));
			return 1;
		case Verb::LookAt:
			print(msg(15, 46));
			return 1;
		case Verb::Push:
			pressHand(_dobj);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_119 0x2FDDE: 123:hyacinth hand
int Logic::object119(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 42));
			return 1;
		case Verb::LookAt:
			print(msg(15, 47));
			return 1;
		case Verb::Push:
			pressHand(_dobj);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_120 0x2FE2C: 124:emerald hand
int Logic::object120(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 42));
			return 1;
		case Verb::LookAt:
			print(msg(15, 48));
			return 1;
		case Verb::Push:
			pressHand(_dobj);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_121 0x2FE7A: 125:iron hand
int Logic::object121(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 42));
			return 1;
		case Verb::LookAt:
			print(msg(15, 49));
			return 1;
		case Verb::Push:
			pressHand(_dobj);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_122 0x2FEC8: 126:marble hand
int Logic::object122(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 42));
			return 1;
		case Verb::LookAt:
			print(msg(15, 50));
			return 1;
		case Verb::Push:
			pressHand(_dobj);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_123 0x2FF16: 127:opal hand
int Logic::object123(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 42));
			return 1;
		case Verb::LookAt:
			print(msg(15, 51));
			return 1;
		case Verb::Push:
			pressHand(_dobj);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_124 0x2FF64: 128:diamond hand
int Logic::object124(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 42));
			return 1;
		case Verb::LookAt:
			print(msg(15, 52));
			return 1;
		case Verb::Push:
			pressHand(_dobj);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_125 0x2FFB2: 129:ruby hand
int Logic::object125(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 42));
			return 1;
		case Verb::LookAt:
			print(msg(15, 53));
			return 1;
		case Verb::Push:
			pressHand(_dobj);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_126 0x30017: 130:door
int Logic::object126(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(15, 54), name(kName, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 55));
			return 1;
		case Verb::LookAt:
			print(msg(15, 57));
			return 1;
		case Verb::Open:
			goDirection(8);
			return 1;
		case Verb::Close:
			print(msg(15, 56));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_127 0x300A2: 131:door
int Logic::object127(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Lockpick)
				return run(Verb::Put, Obj::Lockpick, Obj::Lock132);
			print(msg(15, 54), name(kName, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 55));
			return 1;
		case Verb::LookAt:
			print(!_v.handHallDoorUnlocked ? msg(15, 63) : msg(15, 62));
			return 1;
		case Verb::Open:
			if (!_v.handHallDoorUnlocked)
				print(msg(15, 59));
			else
				goDirection(2);
			return 1;
		case Verb::Close:
			print(_v.handHallDoorUnlocked ? msg(15, 61) : msg(15, 60));
			return 1;
		case Verb::Break:
			print(msg(15, 58));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_128 0x301B5: 132:lock
int Logic::object128(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Lockpick)
				return 0;
			return run(Verb::Unlock, Obj::Lock132, _dobj);
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 65));
			return 1;
		case Verb::LookAt:
			print(msg(15, 66));
			return 1;
		case Verb::Open:
			return run(Verb::Open, Obj::Door131, _iobj);
		case Verb::Close:
			return run(Verb::Close, Obj::Door131, _iobj);
		case Verb::Break:
			print(msg(15, 64));
			return 1;
		case Verb::Unlock:
			if (_iobj == Obj::Lockpick)
				return run(Verb::Put, Obj::Lockpick, Obj::Lock132);
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_129 0x302A1: 133:Crystal Room
int Logic::object129(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_v.statueDestroyed)
			print(msg(15, 67), msg(15, 68), 0);
		else
			print(msg(15, 67), 0, msg(15, 69));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x9429A, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x942B2, 6);
		break;
	}
	return 0;
}

// objh_130 0x30325: 134:statue
int Logic::object130(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_v.statueDestroyed) {
				print(msg(15, 70), name(kThe, _dobj));
				return 1;
			}
			if (_dobj == Obj::Necklace) {
				print(msg(15, 71));
				_w.move(Obj::Necklace, _v.currentRoom, 0);
				return 1;
			}
			if (_dobj == Obj::Salve)
				return 0;
			print(msg(15, 72), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.statueDestroyed)
				print(msg(15, 74));
			else
				print(msg(15, 75));
			return 1;
		case Verb::LookAt:
			if (!_v.statueDestroyed)
				print(msg(15, 82));
			else if (!_w.isIn(Obj::Necklace, Obj::CrystalRoom))
				print(msg(15, 83), 0);
			else
				print(msg(15, 83), msg(15, 84));
			return 1;
		case Verb::Open:
			if (!_v.statueDestroyed)
				return run(Verb::Take, Obj::Statue134, Obj::None);
			print(msg(15, 76));
			return 1;
		case Verb::Close:
			if (!_v.statueDestroyed)
				return run(Verb::Take, Obj::Statue134, Obj::None);
			print(msg(15, 77));
			return 1;
		case Verb::CastIdentify:
			if (!_v.statueDestroyed)
				print(msg(15, 79));
			else
				print(msg(15, 78));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			if (!_v.statueDestroyed) {
				print(msg(15, 73));
				return 1;
			}
			return 0;
		case Verb::CastMotion:
			if (!_v.statueDestroyed) {
				_stage.busyPointer();
				_stage.selectPictureWindow(1);
				_stage.showPictures(-1, pic(51, 121), 29);
				showWindow(msg(15, 81));
				addScore(10, false, false);
				_w.move(Obj::Necklace, _v.currentRoom, 0);
				_w.setDefaultVerb(Obj::Necklace, Verb::Take);
				_v.statueDestroyed = 1;
			} else
				print(msg(15, 80));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_131 0x30587: 135:gem
int Logic::object131(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(15, 85));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Open:
		case Verb::Close:
			print(msg(15, 85));
			return 1;
		case Verb::LookAt:
			print(msg(15, 88));
			return 1;
		case Verb::CastIdentify:
			print(msg(15, 87));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(15, 86));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_132 0x30600: 136:field
int Logic::object132(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(15, 89), name(kThe, _dobj), name(kSubject | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(15, 93));
			return 1;
		case Verb::Enter:
			print(msg(15, 92));
			return 1;
		case Verb::CastIdentify:
			print(msg(15, 91));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(15, 90));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_133 0x306AF: 137:necklace
int Logic::object133(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.statueDestroyed)
				print(msg(15, 104));
			else if (!_v.crystalsOnPedestal) {
				print(msg(15, 107));
				_w.setDefaultVerb(Obj::Necklace, Verb::LookAt);
				take(Obj::Necklace);
			} else if (!_s.eventPending(9)) {
				_v.crystalsOnPedestal = 0;
				print(msg(15, 106));
				_stage.selectPictureWindow(1);
				if (_w.isIn(Obj::BookOfPryan, _v.currentRoom)) {
					if (_w.isIn(Obj::Handbook147, _v.currentRoom) && _w.isIn(Obj::CrystalGlobe, _v.currentRoom) && _x.noAnimations == 0) {
						_stage.busyPointer();
						_stage.selectPictureWindow(1);
						_x.treasureRoomLoaded = 1;
						_stage.unloadPictures();
						if (_stage.loadAnimation(pic(51, 182), 16, 1, 0) != -1) {
							if (_stage.loadAnimation(pic(51, 198), 16, 1, 0) != -1) {
								_stage.playSound(2530, 1, 0);
								_stage.animateUntilInput(0);
							}
						}
						_stage.unloadPictures();
						_x.treasureRoomLoaded = 0;
						if (_w.isIn(Obj::BookOfPryan, _v.currentRoom))
							_w.move(Obj::BookOfPryan, Obj::None, 0);
					} else
						_w.move(Obj::BookOfPryan, Obj::None, 0);
				}
				if (_w.isIn(Obj::Handbook147, _v.currentRoom))
					_w.move(Obj::Handbook147, Obj::None, 0);
				if (_w.isIn(Obj::CrystalGlobe, _v.currentRoom))
					_w.move(Obj::CrystalGlobe, Obj::None, 0);
				take(Obj::Necklace);
				_w.setDefaultVerb(Obj::Necklace, Verb::LookAt);
			} else {
				take(Obj::Necklace);
				_stage.redraw(32);
				if (_x.noAnimations == 0) {
					_stage.busyPointer();
					_stage.selectPictureWindow(1);
					_x.treasureRoomLoaded = 1;
					_stage.unloadPictures();
					if (_stage.loadAnimation(pic(51, 150), 16, 1, 0) != -1) {
						if (_stage.loadAnimation(pic(51, 166), 16, 1, 0) != -1) {
							if (_stage.loadAnimation(pic(51, 182), 16, 1, 0) != -1) {
								_stage.playSound(2530, 1, 0);
								_stage.animateUntilInput(0);
							}
						}
					}
					_stage.unloadPictures();
					_x.treasureRoomLoaded = 0;
				}
				showWindow(msg(15, 105));
				removeEvent(9);
				_v.hughBanished = 1;
				_v.crystalsOnPedestal = 0;
				_w.setDefaultVerb(Obj::Necklace, Verb::LookAt);
				addScore(15, false, false);
			}
			return 1;
		case Verb::Put:
			if (_iobj == Obj::Pedestal) {
				if (!_w.isIn(Obj::Necklace, Obj::Pedestal)) {
					showWindow(msg(15, 98));
					showWindow(msg(15, 99));
					if (!_v.hughBanished) {
						_w.move(Obj::Necklace, Obj::Pedestal, 1);
						_stage.redraw(32);
						_stage.selectPictureWindow(1);
						if (!_w.isIn(Obj::CrystalGlobe, kPlayer))
							_w.move(Obj::CrystalGlobe, _v.currentRoom, 0);
						if (!_w.isIn(Obj::BookOfPryan, kPlayer))
							_w.move(Obj::BookOfPryan, _v.currentRoom, 0);
						if (!_w.isIn(Obj::Handbook147, kPlayer))
							_w.move(Obj::Handbook147, _v.currentRoom, 0);
						if (!_w.isIn(Obj::BookOfPryan, _v.currentRoom))
							_v.crystalsOnPedestal = 1;
						else if (!_w.isIn(Obj::Handbook147, _v.currentRoom))
							_v.crystalsOnPedestal = 1;
						else if (!_w.isIn(Obj::CrystalGlobe, _v.currentRoom))
							_v.crystalsOnPedestal = 1;
						else if (_x.noAnimations == 0) {
							_stage.busyPointer();
							_stage.selectPictureWindow(1);
							_x.treasureRoomLoaded = 1;
							_stage.unloadPictures();
							if (_stage.loadAnimation(pic(51, 182), 16, -1, 0) != -1) {
								if (_stage.loadAnimation(pic(51, 198), 16, -1, 0) != -1) {
									_stage.playSound(2530, 1, 0);
									_stage.animateUntilInput(0);
								}
							}
							_stage.unloadPictures();
							_x.treasureRoomLoaded = 0;
							_v.crystalsOnPedestal = 1;
						} else
							_v.crystalsOnPedestal = 1;
						_w.setDefaultVerb(Obj::Necklace, Verb::Take);
						if (!_v.scoredCrystalsPlaced) {
							_v.scoredCrystalsPlaced = 1;
							addScore(10, false, false);
						}
					} else {
						if (_x.noAnimations == 0) {
							_stage.busyPointer();
							_stage.selectPictureWindow(1);
							_x.treasureRoomLoaded = 1;
							_stage.unloadPictures();
							if (_stage.loadAnimation(pic(51, 150), 16, -1, 0) != -1) {
								if (_stage.loadAnimation(pic(51, 166), 16, -1, 0) != -1) {
									if (_stage.loadAnimation(pic(51, 182), 16, -1, 0) != -1) {
										_stage.playSound(2530, 1, 0);
										_stage.animateUntilInput(0);
									}
								}
							}
							_stage.unloadPictures();
							_x.treasureRoomLoaded = 0;
							showWindow(msg(15, 100));
						} else
							showWindow(msg(15, 100));
						gameOver();
					}
				} else
					print(msg(15, 97));
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(15, 108));
			return 1;
		case Verb::Remove:
			if (!_w.isIn(Obj::Necklace, Obj::Pedestal))
				return 0;
			return run(Verb::Take, Obj::Necklace, Obj::None);
		case Verb::Wear:
			if (!_w.isIn(Obj::Necklace, kPlayer, 1)) {
				if (!_w.isIn(Obj::Necklace, kPlayer)) {
					if (_v.statueDestroyed && _v.currentRoom != Obj::TreasureRoom) {
						print(msg(15, 102));
						if (_w.points(Obj::Necklace) != 0)
							print(text(0x8140C /* [%d points] */), _w.points(Obj::Necklace));
						_w.setPoints(Obj::Necklace, 0);
						_w.move(Obj::Necklace, kPlayer, 1);
						return 1;
					}
					return run(Verb::Take, Obj::Necklace, Obj::None);
				}
				print(msg(15, 103));
				_w.move(Obj::Necklace, kPlayer, 1);
				return 1;
			}
			print(msg(15, 101));
			return 1;
		case Verb::CastIdentify:
			print(msg(15, 96));
			return 1;
		case Verb::CastHeat:
			if (!_w.isIn(Obj::Necklace, kPlayer, 1)) {
				if (_w.isIn(Obj::Necklace, Obj::Statue134) && !_v.statueDestroyed) {
					print(msg(15, 95));
					return 1;
				}
				return 0;
			}
			print(msg(15, 94));
			_stage.waitForInput(0);
			gameOver();
			return 1;
		case Verb::CastCold:
			if (_w.isIn(Obj::Necklace, Obj::Statue134) && !_v.statueDestroyed) {
				print(msg(15, 95));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_134 0x30F08: 138:Initiate Room
int Logic::object134(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(15, 109));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x942FA, 7);
	case Phase::Redrawn:
		_stage.hideOverlays(0x9434E, 10);
		break;
	}
	return 0;
}

// objh_135 0x30F61: 139:window
int Logic::object135(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_w.hasAttr(Obj::Shutter140, kAttrOwn))
				// The original forgets the second name and crashes
				print(msg(15, 110), name(kThe | kCapital | kVerb, _dobj, text(0x81419 /* thunk */)), name(kObject, _dobj));
			else
				print(msg(15, 111), name(kThe, _dobj), name(kThe | kCapital | kVerb, _dobj, text(0x81370 /* strike */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 113));
			return 1;
		case Verb::LookAt:
			if (!_w.hasAttr(Obj::Shutter140, kAttrOwn))
				print(msg(15, 114));
			else {
				if (_v.windowContinent == 0)
					_v.windowContinent = (_random.next() % 5) + 1;
				print(msg(15, 115), text(kContinentNames[_v.windowContinent]));
			}
			return 1;
		case Verb::Open:
			return run(Verb::Open, Obj::Shutter140, Obj::None);
		case Verb::Close:
			return run(Verb::Close, Obj::Shutter140, Obj::None);
		case Verb::GoThru:
			print(msg(15, 112));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_136 0x310F3: 140:shutter
int Logic::object136(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 119));
			return 1;
		case Verb::LookAt:
			if (_v.windowContinent == 0)
				_v.windowContinent = (_random.next() % 5) + 1;
			if (!_w.hasAttr(Obj::Shutter140, kAttrOwn))
				print(msg(15, 122), text(0x8142D /* closed */));
			else {
				print(msg(15, 122), text(0x81426 /* n open */));
				print(msg(15, 123), text(kContinentNames[_v.windowContinent]));
			}
			return 1;
		case Verb::Open:
			if (!_w.hasAttr(Obj::Table141, kAttrOwn)) {
				print(msg(15, 118));
				return 1;
			}
			if (!_w.hasAttr(Obj::Shutter140, kAttrOwn)) {
				if (_v.windowContinent == 0)
					_v.windowContinent = (_random.next() % 5) + 1;
				print(msg(15, 121), text(kContinentNames[_v.windowContinent]));
				_w.setAttr(Obj::Shutter140, kAttrOwn);
				_w.setDefaultVerb(Obj::Shutter140, Verb::Close);
				switch (_v.windowContinent) {
				case 1:
					_stage.showFrame(pic(57, 85), 6, 0);
					return 1;
				case 2:
					_stage.showFrame(pic(57, 91), 6, 0);
					return 1;
				case 3:
					_stage.showFrame(pic(57, 97), 6, 0);
					return 1;
				case 4:
					_stage.showFrame(pic(57, 103), 6, 0);
					return 1;
				case 5:
					_stage.showFrame(pic(57, 109), 6, 0);
					return 1;
				default:
					return 1;
				}
			}
			print(msg(15, 120));
			return 1;
		case Verb::Close:
			if (!_w.hasAttr(Obj::Table141, kAttrOwn)) {
				print(msg(15, 118));
				return 1;
			}
			if (!_w.hasAttr(Obj::Shutter140, kAttrOwn)) {
				print(msg(15, 116));
				return 1;
			}
			print(msg(15, 117));
			_w.setDefaultVerb(Obj::Shutter140, Verb::Open);
			_w.clearAttr(Obj::Shutter140, kAttrOwn);
			switch (_v.windowContinent) {
			case 1:
				_stage.showFrame(pic(57, 85), 6, 1);
				return 1;
			case 2:
				_stage.showFrame(pic(57, 91), 6, 1);
				return 1;
			case 3:
				_stage.showFrame(pic(57, 97), 6, 1);
				return 1;
			case 4:
				_stage.showFrame(pic(57, 103), 6, 1);
				return 1;
			case 5:
				_stage.showFrame(pic(57, 109), 6, 1);
				return 1;
			default:
				return 1;
			}
		default:
			return 0;
		}
	}
	return 0;
}

// objh_137 0x31338: 141:table
int Logic::object137(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(15, 124), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 128));
			return 1;
		case Verb::LookAt:
			print(msg(15, 129));
			return 1;
		case Verb::Push:
			_stage.playSound(2517, 1, 0);
			if (!_w.hasAttr(Obj::Table141, kAttrOwn)) {
				print(msg(15, 127));
				_w.setAttr(Obj::Table141, kAttrOwn);
			} else {
				print(msg(15, 126));
				_w.clearAttr(Obj::Table141, kAttrOwn);
			}
			return 1;
		case Verb::CastHeat:
			print(msg(15, 125));
			return 1;
		case Verb::GetOn:
			if (_w.hasAttr(Obj::Table141, kAttrOwn) && !_w.hasAttr(Obj::Shutter140, kAttrOwn))
				return run(Verb::Open, Obj::Shutter140, Obj::None);
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_138 0x3149E: 142:floating continent
int Logic::object138(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(15, 130), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 131));
			return 1;
		case Verb::LookAt:
			print(msg(15, 115), text(kContinentNames[_v.windowContinent]));
			return 1;
		case Verb::Open:
		case Verb::Close:
			print(msg(15, 132));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_139 0x31548: 143:Treasure Room
int Logic::object139(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(_v.crystalsOnPedestal ? msg(15, 135) : msg(15, 134));
		break;
	case Phase::Described:
		print(msg(15, 133));
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.treasureRoomLoaded = 0;
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x943DA, 6);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94422, 7);
		break;
	}
	return 0;
}

// objh_140 0x315EA: 144:platform
int Logic::object140(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(15, 136), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 137));
			return 1;
		case Verb::LookAt:
			print(msg(15, 139));
			return 1;
		case Verb::CastIdentify:
			print(msg(15, 138));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_141 0x31670: 145:pedestal
int Logic::object141(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Necklace)
				return 0;
			print(msg(15, 140), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 142));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::Necklace, Obj::Pedestal))
				print(msg(15, 143), 0);
			else
				print(msg(15, 143), msg(15, 144));
			return 1;
		case Verb::CastIdentify:
			print(msg(15, 141));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_057 0x31721: 60:crystal globe
int Logic::object057(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.currentRoom == Obj::StatueRoom)
				print(msg(15, 150));
			else {
				print(msg(15, 151));
				take(Obj::CrystalGlobe);
				_v.treasuresTaken++;
				if (_v.treasuresTaken > 2) {
					setEvent(9, 1);
					_stage.redraw(32);
					printChar(11);
					showWindow(msg(15, 152));
					showWindow(msg(15, 153));
					speak(1325);
					showWindow(msg(15, 154));
					removeEvent(37);
				}
			}
			return 1;
		case Verb::Put:
			if (_iobj == Obj::Statue59) {
				if (!_w.isIn(Obj::CrystalGlobe, Obj::Statue59)) {
					showWindow(msg(15, 147));
					showWindow(msg(15, 148));
					showWindow(msg(15, 149));
					_stage.showPictures(-1, pic(57, 16), 69);
					_w.move(Obj::AirSealPiece, Obj::StatueRoom, 0);
					_w.move(Obj::CrystalGlobe, Obj::Statue59, 1);
					addScore(25, false, false);
				} else
					print(msg(15, 146));
				return 1;
			}
			return 0;
		case Verb::LookAt:
			if (!_w.isIn(Obj::CrystalGlobe, Obj::TreasureRoom))
				print(msg(15, 155), text(0x81435 /* is also */));
			else
				print(msg(15, 155), msg(15, 156));
			return 1;
		case Verb::Give:
			if (_iobj == Obj::Statue59)
				return run(Verb::Put, Obj::CrystalGlobe, Obj::Statue59);
			return 0;
		case Verb::CastIdentify:
			print(msg(15, 145));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_142 0x3190F: 146:book of Pryan
int Logic::object142(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 157));
			take(Obj::BookOfPryan);
			_v.treasuresTaken++;
			if (_v.treasuresTaken > 2) {
				setEvent(9, 1);
				_stage.redraw(32);
				printChar(11);
				showWindow(msg(15, 158));
				showWindow(msg(15, 153));
				speak(1325);
				showWindow(msg(15, 154));
				removeEvent(37);
			}
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::TreasureRoom)
				print(msg(15, 159), msg(15, 160));
			else
				print(msg(15, 159), 0);
			return 1;
		case Verb::Open:
		case Verb::Read:
			if (!_w.isIn(_dobj, kPlayer))
				print(msg(15, 162), name(kThe, _dobj));
			else {
				_stage.readBook(3, -1);
				print(msg(15, 163));
			}
			return 1;
		case Verb::Close:
			print(msg(15, 161));
			return 1;
		case Verb::CastRuneTransfer:
			postCommand(Verb::Transfer, _dobj, Obj::None);
			_stage.showCommand(0, Verb::Transfer, _dobj, Obj::None, Obj::None, Obj::None);
			return 1;
		case Verb::Transfer:
			if (_iobj == Obj::SteeringStone)
				return run(Verb::Transfer, Obj::SteeringStone, Obj::BookOfPryan);
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_143 0x31AD8: 147:handbook, 148:handbook
int Logic::object143(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(15, 164));
			take(Obj::Handbook147);
			_v.treasuresTaken++;
			if (_v.treasuresTaken > 2) {
				setEvent(9, 1);
				_stage.redraw(32);
				printChar(11);
				showWindow(msg(15, 158));
				showWindow(msg(15, 153));
				speak(1325);
				showWindow(msg(15, 154));
				removeEvent(37);
			}
			return 1;
		case Verb::LookAt:
			print(msg(15, 165));
			return 1;
		case Verb::Open:
		case Verb::Read:
			if (!_w.isIn(_dobj, kPlayer))
				print(msg(15, 162), name(kThe, _dobj));
			else {
				_stage.readBook(4, -1);
				print(msg(15, 163));
			}
			return 1;
		case Verb::Close:
			print(msg(15, 161));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_145 0x31C1D: 150:treasure
int Logic::object145(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(15, 166));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_144 0x31C42: 149:treasure
int Logic::object144(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(15, 167), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::Treasure150, kPlayer)) {
				print(msg(15, 170));
				take(Obj::Treasure150);
			} else
				print(msg(15, 169));
			return 1;
		case Verb::LookAt:
			print(msg(15, 168));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_12 0x31D0A: 116:Hand Hall s
int Logic::exit12(bool going) {
	if (!going)
		return Obj::Plaza;
	if (!_v.hughBanished) {
		print(msg(15, 171));
		return Obj::None;
	}
	print(msg(15, 172));
	return Obj::Plaza;
}

// exit_fn_14 0x31D41: 143:Treasure Room s
int Logic::exit14(bool going) {
	if (!going)
		return Obj::HandHall;
	if (!_s.eventPending(9))
		return Obj::HandHall;
	print(msg(15, 173));
	return Obj::None;
}

// exit_fn_11 0x31D6A: 116:Hand Hall n
int Logic::exit11(bool going) {
	if (!going)
		return Obj::TreasureRoom;
	if (!_v.handHallWallOpen) {
		print(msg(15, 174));
		return Obj::None;
	}
	return Obj::TreasureRoom;
}

// exit_fn_13 0x31D85: 116:Hand Hall ne
int Logic::exit13(bool going) {
	if (!going)
		return Obj::CrystalRoom;
	if (!_v.handHallDoorUnlocked) {
		print(msg(15, 175));
		return Obj::None;
	}
	return Obj::CrystalRoom;
}

// event_09 0x32044: timed event 9
int Logic::event09() {
	printChar(11);
	showWindow(msg(15, 179));
	gameOver();
	return 1;
}

// event_37 0x32058: timed event 37
int Logic::event37() {
	switch (_v.currentRoom) {
	case Obj::HandHall:
		printChar(11);
		speak(1327);
		showWindow(msg(15, 181));
		gameOver();
		break;
	case Obj::CrystalRoom:
	case Obj::TreasureRoom:
		printChar(11);
		speak(1328);
		showWindow(msg(15, 182));
		gameOver();
		break;
	case Obj::InitiateRoom:
		printChar(11);
		speak(1326);
		showWindow(msg(15, 180));
		gameOver();
		break;
	}
	return 1;
}

} // namespace DGate
