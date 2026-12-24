#include "dgate/logic/logic.h"

namespace DGate {

// objh_090 0x2D7FF: 93:Castle Landing
int Logic::object090(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(14, 0));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		_w.setDefaultVerb(Obj::Castle, Verb::GoTo);
		_w.addVerb(Obj::Castle, Verb::GoTo);
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_w.setDefaultVerb(Obj::Castle, Verb::LookAt);
		_w.removeVerb(Obj::Castle, Verb::GoTo);
		break;
	case Phase::Redrawn:
		_stage.hideOverlays(0x9400B, 1);
		break;
	}
	return 0;
}

// objh_091 0x2D8A1: 94:Castle Gate
int Logic::object091(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(14, 1));
		break;
	case Phase::Redrawn:
		_stage.hideOverlays(0x94017, 2);
		break;
	}
	return 0;
}

// objh_092 0x2D8E9: 95:guards
int Logic::object092(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj == Obj::Ring) {
				_w.move(Obj::Ring, Obj::None, 0);
				addScore(5, false, true);
				showWindow(msg(14, 2));
				showWindow(msg(14, 3));
				_v.kingMet = 1;
				_stage.playMusic(29, 0);
				converse(1103, pic(81, 106));
				startRoomMusic(_v.currentRoom);
				showWindow(msg(14, 4));
			} else {
				speak(1302);
				print(msg(14, 5), name(kA, _dobj));
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(14, 8));
			return 1;
		case Verb::TalkTo:
			if (!_v.kingMet) {
				if (!_w.hasAttr(Obj::Guards, kAttrOwn)) {
					_w.setAttr(Obj::Guards, kAttrOwn);
					converse(1132, pic(81, 67));
				} else
					converse(1133, pic(81, 67));
			} else
				converse(1146, pic(81, 67));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			speak(1304);
			print(msg(14, 7));
			return 1;
		case Verb::CastSwap:
			speak(1303);
			print(msg(14, 6));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_093 0x2DA8C: 96:castle
int Logic::object093(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::CastleLanding) {
				print(msg(14, 9), name(kThe, _dobj));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(14, 11));
			return 1;
		case Verb::LookAt:
			print(msg(14, 10));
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

// objh_094 0x2DB2B: 97:path
int Logic::object094(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::CitadelLanding && _dobj == Obj::BlackDisk)
				return run(Verb::Put, Obj::BlackDisk, Obj::CitadelLanding);
			print(msg(14, 12), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Follow:
			if (_v.currentRoom < Obj::Forest267) {
				switch (_v.currentRoom) {
				case Obj::ShipDeck:
					goDirection(1);
					break;
				case Obj::CastleGate:
				case Obj::CitadelLanding:
					goDirection(7);
					break;
				case Obj::CastleWall:
					goDirection(3);
					break;
				}
				return 1;
			}
			if (_v.currentRoom <= Obj::Forest269) {
				goDirection(1);
				return 1;
			}
			if (_v.currentRoom < Obj::VortexEntrance) {
				switch (_v.currentRoom) {
				case Obj::Field304:
					goDirection(3);
					return 1;
				case Obj::PalaceLanding:
					return run(Verb::GoTo, Obj::Palace, Obj::None);
				default:
					return 1;
				}
			}
			if (_v.currentRoom <= Obj::VortexEntrance)
				goDirection(1);
			else {
				switch (_v.currentRoom) {
				case Obj::Path429:
					goDirection(1);
					break;
				case Obj::NexusLanding:
					goDirection(2);
					break;
				}
			}
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom < Obj::Forest267) {
				switch (_v.currentRoom) {
				case Obj::ShipDeck:
					print(msg(14, 13));
					break;
				case Obj::CastleGate:
				case Obj::CastleWall:
					print(msg(14, 17));
					break;
				case Obj::CitadelLanding:
					print(msg(14, 19));
					break;
				}
				return 1;
			}
			if (_v.currentRoom <= Obj::Forest269) {
				print(msg(14, 15));
				return 1;
			}
			if (_v.currentRoom < Obj::VortexEntrance) {
				switch (_v.currentRoom) {
				case Obj::Field304:
					print(msg(14, 18));
					break;
				case Obj::PalaceLanding:
					print(msg(14, 16));
					break;
				}
				return 1;
			}
			if (_v.currentRoom <= Obj::VortexEntrance) {
				const int done = run(Verb::LookAt, Obj::Paths, Obj::None);
				return done;
			}
			if (_v.currentRoom < Obj::Path429)
				return 1;
			if (_v.currentRoom <= Obj::Path429) {
				const int done = run(Verb::LookAt, Obj::Paths, Obj::None);
				return done;
			}
			if (_v.currentRoom == Obj::NexusLanding)
				print(msg(14, 14));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_095 0x2DD2A: 98:trees
int Logic::object095(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::SouthField) {
				print(msg(14, 20), name(kThe, _dobj));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(14, 29));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom < Obj::OutsideCitadel) {
				if (_v.currentRoom < Obj::ElfLanding) {
					if (_v.currentRoom >= Obj::CastleLanding && (_v.currentRoom <= Obj::CastleGate || _v.currentRoom == Obj::CastleWall))
						print(msg(14, 34));
					else
						print(msg(14, 36));
				} else if (_v.currentRoom <= Obj::ElfLanding)
					print(msg(14, 32));
				else {
					switch (_v.currentRoom) {
					case Obj::Maw221:
						print(msg(14, 33));
						break;
					case Obj::Campsite:
						print(msg(14, 32));
						break;
					default:
						print(msg(14, 36));
						break;
					}
				}
			} else if (_v.currentRoom <= Obj::OutsideCitadel)
				print(msg(14, 31));
			else if (_v.currentRoom < Obj::CaveEntrance) {
				switch (_v.currentRoom) {
				case Obj::CitadelLanding:
					print(msg(14, 31));
					break;
				case Obj::Otherwhere:
					print(msg(14, 30));
					break;
				default:
					print(msg(14, 36));
					break;
				}
			} else if (_v.currentRoom <= Obj::CaveEntrance)
				print(msg(14, 35));
			else if (_v.currentRoom < Obj::Clearing445) {
				if (_v.currentRoom == Obj::Village)
					print(msg(14, 35));
				else
					print(msg(14, 36));
			} else if (_v.currentRoom > Obj::Clearing445 && (_v.currentRoom < Obj::NorthField || _v.currentRoom > Obj::SouthField))
				print(msg(14, 36));
			else
				print(msg(14, 35));
			return 1;
		case Verb::Climb:
			if (_v.currentRoom < Obj::OutsideCitadel) {
				switch (_v.currentRoom) {
				case Obj::CastleLanding:
				case Obj::CastleWall:
				case Obj::ElfLanding:
				case Obj::Campsite:
					print(msg(14, 27));
					break;
				case Obj::CastleGate:
					speak(1305);
					print(msg(14, 25));
					break;
				case Obj::Maw221:
					print(msg(14, 24));
					break;
				default:
					print(msg(14, 28));
					break;
				}
			} else if (_v.currentRoom <= Obj::OutsideCitadel)
				print(msg(14, 23));
			else if (_v.currentRoom < Obj::CaveEntrance) {
				switch (_v.currentRoom) {
				case Obj::CitadelLanding:
					print(msg(14, 22));
					break;
				case Obj::Otherwhere:
					print(msg(14, 21));
					break;
				default:
					print(msg(14, 28));
					break;
				}
			} else if (_v.currentRoom <= Obj::CaveEntrance)
				print(msg(14, 26));
			else if (_v.currentRoom < Obj::Clearing445) {
				if (_v.currentRoom == Obj::Village)
					print(msg(14, 26));
				else
					print(msg(14, 28));
			} else if (_v.currentRoom > Obj::Clearing445 && (_v.currentRoom < Obj::NorthField || _v.currentRoom > Obj::SouthField))
				print(msg(14, 28));
			else
				print(msg(14, 26));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_096 0x2DF93: 99:gate
int Logic::object096(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			speak(1306);
			print(msg(14, 37), name(kThe, _dobj), name(kName, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(14, 11));
			return 1;
		case Verb::LookAt:
			print(msg(14, 41));
			return 1;
		case Verb::Open:
			speak(1307);
			print(msg(14, 38));
			return 1;
		case Verb::Close:
			print(msg(14, 39));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			speak(1308);
			print(msg(14, 40));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_097 0x2E0A2: 100:Castle Wall
int Logic::object097(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(14, 42), !_w.hasAttr(Obj::Shutter102, kAttrOpen) ? msg(14, 44) : msg(14, 43));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x9402F, 3);
	case Phase::Redrawn:
		_stage.hideOverlays(0x94053, 4);
		break;
	}
	return 0;
}

// objh_098 0x2E11A: 101:window
int Logic::object098(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_w.hasAttr(Obj::Shutter102, kAttrOpen))
				print(msg(14, 45));
			else
				print(msg(14, 46), name(kThe, _dobj), name(kThe | kCapital | kVerb, _dobj, text(0x81370 /* strike */)), name(kVerb, _dobj,
						text(0x812E7 /* fall */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(14, 47));
			return 1;
		case Verb::Open:
			return run(Verb::Open, Obj::Shutter102, Obj::None);
		case Verb::Close:
			return run(Verb::Close, Obj::Shutter102, Obj::None);
		case Verb::Enter:
			return run(Verb::Enter, Obj::Shutter102, Obj::None);
		default:
			return 0;
		}
	}
	return 0;
}

// objh_099 0x2E2D5: 102:shutter
int Logic::object099(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(14, 51), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(14, 53));
			return 1;
		case Verb::LookAt:
			print(msg(14, 62));
			if (!_v.shutterBarLifted)
				print(msg(14, 63));
			else if (!_w.hasAttr(Obj::Shutter102, kAttrOpen))
				print(text(0x81386 /* It's closed. */));
			else
				print(text(0x81393));
			return 1;
		case Verb::Open:
			if (!_v.shutterBarLifted)
				print(msg(14, 56));
			else if (!_w.hasAttr(Obj::Shutter102, kAttrOpen)) {
				_w.setAttr(Obj::Shutter102, kAttrOpen);
				_w.setDefaultVerb(Obj::Shutter102, Verb::Enter);
				_w.setDefaultVerb(Obj::Window101, Verb::Enter);
				print(msg(14, 58));
				_stage.showPictures(-1, pic(57, 115), 3);
				if (!_v.realityPocketLearned) {
					printChar(11);
					_stage.waitForInput(0);
					_stage.playCutscene(0x94083, 3, 0x2E211);
					print(msg(14, 59));
					learnSpell(Verb::CastCreateRealityPocket);
					_v.realityPocketLearned = 1;
				}
			} else
				print(msg(14, 57));
			return 1;
		case Verb::Close:
			if (!_w.hasAttr(Obj::Shutter102, kAttrOpen))
				print(msg(14, 60));
			else {
				print(msg(14, 61));
				_stage.showFrame(pic(57, 115), 3, 1);
				_w.setDefaultVerb(Obj::Shutter102, Verb::Open);
				_w.setDefaultVerb(Obj::Window101, Verb::Open);
				_w.clearAttr(Obj::Shutter102, kAttrOpen);
			}
			return 1;
		case Verb::Enter:
		case Verb::GoThru:
			if (!_w.hasAttr(Obj::Shutter102, kAttrOpen)) {
				if (!_v.shutterBarLifted)
					print(msg(14, 55));
				else
					print(msg(14, 54));
			} else
				goDirection(1);
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(14, 52));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_100 0x2E56A: 103:bar
int Logic::object100(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(14, 64), name(kThe | kCapital, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(14, 69));
			return 1;
		case Verb::LookAt:
			print(msg(14, 70));
			return 1;
		case Verb::Push:
		case Verb::Pull:
			print(msg(14, 65));
			return 1;
		case Verb::Lift:
			if (_iobj < Obj::ElbowPipe55) {
				if (_iobj >= Obj::ElbowPipe28 && (_iobj <= Obj::ElbowPipe28 || _iobj == Obj::ElbowPipe34)) {
					print(msg(14, 68));
					return 1;
				}
				return 0;
			}
			if (_iobj <= Obj::ElbowPipe55) {
				print(msg(14, 68));
				return 1;
			}
			switch (_iobj) {
			case Obj::TPipe:
				print(msg(14, 68));
				return 1;
			case Obj::Shear104:
				if (!_w.isIn(Obj::Shear104, kPlayer))
					print(msg(14, 66));
				else {
					_v.shutterBarLifted = 1;
					_w.move(Obj::Bar103, Obj::None, 0);
					_stage.redraw(32);
					_stage.playSound(2516, 1, 0);
					print(msg(14, 67));
					addScore(5, true, false);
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

// objh_101 0x2E6FB: 104:shear
int Logic::object101(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj == Obj::Shear433) {
				print(msg(14, 71));
				_w.move(Obj::Shear104, Obj::None, 0);
				_w.move(Obj::Shear433, Obj::None, 0);
				take(Obj::Shears);
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(!_w.isIn(Obj::Shear104, kPlayer) ? msg(14, 73) : msg(14, 72));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_102 0x2E7EB: 105:Trian's Room
int Logic::object102(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(14, 74));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		_w.removeVerb(Obj::Tapestry, Verb::Enter);
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x940AB, 5);
	case Phase::Redrawn:
		_stage.hideOverlays(0x940E7, 3);
		break;
	}
	return 0;
}

// objh_103 0x2E868: 106:tapestry
int Logic::object103(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(14, 75), name(kThe, _dobj));
			if (!_v.tapestryOpen)
				print(msg(14, 77), name(kObject, _dobj));
			else
				print(msg(14, 76), name(kThe | kCapital | kVerb, _dobj, text(0x813A2 /* pass */)), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(14, 78));
			return 1;
		case Verb::LookAt:
			if (!_v.tapestryOpen) {
				if (!_w.isIn(Obj::Wizard, Obj::Bench))
					print(msg(14, 82), text(0x813A7 /* n empty */), 0, 0);
				else
					print(msg(14, 82), 0, msg(14, 83), 0);
			} else if (!_w.isIn(Obj::Wizard, Obj::Bench))
				print(msg(14, 82), text(0x813A7 /* n empty */), 0, msg(14, 84));
			else
				print(msg(14, 82), 0, msg(14, 83), msg(14, 84));
			return 1;
		case Verb::Enter:
			if (!_v.tapestryOpen)
				return 0;
			goDirection(7);
			return 1;
		case Verb::CastIdentify:
			if (!_v.tapestryOpen)
				return 0;
			print(msg(14, 79));
			return 1;
		case Verb::CastCreateRealityPocket:
			if (!_v.tapestryOpen) {
				_v.tapestryOpen = 1;
				print(msg(14, 81));
				_stage.playSound(2505, 1, 0);
				if (!_v.wizardTaughtShroud)
					_stage.showPictures(-1, pic(4, 12), 44);
				_w.addVerb(Obj::Tapestry, Verb::Enter);
				setEvent(2, 30);
				if (!_v.scoredTapestryOpened) {
					_v.scoredTapestryOpened = 1;
					addScore(10, true, false);
				}
			} else
				print(msg(14, 80));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_104 0x2EAAA: 107:furniture
int Logic::object104(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::CandleHolder)
				return 0;
			print(msg(14, 85), name(kThe, _dobj), name(kSubject | kVerb, _dobj, text(0x813AF /* look */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(14, 86));
			return 1;
		case Verb::LookAt:
			print(msg(14, 87));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_105 0x2EB46: 108:books
int Logic::object105(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj < Obj::BookOfPryan) {
				if (_dobj == Obj::Book109) {
					print(msg(14, 89));
					_w.move(Obj::Book109, Obj::TriansRoom, 0);
					return 1;
				}
				return 0;
			}
			if (_dobj > Obj::Handbook147 && (_dobj < Obj::PoetryBook || (_dobj > Obj::PoetryBook && _dobj != Obj::Journal169)))
				return 0;
			print(msg(14, 88));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Open:
			if (!_w.isIn(Obj::Book109, kPlayer)) {
				print(msg(14, 91));
				take(Obj::Book109);
			} else
				print(msg(14, 92));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::Book109, kPlayer))
				return run(Verb::Take, Obj::Books, Obj::None);
			print(msg(14, 93));
			return 1;
		case Verb::CastIdentify:
			print(msg(14, 90));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_106 0x2EC7B: 109:book, 110:book
int Logic::object106(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(14, 95));
			return 1;
		case Verb::Open:
		case Verb::Read:
			if (!_w.isIn(_dobj, kPlayer))
				print(msg(14, 97), name(kThe, _dobj));
			else {
				_stage.readBook(0, -1);
				print(msg(14, 98));
			}
			return 1;
		case Verb::Close:
			print(msg(14, 96));
			return 1;
		case Verb::CastIdentify:
			print(msg(14, 94));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_107 0x2ED53: 111:Cell
int Logic::object107(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(14, 100));
		break;
	case Phase::Leaving:
		if (!_x.noRoomText)
			print(msg(14, 99));
		_v.tapestryOpen = 0;
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.cellLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (!_x.cellLoaded && wineLeft()) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			_stage.loadAnimation(pic(58, 118), 5, 0, 0);
			_stage.loadAnimation(pic(58, 123), 7, 0, 0);
			_x.cellLoaded = 1;
		}
		return _stage.drawOverlays(0x9410B, 3);
	case Phase::Redrawn:
		_stage.hideOverlays(0x9412F, 5);
		break;
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.cellLoaded = 0;
		break;
	}
	return 0;
}

// objh_108 0x2EE5E: 112:bench
int Logic::object108(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(14, 101), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(14, 105));
			return 1;
		case Verb::LookAt:
			print(msg(14, 106));
			return 1;
		case Verb::SitOn:
			if (!_w.isInside(Obj::Wizard, _v.currentRoom))
				print(msg(14, 103));
			else
				print(msg(14, 102));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			if (!_w.isInside(Obj::Wizard, _v.currentRoom))
				return 0;
			speak(1498);
			print(msg(14, 104));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_109 0x2EF5D: 113:wizard
int Logic::object109(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			switch (_dobj) {
			case Obj::BreadSlice:
				print(msg(14, 107), name(kThe, Obj::BreadSlice), name(kObject, Obj::BreadSlice));
				break;
			case Obj::JarOfMarmalade:
				print(msg(14, 107), name(kThe, Obj::JarOfMarmalade), name(kObject, Obj::JarOfMarmalade));
				break;
			case Obj::WineJug:
				if (!_w.isIn(Obj::WineJug, kPlayer))
					print(msg(14, 108));
				else {
					speak(1499);
					_stage.stopAnimations();
					_stage.unloadPictures();
					_x.cellLoaded = 0;
					showWindow(msg(14, 109));
					_v.wizardDrankWine = 1;
					_w.move(Obj::WineJug, Obj::Bench, 1);
					addScore(5, false, false);
				}
				break;
			default:
				speak(1500);
				print(msg(14, 110), name(kA, _dobj));
				break;
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_v.wizardDrankWine)
				print(msg(14, 115), msg(14, 116), _v.wizardDrankWine ? msg(14, 118) : msg(14, 117));
			else
				print(msg(14, 115), 0, _v.wizardDrankWine ? msg(14, 118) : msg(14, 117));
			return 1;
		case Verb::TalkTo:
			if (!_v.wizardDrankWine)
				converse(149, pic(81, 210));
			else {
				_x.dialogRedrawRoom = 0;
				converse(156, pic(81, 147));
				if (!_v.wizardTaughtShroud)
					_stage.redraw(16);
				else {
					learnSpell(Verb::CastCreateShroudOfDarkness);
					learnSpell(Verb::CastSwap);
					print(msg(14, 114));
					_w.move(Obj::Wizard, Obj::None, 0);
					_w.move(Obj::WineJug, Obj::None, 0);
					_v.tapestryOpen = 0;
					_v.previousRoom = _v.currentRoom;
					_v.currentRoom = Obj::TriansRoom;
					_w.move(kPlayer, Obj::TriansRoom, 0);
					_stage.redraw(16);
					_v.currentRoom = _v.previousRoom;
					_w.move(kPlayer, _v.currentRoom, 0);
					_x.noRoomText = 1;
					goToRoom(Obj::TriansRoom);
					addScore(10, true, false);
				}
			}
			return 1;
		case Verb::CastIdentify:
			print(msg(14, 111));
			return 1;
		case Verb::CastHeat:
			speak(1501);
			print(msg(14, 112));
			return 1;
		case Verb::CastCold:
			speak(1502);
			print(msg(14, 113));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_110 0x2F25B: 114:glowlamp
int Logic::object110(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj != Obj::WhiteShirt && _dobj != Obj::BlackShirt) {
				print(msg(14, 119), name(kThe, _dobj));
				if (!_w.isInside(Obj::Wizard, _v.currentRoom))
					print(msg(14, 121), name(kObject, _dobj));
				else {
					speak(1503);
					print(msg(14, 120), name(kThe, _dobj));
				}
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.currentRoom == Obj::TriansRoom)
				print(msg(14, 126), text(0x813B4 /* room */));
			else
				print(msg(14, 126), text(0x813B9 /* cell */));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Cell)
				print(msg(14, 127));
			else
				print(msg(14, 128));
			return 1;
		case Verb::CastIdentify:
			print(msg(14, 125));
			return 1;
		case Verb::CastHeat:
			speak(1504);
			if (!_w.isInside(Obj::Wizard, _v.currentRoom))
				print(msg(14, 122), 0);
			else
				print(msg(14, 122), msg(14, 123));
			return 1;
		case Verb::CastCold:
			speak(1504);
			if (!_w.isInside(Obj::Wizard, _v.currentRoom))
				print(msg(14, 124), 0);
			else
				print(msg(14, 124), msg(14, 123));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_111 0x2F435: 115:bars
int Logic::object111(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(14, 129));
			return 1;
		case Verb::LookAt:
			print(msg(14, 132));
			return 1;
		case Verb::CastIdentify:
			print(msg(14, 130));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(14, 131));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_07 0x2F485: 94:Castle Gate n
int Logic::exit07(bool going) {
	if (!going)
		return _v.currentRoom;
	speak(1309);
	print(msg(14, 133));
	return Obj::None;
}

// exit_fn_08 0x2F4B5: 94:Castle Gate w
int Logic::exit08(bool going) {
	if (!going)
		return Obj::CastleWall;
	if (!_v.kingMet) {
		speak(1310);
		print(msg(14, 134));
		return Obj::None;
	}
	return Obj::CastleWall;
}

// exit_fn_09 0x2F4EB: 100:Castle Wall n
int Logic::exit09(bool going) {
	if (!going) {
		if (_v.shutterBarLifted && _w.hasAttr(Obj::Shutter102, kAttrOpen))
			return Obj::TriansRoom;
		return Obj::None;
	}
	if (!_v.shutterBarLifted) {
		print(msg(14, 136), msg(14, 137));
		return Obj::None;
	}
	if (!_w.hasAttr(Obj::Shutter102, kAttrOpen)) {
		print(msg(14, 136), 0);
		return Obj::None;
	}
	print(msg(14, 135));
	return Obj::TriansRoom;
}

// exit_fn_10 0x2F54F: 105:Trian's Room w
int Logic::exit10(bool going) {
	if (!going) {
		if (!_v.tapestryOpen)
			return Obj::None;
		return Obj::Cell;
	}
	if (!_v.tapestryOpen)
		return Obj::None;
	if (!_w.isIn(Obj::Wizard, Obj::Cell))
		print(msg(14, 138), 0);
	else
		print(msg(14, 138), msg(14, 139));
	return Obj::Cell;
}

// event_02 0x2F58F: timed event 2
int Logic::event02() {
	if (_v.currentRoom == Obj::Cell)
		return 0;
	_v.tapestryOpen = 0;
	_w.removeVerb(Obj::Tapestry, Verb::Enter);
	if (_v.currentRoom == Obj::TriansRoom)
		print(msg(14, 140));
	return 1;
}

} // namespace DGate
