/* The small routines of the graphics library: the tables that point to the per-mode routines, the setters of the drawing state, the address routines of the video modes
 * (register conventions), and the clipping test.  Included by rewrite.cpp (inside its namespace, after the video helpers). */

/* ------------------------------------------------------------------ the tables of the per-mode routines */

enum {
	kClearRoutineField = 0x3A,          // in a video table entry: the far pointer to the routine that clears the screen
	kDrawRoutineField = 0x2A,           // ... the one that draws a picture (Surface_draw)
	kDraw2RoutineField = 0x2E,          // ... the other one (Surface_draw2)
	kClearReadyVariable = 0x2AFD, kDrawReadyVariable = 0x2AF9, kDraw2ReadyVariable = 0x2AFA,       // DS bytes: 1 once the pointers are set
	kVideoEntryCount = 8
};

/** stores the far pointers (offset into the segment) of one routine kind into the eight video table entries */
void fillVideoEntries(unsigned field, uint16_t segment, const uint16_t offsets[kVideoEntryCount]) {
	uint16_t entry = 0;
	const int16_t result = findVideoEntry(0, entry);
	if (result != 0)
		entry = (uint16_t)result;
	for (int i = 0; i < kVideoEntryCount; i++) {
		ww(c.ds, (uint16_t)(entry + field), offsets[i]);
		ww(c.ds, (uint16_t)(entry + field + 2), segment);
		entry = (uint16_t)(entry + kVideoEntrySize);
	}
}

/** sub_2ABB4 (Video_InitClearScreen): the routines that clear the screen in the eight video modes (sub_2AC2C, 2AC7B for the planar ones, 2ACE9) */
void initClearRoutinesRoutine(uint16_t) {
	static const uint16_t kOffsets[kVideoEntryCount] = {0x11C, 0x16B, 0x16B, 0x1D9, 0x16B, 0x16B, 0x16B, 0x16B};
	fillVideoEntries(kClearRoutineField, 0x2AB1, kOffsets);
	wb(c.ds, kClearReadyVariable, 1);
	returnFar(0);
}

/** sub_2AE22 (video_init_draw): the blit routines of the eight modes (sub_2AE9A, 2B000 for the planar ones, 2B1C6) */
void initDrawRoutinesRoutine(uint16_t) {
	static const uint16_t kOffsets[kVideoEntryCount] = {0x19A, 0x300, 0x300, 0x4C6, 0x300, 0x300, 0x300, 0x300};
	fillVideoEntries(kDrawRoutineField, 0x2AD0, kOffsets);
	wb(c.ds, kDrawReadyVariable, 1);
	returnFar(0);
}

/** sub_2B3A0 (video_init_proc2): the blit routines of Surface_draw2 */
void initDraw2RoutinesRoutine(uint16_t) {
	static const uint16_t kOffsets[kVideoEntryCount] = {0x1C8, 0x234, 0x234, 0x2C9, 0x234, 0x234, 0x234, 0x234};
	fillVideoEntries(kDraw2RoutineField, 0x2B25, kOffsets);
	wb(c.ds, kDraw2ReadyVariable, 1);
	returnFar(0);
}

/** sub_2C7A4 (Screen_setVTable): the fast line routines (in the code segment 2C66) of the eleven driver table entries */
void initDriverTableRoutine(uint16_t) {
	static const uint16_t kOffsets[11] = {0x306, 0x4E0, 0x4E0, 0x679, 0x4E0, 0x4E0, 0x4E0, 0x4E0, 0x1DC, 0x1DC, 0x1DC};
	for (int i = 0; i < 11; i++) {
		const uint16_t entry = (uint16_t)(kDriverTableOffset + i * kDriverEntrySize);
		ww(c.ds, (uint16_t)(entry + 0xC), kOffsets[i]);
		ww(c.ds, (uint16_t)(entry + 0xE), kSpanFillSeg);
	}
	wb(c.ds, kVTableReady, 1);
	returnFar(0);
}

/* ------------------------------------------------------------------ the setters of the drawing state (DS:2CEE, see ScreenState) */

enum {
	kStatePenX = 0x12, kStatePenY = 0x14, kStateClipEnabled = 0x18, kStateClipLeft = 0x1A, kStateClipTop = 0x1C, kStateClipRight = 0x1E, kStateClipBottom = 0x20,
	kStatePatternBits = 0x28, kStateLineWidth = 0x2A
};

/** sub_2BFC0(enable); retf 2: clipping is on when the argument is 1 */
void screenEnableClipRoutine(uint16_t) {
	ww(kLibraryDataSegment, kScreenStateOffset + kStateClipEnabled, farArg(0) == 1 ? 1 : 0);
	c.ax = 0;
	returnFar(2);
}

/** sub_2BFF2(bottom, right, top, left); retf 8: the clipping rectangle */
void screenSetClipRoutine(uint16_t) {
	ww(kLibraryDataSegment, kScreenStateOffset + kStateClipLeft, farArg(3));
	ww(kLibraryDataSegment, kScreenStateOffset + kStateClipTop, farArg(2));
	ww(kLibraryDataSegment, kScreenStateOffset + kStateClipRight, farArg(1));
	ww(kLibraryDataSegment, kScreenStateOffset + kStateClipBottom, farArg(0));
	c.ax = 0;
	returnFar(8);
}

/** sub_2BECC(line width, line pattern); retf 4 */
void screenSetLineStyleRoutine(uint16_t) {
	ww(kLibraryDataSegment, kScreenStateOffset + kStatePatternBits, farArg(1));
	ww(kLibraryDataSegment, kScreenStateOffset + kStateLineWidth, farArg(0));
	c.ax = 0;
	returnFar(4);
}

/** sub_2C666(y, x); retf 4: the pen position */
void screenMoveToRoutine(uint16_t) {
	ww(kLibraryDataSegment, kScreenStateOffset + kStatePenX, farArg(1));
	ww(kLibraryDataSegment, kScreenStateOffset + kStatePenY, farArg(0));
	c.ax = 0;
	returnFar(4);
}

/** sub_2C02E: is the point (ax, bx) outside the clipping rectangle?  The carry flag is set when it is (a register routine: it keeps all registers) */
void screenOutsideClipRoutine(uint16_t) {
	const int16_t x = (int16_t)c.ax, y = (int16_t)c.bx;
	const uint16_t state = kScreenStateOffset;
	c.cf = x < (int16_t)rw(kLibraryDataSegment, state + kStateClipLeft) || y < (int16_t)rw(kLibraryDataSegment, state + kStateClipTop) ||
	       x > (int16_t)rw(kLibraryDataSegment, state + kStateClipRight) || y > (int16_t)rw(kLibraryDataSegment, state + kStateClipBottom);
	returnFar(0);
}

/* ------------------------------------------------------------------ the pixel address routines of the video modes (register conventions: ax = y, bx = x) */

/** the planar modes with rowBytes bytes per row: bx = the offset of the byte with the pixel, es = A000, cl = the shift of the pixel in its byte (7 - x mod 8), ah = 1 (the
 *  routines of the original leave y * rowBytes in ax, with ah replaced) */
void planarPixelAddress(unsigned rowBytes) {
	const uint16_t y = c.ax, x = c.bx;
	const uint16_t row = (uint16_t)(y * rowBytes);
	c.bx = (uint16_t)((x >> 3) + row);
	c.es = 0xA000;
	c.cx = (uint16_t)((c.cx & 0xFF00) | (((uint8_t)x & 7) ^ 7));
	c.ax = (uint16_t)((row & 0xFF) | 0x0100);
	returnFar(0);
}
void pixelAddress80Routine(uint16_t) { planarPixelAddress(0x50); }              // sub_2B584: the 640 pixel wide modes
void pixelAddress100Routine(uint16_t) { planarPixelAddress(0x64); }             // sub_2B5B7: the 800 pixel wide mode

/** sub_2B5A5: the 320 x 200 mode with a byte per pixel: bx = x + 320 * y */
void pixelAddress320Routine(uint16_t) {
	const uint16_t swapped = (uint16_t)((c.ax >> 8) | (c.ax << 8));
	c.bx = (uint16_t)(c.bx + swapped);
	c.ax = (uint16_t)(swapped >> 2);
	c.bx = (uint16_t)(c.bx + c.ax);
	c.es = 0xA000;
	returnFar(0);
}

/** sub_2B55C: the CGA 640 x 200 mode: the even rows at B800:0, the odd ones at B800:2000, 80 bytes a row; cl and ah as for the planar modes */
void pixelAddressCgaRoutine(uint16_t) {
	uint16_t ax = c.ax, bx = c.bx;
	const uint8_t shift = (uint8_t)bx;
	ax = (uint16_t)((ax >> 8) | (ax << 8));
	bx = (uint16_t)(bx >> 1);
	ax = (uint16_t)(ax >> 1);
	bx = (uint16_t)((bx & 0x00FF) | ((((bx >> 8) + (ax & 0xFF)) & 0xFF) << 8));
	ax = (uint16_t)(ax & 0xFF00);
	bx = (uint16_t)(bx + ax);
	ax = (uint16_t)(ax >> 2);
	bx = (uint16_t)(bx + ax);
	bx = (uint16_t)(bx >> 2);
	c.bx = bx;
	c.es = 0xB800;
	c.cx = (uint16_t)((c.cx & 0xFF00) | ((shift & 7) ^ 7));
	c.ax = (uint16_t)((ax & 0xFF) | 0x0100);
	returnFar(0);
}
