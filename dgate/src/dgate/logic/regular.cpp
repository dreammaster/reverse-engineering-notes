// What goes on while the player may do something: functions of the rules that the main loop calls again and again (set_regular?, 0x5FCB8)

#include "dgate/logic/logic.h"

namespace DGate {

void Logic::goOn(uint32 function) {
	if (function == 0x3E58F)
		nannyReads();
	else if (function == 0x42CE8)
		clockStrikes();
}

// sub_3E58F: the nanny reads the rhyme of the page again and again
void Logic::nannyReads() {
	static const uint16 kFirst[] = {1392, 1396, 1404, 1412, 1416, 1420}, kLast[] = {1395, 1403, 1411, 1415, 1419, 1427};
	enum { kVolume = 32, kPause = 4000 };
	if (!_v.nannyReading || (!inParty(Obj::DeadNanny) && !_w.isInside(Obj::DeadNanny, _v.currentRoom)) || _v.rhymePage < 1 || _v.rhymePage > ARRAYSIZE(kFirst)) {
		_stage.stopSound(_rhyme.voice);
		_rhyme = Rhyme();
		_stage.setRegular(0);
		return;
	}
	const int page = _v.rhymePage, last = kLast[page - 1];
	if (_rhyme.voice && _rhyme.page != page) {
		_stage.stopSound(_rhyme.voice);
		_rhyme.voice = 0;
	}
	if (_rhyme.voice && _stage.isSoundPlaying(_rhyme.voice))
		return;
	if (_rhyme.voice && _rhyme.voice <= last) {
		if (++_rhyme.voice > last) {
			_stage.setTimeout(kPause);
			return;
		}
	} else if (!_rhyme.voice || _stage.isTimeout())
		_rhyme.voice = kFirst[page - 1];
	else
		return;
	if (_stage.hasVoices())
		_stage.playSound(_rhyme.voice, 1, 0);
	_stage.setSoundVolume(_rhyme.voice, kVolume);
	_rhyme.page = page;
}

// sub_42CE8: the clock strikes, and after that its statue goes back
void Logic::clockStrikes() {
	enum { kTick = 2532, kStatueLeaves = 2537, kBetween = 1000 };
	if (!_stage.isTimeout())
		return;
	if (--_x.clockTarget >= 0) {
		_clockTicked = !_clockTicked;
		_stage.playSound(kTick + (_clockTicked ? 0 : 1), 1, 0);
		_stage.setTimeout(kBetween);
	}
	if (_x.clockTarget > 0)
		return;
	const bool seen = _v.currentRoom == Obj::ClockTower293 || _v.currentRoom == Obj::TowerBottom || _v.currentRoom == Obj::Square;
	if (seen) {
		_stage.busyPointer();
		_stage.speakNow(kStatueLeaves, 0);
		_stage.waitForRelease();
	}
	_w.move(Obj::Statue288, Obj::ClockTower293, 0);
	if (seen)
		_stage.redraw(Stage::kRoom);
	_stage.setRegular(0);
}

} // namespace DGate
