#include "dgate/logic/logic.h"

namespace DGate {

// objh_453 0x4FD97: 466:Your Ship
int Logic::object453(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_v.shipLampPlaced && !_w.isIn(Obj::Glowlamp477, kPlayer))
			print(msg(29, 4));
		else if (!_v.cityWardDispelled)
			print(msg(29, 8));
		else
			print(msg(29, 5), _w.isIn(Obj::Globe, Obj::YourShip466) ? msg(29, 7) : msg(29, 6));
		break;
	case Phase::Described:
		if (_v.cityWardDispelled && (dialogFlag(32907, 6) || dialogFlag(32907, 7))) {
			if (!_w.isInside(Obj::Globe, Obj::CouncilChamber)) {
				setDialogFlag(32907, 7, false);
				setDialogFlag(32907, 9, true);
			} else {
				setDialogFlag(32907, 6, false);
				setDialogFlag(32907, 8, true);
			}
		}
		if (_v.edmundJoined && !_v.edmundRejoined && !_v.playingAsDog && _v.shipPlace != Obj::CaveLanding) {
			printChar(11);
			speak(1247);
			showWindow(msg(29, 0));
			_x.noRoomText = 1;
			const int oldShipPlace = _v.shipPlace;
			_v.shipPlace = Obj::CaveLanding;
			goToRoom(Obj::YourShip466);
			_v.shipPlace = oldShipPlace;
			setDialogFlag(32877, 15, false);
			_stage.choosePlace(3, 4, 7);
			_v.shipPlace = Obj::CaveLanding;
			addScore(15, false, false);
		} else if (!_v.shipLampPlaced && _w.isIn(Obj::Glowlamp477, kPlayer)) {
			_w.move(Obj::Glowlamp477, Obj::YourShip466, 0);
			_v.shipLampPlaced = 1;
			showWindow(msg(29, 1));
			showWindow(msg(29, 2));
			showWindow(msg(29, 3));
		}
		break;
	case Phase::DrawRoom:
		if (!shipLampLit())
			return 0;
		return _stage.drawOverlays(0x97109, 13);
	case Phase::Redrawn:
		_stage.hideOverlays(0x971A5, 7);
		break;
	}
	return 0;
}

// objh_454 0x50032: 467:your ship
int Logic::object454(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_v.cityWardDispelled)
				print(msg(29, 13));
			else
				print(msg(29, 12));
			return 1;
		case Verb::Enter:
			switch (_v.currentRoom) {
			case Obj::DrevlinLanding:
			case Obj::CastleLanding:
			case Obj::ElfLanding:
			case Obj::CityLanding:
			case Obj::CaveLanding:
			case Obj::PalaceLanding:
			case Obj::BeachLanding:
				goDirection(6);
				break;
			case Obj::CitadelLanding:
				goDirection(5);
				break;
			case Obj::NexusLanding:
				goDirection(7);
				break;
			}
			return 1;
		case Verb::CastIdentify:
			print(msg(29, 9));
			return 1;
		case Verb::CastHeat:
			print(msg(29, 10));
			return 1;
		case Verb::CastCold:
			print(msg(29, 11));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_455 0x5017B: 468:steering wheel
int Logic::object455(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(29, 14));
			return 1;
		case Verb::Use:
			{
				static const int kLandings[] = {43, 93, 201, 251, 303, 338, 357, 394, 471};
				static const int kRealms[] = {1, 1, 2, 2, 3, 3, 3, 4, 5};
				if (_v.playingAsDog) {
					print(msg(29, 15));
					return 1;
				}
				if (_v.shipPlace == kLandings[5] && !_v.edmundRejoined && _v.edmundJoined) {
					speak(1248);
					print(msg(29, 16));
					return 1;
				}
				int realm = 0, others = 0;
				for (int i = 0; i < 9; i++) {
					if (_v.shipPlace == kLandings[i])
						realm = kRealms[i];
					else if (_w.hasAttr(kLandings[i], kAttrLanding))
						others++;
				}
				if (!others) {
					print(msg(29, 19));
					return 1;
				}
				const int place = _stage.choosePlace(realm, 1, -1);
				if (place == -1 || place == _v.shipPlace)
					print(msg(29, 18));
				else {
					_v.shipPlace = (int16)place;
					_x.noRoomText = 1;
					goToRoom(Obj::YourShip466);
					print(msg(29, 17));
				}
				return 1;
			}
		default:
			return 0;
		}
	}
	return 0;
}

// objh_457 0x5058A: 470:steering stone
int Logic::object457(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj < Obj::RuneBone348) {
				if (_dobj >= Obj::BookOfPryan && (_dobj <= Obj::BookOfPryan || _dobj == Obj::CrystalFragment278))
					print(msg(29, 20));
				else
					print(msg(29, 21), name(kThe, _dobj), name(kThe | kCapital | kVerb, _dobj, text(0x8178A /* slip */)), name(kObject, _dobj));
			} else if (_dobj > Obj::RuneBone351 && (_dobj < Obj::Pendant375 || (_dobj > Obj::Pendant375 && _dobj != Obj::Marker475)))
				print(msg(29, 21), name(kThe, _dobj), name(kThe | kCapital | kVerb, _dobj, text(0x8178A /* slip */)), name(kObject, _dobj));
			else
				print(msg(29, 20));
			return 1;
		case Verb::Transfer:
			return run(Verb::Transfer, _iobj, _dobj);
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(29, 54));
			return 1;
		case Verb::LookAt:
			print(msg(29, 55));
			if (!_v.steeringRuneArianus)
				print(msg(29, 56));
			else {
				print(msg(29, 57));
				if (_v.steeringRuneChelestra)
					print(text(0x8190A /* Chelestra, */));
				if (_v.steeringRuneAbarrach)
					print(text(0x81916 /* Abarrach, */));
				if (_v.steeringRunePryan)
					print(text(0x81921 /* Pryan, */));
				print(msg(29, 58));
			}
			return 1;
		case Verb::CastIdentify:
			print(msg(29, 23));
			return 1;
		case Verb::CastRuneTransfer:
			print(msg(29, 22));
			return 1;
		case Verb::Use:
			if (!_v.playingAsDog) {
				if (_v.shipPlace < Obj::CityLanding) {
					if (_v.shipPlace < Obj::CastleLanding) {
						if (_v.shipPlace == Obj::DrevlinLanding) {
							if (_w.isIn(Obj::BookOfPryan, kPlayer) && _w.isIn(Obj::AirSealPiece, kPlayer)) {
								print(msg(29, 37));
								_w.clearAttr(Obj::DrevlinLanding, kAttrLanding);
								_w.clearAttr(Obj::CastleLanding, kAttrLanding);
								_w.setAttr(Obj::NexusLanding, kAttrLanding);
								_v.shipPlace = Obj::NexusLanding;
								_v.arianusDone = 1;
								printChar(11);
								_stage.waitForInput(0);
								_stage.nexusVideo();
								_stage.redraw(16);
								startRoomMusic(_v.currentRoom);
							} else
								print(msg(29, 36));
						} else
							print(msg(29, 53));
					} else if (_v.shipPlace <= Obj::CastleLanding) {
						if (_w.isIn(Obj::BookOfPryan, kPlayer) && _w.isIn(Obj::AirSealPiece, kPlayer)) {
							print(msg(29, 37));
							_w.clearAttr(Obj::DrevlinLanding, kAttrLanding);
							_w.clearAttr(Obj::CastleLanding, kAttrLanding);
							_w.setAttr(Obj::NexusLanding, kAttrLanding);
							_v.shipPlace = Obj::NexusLanding;
							_v.arianusDone = 1;
							printChar(11);
							_stage.waitForInput(0);
							_stage.nexusVideo();
							_stage.redraw(16);
							startRoomMusic(_v.currentRoom);
						} else
							print(msg(29, 36));
					} else if (_v.shipPlace >= Obj::ElfLanding && (_v.shipPlace <= Obj::ElfLanding || _v.shipPlace == Obj::CitadelLanding)) {
						if (_w.isIn(Obj::CrystalFragment278, kPlayer) && _w.isIn(Obj::FireSealPiece, kPlayer)) {
							print(msg(29, 37));
							_w.clearAttr(Obj::ElfLanding, kAttrLanding);
							_w.clearAttr(Obj::CitadelLanding, kAttrLanding);
							_w.setAttr(Obj::NexusLanding, kAttrLanding);
							_v.pryanDone = 1;
							_v.shipPlace = Obj::NexusLanding;
							printChar(11);
							_stage.waitForInput(0);
							_stage.nexusVideo();
							_stage.redraw(16);
							startRoomMusic(_v.currentRoom);
						} else
							print(msg(29, 38));
					} else
						print(msg(29, 53));
				} else if (_v.shipPlace <= Obj::CityLanding) {
					if (_w.isIn(Obj::Pendant375, kPlayer) && _w.isIn(Obj::StoneSealPiece, kPlayer)) {
						print(msg(29, 37));
						_w.clearAttr(Obj::CityLanding, kAttrLanding);
						_w.clearAttr(Obj::PalaceLanding, kAttrLanding);
						_w.clearAttr(Obj::CaveLanding, kAttrLanding);
						_w.setAttr(Obj::NexusLanding, kAttrLanding);
						_v.abarrachDone = 1;
						_v.shipPlace = Obj::NexusLanding;
						printChar(11);
						_stage.waitForInput(0);
						_stage.nexusVideo();
						_stage.redraw(16);
						startRoomMusic(_v.currentRoom);
					} else
						print(msg(29, 39));
				} else {
					switch (_v.shipPlace) {
					case Obj::CaveLanding:
					case Obj::PalaceLanding:
						if (_w.isIn(Obj::Pendant375, kPlayer) && _w.isIn(Obj::StoneSealPiece, kPlayer)) {
							print(msg(29, 37));
							_w.clearAttr(Obj::CityLanding, kAttrLanding);
							_w.clearAttr(Obj::PalaceLanding, kAttrLanding);
							_w.clearAttr(Obj::CaveLanding, kAttrLanding);
							_w.setAttr(Obj::NexusLanding, kAttrLanding);
							_v.abarrachDone = 1;
							_v.shipPlace = Obj::NexusLanding;
							printChar(11);
							_stage.waitForInput(0);
							_stage.nexusVideo();
							_stage.redraw(16);
							startRoomMusic(_v.currentRoom);
						} else
							print(msg(29, 39));
						break;
					case Obj::BeachLanding:
						if (!_v.cityWardDispelled)
							print(msg(29, 40));
						else if (!_v.globeRuneNexus)
							print(msg(29, 41));
						else if (!_w.isIn(Obj::Stone, kPlayer))
							print(msg(29, 42));
						else {
							print(msg(29, 37));
							_w.clearAttr(Obj::BeachLanding, kAttrLanding);
							_w.setAttr(Obj::NexusLanding, kAttrLanding);
							_v.shipPlace = Obj::NexusLanding;
							_v.chelestraDone = 1;
							_w.move(Obj::NexusSealPiece, Obj::None, 0);
							_w.move(Obj::Xar, Obj::None, 0);
							_w.clearAttr(Obj::HistoryBook342, kAttrTakeOffered);
							_w.clearAttr(Obj::HistoryBook343, kAttrTakeOffered);
							_w.setAttr(Obj::HistoryBook342, kAttrPortable);
							_w.setAttr(Obj::HistoryBook343, kAttrPortable);
							_w.setAttr(Obj::LabyrinthGate, kAttrOpen);
							printChar(11);
							_stage.waitForInput(0);
							_stage.nexusVideo();
							_stage.redraw(16);
							startRoomMusic(_v.currentRoom);
						}
						break;
					case Obj::NexusLanding:
						if (!_v.chelestraDone) {
							if (!_v.reportedToXar)
								print(msg(29, 44));
							else if (!_v.abarrachDone) {
								if (!_v.pryanDone) {
									if (!_v.arianusDone) {
										if (!_v.steeringRuneArianus)
											print(msg(29, 52));
										else {
											print(msg(29, 51));
											_v.reportedToXar = _v.playingAsDog;
											printChar(11);
											_stage.waitForInput(0);
											_stage.nexusVideo();
											_w.setAttr(Obj::DrevlinLanding, kAttrLanding);
											_w.clearAttr(Obj::NexusLanding, kAttrLanding);
											_w.clearAttr(Obj::CastleLanding, kAttrLanding);
											_v.shipPlace = Obj::DrevlinLanding;
											_stage.choosePlace(1, 3, -1);
											startRoomMusic(_v.currentRoom);
										}
									} else if (!_v.steeringRunePryan)
										print(msg(29, 50));
									else {
										print(msg(29, 49));
										_v.reportedToXar = 0;
										printChar(11);
										_stage.waitForInput(0);
										_stage.nexusVideo();
										_w.setAttr(Obj::ElfLanding, kAttrLanding);
										_w.setAttr(Obj::CitadelLanding, kAttrLanding);
										_w.clearAttr(Obj::NexusLanding, kAttrLanding);
										_v.shipPlace = Obj::CitadelLanding;
										_stage.choosePlace(2, 3, -1);
										startRoomMusic(_v.currentRoom);
									}
								} else if (!_v.steeringRuneAbarrach)
									print(msg(29, 48));
								else {
									print(msg(29, 47));
									_v.reportedToXar = _v.playingAsDog;
									printChar(11);
									_stage.waitForInput(0);
									_stage.nexusVideo();
									_w.setAttr(Obj::CityLanding, kAttrLanding);
									_w.clearAttr(Obj::NexusLanding, kAttrLanding);
									_w.clearAttr(Obj::PalaceLanding, kAttrLanding);
									_w.clearAttr(Obj::CaveLanding, kAttrLanding);
									_v.shipPlace = Obj::CityLanding;
									_stage.choosePlace(3, 3, -1);
									startRoomMusic(_v.currentRoom);
								}
							} else if (!_v.steeringRuneChelestra)
								print(msg(29, 46));
							else {
								_v.reportedToXar = _v.playingAsDog;
								print(msg(29, 45));
								printChar(11);
								_stage.waitForInput(0);
								_stage.nexusVideo();
								_w.setAttr(Obj::BeachLanding, kAttrLanding);
								_w.clearAttr(Obj::NexusLanding, kAttrLanding);
								_v.shipPlace = Obj::BeachLanding;
								_stage.choosePlace(4, 3, -1);
								startRoomMusic(_v.currentRoom);
							}
						} else
							print(msg(29, 43));
						break;
					default:
						print(msg(29, 53));
						break;
					}
				}
			} else
				print(msg(29, 35));
			return 1;
		case Verb::Transfer:
			if (!_w.isIn(Obj::SteeringStone, Obj::YourShip466)) {
				switch (_iobj) {
				case Obj::CrystalFragment278:
					print(msg(29, 24), name(kThe | kCapital, Obj::CrystalFragment278), name(kThe, Obj::CrystalFragment278));
					break;
				case Obj::Pendant375:
					if (!_w.hasAttr(Obj::Pendant375, kAttrOwn)) {
						if (!_v.steeringRuneChelestra) {
							_v.steeringRuneChelestra = 1;
							_w.setAttr(Obj::Pendant375, kAttrOwn);
							_stage.shipLeaves(4);
							print(msg(29, 34), name(kThe, Obj::Pendant375), name(kThe, _dobj));
							addScore(10, true, false);
						} else
							print(msg(29, 30));
					} else if (!_v.globeRuneNexus) {
						_w.setAttr(Obj::Pendant375, kAttrOwn);
						_v.globeRuneNexus = 1;
						_v.globeRunesShown = 1;
						print(msg(29, 32), name(kThe, Obj::Pendant375));
						addScore(10, true, false);
						_w.setDefaultVerb(Obj::Globe, Verb::Use);
					} else
						print(msg(29, 31));
					break;
				case Obj::Marker475:
					print(msg(29, 24), name(kThe | kCapital, Obj::Marker475), name(kThe, Obj::Marker475));
					break;
				default:
					print(msg(29, 25), name(kThe, _iobj));
					break;
				}
			} else if (_iobj != Obj::FireSealPiece && _iobj != Obj::StoneSealPiece && _iobj != Obj::AirSealPiece) {
				switch (_iobj) {
				case Obj::BookOfPryan:
					if (!_v.steeringRunePryan) {
						_v.steeringRunePryan = 1;
						_w.setAttr(Obj::BookOfPryan, kAttrOwn);
						_stage.shipLeaves(2);
						print(msg(29, 34), name(kThe, Obj::BookOfPryan), name(kThe, _dobj));
						addScore(10, true, false);
					} else
						print(msg(29, 28));
					break;
				case Obj::CrystalFragment278:
					if (!_v.steeringRuneAbarrach) {
						_v.steeringRuneAbarrach = 1;
						_w.setAttr(Obj::CrystalFragment278, kAttrOwn);
						_stage.shipLeaves(3);
						print(msg(29, 34), name(kThe, Obj::CrystalFragment278), name(kThe, _dobj));
						addScore(10, true, false);
					} else
						print(msg(29, 29));
					break;
				case Obj::Pendant375:
					if (!_w.hasAttr(Obj::Pendant375, kAttrOwn)) {
						if (!_v.steeringRuneChelestra) {
							_v.steeringRuneChelestra = 1;
							_w.setAttr(Obj::Pendant375, kAttrOwn);
							_stage.shipLeaves(4);
							print(msg(29, 34), name(kThe, Obj::Pendant375), name(kThe, _dobj));
							addScore(10, true, false);
						} else
							print(msg(29, 30));
					} else if (!_v.globeRuneNexus) {
						_w.setAttr(Obj::Pendant375, kAttrOwn);
						_v.globeRuneNexus = 1;
						_v.globeRunesShown = 1;
						print(msg(29, 32), name(kThe, Obj::Pendant375));
						addScore(10, true, false);
						_w.setDefaultVerb(Obj::Globe, Verb::Use);
					} else
						print(msg(29, 31));
					break;
				case Obj::Marker475:
					if (!_v.steeringRuneArianus) {
						_v.steeringRuneArianus = 1;
						_w.setAttr(Obj::Marker475, kAttrOwn);
						_stage.shipLeaves(1);
						print(msg(29, 34), name(kThe, Obj::Marker475), name(kThe, _dobj));
						addScore(10, true, false);
					} else
						print(msg(29, 27));
					break;
				default:
					print(msg(29, 33), name(kThe, _iobj));
					break;
				}
			} else
				print(msg(29, 26));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_458 0x51042: 471:Nexus Landing
int Logic::object458(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(29, 59));
		break;
	case Phase::Entered:
		_w.addVerb(Obj::LabyrinthGate, Verb::GoTo);
		_w.setDefaultVerb(Obj::LabyrinthGate, Verb::GoTo);
		break;
	case Phase::Leaving:
		_w.removeVerb(Obj::LabyrinthGate, Verb::GoTo);
		_w.setDefaultVerb(Obj::LabyrinthGate, Verb::LookAt);
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x971FD, 1);
	case Phase::Redrawn:
		_stage.hideOverlays(0x97209, 3);
		break;
	}
	return 0;
}

// objh_465 0x5111D: 479:Gateway
int Logic::object465(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Open:
			return run(Verb::Open, Obj::LabyrinthGate, _iobj);
		case Verb::Close:
			return run(Verb::Close, Obj::LabyrinthGate, _iobj);
		default:
			return 0;
		}
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(29, 60));
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.gatewayLoaded = 0;
		break;
	case Phase::DrawRoom: {
		int slot = 0;
		if (_x.gatewayLoaded == 0 && _x.noAnimations == 0) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			if (_stage.gatewayVideo() == 0)
				slot = _stage.loadAnimation(pic(56, 58), 56, 0, 0);
			else
				slot = _stage.loadAnimation(pic(56, 114), 31, 0, 0);
			_stage.setAnimationCallback(slot, 0x510E7);
			_x.gatewayLoaded = 1;
		}
		return _stage.drawOverlays(0x97231, 1);
	}
	case Phase::Redrawn:
		_stage.hideOverlays(0x9723D, 6);
		break;
	}
	return 0;
}

// objh_466 0x51247: 480:Labyrinth gate
int Logic::object466(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::Gateway)
				print(msg(29, 62));
			else if (!_v.vinesFrozen && _v.currentRoom != Obj::NexusLanding)
				print(msg(29, 64));
			else
				print(msg(29, 63));
			return 1;
		case Verb::Shoot:
			if (_v.currentRoom == Obj::NorthField && !_v.vinesFrozen) {
				print(msg(29, 61));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(29, 71));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom != Obj::Gateway && _v.currentRoom != Obj::NexusLanding)
				print(msg(29, 73));
			else
				print(msg(29, 72));
			return 1;
		case Verb::Open:
			if (!_w.hasAttr(Obj::LabyrinthGate, kAttrOpen)) {
				if (_v.currentRoom == Obj::NexusLanding)
					print(msg(29, 66));
				else
					print(msg(29, 67));
			} else
				print(msg(29, 65));
			return 1;
		case Verb::Close:
			if (!_w.hasAttr(Obj::LabyrinthGate, kAttrOpen))
				print(msg(29, 68));
			else if (_v.currentRoom == Obj::NexusLanding)
				print(msg(29, 66));
			else if (_v.currentRoom == Obj::NorthField)
				print(msg(29, 69));
			else
				print(msg(29, 70));
			return 1;
		case Verb::GoTo:
			goDirection(2);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_467 0x513F4: 481:mountains
int Logic::object467(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Shoot:
			print(msg(29, 74));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(29, 75));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom < Obj::Otherwhere) {
				switch (_v.currentRoom) {
				case Obj::DrevlinLanding:
					print(msg(29, 81));
					break;
				case Obj::ShipDeck:
					if (!_v.shipAtCity)
						print(msg(29, 81));
					else
						print(msg(29, 82));
					break;
				}
			} else if (_v.currentRoom <= Obj::Otherwhere)
				print(msg(29, 80));
			else if (_v.currentRoom < Obj::NexusLanding) {
				if (_v.currentRoom == Obj::NorthField)
					print(msg(29, 83));
			} else if (_v.currentRoom <= Obj::NexusLanding || _v.currentRoom == Obj::Gateway)
				print(msg(29, 83));
			return 1;
		case Verb::Climb:
			if (_v.currentRoom < Obj::Otherwhere) {
				switch (_v.currentRoom) {
				case Obj::DrevlinLanding:
					print(msg(29, 78));
					break;
				case Obj::ShipDeck:
					print(msg(29, 77));
					break;
				}
			} else if (_v.currentRoom <= Obj::Otherwhere)
				print(msg(29, 76));
			else if (_v.currentRoom < Obj::NexusLanding) {
				if (_v.currentRoom == Obj::NorthField)
					print(msg(29, 79));
			} else if (_v.currentRoom <= Obj::NexusLanding || _v.currentRoom == Obj::Gateway)
				print(msg(29, 79));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_409 0x51508: 421:paths
int Logic::object409(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(29, 84), name(kThe, _dobj), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Follow:
			goDirection(1);
			return 1;
		case Verb::LookAt:
			print(msg(29, 87));
			return 1;
		case Verb::CastIdentify:
			print(msg(29, 86));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(29, 85));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_459 0x517FD: 472:Xar's Room
int Logic::object459(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_w.isIn(Obj::Xar, _v.currentRoom))
			print(msg(29, 88), 0);
		else
			print(msg(29, 88), msg(29, 89));
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.xarsRoomLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (_w.isIn(Obj::Xar, Obj::XarsRoom)) {
			_stage.selectPictureWindow(1);
			if (_x.xarsRoomLoaded == 0) {
				_stage.stopAnimations();
				_stage.unloadPictures();
				_x.xarFrame = 4;
				_x.xarSlot = _stage.loadAnimation(pic(57, 204), 2, 1, 0);
				_stage.setAnimationCallback(_x.xarSlot, 0x515D4);
				_x.xarsRoomLoaded = 1;
			} else if (_x.xarFrame != 1) {
				_x.xarFrame = 0;
				_stage.removeAnimation(_x.xarSlot);
				_x.xarSlot = _stage.loadAnimation(pic(57, 177), 3, 1, 0);
				_stage.setAnimationCallback(_x.xarSlot, 0x515D4);
				_stage.startAnimations();
			}
		}
		return _stage.drawOverlays(0x97289, 5);
	case Phase::Redrawn:
		_stage.hideOverlays(0x972C5, 4);
		break;
	}
	return 0;
}

// objh_461 0x51A0D: 474:Xar
int Logic::object461(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (!_v.xarKilled) {
				if (_dobj != Obj::AirSealPiece && _dobj != Obj::FireSealPiece && _dobj != Obj::StoneSealPiece && !_v.reportedToXar) {
					speak(1514);
					print(msg(29, 91));
					return 1;
				}
				switch (_dobj) {
				case Obj::JarOfMarmalade:
					speak(1521);
					print(msg(29, 98));
					return 1;
				case Obj::AirSealPiece:
				case Obj::FireSealPiece:
				case Obj::StoneSealPiece:
				case Obj::WaterSealPiece:
					return run(Verb::TalkTo, Obj::Xar, Obj::None);
				case Obj::Zinger:
					speak(1522);
					print(msg(29, 99));
					return 1;
				case Obj::Shear104:
					speak(1526);
					print(msg(29, 103));
					return 1;
				case Obj::Book109:
					speak(1527);
					print(msg(29, 104));
					return 1;
				case Obj::Salve:
					speak(1523);
					print(msg(29, 100));
					return 1;
				case Obj::BookOfPryan:
					speak(1524);
					print(msg(29, 101));
					return 1;
				case Obj::Handbook147:
					speak(1525);
					print(msg(29, 102));
					return 1;
				case Obj::Journal169:
					speak(1533);
					print(msg(29, 110));
					return 1;
				case Obj::Doll:
					speak(1534);
					print(msg(29, 111));
					return 1;
				case Obj::Arrow:
					speak(1535);
					print(msg(29, 112));
					return 1;
				case Obj::CrystalFragment278:
					speak(((_w.isIn(Obj::Pendant375, kPlayer)) + 1518));
					if (!_w.isIn(Obj::Pendant375, kPlayer))
						print(msg(29, 95), msg(29, 96));
					else
						print(msg(29, 95), 0);
					return 1;
				case Obj::Book335:
					speak(1520);
					print(msg(29, 97));
					return 1;
				case Obj::RuneBone348:
				case Obj::RuneBone349:
				case Obj::RuneBone350:
				case Obj::RuneBone351:
					speak(1515);
					print(msg(29, 92));
					return 1;
				case Obj::Robe:
					speak(1516);
					print(msg(29, 93));
					return 1;
				case Obj::SpellBook355:
					speak(1517);
					print(msg(29, 94));
					return 1;
				case Obj::KeyRing:
					speak(1530);
					print(msg(29, 107));
					return 1;
				case Obj::Pendant375:
					speak(1531);
					print(msg(29, 108));
					return 1;
				case Obj::Bottle388:
					speak(1532);
					print(msg(29, 109));
					return 1;
				case Obj::Marker475:
					speak(1528);
					print(msg(29, 105));
					return 1;
				case Obj::Glowlamp477:
					speak(1529);
					print(msg(29, 106));
					return 1;
				default:
					speak(1536);
					print(msg(29, 113));
					return 1;
				}
			}
			print(msg(29, 90), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_v.xarResurrected) {
				if (!_v.xarKilled) {
					if (!_w.isIn(Obj::Xar, Obj::XarsRoom))
						print(msg(29, 125), 0);
					else
						print(msg(29, 125), msg(29, 126));
				} else
					print(msg(29, 124));
			} else
				print(msg(29, 123));
			return 1;
		case Verb::TalkTo:
			if (!_v.xarResurrected) {
				if (!_v.xarKilled) {
					if (!_w.isIn(Obj::AirSealPiece, kPlayer)) {
						if (!_w.isIn(Obj::FireSealPiece, kPlayer)) {
							if (!_w.isIn(Obj::StoneSealPiece, kPlayer)) {
								if (!_v.arianusDone) {
									if (!_w.hasAttr(Obj::XarsRoom, kAttrOwn)) {
										converse(1006, pic(80, 0));
										_w.setAttr(Obj::XarsRoom, kAttrOwn);
									} else
										converse(1007, pic(80, 0));
								} else
									converse(1008, pic(80, 0));
							} else {
								setDialogFlag(32917, 3, false);
								setDialogFlag(32917, 4, false);
								setDialogFlag(32917, 5, false);
								setDialogFlag(32917, 6, true);
								setDialogFlag(32917, 7, true);
								if (!dialogFlag(32917, 2))
									setDialogFlag(32917, 8, true);
								_w.move(Obj::StoneSealPiece, Obj::None, 0);
								converse(1090, pic(80, 0));
							}
						} else {
							_w.move(Obj::FireSealPiece, Obj::None, 0);
							setDialogFlag(32917, 0, false);
							setDialogFlag(32917, 1, false);
							setDialogFlag(32917, 3, true);
							setDialogFlag(32917, 4, true);
							setDialogFlag(32917, 5, true);
							converse(1087, pic(80, 0));
						}
					} else {
						_w.move(Obj::AirSealPiece, Obj::None, 0);
						setDialogFlag(32917, 2, true);
						setDialogFlag(32917, 0, true);
						setDialogFlag(32917, 1, true);
						setDialogFlag(32917, 10, false);
						setDialogFlag(32916, 9, false);
						converse(1084, pic(80, 0));
					}
					_v.reportedToXar = 1;
					if (!_w.isIn(Obj::Marker475, kPlayer) && _w.hasAttr(Obj::Marker475, kAttrOwn) && !_v.arianusDone) {
						take(Obj::Marker475);
						_w.setAttr(Obj::NexusLanding, kAttrLanding);
						learnSpell(Verb::CastRuneTransfer);
						learnSpell(Verb::CastIdentify);
						print(msg(29, 132));
					}
				} else
					print(msg(29, 131));
			} else {
				speak(1538);
				print(msg(29, 130));
				_v.xarHeartClueHeard = 1;
				if (!_v.scoredXarTalk) {
					_v.scoredXarTalk = 1;
					addScore(10, true, false);
				}
			}
			return 1;
		case Verb::CastIdentify:
			if (!_v.xarKilled) {
				if (!_v.xarResurrected)
					print(msg(29, 116));
				else
					print(msg(29, 115));
			} else
				print(msg(29, 114));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			if (!_v.xarKilled) {
				speak(1537);
				print(msg(29, 122));
			} else
				print(msg(29, 117));
			return 1;
		case Verb::CastRuneTransfer:
			if (!_v.xarKilled) {
				speak(1537);
				print(msg(29, 122));
			} else
				print(msg(29, 121));
			return 1;
		case Verb::CastSwap:
			if (!_v.xarKilled) {
				speak(1537);
				print(msg(29, 122));
			} else
				print(msg(29, 120));
			return 1;
		case Verb::CastPossession:
			if (!_v.xarKilled) {
				speak(1537);
				print(msg(29, 122));
			} else
				print(msg(29, 119));
			return 1;
		case Verb::CastHunger:
			if (!_v.xarKilled) {
				speak(1537);
				print(msg(29, 122));
			} else
				print(msg(29, 118));
			return 1;
		case Verb::CastResurrection:
			if (!_v.xarResurrected) {
				if (!_v.xarKilled)
					print(msg(29, 128));
				else {
					printChar(11);
					showWindow(msg(29, 129));
					_v.xarResurrected = 1;
					addScore(25, false, false);
				}
			} else
				print(msg(29, 127));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_456 0x521E9: 469:beam
int Logic::object456(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Rug)
				return 0;
			print(msg(29, 133), name(kThe | kCapital, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(29, 134));
			return 1;
		case Verb::LookAt:
			print(msg(29, 135));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_462 0x52269: 475:marker, 476:marker
int Logic::object462(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(29, 136));
			return 1;
		case Verb::CastRuneTransfer:
			postCommand(Verb::Transfer, _dobj, Obj::None);
			_stage.showCommand(0, Verb::Transfer, _dobj, Obj::None, Obj::None, Obj::None);
			return 1;
		case Verb::Transfer:
			if (_iobj == Obj::SteeringStone)
				return run(Verb::Transfer, Obj::SteeringStone, Obj::Marker475);
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_464 0x52300: 478:glowlamp
int Logic::object464(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Shoot:
			print(msg(29, 137));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.hasAttr(Obj::Glowlamp478, kAttrOwn)) {
				speak(1539);
				print(msg(29, 138));
				_w.setAttr(Obj::Glowlamp478, kAttrOwn);
				take(Obj::Glowlamp477);
				_w.setDefaultVerb(Obj::Glowlamp478, Verb::LookAt);
			} else if (!_w.isInside(Obj::Xar, _v.currentRoom))
				print(msg(29, 140));
			else
				print(msg(29, 139));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::XarsRoom)
				print(msg(29, 142), msg(29, 143));
			else
				print(msg(29, 142), 0);
			return 1;
		case Verb::CastIdentify:
			print(msg(29, 141));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_463 0x5241F: 477:glowlamp
int Logic::object463(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Shoot:
			print(msg(29, 144));
			_w.move(Obj::Glowlamp477, Obj::None, 0);
			_v.shipLampPlaced = 0;
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.currentRoom == Obj::XarsRoom) {
				speak(1539);
				print(msg(29, 138));
				take(Obj::Glowlamp477);
			} else
				print(msg(29, 145));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::XarsRoom)
				print(msg(29, 142), msg(29, 143));
			else
				print(msg(29, 142), 0);
			return 1;
		case Verb::CastIdentify:
			print(msg(29, 141));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_460 0x52514: 473:Nexus Seal Piece
int Logic::object460(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(29, 154));
			return 1;
		case Verb::Put:
			if (_iobj == Obj::Focus) {
				if (!_w.isIn(Obj::AirSealPiece, kPlayer) && !_w.isIn(Obj::WaterSealPiece, kPlayer) && !_w.isIn(Obj::StoneSealPiece, kPlayer)) {
					if (!_v.focusAimed) {
						if (_v.focusPosition == 28) {
							showWindow(msg(29, 148));
							speak(1491);
							showWindow(msg(29, 149));
							showWindow(msg(29, 150));
							gameOver();
						} else if (_v.focusPosition != 17 && _v.focusPosition != 34 && _v.focusPosition != 35 && _v.focusPosition != 40)
							print(msg(29, 153));
						else {
							showWindow(msg(29, 151));
							showWindow(msg(29, 152));
							gameOver();
						}
					} else {
						addScore(1500 - _v.score, false, true);
						_stage.waitForInput(0);
						_stage.fadeOutSound(2572);
						_stage.ending();
						_stage.quit();
					}
				} else
					print(msg(29, 147));
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(29, 155));
			return 1;
		case Verb::CastIdentify:
			print(msg(29, 146));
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

// exit_fn_53 0x526EA: 466:Your Ship n, 466:Your Ship s, 466:Your Ship e, 466:Your Ship nw, 466:Your Ship ne, 466:Your Ship sw, 466:Your Ship se, 466:Your Ship up, 466:Your Ship down
int Logic::exit53(bool) {
	// The other way round than the exit that leads from the landing to the ship
	for (int i = 0; i < kExitCount; i++) {
		if (kExits[i].room == _v.shipPlace && kExits[i].kind == kRoomExit && kExits[i].target == Obj::YourShip466 &&
				opposite(kExits[i].direction) == _direction)
			return _v.shipPlace;
	}
	return Obj::None;
}

// exit_fn_55 0x52761: 479:Gateway n
int Logic::exit55(bool going) {
	if (!going)
		return Obj::SouthField;
	if (!_w.hasAttr(Obj::LabyrinthGate, kAttrOpen)) {
		print(msg(29, 156));
		return Obj::None;
	}
	return Obj::SouthField;
}

} // namespace DGate
