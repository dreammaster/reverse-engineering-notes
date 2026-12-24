#include "dgate/logic/logic.h"

namespace DGate {

// objh_330 0x42F11: 338:Cave Landing
int Logic::object330(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(21, 0));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		setDialogFlag(32877, 15, false);
		break;
	case Phase::Redrawn:
		_stage.hideOverlays(0x96089, 1);
		break;
	}
	return 0;
}

// objh_331 0x42FAE: 339:Secret Cave
int Logic::object331(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_v.colossusRuneFixed)
			print(msg(21, 5), text(0x81684 /* Sartan refugees */));
		else
			print(msg(21, 5), msg(21, 6));
		break;
	case Phase::Described:
		if (!_w.isIn(Obj::RuneBone348, kPlayer))
			_stage.playSound(2529, 1, 0);
		if (!_v.caveIllusionTold) {
			if (!_v.playingAsDog) {
				setEvent(26, 1);
				_v.dogGrowlStep = 0;
			} else {
				print(msg(21, 1));
				setDialogFlag(32881, 7, true);
			}
		}
		if (_v.previousRoom == Obj::HiddenCave) {
			print(msg(21, 2));
			joinParty(Obj::Dog);
		}
		if (!_v.playingAsDog) {
			if (_w.isIn(Obj::Robe, kPlayer) && !_v.balthazarToldVisions) {
				print(msg(21, 3));
				_stage.waitForInput(0);
				converse(32890, pic(86, 36));
				_v.balthazarToldVisions = 1;
				setDialogFlag(32881, 8, true);
			}
			if (_v.edmundJoined && !_v.edmundRejoined) {
				printChar(11);
				speak(1249);
				showWindow(msg(21, 4));
				_v.edmundJoined = 0;
				leaveParty(Obj::Edmund);
			}
		}
		break;
	case Phase::Leaving:
		removeEvent(26);
		if (!_w.isIn(Obj::RuneBone348, kPlayer) && !_v.playingAsDog && _direction == 7) {
			converse(890, pic(86, 0));
			take(Obj::RuneBone350);
			take(Obj::RuneBone349);
			take(Obj::RuneBone348);
			take(Obj::RuneBone351);
			return 1;
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x96095, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x960AD, 3);
		break;
	}
	return 0;
}

// objh_332 0x4321D: 340:gamblers
int Logic::object332(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj != Obj::RuneBone348 && _dobj != Obj::RuneBone351 && _dobj != Obj::RuneBone349 && _dobj != Obj::RuneBone350)
				print(msg(21, 8), name(kThe, _dobj));
			else {
				speak(1287);
				print(msg(21, 7));
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(21, 18));
			return 1;
		case Verb::TalkTo:
			if (!_w.isIn(Obj::RuneBone348, kPlayer)) {
				_stage.playSound(2529, 1, 0);
				converse(889, pic(86, 0));
				take(Obj::RuneBone350);
				take(Obj::RuneBone349);
				take(Obj::RuneBone348);
				take(Obj::RuneBone351);
			} else
				print(msg(21, 17));
			return 1;
		case Verb::CastIdentify:
			print(msg(21, 9));
			return 1;
		case Verb::CastHeat:
			speak(1288);
			print(msg(21, 10));
			return 1;
		case Verb::CastCold:
			speak(1289);
			print(msg(21, 11));
			return 1;
		case Verb::CastSwap:
			print(msg(21, 12));
			return 1;
		case Verb::CastPossession:
			print(msg(21, 13));
			return 1;
		case Verb::CastHunger:
			speak(1290);
			print(msg(21, 14));
			return 1;
		case Verb::CastResurrection:
			print(msg(21, 15));
			return 1;
		case Verb::Smell:
			print(msg(21, 16));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_333 0x43417: 341:Balthazar
int Logic::object333(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			speak(1215);
			print(msg(21, 19), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(21, 29));
			return 1;
		case Verb::TalkTo:
			if (!_v.colossusRuneFixed) {
				if (!_w.hasAttr(Obj::Balthazar, kAttrOwn)) {
					converse(746, pic(86, 36));
					_w.setAttr(Obj::Balthazar, kAttrOwn);
				} else
					converse(747, pic(86, 36));
			} else
				converse(839, pic(86, 36));
			if (!_v.balthazarToldLabyrinth) {
				if (_v.caveIllusionTold && !_w.hasAttr(Obj::SecretCave, kAttrOwn)) {
					showWindow(msg(21, 26));
					speak(1220);
					showWindow(msg(21, 27));
					if (dialogFlag(32884, 4)) {
						setDialogFlag(32884, 4, false);
						setDialogFlag(32884, 5, true);
					}
					_w.setAttr(Obj::SecretCave, kAttrOwn);
					learnSpell(Verb::CastUnravelIllusion);
					print(msg(21, 28));
					addScore(15, true, false);
					_w.move(Obj::HiddenTunnel, Obj::SecretCave, 0);
				}
			} else {
				printChar(11);
				_stage.waitForInput(0);
				gameOver();
			}
			return 1;
		case Verb::CastIdentify:
			print(msg(21, 9));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			speak(1216);
			print(msg(21, 20));
			return 1;
		case Verb::CastSwap:
			speak(1217);
			print(msg(21, 22));
			return 1;
		case Verb::CastPossession:
			speak(1218);
			print(msg(21, 23));
			return 1;
		case Verb::CastHunger:
			print(msg(21, 25));
			return 1;
		case Verb::CastResurrection:
			speak(1219);
			print(msg(21, 24));
			return 1;
		case Verb::Smell:
			print(msg(21, 21));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_311 0x436AB: 318:tunnels
int Logic::object311(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			switch (_v.currentRoom) {
			case Obj::DwarfLair:
				print(msg(21, 36));
				break;
			case Obj::SecretCave:
				print(msg(21, 35));
				break;
			default:
				print(msg(21, 37));
				break;
			}
			return 1;
		case Verb::Enter:
			switch (_v.currentRoom) {
			case Obj::DwarfLair:
				if (!_v.playingAsDog)
					print(msg(21, 32));
				else
					print(msg(21, 31));
				break;
			case Obj::SecretCave:
				print(msg(21, 30));
				break;
			default:
				print(msg(21, 33));
				break;
			}
			return 1;
		case Verb::Smell:
			print(msg(21, 34));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_336 0x43754: 345:lamp
int Logic::object336(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(21, 38));
			return 1;
		case Verb::LookAt:
			print(msg(21, 39));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_335 0x4378A: 344:cave
int Logic::object335(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(21, 41));
			return 1;
		case Verb::Enter:
			goDirection(3);
			return 1;
		case Verb::Smell:
			print(msg(21, 40));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_337 0x437D8: 346:cave wall
int Logic::object337(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_v.caveIllusionTold) {
				print(msg(21, 42), name(kThe, _dobj), name(kThe, _dobj));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_v.playingAsDog) {
				if (!_v.caveIllusionTold) {
					print(msg(21, 47));
					return 1;
				}
				return run(Verb::LookAt, Obj::HiddenTunnel, Obj::None);
			}
			print(msg(21, 46));
			return 1;
		case Verb::CastIdentify:
			if (!_v.caveIllusionTold)
				print(msg(21, 45));
			else
				print(msg(21, 44));
			return 1;
		case Verb::Smell:
			print(msg(21, 43));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_338 0x438D5: 347:hidden tunnel
int Logic::object338(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(21, 49));
			return 1;
		case Verb::Enter:
			goDirection(3);
			return 1;
		case Verb::Smell:
			print(msg(21, 48));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_339 0x43923: 348:rune bone
int Logic::object339(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(21, 60));
			return 1;
		case Verb::CastRuneTransfer:
			postCommand(Verb::Transfer, _dobj, Obj::None);
			_stage.showCommand(0, Verb::Transfer, _dobj, Obj::None, Obj::None, Obj::None);
			return 1;
		case Verb::Drop:
			_stage.playSound(2529, 1, 0);
			if (_v.currentRoom == Obj::SecretCave)
				print(msg(21, 50), msg(21, 51));
			else
				print(msg(21, 50), text(0x81694 /* Y */));
			return 1;
		case Verb::Transfer:
			if (_iobj != Obj::CityGate && _iobj != Obj::Spell) {
				if (_iobj != Obj::Globe && _iobj != Obj::SteeringStone)
					print(msg(21, 59));
				else
					print(msg(21, 58));
			} else if (!_v.cityWardDispelled) {
				_v.cityWardChanged = 1;
				_stage.redraw(32);
				showWindow(msg(21, 53));
				if (_x.noAnimations == 0) {
					_stage.showPictures(-1, pic(55, 144), 10);
					_v.cityWardDispelled = 1;
				} else
					_v.cityWardDispelled = 1;
				setEvent(30, 2);
				startRoomMusic(_v.currentRoom);
				showWindow(msg(21, 54));
				showWindow(msg(21, 55));
				_v.stoneGlow = 3;
				_stage.redraw(32);
				showWindow(msg(21, 56));
				leaveParty(Obj::Dog);
				_w.move(Obj::Dog, Obj::OutsideCity, 0);
				converse(898, pic(86, 84));
				showWindow(msg(21, 57));
				_v.stoneOnRockPile = 1;
				_w.move(Obj::Stone, Obj::RockPile, 1);
				addScore(20, false, false);
			} else
				print(msg(21, 52));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_340 0x43B3F: 349:rune bone
int Logic::object340(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(21, 60));
			return 1;
		case Verb::CastRuneTransfer:
			postCommand(Verb::Transfer, _dobj, Obj::None);
			_stage.showCommand(0, Verb::Transfer, _dobj, Obj::None, Obj::None, Obj::None);
			return 1;
		case Verb::Drop:
			return run(Verb::Drop, Obj::RuneBone348, Obj::None);
		case Verb::Transfer:
			if (_iobj != Obj::CityGate && _iobj != Obj::Spell) {
				if (_iobj != Obj::Globe && _iobj != Obj::SteeringStone)
					print(msg(21, 59));
				else
					print(msg(21, 58));
			} else
				print(msg(21, 61));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_341 0x43C28: 350:rune bone
int Logic::object341(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(21, 60));
			return 1;
		case Verb::CastRuneTransfer:
			postCommand(Verb::Transfer, _dobj, Obj::None);
			_stage.showCommand(0, Verb::Transfer, _dobj, Obj::None, Obj::None, Obj::None);
			return 1;
		case Verb::Drop:
			return run(Verb::Drop, Obj::RuneBone348, Obj::None);
		case Verb::Transfer:
			if (_iobj != Obj::CityGate && _iobj != Obj::Spell) {
				if (_iobj != Obj::Globe && _iobj != Obj::SteeringStone)
					print(msg(21, 59));
				else
					print(msg(21, 58));
			} else
				print(msg(21, 61));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_342 0x43D11: 351:rune bone
int Logic::object342(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(21, 60));
			return 1;
		case Verb::CastRuneTransfer:
			postCommand(Verb::Transfer, _dobj, Obj::None);
			_stage.showCommand(0, Verb::Transfer, _dobj, Obj::None, Obj::None, Obj::None);
			return 1;
		case Verb::Drop:
			return run(Verb::Drop, Obj::RuneBone348, Obj::None);
		case Verb::Transfer:
			if (_iobj != Obj::CityGate && _iobj != Obj::Spell) {
				if (_iobj != Obj::Globe && _iobj != Obj::SteeringStone)
					print(msg(21, 59));
				else
					print(msg(21, 58));
			} else
				print(msg(21, 61));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_334 0x43DFA: 342:history book, 343:history book
int Logic::object334(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::Xar, Obj::XarsRoom)) {
				print(msg(21, 65));
				take(Obj::HistoryBook342);
			} else {
				speak(1505);
				print(msg(21, 64));
			}
			return 1;
		case Verb::LookAt:
			print(msg(21, 67));
			return 1;
		case Verb::Open: {
			int done = 0;
			if (!_w.isIn(Obj::HistoryBook342, kPlayer))
				done = run(Verb::Take, Obj::HistoryBook342, Obj::None);
			else
				done = run(Verb::Read, Obj::HistoryBook342, Obj::None);
			return done;
		}
		case Verb::Close:
			if (!_w.isIn(Obj::HistoryBook342, kPlayer) && _w.isIn(Obj::Xar, Obj::XarsRoom))
				print(msg(21, 62));
			else
				print(msg(21, 63));
			return 1;
		case Verb::Read:
			if (!_w.isIn(_dobj, kPlayer))
				print(msg(21, 68), name(kThe, _dobj));
			else {
				_stage.readBook(8, -1);
				print(msg(21, 69));
			}
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			if (!_w.isIn(Obj::HistoryBook342, kPlayer) && _w.isIn(Obj::Xar, Obj::XarsRoom)) {
				print(msg(21, 66));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_343 0x43FD0: 352:Hidden Cave
int Logic::object343(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(21, 70));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x960D1, 3);
	case Phase::Redrawn:
		_stage.hideOverlays(0x960F5, 3);
		break;
	}
	return 0;
}

// objh_344 0x44029: 353:remains
int Logic::object344(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Remains353)
				print(msg(21, 71));
			else
				print(msg(21, 72), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(21, 73));
			return 1;
		case Verb::LookAt:
			if (!_w.isInside(Obj::Robe, kPlayer))
				print(msg(21, 77));
			else
				print(msg(21, 76));
			return 1;
		case Verb::CastIdentify:
			print(msg(21, 74));
			return 1;
		case Verb::CastResurrection:
			print(msg(21, 75));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_345 0x442DE: 354:robe
int Logic::object345(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.robeVisionsSeen) {
				_v.robeVisionsSeen = 1;
				printChar(11);
				_stage.playMusic(38, 0);
				showWindow(msg(21, 104));
				_stage.playCutscene(0x96119, 13, 0x441F3);
				startRoomMusic(_v.currentRoom);
				showWindow(msg(21, 105));
				learnSpell(Verb::CastSelfImmolation);
				print(msg(21, 106));
				addScore(10, true, false);
				take(Obj::Robe);
				return 1;
			}
			return 0;
		case Verb::Put:
			if (_iobj == Obj::Zinger) {
				if (!_w.isIn(Obj::Zinger, kPlayer))
					print(msg(21, 93));
				else {
					print(msg(21, 94));
					_w.move(Obj::Robe, Obj::Zinger, 1);
					if (!_w.isIn(Obj::Skull453, Obj::Zinger))
						_w.setIcon(Obj::Zinger, (_w.hasAttr(Obj::Zinger, kAttrOwn)) + 367);
					else
						_w.setIcon(Obj::Zinger, (_w.hasAttr(Obj::Zinger, kAttrOwn)) + 369);
					_w.addVerb(Obj::Zinger, Verb::Strip);
				}
				return 1;
			}
			if (_iobj == Obj::Skull453) {
				print(msg(21, 95));
				if (!_w.hasAttr(Obj::BurialCave452, kAttrOwn))
					printChar(46);
				else
					print(msg(21, 96));
				return 1;
			}
			if (_iobj == Obj::Skull448) {
				print(msg(21, 97));
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(21, 107));
			return 1;
		case Verb::Remove:
			if (!_w.isIn(Obj::Robe, kPlayer, 1))
				print(msg(21, 98));
			else {
				print(msg(21, 99));
				_w.move(Obj::Robe, kPlayer, 0);
				if (_v.deadDwarfFollowing)
					print(msg(21, 100));
			}
			return 1;
		case Verb::Wear:
			if (!_w.isInside(Obj::Robe, kPlayer))
				print(msg(21, 101));
			else if (!_w.isIn(Obj::Robe, kPlayer, 1)) {
				print(msg(21, 103));
				_w.move(Obj::Robe, kPlayer, 1);
				if (!_v.scoredRobeWorn) {
					_v.scoredRobeWorn = 1;
					addScore(10, true, false);
				}
			} else
				print(msg(21, 102));
			return 1;
		case Verb::CastIdentify:
			print(msg(21, 91));
			return 1;
		case Verb::CastCreateShroudOfDarkness:
			print(msg(21, 92));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_346 0x445EB: 355:spell book, 356:spell book
int Logic::object346(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(21, 108));
			return 1;
		case Verb::Open:
		case Verb::Read:
			if (!_w.isIn(_dobj, kPlayer))
				print(msg(21, 68), name(kThe, _dobj));
			else {
				_stage.readBook(6, -1);
				if (!_w.hasAttr(Obj::SpellBook355, kAttrOwn) && spellPage(6, 4) > 0) {
					_w.setAttr(Obj::SpellBook355, kAttrOwn);
					learnSpell(Verb::CastResurrection);
					print(msg(21, 109));
				}
				print(msg(21, 69));
			}
			return 1;
		case Verb::Close:
			print(msg(21, 63));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_30 0x446E1: 339:Secret Cave e
int Logic::exit30(bool going) {
	if (!going) {
		if (!_v.caveIllusionTold && !_v.playingAsDog)
			return Obj::None;
		return kPlayer;
	}
	if (!_v.playingAsDog) {
		if (!_v.caveIllusionTold)
			return Obj::None;
		print(msg(21, 111));
		leaveParty(Obj::Dog);
		if (!_v.caveIllusionTold)
			return Obj::None;
		return Obj::HiddenCave;
	}
	print(msg(21, 110));
	return Obj::None;
}

// event_26 0x4474C: timed event 26
int Logic::event26() {
	if (_v.currentRoom == Obj::SecretCave && !_v.caveIllusionTold) {
		if (!_v.playingAsDog) {
			const int oldDogGrowlStep = _v.dogGrowlStep;
			_v.dogGrowlStep++;
			print(text(0x816CA /* %s. */), kDogGrowls[oldDogGrowlStep]);
		}
		if (_v.dogGrowlStep >= 4)
			_v.dogGrowlStep--;
		setEvent(26, 2);
	}
	return 1;
}

} // namespace DGate
