#include "dgate/logic/logic.h"

namespace DGate {

void Logic::converse(int id, int picture) {
	if (_onlyTalk >= 0) {
		id = _onlyTalk;
		picture = _onlyPicture;
	}
	callObject(_v.currentRoom, Phase::HideRoom);
	_stage.stopAnimations();
	_stage.unloadPictures();
	_stage.conversationStarts(picture);
	_lastMenu = _nextLine = 0;
	while (id != kDialogEnd)
		id = id < 0x8000 ? conversationText(id) : conversationMenu(id);
	_stage.conversationEnds();
	if (_x.dialogRedrawRoom)
		_stage.redraw(Stage::kEverything);
	_x.dialogRedrawRoom = 1;
}

int Logic::conversationText(int number) {
	const DialogText &t = kDialogTexts[number];
	if (!dialogFlag(number, -1))
		return t.following;
	// Most voices have the number of the text
	int voice = t.voice ? t.voice : _stage.hasVoice(number) ? number : -1;
	const uint32 id = t.text < kChooserCount ? chooseText(t.text, voice) : t.text;
	_stage.conversationText(number, text(id), voice, t.following == kDialogEnd ? Stage::kNothing : t.following >= 0x8000 ? Stage::kMenu : Stage::kText);
	return t.following;
}

int Logic::conversationMenu(int menu) {
	const DialogMenu &m = kDialogMenus[menu - 0x8000];
	std::vector<std::string> lines;
	std::vector<int> offered;
	for (int i = 0; i < m.count; i++) {
		if (dialogFlag(menu, i)) {
			lines.push_back(text(kDialogLines[m.first + i].text));
			offered.push_back(i);
		}
	}
	if (offered.empty())             // the original goes on with whatever is on the stack
		return kDialogEnd;

	int selected = 0;
	if (menu == _lastMenu) {
		for (size_t i = 0; i < offered.size(); i++) {
			if (offered[i] == _nextLine)
				selected = (int)i;
		}
	}
	const int choice = _stage.chooseLine(lines, selected);
	if (choice < 0)
		return kDialogEnd;
	_lastMenu = menu;
	_nextLine = choice + 1 < (int)offered.size() ? offered[choice + 1] : -1;

	const int line = offered[choice];
	const DialogText &t = kDialogLines[m.first + line];
	const bool hasVoice = _stage.hasVoice(t.voice);
	if (m.chosen)
		(this->*m.chosen)(line);
	if (hasVoice)
		_stage.speakLine(t.voice);
	return t.following;
}

uint32 Logic::chooseText(uint32 chooser, int &voice) {
	const bool tea = _w.isIn(Obj::TeaSet, Obj::DeadButler);
	switch (chooser) {
	case kElbowPipeText:
		voice = _w.isIn(Obj::ElbowPipe34, kPlayer) ? 1214 : 1213;
		return _w.isIn(Obj::ElbowPipe34, kPlayer) ? msg(7, 1) : msg(7, 0);
	case kWorkerFollowsText:
		return _v.workerFollowing ? msg(9, 0) : msg(9, 1);
	case kWorkerSnakeText:
		return _v.workerHoldsSnake ? msg(9, 2) : msg(9, 3);
	case kWorkerSnakeText2:
		return _v.workerHoldsSnake ? msg(9, 4) : msg(9, 5);
	case kTeaSetText:
		voice = tea ? 1203 : 1202;
		return tea ? msg(9, 7) : msg(9, 6);
	case kTeaSetText2:
		voice = tea ? 1201 : 1200;
		return tea ? msg(9, 9) : msg(9, 8);
	case kEdmundCuredText:
		voice = _v.edmundCured ? 1212 : 1211;
		return _v.edmundCured ? msg(9, 11) : msg(9, 10);
	case kLandingText:
		voice = _v.landingSeenWithEdmund ? 1210 : 1209;
		return _v.landingSeenWithEdmund ? msg(9, 13) : msg(9, 12);
	case kRandomText: {
		const int i = _random.next(5);
		voice = 1204 + i;
		return msg(9, 14 + i);
	}
	case kDogNoMoreText:
		if (_v.playingAsDog) {
			_v.playingAsDog = 0;
			_stage.changePalette(0x5688);
		}
		return msg(10, 0);
	case kMusicText:
		_stage.playMusic(23, 0);
		return msg(10, 1);
	case kRoomMusicText:
		startRoomMusic(_v.currentRoom);
		return msg(10, 2);
	default:
		return 0;
	}
}

// ---- what can be said

bool Logic::dialogFlag(int id, int item) const {
	if (id < 0x8000)
		return id < (int)sizeof(_v.dialogNodeFlags) && (_v.dialogNodeFlags[id] & 1);
	id -= 0x8000;
	if (id >= kDialogMenuCount)
		return false;
	return (item < 0 || item >= kDialogMenus[id].count ? _v.dialogMenuFlags[id] : _v.dialogItemFlags[kDialogMenus[id].first + item]) & 1;
}

void Logic::setDialogFlag(int id, int item, bool on) {
	uint8 *flag;
	if (id < 0x8000) {
		if (id >= (int)sizeof(_v.dialogNodeFlags))
			return;
		flag = &_v.dialogNodeFlags[id];
	} else {
		id -= 0x8000;
		if (id >= kDialogMenuCount)
			return;
		flag = item < 0 || item >= kDialogMenus[id].count ? &_v.dialogMenuFlags[id] : &_v.dialogItemFlags[kDialogMenus[id].first + item];
	}
	*flag = (uint8)(on ? *flag | 1 : *flag & ~1);
}

bool Logic::allOff(int menu, int from, int to) const {
	for (int i = from; i <= to; i++) {
		if (dialogFlag(menu, i))
			return false;
	}
	return true;
}

/** What the elf prince can be asked about, by what he has got already. */
void Logic::princeStillWants() {
	const bool staff = _w.isIn(Obj::GoldStaff, Obj::ElfPrince);
	const bool flowers = _w.isIn(Obj::BlueFlowers192, Obj::ElfPrince);
	const bool book = _w.isIn(Obj::PoetryBook, Obj::ElfPrince);
	if (!staff)
		lineOn(0x8049, 16);
	if (!flowers)
		lineOn(0x8049, 17);
	if (!book)
		lineOn(0x8049, 18);
	if (book)
		lineOn(0x8049, flowers ? 10 : staff ? 12 : 14);
	else if (flowers)
		lineOn(0x8049, staff ? 11 : 13);
	else
		lineOn(0x8049, staff ? 15 : 9);
}

} // namespace DGate
