#include "dgate/logic/logic.h"

namespace DGate {

// objh_040 0x25991: 43:Drevlin Landing
int Logic::object040(int phase) {
	switch (phase) {
	case Phase::Look:
		print(msg(12, 1));
		break;
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(12, 0));
		break;
	case Phase::Redrawn:
		_stage.hideOverlays(0x93A06, 1);
		break;
	}
	return 0;
}

// objh_041 0x259E6: 44:Jarre's Room
int Logic::object041(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(12, 3));
		break;
	case Phase::Described:
		if (!_w.hasAttr(Obj::Jarre, kAttrOwn)) {
			print(msg(12, 2));
			_stage.animate(0);
			converse(38, pic(80, 68));
			_w.setAttr(Obj::Jarre, kAttrOwn);
		}
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.jarresRoomLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (_x.jarresRoomLoaded == 0) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			_stage.loadAnimation(pic(56, 227), 2, 0, 0);
			_stage.loadAnimation(pic(56, 229), 4, 0, 0);
			_stage.loadAnimation(pic(56, 233), 4, 0, 0);
			_x.jarresRoomLoaded = 1;
		}
		return _stage.drawOverlays(0x93A16, 4);
	case Phase::Redrawn:
		_stage.hideOverlays(0x93A46, 9);
		break;
	}
	return 0;
}

// objh_042 0x25B2F: 45:zinger control
int Logic::object042(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(12, 4), name(kThe | kCapital | kVerb, _dobj, text(0x81280 /* slide */)), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 7));
			return 1;
		case Verb::LookAt:
			print(msg(12, 8));
			return 1;
		case Verb::CastHeat:
			print(msg(12, 5));
			return 1;
		case Verb::CastCold:
			print(msg(12, 6));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_043 0x25BDE: 46:levers
int Logic::object043(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			speak(1339);
			print(msg(12, 9), name(kName, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			speak(1340);
			print(msg(12, 10));
			return 1;
		case Verb::LookAt:
			print(msg(12, 15));
			return 1;
		case Verb::Remove:
			speak(1342);
			print(msg(12, 13));
			return 1;
		case Verb::Push:
		case Verb::Pull:
			speak(1343);
			print(msg(12, 14));
			return 1;
		case Verb::CastHeat:
			speak(1341);
			print(msg(12, 11));
			return 1;
		case Verb::CastCold:
			print(msg(12, 12));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_044 0x25CF9: 47:bed
int Logic::object044(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::WizardQuarters) {
				if (!_w.isIn(Obj::ShipWizard, Obj::WizardQuarters))
					print(msg(12, 17), name(kThe, _dobj));
				else
					print(msg(12, 16));
			} else
				print(msg(12, 18), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.currentRoom == Obj::WizardQuarters && _w.isIn(Obj::ShipWizard, Obj::WizardQuarters))
				print(msg(12, 16));
			else
				print(msg(12, 21));
			return 1;
		case Verb::LookAt:
			print(_v.currentRoom != Obj::WizardQuarters ? msg(12, 23) : msg(12, 22));
			return 1;
		case Verb::SitOn:
			if (_v.currentRoom == Obj::WizardQuarters && _w.isIn(Obj::ShipWizard, Obj::WizardQuarters)) {
				print(msg(12, 16));
				return 1;
			}
			return 0;
		case Verb::Make:
			print(_v.currentRoom == Obj::WizardQuarters ? msg(12, 20) : msg(12, 19));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_045 0x25E63: 48:chair
int Logic::object045(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::JarresRoom)
				print(msg(12, 24), text(0x81286 /* Jarre */), text(0x805D0 /* her */), name(kThe, _dobj));
			else
				print(msg(12, 24), text(0x8128C /* the dwarf */), text(0x805D4 /* his */), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 30));
			return 1;
		case Verb::LookAt:
			print(msg(12, 31));
			return 1;
		case Verb::SitOn:
			print(msg(12, 29));
			return 1;
		case Verb::Kick:
			if (_v.currentRoom == Obj::Dock)
				print(msg(12, 26));
			else
				print(msg(12, 27));
			return 1;
		case Verb::CastHeat:
			if (_v.currentRoom == Obj::Dock)
				return run(Verb::CastHeat, Obj::SleepingDwarf, Obj::None);
			print(msg(12, 25));
			return 1;
		case Verb::CastCold:
			if (_v.currentRoom == Obj::Dock)
				return run(Verb::CastCold, Obj::SleepingDwarf, Obj::None);
			speak(1344);
			print(msg(12, 28));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_046 0x25FC4: 49:Jarre
int Logic::object046(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			switch (_dobj) {
			case Obj::BreadSlice:
				speak(1349);
				print(msg(12, 36));
				break;
			case Obj::JarOfMarmalade:
				speak(1348);
				print(msg(12, 35));
				break;
			case Obj::WhiteShirt:
				speak(1346);
				print(msg(12, 33));
				break;
			case Obj::BlackShirt:
				speak(1347);
				print(msg(12, 34));
				break;
			case Obj::Zinger:
				speak(1345);
				print(msg(12, 32));
				break;
			default:
				speak(1350);
				print(msg(12, 37));
				break;
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(12, 41));
			return 1;
		case Verb::TalkTo:
			if (!_v.jarreTalkPostponed) {
				if (!_v.elvesDefeated)
					converse(39, pic(80, 68));
				else
					converse(72, pic(80, 68));
			} else
				converse(48, pic(80, 68));
			return 1;
		case Verb::CastHeat:
			speak(1351);
			print(msg(12, 38));
			return 1;
		case Verb::CastCold:
			speak(1352);
			print(msg(12, 39));
			return 1;
		case Verb::CastSwap:
			speak(1353);
			print(msg(12, 40));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_047 0x26177: 50:bread loaf
int Logic::object047(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_w.hasAttr(Obj::Parchment15, kAttrTakeOffered) && !_w.isIn(Obj::Parchment15, kPlayer) && !_w.isIn(Obj::IronOre, kPlayer)
					&& !_w.isIn(Obj::AirSealPiece, kPlayer)) {
				if (!_w.isInside(Obj::BreadSlice, kPlayer)) {
					if (!_v.counterFrozen)
						return run(Verb::Take, Obj::BreadSlice, Obj::None);
					print(msg(12, 45));
					return 1;
				}
				print(msg(12, 46));
				return 1;
			}
			print(msg(12, 44));
			return 1;
		case Verb::LookAt:
			print(msg(12, 47));
			_w.setAttr(Obj::BreadLoaf, kAttrMentioned);
			return 1;
		case Verb::CastHeat:
			print(msg(12, 42));
			return 1;
		case Verb::CastCold:
			print(msg(12, 43));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_048 0x2628D: 51:bread slice
int Logic::object048(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::JarOfMarmalade)
				return 0;
			print(msg(12, 48), name(kThe | kCapital | kVerb, _dobj, text(0x81146 /* do */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 51));
			_w.setIcon(Obj::BreadSlice, pic(1, 11));
			take(Obj::BreadSlice);
			_w.clearAttr(Obj::BreadSlice, kAttrOwn);
			return 1;
		case Verb::LookAt:
			print(msg(12, 53));
			if (_w.isIn(Obj::BreadSlice, kPlayer)) {
				switch (_v.breadMarmalade) {
				case 0:
					print(msg(12, 54));
					break;
				case 1:
					print(msg(12, 55));
					break;
				case 2:
					print(msg(12, 56));
					break;
				default:
					print(msg(12, 57));
					break;
				}
			}
			return 1;
		case Verb::Eat:
			print(msg(12, 52));
			_w.setAttr(Obj::BreadSlice, kAttrOwn);
			return 1;
		case Verb::CastHeat:
			print(msg(12, 49));
			return 1;
		case Verb::CastCold:
			print(msg(12, 50));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_049 0x26411: 52:cupboard
int Logic::object049(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(12, 58));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 59));
			return 1;
		case Verb::LookAt:
			print(msg(12, 62));
			return 1;
		case Verb::Open:
			print(msg(12, 60));
			return 1;
		case Verb::Close:
			print(msg(12, 61));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_050 0x2646F: 53:counter
int Logic::object050(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::BreadSlice) {
				print(msg(12, 63));
				if (_v.breadMarmalade == 0) {
					if (_w.hasAttr(Obj::BreadSlice, kAttrOwn))
						print(msg(12, 65));
				} else
					print(msg(12, 64));
				_w.clearAttr(Obj::BreadSlice, kAttrOwn);
				_v.breadMarmalade = 0;
				_w.setIcon(Obj::BreadSlice, pic(1, 11));
				_w.move(Obj::BreadSlice, Obj::Counter53, 1);
			} else if (!_w.isIn(Obj::JarOfMarmalade, Obj::Counter53))
				print(msg(12, 66), name(kThe, _dobj), name(kObject | kVerb, _dobj, text(0x812A1 /* throw */)), text(0x812A7 /* alone */),
						name(kObject, _dobj));
			else
				print(msg(12, 66), name(kThe, _dobj), name(kObject | kVerb, _dobj, text(0x812A1 /* throw */)), msg(12, 67), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 71));
			return 1;
		case Verb::LookAt:
			print(msg(12, 72));
			return 1;
		case Verb::CastHeat:
			if (!_v.counterFrozen)
				print(msg(12, 70));
			else {
				_v.counterFrozen = 0;
				print(msg(12, 69));
			}
			return 1;
		case Verb::CastCold:
			print(msg(12, 68));
			_v.counterFrozen = 1;
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_051 0x2661F: 54:jar of marmalade
int Logic::object051(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(12, 73), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.counterFrozen)
				return 0;
			print(msg(12, 92));
			return 1;
		case Verb::Put:
			if (_iobj == Obj::Spider)
				return run(Verb::ThrowAt, Obj::JarOfMarmalade, Obj::Spider);
			if (_iobj == Obj::BreadLoaf) {
				if (!_w.isIn(Obj::BreadSlice, kPlayer))
					print(msg(12, 80));
				else
					print(msg(12, 79));
				return 1;
			}
			if (_iobj == Obj::BreadSlice) {
				print(msg(12, 81));
				_stage.playSound(2518, 1, 0);
				switch (_v.breadMarmalade) {
				case 0:
					print(msg(12, 82));
					_w.setIcon(Obj::BreadSlice, pic(1, 12));
					break;
				case 1:
					print(msg(12, 83));
					_w.setIcon(Obj::BreadSlice, pic(1, 13));
					break;
				case 2:
					print(msg(12, 84));
					_w.setIcon(Obj::BreadSlice, pic(1, 14));
					break;
				default:
					print(msg(12, 85));
					break;
				}
				_v.breadMarmalade++;
				if (_v.breadMarmalade > 3)
					_v.breadMarmalade = 3;
				return 1;
			}
			if (_w.type(_iobj) != 5 && _w.type(_iobj) != 3) {
				print(msg(12, 86), name(kThe | kCapital | kVerb, _iobj, text(0x80652 /* are */)));
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(12, 93));
			return 1;
		case Verb::Open:
			if (!_w.isIn(Obj::JarOfMarmalade, kPlayer)) {
				take(Obj::JarOfMarmalade);
				print(msg(12, 88));
			}
			if (!_w.hasAttr(Obj::JarOfMarmalade, kAttrOwn)) {
				if (!_w.hasAttr(Obj::BreadLoaf, kAttrMentioned))
					print(msg(12, 89), 0);
				else {
					print(msg(12, 89), msg(12, 90));
					_w.setAttr(Obj::JarOfMarmalade, kAttrOwn);
				}
			} else {
				print(msg(12, 89), 0);
				if (_w.hasAttr(Obj::BreadLoaf, kAttrMentioned))
					_w.setAttr(Obj::JarOfMarmalade, kAttrOwn);
			}
			return 1;
		case Verb::Close:
			print(msg(12, 87));
			return 1;
		case Verb::Eat:
			print(msg(12, 91));
			return 1;
		case Verb::CastHeat:
			print(msg(12, 74));
			return 1;
		case Verb::CastCold:
			print(msg(12, 75));
			return 1;
		case Verb::ThrowAt:
			if (_iobj == Obj::Spider) {
				_stage.playSound(2525, 1, 0);
				showWindow(msg(12, 76));
				_w.move(Obj::JarOfMarmalade, Obj::None, 0);
				_w.setAttr(Obj::Spider, kAttrOwn);
				if (!_v.hiveBurning)
					showWindow(msg(12, 78));
				else {
					_v.spiderDead = 1;
					showWindow(msg(12, 77));
				}
				addScore(10, false, false);
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_052 0x2697C: 55:elbow pipe
int Logic::object052(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 96));
			take(Obj::ElbowPipe55);
			_w.setAttr(Obj::ElbowPipe55, kAttrOwn);
			return 1;
		case Verb::Put:
			switch (_iobj) {
			case Obj::LongPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::LongPipe));
				return 1;
			case Obj::ElbowPipe28:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe28));
				return 1;
			case Obj::ElbowPipe34:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe34));
				return 1;
			case Obj::TPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::TPipe));
				return 1;
			default:
				return 0;
			}
		case Verb::LookAt:
			if (!_w.hasAttr(Obj::ElbowPipe55, kAttrOwn))
				print(msg(12, 97), msg(12, 98));
			else
				print(msg(12, 97), 0);
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(12, 94));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_053 0x26A8F: 56:white shirt
int Logic::object053(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 104));
			take(Obj::WhiteShirt);
			_w.move(Obj::ElbowPipe55, Obj::JarresRoom, 0);
			if (dialogFlag(32781, 1)) {
				setDialogFlag(32781, 1, false);
				setDialogFlag(32781, 2, true);
			}
			return 1;
		case Verb::Put:
			if (_iobj == Obj::Figurines) {
				print(msg(12, 100));
				return 1;
			}
			if (_iobj == Obj::SleepingDwarf) {
				print(msg(12, 101));
				return 1;
			}
			if (_iobj == Obj::InkJug) {
				if (!_w.isIn(Obj::Cork, Obj::InkJug)) {
					_stage.playSound(2522, 1, 0);
					showWindow(msg(12, 103));
					_w.move(Obj::WhiteShirt, Obj::None, 0);
					take(Obj::BlackShirt);
					addScore(5, false, false);
				} else
					print(msg(12, 102));
				return 1;
			}
			if (_w.type(_iobj) == 5)
				return run(Verb::Give, _dobj, _iobj);
			return 0;
		case Verb::LookAt:
			print(!_w.isInside(Obj::WhiteShirt, kPlayer) ? msg(12, 106) : msg(12, 105));
			return 1;
		case Verb::Wear:
			print(msg(12, 107));
			return 1;
		case Verb::CastCreateShroudOfDarkness:
			print(msg(12, 99));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_054 0x26C3D: 57:black shirt
int Logic::object054(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			switch (_iobj) {
			case Obj::InkJug:
				if (!_w.isIn(Obj::Cork, Obj::InkJug))
					print(msg(12, 114));
				else
					print(msg(12, 102));
				return 1;
			case Obj::SleepingDwarf:
				print(msg(12, 101));
				return 1;
			case Obj::Figurines:
				if (!_w.hasAttr(Obj::BlackShirt, kAttrOwn))
					print(msg(12, 119));
				else {
					_v.figurinesDarkened = 1;
					_stage.drawRoom();
					_stage.waitForInput(1000);
					_stage.stopSound(2558);
					showWindow(msg(12, 120));
					_v.previousRoom = _v.currentRoom;
					_v.currentRoom = Obj::ShipDeck;
					_w.move(kPlayer, Obj::ShipDeck, 0);
					_stage.playCutscene(0x93AB2, 3, 0);
					_v.currentRoom = _v.previousRoom;
					_w.move(kPlayer, _v.currentRoom, 0);
					setEvent(3, 1);
					_w.setIcon(Obj::BlackShirt, pic(1, 16));
					_w.move(Obj::BlackShirt, Obj::None, 0);
					_w.move(Obj::Figurines, Obj::None, 0);
					_x.noRoomText = 1;
					goToRoom(Obj::ShipDeck);
					addScore(15, true, false);
				}
				return 1;
			case Obj::Glowlamp114:
				if (!_w.hasAttr(Obj::BlackShirt, kAttrOwn))
					print(msg(12, 115));
				else
					showWindow(msg(12, 116));
				return 1;
			case Obj::Glowlamp477:
				if (!_w.hasAttr(Obj::BlackShirt, kAttrOwn))
					print(msg(12, 117));
				else
					showWindow(msg(12, 118));
				return 1;
			default:
				if (_w.type(_iobj) == 5)
					return run(Verb::Give, _dobj, _iobj);
				return 0;
			}
		case Verb::LookAt:
			print(_w.hasAttr(Obj::BlackShirt, kAttrOwn) ? msg(12, 122) : msg(12, 121));
			return 1;
		case Verb::Wear:
			print(msg(12, 107));
			return 1;
		case Verb::CastIdentify:
			if (!_w.hasAttr(Obj::BlackShirt, kAttrOwn))
				return 0;
			print(msg(12, 111));
			return 1;
		case Verb::CastCreateShroudOfDarkness:
			if (!_w.hasAttr(Obj::BlackShirt, kAttrOwn)) {
				print(msg(12, 113));
				_w.setIcon(Obj::BlackShirt, pic(1, 17));
				_w.setAttr(Obj::BlackShirt, kAttrOwn);
				addScore(5, true, false);
			} else
				print(msg(12, 112));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_055 0x26F65: 58:Statue Room
int Logic::object055(int phase) {
	switch (phase) {
	case Phase::Look:
		print(msg(12, 124), !_w.isIn(Obj::CrystalGlobe, Obj::Statue59) ? msg(12, 126) : msg(12, 125));
		break;
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(12, 123));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x93AD6, 4);
	case Phase::Redrawn:
		_stage.hideOverlays(0x93B06, 4);
		break;
	}
	return 0;
}

// objh_056 0x27001: 59:statue
int Logic::object056(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::CrystalGlobe)
				return 0;
			if (!_w.isIn(Obj::CrystalGlobe, Obj::Statue59))
				print(msg(12, 128), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj));
			else
				print(msg(12, 127), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 129));
			return 1;
		case Verb::LookAt:
			print(msg(12, 132), _w.isIn(Obj::CrystalGlobe, Obj::Statue59) ? msg(12, 134) : msg(12, 133));
			return 1;
		case Verb::CastIdentify:
			print(msg(12, 130));
			return 1;
		case Verb::CastMotion:
			print(msg(12, 131));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_058 0x27136: 61:Air Seal Piece
int Logic::object058(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(_dobj, Obj::AirSpire))
				return 0;
			print(msg(12, 135));
			return 1;
		case Verb::LookAt:
			print(msg(12, 137));
			return 1;
		case Verb::CastIdentify:
			print(msg(12, 136));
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

// objh_059 0x271ED: 62:coffins
int Logic::object059(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_w.isIn(Obj::CrystalGlobe, Obj::Statue59))
				print(msg(12, 138), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj));
			else
				print(msg(12, 139), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 141));
			return 1;
		case Verb::LookAt:
			print(_w.isIn(Obj::CrystalGlobe, Obj::Statue59) ? msg(12, 148) : msg(12, 147));
			return 1;
		case Verb::Open:
			print(_w.isIn(Obj::CrystalGlobe, Obj::Statue59) ? msg(12, 146) : msg(12, 145));
			return 1;
		case Verb::Close:
			print(_w.isIn(Obj::CrystalGlobe, Obj::Statue59) ? msg(12, 144) : msg(12, 143));
			return 1;
		case Verb::CastIdentify:
			print(msg(12, 142));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(12, 140));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_060 0x27372: 63:rune
int Logic::object060(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Transfer:
			print(msg(12, 149), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(12, 153));
			return 1;
		case Verb::CastHeat:
			print(msg(12, 150));
			return 1;
		case Verb::CastCold:
			print(msg(12, 151));
			return 1;
		case Verb::CastRuneTransfer:
			print(msg(12, 152));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_002 0x27406: 3:Connecting Room
int Logic::object002(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(12, 154));
		break;
	}
	return 0;
}

// objh_003 0x27675: 4:Control Room
int Logic::object003(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(12, 155));
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		for (int i = 0; i < kDwarfAnimationCount; i++)
			_x.figurineUsed[i] = 0;
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.controlRoomLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (_x.controlRoomLoaded == 0) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			_stage.loadAnimation(pic(54, 0), 11, 0, 0);
			if (figurinesLit()) {
				// Two of the first 13, never the same twice until the player leaves
				for (int i = 0; i < 2; i++) {
					int which;
					do
						which = _random.next(13);
					while (_x.figurineUsed[which]);
					_x.figurineUsed[which] = 1;
					_x.figurineSlot[i] = _stage.loadAnimation(kDwarfAnimations[which].picture, kDwarfAnimations[which].count, 0, 0);
					_x.figurineAnimation[i] = which;
					_stage.setAnimationCallback(_x.figurineSlot[i], kDwarfAnimations[which].callback);
				}
			}
			_x.controlRoomLoaded = 1;
		}
		return _stage.drawOverlays(0x93B3A, 6);
	case Phase::Redrawn:
		_stage.hideOverlays(0x93B82, 6);
		break;
	}
	return 0;
}

// objh_007 0x277B7: 8:compartment
int Logic::object007(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			switch (_dobj) {
			case Obj::Cork:
				if (!_w.hasAttr(Obj::Compartment, kAttrOpen))
					print(msg(12, 156));
				else
					showWindow(msg(12, 157));
				return 1;
			case Obj::IronOre:
				return 0;
			default:
				if (!_v.elvesDefeated)
					print(msg(12, 158));
				else
					print(msg(12, 159), name(kThe, _dobj));
				return 1;
			}
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_w.hasAttr(Obj::Compartment, kAttrOpen))
				print(msg(12, 160), text(0x812CE /* closed */));
			else
				print(msg(12, 160), text(0x812C9 /* open */));
			return 1;
		case Verb::Open:
			if (!_v.elvesDefeated)
				print(msg(12, 161));
			else if (!_w.hasAttr(Obj::Compartment, kAttrOpen)) {
				print(msg(12, 163));
				_w.setAttr(Obj::Compartment, kAttrOpen);
				_w.setDefaultVerb(Obj::Compartment, Verb::Close);
			} else
				print(msg(12, 162));
			return 1;
		case Verb::Close:
			if (!_v.elvesDefeated)
				print(msg(12, 164));
			else if (!_w.hasAttr(Obj::Compartment, kAttrOpen))
				print(msg(12, 165));
			else {
				print(msg(12, 166));
				_w.setDefaultVerb(Obj::Compartment, Verb::Open);
				_w.clearAttr(Obj::Compartment, kAttrOpen);
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_026 0x2798A: 29:iron ore
int Logic::object026(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj != Obj::Compartment)
				return 0;
			if (!_w.hasAttr(Obj::Compartment, kAttrOpen)) {
				print(msg(12, 172));
				return 1;
			}
			_stage.stopAnimations();
			_stage.unloadPictures();
			_w.move(Obj::IronOre, Obj::Compartment, 1);
			_stage.redraw(Stage::kRoom);
			_w.move(Obj::IronOre, Obj::None);
			_w.clearAttr(Obj::Compartment, kAttrOpen);
			_stage.redraw(Stage::kRoom);
			_stage.busyPointer();
			_stage.selectPictureWindow(1);
			_stage.stopAnimations();
			_stage.unloadPictures();
			for (int i = 0; i < 5; i++) {
				int which;
				do
					which = _random.next(kDwarfAnimationCount);
				while (_x.figurineUsed[which]);
				_x.figurineUsed[which] = 1;
				_stage.loadAnimation(kDwarfAnimations[which].picture, kDwarfAnimations[which].count, 0, 0);
			}
			showWindow(msg(12, 170));
			showWindow(msg(12, 171));
			_stage.playSound(2514, 1, 0);
			_stage.showPictures(-1, pic(51, 0), 103);
			_stage.stopSound(2514);
			_w.move(Obj::Digger, Obj::None);
			_v.diggerTunnelOpen = 1;
			_stage.stopAnimations();
			_stage.unloadPictures();
			addScore(10, false, false);
			_w.setDefaultVerb(Obj::Compartment, Verb::Open);
			_w.clearAttr(Obj::Compartment, kAttrOpen);
			return 1;
		case Verb::LookAt:
			print(msg(12, 173));
			return 1;
		case Verb::CastHeat:
			if (!_w.isIn(Obj::IronOre, kPlayer))
				print(msg(12, 168));
			else
				print(msg(12, 167));
			return 1;
		case Verb::CastCold:
			print(msg(12, 169));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_004 0x27BA8: 5:digger
int Logic::object004(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 175));
			return 1;
		case Verb::LookAt:
			print(msg(12, 177));
			return 1;
		case Verb::Open:
		case Verb::Close:
			if (!_v.elvesDefeated) {
				print(msg(12, 174));
				return 1;
			}
			return 0;
		case Verb::Push:
			if (!_v.elvesDefeated)
				print(msg(12, 174));
			else
				print(msg(12, 176));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_005 0x27C22: 6:controls
int Logic::object005(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_v.elvesDefeated)
				print(msg(12, 178));
			else
				print(msg(12, 179), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 180));
			return 1;
		case Verb::LookAt:
			if (!_v.elvesDefeated)
				print(msg(12, 184));
			else
				print(msg(12, 185));
			return 1;
		case Verb::Open:
		case Verb::Close:
		case Verb::Push:
			if (!_v.elvesDefeated)
				print(msg(12, 178));
			else
				print(msg(12, 183));
			return 1;
		case Verb::CastHeat:
			if (!_v.elvesDefeated) {
				speak(1285);
				print(msg(12, 181));
				return 1;
			}
			return 0;
		case Verb::CastCold:
			if (!_v.elvesDefeated) {
				speak(1286);
				print(msg(12, 182));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_006 0x27D72: 7:Kicksey-Winsey
int Logic::object006(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_v.elvesDefeated)
				print(msg(12, 178));
			else
				print(msg(12, 179), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 180));
			return 1;
		case Verb::LookAt:
			print(msg(12, 187));
			return 1;
		case Verb::Open:
		case Verb::Close:
			if (!_v.elvesDefeated) {
				print(msg(12, 186));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_008 0x27E2C: 9:rock
int Logic::object008(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(12, 188), name(kThe | kCapital, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 189));
			return 1;
		case Verb::LookAt:
			print(msg(12, 190));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_009 0x27EA1: 10:tunnel
int Logic::object009(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			switch (_v.currentRoom) {
			case Obj::ControlRoom:
				print(msg(12, 191));
				break;
			case Obj::DrevlinLanding:
				print(msg(12, 192));
				break;
			}
			return 1;
		case Verb::Enter:
			switch (_v.currentRoom) {
			case Obj::ControlRoom:
				goDirection(3);
				break;
			case Obj::DrevlinLanding:
				goDirection(2);
				break;
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_010 0x281B3: 11:Limbeck's Study
int Logic::object010(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(12, 194));
		break;
	case Phase::Described:
		if (!_w.hasAttr(Obj::Limbeck, kAttrOwn)) {
			print(msg(12, 193));
			_stage.animate(0);
			converse(0, pic(80, 109));
			_w.setAttr(Obj::Limbeck, kAttrOwn);
		}
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		if (_stage.isSoundPlaying(2521))
			_stage.stopSound(2521);
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.limbecksStudyLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (_x.limbecksStudyLoaded == 0) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.animateDwarf();
			_stage.loadAnimation(pic(50, 0), 20, 0, 0);
			_x.limbecksStudyLoaded = 1;
		} else {
			if (_stage.isSoundPlaying(2521))
				_stage.stopSound(2521);
			_x.limbeckFrame = 0;
			_stage.nextFrame010();
			_x.limbeckWait = 0;
		}
		return _stage.drawOverlays(0x93BCE, 5);
	case Phase::Redrawn:
		_stage.hideOverlays(0x93C0A, 8);
		break;
	}
	return 0;
}

// objh_011 0x28318: 12:desk
int Logic::object011(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(12, 195), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 196));
			return 1;
		case Verb::LookAt:
			print(msg(12, 199));
			return 1;
		case Verb::CastHeat:
			print(msg(12, 197));
			return 1;
		case Verb::CastCold:
			print(msg(12, 198));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_012 0x283AB: 13:long pipe
int Logic::object012(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			speak(1361);
			print(msg(12, 202));
			return 1;
		case Verb::Put:
			switch (_iobj) {
			case Obj::ElbowPipe28:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe28));
				return 1;
			case Obj::ElbowPipe34:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe34));
				return 1;
			case Obj::ElbowPipe55:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe55));
				return 1;
			case Obj::TPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::TPipe));
				return 1;
			default:
				return 0;
			}
		case Verb::LookAt:
			if (!_w.isIn(Obj::LongPipe, Obj::Desk12))
				print(msg(12, 204));
			else
				print(msg(12, 203));
			return 1;
		case Verb::Give:
			if (_iobj == Obj::Limbeck) {
				speak(1360);
				print(msg(12, 201));
				return 1;
			}
			return 0;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(12, 200));
			switch (_iobj) {
			case Obj::ElbowPipe28:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe28));
				return 1;
			case Obj::ElbowPipe34:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe34));
				return 1;
			case Obj::ElbowPipe55:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe55));
				return 1;
			case Obj::TPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::TPipe));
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

// objh_013 0x284DE: 14:candle
int Logic::object013(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::CandleHolder)
				return run(Verb::Give, Obj::CandleHolder, Obj::Limbeck);
			speak(1362);
			print(msg(12, 205), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			speak(1363);
			print(msg(12, 210));
			return 1;
		case Verb::Put:
			if (_iobj == Obj::CandleHolder)
				return run(Verb::Give, Obj::CandleHolder, Obj::Limbeck);
			if (_iobj == Obj::WineJug) {
				print(msg(12, 208));
				return 1;
			}
			return 0;
		case Verb::LookAt:
			if (!_w.isIn(Obj::Candle, Obj::LongPipe))
				print(msg(12, 211), msg(12, 212));
			else
				print(msg(12, 211), text(0x812D5));
			return 1;
		case Verb::PutOut:
			print(msg(12, 209));
			return 1;
		case Verb::CastHeat:
			print(msg(12, 206));
			return 1;
		case Verb::CastCold:
			print(msg(12, 207));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_015 0x2861C: 16:parchment
int Logic::object015(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			speak(1364);
			print(msg(12, 213), name(kA, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			speak(1367);
			print(msg(12, 218));
			return 1;
		case Verb::LookAt:
		case Verb::Read:
			print(!_w.hasAttr(Obj::Parchment15, kAttrTakeOffered) ? msg(12, 220) : msg(12, 219));
			return 1;
		case Verb::CastHeat:
			if (!_w.hasAttr(Obj::Parchment15, kAttrTakeOffered))
				return 0;
			speak(1365);
			print(msg(12, 215));
			return 1;
		case Verb::CastCold:
			if (!_w.hasAttr(Obj::Parchment15, kAttrTakeOffered))
				return 0;
			speak(1366);
			print(msg(12, 216));
			return 1;
		case Verb::CastRuneTransfer:
			print(msg(12, 214));
			return 1;
		case Verb::CastCreateRealityPocket:
			print(msg(12, 217));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_014 0x28771: 15:parchment
int Logic::object014(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_w.isIn(Obj::Parchment15, kPlayer)) {
				speak(1364);
				print(msg(12, 221), name(kA, _dobj));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.hasAttr(Obj::Parchment15, kAttrTakeOffered)) {
				print(msg(12, 225));
				take(Obj::Parchment15);
				_w.setDefaultVerb(Obj::Parchment15, Verb::Read);
			} else {
				speak(1367);
				print(msg(12, 218));
			}
			return 1;
		case Verb::LookAt:
		case Verb::Read:
			if (!_w.isIn(Obj::Parchment15, Obj::LimbecksStudy)) {
				if (!_w.isIn(Obj::Parchment15, kPlayer))
					print(msg(12, 219));
				else
					print(msg(12, 227));
			} else
				print(msg(12, 226));
			return 1;
		case Verb::Give:
		case Verb::Show:
			if (_iobj == Obj::OldDwarf) {
				if (!_v.valveOpened)
					print(msg(12, 223));
				else if (!_v.dwarfGotParchment) {
					_v.dwarfGotParchment = 1;
					converse(126, pic(80, 194));
					_w.move(Obj::Parchment15, Obj::None, 0);
					take(Obj::IronOre);
					addScore(10, false, false);
				} else {
					speak(1291);
					print(msg(12, 224));
				}
				return 1;
			}
			return 0;
		case Verb::CastHeat:
			if (!_w.hasAttr(Obj::Parchment15, kAttrTakeOffered))
				return 0;
			speak(1365);
			print(msg(12, 215));
			return 1;
		case Verb::CastCold:
			if (!_w.hasAttr(Obj::Parchment15, kAttrTakeOffered))
				return 0;
			speak(1366);
			print(msg(12, 216));
			return 1;
		case Verb::CastRuneTransfer:
			print(msg(12, 214));
			return 1;
		case Verb::CastCreateRealityPocket:
			print(msg(12, 222));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_016 0x289F9: 17:Limbeck
int Logic::object016(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj < Obj::JarOfMarmalade) {
				switch (_dobj) {
				case Obj::CandleHolder:
					return 0;
				case Obj::BreadSlice:
					switch (_v.breadMarmalade) {
					case 0:
						speak(1368);
						print(msg(12, 228));
						_v.breadMarmalade = 0;
						_w.move(Obj::BreadSlice, Obj::None, 0);
						return 1;
					case 1:
						speak(1369);
						print(msg(12, 229));
						_v.breadMarmalade = 0;
						_w.move(Obj::BreadSlice, Obj::None, 0);
						return 1;
					case 2:
						speak(1370);
						print(msg(12, 230));
						_v.breadMarmalade = 0;
						_w.move(Obj::BreadSlice, Obj::None, 0);
						return 1;
					case 3:
						speak(1371);
						showWindow(msg(12, 231));
						setDialogFlag(32783, 2, false);
						setDialogFlag(32783, 4, false);
						_w.move(Obj::Parchment15, Obj::LimbecksStudy, 0);
						_stage.removeAnimation(_x.limbeckSlot);
						_stage.animateDwarf();
						_w.clearAttr(Obj::Parchment15, kAttrTakeOffered);
						_w.setAttr(Obj::Parchment15, kAttrPortable);
						_v.breadMarmalade = 0;
						_w.move(Obj::BreadSlice, Obj::None, 0);
						return 1;
					default:
						_v.breadMarmalade = 0;
						_w.move(Obj::BreadSlice, Obj::None, 0);
						return 1;
					}
				default:
					speak(1375);
					print(msg(12, 235), name(kThe, _dobj));
					return 1;
				}
			}
			if (_dobj <= Obj::JarOfMarmalade) {
				speak(1374);
				print(msg(12, 234));
			} else if (_dobj < Obj::WhiteShirt) {
				speak(1375);
				print(msg(12, 235), name(kThe, Obj::ElbowPipe55));
			} else if (_dobj <= Obj::WhiteShirt) {
				speak(1372);
				print(msg(12, 232));
			} else if (_dobj == Obj::BlackShirt) {
				speak(1373);
				print(msg(12, 233));
			} else {
				speak(1375);
				print(msg(12, 235), name(kThe, _dobj));
			}
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(12, 239));
			return 1;
		case Verb::TalkTo:
			if (!_v.figurinesDarkened)
				converse(1, pic(80, 109));
			else
				converse(37, pic(80, 109));
			return 1;
		case Verb::CastHeat:
			speak(1376);
			print(msg(12, 236));
			return 1;
		case Verb::CastCold:
			speak(1377);
			print(msg(12, 237));
			return 1;
		case Verb::CastSwap:
			print(msg(12, 238));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_017 0x28C8C: 18:parchments
int Logic::object017(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			speak(1378);
			print(msg(12, 241));
			return 1;
		case Verb::LookAt:
			print(msg(12, 242));
			return 1;
		case Verb::Read:
			print(msg(12, 240));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_018 0x28CE5: 19:tunnel, 20:tunnel, 21:tunnel
int Logic::object018(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			switch (_v.currentRoom) {
			case Obj::ConnectingRoom:
				print(msg(12, 243));
				break;
			case Obj::LimbecksStudy:
				print(msg(12, 245));
				break;
			case Obj::JarresRoom:
				print(msg(12, 244));
				break;
			case Obj::Alley178:
				print(msg(12, 246));
				break;
			case Obj::RatLair:
				print(msg(12, 247));
				break;
			case Obj::Otherwhere:
				print(msg(12, 248));
				break;
			}
			return 1;
		case Verb::Enter:
			switch (_v.currentRoom) {
			case Obj::ConnectingRoom:
				switch (_dobj) {
				case Obj::Tunnel19:
					goDirection(8);
					break;
				case Obj::Tunnel20:
					goDirection(1);
					break;
				case Obj::Tunnel21:
					goDirection(3);
					break;
				}
				break;
			case Obj::LimbecksStudy:
				goDirection(1);
				break;
			case Obj::JarresRoom:
				goDirection(6);
				break;
			case Obj::Alley178:
				goDirection(8);
				break;
			case Obj::RatLair:
				goDirection(4);
				break;
			case Obj::Otherwhere:
				goDirection(3);
				break;
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_019 0x28E11: 22:ink jug
int Logic::object019(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj != Obj::WhiteShirt && _dobj != Obj::BlackShirt) {
				if (!_w.isIn(Obj::Cork, Obj::InkJug)) {
					if (_dobj < Obj::Cork) {
						if (_dobj == Obj::Parchment15)
							print(msg(12, 250));
						else
							print(msg(12, 253), name(kThe, _dobj));
						return 1;
					}
					if (_dobj <= Obj::Cork)
						return 0;
					switch (_dobj) {
					case Obj::Ring:
						print(msg(12, 251));
						break;
					case Obj::Paper:
						print(msg(12, 252));
						_w.move(Obj::Paper, Obj::None, 0);
						break;
					default:
						print(msg(12, 253), name(kThe, _dobj));
						break;
					}
					return 1;
				}
				print(msg(12, 249));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 258));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::Cork, Obj::InkJug))
				print(msg(12, 261), 0);
			else
				print(msg(12, 261), msg(12, 262));
			return 1;
		case Verb::Open:
			if (!_w.isIn(Obj::Cork, Obj::InkJug)) {
				print(msg(12, 259));
				return 1;
			}
			return run(Verb::Take, Obj::Cork, Obj::None);
		case Verb::Close:
			if (!_w.isIn(Obj::Cork, Obj::InkJug))
				return run(Verb::Put, Obj::Cork, Obj::InkJug);
			print(msg(12, 260));
			return 1;
		case Verb::Push:
			print(msg(12, 254));
			return 1;
		case Verb::CastHeat:
			if (!_w.isIn(Obj::Cork, Obj::InkJug))
				print(msg(12, 256));
			else {
				print(msg(12, 255));
				_stage.playSound(2513, 1, 0);
				take(Obj::Cork);
			}
			return 1;
		case Verb::CastCold:
			print(msg(12, 257));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_020 0x2903F: 23:cork
int Logic::object020(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.pipeFixed && _w.isIn(Obj::Cork, Obj::TPipe)) {
				print(msg(12, 263));
				return 1;
			}
			if (!_w.isIn(Obj::Cork, Obj::InkJug))
				return 0;
			_stage.playSound(2513, 1, 0);
			print(msg(12, 264));
			take(Obj::Cork);
			return 1;
		case Verb::Put:
			switch (_iobj) {
			case Obj::LongPipe:
				if (!_w.isIn(Obj::LongPipe, kPlayer))
					print(msg(12, 269), name(kThe, Obj::LongPipe));
				else
					print(msg(12, 270), name(kThe, Obj::LongPipe));
				return 1;
			case Obj::InkJug:
				if (!_w.isIn(Obj::Cork, kPlayer))
					return 0;
				print(msg(12, 265));
				_w.move(Obj::Cork, Obj::InkJug, 1);
				return 1;
			case Obj::ElbowPipe28:
				if (!_w.isIn(Obj::ElbowPipe28, kPlayer))
					print(msg(12, 269), name(kThe, Obj::ElbowPipe28));
				else
					print(msg(12, 270), name(kThe, Obj::ElbowPipe28));
				return 1;
			case Obj::BrokenPipe:
				if (!_v.pipeFixed)
					print(msg(12, 268));
				else {
					print(msg(12, 267));
					_w.move(Obj::Cork, Obj::TPipe, 1);
					_w.setIcon(Obj::TPipe, pic(1, 28));
					addScore(10, true, false);
				}
				return 1;
			case Obj::ElbowPipe34:
				if (!_w.isIn(Obj::ElbowPipe34, kPlayer))
					print(msg(12, 269), name(kThe, Obj::ElbowPipe34));
				else
					print(msg(12, 270), name(kThe, Obj::ElbowPipe34));
				return 1;
			case Obj::ElbowPipe55:
				if (!_w.isIn(Obj::ElbowPipe55, kPlayer))
					print(msg(12, 269), name(kThe, Obj::ElbowPipe55));
				else
					print(msg(12, 270), name(kThe, Obj::ElbowPipe55));
				return 1;
			case Obj::TPipe:
				print(msg(12, 266));
				_w.move(Obj::Cork, Obj::TPipe, 1);
				_w.setIcon(Obj::TPipe, pic(1, 28));
				return 1;
			default:
				return 0;
			}
		case Verb::LookAt:
			if (!_w.isIn(Obj::Cork, Obj::InkJug))
				print(msg(12, 272));
			else
				print(msg(12, 271));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_021 0x2927A: 24:candle holder
int Logic::object021(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::CandleHolder, Obj::Desk12))
				return 0;
			speak(1379);
			print(msg(12, 275));
			return 1;
		case Verb::Put:
			if (_iobj == Obj::Candle)
				return run(Verb::Give, Obj::CandleHolder, Obj::Limbeck);
			if (_iobj == Obj::Furniture107) {
				print(msg(12, 273));
				_w.move(Obj::CandleHolder, Obj::TriansRoom, 0);
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(12, 277));
			return 1;
		case Verb::Give:
			if (_iobj == Obj::Limbeck && _w.isIn(Obj::CandleHolder, kPlayer)) {
				speak(1380);
				showWindow(msg(12, 276));
				take(Obj::LongPipe);
				addScore(5, false, false);
				_w.move(Obj::Candle, Obj::CandleHolder, 1);
				_w.move(Obj::CandleHolder, Obj::Desk12, 1);
				return 1;
			}
			return 0;
		case Verb::CastHeat:
			print(msg(12, 274));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_022 0x295F1: 25:Valve Room
int Logic::object022(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_v.valveOpened)
			print(msg(12, 278), msg(12, 279));
		else
			print(msg(12, 278), text(0x8066D /* here */));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		_x.steamSlot = -1;
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_x.steamSlot = -1;
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.steamLoaded = 0;
		_x.valveSteam = 0;
		break;
	case Phase::DrawRoom:
		if (_x.steamLoaded == 0 && !_x.valveSteam) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			if (!_v.valveOpened) {
				_stage.loadAnimation(pic(58, 130), 6, 0, 0);
				_stage.loadAnimation(pic(58, 156), 2, 0, 0);
				_x.valveSteam = 1;
				if (!_v.pipeFixed) {
					_x.valveSlot = _stage.loadAnimation(pic(50, 126), 12, 0, 0);
					_stage.setAnimationCallback(_x.valveSlot, 0x29460);
					_x.steamLoaded = 1;
					_x.pipeJustFixed = 0;
				}
			} else {
				_stage.loadAnimation(pic(58, 158), 5, 0, 0);
				_stage.loadAnimation(pic(58, 136), 20, 0, 0);
				_x.valveSteam = 1;
			}
		}
		return _stage.drawOverlays(0x93C6A, 6);
	case Phase::Redrawn:
		_stage.hideOverlays(0x93CB2, 9);
		break;
	}
	return 0;
}

// objh_023 0x2979D: 26:stool
int Logic::object023(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(12, 280), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 286));
			return 1;
		case Verb::LookAt:
			print(msg(12, 285));
			return 1;
		case Verb::SitOn:
			speak(1294);
			print(msg(12, 284));
			return 1;
		case Verb::Kick:
			print(msg(12, 283));
			return 1;
		case Verb::CastHeat:
			speak(1292);
			print(msg(12, 281));
			return 1;
		case Verb::CastCold:
			speak(1293);
			print(msg(12, 282));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_024 0x2988D: 27:old dwarf
int Logic::object024(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::JarOfMarmalade) {
				print(msg(12, 287));
				return 1;
			}
			return 0;
		case Verb::Give:
			if (!_v.dwarfGotParchment) {
				if (_dobj < Obj::ElbowPipe28) {
					switch (_dobj) {
					case Obj::LongPipe:
						speak(1295);
						print(msg(12, 289));
						return 1;
					case Obj::Parchment15:
						return 0;
					default:
						speak(1296);
						print(msg(12, 290), name(kThe, _dobj));
						return 1;
					}
				}
				if (_dobj <= Obj::ElbowPipe28) {
					speak(1295);
					print(msg(12, 289));
				} else if (_dobj < Obj::ElbowPipe55) {
					if (_dobj == Obj::ElbowPipe34) {
						speak(1295);
						print(msg(12, 289));
					} else {
						speak(1296);
						print(msg(12, 290), name(kThe, _dobj));
					}
				} else if (_dobj > Obj::ElbowPipe55 && _dobj != Obj::TPipe) {
					speak(1296);
					print(msg(12, 290), name(kThe, _dobj));
				} else {
					speak(1295);
					print(msg(12, 289));
				}
				return 1;
			}
			print(msg(12, 288), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(12, 297));
			return 1;
		case Verb::TalkTo:
			if (!_w.isIn(Obj::ElbowPipe28, Obj::OldDwarf)) {
				if (!_v.pipeFixed) {
					if (!_v.valveOpened)
						converse(109, pic(80, 193));
					else if (!_v.dwarfGotParchment)
						converse(112, pic(80, 194));
					else
						print(msg(12, 294));
				} else if (!_v.valveOpened)
					converse((_w.isIn(Obj::Cork, Obj::TPipe)) + 110, pic(80, 193));
				else if (!_v.dwarfGotParchment)
					converse(112, pic(80, 194));
				else
					print(msg(12, 294));
			} else {
				if (!_w.hasAttr(Obj::Stool26, kAttrOwn)) {
					converse(79, pic(80, 156));
					_w.setAttr(Obj::Stool26, kAttrOwn);
				} else
					converse(80, pic(80, 156));
				if (_v.dwarfGivesElbowPipe)
					take(Obj::ElbowPipe28);
			}
			return 1;
		case Verb::Listen:
			if (!_v.dwarfGotParchment)
				print(msg(12, 296));
			else
				print(msg(12, 295));
			return 1;
		case Verb::CastHeat:
			speak(1298);
			print(msg(12, 292));
			return 1;
		case Verb::CastCold:
			speak(1299);
			print(msg(12, 293));
			return 1;
		case Verb::CastSwap:
			speak(1297);
			print(msg(12, 291));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_025 0x29B33: 28:elbow pipe
int Logic::object025(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.hasAttr(Obj::ElbowPipe28, kAttrTakeOffered))
				return 0;
			speak(1300);
			print(msg(12, 298));
			return 1;
		case Verb::Put:
			switch (_iobj) {
			case Obj::LongPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::LongPipe));
				return 1;
			case Obj::ElbowPipe34:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe34));
				return 1;
			case Obj::ElbowPipe55:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe55));
				return 1;
			case Obj::TPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::TPipe));
				return 1;
			default:
				return 0;
			}
		case Verb::LookAt:
			if (!_w.isIn(Obj::ElbowPipe28, Obj::OldDwarf))
				print(msg(12, 300));
			else
				print(msg(12, 299));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(12, 200));
			switch (_iobj) {
			case Obj::LongPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::LongPipe));
				return 1;
			case Obj::ElbowPipe34:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe34));
				return 1;
			case Obj::ElbowPipe55:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe55));
				return 1;
			case Obj::TPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::TPipe));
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

// objh_027 0x29C45: 30:broken pipe
int Logic::object027(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			return isPipe(_dobj) ? run(Verb::Fix, _dobj, _iobj) : 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.pipeFixed)
				print(msg(12, 302));
			else
				print(msg(12, 301));
			return 1;
		case Verb::LookAt:
			if (!_v.pipeFixed)
				print(msg(12, 311));
			else
				print(msg(12, 312));
			return 1;
		case Verb::Fix:
			if (_iobj == Obj::Cork)
				return run(Verb::Put, Obj::Cork, Obj::BrokenPipe);
			if (_iobj == Obj::ElbowPipe28 && _w.isIn(Obj::ElbowPipe28, Obj::OldDwarf)) {
				print(msg(12, 303));
				return 1;
			}
			if (!_w.isIn(_iobj, kPlayer)) {
				print(msg(12, 304), name(kThe, _iobj));
				return 1;
			}
			if (!isPipe(_iobj)) {
				print(msg(12, 305), name(kThe, _iobj));
				return 1;
			}
			if (_w.isIn(Obj::Cork, Obj::TPipe)) {
				print(msg(12, 307));
				_w.setIcon(Obj::TPipe, 283);
				_w.move(Obj::Cork, kPlayer);
				_stage.waitForInput(0);
			}
			_v.pipeFixed = (uint8)_stage.pipePuzzle();
			if (_v.pipeFixed) {
				_x.pipeJustFixed = 1;
				_stage.stopAnimations();
				_stage.unloadPictures();
				_w.removeVerb(Obj::BrokenPipe, Verb::Fix);
				_x.valveSteam = 0;
				_x.steamLoaded = 0;
				print(msg(12, 308));
				addScore(20, true, false);
				for (int i = 0; i < kPipeCount; i++)
					_w.move(kPipes[i], Obj::None);
			} else {
				bool all = true;
				for (int i = 0; i < kPipeCount; i++)
					all = all && _w.isIn(kPipes[i], kPlayer);
				print(all ? msg(12, 309) : msg(12, 310));
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_028 0x29F2F: 31:pipes
int Logic::object028(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.pipeFixed)
				print(msg(12, 313));
			else
				print(msg(12, 314));
			return 1;
		case Verb::LookAt:
			print(msg(12, 316));
			return 1;
		case Verb::CastHeat:
			speak(1301);
			print(msg(12, 315));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_029 0x29FA5: 32:valve
int Logic::object029(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 323));
			return 1;
		case Verb::LookAt:
			print(msg(12, 324));
			return 1;
		case Verb::Open:
			if (!_v.valveOpened)
				return run(Verb::Turn, Obj::Valve, Obj::None);
			print(msg(12, 319));
			return 1;
		case Verb::Close:
			if (!_v.valveOpened)
				print(msg(12, 317));
			else {
				print(msg(12, 318));
				_stage.valvePuzzle();
			}
			return 1;
		case Verb::Turn:
			if (!_v.valveOpened) {
				if (!_v.pipeFixed)
					print(msg(12, 320));
				else if (!_w.isIn(Obj::Cork, Obj::TPipe))
					print(msg(12, 321));
				else {
					_stage.stopAnimations();
					_stage.unloadPictures();
					_x.valveSteam = 0;
					_x.steamLoaded = 0;
					_w.removeVerb(Obj::BrokenPipe, Verb::Fix);
					showWindow(msg(12, 322));
					_v.valveOpened = 1;
				}
				_stage.valvePuzzle();
				return 1;
			}
			return run(Verb::Close, Obj::Valve, Obj::None);
		default:
			return 0;
		}
	}
	return 0;
}

// objh_030 0x2A101: 33:box
int Logic::object030(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(12, 325));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 326));
			return 1;
		case Verb::LookAt:
			print(msg(12, 329));
			if (_w.isIn(Obj::ElbowPipe34, Obj::Box33))
				print(msg(12, 330));
			return 1;
		case Verb::Open:
			print(msg(12, 327));
			return 1;
		case Verb::Close:
			print(msg(12, 328));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_031 0x2A198: 34:elbow pipe
int Logic::object031(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 331));
			take(Obj::ElbowPipe34);
			return 1;
		case Verb::Put:
			switch (_iobj) {
			case Obj::LongPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::LongPipe));
				return 1;
			case Obj::ElbowPipe28:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe28));
				return 1;
			case Obj::ElbowPipe55:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe55));
				return 1;
			case Obj::TPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::TPipe));
				return 1;
			default:
				return 0;
			}
		case Verb::LookAt:
			if (!_w.isIn(Obj::ElbowPipe34, Obj::Box33))
				print(msg(12, 332), 0);
			else
				print(msg(12, 332), msg(12, 333));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(12, 200));
			switch (_iobj) {
			case Obj::LongPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::LongPipe));
				return 1;
			case Obj::ElbowPipe28:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe28));
				return 1;
			case Obj::ElbowPipe55:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::ElbowPipe55));
				return 1;
			case Obj::TPipe:
				print(msg(12, 95), name(kThe | kCapital, _dobj), name(kThe, Obj::TPipe));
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

// objh_032 0x2A324: 35:Dock
int Logic::object032(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(12, 334));
		if (!_s.eventPending(1))
			print(msg(12, 337));
		else if (!_v.elvesDefeated)
			print(msg(12, 335));
		else
			print(msg(12, 336));
		break;
	case Phase::Entered:
		_w.addVerb(Obj::ElfShip, Verb::GoTo);
		_w.setDefaultVerb(Obj::ElfShip, Verb::GoTo);
		break;
	case Phase::Leaving:
		_w.removeVerb(Obj::ElfShip, Verb::GoTo);
		_stage.stopAnimations();
		_stage.unloadPictures();
		_stage.stopSound(2547);
		_x.dockAlarmLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (!_x.dockAlarmLoaded) {
			_stage.selectPictureWindow(1);
			_stage.stopAnimations();
			_stage.unloadPictures();
			if (!_s.eventPending(1))
				_stage.loadAnimation(pic(50, 217), 4, 0, 0);
			else
				_stage.setAnimationCallback(_stage.loadAnimation(pic(50, 175), 42, 0, 0), 0x2A303);
			_x.dockAlarmLoaded = 1;
		}
		return _stage.drawOverlays(0x93D28, 6);
	case Phase::Redrawn:
		_stage.hideOverlays(0x93D70, 9);
		break;
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_stage.stopSound(2547);
		_x.dockAlarmLoaded = 0;
		break;
	}
	return 0;
}

// objh_033 0x2A48E: 36:sleeping dwarf
int Logic::object033(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (!_s.eventPending(1))
				print(msg(12, 339));
			else
				print(msg(12, 338));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (!_s.eventPending(1))
				print(msg(12, 350));
			else
				print(msg(12, 351));
			return 1;
		case Verb::CastHeat:
			if (!_s.eventPending(1)) {
				speak(1389);
				print(msg(12, 345));
			} else
				print(msg(12, 344));
			return 1;
		case Verb::CastCold:
			if (!_s.eventPending(1)) {
				speak(1390);
				print(msg(12, 347));
			} else
				print(msg(12, 346));
			return 1;
		case Verb::CastSwap:
			if (!_s.eventPending(1))
				print(msg(12, 341), _v.elvesDefeated ? msg(12, 343) : msg(12, 342));
			else
				print(msg(12, 340));
			return 1;
		case Verb::Wake:
			if (!_s.eventPending(1)) {
				speak(1391);
				print(msg(12, 349));
			} else
				print(msg(12, 348));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_034 0x2A617: 37:glowing figure
int Logic::object034(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
		case Verb::Give:
			print(msg(12, 352));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (_v.currentRoom != Obj::Dock && _v.currentRoom != Obj::ShipDeck)
				print(msg(12, 361));
			else if (!_s.eventPending(1))
				print(msg(12, 360));
			else
				print(msg(12, 359));
			return 1;
		case Verb::Open:
		case Verb::Close:
			print(msg(12, 352));
			return 1;
		case Verb::CastIdentify:
			print(msg(12, 353));
			return 1;
		case Verb::CastHeat:
			if (_v.currentRoom == Obj::ControlRoom) {
				speak(1282);
				print(msg(12, 355));
			} else
				print(msg(12, 356));
			return 1;
		case Verb::CastCold:
			if (_v.currentRoom == Obj::ControlRoom) {
				speak(1283);
				print(msg(12, 357));
			} else
				print(msg(12, 358));
			return 1;
		case Verb::CastSwap:
			print(msg(12, 354));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_035 0x2A737: 38:elf ship
int Logic::object035(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::ShipDeck)
				print(msg(12, 363), name(kThe, _dobj));
			else
				print(msg(12, 362));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Dock)
				print(msg(12, 365));
			else if (_v.currentRoom == Obj::ShipDeck)
				print(msg(12, 366));
			return 1;
		case Verb::GoTo:
			if (_v.currentRoom == Obj::Dock) {
				goDirection(1);
				return 1;
			}
			return 0;
		case Verb::CastIdentify:
			print(msg(12, 364));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(12, 358));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_036 0x2A827: 39:panel
int Logic::object036(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_s.eventPending(1))
				print(msg(12, 368), name(kThe | kCapital | kVerb, _dobj, text(0x81146 /* do */)), name(kSubject | kCapital, _dobj), name(kVerb,
						_dobj, text(0x812E7 /* fall */)));
			else
				print(msg(12, 367), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 369));
			return 1;
		case Verb::LookAt:
			print(msg(12, 374));
			return 1;
		case Verb::CastHeat:
			if (_v.currentRoom == Obj::ShipDeck) {
				if (!_v.figurinesDarkened) {
					if (!_v.alarmActive) {
						printChar(11);
						showWindow(msg(12, 373));
						setEvent(1, 30);
						_v.alarmActive = 1;
					} else {
						print(msg(12, 372));
						setEvent(1, 30);
					}
				} else
					print(msg(12, 371));
				return 1;
			}
			return 0;
		case Verb::CastCold:
			if (_v.currentRoom == Obj::ShipDeck) {
				if (!_s.eventPending(3))
					return run(Verb::CastCold, Obj::Sensor, Obj::None);
				print(msg(12, 370));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_037 0x2A9E0: 40:gauge
int Logic::object037(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(12, 375));
			return 1;
		case Verb::CastHeat:
			return run(Verb::CastHeat, Obj::Sensor, Obj::None);
		case Verb::CastCold:
			return run(Verb::CastCold, Obj::Sensor, Obj::None);
		default:
			return 0;
		}
	}
	return 0;
}

// objh_038 0x2AA26: 41:sensor
int Logic::object038(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(12, 383));
			return 1;
		case Verb::CastHeat:
			if (!_v.alarmActive) {
				if (!_v.figurinesDarkened) {
					if (!_s.eventPending(1)) {
						_stage.busyPointer();
						_stage.selectPictureWindow(1);
						_stage.stopAnimations();
						_stage.unloadPictures();
						setEvent(1, 30);
						_stage.redraw(32);
						const int slot = _stage.loadAnimation(pic(50, 217), 15, 1, 0);
						_stage.setAnimationCallback(slot, 0x2A2DD);
						_stage.startAnimation(slot);
						_stage.animateUntilInput(0);
						_stage.unloadPictures();
						if (!_stage.isSoundPlaying(2547))
							_stage.playSound(2547, 0, 0);
						_v.alarmActive = 1;
						_stage.redraw(32);
						showWindow(msg(12, 376));
						_x.dockAlarmLoaded = 1;
						if (!_v.scoredSensorHeated) {
							_v.scoredSensorHeated = 1;
							addScore(10, false, false);
						}
						_stage.setAnimationCallback(_stage.loadAnimation(pic(50, 175), 42, 0, 0), 0x2A303);
						_w.addVerb(Obj::Alarm, Verb::Listen);
					} else {
						print(msg(12, 378));
						setEvent(1, 30);
					}
				} else
					showWindow(msg(12, 377));
			} else if (!_v.figurinesDarkened) {
				print(msg(12, 378));
				setEvent(1, 30);
			} else
				showWindow(msg(12, 377));
			return 1;
		case Verb::CastCold:
			if (!_v.alarmActive)
				print(_v.currentRoom != Obj::Dock ? msg(12, 382) : msg(12, 381));
			else {
				print(_v.currentRoom != Obj::Dock ? msg(12, 380) : msg(12, 379));
				_stage.stopSound(2547);
				_stage.stopAnimations();
				_stage.unloadPictures();
				_x.dockAlarmLoaded = 0;
				removeEvent(1);
				_v.alarmActive = 0;
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_039 0x2AC41: 42:alarm
int Logic::object039(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 384));
			return 1;
		case Verb::LookAt:
			print(msg(12, 387));
			return 1;
		case Verb::Listen:
			print(msg(12, 385));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			if (!_s.eventPending(1))
				return 0;
			print(msg(12, 386));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_062 0x2ACA8: 65:zingers
int Logic::object062(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(12, 388), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 389));
			return 1;
		case Verb::LookAt:
			print(msg(12, 391));
			return 1;
		case Verb::CastHeat:
		case Verb::CastCold:
			print(msg(12, 390));
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_061 0x2AD3B: 64:poles
int Logic::object061(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(12, 392), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(12, 395));
			return 1;
		case Verb::LookAt:
			print(msg(12, 396));
			return 1;
		case Verb::CastHeat:
			print(msg(12, 394));
			return 1;
		case Verb::CastCold:
			print(msg(12, 393));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_00 0x2ADD1: 4:Control Room e
int Logic::exit00(bool) {
	if (!_v.diggerTunnelOpen)
		return Obj::None;
	return Obj::StatueRoom;
}

// exit_fn_01 0x2ADE0: 35:Dock n
int Logic::exit01(bool going) {
	if (!going)
		return Obj::ShipDeck;
	if (!_v.shipDeparted) {
		if (!_v.alarmActive) {
			print(msg(12, 399));
			return Obj::None;
		}
		print(msg(12, 398));
		return Obj::ShipDeck;
	}
	print(msg(12, 397));
	return Obj::None;
}

// event_01 0x2AE63: timed event 1
int Logic::event01() {
	if (_v.currentRoom == Obj::Dock) {
		if (!_v.elvesDefeated)
			print(msg(12, 400), msg(12, 401));
		else
			print(msg(12, 400), 0);
		_stage.stopSound(2547);
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.dockAlarmLoaded = 0;
	} else if (_v.currentRoom == Obj::ShipDeck && !_v.elvesDefeated)
		print(msg(12, 402));
	_v.alarmActive = 0;
	_w.removeVerb(Obj::Alarm, Verb::Listen);
	return 1;
}

} // namespace DGate
