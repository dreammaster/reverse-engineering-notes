#include "dgate/logic/logic.h"

namespace DGate {

// objh_406 0x4B4CE: 418:Vortex Entrance
int Logic::object406(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(26, 0));
		break;
	case Phase::Redrawn:
		_stage.hideOverlays(0x96A4A, 3);
		break;
	}
	return 0;
}

// objh_407 0x4B516: 419:platform
int Logic::object407(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(26, 1), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(26, 2));
			return 1;
		case Verb::LookAt:
			print(msg(26, 5));
			return 1;
		case Verb::CastIdentify:
			print(msg(26, 3));
			return 1;
		case Verb::GetOn:
			speak(1551);
			print(msg(26, 4));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_414 0x4B638: 426:Path
int Logic::object414(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(26, 6), !_v.doubleDead ? msg(26, 8) : msg(26, 7));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x96A6E, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x96A86, 3);
		break;
	case Phase::Turn:
		if (!_v.doubleDead && _verb != Verb::Go && _verb != Verb::TalkTo && _verb != Verb::Follow) {
			if (_verb == Verb::Take) {
				if (_dobj != Obj::Double && _dobj != Obj::Paths) {
					print(text(0x817E5 /* Your double */));
					print(msg(26, 11), name(kThe, _dobj));
				}
			} else {
				print(text(0x817E5 /* Your double */));
				if (_verb < Verb::Look) {
					switch (_verb) {
					case 0:
						print(msg(26, 17));
						break;
					case Verb::Take:
					case Verb::Put:
						print(text(0x81833));
						printBottleOwner(_dobj);
						if (_iobj == Obj::Double)
							print(text(0x81840 /* on%s. */), text(0x817CC /* you */));
						else
							print(text(0x81840 /* on%s. */), name(kThe, _iobj));
						break;
					default:
						if (_verb <= Verb::LookAt)
							print(msg(26, 10));
						else if (_verb <= Verb::Open)
							print(text(0x81825));
						else
							print(text(0x817F3));
						printBottleOwner(_dobj);
						printChar(46);
						break;
					}
				} else if (_verb <= Verb::Look)
					print(text(0x81817 /* looks around. */));
				else {
					switch (_verb) {
					case Verb::Give:
						print(text(0x81802 /* holds */));
						printBottleOwner(_dobj);
						print(text(0x81808 /* towards */), name(kThe, _dobj));
						if (_iobj == Obj::Double)
							print(text(0x81812 /* you. */));
						else
							print(name(kThe, _iobj));
						break;
					case Verb::Read:
						print(msg(26, 13));
						printBottleOwner(_dobj);
						printChar(46);
						break;
					case Verb::Wait:
						print(msg(26, 9));
						break;
					case Verb::UseMagicOn:
						if (!_x.pathSpellCast) {
							if (_x.pathSpell != 31 && _x.pathSpell != 35)
								print(msg(26, 16));
							else
								print(msg(26, 15));
						} else
							print(msg(26, 14));
						break;
					case Verb::Smell:
						print(msg(26, 12));
						printBottleOwner(_dobj);
						printChar(46);
						break;
					default:
						print(msg(26, 17));
						break;
					}
				}
			}
		}
		break;
	}
	return 0;
}

// objh_415 0x4B945: 427:double
int Logic::object415(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (!_v.doubleDead)
				print(msg(26, 19), name(kThe, _dobj));
			else
				print(msg(26, 18));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.doubleDead)
				print(msg(26, 25));
			else
				print(msg(26, 24));
			return 1;
		case Verb::LookAt:
			print(!_v.doubleDead ? msg(26, 29) : msg(26, 28));
			return 1;
		case Verb::TalkTo:
			if (!_v.doubleDead)
				print(msg(26, 27));
			else
				print(msg(26, 26));
			return 1;
		case Verb::CastIdentify:
		case Verb::CastHeat:
		case Verb::CastCold:
		case Verb::CastRuneTransfer:
		case Verb::CastCreateRealityPocket:
		case Verb::CastCreateShroudOfDarkness:
		case Verb::CastSwap:
		case Verb::CastMotion:
		case Verb::CastTransportation:
		case Verb::CastPossession:
		case Verb::CastWard:
		case Verb::CastHunger:
		case Verb::CastUnravelIllusion:
		case Verb::CastResurrection:
		case Verb::CastSelfImmolation:
		case Verb::CastNullWater:
			if (!_v.doubleDead)
				print(msg(26, 21));
			else
				print(msg(26, 20));
			return 1;
		case Verb::Search:
			if (_v.doubleSearched) {
				print(msg(26, 22));
				return 1;
			}
			print(msg(26, 23));
			// It has a copy of what the player holds
			for (int i = 0; i < 12; i++) {
				if (_w.isIn(kDoubledThings[i][0], kPlayer))
					take(kDoubledThings[i][1]);
			}
			_v.doubleSearched = 1;
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_416 0x4BBFA: 428:arch
int Logic::object416(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(26, 30), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(26, 31));
			return 1;
		case Verb::LookAt:
			print(msg(26, 35), !_v.doubleDead ? msg(26, 37) : msg(26, 36));
			return 1;
		case Verb::CastIdentify:
			print(msg(26, 34));
			return 1;
		case Verb::CastHeat:
			print(msg(26, 32));
			return 1;
		case Verb::CastCold:
			print(msg(26, 33));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_417 0x4BD91: 429:Path
int Logic::object417(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(_v.tentaclesBeaten ? msg(26, 40) : msg(26, 39));
		break;
	case Phase::Leaving:
		if (_direction == 5) {
			removeEvent(34);
			_v.tentacleSawStep = 0;
			if (_v.tentaclesHoldingYou != 0) {
				_v.tentaclesHoldingYou = 0;
				print(msg(26, 38));
			}
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x96AAA, 7);
	case Phase::Redrawn:
		_stage.hideOverlays(0x96AFE, 12);
		break;
	}
	return 0;
}

// objh_419 0x4BECB: 431:Vortex
int Logic::object419(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(26, 57));
		break;
	case Phase::Described:
		_v.vortexStage = 0;
		printChar(11);
		_stage.waitForInput(0);
		showWindow(msg(26, 41));
		speak(1506);
		showWindow(msg(26, 42));
		speak(2453);
		showWindow(msg(26, 43));
		speak(1476);
		showWindow(msg(26, 44));
		speak(1507);
		showWindow(msg(26, 45));
		speak(2454);
		speak(2534);
		showWindow(msg(26, 46));
		speak(1477);
		speak(2534);
		showWindow(msg(26, 47));
		goToRoom(Obj::Circle);
		printChar(11);
		_stage.waitForInput(2000);
		speak(1478);
		showWindow(msg(26, 48));
		speak(1508);
		showWindow(msg(26, 49));
		speak(1479);
		showWindow(msg(26, 50));
		_v.vortexStage = 1;
		_v.vortexTurn = -1;
		_stage.redraw(32);
		_x.vortexSound = 2569;
		_stage.fadeInSound(2569);
		_stage.waitForInput(1000);
		speak(1509);
		showWindow(msg(26, 51));
		speak(1510);
		showWindow(msg(26, 52));
		speak(1511);
		showWindow(msg(26, 53));
		speak(1512);
		showWindow(msg(26, 54));
		take(Obj::StoneSealPiece);
		take(Obj::WaterSealPiece);
		take(Obj::NexusSealPiece);
		take(Obj::AirSealPiece);
		_w.move(Obj::FireSealPiece, Obj::None, 0);
		_v.vortexTurn = 0;
		_stage.redraw(32);
		_stage.waitForInput(1000);
		showWindow(msg(26, 55));
		_stage.loadVoice(2578, 0);
		_v.xarKilled = 1;
		_stage.redraw(32);
		speak(1513);
		showWindow(msg(26, 56));
		addScore(20, true, false);
		setEvent(35, 1);
		break;
	}
	return 0;
}

// objh_420 0x4C2DE: 432:Circle
int Logic::object420(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(26, 58));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		if (_v.vortexStage >= 1 && _v.vortexStage <= 4) {
			// Each storm has its sound
			const int storm = 2568 + _v.vortexStage;
			if (_x.vortexSound != storm)
				_stage.fadeOutSound(_x.vortexSound);
			if (!_stage.isSoundPlaying(storm)) {
				_x.vortexSound = (int16)storm;
				_stage.fadeInSound(storm);
			}
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x96B90, 17);
	case Phase::Redrawn:
		_stage.hideOverlays(0x96C5C, 13);
		break;
	}
	return 0;
}

// objh_410 0x4C463: 422:focus
int Logic::object410(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::NexusSealPiece)
				return 0;
			switch (_dobj) {
			case Obj::AirSealPiece:
				print(msg(26, 59), name(kThe, Obj::AirSealPiece));
				break;
			case Obj::StoneSealPiece:
				print(msg(26, 59), name(kThe, Obj::StoneSealPiece));
				break;
			case Obj::WaterSealPiece:
				print(msg(26, 59), name(kThe, Obj::WaterSealPiece));
				break;
			case Obj::Marker475:
				print(msg(26, 60));
				break;
			default:
				print(msg(26, 61), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
				break;
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(26, 65));
			return 1;
		case Verb::LookAt:
			print(msg(26, 66));
			return 1;
		case Verb::CastIdentify:
			print(msg(26, 62));
			return 1;
		case Verb::Move: {
			const int oldFocusPosition = _v.focusPosition;
			_v.focusPosition = _stage.focusPuzzle(_v.focusPosition);
			_v.focusAimed = _v.focusPosition == 26;
			print(oldFocusPosition != _v.focusPosition ? msg(26, 64) : msg(26, 63));
			return 1;
		}
		default:
			return 0;
		}
	}
	return 0;
}

// objh_408 0x4C599: 420:floating island
int Logic::object408(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(26, 67));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(26, 68));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_421 0x4C5D9: 433:shear
int Logic::object421(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj == Obj::Shear104)
				return run(Verb::Put, Obj::Shear104, _dobj);
			return 0;
		case Verb::LookAt:
			print(!_w.isIn(Obj::Shear104, kPlayer) ? msg(26, 70) : msg(26, 69));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_422 0x4C657: 434:shears
int Logic::object422(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(26, 71));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_418 0x4C67C: 430:tentacle
int Logic::object418(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Shear104) {
				const int done = run(Verb::Cut, Obj::Tentacle, Obj::Shear104);
				return done;
			}
			if (_dobj == Obj::Shear433) {
				const int done = run(Verb::Cut, Obj::Tentacle, Obj::Shear433);
				return done;
			}
			if (_dobj == Obj::Shears) {
				const int done = run(Verb::Cut, Obj::Tentacle, Obj::Shears);
				return done;
			}
			print(msg(26, 72));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.tentaclesBeaten)
				goDirection(1);
			else
				print(msg(26, 73));
			return 1;
		case Verb::LookAt:
			print(_v.tentaclesBeaten ? msg(26, 95) : msg(26, 94));
			if (_v.tentaclesHoldingYou != 0) {
				printChar(32);
				switch (_v.tentaclesHoldingYou) {
				case 1:
					print(msg(26, 96));
					break;
				case 2:
					print(msg(26, 97));
					break;
				case 3:
					print(msg(26, 98));
					break;
				}
				print(msg(26, 99));
			}
			return 1;
		case Verb::CastIdentify:
			print(msg(26, 78));
			return 1;
		case Verb::CastHeat:
			print(msg(26, 76));
			return 1;
		case Verb::CastCold:
			print(msg(26, 77));
			return 1;
		case Verb::CastPossession:
			showWindow(msg(26, 74));
			showWindow(msg(26, 75));
			gameOver();
			return 1;
		case Verb::Cut:
			switch (_iobj) {
			case Obj::Shear104:
			case Obj::Shear433:
				if (_v.tentaclesHoldingYou == 0)
					print(msg(26, 79));
				else {
					_v.tentacleSawStep++;
					switch (_v.tentacleSawStep) {
					case 0:
						break;
					case 1:
						print(msg(26, 85));
						break;
					case 2:
						print(msg(26, 86));
						break;
					default:
						print(msg(26, 80));
						_v.tentaclesHoldingYou--;
						if (_v.tentaclesHoldingYou == 0)
							print(msg(26, 81));
						else {
							if (_v.tentaclesHoldingYou == 1)
								print(msg(26, 82));
							else if (_v.tentaclesHoldingYou == 2)
								print(msg(26, 83));
							print(msg(26, 84));
						}
						_v.tentacleSawStep = 0;
						break;
					}
				}
				break;
			case Obj::Shears:
				if (_v.tentaclesHoldingYou == 0)
					print(msg(26, 93));
				else {
					_stage.playSound(2544, 1, 0);
					_v.tentaclesCut++;
					_v.tentaclesHoldingYou--;
					if (_v.tentaclesHoldingYou == 0) {
						print(msg(26, 87));
						if (_v.tentaclesCut < 3) {
							_v.tentaclesHoldingYou++;
							print(msg(26, 92));
							if (!_v.tentaclesBeaten) {
								setEvent(34, 2);
								if (!_v.scoredTentacleCut) {
									_v.scoredTentacleCut = 1;
									addScore(10, true, false);
								}
							} else if (!_v.scoredTentacleCut) {
								_v.scoredTentacleCut = 1;
								addScore(10, true, false);
							}
						} else {
							print(msg(26, 91));
							_stage.redraw(32);
							_stage.waitForInput(1000);
							_v.tentaclesBeaten = 1;
							removeEvent(34);
							addScore(10, true, false);
							if (!_v.tentaclesBeaten)
								setEvent(34, 2);
							if (!_v.scoredTentacleCut) {
								_v.scoredTentacleCut = 1;
								addScore(10, true, false);
							}
						}
					} else {
						print(msg(26, 87));
						if (_v.tentaclesCut < 3) {
							print(text(0x8184B /* , but */));
							if (_v.tentaclesHoldingYou == 1)
								print(msg(26, 89));
							else
								print(msg(26, 90));
							if (!_v.tentaclesBeaten) {
								setEvent(34, 2);
								if (!_v.scoredTentacleCut) {
									_v.scoredTentacleCut = 1;
									addScore(10, true, false);
								}
							} else if (!_v.scoredTentacleCut) {
								_v.scoredTentacleCut = 1;
								addScore(10, true, false);
							}
						} else {
							print(msg(26, 88));
							_stage.redraw(32);
							_v.tentaclesBeaten = 1;
							removeEvent(34);
							addScore(10, true, false);
							_stage.waitForInput(1000);
							if (!_v.tentaclesBeaten)
								setEvent(34, 2);
							if (!_v.scoredTentacleCut) {
								_v.scoredTentacleCut = 1;
								addScore(10, true, false);
							}
						}
					}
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

// objh_411 0x4CA75: 423:water spire
int Logic::object411(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			switch (_dobj) {
			case Obj::AirSealPiece:
				print(msg(26, 102), name(kThe, Obj::AirSealPiece));
				break;
			case Obj::StoneSealPiece:
				print(msg(26, 102), name(kThe, Obj::StoneSealPiece));
				break;
			case Obj::WaterSealPiece:
				if (_v.vortexStage == 1) {
					showWindow(msg(26, 100));
					showWindow(msg(26, 101));
					const int oldVortexStage = _v.vortexStage;
					_v.vortexStage = 2;
					_v.vortexTurn = 0;
					setEvent(35, oldVortexStage);
					_w.move(Obj::WaterSealPiece, Obj::WaterSpire, 1);
					addScore(20, false, false);
					_stage.fadeOutSound(2569);
					_stage.redraw(32);
					_x.vortexSound = 2570;
					_stage.fadeInSound(2570);
				}
				break;
			case Obj::NexusSealPiece:
				print(msg(26, 102), name(kThe, Obj::NexusSealPiece));
				break;
			default:
				print(msg(26, 103), name(kThe | kCapital | kVerb, _dobj, text(0x81146 /* do */)));
				break;
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(26, 104), name(kThe, _dobj));
			return 1;
		case Verb::LookAt:
			print(msg(26, 106));
			return 1;
		case Verb::CastIdentify:
			print(msg(26, 105));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_413 0x4CC03: 425:air spire
int Logic::object413(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			switch (_dobj) {
			case Obj::AirSealPiece:
				if (_v.vortexStage == 3) {
					showWindow(msg(26, 107));
					showWindow(msg(26, 108));
					_v.vortexStage = 4;
					_v.vortexTurn = 0;
					setEvent(35, 1);
					_w.move(Obj::AirSealPiece, Obj::AirSpire, 1);
					addScore(20, false, false);
					_stage.fadeOutSound(2571);
					_stage.redraw(32);
					_x.vortexSound = 2572;
					_stage.fadeInSound(2572);
				} else {
					switch (_v.vortexStage) {
					case 1:
						showWindow(msg(26, 111));
						break;
					case 2:
						showWindow(msg(26, 109));
						showWindow(msg(26, 110));
						break;
					}
					removeEvent(35);
					gameOver();
				}
				break;
			case Obj::StoneSealPiece:
				print(msg(26, 112), name(kThe, Obj::StoneSealPiece));
				break;
			case Obj::WaterSealPiece:
				print(msg(26, 112), name(kThe, Obj::WaterSealPiece));
				break;
			case Obj::NexusSealPiece:
				print(msg(26, 112), name(kThe, Obj::NexusSealPiece));
				break;
			default:
				print(msg(26, 103), name(kThe | kCapital | kVerb, _dobj, text(0x81146 /* do */)));
				break;
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(26, 113), name(kThe, _dobj));
			return 1;
		case Verb::LookAt:
			print(msg(26, 115));
			return 1;
		case Verb::CastIdentify:
			print(msg(26, 114));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_412 0x4CDCC: 424:earth spire
int Logic::object412(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			switch (_dobj) {
			case Obj::AirSealPiece:
				print(msg(26, 119), name(kThe, Obj::AirSealPiece));
				break;
			case Obj::StoneSealPiece:
				if (_v.vortexStage == 2) {
					showWindow(msg(26, 116));
					showWindow(msg(26, 117));
					_v.vortexStage = 3;
					_v.vortexTurn = 0;
					setEvent(35, 1);
					_w.move(Obj::StoneSealPiece, Obj::EarthSpire, 1);
					addScore(20, false, false);
					_stage.fadeOutSound(2570);
					_stage.redraw(32);
					_x.vortexSound = 2571;
					_stage.fadeInSound(2571);
				} else {
					showWindow(msg(26, 118));
					removeEvent(35);
					gameOver();
				}
				break;
			case Obj::WaterSealPiece:
				print(msg(26, 119), name(kThe, Obj::WaterSealPiece));
				break;
			case Obj::NexusSealPiece:
				print(msg(26, 119), name(kThe, Obj::NexusSealPiece));
				break;
			default:
				print(msg(26, 103), name(kThe | kCapital | kVerb, _dobj, text(0x81146 /* do */)));
				break;
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(26, 113), name(kThe, _dobj));
			return 1;
		case Verb::LookAt:
			print(msg(26, 121));
			return 1;
		case Verb::CastIdentify:
			print(msg(26, 120));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_44 0x4CF73: 432:Circle down
int Logic::exit44(bool going) {
	if (!going)
		return Obj::Vortex;
	print(msg(26, 123), text(kStormNames[_v.vortexStage]));
	return Obj::None;
}

// exit_fn_42 0x4CF9E: 426:Path n
int Logic::exit42(bool going) {
	if (!going)
		return Obj::Path429;
	if (!_v.doubleDead) {
		print(msg(26, 124));
		return Obj::None;
	}
	return Obj::Path429;
}

// exit_fn_43 0x4CFC2: 429:Path n
int Logic::exit43(bool going) {
	if (!going)
		return Obj::Vortex;
	if (!_v.tentaclesBeaten) {
		if (_v.tentaclesHoldingYou == 0) {
			print(msg(26, 125));
			_v.tentaclesHoldingYou = 1;
			setEvent(34, 2);
		} else {
			_v.tentaclesHoldingYou++;
			if (_v.tentaclesHoldingYou < 4) {
				print(msg(26, 126));
				setEvent(34, 2);
			} else {
				printChar(11);
				showWindow(msg(26, 127));
				gameOver();
			}
		}
		return Obj::None;
	}
	return Obj::Vortex;
}

// event_34 0x4D083: timed event 34
int Logic::event34() {
	if (_v.tentaclesHoldingYou == 0) {
		print(msg(26, 128));
		_v.tentaclesHoldingYou++;
		setEvent(34, 2);
	} else if (_v.tentaclesHoldingYou == 3) {
		printChar(11);
		showWindow(msg(26, 129));
		gameOver();
	} else {
		print(msg(26, 130));
		_v.tentaclesHoldingYou++;
		setEvent(34, 2);
	}
	return 1;
}

// event_35 0x4D10A: timed event 35
int Logic::event35() {
	switch (_v.vortexStage) {
	case 1:
		switch (_v.vortexTurn) {
		case 0:
			printChar(11);
			speak(1480);
			showWindow(msg(26, 131));
			speak(1481);
			showWindow(msg(26, 132));
			break;
		case 1:
			printChar(11);
			speak(1482);
			showWindow(msg(26, 133));
			break;
		case 2:
			printChar(11);
			showWindow(msg(26, 134));
			gameOver();
			break;
		}
		_v.vortexTurn++;
		setEvent(35, 1);
		return 1;
	case 2:
		switch (_v.vortexTurn) {
		case 0:
			printChar(11);
			showWindow(msg(26, 135));
			break;
		case 1:
			printChar(11);
			showWindow(msg(26, 136));
			break;
		case 2:
			printChar(11);
			showWindow(msg(26, 137));
			gameOver();
			break;
		}
		_v.vortexTurn++;
		setEvent(35, 1);
		return 1;
	case 3:
		switch (_v.vortexTurn) {
		case 0:
			printChar(11);
			showWindow(msg(26, 138));
			break;
		case 1:
			printChar(11);
			showWindow(msg(26, 139));
			break;
		case 2:
			printChar(11);
			showWindow(msg(26, 140));
			gameOver();
			break;
		}
		_v.vortexTurn++;
		setEvent(35, 1);
		return 1;
	case 4:
		switch (_v.vortexTurn) {
		case 0:
			printChar(11);
			showWindow(msg(26, 141));
			_v.vortexTurn++;
			setEvent(35, 1);
			return 1;
		case 1:
			printChar(11);
			showWindow(msg(26, 142));
			_v.vortexTurn++;
			setEvent(35, 1);
			return 1;
		case 2:
			printChar(11);
			speak(1483);
			showWindow(msg(26, 143));
			_v.vortexTurn++;
			setEvent(35, 1);
			return 1;
		case 3:
			printChar(11);
			showWindow(msg(26, 144));
			gameOver();
			_v.vortexTurn++;
			setEvent(35, 1);
			return 1;
		default:
			_v.vortexTurn++;
			setEvent(35, 1);
			return 1;
		}
	default:
		_v.vortexTurn++;
		setEvent(35, 1);
		return 1;
	}
}

} // namespace DGate
