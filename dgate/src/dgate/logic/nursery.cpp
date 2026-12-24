#include "dgate/logic/logic.h"

namespace DGate {

// objh_312 0x3D9C7: 319:Foyer
int Logic::object312(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(23, 0));
		if (_v.butlerPrintsNew) {
			_v.butlerPrintsNew = 0;
			if (!_s.eventPending(20))
				print(msg(23, 1));
		}
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x9507B, 3);
	case Phase::Redrawn:
		_stage.hideOverlays(0x9509F, 7);
		break;
	}
	return 0;
}

// objh_313 0x3DA51: 320:dead butler
int Logic::object313(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj == Obj::TeaSet)
				return 0;
			speak(1226);
			print(msg(23, 2));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(23, 4));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::TeaSet, Obj::DeadButler))
				print(msg(23, 12), 0);
			else
				print(msg(23, 12), msg(23, 13));
			return 1;
		case Verb::TalkTo:
			if (_v.currentRoom == Obj::Study)
				converse(661, pic(84, 210));
			else
				converse(660, pic(84, 210));
			return 1;
		case Verb::CastIdentify:
			print(msg(23, 11));
			return 1;
		case Verb::CastHeat:
			print(msg(23, 5));
			_v.butlerHeated = 1;
			return 1;
		case Verb::CastCold:
			print(msg(23, 6));
			return 1;
		case Verb::CastPossession:
			print(msg(23, 7));
			return 1;
		case Verb::CastHunger:
			if (!_v.butlerHeated) {
				speak(1228);
				print(msg(23, 9));
			} else {
				speak(1227);
				print(msg(23, 8));
			}
			return 1;
		case Verb::CastResurrection:
			print(msg(23, 10));
			return 1;
		case Verb::Smell:
			print(msg(23, 3));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_314 0x3DC06: 321:silver key
int Logic::object314(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(23, 14), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_v.playingAsDog)
				print(msg(23, 19));
			else
				print(msg(23, 18));
			return 1;
		case Verb::Put:
			print(msg(23, 17));
			return 1;
		case Verb::LookAt:
			print(msg(23, 20));
			return 1;
		case Verb::CastHeat:
			print(msg(23, 15));
			return 1;
		case Verb::CastCold:
			print(msg(23, 16));
			return 1;
		case Verb::Cut:
			return run(Verb::Cut, Obj::Shear104, Obj::Chain);
		default:
			return 0;
		}
	}
	return 0;
}

// objh_315 0x3DCF3: 322:chain
int Logic::object315(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(23, 14), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(23, 22));
			return 1;
		case Verb::LookAt:
			print(msg(23, 25));
			return 1;
		case Verb::CastHeat:
			print(msg(23, 23));
			return 1;
		case Verb::CastCold:
			print(msg(23, 24));
			return 1;
		case Verb::Cut:
			print(msg(23, 21));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_316 0x3DDAE: 323:doors
int Logic::object316(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(23, 26), name(kThe | kCapital | kVerb, _dobj, text(0x81280 /* slide */)), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(23, 27));
			return 1;
		case Verb::LookAt:
			print(msg(23, 32));
			return 1;
		case Verb::Open:
			if (!_s.eventPending(20)) {
				if (!_v.studyUnlocked)
					print(msg(23, 29));
				else
					goDirection(3);
			} else
				print(msg(23, 28));
			return 1;
		case Verb::Close:
			if (!_s.eventPending(20))
				print(msg(23, 30));
			else
				print(msg(23, 31));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_317 0x3DE9C: 324:lock
int Logic::object317(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			return run(Verb::Unlock, Obj::Lock324, _dobj);
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
		case Verb::Open:
		case Verb::Close:
			print(msg(23, 33));
			return 1;
		case Verb::LookAt:
			print(msg(23, 38));
			return 1;
		case Verb::Unlock:
			if (!_s.eventPending(20) && !_v.studyUnlocked) {
				if (_iobj == Obj::SilverKey)
					print(msg(23, 35));
				else if (!_w.hasAttr(Obj::Lock324, kAttrOwn)) {
					print(msg(23, 36), name(kThe, _iobj));
					_w.setAttr(Obj::Lock324, kAttrOwn);
				} else
					print(msg(23, 37));
			} else
				print(msg(23, 34));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_325 0x3DFC2: 332:Study
int Logic::object325(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		print(msg(23, 40));
		break;
	case Phase::Described:
		if (!_v.scoredStudyEntered) {
			_v.scoredStudyEntered = 1;
			addScore(20, true, false);
		}
		break;
	case Phase::Leaving:
		print(msg(23, 39));
		_v.studyUnlocked = 1;
		break;
	case Phase::DrawRoom:
		return _stage.drawOverlays(0x950F3, 2);
	case Phase::Redrawn:
		_stage.hideOverlays(0x9510B, 6);
		break;
	}
	return 0;
}

// objh_326 0x3E07E: 333:bookstand
int Logic::object326(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_w.isIn(Obj::Book335, Obj::Bookstand)) {
				if (_dobj == Obj::Book335) {
					print(msg(23, 42));
					_w.move(Obj::Book335, Obj::Bookstand, 1);
				} else if (_dobj != Obj::Journal169 && _dobj != Obj::Book109 && _dobj != Obj::Handbook147 && _dobj != Obj::SpellBook355
						&& _dobj != Obj::ChildrensBook)
					print(msg(23, 44), name(kThe, _dobj), name(kName, _dobj), name(kSubject, _dobj), name(kVerb, _dobj, text(0x812E7 /* fall */)),
							name(kObject, _dobj));
				else
					print(msg(23, 43));
			} else
				print(msg(23, 41), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(23, 45));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::Book335, Obj::Bookstand))
				print(msg(23, 46), 0);
			else
				print(msg(23, 46), msg(23, 47));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_327 0x3E221: 334:desk
int Logic::object327(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(23, 48), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(23, 50));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::Book335, Obj::Desk334))
				print(msg(23, 52), 0);
			else
				print(msg(23, 52), msg(23, 53));
			return 1;
		case Verb::CastHeat:
			print(msg(23, 51));
			return 1;
		case Verb::Search:
			print(msg(23, 49));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_328 0x3E2D7: 335:book, 336:book
int Logic::object328(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Put:
			if (_iobj == Obj::Bookstand) {
				print(msg(23, 54));
				_w.move(Obj::Book335, Obj::Bookstand, 1);
				return 1;
			}
			return 0;
		case Verb::LookAt:
			print(msg(23, 55));
			return 1;
		case Verb::Open:
		case Verb::Read:
			if (!_w.isIn(_dobj, kPlayer))
				print(msg(23, 57), name(kThe, _dobj));
			else {
				if (!_w.hasAttr(Obj::Book335, kAttrOwn))
					_x.bookFlag = 0;
				_stage.readBook(7, -1);
				_w.setAttr(Obj::PalaceLanding, kAttrLanding);
				if (!_w.hasAttr(Obj::Book335, kAttrOwn)) {
					_stage.choosePlace(3, 2, 6);
					_w.setAttr(Obj::Book335, kAttrOwn);
				}
				if (!_v.possessionLearned && spellPage(7, 14) > 0) {
					_v.possessionLearned = 1;
					learnSpell(Verb::CastPossession);
					if (!_v.wardLearned && spellPage(7, 12) > 0) {
						_v.wardLearned = 1;
						learnSpell(Verb::CastWard);
						print(msg(23, 59));
						addScore(10, true, false);
					} else {
						print(msg(23, 58));
						addScore(5, true, false);
					}
				} else if (!_v.wardLearned && spellPage(7, 12) > 0) {
					_v.wardLearned = 1;
					learnSpell(Verb::CastWard);
					print(msg(23, 58));
					addScore(5, true, false);
				}
				print(msg(23, 60));
			}
			return 1;
		case Verb::Close:
			print(msg(23, 56));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_329 0x3E4C4: 337:window
int Logic::object329(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
		case Verb::ThrowAt:
			print(msg(23, 61), name(kThe, _dobj), name(kThe, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::LookAt:
			print(msg(23, 64));
			return 1;
		case Verb::Open:
			print(msg(23, 62));
			return 1;
		case Verb::Close:
			print(msg(23, 63));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_318 0x3E704: 325:Nursery
int Logic::object318(int phase) {
	switch (phase) {
	case Phase::Look:
	case Phase::FirstVisit:
	case Phase::Visit:
	case Phase::VisitVerbose:
		if (!_w.isIn(Obj::DeadNanny, Obj::Chair328))
			print(msg(23, 65), 0);
		else
			print(msg(23, 65), msg(23, 66));
		break;
	case Phase::Leaving:
	case Phase::HideRoom:
		_stage.stopAnimations();
		_stage.unloadPictures();
		_x.nurseryLoaded = 0;
		_stage.stopSound(2559);
		break;
	case Phase::DrawRoom:
		if (!_x.nurseryLoaded && _w.isIn(Obj::ChildrensBook, Obj::DeadNanny) && (_w.isIn(Obj::DeadNanny, Obj::Chair328) || _w.isIn(Obj::DeadNanny,
				Obj::Nursery))) {
			_stage.stopAnimations();
			_stage.unloadPictures();
			_stage.selectPictureWindow(1);
			_stage.setAnimationCallback(_stage.loadAnimation(pic(57, 0), 16, 0, 0), 0x3E6E9);
			_x.nurseryLoaded = 1;
		}
		return _stage.drawOverlays(0x9516F, 3);
	case Phase::Redrawn:
		_stage.hideOverlays(0x95193, 5);
		break;
	}
	return 0;
}

// objh_319 0x3E839: 326:dead nanny
int Logic::object319(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Give:
			if (_dobj == Obj::ChildrensBook)
				return 0;
			if (!_v.nannyReading)
				print(msg(23, 68), name(kThe, _dobj), name(kObject, _dobj));
			else
				print(msg(23, 67), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(23, 70));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::DeadNanny, Obj::Chair328))
				print(msg(23, 82), text(0x81545));
			else
				print(msg(23, 82), msg(23, 83));
			if (!_v.nannyReading)
				print(!_w.isIn(Obj::DeadNanny, Obj::Chair328) ? msg(23, 86) : msg(23, 85));
			else
				print(msg(23, 84));
			print(msg(23, 87));
			return 1;
		case Verb::TalkTo: {
			if (!_v.nannyReading) {
				if (_v.currentRoom == Obj::Nursery)
					converse(652, pic(85, 39));
				else
					converse(652, pic(85, 0));
				if (!_v.nannyAskedToFollow) {
					if (!_v.nannyOfferedBook) {
						if (_v.nannyToldToStay) {
							_v.nannyToldToStay = _v.nannyAskedToFollow;
							setDialogFlag(32872, 3, true);
							setDialogFlag(32872, 4, false);
							_v.nannyFollowing = 0;
							_w.move(Obj::DeadNanny, _v.currentRoom, 0);
						}
						return 1;
					}
					_v.nannyOfferedBook = _v.nannyAskedToFollow;
					const int done = run(Verb::Give, Obj::ChildrensBook, Obj::DeadNanny);
					return done;
				}
				_v.nannyAskedToFollow = 0;
				_v.nannyFollowing = 1;
				if (_v.currentRoom == Obj::Nursery) {
					_stage.stopAnimations();
					_stage.unloadPictures();
					_x.nurseryLoaded = 0;
					_stage.stopSound(2559);
					if (!_w.isIn(Obj::DeadNanny, Obj::Nursery)) {
						joinParty(Obj::DeadNanny);
						if (_v.currentRoom != Obj::Cave312)
							_w.move(Obj::DeadNanny, Obj::None, 0);
					} else
						_w.move(Obj::DeadNanny, Obj::None, 0);
				} else {
					if (!_w.isIn(Obj::DeadNanny, _v.currentRoom))
						joinParty(Obj::DeadNanny);
					if (_v.currentRoom != Obj::Cave312)
						_w.move(Obj::DeadNanny, Obj::None, 0);
				}
				setDialogFlag(32872, 3, false);
				setDialogFlag(32872, 4, true);
				return 1;
			}
			if (_v.currentRoom == Obj::Nursery)
				converse(648, pic(85, 39));
			else
				converse(648, pic(85, 0));
			if (!_v.nannyBookDemanded)
				return 1;
			_v.nannyBookDemanded = 0;
			const int done = run(Verb::Take, Obj::ChildrensBook, Obj::None);
			return done;
		}
		case Verb::Listen:
			if (!_v.nannyReading)
				print(msg(23, 81));
			else
				print(msg(23, 80), text(kRhymeTitles[_v.rhymePage]));
			return 1;
		case Verb::CastIdentify:
			print(msg(23, 11));
			return 1;
		case Verb::CastHeat:
			print(msg(23, 71));
			return 1;
		case Verb::CastCold:
			print(msg(23, 72));
			return 1;
		case Verb::CastSwap:
			if (!_w.isIn(Obj::DeadNanny, Obj::Chair328))
				print(msg(23, 74), !_v.nannyReading ? msg(23, 76) : msg(23, 75));
			else
				print(msg(23, 73));
			return 1;
		case Verb::CastPossession:
			print(msg(23, 77));
			return 1;
		case Verb::CastHunger:
			print(msg(23, 78));
			return 1;
		case Verb::CastResurrection:
			print(msg(23, 79));
			return 1;
		case Verb::Smell:
			print(msg(23, 69));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_320 0x3EC3E: 327:children's book
int Logic::object320(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::DeadNanny, Obj::Chair328))
				print(msg(23, 99), text(0x8156B /* stands */));
			else
				print(msg(23, 99), text(0x81566 /* sits */));
			_stage.stopSound(2559);
			_stage.stopAnimations();
			_stage.unloadPictures();
			_x.nurseryLoaded = 0;
			_v.nannyReading = 0;
			take(Obj::ChildrensBook);
			if (_v.currentRoom == Obj::Cave312 && _v.workerHoldsSnake) {
				if (!_v.deadDwarfFollowing) {
					print(msg(23, 101));
					setEvent(21, 1);
				} else {
					printChar(11);
					showWindow(msg(23, 100));
					gameOver();
				}
			}
			return 1;
		case Verb::LookAt:
			print(msg(23, 98), text(kRhymeTitles[_v.rhymePage]));
			return 1;
		case Verb::Open:
		case Verb::Read:
			if (!_w.isIn(_dobj, kPlayer))
				print(msg(23, 57), name(kThe, _dobj));
			else {
				const int result = _stage.readBook(5, _v.rhymePage - 1);
				_v.rhymePage = result + 1;
				print(msg(23, 104), text(kRhymeTitles[result + 1]));
			}
			return 1;
		case Verb::Close:
			if (!_w.isIn(_dobj, kPlayer))
				print(msg(23, 102), name(kThe, _dobj));
			else
				print(msg(23, 103));
			return 1;
		case Verb::Give:
			if (_iobj == Obj::DeadNanny) {
				print(msg(23, 88));
				if (!_v.nannyFollowing) {
					if (_v.currentRoom == Obj::Nursery && !_w.isIn(Obj::DeadNanny, Obj::Chair328)) {
						print(msg(23, 91));
						print(msg(23, 92), text(kRhymeTitles[_v.rhymePage]));
						_w.move(Obj::DeadNanny, Obj::Chair328, 1);
						if (inParty(Obj::DeadNanny))
							leaveParty(Obj::DeadNanny);
					} else {
						print(text(0x81555 /* She */));
						print(msg(23, 92), text(kRhymeTitles[_v.rhymePage]));
					}
				} else {
					print(msg(23, 89));
					if (_v.currentRoom == Obj::Nursery)
						print(msg(23, 90));
					print(msg(23, 92), text(kRhymeTitles[_v.rhymePage]));
					setDialogFlag(32872, 3, true);
					setDialogFlag(32872, 4, false);
					_v.nannyFollowing = 0;
					if (_v.currentRoom == Obj::Nursery) {
						_w.move(Obj::DeadNanny, Obj::Chair328, 1);
						leaveParty(Obj::DeadNanny);
					} else
						_w.move(Obj::DeadNanny, _v.currentRoom, 0);
				}
				_w.move(Obj::ChildrensBook, Obj::DeadNanny, 0);
				_v.nannyReading = 1;
				_stage.onSoundEnd(0x3E58F);
				if (!_v.workerFollowing) {
					if (_w.isIn(Obj::DeadWorker, _v.currentRoom) && _v.currentRoom == Obj::Cave312 && _v.rhymePage == 5) {
						if (!_v.workerHoldsSnake) {
							printChar(11);
							showWindow(msg(23, 94));
							if (!_v.scoredSnakeRhyme) {
								_v.scoredSnakeRhyme = 1;
								addScore(20, false, false);
							}
							_stage.stopAnimations();
							_stage.unloadPictures();
							_v.workerHoldsSnake = 1;
							_x.caveLoaded = 0;
							_w.move(Obj::DeadWorker, Obj::Cave312, 0);
							_v.workerForgetting = 0;
							leaveParty(Obj::DeadWorker);
							_v.workerFollowing = 0;
							removeEvent(22);
						} else {
							print(msg(23, 93));
							removeEvent(21);
							if (!_v.scoredSnakeRhyme) {
								_v.scoredSnakeRhyme = 1;
								addScore(20, true, false);
							}
						}
					}
				} else if (_v.currentRoom == Obj::Cave312) {
					if (_v.rhymePage == 5) {
						if (!_v.workerHoldsSnake) {
							printChar(11);
							showWindow(msg(23, 94));
							if (!_v.scoredSnakeRhyme) {
								_v.scoredSnakeRhyme = 1;
								addScore(20, false, false);
							}
							_stage.stopAnimations();
							_stage.unloadPictures();
							_v.workerHoldsSnake = 1;
							_x.caveLoaded = 0;
							_w.move(Obj::DeadWorker, Obj::Cave312, 0);
							_v.workerForgetting = 0;
							leaveParty(Obj::DeadWorker);
							_v.workerFollowing = 0;
							removeEvent(22);
						} else {
							print(msg(23, 93));
							removeEvent(21);
							if (!_v.scoredSnakeRhyme) {
								_v.scoredSnakeRhyme = 1;
								addScore(20, true, false);
							}
						}
					} else {
						print(msg(23, 95), 0, text(0x80999 /* wanders off */));
						removeEvent(22);
						_v.workerForgetting = 0;
						leaveParty(Obj::DeadWorker);
						_v.workerFollowing = 0;
						if (_v.currentRoom != Obj::Field304)
							_w.move(Obj::DeadWorker, Obj::Field304, 0);
					}
				} else {
					if (_v.currentRoom == Obj::Field304) {
						if (_v.rhymePage == 5)
							print(msg(23, 95), msg(23, 96), msg(23, 97));
						else
							print(msg(23, 95), 0, msg(23, 97));
					} else if (_v.rhymePage == 5)
						print(msg(23, 95), msg(23, 96), text(0x80999 /* wanders off */));
					else
						print(msg(23, 95), 0, text(0x80999 /* wanders off */));
					removeEvent(22);
					_v.workerForgetting = 0;
					leaveParty(Obj::DeadWorker);
					_v.workerFollowing = 0;
					if (_v.currentRoom != Obj::Field304)
						_w.move(Obj::DeadWorker, Obj::Field304, 0);
				}
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_322 0x3F146: 329:table
int Logic::object322(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (_dobj == Obj::TeaSet) {
				print(msg(23, 105));
				_w.move(Obj::TeaSet, Obj::Table329, 1);
			} else if (!_w.isIn(Obj::TeaSet, Obj::Table329))
				print(msg(23, 107), name(kA, _dobj), name(kThe, _dobj));
			else
				print(msg(23, 106), name(kThe, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(23, 108));
			return 1;
		case Verb::LookAt:
			print(msg(23, 109));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_321 0x3F247: 328:chair
int Logic::object321(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			if (!_w.isIn(Obj::DeadNanny, Obj::Chair328))
				print(msg(23, 111), name(kThe, _dobj), name(kThe, _dobj));
			else
				print(msg(23, 110), name(kThe | kCapital, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(23, 108));
			return 1;
		case Verb::LookAt:
			if (!_w.isIn(Obj::DeadNanny, Obj::Chair328))
				print(msg(23, 115), 0);
			else
				print(msg(23, 115), msg(23, 116));
			return 1;
		case Verb::SitOn:
			if (!_w.isIn(Obj::DeadNanny, Obj::Chair328))
				print(msg(23, 114));
			else
				print(msg(23, 113));
			return 1;
		case Verb::CastHeat:
			if (!_w.isIn(Obj::DeadNanny, Obj::Chair328))
				return 0;
			print(msg(23, 112));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_323 0x3F39C: 330:tea set
int Logic::object323(int phase) {
	switch (phase) {
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			if (!_w.isIn(Obj::TeaSet, Obj::DeadButler))
				return 0;
			print(msg(23, 117));
			return 1;
		case Verb::LookAt:
			print(msg(23, 120));
			return 1;
		case Verb::Give:
			if (_iobj == Obj::DeadButler) {
				if (!_w.isIn(Obj::TeaSet, Obj::DeadButler)) {
					print(msg(23, 119));
					_w.move(Obj::TeaSet, Obj::DeadButler, 0);
					setDialogFlag(32873, 0, true);
					setDialogFlag(32875, 2, false);
					addScore(10, true, false);
				} else
					print(msg(23, 118));
				return 1;
			}
			return 0;
		default:
			return 0;
		}
	}
	return 0;
}

// objh_324 0x3F48F: 331:crib
int Logic::object324(int phase) {
	switch (phase) {
	case Phase::Indirect:
		switch (_verb) {
		case Verb::Put:
			print(msg(23, 121), name(kThe, _dobj), name(kObject, _dobj), name(kObject, _dobj));
			return 1;
		default:
			return 0;
		}
	case Phase::Direct:
		switch (_verb) {
		case Verb::Take:
			print(msg(23, 108));
			return 1;
		case Verb::LookAt:
			print(msg(23, 122));
			return 1;
		default:
			return 0;
		}
	}
	return 0;
}

// exit_fn_29 0x3F530: 319:Foyer e
int Logic::exit29(bool going) {
	if (!going)
		return Obj::Study;
	if (!_s.eventPending(20)) {
		if (!_v.studyUnlocked) {
			if (!_v.playingAsDog)
				print(msg(23, 29));
			else
				print(msg(23, 123));
			return Obj::None;
		}
		if (!_v.playingAsDog)
			return Obj::Study;
		print(msg(23, 123));
		return Obj::None;
	}
	return Obj::Study;
}

// event_20 0x3F589: timed event 20
int Logic::event20() {
	_w.move(Obj::DeadButler, Obj::Foyer, 0);
	_v.studyUnlocked = 0;
	switch (_v.currentRoom) {
	case Obj::Foyer:
		print(msg(23, 125));
		break;
	case Obj::Study:
		print(msg(23, 124));
		break;
	}
	return 1;
}

} // namespace DGate
