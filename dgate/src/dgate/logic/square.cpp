#include "dgate/logic/logic.h"

namespace DGate {

// objh_273 0x417F2: 280:Square
int Logic::object273(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(20, 0));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x95A87, 16);
	case Phase::Redrawn:
		_stage.hideOverlays(0x95B47, 1);
		break;
	}
	return 0;
}

// objh_274 0x4184B: 281:house
int Logic::object274(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(20, 1), name(kThe | kVerb, _dobj, text(0x81146 /* do */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 2));
			return 1;
		case Verb::LookAt:
			print(msg(20, 3));
			return 1;
		case Verb::Enter:
			goDirection(1);
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_279 0x418DE: 286:clock tower
int Logic::object279(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(20, 4), name(kThe | kVerb, _dobj, text(0x81146 /* do */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 5));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::Statue288, Obj::Square))
				print(msg(20, 6), 0);
			else
				print(msg(20, 6), msg(20, 7));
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

// objh_280 0x41991: 287:tower clock
int Logic::object280(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(20, 8), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 5));
			return 1;
		case Verb::LookAt:
			if (!_v.clockBeforeMark)
				print(msg(20, 9), numberInWords(16), 0, text(kOrdinals[_v.clockMark]));
			else
				print(msg(20, 9), numberInWords(16), text(0x8164B /* just before */), text(kOrdinals[(_v.clockMark % 16) + 1]));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_281 0x41A77: 288:statue
int Logic::object281(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::Square)
				print(msg(20, 10), name(kThe, _dobj));
			else
				print(msg(20, 11), name(kA, _dobj), name(kSubject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.currentRoom == Obj::Square)
				print(msg(20, 12));
			else
				print(msg(20, 13));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Square)
				print(msg(20, 17));
			else if (!_w.isIn(Obj::Headpiece, Obj::Scepter))
				print(msg(20, 18), 0);
			else
				print(msg(20, 18), msg(20, 19));
			return 1;
		case Verb::CastHeat:
			print(msg(20, 15));
			return 1;
		case Verb::CastCold:
			print(msg(20, 16));
			return 1;
		case Verb::CastMotion:
			if (_v.currentRoom == Obj::Square)
				print(msg(20, 14), text(0x80784 /* at */));
			else
				print(msg(20, 14), text(0x8165B /* is */));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_278 0x41BF1: 285:gears
int Logic::object278(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 20));
			return 1;
		case Verb::LookAt:
			if (!_v.clockRunning)
				print(msg(20, 21), 0);
			else
				print(msg(20, 21), text(0x8165E /* potential */));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_277 0x41C46: 284:platform
int Logic::object277(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(20, 22), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 23));
			return 1;
		case Verb::LookAt:
			print(msg(20, 24));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_276 0x41CCF: 283:doors
int Logic::object276(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 27));
			return 1;
		case Verb::LookAt:
			print(msg(20, 28));
			return 1;
		case Verb::Open:
			print(msg(20, 26));
			return 1;
		case Verb::Close:
			print(msg(20, 25));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_282 0x41D12: 289:track
int Logic::object282(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(20, 29), name(kThe | kCapital | kVerb, _dobj, text(0x81146 /* do */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 30));
			return 1;
		case Verb::LookAt:
			print(msg(20, 31));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_283 0x41E02: 290:Tower Bottom
int Logic::object283(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(20, 35));
		break;
	case Phase::Described:
		if (_w.isIn(Obj::Dog, _v.currentRoom)) {
			joinParty(Obj::Dog);
			print(msg(20, 32));
			_w.move(Obj::Dog, Obj::None, 0);
		}
		if (_w.isIn(Obj::DeadDwarf, _v.currentRoom)) {
			joinParty(Obj::DeadDwarf);
			print(msg(20, 33));
			_w.move(Obj::DeadDwarf, Obj::None, 0);
		}
		if (_w.isIn(Obj::DeadNanny, _v.currentRoom) && _v.nannyFollowing) {
			joinParty(Obj::DeadNanny);
			print(msg(20, 34));
			_w.move(Obj::DeadNanny, Obj::None, 0);
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x95B97, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x95BAF, 4);
		break;
	}
	return 0;
}

// objh_284 0x41F43: 291:ladder
int Logic::object284(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 36));
			return 1;
		case Verb::LookAt:
			print(msg(20, 38));
			return 1;
		case Verb::Climb:
			print(msg(20, 37));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_285 0x41F85: 292:hook
int Logic::object285(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Bucket)
				return 0;
			print(msg(20, 39), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 40));
			return 1;
		case Verb::LookAt:
			print(_v.clockWound ? msg(20, 42) : msg(20, 41));
			if (_w.hasAttr(Obj::Hook, kAttrOwn)) {
				if (!_w.hasAttr(Obj::Bucket, kAttrOwn))
					print(msg(20, 43), 0);
				else
					print(msg(20, 43), msg(20, 44));
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_286 0x421AD: 293:Clock Tower
int Logic::object286(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(20, 45));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x95BDF, 39);
	case Phase::Redrawn:
		_stage.hideOverlays(0x95DB3, 48);
		break;
	}
	return 0;
}

// objh_287 0x42206: 294:clock face
int Logic::object287(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 46));
			return 1;
		case Verb::LookAt:
			if (!_v.clockBeforeMark)
				print(msg(20, 9), numberInWords(16), 0, text(kOrdinals[_v.clockMark]));
			else
				print(msg(20, 9), numberInWords(16), text(0x8164B /* just before */), text(kOrdinals[(_v.clockMark % 16) + 1]));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_288 0x422A9: 295:time dial
int Logic::object288(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 47));
			return 1;
		case Verb::LookAt:
			print(msg(20, 49));
			return 1;
		case Verb::Turn:
			if (!_v.clockBeforeMark) {
				print(msg(20, 48), text(kOrdinals[_v.clockMark + 1]));
				_v.clockBeforeMark = 1;
				if (_s.eventPending(19))
					setEvent(19, 1);
			} else {
				_v.clockMark++;
				if (_v.clockMark <= 16) {
					print(msg(20, 48), text(kOrdinals[_v.clockMark + 1]));
					_v.clockBeforeMark = 1;
					if (_s.eventPending(19))
						setEvent(19, 1);
				} else {
					_v.clockMark = 1;
					print(msg(20, 48), text(kOrdinals[1 + 1]));
					_v.clockBeforeMark = 1;
					if (_s.eventPending(19))
						setEvent(19, 1);
				}
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_289 0x42367: 296:escapement
int Logic::object289(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 50));
			return 1;
		case Verb::LookAt:
			print(msg(20, 51));
			if (!_v.clockRunning) {
				if (_w.hasAttr(Obj::Bucket, kAttrOwn) && _w.hasAttr(Obj::Hook, kAttrOwn)) {
					if (!_v.clockWound)
						print(msg(20, 54));
				} else
					print(msg(20, 53));
			} else
				print(msg(20, 52));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_290 0x4240A: 297:release lever
int Logic::object290(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 55));
			return 1;
		case Verb::LookAt:
			print(msg(20, 58));
			return 1;
		case Verb::Pull:
			if (!_v.clockWound)
				print(msg(20, 57));
			else {
				print(msg(20, 56));
				_v.clockWound = 0;
				removeEvent(19);
				_v.clockRunning = 0;
			}
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_291 0x42491: 298:clock drum
int Logic::object291(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(20, 59), name(kThe | kCapital, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 60));
			return 1;
		case Verb::LookAt:
			print(msg(20, 61), _v.clockWound ? msg(20, 63) : msg(20, 62));
			return 1;
		case Verb::Turn:
			return run(Verb::Turn, Obj::Crank, Obj::None);
		default:
			return 0;
		}
	}
	return 0;
}

// objh_292 0x4253F: 299:rope
int Logic::object292(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.currentRoom == Obj::ClockTower293)
				print(msg(20, 65), 0);
			else
				print(msg(20, 65), text(0x81669 /* above */));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::TowerBottom) {
				print(msg(20, 67));
				if (_v.bucketOnHook) {
					if (!_w.hasAttr(Obj::Bucket, kAttrOwn))
						print(msg(20, 68), 0);
					else
						print(msg(20, 68), text(0x81670));
				}
			} else if (!_v.clockWound)
				print(msg(20, 72));
			else if (!_v.bucketOnHook)
				print(msg(20, 69), 0, 0);
			else if (!_w.hasAttr(Obj::Bucket, kAttrOwn))
				print(msg(20, 69), msg(20, 70), 0);
			else
				print(msg(20, 69), msg(20, 70), msg(20, 71));
			return 1;
		case Verb::Climb:
			if (_v.currentRoom == Obj::TowerBottom)
				goDirection(9);
			else if (!_v.clockWound)
				goDirection(10);
			else
				print(msg(20, 66));
			return 1;
		case Verb::Cut:
			print(msg(20, 64));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_293 0x426A2: 300:crank
int Logic::object293(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 73));
			return 1;
		case Verb::LookAt:
			print(msg(20, 77));
			return 1;
		case Verb::Turn:
			if (!_v.clockWound) {
				print(msg(20, 75));
				_stage.waitForRelease();
				_stage.showPictures(-1, pic(10, 58), 8);
				_v.clockWound = 1;
				if (_w.hasAttr(Obj::Hook, kAttrOwn) && _w.hasAttr(Obj::Bucket, kAttrOwn)) {
					print(msg(20, 76));
					_v.clockRunning = 1;
					if (!_v.clockBeforeMark)
						setEvent(19, 10);
					else
						setEvent(19, 1);
				}
			} else
				print(msg(20, 74));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_294 0x427A0: 301:scepter
int Logic::object294(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj != Obj::Vise && _dobj != Obj::Headpiece) {
				print(msg(20, 78), name(kThe | kCapital | kVerb, _dobj, text(0x81146 /* do */)));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(20, 81));
			return 1;
		case Verb::LookAt:
			print(msg(20, 82), !_w.isIn(Obj::Headpiece, Obj::Scepter) ? msg(20, 84) : msg(20, 83));
			return 1;
		case Verb::CastHeat:
			print(msg(20, 79));
			return 1;
		case Verb::CastCold:
			print(msg(20, 80));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_295 0x4287E: 302:headpiece
int Logic::object295(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.headpieceLoose) {
				print(msg(20, 97));
				return 1;
			}
			return 0;
		case Verb::Put:
			if (_iobj != Obj::Scepter && _iobj != Obj::Statue288) {
				if (_iobj == Obj::Rune364) {
					if (!_w.isIn(Obj::Hole, Obj::ColossusRoom))
						print(msg(20, 88));
					else {
						_w.move(Obj::Headpiece, Obj::None, 0);
						_w.move(Obj::Hole, Obj::None, 0);
						_v.colossusRuneFixed = 1;
						_stage.redraw(32);
						printChar(11);
						showWindow(msg(20, 89));
						showWindow(msg(20, 90));
						speak(1357);
						showWindow(msg(20, 91));
						showWindow(msg(20, 92));
						speak(1250);
						showWindow(msg(20, 93));
						speak(1251);
						showWindow(msg(20, 94));
						speak(1252);
						showWindow(msg(20, 95));
						speak(1253);
						showWindow(msg(20, 96));
						take(Obj::Pendant375);
						_v.edmundJoined = 0;
						leaveParty(Obj::Edmund);
						_w.move(Obj::Gamblers, Obj::None, 0);
						removeEvent(27);
						addScore(25, false, false);
					}
					return 1;
				}
				if (_iobj == Obj::Hole) {
					_w.move(Obj::Headpiece, Obj::None, 0);
					_w.move(Obj::Hole, Obj::None, 0);
					_v.colossusRuneFixed = 1;
					_stage.redraw(32);
					printChar(11);
					showWindow(msg(20, 89));
					showWindow(msg(20, 90));
					speak(1357);
					showWindow(msg(20, 91));
					showWindow(msg(20, 92));
					speak(1250);
					showWindow(msg(20, 93));
					speak(1251);
					showWindow(msg(20, 94));
					speak(1252);
					showWindow(msg(20, 95));
					speak(1253);
					showWindow(msg(20, 96));
					take(Obj::Pendant375);
					_v.edmundJoined = 0;
					leaveParty(Obj::Edmund);
					_w.move(Obj::Gamblers, Obj::None, 0);
					removeEvent(27);
					addScore(25, false, false);
					return 1;
				}
				return 0;
			}
			print(msg(20, 87));
			return 1;
		case Verb::LookAt:
			print(msg(20, 98), _v.headpieceLoose ? msg(20, 100) : msg(20, 99));
			return 1;
		case Verb::CastHeat:
			print(msg(20, 86));
			return 1;
		case Verb::CastCold:
			print(msg(20, 85));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_275 0x42A95: 282:portal
int Logic::object275(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			switch (_v.currentRoom) {
			case Obj::TowerBottom:
				print(msg(20, 101), name(kThe, _dobj));
				return 1;
			case Obj::Otherwhere:
				print(msg(20, 102), name(kThe, _dobj), name(kThe, _dobj));
				return 1;
			default:
				return 0;
			}
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			switch (_v.currentRoom) {
			case Obj::TowerBottom:
				print(msg(20, 103));
				break;
			case Obj::Otherwhere:
				print(msg(20, 104));
				break;
			}
			return 1;
		case Verb::GoThru:
			switch (_v.currentRoom) {
			case Obj::TowerBottom:
				goDirection(7);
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

// exit_fn_27 0x42BAC: 293:Clock Tower down
int Logic::exit27(bool going) {
	if (!going)
		return Obj::TowerBottom;
	if (!_v.clockWound)
		return Obj::TowerBottom;
	print(msg(20, 66));
	return Obj::None;
}

// exit_fn_26 0x42BD0: 290:Tower Bottom up
int Logic::exit26(bool going) {
	if (!going)
		return Obj::ClockTower293;
	if (!_v.playingAsDog) {
		print(msg(20, 106));
		if (_v.workerFollowing) {
			print(msg(20, 107));
			removeEvent(22);
			_v.workerForgetting = 0;
			leaveParty(Obj::DeadWorker);
			_v.workerFollowing = 0;
			_w.move(Obj::DeadWorker, Obj::Field304, 0);
		}
		if (_v.nannyFollowing) {
			print(msg(20, 108));
			_w.move(Obj::DeadNanny, Obj::TowerBottom, 0);
			leaveParty(Obj::DeadNanny);
		}
		if (_v.dogJoined) {
			print(msg(20, 109));
			leaveParty(Obj::Dog);
			_w.move(Obj::Dog, Obj::TowerBottom, 0);
		}
		if (_v.deadDwarfFollowing) {
			print(msg(20, 110));
			leaveParty(Obj::DeadDwarf);
			_w.move(Obj::DeadDwarf, Obj::TowerBottom, 0);
		}
		return Obj::ClockTower293;
	}
	print(msg(20, 105));
	return Obj::None;
}

// event_19 0x42DBF: timed event 19
int Logic::event19() {
	if (!_v.clockBeforeMark) {
		_stage.playSound(2537, 1, 0);
		print(msg(20, 113));
		_w.move(Obj::Statue288, Obj::Square, 0);
	} else {
		_v.clockMark++;
		if (_v.clockMark <= 16) {
			if (_v.clockMark == 1)
				print(msg(20, 111), numberInWords(1), "");
			else
				print(msg(20, 111), numberInWords(_v.clockMark), text(0x809A7 /* s */));
			if (!_w.isIn(Obj::Statue288, _v.currentRoom))
				print(msg(20, 112));
			_x.clockTarget = _v.clockMark;
		} else {
			_v.clockMark = 1;
			print(msg(20, 111), numberInWords(1), "");
			if (!_w.isIn(Obj::Statue288, _v.currentRoom))
				print(msg(20, 112));
			_x.clockTarget = 1;
		}
		_stage.setTimeout(0);
		_stage.onSoundEnd(0x42CE8);
		if (_v.clockMark == 4 && _w.isIn(Obj::TeaSet, Obj::DeadButler)) {
			_w.move(Obj::DeadButler, Obj::Study, 0);
			setEvent(20, 7);
			_v.butlerPrintsNew = 1;
		}
	}
	if (!_v.clockBeforeMark) {
		_v.clockBeforeMark = 1;
		setEvent(19, 1);
	} else {
		_v.clockBeforeMark = 0;
		setEvent(19, 20);
	}
	_stage.redraw(32);
	return 1;
}

} // namespace DGate
