/* The file prompt of the save and restore commands: the list of the saved games (the files that match the game's pattern, sorted by date and then by name), a window with a
 * list box, the text the player types or picks, and the result: a record with the name of the file.  This is the readable form of prompt_for_filename (0x634C7, an overlay
 * routine).  Included by rewrite.cpp (inside its namespace, after rewrite_commset.inc). */

enum { kPromptForFilenameEa = 0x634C7 };

namespace prompt {

using commset::Call;
using commset::kData;

/** routines of the game that the prompt calls (the C library's are named by what they do) */
enum {
	kFreeParagraphsEa = 0x24700, kShiftLeftEa = 0x1BF64, kAllocateEa = 0x245E0, kLongDivideEa = 0x1BDF2,
	kStrcpyEa = 0x1AD9A, kStrcatEa = 0x1AD54, kStrlwrEa = 0x1C600, kStrlenEa = 0x1BDA6, kSprintfEa = 0x1B598,
	kFindFirstEa = 0x1CA1F, kFindNextEa = 0x1CA14,
	kMousePollEa = 0x24FFB,
	kTextWindowAddEa = 0x29A29, kTextWindowAddDirectEa = 0x291D0, kWindowTextClearEa = 0x28C6D,
	kCopyPaddedEa = 0x632B9, kFinishEa = 0x6346B, kReadFilesEa = 0x632F5, kMatchTypedEa = 0x63210, kSelectEntryEa = 0x16F73,
	kPrepareInputEa = 0x170F6, kReadLineEa = 0x2983A, kReadKeyEa = 0x237BA, kAddCharacterEa = 0x23871, kKeyPendingEa = 0x23794,
	kAddWindowEa = 0x28AD7, kFrameRectEa = 0x28B84, kButtonAddEa = 0x277E4, kListboxAddEa = 0x16462,
	kSetCurrentWindowEa = 0x16978, kListboxDeltaEa = 0x16FA4, kListboxMouseDownEa = 0x17813, kListboxKeyEa = 0x1796D, kListboxSelectedEa = 0x16B53,
	kSetDelayExpiryEa = 0x25166, kInterruptableDelayEa = 0x251A9, kFindRegionEa = 0x276CF, kIconDrawButtonEa = 0x27C31, kErrorBeepEa = 0x2899D
};

/** the data segment of the game: the tables of the prompt */
enum {
	kNames = 0x4106,            // far pointer to the table of the names (0x22 bytes each; the first is the entry for a new file)
	kRecords = 0x410A,          // far pointer to the table of the file records (0x12 bytes each: time, date, the name of the file)
	kResultName = 0xB02E,       // the name that was typed or picked (0x22 bytes)
	kPickedName = 0xB050,       // the same, as it is compared with the table
	kResult = 0xB072,           // the result record (0x2F bytes; the name of the file is at 0xD)
	kResultFlag = 0xB07F,
	kPattern = 0x4114, kSavePattern = 0x38F6, kNewFileName = 0x4111, kNameFormat = 0x4124, kButtonA = 0x411A, kButtonB = 0x4121,
	kMessageSegment = 0x641B    // the segment of the messages of the prompt
};

/** the locals that live on the stack of the emulated machine: displacements from bp */
enum {
	kLocalCount = -0x154,       // the number of entries (starts at 1; the list is read by sub_632F5)
	kLocalHighest = -0x150,     // the highest number of the saved games that were found
	kLocalNoFiles = -0x186,     // byte: nothing found yet
	kLocalTyped = -0x1AA,       // the text typed to search the list (0x22 bytes)
	kLocalTemp = -0x1CC,        // a name (0x22 bytes)
	kLocalTemp2 = -0x2C,        // another one
	kLocalPath = -0x178,        // the pattern of the files
	kLocalFind = -0x1F8,        // the record of the file search (0x2C bytes)
	kLocalOrder = -0x12C,       // the order of the names: 128 words
	kLocalSwap = -0x148,        // a file record (0x12 bytes) while two are exchanged
	kLocalMouseX = -0x15E, kLocalMouseY = -0x164, kLocalRegionWindow = -0x15C, kLocalRegionPart = -0x136, kLocalRegionKind = -0x134,
	kLocalUnknownA = -0x168, kLocalUnknownB = -0x166     // words of the path buffer that the original passes on
};

} // namespace prompt

/** prompt_for_filename(mode): the record of the chosen file (a far pointer to the copy in the overlay's data in dx:ax); retf.  mode 1 = restore, 2 = save. */
void promptForFilenameRoutine(uint16_t) {
	using namespace prompt;
	using namespace commset;
	KeepRegs keep;
	const uint16_t entrySp = c.sp;
	const uint16_t mode = farArg(0);
	const uint16_t bp = (uint16_t)(entrySp - 2);
	c.ds = kData;
	c.sp = (uint16_t)(entrySp - 0x206);          // (the 0x200 bytes of locals, then the saved di and si)
	const uint16_t ss = c.ss;
	auto addr = [&](int displacement) { return (uint16_t)(bp + displacement); };
	auto text = [&](uint16_t offset) { Call().farPtr(offset, kMessageSegment).to(kTextWindowAddEa); };

	// the names and the records of the files
	auto nameSegment = [&]() { return dataWord(kNames + 2); };
	auto nameAt = [&](int index) { return (uint16_t)(dataWord(kNames) + 0x22 * index); };
	auto recordSegment = [&]() { return dataWord(kRecords + 2); };
	auto recordAt = [&](int index) { return (uint16_t)(dataWord(kRecords) + 0x12 * index); };
	auto copyWords = [&](uint16_t toSegment, uint16_t to, uint16_t fromSegment, uint16_t from, int words) {
		for (int i = 0; i < words; i++)
			ww(toSegment, (uint16_t)(to + 2 * i), rw(fromSegment, (uint16_t)(from + 2 * i)));
	};
	auto copyPadded = [&](uint16_t to, uint16_t toSegment, uint16_t from, uint16_t fromSegment) {
		Call()(to)(toSegment)(from)(fromSegment)(0x21).to(kCopyPaddedEa);
	};
	auto copyString = [&](uint16_t to, uint16_t toSegment, uint16_t from, uint16_t fromSegment) -> uint32_t {
		return Call()(to)(toSegment)(from)(fromSegment).to(kStrcpyEa);
	};
	auto selectedText = [&]() { return (uint32_t)Call().to(kListboxSelectedEa); };
	auto copySelectedTo = [&](uint16_t to) {
		const uint32_t selected = selectedText();
		copyString(to, kData, (uint16_t)selected, (uint16_t)(selected >> 16));
	};
	auto showSelected = [&](uint16_t window) {
		Call()(window).to(kWindowTextClearEa);
		const uint32_t selected = selectedText();
		Call()(window)((uint16_t)selected)((uint16_t)(selected >> 16)).to(kTextWindowAddDirectEa);
	};

	// the end of every way out: the record of the result is finished and copied to the overlay's data
	auto finish = [&](uint16_t code) {
		Call().farPtr(kResult, kData)(code).to(kFinishEa);
	};
	auto returnRecord = [&]() {
		const uint16_t segment = dataWord(0x932E);
		copyWords(segment, 0x254, kData, kResult, 0x17);
		wb(segment, 0x254 + 0x2E, rb(kData, kResult + 0x2E));
		c.ax = 0x254;
		c.dx = kMessageSegment;
	};

	const int kFinished = 0x10000;          // (the record is ready)
	auto dialog = [&]() -> int {
		uint16_t capacity = 0x80;          // how many entries the tables can hold
		bool reselect = false;             // the file was chosen with the second selection key: the list is read again

		// how much memory there is for the tables
		const uint16_t paragraphs = (uint16_t)Call().to(kFreeParagraphsEa);
		c.ax = paragraphs;
		c.dx = 0;
		c.cx = 4;
		callRoutine(kShiftLeftEa);
		const uint16_t freeLow = c.ax;
		const int16_t freeHigh = (int16_t)c.dx;
		auto allocateTable = [&](uint16_t size, uint16_t variable) {
			const uint32_t block = Call()(size).to(kAllocateEa);
			ww(kData, variable, (uint16_t)block);
			ww(kData, (uint16_t)(variable + 2), (uint16_t)(block >> 16));
			return block != 0;
		};
		bool memoryFailed = false;
		if (freeHigh > 0 || (freeHigh == 0 && freeLow > 0x1A68)) {          // room for the 128 entries
			if (!allocateTable(0x1144, kNames) || !allocateTable(0x0900, kRecords))
				memoryFailed = true;
			else
				capacity = 0x80;
		} else if (freeHigh == 0 && freeLow >= 0x104) {          // fewer entries
			const uint32_t quotient = Call()(freeLow)((uint16_t)freeHigh)(0x34)(0).to(kLongDivideEa);
			capacity = (uint16_t)((uint16_t)quotient - 2);
			if (!allocateTable((uint16_t)(0x22 * capacity + 0x44), kNames) || !allocateTable((uint16_t)(0x12 * capacity), kRecords))
				memoryFailed = true;
		} else {
			text(0x0284);          // (not enough memory: the old tables stay)
		}
		if (memoryFailed) {
			text(0x0284);
			return 0;
		}

		uint16_t listWindow = 0, textWindow = 0, listbox = 0;
		for (;;) {          // the list of the files is read (again)
			for (int i = 0; i < 0x80; i++)
				ww(ss, addr(kLocalOrder + 2 * i), (uint16_t)(i + 1));
			Call().to(kMouseHideEa);
			wb(ss, addr(kLocalNoFiles), 1);
			ww(ss, addr(kLocalCount), 1);
			ww(ss, addr(kLocalHighest), 0);
			Call()(dataWord(kNames))(nameSegment())(kNewFileName)(kData)(0x21).to(kCopyPaddedEa);
			Call().to(kResetFontLinesEa);
			Call()(addr(kLocalPath))(ss)(kSavePattern)(kLibraryDataSegment).to(kStrcpyEa);
			Call()(addr(kLocalPath))(ss)(kPattern)(kData).to(kStrcatEa);
			if ((uint16_t)Call()(addr(kLocalPath))(ss)(0)(addr(kLocalFind))(ss).to(kFindFirstEa) == 0) {
				for (;;) {
					// sub_632F5(find record, path, record of the result, the count, the highest number, no-files flag): the arguments are copies of structures on the stack
					const uint16_t savedSp = c.sp;
					push(ss);
					push(addr(kLocalHighest));
					push(rw(ss, addr(kLocalUnknownB)));
					push(rw(ss, addr(kLocalUnknownA)));
					push(ss);
					push(addr(kLocalCount));
					c.sp = (uint16_t)(c.sp - 0x30);
					copyWords(ss, c.sp, kData, kResult, 0x17);
					wb(ss, (uint16_t)(c.sp + 0x2E), rb(kData, kResult + 0x2E));
					push(ss);
					push(addr(kLocalNoFiles));
					c.sp = (uint16_t)(c.sp - 0x2C);
					copyWords(ss, c.sp, ss, addr(kLocalFind), 0x16);
					callRoutine(kReadFilesEa);
					const uint16_t failed = c.ax;
					c.sp = savedSp;
					if (failed != 0)
						return 0;
					if ((uint16_t)Call()(addr(kLocalFind))(ss).to(kFindNextEa) != 0)
						break;
					const int16_t count = (int16_t)rw(ss, addr(kLocalCount));
					if ((int16_t)capacity <= count || count >= 0x80)
						break;
				}
			}
			if ((int16_t)capacity == (int16_t)rw(ss, addr(kLocalCount)))
				text(0x001C);          // (the list is full)
			if (rb(ss, addr(kLocalNoFiles)) != 0 && mode == 1) {          // nothing to restore
				if (reselect)
					Call().to(kClearPendingKeyEa);
				if (rb(dataWord(0x9330), 0x40C2) == 0)
					text(0x008C);
				wb(kData, kResult, 0);
				wb(kData, kResultFlag, 'N');
				wb(kData, kResultFlag + 1, 0);
				return 1;
			}

			// the names are sorted: by the date and time of the files, then by the lower case names
			const uint16_t count = rw(ss, addr(kLocalCount));
			wb(nameSegment(), (uint16_t)(nameAt(0) + 0x22 * count), 0);
			bool exchanged;
			do {
				exchanged = false;
				for (int i = 2; i < (int16_t)rw(ss, addr(kLocalCount)); i++) {
					const uint16_t recordSeg = recordSegment();
					const uint16_t older = rw(recordSeg, recordAt(i - 2)), newer = rw(recordSeg, recordAt(i - 1));
					bool swap = older < newer;
					if (older == newer)
						swap = rw(recordSeg, (uint16_t)(recordAt(i - 2) + 2)) < rw(recordSeg, (uint16_t)(recordAt(i - 1) + 2));
					if (!swap)
						continue;
					copyString(addr(kLocalTemp), ss, nameAt(i), nameSegment());
					copyString(nameAt(i), nameSegment(), nameAt(i - 1), nameSegment());
					copyString(nameAt(i - 1), nameSegment(), addr(kLocalTemp), ss);
					copyWords(ss, addr(kLocalSwap), recordSeg, recordAt(i - 2), 9);
					copyWords(recordSeg, recordAt(i - 2), recordSeg, recordAt(i - 1), 9);
					copyWords(recordSeg, recordAt(i - 1), ss, addr(kLocalSwap), 9);
					exchanged = true;
				}
			} while (exchanged);
			do {
				exchanged = false;
				for (int i = 1; (int16_t)(rw(ss, addr(kLocalCount)) - 1) > i; i++) {
					const uint16_t before = rw(ss, addr(kLocalOrder + 2 * (i - 1))), after = rw(ss, addr(kLocalOrder + 2 * i));
					uint32_t r = copyString(addr(kLocalTemp), ss, nameAt(before), nameSegment());
					Call()((uint16_t)r)((uint16_t)(r >> 16)).to(kStrlwrEa);
					r = copyString(addr(kLocalTemp2), ss, nameAt(after), nameSegment());
					Call()((uint16_t)r)((uint16_t)(r >> 16)).to(kStrlwrEa);
					if ((int16_t)Call()(addr(kLocalTemp))(ss)(addr(kLocalTemp2))(ss).to(kStrcmpEa) > 0) {
						ww(ss, addr(kLocalOrder + 2 * (i - 1)), after);
						ww(ss, addr(kLocalOrder + 2 * i), before);
						exchanged = true;
					}
				}
			} while (exchanged);

			// the windows (once) and the list box
			if (!reselect) {
				Call()(0).to(kWindowsClearEa);
				const uint16_t height = (int16_t)rw(rw(kData, 0x9332), 0x0FCE) >= 2 ? 0x1A : 0x19;
				const uint16_t title = (uint16_t)Call()(0x13)(1)(0x3C)(height).to(kAddWindowEa);
				Call()(title)(4).to(kFrameRectEa);
				Call()(rw(rw(kData, 0x9336), 0x50))(rw(rw(kData, 0x9334), 0x4C)).to(kSetTextColorEa);
				text(mode == 2 ? 0x00A8 : 0x0136);
				Call()(rw(rw(kData, 0x9336), 0x50))(0).to(kSetTextColorEa);
				textWindow = (uint16_t)Call()(0x16)(6)(0x39)(8).to(kAddWindowEa);
				Call()(textWindow)(8).to(kFrameRectEa);
				const uint16_t buttonRow = (uint16_t)(0x17 * rw(rw(kData, 0x9338), 0x38));
				Call()(0xD0)(buttonRow)(kButtonA)(kData)(0x40).to(kButtonAddEa);
				Call()(0x168)(buttonRow)(kButtonB)(kData)(0x40).to(kButtonAddEa);
			}
			listbox = (uint16_t)Call()(0x15)(9)(0x3A)(0x17)(dataWord(kNames))(nameSegment())(0)(0).to(kListboxAddEa);
			Call()(listbox)(8).to(kFrameRectEa);

			// the player picks (or types) a name
			for (bool again = true; again;) {
				again = false;
				reselect = false;
				bool clickedText = false, picked = false;
				uint16_t delayResult = 0;
				int16_t key = 0;
				wb(ss, addr(kLocalTyped), 0);
				wb(kData, kResultName, 0);
				wb(kData, kPickedName, 0);
				int typedLength = 0;
				if (rb(ss, addr(kLocalNoFiles)) != 0) {          // nothing to pick from: the name is typed
					Call()(0).to(kPrepareInputEa);
					Call()(textWindow).to(kSetActiveWindowEa);
					Call()(kResultName)(kData)(0x22)(0).to(kReadLineEa);
				} else {
					Call()(listbox).to(kSetCurrentWindowEa);
					Call()(0).to(kListboxDeltaEa);
					for (;;) {
						key = 0;
						Call()(1).to(kMouseShowEa);
						if ((uint16_t)Call()(addr(kLocalMouseX))(ss)(addr(kLocalMouseY))(ss).to(kMousePollEa) != 0) {
							Call().to(kSetDelayExpiryEa);
							delayResult = (uint16_t)Call().to(kInterruptableDelayEa);
							Call()(rw(ss, addr(kLocalMouseX)))(rw(ss, addr(kLocalMouseY)))(addr(kLocalRegionWindow))(ss)(addr(kLocalRegionPart))(ss)(addr(kLocalRegionKind))(ss).to(kFindRegionEa);
							const uint16_t kind = rw(ss, addr(kLocalRegionKind));
							const uint16_t region = rw(ss, addr(kLocalRegionWindow));
							if (kind == 4) {          // a click in the list
								key = (int16_t)(uint16_t)Call()(region)(rw(ss, addr(kLocalRegionPart)))(rw(ss, addr(kLocalMouseY))).to(kListboxMouseDownEa);
								if (key == 0x20)
									key = 0x200;
							} else if (kind == 5) {          // a button (the region part 2 is Ok, the other Cancel)
								Call()(region)(rw(ss, addr(kLocalRegionPart))).to(kIconDrawButtonEa);
								key = rw(ss, addr(kLocalRegionPart)) == 2 ? 0x0D : 0x1B;
							} else if (region == textWindow && mode == 2) {          // a click in the text window of the save prompt
								clickedText = true;
							}
						}
						if ((uint16_t)Call().to(kKeyPendingEa) != 0) {
							Call().to(kMouseHideEa);
							key = (int16_t)(uint16_t)Call().to(kReadKeyEa);
						}
						if (key != 0 && (uint16_t)Call()((uint16_t)key).to(kListboxKeyEa) == 0 && key != 0x0D && key != 0x1B && key != 0x120) {
							if (key == 0x200) {          // a double click
								if (mode == 2) {
									showSelected(textWindow);
									picked = true;
								}
								if (delayResult != 0)
									key = 0x0D;
							} else if (mode == 2) {
								if (key == 0x20) {
									showSelected(textWindow);
									picked = true;
								}
							} else {          // typing searches the list
								uint8_t anything = 0;
								uint16_t matches = 0;
								if (key == 8 && typedLength > 0) {
									typedLength--;
									wb(ss, (uint16_t)(addr(kLocalTyped) + typedLength), 0);
									matches = (uint16_t)Call()(addr(kLocalOrder))(ss)(addr(kLocalTyped))(ss)(rw(ss, addr(kLocalCount))).to(kMatchTypedEa);
									anything = rb(ss, addr(kLocalTyped));
									if (matches == 0) {
										Call()(textWindow).to(kWindowTextClearEa);
										Call()(addr(kLocalTyped))(ss)(textWindow).to(kTextWindowAddDirectEa);
									}
								} else if (key >= 0x20 && key < 0x7F && typedLength < 0x21) {
									wb(ss, (uint16_t)(addr(kLocalTyped) + typedLength), (uint8_t)key);
									typedLength++;
									wb(ss, (uint16_t)(addr(kLocalTyped) + typedLength), 0);
									matches = (uint16_t)Call()(addr(kLocalOrder))(ss)(addr(kLocalTyped))(ss)(rw(ss, addr(kLocalCount))).to(kMatchTypedEa);
									if (matches == 0) {
										typedLength--;
										wb(ss, (uint16_t)(addr(kLocalTyped) + typedLength), 0);
									}
									anything = 1;
								}
								if (matches == 0 && anything != 0) {
									Call().to(kErrorBeepEa);
								} else {
									Call()(textWindow).to(kWindowTextClearEa);
									Call()(addr(kLocalTyped))(ss)(textWindow).to(kTextWindowAddDirectEa);
									Call()((uint16_t)(matches - 1)).to(kSelectEntryEa);
								}
							}
						}
						if (key != 0x0D && key != 0x1B && key != 0x120 && !clickedText) {
							if (mode != 2 || key < 0x20 || key >= 0x7F)
								continue;
						}
						break;
					}
					if (key == 0x0D) {
						copySelectedTo(kResultName);
					} else if (key == 0x1B) {
						return 0;
					} else if (key == 0x120) {
						copySelectedTo(kResultName);
						reselect = true;
						copyPadded(kPickedName, kData, kResultName, kData);
					} else {          // a character for the name
						Call()(0).to(kPrepareInputEa);
						if (!clickedText)
							Call()((uint16_t)key).to(kAddCharacterEa);
						if (picked) {
							copySelectedTo(kResultName);
							Call()(textWindow).to(kWindowTextClearEa);
						}
						Call()(textWindow).to(kSetActiveWindowEa);
						Call()(kResultName)(kData)(0x22)(picked ? 1 : 0).to(kReadLineEa);
						if (rb(kData, kResultName) == 0)
							again = true;          // (nothing was entered: the prompt starts again)
					}
				}
			}

			// the name is looked up in the list
			bool found = false;
			if (reselect) {
				wb(kData, kResult, 0);
				int i = 1;
				for (; i < (int16_t)rw(ss, addr(kLocalCount)); i++) {
					if ((uint16_t)Call()(nameAt(i))(nameSegment())(kPickedName)(kData).to(kStrcmpEa) == 0) {
						found = true;
						copyString(kResult, kData, (uint16_t)(recordAt(i) - 0x0E), recordSegment());
						break;
					}
				}
				uint16_t checked = (uint16_t)i;
				if (found)
					checked = (uint16_t)Call()(kResult)(kData).to(kStrlenEa);
				if (checked != 0 || !found) {
					Call().to(kClearPendingKeyEa);
					text(0x01C8);
					return 0;
				}
				Call()(listbox).to(kWindowDestroyEa);          // (the list is read again)
				continue;
			}
			copyPadded(kPickedName, kData, kResultName, kData);
			for (int i = 1; i < (int16_t)rw(ss, addr(kLocalCount)); i++) {
				if ((uint16_t)Call()(nameAt(i))(nameSegment())(kPickedName)(kData).to(kStrcmpEa) == 0) {
					Call()(kResultFlag)(kData)(nameAt(i))(nameSegment())(0x21).to(kCopyPaddedEa);
					found = true;
					copyString(kResult, kData, (uint16_t)(recordAt(i) - 0x0E), recordSegment());
					break;
				}
			}
			if (!found) {
				if ((int16_t)rw(ss, addr(kLocalCount)) >= (int16_t)capacity && mode == 2) {          // no room for a new file
					finish(0);
					text(0x01E5);
					return kFinished;
				}
				copyPadded(kResultFlag, kData, kPickedName, kData);
				Call()(kResult)(kData)(kNameFormat)(kData)(kSavePattern)(kLibraryDataSegment)((uint16_t)(rw(ss, addr(kLocalHighest)) + 1)).to(kSprintfEa);
			}
			return (int16_t)(int8_t)rb(kData, kResultName);
		}
	};
	const int outcome = dialog();
	if (outcome != kFinished)
		finish((uint16_t)outcome);
	returnRecord();
	c.sp = entrySp;
	returnFar(0);
}
