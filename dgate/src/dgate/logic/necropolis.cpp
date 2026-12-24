#include "dgate/logic/logic.h"

namespace DGate {

// objh_347 0x447BC: 357:Palace Landing
int Logic::object347(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(24, 6));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		if (_v.edmundJoined)
			_v.landingSeenWithEdmund = 1;
		break;
	case Phase::Leaving:
		if (!_w.hasAttr(Obj::PalaceLanding, kAttrOwn) && _direction == 2) {
			_w.setAttr(Obj::PalaceLanding, kAttrOwn);
			printChar(11);
			speak(1311);
			showWindow(msg(24, 0));
			showWindow(msg(24, 1));
			showWindow(msg(24, 2));
			_v.previousRoom = _v.currentRoom;
			_v.currentRoom = Obj::Dungeon;
			_w.move(kPlayer, Obj::Dungeon, 0);
			take(Obj::Steak);
			_v.playerChained = 1;
			_v.wristsChafed = 1;
			_v.poisonStep = 0;
			setEvent(23, 5);
			setEvent(25, 15);
			converse(858, pic(85, 129));
			_v.currentRoom = _v.previousRoom;
			_w.move(kPlayer, _v.currentRoom, 0);
			_x.noRoomText = 1;
			goToRoom(Obj::Dungeon);
			learnSpell(Verb::CastHunger);
			print(msg(24, 3));
			showWindow(msg(24, 4));
			showWindow(msg(24, 5));
			addScore(10, false, false);
			return 1;
		}
		break;
	case Phase::Redrawn:
		_stage.hideOverlays(0x961F3, 1);
		break;
	}
	return 0;
}

// objh_348 0x4499D: 358:Outside Catacombs
int Logic::object348(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(24, 11));
		break;
	case Phase::Described:
		if (!_v.edmundJoined) {
			if (!_s.eventPending(27)) {
				if (_v.deadDwarfFollowing) {
					_v.edmundJoined = 1;
					_v.edmundRejoined = 1;
					joinParty(Obj::Edmund);
					printChar(11);
					_stage.waitForInput(0);
					printChar(11);
					_stage.redraw(32);
					setDialogFlag(32877, 16, true);
					setDialogFlag(32877, 17, true);
					setDialogFlag(32877, 18, true);
					speak(1255);
					showWindow(msg(24, 10));
				}
			} else {
				printChar(11);
				showWindow(msg(24, 8));
				speak(1358);
				showWindow(msg(24, 9));
				gameOver();
			}
		} else if (!_v.dockPassageOpen && !_v.playingAsDog) {
			_v.dockPassageOpen = 1;
			printChar(11);
			speak(1254);
			showWindow(msg(24, 7));
			setDialogFlag(32877, 10, false);
			_w.setAttr(Obj::CaveLanding, kAttrLanding);
		} else if (_s.eventPending(27)) {
			printChar(11);
			showWindow(msg(24, 8));
			speak(1358);
			showWindow(msg(24, 9));
			gameOver();
		}
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		if (_direction == 1) {
			_v.mazeRow = 1;
			_v.mazeColumn = 4;
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x961FF, 8);
	case Phase::Redrawn:
		_stage.hideOverlays(0x9625F, 9);
		break;
	}
	return 0;
}

// objh_350 0x44BA6: 360:stool
int Logic::object350(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Vise) {
				print(msg(24, 12));
				_w.move(Obj::Vise, Obj::Dungeon, 0);
			} else
				print(msg(24, 13));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(24, 14));
			return 1;
		case Verb::LookAt:
			print(msg(24, 15));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_349 0x44C58: 359:door
int Logic::object349(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(24, 16), name(kName, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(24, 17));
			return 1;
		case Verb::LookAt:
			print(msg(24, 19));
			return 1;
		case Verb::Open:
			goDirection(1);
			return 1;
		case Verb::Close:
			print(msg(24, 18));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_358 0x450DF: 368:Dungeon
int Logic::object358(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(24, 20));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x962CB, 36);
	case Phase::Redrawn:
		if (!_v.playingAsDog)
			_stage.hideOverlays(0x9647B, 24);
		else
			_stage.hideOverlays(0x9659B, 26);
		break;
	}
	return 0;
}

// objh_360 0x4514D: 370:Haplo
int Logic::object360(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj < Obj::KeyRing) {
				print(msg(24, 21));
				return 1;
			}
			if (_dobj <= Obj::KeyRing)
				return 0;
			if (_dobj >= Obj::Bottle387 && _dobj <= Obj::Bottle392)
				return run(Verb::Drop, _dobj, Obj::None);
			print(msg(24, 21));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Dungeon)
				print(msg(24, 26));
			else
				print(msg(24, 27));
			return 1;
		case Verb::Smell:
			print(msg(24, 22));
			return 1;
		case Verb::Touch:
			if (_v.playingAsDog) {
				static const int kThings[] = {Obj::Bottle387, Obj::Bottle388, Obj::Bottle390, Obj::Bottle389, Obj::Bottle392, Obj::Bottle391, Obj::KeyRing};
				print(msg(24, 23));
				playAsDog(false);
				for (int i = 0; i < 7; i++)
					_w.removeVerb(kThings[i], Verb::Drop);
				_w.move(Obj::Dog, _v.currentRoom);
				_w.move(Obj::Haplo, Obj::None);
				const int first = _w.first(kPlayer, 0);
				_x.dogDropsThings = first != 0;
				for (int i = first; i;) {
					const int next = _w.next(i);
					_w.move(i, _v.currentRoom);
					i = next;
				}
				_w.setFirst(kPlayer, 0, 0);
				if (_x.dogDropsThings)
					print(msg(24, 24), name(kThe | kCapital | kVerb, first, text(0x816D0 /* slide */)),
							name(kObject | kCapital | kVerb, first, text(0x816D6 /* drop */)));
				returnThings(true);
				_v.playingAsDog = 0;
				_stage.clearHighlights();
				_stage.highlight(0x8417F);
				if (!_v.dogJoined) {
					_v.dogJoined = 1;
					print(msg(24, 25));
				}
				joinParty(Obj::Dog);
				if (_v.edmundJoined)
					joinParty(Obj::Edmund);
				if (_v.deadDwarfFollowing)
					joinParty(Obj::DeadDwarf);
				if (_v.nannyFollowing)
					joinParty(Obj::DeadNanny);
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_361 0x4545D: 371:peg
int Logic::object361(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::KeyRing) {
				print(msg(24, 28));
				_w.move(Obj::KeyRing, _v.currentRoom, 0);
				_w.clearAttr(Obj::KeyRing, kAttrOwn);
			} else
				print(msg(24, 29), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.playerChained && !_v.playingAsDog)
				print(msg(24, 30));
			else
				print(msg(24, 31));
			return 1;
		case Verb::LookAt:
			if (!_w.hasAttr(Obj::KeyRing, kAttrOwn)) {
				if (!_v.playingAsDog)
					print(msg(24, 33), msg(24, 34));
				else
					print(msg(24, 33), 0);
			} else
				print(msg(24, 32));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_356 0x45573: 366:steak
int Logic::object356(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj == Obj::Dungeon) {
				print(msg(24, 38));
				if (!_v.dogHungry) {
					print(msg(24, 39));
					_w.move(Obj::Steak, Obj::Dungeon, 0);
				} else {
					print(msg(24, 40));
					setEvent(24, 1);
					_w.move(Obj::Steak, Obj::None, 0);
					_v.dogFed = 1;
				}
				if (!_v.scoredSteakGiven) {
					_v.scoredSteakGiven = 1;
					addScore(5, true, false);
				}
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(24, 44));
			return 1;
		case Verb::Give:
			if (_iobj == Obj::Dog) {
				print(msg(24, 41));
				if (!_v.dogHungry) {
					print(msg(24, 39));
					_w.move(Obj::Steak, Obj::Dungeon, 0);
				} else {
					print(msg(24, 42));
					setEvent(24, 1);
					_w.move(Obj::Steak, Obj::None, 0);
					_v.dogFed = 1;
				}
				if (!_v.scoredSteakGiven) {
					_v.scoredSteakGiven = 1;
					addScore(5, true, false);
				}
				return 1;
			}
			return 0;
		case Verb::Eat:
			print(msg(24, 43));
			return 1;
		case Verb::CastHeat:
			if (!_w.isIn(Obj::Steak, kPlayer))
				print(msg(24, 35), ".");
			else
				print(msg(24, 35), msg(24, 36));
			return 1;
		case Verb::CastCold:
			print(msg(24, 37));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_363 0x4576C: 373:key ring
int Logic::object363(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.playingAsDog) {
				if (!_w.hasAttr(Obj::KeyRing, kAttrOwn)) {
					if (!_v.playerChained) {
						print(msg(24, 52));
						take(Obj::KeyRing);
						_w.setAttr(Obj::KeyRing, kAttrOwn);
					} else
						print(msg(24, 49));
				} else {
					print(msg(24, 53));
					take(Obj::KeyRing);
					_w.setAttr(Obj::KeyRing, kAttrOwn);
				}
			} else {
				print(_w.hasAttr(Obj::KeyRing, kAttrOwn) ? msg(24, 51) : msg(24, 50));
				_w.addVerb(_dobj, Verb::Drop);
				take(Obj::KeyRing);
				_w.setAttr(Obj::KeyRing, kAttrOwn);
			}
			return 1;
		case Verb::Put:
			if (!_v.playingAsDog)
				return 0;
			if (_iobj == Obj::Dungeon) {
				if (!_w.isIn(Obj::Haplo, Obj::Dungeon)) {
					print(msg(24, 46));
					_w.move(Obj::KeyRing, Obj::Dungeon, 0);
					return 1;
				}
				return run(Verb::Give, Obj::KeyRing, Obj::Haplo);
			}
			if (_iobj != _v.currentRoom)
				return 0;
			print(msg(24, 45), name(kThe, _dobj));
			_w.move(_dobj, _v.currentRoom, 0);
			return 1;
		case Verb::LookAt:
			print(msg(24, 54));
			return 1;
		case Verb::Give:
			if (_iobj == Obj::Haplo) {
				print(msg(24, 47));
				_w.move(Obj::KeyRing, _v.currentRoom, 0);
				return 1;
			}
			if (_iobj == Obj::Edmund) {
				showWindow(msg(24, 48));
				addScore(10, true, false);
				if (!_v.edmundCured)
					setDialogFlag(32877, 0, true);
				else {
					setDialogFlag(32877, 2, true);
					setDialogFlag(32877, 1, false);
				}
				if (dialogFlag(32878, 2))
					setDialogFlag(32878, 3, true);
				setDialogFlag(32878, 2, false);
				_v.playerChained = 0;
				_w.setAttr(Obj::Manacles383, kAttrOwn);
				_w.setAttr(Obj::Manacles384, kAttrOwn);
				_w.move(Obj::KeyRing, Obj::None, 0);
				return 1;
			}
			return 0;
		case Verb::Drop:
			if (_v.currentRoom == Obj::Dungeon)
				return run(Verb::Put, Obj::KeyRing, Obj::Dungeon);
			print(msg(24, 45), name(kThe, _dobj));
			_w.setAttr(Obj::KeyRing, kAttrOwn);
			_w.move(_dobj, _v.currentRoom, 0);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_364 0x45ABC: 374:Edmund
int Logic::object364(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (!_v.edmundDead) {
				if (_dobj == Obj::KeyRing) {
					if (!_w.hasAttr(Obj::Manacles383, kAttrOwn)) {
						if (!_v.playingAsDog)
							return run(Verb::Unlock, Obj::Manacles383, Obj::KeyRing);
						speak(1256);
						print(msg(24, 56));
						_w.setAttr(Obj::Manacles383, kAttrOwn);
						addScore(5, true, false);
						if (!_v.edmundCured)
							setDialogFlag(32877, 0, true);
						else {
							setDialogFlag(32877, 2, true);
							setDialogFlag(32877, 1, false);
						}
						return 1;
					}
					speak(1257);
					print(msg(24, 57));
					return 1;
				}
				if (!_v.edmundCured) {
					switch (_dobj) {
					case Obj::Bottle387:
					case Obj::Bottle389:
					case Obj::Bottle390:
					case Obj::Bottle391:
					case Obj::Bottle392:
						speak(1259);
						print(msg(24, 59));
						return 1;
					case Obj::Bottle388:
						if (!_v.bottleHeated) {
							if (!_s.eventPending(23))
								print(msg(24, 60), text(0x816DD /* the remainder */), text(0x816F6 /* empty */), 0);
							else
								print(msg(24, 60), text(0x816EB /* about half */), 0, 0);
						} else {
							speak(((_s.eventPending(23)) + 1260));
							if (!_s.eventPending(23))
								print(msg(24, 60), text(0x816DD /* the remainder */), text(0x816F6 /* empty */), msg(24, 61));
							else
								print(msg(24, 60), text(0x816EB /* about half */), 0, msg(24, 61));
						}
						addScore(10, true, false);
						if (!_w.hasAttr(Obj::Manacles383, kAttrOwn)) {
							setDialogFlag(32877, 1, true);
							setDialogFlag(32877, 2, false);
						} else {
							setDialogFlag(32877, 2, true);
							setDialogFlag(32877, 1, false);
						}
						setDialogFlag(32877, 0, false);
						if (!_s.eventPending(23)) {
							_v.bottleEmpty = 1;
							_w.setIcon(Obj::Bottle388, pic(1, 90));
						}
						_v.edmundCured = 1;
						setDialogFlag(32877, 6, false);
						setDialogFlag(32879, 4, false);
						removeEvent(25);
						return 1;
					default:
						speak(1262);
						print(msg(24, 62));
						return 1;
					}
				}
				speak(1258);
				print(msg(24, 58), name(kThe, _dobj));
				return 1;
			}
			print(msg(24, 55), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_v.edmundDead) {
				if (!_v.edmundCured)
					print(msg(24, 82), 0);
				else
					print(msg(24, 82), msg(24, 83));
			} else
				print(msg(24, 81));
			return 1;
		case Verb::TalkTo:
			if (!_v.edmundDead) {
				if (!_s.eventPending(28) && !_s.eventPending(27)) {
					if (!_v.edmundCured)
						converse(695, pic(85, 183));
					else
						converse(696, pic(85, 183));
				} else
					print(msg(24, 80));
			} else
				print(msg(24, 79));
			return 1;
		case Verb::CastIdentify:
			print(msg(24, 78));
			return 1;
		case Verb::CastHeat:
			if (!_v.edmundDead) {
				if (!_v.edmundCured) {
					speak(1263);
					print(msg(24, 66));
				} else {
					speak(1264);
					print(msg(24, 67));
				}
			} else
				print(msg(24, 65));
			return 1;
		case Verb::CastCold:
			if (!_v.edmundDead) {
				if (!_v.edmundCured) {
					speak(1265);
					print(msg(24, 69));
				} else {
					speak(1266);
					print(msg(24, 70));
				}
			} else
				print(msg(24, 68));
			return 1;
		case Verb::CastSwap:
			if (!_v.edmundDead) {
				if (!_v.playerChained) {
					if (!_w.hasAttr(Obj::Manacles383, kAttrOwn)) {
						_w.setAttr(Obj::Manacles383, kAttrOwn);
						print(msg(24, 73));
					} else
						print(msg(24, 74));
				} else
					print(msg(24, 72));
			} else
				print(msg(24, 71));
			return 1;
		case Verb::CastMotion:
			if (!_v.edmundDead)
				return 0;
			print(msg(24, 63));
			return 1;
		case Verb::CastHunger:
			if (!_v.edmundDead) {
				speak(1267);
				print(msg(24, 76));
			} else
				print(msg(24, 75));
			return 1;
		case Verb::CastResurrection:
			print(msg(24, 77));
			return 1;
		case Verb::Smell:
			print(msg(24, 64));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_370 0x46074: 381:cave
int Logic::object370(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(24, 86));
			return 1;
		case Verb::Open:
			print(msg(24, 84));
			return 1;
		case Verb::Close:
			print(msg(24, 85));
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

// objh_371 0x460C2: 382:palace
int Logic::object371(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(24, 87));
			return 1;
		case Verb::LookAt:
			print(msg(24, 89));
			return 1;
		case Verb::GoTo:
			if (!_v.dockPassageOpen)
				goDirection(2);
			else
				print(msg(24, 88));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_368 0x46125: 379:dishes
int Logic::object368(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(24, 90), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(24, 91));
			return 1;
		case Verb::LookAt:
			print(msg(24, 92));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_366 0x4619A: 377:chains
int Logic::object366(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			switch (_v.currentRoom) {
			case Obj::Galley:
				print(msg(24, 93));
				break;
			case Obj::Dungeon:
				print(msg(24, 94));
				break;
			}
			return 1;
		case Verb::LookAt:
			switch (_v.currentRoom) {
			case Obj::Galley:
				print(msg(24, 99));
				break;
			case Obj::Dungeon:
				print(msg(24, 98));
				break;
			}
			return 1;
		case Verb::Open:
			if (_v.currentRoom == Obj::Galley) {
				print(msg(24, 95));
				return 1;
			}
			return 0;
		case Verb::CastHeat:
		case Verb::CastCold:
			switch (_v.currentRoom) {
			case Obj::Galley:
				print(msg(24, 96));
				break;
			case Obj::Dungeon:
				print(msg(24, 97));
				break;
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_372 0x4626E: 383:manacles
int Logic::object372(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_w.hasAttr(Obj::Manacles383, kAttrOwn))
				print(msg(24, 109));
			else
				print(msg(24, 108));
			return 1;
		case Verb::CastHeat:
			if (!_w.hasAttr(Obj::Manacles383, kAttrOwn) && !_v.edmundDead) {
				print(msg(24, 100));
				return 1;
			}
			return 0;
		case Verb::CastCold:
			if (!_w.hasAttr(Obj::Manacles383, kAttrOwn) && !_v.edmundDead) {
				speak(1268);
				print(msg(24, 101));
				return 1;
			}
			return 0;
		case Verb::Unlock:
			if (!_v.playingAsDog) {
				if (_iobj == Obj::KeyRing) {
					if (!_w.isIn(Obj::KeyRing, kPlayer))
						print(msg(24, 103));
					else if (!_w.hasAttr(Obj::Manacles383, kAttrOwn)) {
						if (!_v.playerChained)
							print(msg(24, 106), text(0x81694 /* Y */));
						else
							print(msg(24, 106), msg(24, 107));
						_w.setAttr(Obj::Manacles383, kAttrOwn);
						addScore(5, true, false);
						if (!_v.edmundCured)
							setDialogFlag(32877, 0, true);
						else {
							setDialogFlag(32877, 2, true);
							setDialogFlag(32877, 1, false);
						}
					} else
						print(msg(24, 105));
					return 1;
				}
				return 0;
			}
			print(msg(24, 102));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_373 0x4643A: 384:manacles
int Logic::object373(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_v.playerChained)
				print(msg(24, 114));
			else if (!_v.playingAsDog)
				print(msg(24, 116));
			else
				print(msg(24, 115));
			return 1;
		case Verb::CastHeat:
			if (!_v.playerChained)
				return 0;
			print(msg(24, 110));
			return 1;
		case Verb::CastCold:
			if (!_v.playerChained)
				return 0;
			print(msg(24, 111));
			return 1;
		case Verb::Unlock:
			if (!_v.playingAsDog) {
				if (_iobj == Obj::KeyRing) {
					if (!_w.isIn(Obj::KeyRing, kPlayer))
						print(msg(24, 103));
					else if (!_w.hasAttr(Obj::Manacles384, kAttrOwn)) {
						print(msg(24, 113));
						addScore(5, true, false);
						_w.setAttr(Obj::Manacles384, kAttrOwn);
						if (dialogFlag(32878, 2))
							setDialogFlag(32878, 3, true);
						setDialogFlag(32878, 2, false);
						_v.playerChained = 0;
					} else
						print(msg(24, 112));
					return 1;
				}
				return 0;
			}
			print(msg(24, 102));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_355 0x465BC: 365:vise
int Logic::object355(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.playingAsDog && _v.currentRoom == Obj::Dungeon)
				print(msg(24, 128));
			else if (!_v.playerChained) {
				if (!_w.isIn(Obj::Vise, Obj::Scepter)) {
					print(msg(24, 131));
					take(Obj::Vise);
					_w.setDefaultVerb(Obj::Vise, (!_w.hasAttr(Obj::Vise, kAttrOwn)) + 75);
				} else if (!_v.headpieceLoose) {
					print(msg(24, 130));
					take(Obj::Vise);
				} else
					print(msg(24, 129));
			} else
				print(msg(24, 121));
			return 1;
		case Verb::Put:
			if (_w.type(_iobj) == 5) {
				print(msg(24, 117));
				return 1;
			}
			if (_iobj != Obj::Scepter && (_iobj != Obj::Headpiece || !_w.isIn(Obj::Headpiece, Obj::Scepter)))
				return 0;
			if (!_w.hasAttr(Obj::Vise, kAttrOwn)) {
				_w.move(Obj::Vise, Obj::Scepter, 1);
				print(msg(24, 119));
			} else
				print(msg(24, 118));
			return 1;
		case Verb::LookAt:
			print(msg(24, 132));
			return 1;
		case Verb::Open:
		case Verb::Loosen:
			if (_v.playingAsDog && _v.currentRoom == Obj::Dungeon)
				print(msg(24, 120));
			else if (_v.playerChained)
				print(msg(24, 121));
			else if (_w.hasAttr(Obj::Vise, kAttrOwn))
				print(msg(24, 122));
			else if (_w.isIn(Obj::Vise, Obj::Scepter) && !_v.headpieceLoose) {
				_v.headpieceLoose = 1;
				showWindow(msg(24, 123));
				_stage.playSound(2568, 1, 0);
				while (_stage.isSoundPlaying(2568)) {
				}
				_stage.playSound(2575, 1, 0);
				_w.setAttr(Obj::Vise, kAttrOwn);
				_w.move(Obj::Headpiece, Obj::ClockTower293);
				_w.setAttr(Obj::Headpiece, kAttrPortable);
				if (_w.isIn(Obj::Vise, kPlayer) || _w.isIn(Obj::Vise, Obj::Scepter))
					_w.setDefaultVerb(Obj::Vise, Verb::Tighten);
				addScore(10, false, false);
			} else {
				print(msg(24, 124));
				_w.setAttr(Obj::Vise, kAttrOwn);
				_w.setIcon(Obj::Vise, 350);
				if (_w.isIn(Obj::Vise, kPlayer) || _w.isIn(Obj::Vise, Obj::Scepter))
					_w.setDefaultVerb(Obj::Vise, Verb::Tighten);
			}
			return 1;
		case Verb::Close:
		case Verb::Tighten:
			if (_v.playingAsDog && _v.currentRoom == Obj::Dungeon)
				print(msg(24, 120));
			else if (!_v.playerChained) {
				if (!_w.hasAttr(Obj::Vise, kAttrOwn))
					print(msg(24, 125));
				else if (!_v.headpieceLoose) {
					print(msg(24, 127));
					_w.clearAttr(Obj::Vise, kAttrOwn);
					_w.setIcon(Obj::Vise, pic(1, 95));
					if (!_w.isIn(Obj::Vise, kPlayer)) {
						if (_w.isIn(Obj::Vise, Obj::Scepter))
							_w.setDefaultVerb(Obj::Vise, Verb::Loosen);
					} else
						_w.setDefaultVerb(Obj::Vise, Verb::Loosen);
				} else
					print(msg(24, 126));
			} else
				print(msg(24, 121));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_365 0x469CB: 375:pendant, 376:pendant
int Logic::object365(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.edmundDead) {
				if (!_v.playingAsDog) {
					speak(1270);
					print(msg(24, 138));
				} else
					print(msg(24, 137));
			} else
				print(msg(24, 136));
			return 1;
		case Verb::LookAt:
			print(msg(24, 145));
			return 1;
		case Verb::Remove:
			if (!_w.isIn(Obj::Pendant375, kPlayer))
				return run(Verb::Take, Obj::Pendant375, Obj::None);
			if (!_w.isIn(Obj::Pendant375, kPlayer, 1))
				print(msg(24, 143));
			else {
				print(msg(24, 144));
				take(Obj::Pendant375);
			}
			return 1;
		case Verb::Wear:
			if (!_v.playingAsDog) {
				if (!_w.isIn(Obj::Pendant375, kPlayer, 1)) {
					if (!_w.isIn(Obj::Pendant376, kPlayer, 1)) {
						if (!_w.isIn(Obj::Pendant375, kPlayer))
							print(msg(24, 141));
						else {
							_w.move(Obj::Pendant375, kPlayer, 1);
							print(msg(24, 142));
						}
					} else if (_dobj != Obj::Pendant376 && _dobj == Obj::Pendant375)
						print(msg(24, 139));
					else
						print(msg(24, 140));
				} else if (_dobj == Obj::Pendant376 && !_w.isIn(Obj::Pendant376, kPlayer, 1))
					print(msg(24, 139));
				else
					print(msg(24, 140));
			} else
				print(text(0x814B8 /* Not likely. */));
			return 1;
		case Verb::CastHeat:
			if (!_w.isIn(Obj::Pendant375, kPlayer)) {
				print(msg(24, 133));
				removeEvent(25);
				_v.edmundDead = 1;
				return 1;
			}
			if (!_w.isIn(Obj::Pendant375, kPlayer, 1))
				return 0;
			print(msg(24, 134));
			_stage.waitForInput(0);
			gameOver();
			return 1;
		case Verb::CastCold:
			if (!_w.isIn(Obj::Pendant375, kPlayer)) {
				speak(1269);
				print(msg(24, 135));
				return 1;
			}
			return 0;
		case Verb::CastRuneTransfer:
			postCommand(Verb::Transfer, _dobj, Obj::None);
			_stage.showCommand(0, Verb::Transfer, _dobj, Obj::None, Obj::None, Obj::None);
			return 1;
		case Verb::Transfer:
			if (_iobj == Obj::SteeringStone) {
				const int done = run(Verb::Transfer, Obj::SteeringStone, Obj::Pendant375);
				return done;
			}
			if (_iobj == Obj::Globe) {
				const int done = run(Verb::Transfer, Obj::Globe, Obj::Pendant375);
				return done;
			}
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_351 0x46CC8: 361:Colossus Room
int Logic::object351(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(24, 147));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		_x.colossusRoomFlag = 1;
		_v.dogTracking = 0;
		_v.trackingAsDog = 0;
		break;
	case Phase::Described:
		if (!_v.scoredColossusRoom) {
			_v.scoredColossusRoom = 1;
			addScore(10, true, false);
		}
		break;
	case Phase::Leaving:
		if (!_v.playingAsDog)
			return 0;
		print(msg(24, 146));
		return 1;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x966D4, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x966EC, 4);
		break;
	case Phase::HideRoom:
		if (!_v.playingAsDog)
			return 0;
		print(msg(24, 146));
		break;
	}
	return 0;
}

// objh_352 0x46DB1: 362:colossus
int Logic::object352(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Headpiece)
				return run(Verb::Put, Obj::Headpiece, Obj::Rune364);
			print(msg(24, 148), name(kThe, _dobj), name(kSubject | kVerb, _dobj, text(0x81146 /* do */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(24, 149));
			return 1;
		case Verb::LookAt:
			print(msg(24, 154));
			if (!_s.eventPending(27))
				print(msg(24, 156));
			else
				print(msg(24, 155));
			return 1;
		case Verb::CastIdentify:
			print(msg(24, 151), !_v.colossusRuneFixed ? msg(24, 153) : msg(24, 152));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(24, 150));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_353 0x46EE1: 363:Stone Seal Piece
int Logic::object353(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(_dobj, Obj::EarthSpire)) {
				print(msg(24, 160));
				take(Obj::StoneSealPiece);
			} else
				print(msg(24, 159));
			return 1;
		case Verb::LookAt:
			print(msg(24, 158));
			return 1;
		case Verb::CastIdentify:
			print(msg(24, 157));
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

// objh_354 0x46FB2: 364:rune
int Logic::object354(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Headpiece)
				return 0;
			print(msg(24, 161), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(24, 168));
			if (!_s.eventPending(27))
				print(msg(24, 171));
			else if (!_w.isIn(Obj::Hole, _v.currentRoom))
				print(msg(24, 169));
			else
				print(msg(24, 170));
			return 1;
		case Verb::CastIdentify:
			if (!_v.colossusRuneFixed)
				print(msg(24, 163));
			else
				print(msg(24, 164));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(24, 162));
			return 1;
		case Verb::CastUnravelIllusion:
			if (!_w.isIn(Obj::Hole, _v.currentRoom) && !_v.colossusRuneFixed) {
				printChar(11);
				_w.move(Obj::Hole, _v.currentRoom, 0);
				showWindow(msg(24, 166));
				showWindow(msg(24, 167));
				addScore(10, false, false);
			} else
				print(msg(24, 165));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_367 0x4715B: 378:lava pool
int Logic::object367(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_w.hasAttr(Obj::LavaPool, kAttrOwn)) {
				print(msg(24, 172));
				_w.setAttr(Obj::LavaPool, kAttrOwn);
			} else {
				print(msg(24, 173), name(kThe, _dobj), name(kSubject | kVerb, _dobj, text(0x81598 /* sink */)), name(kSubject | kVerb, _dobj,
						text(0x8159D /* were */)));
				_w.move(_dobj, Obj::None, 0);
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(24, 175));
			return 1;
		case Verb::LookAt:
			print(msg(24, 176));
			return 1;
		case Verb::Enter:
			print(msg(24, 174));
			_stage.waitForInput(0);
			gameOver();
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_362 0x4727D: 372:altar
int Logic::object362(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_w.isIn(Obj::StoneSealPiece, _v.currentRoom))
				print(msg(24, 178), name(kA, _dobj), name(kObject, _dobj), name(kObject, _dobj));
			else
				print(msg(24, 177));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(24, 179), !_w.isIn(Obj::StoneSealPiece, _v.currentRoom) ? msg(24, 181) : msg(24, 180));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_369 0x4735F: 380:chair
int Logic::object369(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_w.isIn(_dobj, kPlayer))
				return 0;
			print(msg(24, 182), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(24, 184));
			return 1;
		case Verb::LookAt:
			print(msg(24, 186));
			return 1;
		case Verb::SitOn:
			print(msg(24, 183));
			return 1;
		case Verb::Smell:
			print(msg(24, 185));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_357 0x47416: 367:hole
int Logic::object357(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Headpiece)
				return 0;
			print(msg(24, 187), name(kThe | kCapital | kVerb, _dobj, text(0x81146 /* do */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(24, 188));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_374 0x4748A: 385:Banquet Hall
int Logic::object374(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(24, 189));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x9671C, 6);
	case Phase::Redrawn:
		_stage.hideOverlays(0x96764, 8);
		break;
	}
	return 0;
}

// objh_375 0x474E3: 386:bar
int Logic::object375(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (isBottle(_dobj)) {
				print(msg(24, 190));
				_w.move(_dobj, Obj::Bar386, 1);
			} else {
				print(msg(24, 191));
				_w.move(Obj::KeyRing, _v.currentRoom);
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(24, 192));
			return 1;
		case Verb::LookAt:
			print(msg(24, 193));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_376 0x475B0: 387:bottle
int Logic::object376(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Water)
				return 0;
			print(msg(24, 194), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			return takeBottle();
		case Verb::Put:
			if (_v.playingAsDog && _iobj == _v.currentRoom)
				return run(Verb::Drop, _dobj, Obj::None);
			return 0;
		case Verb::LookAt:
			print(!_v.playingAsDog ? msg(24, 207) : msg(24, 206));
			return 1;
		case Verb::Open:
			print(msg(24, 195));
			return 1;
		case Verb::Close:
			print(msg(24, 196));
			return 1;
		case Verb::CastHeat:
			print(msg(24, 198));
			_w.setAttr(Obj::Bottle387, kAttrOwn);
			return 1;
		case Verb::CastCold:
			print(msg(24, 197));
			_w.clearAttr(Obj::Bottle387, kAttrOwn);
			return 1;
		case Verb::Drop:
			if (_v.currentRoom == Obj::BanquetHall)
				return run(Verb::Put, _dobj, Obj::Bar386);
			print(msg(24, 45), name(kThe, _dobj));
			_w.move(_dobj, _v.currentRoom, 0);
			_w.removeVerb(_dobj, Verb::Drop);
			return 1;
		case Verb::Smell:
			print(msg(24, 199));
			return 1;
		case Verb::Drink:
			if (!_v.playingAsDog) {
				if (!_w.isIn(_dobj, kPlayer))
					print(msg(24, 201));
				else {
					_stage.playSound(2583, 1, 0);
					if (!_w.hasAttr(_dobj, kAttrOwn))
						print(msg(24, 202), name(kThe, _dobj));
					else
						print(msg(24, 203), name(kThe, _dobj));
				}
			} else
				print(msg(24, 200));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_377 0x478C2: 388:bottle
int Logic::object377(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Water)
				return 0;
			print(msg(24, 194), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.playingAsDog)
				return 0;
			if (haveAnyBottle())
				print(msg(24, 204));
			else {
				print(_w.isIn(_dobj, Obj::Bar386) ? msg(24, 205) : msg(24, 224));
				take(_dobj);
			}
			_w.addVerb(_dobj, Verb::Drop);
			return 1;
		case Verb::Put:
			if (_v.playingAsDog && _iobj == _v.currentRoom)
				return run(Verb::Drop, _dobj, Obj::None);
			return 0;
		case Verb::LookAt:
			if (!_v.bottleEmpty) {
				if (!_v.playingAsDog)
					print(msg(24, 225));
				else
					print(msg(24, 206));
			} else
				print(msg(24, 226));
			return 1;
		case Verb::Open:
			print(msg(24, 195));
			return 1;
		case Verb::Close:
			print(msg(24, 209));
			return 1;
		case Verb::CastIdentify:
			if (!_v.bottleWaterNulled)
				return 0;
			print(msg(24, 212));
			return 1;
		case Verb::CastHeat:
			if (_v.edmundCured && !_s.eventPending(23)) {
				if (!_v.bottleEmpty) {
					print(msg(24, 210));
					return 1;
				}
				return 0;
			}
			print(msg(24, 198));
			_v.bottleHeated = 1;
			return 1;
		case Verb::CastCold:
			if (_v.edmundCured && !_s.eventPending(23)) {
				if (!_v.bottleEmpty)
					print(msg(24, 208));
				else
					_v.bottleHeated = 0;
			} else
				print(msg(24, 197));
			return 1;
		case Verb::CastNullWater:
			if (!_v.bottleEmpty) {
				if (!_v.bottleWaterNulled) {
					print(msg(24, 215));
					_v.bottleWaterNulled = 1;
					addScore(10, true, false);
				} else
					print(msg(24, 214));
			} else
				print(msg(24, 213));
			return 1;
		case Verb::Drop:
			if (_v.currentRoom == Obj::BanquetHall)
				return run(Verb::Put, _dobj, Obj::Bar386);
			print(msg(24, 45), name(kThe, _dobj));
			_w.move(_dobj, _v.currentRoom, 0);
			_w.removeVerb(_dobj, Verb::Drop);
			return 1;
		case Verb::Smell:
			if (!_v.bottleEmpty)
				print(msg(24, 199));
			else
				print(msg(24, 211));
			return 1;
		case Verb::Drink:
			if (!_v.playingAsDog) {
				if (!_w.isIn(Obj::Bottle388, kPlayer))
					print(msg(24, 201));
				else if (!_s.eventPending(23)) {
					if (!_v.bottleEmpty) {
						if (!_v.edmundCured)
							print(msg(24, 220));
						else if (!_v.bottleWaterNulled)
							print(msg(24, 221));
						else {
							if (!_s.eventPending(29)) {
								_stage.playSound(2583, 1, 0);
								print(msg(24, 223));
								_v.partyCount = 0;
								_stage.drawParty(0, false);
								_v.partyList[0].picture = 0;
								_v.partyList[0].object = 0;
							} else
								print(msg(24, 222));
							setEvent(29, 10);
						}
					} else
						print(msg(24, 219));
				} else {
					_stage.playSound(2583, 1, 0);
					if (!_v.edmundCured)
						showWindow(msg(24, 216));
					else
						showWindow(msg(24, 217));
					showWindow(msg(24, 218));
					setDialogFlag(32877, 5, false);
					setDialogFlag(32877, 14, false);
					setDialogFlag(32877, 7, false);
					setDialogFlag(32877, 19, true);
					if (_v.edmundCured) {
						_v.bottleEmpty = 1;
						_w.setIcon(Obj::Bottle388, pic(1, 90));
					}
					removeEvent(23);
					addScore(10, true, false);
				}
			} else
				print(msg(24, 200));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_378 0x47DFC: 389:bottle
int Logic::object378(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(24, 194), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			return takeBottle();
		case Verb::Put:
			if (_v.playingAsDog && _iobj == _v.currentRoom)
				return run(Verb::Drop, _dobj, Obj::None);
			return 0;
		case Verb::LookAt:
			if (!_v.playingAsDog)
				print(msg(24, 227));
			else
				print(msg(24, 206));
			return 1;
		case Verb::Open:
			print(msg(24, 195));
			return 1;
		case Verb::Close:
			print(msg(24, 196));
			return 1;
		case Verb::CastHeat:
			print(msg(24, 198));
			_w.setAttr(Obj::Bottle389, kAttrOwn);
			return 1;
		case Verb::CastCold:
			print(msg(24, 197));
			_w.clearAttr(Obj::Bottle389, kAttrOwn);
			return 1;
		case Verb::Drop:
			if (_v.currentRoom == Obj::BanquetHall)
				return run(Verb::Put, _dobj, Obj::Bar386);
			print(msg(24, 45), name(kThe, _dobj));
			_w.move(_dobj, _v.currentRoom, 0);
			_w.removeVerb(_dobj, Verb::Drop);
			return 1;
		case Verb::Smell:
			print(msg(24, 199));
			return 1;
		case Verb::Drink:
			if (!_v.playingAsDog) {
				if (!_w.isIn(_dobj, kPlayer))
					print(msg(24, 201));
				else {
					_stage.playSound(2583, 1, 0);
					if (!_w.hasAttr(_dobj, kAttrOwn))
						print(msg(24, 202), name(kThe, _dobj));
					else
						print(msg(24, 203), name(kThe, _dobj));
				}
			} else
				print(msg(24, 200));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_379 0x480FC: 390:bottle
int Logic::object379(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(24, 194), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			return takeBottle();
		case Verb::Put:
			if (_v.playingAsDog && _iobj == _v.currentRoom)
				return run(Verb::Drop, _dobj, Obj::None);
			return 0;
		case Verb::LookAt:
			if (!_v.playingAsDog)
				print(msg(24, 228));
			else
				print(msg(24, 206));
			return 1;
		case Verb::Open:
			print(msg(24, 195));
			return 1;
		case Verb::Close:
			print(msg(24, 196));
			return 1;
		case Verb::CastHeat:
			print(msg(24, 198));
			_w.setAttr(Obj::Bottle390, kAttrOwn);
			return 1;
		case Verb::CastCold:
			print(msg(24, 197));
			_w.clearAttr(Obj::Bottle390, kAttrOwn);
			return 1;
		case Verb::Drop:
			if (_v.currentRoom == Obj::BanquetHall)
				return run(Verb::Put, _dobj, Obj::Bar386);
			print(msg(24, 45), name(kThe, _dobj));
			_w.move(_dobj, _v.currentRoom, 0);
			_w.removeVerb(_dobj, Verb::Drop);
			return 1;
		case Verb::Smell:
			print(msg(24, 199));
			return 1;
		case Verb::Drink:
			if (!_v.playingAsDog) {
				if (!_w.isIn(_dobj, kPlayer))
					print(msg(24, 201));
				else {
					_stage.playSound(2583, 1, 0);
					if (!_w.hasAttr(_dobj, kAttrOwn))
						print(msg(24, 202), name(kThe, _dobj));
					else
						print(msg(24, 203), name(kThe, _dobj));
				}
			} else
				print(msg(24, 200));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_380 0x483FC: 391:bottle
int Logic::object380(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(24, 194), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			return takeBottle();
		case Verb::Put:
			if (_v.playingAsDog && _iobj == _v.currentRoom)
				return run(Verb::Drop, _dobj, Obj::None);
			return 0;
		case Verb::LookAt:
			if (!_v.playingAsDog)
				print(msg(24, 229));
			else
				print(msg(24, 206));
			return 1;
		case Verb::Open:
			print(msg(24, 195));
			return 1;
		case Verb::Close:
			print(msg(24, 196));
			return 1;
		case Verb::CastHeat:
			print(msg(24, 198));
			_w.setAttr(Obj::Bottle391, kAttrOwn);
			return 1;
		case Verb::CastCold:
			print(msg(24, 197));
			_w.clearAttr(Obj::Bottle391, kAttrOwn);
			return 1;
		case Verb::Drop:
			if (_v.currentRoom == Obj::BanquetHall)
				return run(Verb::Put, _dobj, Obj::Bar386);
			print(msg(24, 45), name(kThe, _dobj));
			_w.move(_dobj, _v.currentRoom, 0);
			_w.removeVerb(_dobj, Verb::Drop);
			return 1;
		case Verb::Smell:
			print(msg(24, 199));
			return 1;
		case Verb::Drink:
			if (!_v.playingAsDog) {
				if (!_w.isIn(_dobj, kPlayer))
					print(msg(24, 201));
				else {
					_stage.playSound(2583, 1, 0);
					if (!_w.hasAttr(_dobj, kAttrOwn))
						print(msg(24, 202), name(kThe, _dobj));
					else
						print(msg(24, 203), name(kThe, _dobj));
				}
			} else
				print(msg(24, 200));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_381 0x486FC: 392:bottle
int Logic::object381(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(24, 194), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			return takeBottle();
		case Verb::Put:
			if (_v.playingAsDog && _iobj == _v.currentRoom)
				return run(Verb::Drop, _dobj, Obj::None);
			return 0;
		case Verb::LookAt:
			if (!_v.playingAsDog)
				print(msg(24, 230));
			else
				print(msg(24, 206));
			return 1;
		case Verb::Open:
			print(msg(24, 195));
			return 1;
		case Verb::Close:
			print(msg(24, 196));
			return 1;
		case Verb::CastHeat:
			print(msg(24, 198));
			_w.setAttr(Obj::Bottle392, kAttrOwn);
			return 1;
		case Verb::CastCold:
			print(msg(24, 197));
			_w.clearAttr(Obj::Bottle392, kAttrOwn);
			return 1;
		case Verb::Drop:
			if (_v.currentRoom == Obj::BanquetHall)
				return run(Verb::Put, _dobj, Obj::Bar386);
			print(msg(24, 45), name(kThe, _dobj));
			_w.move(_dobj, _v.currentRoom, 0);
			_w.removeVerb(_dobj, Verb::Drop);
			return 1;
		case Verb::Smell:
			print(msg(24, 199));
			return 1;
		case Verb::Drink:
			if (!_v.playingAsDog) {
				if (!_w.isIn(_dobj, kPlayer))
					print(msg(24, 201));
				else {
					_stage.playSound(2583, 1, 0);
					if (!_w.hasAttr(_dobj, kAttrOwn))
						print(msg(24, 202), name(kThe, _dobj));
					else
						print(msg(24, 203), name(kThe, _dobj));
				}
			} else
				print(msg(24, 200));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_382 0x489FC: 393:tablecloth
int Logic::object382(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(24, 231), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(24, 232));
			return 1;
		case Verb::LookAt:
			print(msg(24, 233));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_36 0x48A71: 361:Colossus Room s
int Logic::exit36(bool going) {
	if (!going)
		return Obj::Catacombs;
	if (_s.eventPending(27)) {
		printChar(11);
		speak(1359);
		showWindow(msg(24, 234));
		showWindow(msg(24, 235));
		gameOver();
	}
	if (!_w.isIn(Obj::Pendant375, kPlayer)) {
		_v.mazeRow = 8;
		_v.mazeColumn = 1;
		return Obj::Catacombs;
	}
	print(msg(24, 236));
	return Obj::OutsideCatacombs;
}

// exit_fn_33 0x48BB0: 358:Outside Catacombs n
int Logic::exit33(bool going) {
	if (!going)
		return Obj::Catacombs;
	if (!_v.playingAsDog) {
		if (!_v.colossusRuneFixed) {
			if (!_v.deadDwarfFollowing) {
				print(msg(24, 242));
				if (_v.catacombGuardsWaiting) {
					printChar(11);
					speak(1312);
					showWindow(msg(24, 243));
					setEvent(27, 2);
				}
				return Obj::Catacombs;
			}
			_v.deadDwarfFollowing = _v.playingAsDog;
			_w.move(Obj::DeadDwarf, Obj::ColossusRoom, 0);
			leaveParty(Obj::DeadDwarf);
			printChar(11);
			speak(1236);
			showWindow(msg(24, 239));
			showWindow(msg(24, 240));
			showWindow(msg(24, 241));
			addScore(10, false, false);
			setEvent(28, 2);
			_w.move(Obj::Cloth483, Obj::Door359, 1);
			return Obj::None;
		}
		print(msg(24, 238));
		return Obj::ColossusRoom;
	}
	print(msg(24, 237));
	return Obj::None;
}

// exit_fn_35 0x48CE1: 358:Outside Catacombs up
int Logic::exit35(bool going) {
	if (!going)
		return Obj::BanquetHall;
	if (!_v.playingAsDog) {
		if (!_v.colossusRuneFixed) {
			if (!_s.eventPending(28))
				print(msg(24, 250));
			else
				print(msg(24, 249));
		} else
			print(msg(24, 246));
		return Obj::None;
	}
	if (!_w.isIn(Obj::KeyRing, kPlayer)) {
		if (!_v.banquetSeenByDog) {
			if (!_w.hasAttr(Obj::BanquetHall, kAttrOwn)) {
				showWindow(msg(24, 248));
				_w.setAttr(Obj::BanquetHall, kAttrOwn);
				_v.banquetSeenByDog = 1;
			}
			advanceTime(1, 20);
			return Obj::BanquetHall;
		}
		if (!_s.eventPending(23)) {
			printChar(11);
			if (!_v.colossusRuneFixed)
				showWindow(msg(24, 247));
			else
				showWindow(msg(24, 246));
		} else {
			printChar(11);
			showWindow(msg(24, 245));
			gameOver();
		}
		return Obj::None;
	}
	print(msg(24, 244));
	return Obj::None;
}

// exit_fn_34 0x48DFF: 358:Outside Catacombs w
int Logic::exit34(bool) {
	if (!_v.dockPassageOpen)
		return Obj::None;
	return Obj::PalaceLanding;
}

// exit_fn_32 0x48E12: 357:Palace Landing e
int Logic::exit32(bool going) {
	if (!going)
		return Obj::OutsideCatacombs;
	if (!_v.dockPassageOpen) {
		print(msg(24, 251));
		return Obj::None;
	}
	return Obj::OutsideCatacombs;
}

// exit_fn_31 0x48E36: 357:Palace Landing ne
int Logic::exit31(bool going) {
	if (!going)
		return Obj::PalaceLanding;
	if (!_v.dockPassageOpen)
		return Obj::OutsideCatacombs;
	print(msg(24, 252));
	return Obj::None;
}

// event_23 0x48E51: timed event 23
int Logic::event23() {
	if (!_v.playingAsDog) {
		const int oldPoisonStep = _v.poisonStep;
		_v.poisonStep++;
		print(text(0x816CA /* %s. */), kPoisonMessages[oldPoisonStep]);
		if (_v.poisonStep < 6)
			setEvent(23, 6);
		else {
			printChar(11);
			_stage.waitForInput(0);
			gameOver();
		}
	} else {
		_v.poisonStep++;
		if (_v.poisonStep < 6)
			setEvent(23, 6);
		else {
			printChar(11);
			showWindow(msg(24, 259));
			printChar(11);
			_stage.waitForInput(0);
			gameOver();
		}
	}
	return 1;
}

// event_25 0x48EDE: timed event 25
int Logic::event25() {
	if (!_w.isIn(Obj::Edmund, _v.currentRoom) && !_v.edmundJoined)
		_v.edmundPoisonStep++;
	else {
		const int oldEdmundPoisonStep = _v.edmundPoisonStep;
		_v.edmundPoisonStep++;
		print(text(0x816CA /* %s. */), kEdmundPoisonMessages[oldEdmundPoisonStep]);
	}
	if (_v.edmundPoisonStep < 5)
		setEvent(25, 10);
	else
		_v.edmundDead = 1;
	return 1;
}

// event_24 0x48F53: timed event 24
int Logic::event24() {
	const int oldDogMealStep = _v.dogMealStep;
	_v.dogMealStep++;
	print(text(0x816CA /* %s. */), kDogMealMessages[oldDogMealStep]);
	if (_v.dogMealStep < 3)
		setEvent(24, 1);
	return 1;
}

} // namespace DGate
