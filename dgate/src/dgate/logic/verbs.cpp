#include "dgate/logic/logic.h"

namespace DGate {

// room_music_066 0x1A17B: chooses the music of room 66:Ship Deck, 87:Wizard Quarters, 71:Galley, 77:Storage Room
int Logic::roomMusic066() {
	_stage.playMusic(_v.figurinesDarkened && !_v.elvesDefeated ? 8 : 24, 0x1A17B);
	return 0;
}

// room_music_401 0x1A1AE: chooses the music of room 401:Outside City
int Logic::roomMusic401() {
	_stage.playMusic(_s.eventPending(30) || _s.eventPending(31) ? 23 : 38, 0x1A1AE);
	return 0;
}

// room_music_466 0x1A1EB: chooses the music of room 466:Your Ship, 201:Elf Landing, 202:Clearing, 208:Kitchen, 217:Ledge, 233:Campsite, 221:Maw, 251:Citadel Landing, 246:Outside Citadel, 253:Grove, 262:Clearing, 267:Forest, 268:Forest, 269:Forest, 274:Tytan's Lair, 244:Citadel
int Logic::roomMusic466() {
	static const int kTunes[][2] = {{466, 39}, {251, 1}, {246, 1}, {253, 35}, {262, 1}, {267, 1}, {268, 48}, {269, 48}, {274, 48}, {244, 43}, {201, 26},
			{202, 26}, {208, 45}, {217, 26}, {233, 26}, {221, 42}};
	int tune = 0;
	for (int i = 0; i < 16; i++) {
		if (kTunes[i][0] == _v.currentRoom)
			tune = kTunes[i][1];
	}
	if (_v.princessPlaying && (inParty(Obj::HumanPrincess) || _w.isInside(Obj::HumanPrincess, _v.currentRoom)) &&
			(_v.currentRoom != Obj::YourShip466 || _v.shipPlace == Obj::CitadelLanding || _v.shipPlace == Obj::ElfLanding))
		tune = 48;
	else if (_v.shipPlace == Obj::CitadelLanding && _v.currentRoom != Obj::Citadel244 && (_s.eventPending(16) || _s.eventPending(17)))
		tune = 8;
	_stage.playMusic(tune, 0x1A1EB);
	return 0;
}

// verbdef_17_unlisted 0x23ABC: default action of verb 17
int Logic::verbGo() {
	if (!_direction)
		print(msg(6, 0));
	else
		goDirection(_direction);
	return 1;
}

// verbdef_16_Wait 0x23AE6: default action of verb 16:Wait
int Logic::verbWait() {
	// Until the next thing happens, if it is one worth waiting for: {event, room or 0}
	static const int kWorth[][2] = {{1, 35}, {7, 182}, {13, 233}, {12, 233}, {11, 233}, {10, 208}, {16, 262}, {18, 262}, {23, 368}};
	int turns = 0;
	_turnLength = 0;
	for (int i = 0; i < 9; i++) {
		if (_s.eventPending(kWorth[i][0]) && (kWorth[i][1] == 0 || kWorth[i][1] == _v.currentRoom)) {
			turns = turnsLeft(kWorth[i][0]) + 1;
			break;
		}
	}
	print(text(0x81112 /* Time passes. */));
	advanceTime(true, turns ? turns : 5);
	return 1;
}

// verbdef_05_Close 0x23B6B: default action of verb 5:Close
int Logic::verbClose() {
	if (_dobj == kPlayer)
		print(msg(6, 1), text(0x805E5 /* yourself */));
	else if (!_w.hasAttr(_dobj, kAttrCanTalk)) {
		if (!_w.hasAttr(_dobj, kAttrCanOpen))
			print(msg(6, 2), name(kThe, _dobj));
		else if (!_w.hasAttr(_dobj, kAttrOpen))
			print(text(0x8112D /* %sn't open. */), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
		else {
			print(text(0x81139 /* You close%s. */), name(kThe, _dobj));
			_w.clearAttr(_dobj, kAttrOpen);
			if (_w.defaultVerb(_dobj) == 5)
				_w.setDefaultVerb(_dobj, Verb::Open);
		}
	} else
		print(msg(6, 1), name(kThe, _dobj));
	return 1;
}

// verbdef_10_Give 0x23CD4: default action of verb 10:Give
int Logic::verbGive() {
	if (_w.hasAttr(_iobj, kAttrCanTalk) && _w.hasAttr(_iobj, kAttrAnimate))
		print(msg(6, 4), name(kThe, _dobj), name(kThe, _iobj), name(kSubject | kVerb, _iobj, text(0x81146 /* do */)));
	else
		print(msg(6, 5), name(kThe | kCapital | kVerb, _iobj, text(0x81146 /* do */)), name(kThe | kPeriod, _dobj));
	return 1;
}

// verbdef_07_Look 0x23D93: default action of verb 7:Look
int Logic::verbLook() {
	callObject(_v.currentRoom, 8);
	return 1;
}

// verbdef_03_Look_at 0x23DAB: default action of verb 3:Look at, 3:Look at
int Logic::verbLookAt() {
	if (_dobj == _v.currentRoom)
		verbLook();
	else if (_dobj == Obj::None)
		verbLook();
	else if (_w.type(_dobj) == 5 && countContents(_dobj, 0) != 0) {
		print(text(0x81149 /* %s holding */), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
		listContents(_dobj, 0);
		printChar(46);
	} else if (!_w.hasAttr(_dobj, kAttrSurface)) {
		if (!_w.hasAttr(_dobj, kAttrContainer))
			print(msg(6, 10), name(kThe, _dobj));
		else if (!_w.hasAttr(_dobj, kAttrOpen)) {
			if (_w.hasAttr(_dobj, kAttrTransparent)) {
				print(text(0x81161 /* %s closed. */), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
				if (countContents(_dobj, 1) == 0) {
					if (!_w.isIn(kPlayer, _dobj))
						print(text(0x8116D /* %s empty. */), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
					else
						print(msg(6, 9), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
				} else {
					if (!_w.isIn(kPlayer, _dobj))
						printChar(87);
					else
						print(msg(6, 7));
					print(msg(6, 8), name(kThe, _dobj));
					listContents(_dobj, 1);
					printChar(46);
				}
			}
		} else if (countContents(_dobj, 1) == 0) {
			if (!_w.isIn(kPlayer, _dobj))
				print(text(0x8116D /* %s empty. */), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
			else
				print(msg(6, 9), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
		} else {
			if (!_w.isIn(kPlayer, _dobj))
				printChar(87);
			else
				print(msg(6, 7));
			print(msg(6, 8), name(kThe, _dobj));
			listContents(_dobj, 1);
			printChar(46);
		}
	} else if (countContents(_dobj, 1) == 0)
		print(msg(6, 6), name(kThe, _dobj));
	else {
		print(text(0x81154), name(kThe, _dobj));
		listContents(_dobj, 1);
		printChar(46);
	}
	return 1;
}

// verbdef_04_Open 0x23FF9: default action of verb 4:Open
int Logic::verbOpen() {
	if (_w.type(_dobj) == 1) {
		if (_dobj == _v.currentRoom && !_w.hasAttr(_dobj, kAttrCannotOpen))
			print(msg(6, 11), name(kThe, _dobj));
		else
			print(text(0x81177 /* %sn't closed. */), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
	} else if (_w.type(_dobj) == 5)
		print(msg(6, 12));
	else if (!_w.hasAttr(_dobj, kAttrOpen)) {
		if (!_w.hasAttr(_dobj, kAttrCanOpen))
			print(msg(6, 14), name(kThe, _dobj));
		else {
			_w.setAttr(_dobj, kAttrOpen);
			_w.setAttr(_dobj, kAttrDone);
			print(text(0x81185 /* You open%s */), name(kThe, _dobj));
			if (_w.hasAttr(_dobj, kAttrContainer) && !_w.hasAttr(_dobj, kAttrTransparent) && countContents(_dobj, 1) != 0) {
				print(text(0x81190 /* and discover */));
				listContents(_dobj, 1);
				printChar(46);
				updateLight(true);
			} else
				printChar(46);
			if (_w.defaultVerb(_dobj) == 4)
				_w.setDefaultVerb(_dobj, Verb::Close);
		}
	} else
		print(msg(6, 13), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_02_Put 0x2441C: default action of verb 2:Put
int Logic::verbPut() {
	if (!_w.hasAttr(_iobj, kAttrContainer)) {
		if (!_w.hasAttr(_iobj, kAttrMassNoun)) {
			if (!_w.hasAttr(_dobj, kAttrPortable))
				print(msg(6, 18), name(kThe, _dobj), 111, name(kThe, _iobj));
			else if (_w.type(_iobj) == 1)
				print(msg(6, 19), name(kThe | kCapital, _iobj), name(kThe, _dobj));
			else if (_w.hasAttr(_iobj, kAttrSurface) && !_w.isInside(_dobj, kPlayer))
				print(msg(6, 21), name(kThe, _dobj));
			else
				print(msg(6, 20), name(kThe, _dobj), 111, name(kThe, _iobj));
		} else if (!_w.hasAttr(_dobj, kAttrPortable))
			print(msg(6, 18), name(kThe, _dobj), 105, name(kThe, _iobj));
		else if (_w.type(_iobj) == 1)
			print(msg(6, 19), name(kThe | kCapital, _iobj), name(kThe, _dobj));
		else if (_w.hasAttr(_iobj, kAttrSurface) && !_w.isInside(_dobj, kPlayer))
			print(msg(6, 21), name(kThe, _dobj));
		else
			print(msg(6, 20), name(kThe, _dobj), 105, name(kThe, _iobj));
	} else if (!_w.hasAttr(_dobj, kAttrPortable))
		print(msg(6, 18), name(kThe, _dobj), 105, name(kThe, _iobj));
	else if (_w.type(_iobj) == 1)
		print(msg(6, 19), name(kThe | kCapital, _iobj), name(kThe, _dobj));
	else if (!_w.hasAttr(_iobj, kAttrOpen))
		print(text(0x8112D /* %sn't open. */), name(kThe | kCapital | kVerb, _iobj, text(0x80652 /* are */)));
	else if (_w.hasAttr(_iobj, kAttrSurface) && !_w.isInside(_dobj, kPlayer))
		print(msg(6, 21), name(kThe, _dobj));
	else
		print(msg(6, 20), name(kThe, _dobj), 105, name(kThe, _iobj));
	return 1;
}

// verbdef_01_Take 0x247C3: default action of verb 1:Take
int Logic::verbTake() {
	if (_w.checkFit(_dobj, kPlayer, 0) == 1)
		print(msg(6, 29), name(kThe, _dobj));
	else if (_w.checkFit(_dobj, kPlayer, 0) == 2)
		print(msg(6, 31), name(kThe | kPeriod, _dobj));
	else if (!_w.hasAttr(_dobj, kAttrPortable)) {
		if (_w.type(_dobj) == 5)
			print(msg(6, 33), name(kThe | kCapital, _dobj));
		else
			print(msg(6, 34), name(kThe, _dobj));
	} else if (_w.location(_dobj) == kPlayer)
		print(msg(6, 32), name(kThe | kPeriod, _dobj));
	else {
		print(text(0x811A3 /* You take%s */), name(kThe, _dobj));
		if (_w.location(_dobj) != Obj::None && _w.location(_dobj) != _v.currentRoom)
			print(text(0x811AE /* from%s */), name(kThe, _w.location(_dobj)));
		printChar(46);
		_w.move(_dobj, kPlayer, 0);
		addScore(_w.points(_dobj), true, false);
		_w.setPoints(_dobj, 0);
		_w.setAttr(_dobj, kAttrDone);
	}
	return 1;
}

// verbdef_06_Talk_to 0x24969: default action of verb 6:Talk to
int Logic::verbTalkTo() {
	if (_w.type(_dobj) == 5)
		print(text(0x811BD /* %s you. */), name(kThe | kCapital | kVerb, _dobj, text(0x811B6 /* ignore */)));
	else
		print(msg(6, 35), name(kThe | kCapital | kVerb, _dobj, text(0x81146 /* do */)));
	return 1;
}

// verbdef_08_Climb 0x249BD: default action of verb 8:Climb
int Logic::verbClimb() {
	print(msg(5, 0), name(kThe, _dobj));
	return 1;
}

// verbdef_09_Enter 0x249E4: default action of verb 9:Enter, 86:Go thru
int Logic::verbEnter() {
	print(msg(5, 1), name(kThe, _dobj));
	return 1;
}

// verbdef_11_Go_to 0x249FF: default action of verb 11:Go to
int Logic::verbGoTo() {
	print(msg(5, 2), name(kThe, _dobj));
	return 1;
}

// verbdef_14_Read 0x24A2D: default action of verb 14:Read
int Logic::verbRead() {
	print(msg(5, 4), name(kThe | kPeriod, _dobj));
	return 1;
}

// verbdef_15_Remove 0x24A48: default action of verb 15:Remove
int Logic::verbRemove() {
	if (!_w.isIn(_dobj, kPlayer, 1))
		print(msg(5, 5), name(kThe, _dobj));
	else {
		print(text(0x811C8), name(kThe, _dobj));
		_w.move(_dobj, kPlayer, 0);
		if (_w.defaultVerb(_dobj) == 15)
			_w.setDefaultVerb(_dobj, Verb::Wear);
	}
	return 1;
}

// verbdef_18_Wear 0x24AE6: default action of verb 18:Wear
int Logic::verbWear() {
	if (!_w.isIn(_dobj, kPlayer, 1)) {
		print(text(0x811D7), name(kThe, _dobj));
		_w.move(_dobj, kPlayer, 1);
		if (_w.defaultVerb(_dobj) == 18)
			_w.setDefaultVerb(_dobj, Verb::Remove);
	} else
		print(msg(5, 6), name(kThe, _dobj));
	return 1;
}

// verbdef_30_Use_Magic_on 0x24CAF: default action of verb 30:Use Magic on
int Logic::verbUseMagicOn() {
	print(msg(5, 10));
	_v.chosenSpell = 0;
	return 1;
}

// verbdef_20_Listen 0x24CDB: default action of verb 20:Listen
int Logic::verbListen() {
	print(msg(5, 12), name(kThe, _dobj));
	return 1;
}

// verbdef_19_Fix 0x24CF9: default action of verb 19:Fix
int Logic::verbFix() {
	print(msg(5, 13), name(kThe | kCapital, _iobj), name(kThe, _dobj));
	return 1;
}

// verbdef_21_Sit_on 0x24D34: default action of verb 21:Sit on
int Logic::verbSitOn() {
	print(msg(5, 14), name(kThe, _dobj));
	return 1;
}

// verbdef_22_Kick 0x24D52: default action of verb 22:Kick
int Logic::verbKick() {
	print(msg(5, 15), name(kThe, _dobj));
	return 1;
}

// verbdef_23_Push 0x24D70: default action of verb 23:Push
int Logic::verbPush() {
	print(msg(5, 16), name(kThe, _dobj));
	return 1;
}

// verbdef_27_Pull 0x24D8E: default action of verb 27:Pull
int Logic::verbPull() {
	print(msg(5, 17), name(kThe, _dobj), name(kObject | kVerb, _dobj, text(0x81146 /* do */)));
	return 1;
}

// verbdef_24_Light 0x24DC5: default action of verb 24:Light
int Logic::verbLight() {
	print(msg(5, 18), name(kThe, _dobj));
	return 1;
}

// verbdef_25_Put_out 0x24DE3: default action of verb 25:Put out
int Logic::verbPutOut() {
	print(msg(5, 19), name(kThe, _dobj));
	return 1;
}

// verbdef_28_Eat 0x24E01: default action of verb 28:Eat
int Logic::verbEat() {
	print(msg(5, 20), name(kThe, _dobj));
	return 1;
}

// verbdef_26_Exit 0x24E1F: default action of verb 26:Exit
int Logic::verbExit() {
	print(msg(5, 21), name(kThe, _dobj));
	return 1;
}

// verbdef_29_Turn 0x24E3D: default action of verb 29:Turn, 54:Twist
int Logic::verbTurn() {
	print(msg(5, 22), name(kThe, _dobj));
	return 1;
}

// verbdef_31_Cast_Identify_on 0x24E5B: default action of verb 31:Cast Identify on
int Logic::verbCastIdentify() {
	print(msg(5, 23), name(kThe, _dobj), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_32_Cast_Heat_on 0x24E92: default action of verb 32:Cast Heat on
int Logic::verbCastHeat() {
	if (!_w.isIn(_dobj, kPlayer, 0))
		print(msg(5, 25), name(kThe, _dobj), name(kThe | kCapital | kVerb, _dobj, text(0x811EC /* warm */)), name(kVerb, _dobj,
				text(0x811F1 /* settle */)));
	else
		print(msg(5, 24));
	return 1;
}

// verbdef_33_Cast_Cold_on 0x24F16: default action of verb 33:Cast Cold on
int Logic::verbCastCold() {
	if (!_w.isIn(_dobj, kPlayer, 0))
		print(msg(5, 27), name(kThe, _dobj), name(kThe | kCapital | kVerb, _dobj, text(0x811F8 /* cool */)), name(kVerb, _dobj,
				text(0x811EC /* warm */)));
	else
		print(msg(5, 26));
	return 1;
}

// verbdef_34_Cast_Rune_Transfer_on 0x24F8F: default action of verb 34:Cast Rune Transfer on
int Logic::verbCastRuneTransfer() {
	print(msg(5, 28), name(kThe, _dobj));
	return 1;
}

// verbdef_35_Cast_Create_Reality_Pocket_on 0x24FAD: default action of verb 35:Cast Create Reality Pocket on
int Logic::verbCastCreateRealityPocket() {
	print(msg(5, 29), name(kThe, _dobj), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_36_Cast_Create_Shroud_of_Darkness_on 0x24FE4: default action of verb 36:Cast Create Shroud of Darkness on
int Logic::verbCastCreateShroudOfDarkness() {
	print(msg(5, 30), name(kThe, _dobj), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_38_Cast_Motion_on 0x2501B: default action of verb 38:Cast Motion on
int Logic::verbCastMotion() {
	print(msg(5, 31), name(kThe, _dobj), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_37_Cast_Swap_on 0x25052: default action of verb 37:Cast Swap on
int Logic::verbCastSwap() {
	print(msg(5, 32), name(kThe, _dobj), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_39_Cast_Transportation_on 0x25089: default action of verb 39:Cast Transportation on
int Logic::verbCastTransportation() {
	print(msg(5, 33), name(kThe, _dobj), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_40_Cast_Possession_on 0x250C0: default action of verb 40:Cast Possession on
int Logic::verbCastPossession() {
	print(msg(5, 34), name(kThe, _dobj), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_42_Cast_Hunger_on 0x250F7: default action of verb 42:Cast Hunger on
int Logic::verbCastHunger() {
	if (_w.type(_dobj) == 5)
		print(msg(5, 36), name(kThe, _dobj), name(kObject | kCapital | kVerb, _dobj, text(0x811FD /* begin */)), name(kThe | kCapital | kVerb, _dobj,
				text(0x81203 /* cast */)), name(kPossessive, _dobj));
	else
		print(msg(5, 35), name(kThe, _dobj), name(kThe | kVerb, _dobj, text(0x81146 /* do */)));
	return 1;
}

// verbdef_43_Cast_Unravel_Illusion_on 0x251AC: default action of verb 43:Cast Unravel Illusion on
int Logic::verbCastUnravelIllusion() {
	print(msg(5, 37), name(kThe, _dobj));
	return 1;
}

// verbdef_44_Cast_Resurrection_on 0x251CA: default action of verb 44:Cast Resurrection on
int Logic::verbCastResurrection() {
	if (_w.type(_dobj) != 5 && _w.hasAttr(_dobj, kAttrAnimate))
		print(msg(5, 38));
	else
		print(msg(5, 39), name(kThe, _dobj), name(kThe | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_45_Cast_Self_Immolation_on 0x25233: default action of verb 45:Cast Self-Immolation on
int Logic::verbCastSelfImmolation() {
	print(msg(5, 40), name(kThe, _dobj));
	return 1;
}

// verbdef_46_Cast_Null_Water_on 0x25251: default action of verb 46:Cast Null Water on
int Logic::verbCastNullWater() {
	print(msg(5, 41), name(kThe, _dobj), name(kSubject | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_47_Use_Magic_on 0x25288: default action of verb 47:Use Magic on
int Logic::verbUseMagicOn47() {
	if (_v.currentRoom == Obj::Path426 && !_v.doubleDead) {
		_v.doubleDead = 1;
		_w.setAttr(Obj::Double, kAttrPlural);
		_w.addVerb(Obj::Double, Verb::Search);
		_w.setDefaultVerb(Obj::Double, Verb::LookAt);
		showWindow(msg(5, 43));
		addScore(25, false, false);
	} else
		print(msg(5, 42));
	return 1;
}

// verbdef_41_Cast_Ward_on 0x25302: default action of verb 41:Cast Ward on
int Logic::verbCastWard() {
	print(msg(5, 44));
	return 1;
}

// verbdef_48_Lift 0x2530C: default action of verb 48:Lift
int Logic::verbLift() {
	print(msg(5, 45), name(kThe, _dobj), name(kThe, _iobj));
	return 1;
}

// verbdef_49_Activate 0x2533E: default action of verb 49:Activate
int Logic::verbActivate() {
	print(msg(5, 46), name(kThe, _dobj));
	return 1;
}

// verbdef_50_Wake 0x2535C: default action of verb 50:Wake
int Logic::verbWake() {
	print(text(0x81208 /* %sn't asleep. */), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_51_Follow 0x2537F: default action of verb 51:Follow
int Logic::verbFollow() {
	print(text(0x81216), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_52_Break 0x253A2: default action of verb 52:Break, 66:Crush
int Logic::verbBreak() {
	print(msg(5, 47), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_53_Jiggle 0x253C5: default action of verb 53:Jiggle, 56:Shake
int Logic::verbJiggle() {
	print(msg(5, 48), name(kThe, _dobj));
	return 1;
}

// verbdef_55_Use 0x253E3: default action of verb 55:Use
int Logic::verbUse() {
	print(msg(5, 49), name(kThe, _dobj));
	return 1;
}

// verbdef_57_Tilt 0x25401: default action of verb 57:Tilt
int Logic::verbTilt() {
	print(text(0x81225 /* You tilt%s. */), name(kThe, _dobj));
	return 1;
}

// verbdef_58_Apply 0x2541F: default action of verb 58:Apply
int Logic::verbApply() {
	if (_w.type(_iobj) == 5)
		print(text(0x81231 /* %sn't hurt. */), name(kThe | kCapital | kVerb, _iobj, text(0x80652 /* are */)));
	else
		print(msg(5, 50), name(kA, _iobj));
	return 1;
}

// verbdef_59_Unlock 0x2546A: default action of verb 59:Unlock
int Logic::verbUnlock() {
	print(msg(5, 51), name(kThe | kCapital | kVerb, _iobj, text(0x80652 /* are */)), name(kThe, _dobj));
	return 1;
}

// verbdef_60_Get_on 0x254A1: default action of verb 60:Get on
int Logic::verbGetOn() {
	print(msg(5, 52), name(kThe, _dobj));
	return 1;
}

// verbdef_61_Show 0x254BF: default action of verb 61:Show
int Logic::verbShow() {
	print(msg(5, 53), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)), name(kThe, _iobj));
	return 1;
}

// verbdef_63_Throw 0x254F6: default action of verb 63:Throw
int Logic::verbThrow() {
	print(msg(5, 54), name(kThe, _dobj), name(kThe, _iobj));
	return 1;
}

// verbdef_62_Drop 0x25528: default action of verb 62:Drop
int Logic::verbDrop() {
	print(text(0x8123D /* No way. */));
	return 1;
}

// verbdef_64_Tie 0x25532: default action of verb 64:Tie
int Logic::verbTie() {
	print(msg(5, 55), name(kThe, _dobj), name(kThe, _iobj));
	return 1;
}

// verbdef_65_Swing 0x25564: default action of verb 65:Swing
int Logic::verbSwing() {
	print(msg(5, 56));
	return 1;
}

// verbdef_68_Throw 0x2556E: default action of verb 68:Throw
int Logic::verbThrowAt() {
	print(msg(5, 57), name(kThe, _dobj), name(kThe, _iobj));
	return 1;
}

// verbdef_67_Smell 0x255A0: default action of verb 67:Smell
int Logic::verbSmell() {
	print(text(0x8124B), name(kThe | kCapital | kVerb, _dobj, text(0x81245 /* smell */)), name(kA, _dobj));
	return 1;
}

// verbdef_69_Take 0x255D7: default action of verb 69:Take
int Logic::verbTakeWith() {
	print(msg(5, 58), name(kThe | kCapital | kVerb, _iobj, text(0x80652 /* are */)), name(kThe, _dobj));
	return 1;
}

// verbdef_70_Cut 0x2560E: default action of verb 70:Cut
int Logic::verbCut() {
	print(msg(5, 59), name(kThe, _dobj), name(kThe, _iobj));
	return 1;
}

// verbdef_71_Jump 0x25640: default action of verb 71:Jump
int Logic::verbJump() {
	print(msg(5, 60), name(kThe, _dobj));
	return 1;
}

// verbdef_73_Bark 0x2565E: default action of verb 73:Bark
int Logic::verbBark() {
	_stage.playSound(2526, 1, 0);
	print(text(0x8125B /* "Wuff." */));
	return 1;
}

// verbdef_72_Touch 0x25686: default action of verb 72:Touch
int Logic::verbTouch() {
	print(msg(5, 61), name(kThe | kCapital | kVerb, _dobj, text(0x81263 /* feel */)), name(kObject, _dobj));
	return 1;
}

// verbdef_87_Drink 0x256F3: default action of verb 87:Drink, 74:Drink
int Logic::verbDrink87() {
	print(msg(5, 62), name(kThe, _dobj));
	return 1;
}

// verbdef_75_Tighten 0x25711: default action of verb 75:Tighten
int Logic::verbTighten() {
	print(msg(5, 63), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)), name(kObject | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_76_Loosen 0x2574D: default action of verb 76:Loosen
int Logic::verbLoosen() {
	print(msg(5, 64), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)), name(kObject | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_77_Transfer 0x25789: default action of verb 77:Transfer
int Logic::verbTransfer() {
	if (_iobj != Obj::None)
		print(msg(5, 65), name(kThe | kCapital | kVerb, _iobj, text(0x80668 /* have */)), name(kThe, _dobj));
	return 1;
}

// verbdef_78_Shoot 0x257FF: default action of verb 78:Shoot
int Logic::verbShoot() {
	if (_v.currentRoom == Obj::Village) {
		speak(1316);
		print(msg(5, 67));
	} else if (!_w.isInside(_iobj, kPlayer))
		print(msg(5, 69), name(kThe, _iobj));
	else if (_iobj == Obj::Bow456)
		print(msg(5, 69), name(kThe, Obj::Bow456));
	else
		print(msg(5, 68));
	return 1;
}

// verbdef_79_Search 0x2587A: default action of verb 79:Search
int Logic::verbSearch() {
	print(msg(5, 70), name(kThe, _dobj));
	return 1;
}

// verbdef_80_Move 0x25898: default action of verb 80:Move
int Logic::verbMove() {
	print(msg(5, 71), name(kThe | kCapital | kVerb, _dobj, text(0x80652 /* are */)));
	return 1;
}

// verbdef_81_Attack 0x258BB: default action of verb 81:Attack
int Logic::verbAttack() {
	print(msg(5, 72), name(kThe, _dobj));
	return 1;
}

// verbdef_82_Strip 0x258D9: default action of verb 82:Strip
int Logic::verbStrip() {
	print(msg(5, 73), name(kThe, _dobj));
	return 1;
}

// verbdef_83_Pet 0x258F7: default action of verb 83:Pet
int Logic::verbPet() {
	print(text(0x81275 /* "Good%s!" */), name(kName, _dobj));
	return 1;
}

// verbdef_84_Knead 0x25915: default action of verb 84:Knead
int Logic::verbKnead() {
	print(msg(5, 74), name(kThe, _dobj));
	return 1;
}

// verbdef_85_Make 0x25933: default action of verb 85:Make
int Logic::verbMake() {
	print(msg(5, 75), name(kThe, _dobj));
	return 1;
}

} // namespace DGate
