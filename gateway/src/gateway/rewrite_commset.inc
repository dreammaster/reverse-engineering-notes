/* The Commset: the communicator the player carries (menu of the unit, the credits balance, the code entry and the lists of the stored items).  This is the readable form of
 * Commset_show (0xB0A65, an overlay routine): the commands come from Commnet_proc1, the screen is written by Commset_displayText, and the story state is read from the
 * game's tables.  Included by rewrite.cpp (inside its namespace). */

enum {
	kCommsetShowEa = 0xB0A65,
	// routines of the game that the Commset uses
	kMemsetEa = 0x1C650, kStrcmpEa = 0x1C2BC, kCommsetSetupEa = 0xB06AC, kCommnetMenuEa = 0xB04FE, kCommsetDisplayTextEa = 0x3132B, kFontTabStopEa = 0x31349,
	kFadeOutEa = 0x26348, kWindowsClearEa = 0x28C20, kMouseHideEa = 0x24DE8, kMouseShowEa = 0x24CB0, kGetRegionTopLeftEa = 0x2778E, kButtonSetMouseEa = 0x24EEC,
	kBackupPaletteEa = 0x26124, kSetActiveWindowEa = 0x28DAA, kAllowPendingTextEa = 0x28DCB, kSetTextColorEa = 0x22EF8, kLoadFontEa = 0x21EB4, kSetFontColorEa = 0x22354,
	kSetContentsFontEa = 0x28CC2, kWindowDestroyEa = 0x28BB7, kSetPenColorEa = 0x230D6, kFillRectEa = 0x23118, kSetFillColorEa = 0x27232, kDefaultPaletteEa = 0x22D08,
	kLoadAndScalePicEa = 0x265B0, kClearPendingKeyEa = 0x2E261, kResetFontLinesEa = 0x28E72, kStringWidthEa = 0x222F7, kFormatLongDecimalEa = 0x1063F, kWriteCharEa = 0x22452,
	kGetLogicBitEa = 0x11916, kPrehandlerChainEa = 0x11635, kQueueExistsEa = 0x12F44, kQueueAddEa = 0x12E5B, kQueueFindEa = 0x12F81, kDelayTicksEa = 0x288F4,
	kOverlayCheckEa = 0x31263, kReadChunksEa = 0x1DDF6, kProcessChunksEa = 0x1E052, kFreeChunksEa = 0x1E0E8, kStoreItemEa = 0x3130D, kRemoveItemEa = 0x31317
};

namespace commset {

const uint16_t kData = 0xC7F2;          // the data segment of the game
const uint16_t kOverlayStrings = 0xB13B;     // the segment of the strings kept in the Commset's own overlay

// words of the data segment that hold the segment of a table (the table itself lives in that segment)
enum {
	kVarContentsWindow = 0x996C,        // the window of the contents: word 3DD6 holds its handle (0xFFFF when there is none)
	kVarMenuWindow = 0x995A,            // the window of the menu: word 3DD2
	kVarTexts = 0x995C,                 // the Commset's tables: the code characters (0x173), the item records (0x1D8), the item names...
	kVarScreens = 0x995E,               // the mouse hot spots of the menu (word 0xFC E)
	kVarColours = 0x996A,               // the colours of the interface (word 0x48)
	kVarScreenWidth = 0x9964, kVarScreenHeight = 0x9962, kVarTextColour = 0x998C, kVarPicture = 0x998E,
	kVarCursorX = 0x9978, kVarCursorY = 0x997A,
	kVarCommsetFlags = 0x997C,          // the byte at 16E2: bit 1 is set while the Commset is on screen, 0x14 = the mouse is wanted at the menu
	kVarStoryProgress = 0x997E, kVarClues = 0x9980, kVarClock = 0x9982, kVarUsage = 0x9986, kVarScanned = 0x998A
};

uint16_t dataWord(uint16_t offset) { return rw(kData, offset); }
uint16_t tableWord(uint16_t var, uint16_t offset) { return rw(dataWord(var), offset); }          // a word in the table whose segment is in the variable
void setTableWord(uint16_t var, uint16_t offset, uint16_t value) { ww(dataWord(var), offset, value); }

/** the arguments of a call of a game routine: the first is the one nearest to the return address */
struct Call {
	uint16_t _words[12];
	int _count;
	Call() : _count(0) {}
	Call &operator()(uint16_t v) { _words[_count++] = v; return *this; }
	Call &farPtr(uint16_t offset, uint16_t segment) { return (*this)(offset)(segment); }
	uint32_t to(uint32_t ea) const { return callWithWords(ea, _words, _count); }
};

void displayText(uint16_t offset, uint16_t segment, const Call &more = Call()) {          // Commset_displayText(format, ...): the text goes to the contents window
	Call call;
	call.farPtr(offset, segment);
	for (int i = 0; i < more._count; i++)
		call(more._words[i]);
	call.to(kCommsetDisplayTextEa);
}
void displayMessage(uint16_t id) { displayText(id, 0xF000); }          // (a message of the game's text file: the segment 0xF000 marks a number)

uint16_t currentMouseHide() { return (uint16_t)Call().to(kMouseHideEa); }
void showMouse(uint16_t state) { Call()(state).to(kMouseShowEa); }
uint16_t menuCommand(uint16_t mask) { return (uint16_t)Call()(mask).to(kCommnetMenuEa); }          // waits for a click or a key among those of the mask: the code of the command
uint32_t stringWidth(uint16_t offset, uint16_t segment) { return Call().farPtr(offset, segment).to(kStringWidthEa) & 0xFFFF; }
bool logicBit(uint16_t number, uint16_t kind) { return (uint16_t)Call()(number)(kind).to(kGetLogicBitEa) != 0; }
void delayTicks(uint32_t ticks) { Call()((uint16_t)ticks)((uint16_t)(ticks >> 16)).to(kDelayTicksEa); }

/** the fresh page of the contents window: the font of the window, the text cursor at the top left */
void startPage() {
	Call()(tableWord(kVarContentsWindow, 0x3DD6)).to(kSetContentsFontEa);
	setTableWord(kVarCursorX, 0xDCF0, 0);
	setTableWord(kVarCursorY, 0xDCEE, 0);
}

int16_t halfTowardZero(int16_t v) { return (int16_t)(v / 2); }

/** the codes that Commnet_proc1 returns for the screens of the Commset */
enum { kCommandCredits = 2, kCommandCode = 5, kCommandPrevious = 9, kCommandDone = 0x0A, kCommandNext = 0x0B };

/** the locals of Commset_show that the routines of the game get to see: they live on the stack of the emulated machine */
struct Frame {
	uint16_t _base;
	uint16_t line() const { return _base; }                  // the separator line: 94 dashes and a newline (0x60 bytes)
	uint16_t typed() const { return (uint16_t)(_base + 0x62); }          // the code that is being entered (8 bytes)
	uint16_t outA() const { return (uint16_t)(_base + 0x70); }           // results of Window_getRegionTopLeft
	uint16_t outB() const { return (uint16_t)(_base + 0x72); }
	uint16_t seen() const { return (uint16_t)(_base + 0x74); }           // one flag for each of the 16 items of a list
};

void creditsScreen(const Frame &f) {
	const uint16_t ss = c.ss;
	ww(ss, f.outA(), (uint16_t)(stringWidth(0x021D, kOverlayStrings)));
	ww(ss, f.outA(), (uint16_t)(rw(ss, f.outA()) + (uint16_t)Call()(rw(ss, f.outA())).to(kFontTabStopEa)));
	ww(ss, f.outB(), (uint16_t)stringWidth(0x7538, kData));
	uint32_t number = Call()(dataWord(0x742E))(dataWord(0x7430)).to(kFormatLongDecimalEa);          // the amount to pay back
	displayText(0x7546, kData, Call()(rw(ss, f.outA()))(0x75F4)(kData)(rw(ss, f.outB()))((uint16_t)number)((uint16_t)(number >> 16)));
	uint32_t owed = ((uint32_t)dataWord(0x7430) << 16 | dataWord(0x742E)) - ((uint32_t)dataWord(0x742C) << 16 | dataWord(0x742A));
	number = Call()((uint16_t)owed)((uint16_t)(owed >> 16)).to(kFormatLongDecimalEa);
	displayText(0x7552, kData, Call()(rw(ss, f.outA()))(0x7604)(kData)(rw(ss, f.outB()))((uint16_t)number)((uint16_t)(number >> 16)));
	const uint16_t width = (uint16_t)(stringWidth(0x755E, kData) + rw(ss, f.outA()) + rw(ss, f.outB()));
	displayText(0x7563, kData, Call()(width)(0x0200)(kOverlayStrings));
	number = Call()(dataWord(0x742A))(dataWord(0x742C)).to(kFormatLongDecimalEa);          // the credits of the player
	displayText(0x7568, kData, Call()(rw(ss, f.outA()))(0x021D)(kOverlayStrings)(rw(ss, f.outB()))((uint16_t)number)((uint16_t)(number >> 16)));
}

/** the story answers once the right code is typed (the result: nothing; the text is written to the contents window) */
void codeAccepted() {
	if ((uint16_t)Call()(0x010A)(0x00F4).to(kPrehandlerChainEa) != 0) {
		displayMessage(0x3447);
		return;
	}
	displayText(0x7577, kData);
	if (logicBit(0x0133, 2)) {
		displayMessage(0x343E);
		return;
	}
	if ((int16_t)tableWord(kVarStoryProgress, 0x761E) < 0x14 || (uint16_t)Call()(0x18).to(kQueueExistsEa) == 0) {
		displayMessage(0x343F);
		delayTicks(0x0FA0);
		const bool alone = rb(kData, 0x4C02) == 0;          // (read after the wait: the game goes on meanwhile)
		const int16_t clues = (int16_t)tableWord(kVarClues, 0x6E02);
		if (alone || clues <= 1) {
			displayMessage(0x3442);
			if (clues < 2)
				displayMessage(0x3443);
			if (alone) {
				if (clues < 2)
					displayText(0x75A4, kData);
				displayMessage(0x3444);
			}
			displayMessage(0x3445);
		} else {
			setTableWord(kVarStoryProgress, 0x761E, 0x14);
			displayMessage(0x3440);
			const uint16_t minutes = tableWord(kVarClock, 0x38E0);
			uint16_t wait;
			if (minutes >= 0x1E0 || minutes <= 0x3C) {
				displayText(0x7587, kData);
				wait = 0x1E;
			} else {
				displayText(0x7596, kData);
				wait = (uint16_t)(0x1FE - minutes);
			}
			Call()(0x18)(wait).to(kQueueAddEa);
			displayMessage(0x3441);
		}
	} else {
		const int16_t left = (int16_t)(uint16_t)Call()(0x18).to(kQueueFindEa);
		displayText(0x3446, 0xF000, Call()(left > 0x1E ? 0x75B9 : 0x75A9)(kData));
	}
}

/** the code entry: six characters from the keys of the menu (a dash after the second), compared with the code of the story */
void codeEntry(const Frame &f, uint16_t &mouseState) {
	const uint16_t ss = c.ss;
	mouseState = currentMouseHide();
	startPage();
	displayMessage(0x343D);
	uint16_t length = 0;
	for (uint16_t typedCount = 0; typedCount < 6; typedCount++) {
		showMouse(mouseState);
		const uint16_t command = menuCommand(0x05FF);
		mouseState = currentMouseHide();
		const uint16_t character = rb(kData, tableWord(kVarTexts, (uint16_t)(0x173 + 2 * command)));          // the key's character
		wb(ss, (uint16_t)(f.typed() + length++), (uint8_t)character);
		Call()((uint16_t)(int16_t)(int8_t)character).to(kWriteCharEa);
		if (typedCount == 1) {
			wb(ss, (uint16_t)(f.typed() + length++), '-');
			Call()('-').to(kWriteCharEa);
		}
	}
	wb(ss, (uint16_t)(f.typed() + length), 0);
	displayText(0x7574, kData);
	const bool bit = logicBit(0x0139, 2);
	const uint16_t same = bit ? (uint16_t)Call().farPtr(f.typed(), ss).farPtr(0x7622, kData).to(kStrcmpEa) : 0xFFFF;
	const bool known = bit && same == 0;
	if (known) {
		codeAccepted();
		delayTicks(1000);
		displayMessage(0x3448);
	} else if ((uint16_t)Call()(0x32).to(kOverlayCheckEa) == 0) {
		displayText(0x75CF, kData);
	} else {
		displayMessage(0x3449);
		Call().farPtr(0x75C7, kData).to(kReadChunksEa);
		for (int step = 0; step < 6; step++)
			Call()(0).to(kProcessChunksEa);
		Call().to(kFreeChunksEa);
	}
}

/** the stored items: a list of pages (each of the item's records has a count byte followed by entries); the page keys go back and forth */
void itemList(const Frame &f, uint16_t command, uint16_t &mouseState) {
	const uint16_t ss = c.ss;
	const uint16_t selected = command;
	int16_t page = 0;
	const uint16_t recordOffset = tableWord(kVarTexts, (uint16_t)(selected * 4 + 0x1D8)), recordSegment = tableWord(kVarTexts, (uint16_t)(selected * 4 + 0x1DA));
	if (selected == 0)
		Call().farPtr(f.seen(), ss)(0)(16).to(kMemsetEa);
	uint16_t answer;
	for (;;) {
		mouseState = currentMouseHide();
		startPage();
		if (rb(recordSegment, recordOffset) != 0) {
			const uint16_t entry = rb(recordSegment, (uint16_t)(recordOffset + page + 1));
			switch (selected) {
			case 0:
				wb(ss, (uint16_t)(f.seen() + page), 1);
				// fall through
			case 1: {
				setTableWord(kVarUsage, 0x38E8, (uint16_t)(tableWord(kVarUsage, 0x38E8) + 1));
				Call more;
				const uint16_t at = (uint16_t)(entry * 12);
				for (int k = 0; k < 6; k++)
					more(tableWord(kVarTexts, (uint16_t)(at + 0x4B + 2 * k)));
				displayText(0x344A, 0xF000, more);
				break;
			}
			case 3:
			case 4: {
				setTableWord(kVarUsage, 0x38E8, (uint16_t)(tableWord(kVarUsage, 0x38E8) + 1));
				const uint16_t at = (uint16_t)(entry * 4), base = selected == 3 ? 0xAB : 0x117;
				displayText(selected == 3 ? 0x75DB : 0x75DF, kData, Call()(tableWord(kVarTexts, (uint16_t)(at + base)))(tableWord(kVarTexts, (uint16_t)(at + base + 2))));
				break;
			}
			default:
				break;
			}
		} else {
			displayText(0x344B, 0xF000, Call()(tableWord(kVarTexts, (uint16_t)(selected * 4 + 0x1EC)))(tableWord(kVarTexts, (uint16_t)(selected * 4 + 0x1EE))));
		}
		displayText(f.line(), ss);
		uint16_t mask = 0x0400;
		if (rb(recordSegment, recordOffset) > page + 1) {
			mask |= 0x0800;
			displayText(0x01C7, kOverlayStrings, Call()(tableWord(kVarTexts, (uint16_t)(selected * 4 + 0x1EC)))(tableWord(kVarTexts, (uint16_t)(selected * 4 + 0x1EE))));
		}
		if (page > 0) {
			mask |= 0x0200;
			displayText(0x344C, 0xF000, Call()(tableWord(kVarTexts, (uint16_t)(selected * 4 + 0x1EC)))(tableWord(kVarTexts, (uint16_t)(selected * 4 + 0x1EE))));
		}
		displayText(0x75E4, kData);
		showMouse(mouseState);
		answer = menuCommand(mask);
		if (answer == kCommandDone)
			break;
		if (answer == kCommandNext)
			page++;
		else if (answer == kCommandPrevious)
			page--;
	}
	if (selected != 0)
		return;
	// (the list of everything stored: the items that were seen are taken out of the stock)
	uint16_t keep = 0;
	for (uint16_t i = 0; i < 16; i++) {
		if (rb(ss, (uint16_t)(f.seen() + i)) != 0) {
			const uint16_t item = rb(kData, (uint16_t)(0x7479 + keep));
			Call()(0x7468)(kData)(item).to(kStoreItemEa);
			Call()(0x7478)(kData)(item).to(kRemoveItemEa);
			keep--;
		}
		keep++;
	}
	wb(dataWord(kVarScanned), 0x6DFE, rb(kData, 0x7478) != 0 ? 1 : 0);          // (whether anything is left of the stock)
}

} // namespace commset

/** Commset_show(); retf */
void commsetShowRoutine(uint16_t) {
	using namespace commset;
	KeepRegs keep;
	const uint16_t entrySp = c.sp;
	c.ds = kData;
	c.sp = (uint16_t)(entrySp - 0xB0);
	Frame f;
	f._base = c.sp;
	const uint16_t ss = c.ss;
	Call().farPtr(f.line(), ss)('-')(0x5E).to(kMemsetEa);          // (a call of the game's routine, as the original makes it: the host counts its calls)
	wb(ss, (uint16_t)(f.line() + 0x5E), 0x0A);
	wb(ss, (uint16_t)(f.line() + 0x5F), 0);

	Call().to(kFadeOutEa);
	Call()(1).to(kWindowsClearEa);
	Call().to(kMouseHideEa);
	Call().to(kCommsetSetupEa);
	const uint16_t flagsSegment = dataWord(kVarCommsetFlags);
	const uint16_t wasShown = rw(flagsSegment, 0x16E2) & 2;
	if ((rb(flagsSegment, 0x16E2) & 0x14) != 0) {          // (the mouse is put on the Commset's menu)
		wb(flagsSegment, 0x16E2, (uint8_t)(rb(flagsSegment, 0x16E2) | 2));
		Call()(tableWord(kVarMenuWindow, 0x3DD2))(tableWord(kVarTexts, 0x49)).farPtr(f.outA(), ss).farPtr(f.outB(), ss).to(kGetRegionTopLeftEa);
		const uint16_t spot = (uint16_t)(2 * tableWord(kVarScreens, 0x0FCE));
		const uint16_t x = (uint16_t)(halfTowardZero((int16_t)dataWord((uint16_t)(0x74C8 + spot))) + (int16_t)rw(ss, f.outB()));
		const uint16_t y = (uint16_t)(halfTowardZero((int16_t)dataWord(0x74C0)) + (int16_t)rw(ss, f.outA()));
		Call()(y)(x).to(kButtonSetMouseEa);
	}
	showMouse(1);
	Call().to(kBackupPaletteEa);
	Call()(tableWord(kVarContentsWindow, 0x3DD6)).to(kSetActiveWindowEa);
	Call()(1).to(kAllowPendingTextEa);
	Call()(dataWord(0x750A))(tableWord(kVarColours, 0x48)).to(kSetTextColorEa);
	Call()(dataWord(0x750C)).to(kLoadFontEa);
	Call()(dataWord(0x750A))(0xFFFF).to(kSetFontColorEa);

	uint16_t mouseState = 0;
	for (;;) {
		Call().to(kMouseHideEa);
		startPage();
		displayMessage(0x343C);
		showMouse(1);
		const uint16_t command = menuCommand(0x043F);
		if (command == kCommandDone) {
			Call().to(kMouseHideEa);
			if (wasShown == 0)
				wb(flagsSegment, 0x16E2, (uint8_t)(rb(flagsSegment, 0x16E2) & 0xFD));
			Call()(tableWord(kVarContentsWindow, 0x3DD6)).to(kWindowDestroyEa);
			Call()(tableWord(kVarMenuWindow, 0x3DD2)).to(kWindowDestroyEa);
			setTableWord(kVarContentsWindow, 0x3DD6, 0xFFFF);
			setTableWord(kVarMenuWindow, 0x3DD2, 0xFFFF);
			Call().to(kFadeOutEa);
			Call()(tableWord(kVarColours, 0x48)).to(kSetPenColorEa);
			Call()(2)(0)(0)(tableWord(kVarScreenWidth, 0x3A))(tableWord(kVarScreenHeight, 0x3E)).to(kFillRectEa);
			Call()(tableWord(kVarTextColour, 0x50))(0).to(kSetTextColorEa);
			Call()(0).to(kSetFillColorEa);
			if (tableWord(kVarPicture, 0x3E6E) == 0xFFFF)
				Call().to(kDefaultPaletteEa);
			else
				Call()(tableWord(kVarPicture, 0x3E6E)).to(kLoadAndScalePicEa);
			break;
		}
		if (command == kCommandCredits) {
			mouseState = currentMouseHide();
			startPage();
			creditsScreen(f);
		} else if (command == kCommandCode) {
			codeEntry(f, mouseState);
		} else {
			itemList(f, command, mouseState);
			continue;
		}
		displayText(f.line(), ss);
		displayText(0x75E4, kData);
		showMouse(mouseState);
		menuCommand(0x0400);
	}
	Call().to(kBackupPaletteEa);
	Call().to(kClearPendingKeyEa);
	Call()(1).to(kAllowPendingTextEa);
	Call().to(kResetFontLinesEa);
	c.sp = entrySp;
	returnFar(0);
}
