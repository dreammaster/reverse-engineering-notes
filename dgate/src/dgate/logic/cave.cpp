#include "dgate/logic/logic.h"

namespace DGate {

// objh_296 0x3F5D4: 303:City Landing
int Logic::object296(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(22, 2));
		break;
	case Phase::Leaving:
		if (_direction == 6) {
			if (_v.workerFollowing) {
				print(msg(22, 0));
				removeEvent(22);
				_v.workerForgetting = 0;
				leaveParty(Obj::DeadWorker);
				_v.workerFollowing = 0;
				if (_v.currentRoom != Obj::Field304)
					_w.move(Obj::DeadWorker, Obj::Field304, 0);
			}
			if (_v.nannyFollowing) {
				print(msg(22, 1));
				setDialogFlag(32872, 3, true);
				setDialogFlag(32872, 4, false);
				_v.nannyFollowing = 0;
				_w.move(Obj::DeadNanny, Obj::CityLanding, 0);
			}
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x9591F, 1);
	case Phase::Redrawn:
		_stage.hideOverlays(0x9592B, 1);
		break;
	}
	return 0;
}

// objh_297 0x3F806: 304:Field
int Logic::object297(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(!_w.isIn(Obj::DeadWorker, Obj::Field304) ? msg(22, 4) : msg(22, 3));
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.fieldLoaded = 0;
		break;
	case Phase::DrawRoom: {
		int slot = 0;
		if (_x.fieldLoaded == 0) {
			if (workerNotInParty() && _w.isIn(Obj::DeadWorker, Obj::Field304)) {
				_stage.stopAnimations();
				_stage.unloadPictures();
				_stage.selectPictureWindow(1);
				if (!_w.isIn(Obj::Bucket, Obj::DeadWorker))
					slot = _stage.loadAnimation(pic(55, 154), 58, 0, 0);
				else
					slot = _stage.loadAnimation(pic(56, 0), 58, 0, 0);
				_stage.setAnimationCallback(slot, 0x3F71A);
				_stage.drawWorker(0);
				_x.fieldLoaded = 1;
			}
		} else if (_w.isIn(Obj::DeadWorker, Obj::Field304))
			_stage.drawWorker(0);
		return _stage.drawOverlays(0x95937, 2);
	}
	case Phase::Redrawn:
		_stage.hideOverlays(0x9594F, 4);
		break;
	}
	return 0;
}

// objh_298 0x3F964: 305:dead worker
int Logic::object298(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			print(msg(22, 5), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(22, 9));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Field304) {
				if (!_v.workerFollowing && _w.isIn(Obj::Bucket, Obj::DeadWorker))
					print(msg(22, 20), !_v.workerFollowing ? msg(22, 22) : msg(22, 21), msg(22, 23));
				else
					print(msg(22, 20), !_v.workerFollowing ? msg(22, 22) : msg(22, 21), ".");
			} else if (_v.currentRoom == Obj::Cave312) {
				if (!_v.workerFollowing)
					print(msg(22, 24), msg(22, 25));
				else
					print(msg(22, 24), msg(22, 21));
			} else if (!_v.workerFollowing)
				print(msg(22, 26), text(0x81584));
			else
				print(msg(22, 26), msg(22, 27));
			print(msg(22, 28));
			return 1;
		case Verb::TalkTo:
			if (!_v.nannyReading) {
				converse(640, pic(84, 171));
				if (!_v.workerAskedToFollow) {
					if (_v.workerToldToGrabSnake) {
						_v.workerToldToGrabSnake = _v.workerAskedToFollow;
						removeEvent(22);
						setEvent(21, 1);
						_stage.stopAnimations();
						_stage.unloadPictures();
						_v.workerHoldsSnake = 1;
						_x.caveLoaded = 0;
						_v.workerForgetting = 0;
						if (_v.workerFollowing) {
							_w.move(Obj::DeadWorker, Obj::Cave312, 0);
							leaveParty(Obj::DeadWorker);
							_v.workerFollowing = 0;
						}
					}
				} else {
					_v.workerAskedToFollow = 0;
					_v.workerForgetting = 0;
					if (!_v.workerFollowing) {
						_stage.stopAnimations();
						_stage.unloadPictures();
						_x.fieldLoaded = 0;
						joinParty(Obj::DeadWorker);
						_v.workerFollowing = 1;
					}
					setEvent(22, 1);
				}
			} else if (!_v.nannyFollowing && !_w.isIn(Obj::DeadNanny, _v.currentRoom)) {
				converse(640, pic(84, 171));
				if (!_v.workerAskedToFollow) {
					if (_v.workerToldToGrabSnake) {
						_v.workerToldToGrabSnake = _v.workerAskedToFollow;
						removeEvent(22);
						setEvent(21, 1);
						_stage.stopAnimations();
						_stage.unloadPictures();
						_v.workerHoldsSnake = 1;
						_x.caveLoaded = 0;
						_v.workerForgetting = 0;
						if (_v.workerFollowing) {
							_w.move(Obj::DeadWorker, Obj::Cave312, 0);
							leaveParty(Obj::DeadWorker);
							_v.workerFollowing = 0;
						}
					}
				} else {
					_v.workerAskedToFollow = 0;
					_v.workerForgetting = 0;
					if (!_v.workerFollowing) {
						_stage.stopAnimations();
						_stage.unloadPictures();
						_x.fieldLoaded = 0;
						joinParty(Obj::DeadWorker);
						_v.workerFollowing = 1;
					}
					setEvent(22, 1);
				}
			} else {
				print(msg(22, 16));
				if (_v.currentRoom == Obj::Field304) {
					print(msg(22, 17));
					if (!_v.workerHoldsSnake) {
						removeEvent(22);
						_v.workerForgetting = 0;
						leaveParty(Obj::DeadWorker);
						_v.workerFollowing = 0;
						if (_v.currentRoom != Obj::Field304)
							_w.move(Obj::DeadWorker, Obj::Field304, 0);
						_v.workerHoldsSnake = 0;
					} else if (!_v.deadDwarfFollowing) {
						removeEvent(22);
						_v.workerForgetting = 0;
						leaveParty(Obj::DeadWorker);
						_v.workerFollowing = 0;
						if (_v.currentRoom != Obj::Field304)
							_w.move(Obj::DeadWorker, Obj::Field304, 0);
						_v.workerHoldsSnake = 0;
					} else {
						printChar(11);
						_stage.playSound(2523, 1, 0);
						showWindow(msg(22, 19));
						gameOver();
					}
				} else if (!_v.workerHoldsSnake) {
					print(text(0x81574 /* %swanders off */), 0);
					removeEvent(22);
					_v.workerForgetting = 0;
					leaveParty(Obj::DeadWorker);
					_v.workerFollowing = 0;
					if (_v.currentRoom != Obj::Field304)
						_w.move(Obj::DeadWorker, Obj::Field304, 0);
					_v.workerHoldsSnake = 0;
				} else {
					print(text(0x81574 /* %swanders off */), msg(22, 18));
					if (!_v.deadDwarfFollowing) {
						removeEvent(22);
						_v.workerForgetting = 0;
						leaveParty(Obj::DeadWorker);
						_v.workerFollowing = 0;
						if (_v.currentRoom != Obj::Field304)
							_w.move(Obj::DeadWorker, Obj::Field304, 0);
						_v.workerHoldsSnake = 0;
					} else {
						printChar(11);
						_stage.playSound(2523, 1, 0);
						showWindow(msg(22, 19));
						gameOver();
					}
				}
			}
			return 1;
		case Verb::CastIdentify:
			print(msg(22, 15));
			return 1;
		case Verb::CastHeat:
			print(msg(22, 13));
			return 1;
		case Verb::CastCold:
			print(msg(22, 14));
			return 1;
		case Verb::CastSwap:
			if (!_v.workerHoldsSnake)
				print(msg(22, 8));
			else {
				_stage.playSound(2523, 1, 0);
				print(msg(22, 7));
				_stage.waitForInput(0);
				gameOver();
			}
			return 1;
		case Verb::CastPossession:
			print(msg(22, 11));
			return 1;
		case Verb::CastHunger:
			print(msg(22, 10));
			return 1;
		case Verb::CastResurrection:
			print(msg(22, 12));
			return 1;
		case Verb::Smell:
			print(msg(22, 6));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_299 0x3FD7D: 306:bucket
int Logic::object299(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Rocks315)
				return 0;
			if (!_w.hasAttr(Obj::Bucket, kAttrOwn)) {
				if (_dobj < Obj::RuneBone348) {
					if (_dobj == Obj::Paper)
						print(msg(22, 30), name(kThe | kCapital | kVerb, Obj::Paper, text(0x812E7 /* fall */)));
					else
						print(msg(22, 31), name(kThe, _dobj), name(kObject, _dobj));
				} else if (_dobj <= Obj::RuneBone351)
					print(msg(22, 30), name(kThe | kCapital | kVerb, _dobj, text(0x812E7 /* fall */)));
				else if (_dobj == Obj::Stone)
					print(msg(22, 30), name(kThe | kCapital | kVerb, Obj::Stone, text(0x812E7 /* fall */)));
				else
					print(msg(22, 31), name(kThe, _dobj), name(kObject, _dobj));
			} else
				print(msg(22, 29));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::Bucket, Obj::DeadWorker)) {
				if (!_w.hasAttr(Obj::Hook, kAttrOwn))
					return 0;
				if (!_w.hasAttr(Obj::Bucket, kAttrOwn)) {
					_w.clearAttr(Obj::Hook, kAttrOwn);
					take(Obj::Bucket);
					_v.bucketOnHook = 0;
					print(msg(22, 39));
				} else if (!_v.clockRunning)
					print(msg(22, 38));
				else
					print(msg(22, 37));
				return 1;
			}
			_x.fieldLoaded = 0;
			print(msg(22, 35));
			if (_w.isIn(Obj::DeadWorker, Obj::Field304)) {
				if (!inParty(Obj::DeadWorker))
					print(msg(22, 36));
			}
			take(Obj::Bucket);
			setDialogFlag(32870, 4, false);
			return 1;
		case Verb::Put:
			if (_iobj == Obj::Hook) {
				_w.move(Obj::Bucket, Obj::None, 0);
				_w.setAttr(Obj::Hook, kAttrOwn);
				_v.bucketOnHook = 1;
				print(msg(22, 32));
				if (_v.currentRoom == Obj::ClockTower293) {
					if (!_w.hasAttr(Obj::Bucket, kAttrOwn))
						print(msg(22, 34));
					else {
						_v.clockRunning = 1;
						if (!_v.clockBeforeMark)
							setEvent(19, 10);
						else
							setEvent(19, 1);
						print(msg(22, 33));
					}
				}
				return 1;
			}
			return 0;
		case Verb::LookAt:
			if (!_w.hasAttr(Obj::Bucket, kAttrOwn))
				print(msg(22, 40), 0);
			else
				print(msg(22, 40), msg(22, 41));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_300 0x4004F: 307:fields
int Logic::object300(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_v.currentRoom == Obj::Field304)
				print(msg(22, 42), name(kThe, _dobj), name(kSubject | kVerb, _dobj, text(0x81146 /* do */)));
			else
				print(msg(22, 43), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (_v.currentRoom == Obj::Field304)
				print(msg(22, 44));
			else
				print(msg(22, 45));
			return 1;
		case Verb::LookAt:
			if (_v.currentRoom == Obj::Field304)
				print(msg(22, 48));
			else
				print(msg(22, 49));
			return 1;
		case Verb::Smell:
			if (_v.currentRoom == Obj::Field304)
				print(msg(22, 46));
			else
				print(msg(22, 47));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_301 0x40151: 308:city
int Logic::object301(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(22, 50), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(22, 51));
			return 1;
		case Verb::LookAt:
			print(msg(22, 53));
			return 1;
		case Verb::GoTo:
			if (_v.currentRoom == Obj::Field304)
				goDirection(3);
			else
				print(msg(22, 52));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_302 0x401F9: 309:lava river
int Logic::object302(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_w.hasAttr(Obj::LavaRiver, kAttrOwn)) {
				print(msg(22, 54));
				_w.setAttr(Obj::LavaRiver, kAttrOwn);
			} else {
				print(msg(22, 55), name(kThe, _dobj), name(kSubject | kVerb, _dobj, text(0x81598 /* sink */)), name(kSubject | kVerb, _dobj,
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
			print(msg(22, 56));
			return 1;
		case Verb::LookAt:
			print(msg(22, 57));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_303 0x402F6: 310:dried pond
int Logic::object303(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(22, 58), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(22, 59));
			return 1;
		case Verb::LookAt:
			print(msg(22, 60));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_304 0x40397: 311:cave
int Logic::object304(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(22, 61));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(22, 63));
			return 1;
		case Verb::Enter:
			if (_v.currentRoom == Obj::Field304)
				goDirection(1);
			else
				print(msg(22, 62));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_305 0x40572: 312:Cave
int Logic::object305(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(22, 65), !_v.caveDoorOpen ? msg(22, 67) : msg(22, 66));
		if (!_v.workerHoldsSnake) {
			if (_w.isIn(Obj::Snake, Obj::Cave312))
				print(msg(22, 69));
		} else
			print(msg(22, 68));
		break;
	case Phase::Entered:
	case Phase::ShowRoom:
		if (_v.nannyFollowing && inParty(Obj::DeadNanny)) {
			_w.move(Obj::DeadNanny, _v.currentRoom, 0);
			leaveParty(Obj::DeadNanny);
		}
		if (_v.workerFollowing) {
			if (inParty(Obj::DeadWorker)) {
				_w.move(Obj::DeadWorker, _v.currentRoom, 0);
				leaveParty(Obj::DeadWorker);
			}
		}
		setDialogFlag(32870, 5, true);
		setDialogFlag(32872, 6, true);
		break;
	case Phase::Described:
		_stage.playSound(2523, 1, 0);
		if (_v.workerFollowing && _w.isInside(Obj::DeadNanny, _v.currentRoom) && _v.nannyReading && _v.rhymePage == 5 && !_v.workerHoldsSnake) {
			printChar(11);
			showWindow(msg(22, 64));
			_stage.stopAnimations();
			_stage.unloadPictures();
			_x.caveLoaded = 0;
			_v.workerHoldsSnake = 1;
			if (!_v.scoredSnakeRhyme) {
				_v.scoredSnakeRhyme = 1;
				addScore(20, false, false);
			}
			removeEvent(22);
			_v.workerForgetting = 0;
			_v.workerFollowing = 0;
		}
		break;
	case Phase::Leaving:
		if (_w.isIn(Obj::DeadNanny, _v.currentRoom) && _v.nannyFollowing) {
			joinParty(Obj::DeadNanny);
			_w.move(Obj::DeadNanny, Obj::None, 0);
		}
		if (_w.isIn(Obj::DeadWorker, _v.currentRoom) && _v.workerFollowing) {
			joinParty(Obj::DeadWorker);
			_w.move(Obj::DeadWorker, Obj::None, 0);
		}
		setDialogFlag(32870, 5, false);
		setDialogFlag(32872, 6, false);
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.caveLoaded = 0;
		break;
	case Phase::DrawRoom:
		if (_x.caveLoaded == 0 && snakeFree()) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			_stage.loadAnimation(pic(56, 180), 13, 0, 0);
			_x.caveLoaded = 1;
		}
		return _stage.drawOverlays(0x9597F, 8);
	case Phase::Redrawn:
		_stage.hideOverlays(0x959DF, 11);
		break;
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.caveLoaded = 0;
		break;
	}
	return 0;
}

// objh_308 0x4089F: 315:rocks
int Logic::object308(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Stone) {
				print(msg(22, 70));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj == Obj::Bucket) {
				print(msg(22, 71));
				_w.move(Obj::Rocks315, Obj::None, 0);
				_w.setIcon(Obj::Bucket, pic(1, 69));
				_w.setAttr(Obj::Bucket, kAttrOwn);
				if (_w.hasAttr(Obj::Hook, kAttrOwn) && _v.currentRoom == Obj::ClockTower293) {
					print(msg(22, 72));
					_v.clockRunning = 1;
					if (!_v.clockBeforeMark)
						setEvent(19, 10);
					else
						setEvent(19, 1);
				}
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(!_w.isIn(Obj::Rocks315, kPlayer) ? msg(22, 74) : msg(22, 73));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_306 0x409D2: 313:wall
int Logic::object306(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_v.workerHoldsSnake)
				print(msg(22, 75));
			else if (!_v.caveDoorOpen)
				print(msg(22, 77), name(kThe | kCapital | kVerb, _dobj, text(0x81280 /* slide */)));
			else
				print(msg(22, 76), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.workerHoldsSnake)
				print(msg(22, 75));
			else if (!_v.caveDoorOpen)
				print(msg(22, 79));
			else
				print(msg(22, 78));
			return 1;
		case Verb::LookAt:
			print(msg(22, 83), !_v.caveDoorOpen ? msg(22, 85) : msg(22, 84));
			return 1;
		case Verb::CastIdentify:
			print(msg(22, 82));
			return 1;
		case Verb::CastHeat:
			print(msg(22, 80));
			return 1;
		case Verb::CastCold:
			print(msg(22, 81));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_307 0x40B0B: 314:snake
int Logic::object307(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::Bucket) {
				_stage.playSound(2523, 1, 0);
				print(msg(22, 87));
			} else
				print(msg(22, 88), name(kThe, _dobj));
			return 1;
		case Verb::Give:
			print(msg(22, 86), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Pet:
			_stage.playSound(2523, 1, 0);
			print(msg(22, 90));
			_stage.waitForInput(0);
			gameOver();
			return 1;
		case Verb::LookAt:
			print(!_v.workerHoldsSnake ? msg(22, 101) : msg(22, 100));
			return 1;
		case Verb::CastHeat:
			_stage.playSound(2523, 1, 0);
			print(msg(22, 92));
			return 1;
		case Verb::CastCold:
			_stage.playSound(2523, 1, 0);
			print(msg(22, 93));
			return 1;
		case Verb::CastPossession:
			print(msg(22, 94), !_v.workerHoldsSnake ? msg(22, 96) : msg(22, 95));
			if (!_v.workerHoldsSnake) {
				_stage.waitForInput(0);
				gameOver();
			}
			return 1;
		case Verb::CastHunger:
			print(msg(22, 91));
			return 1;
		case Verb::Smell:
			_stage.playSound(2523, 1, 0);
			print(msg(22, 89));
			return 1;
		case Verb::Cut:
		case Verb::Attack:
			_stage.playSound(2523, 1, 0);
			if (!_v.workerHoldsSnake) {
				if (!_v.playingAsDog)
					print(msg(22, 98));
				else
					print(msg(22, 99));
			} else
				print(msg(22, 97));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_309 0x40D4B: 316:Dwarf Lair
int Logic::object309(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(22, 102));
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x95A63, 1);
	case Phase::Redrawn:
		_stage.hideOverlays(0x95A6F, 1);
		break;
	}
	return 0;
}

// objh_310 0x40DA4: 317:dead dwarf
int Logic::object310(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
		case Verb::Give:
			print(msg(22, 103), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(22, 105));
			return 1;
		case Verb::LookAt:
			print(msg(22, 113));
			return 1;
		case Verb::TalkTo:
			if (!_w.isIn(Obj::Robe, kPlayer, 1)) {
				if (!_v.deadDwarfFollowing) {
					if (!_w.hasAttr(Obj::DwarfLair, kAttrOwn)) {
						_w.setAttr(Obj::DwarfLair, kAttrOwn);
						converse(840, pic(85, 76));
					} else
						converse(841, pic(85, 76));
				} else {
					showWindow(msg(22, 114));
					converse(851, pic(85, 76));
				}
			} else if (!_v.deadDwarfFollowing) {
				converse(842, pic(85, 76));
				if (_v.deadDwarfFollowing) {
					joinParty(Obj::DeadDwarf);
					_w.move(Obj::DeadDwarf, Obj::None, 0);
					if (!_v.scoredDeadDwarfJoined) {
						addScore(10, false, false);
						_v.scoredDeadDwarfJoined = 1;
					}
				}
			} else
				converse(851, pic(85, 76));
			return 1;
		case Verb::CastIdentify:
			print(msg(22, 15));
			return 1;
		case Verb::CastHeat:
			print(msg(22, 106));
			return 1;
		case Verb::CastCold:
			print(msg(22, 107));
			return 1;
		case Verb::CastSwap:
			if (!_v.deadDwarfFollowing)
				print(msg(22, 109));
			else
				print(msg(22, 108));
			return 1;
		case Verb::CastPossession:
			print(msg(22, 110));
			return 1;
		case Verb::CastHunger:
			print(msg(22, 111));
			return 1;
		case Verb::CastResurrection:
			print(msg(22, 112));
			return 1;
		case Verb::Smell:
			print(msg(22, 104));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_28 0x40FE1: 312:Cave n
int Logic::exit28(bool going) {
	if (!going)
		return Obj::DwarfLair;
	if (!_v.workerHoldsSnake) {
		_stage.playSound(2523, 1, 0);
		print(msg(22, 115));
		return Obj::None;
	}
	if (!_s.eventPending(21)) {
		if (!_v.caveDoorOpen) {
			if (!_v.playingAsDog) {
				showWindow(msg(22, 118));
				showWindow(msg(22, 119));
				if (_stage.boardPuzzle() == 0)
					return Obj::None;
				_v.caveDoorOpen = 1;
				_stage.redraw(64);
				showWindow(msg(22, 120));
				return Obj::DwarfLair;
			}
			print(msg(22, 117));
			return Obj::None;
		}
		return Obj::DwarfLair;
	}
	showWindow(msg(22, 116));
	_v.workerForgetting = 0;
	removeEvent(21);
	_w.move(Obj::DeadWorker, Obj::Field304, 0);
	_v.workerHoldsSnake = 0;
	return Obj::None;
}

// event_21 0x410EB: timed event 21
int Logic::event21() {
	if (_v.currentRoom == Obj::Cave312)
		print(msg(22, 121));
	else if (_v.currentRoom == Obj::Field304)
		print(msg(22, 122));
	if (_v.workerFollowing)
		leaveParty(Obj::DeadWorker);
	_v.workerHoldsSnake = 0;
	_v.workerFollowing = 0;
	_w.move(Obj::DeadWorker, Obj::Field304, 0);
	_v.workerForgetting = 0;
	return 1;
}

// event_22 0x41158: timed event 22
int Logic::event22() {
	if (!_v.workerForgetting && !_v.playingAsDog) {
		print(msg(22, 125));
		_v.workerForgetting = 1;
		setEvent(22, 1);
	} else {
		_v.workerForgetting = 0;
		leaveParty(Obj::DeadWorker);
		_v.workerFollowing = 0;
		if (_v.currentRoom == Obj::Field304)
			print(msg(22, 123), msg(22, 124));
		else
			print(msg(22, 123), text(0x80999 /* wanders off */));
		_w.move(Obj::DeadWorker, Obj::Field304, 0);
	}
	return 1;
}

} // namespace DGate
