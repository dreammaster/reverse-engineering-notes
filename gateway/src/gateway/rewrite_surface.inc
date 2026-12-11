/* The picture records and the routines that clear the screen or copy a rectangle of it into a picture, with their drivers for the video modes.  Included by rewrite.cpp (inside its
 * namespace, after rewrite_screen.inc). */

enum {
	kBiosCheckVariable = 0x18E2,                       // DS word: 1 = the routines refuse to work when the BIOS video mode is not the one of the video table entry
	kEntryWidth = 0x18, kEntryHeight = 0x1A, kEntryRowStride = 0x1C, kEntryVideoSegment = 0x20, kEntryPageSize = 0x22, kEntryAddressRoutine = 0x26,
	kEntryDataWords = 0x24,
	kRecordPlanes = 0x12, kRecordBits = 0x13, kRecordRowStride = 0x14, kRecordFlags = 0x16, kRecordData = 0x18, kRecordMemoryWidth = 0x2C, kRecordMemoryHeight = 0x2E,
	kRecordBytesPerRow = 0x30, kRecordEdgeMasks = 0x32, kRecordPlaneRows = 0x34,
	kRecordSignature = 0xCA00,
	kErrorWrongMode = -7, kErrorOtherKind = -6, kErrorNothing = -27,
	kClearCgaEa = 0x2AC2C, kClearPlanarDriverEa = 0x2AC7B, kClearLinearEa = 0x2ACE9,
	kReadCgaEa = 0x2B418, kReadPlanarEa = 0x2B484, kReadLinearEa = 0x2B519,
	kInitClearEa = 0x2ABB4, kInitDraw2Ea = 0x2B3A0, kSurfaceCopyEa = 0x2B6D4
};

void selfTestDriverRoutines();                       // (rewrite_drivers.inc)

/** the number of the video table entry in use, -6 when it is not a valid one */
int16_t videoIndexInUse() {
	const int16_t index = (int16_t)rw(kLibraryDataSegment, kVideoIndexVariable);
	return index >= 0 && index <= 7 ? index : (int16_t)kErrorBadMode;
}

/** true when the BIOS is in the video mode of the entry (int 10h function 0Fh) */
bool biosInModeOf(uint16_t entry) {
	c.ax = (uint16_t)((c.ax & 0xFF) | 0x0F00);
	softInt(0x10);
	return (uint8_t)c.ax == rb(kLibraryDataSegment, (uint16_t)(entry + kEntryBiosMode));
}

void setGraphicsRegister(uint8_t index, uint8_t value) {
	hwOut(0x3CE, index);
	hwOut(0x3CF, value);
}

void setSequencerRegister(uint8_t index, uint8_t value) {
	hwOut(0x3C4, index);
	hwOut(0x3C5, value);
}

/** sub_2BBBA(height, width, video mode, block offset, block segment, record offset, record segment, flags); retf 16: fills in the record of a picture of the size for the video mode
 *  (the block of memory for its pixels is the caller's); 0, or -999 when there is no such mode */
void surfaceRecordRoutine(uint16_t) {
	uint16_t arg[8];
	for (int i = 0; i < 8; i++)
		arg[i] = farArg(i);
	const uint16_t height = arg[0], width = arg[1], mode = arg[2], blockOffset = arg[3], blockSegment = arg[4], recordOffset = arg[5], recordSegment = arg[6], flags = arg[7];
	KeepRegs keep;
	uint16_t entry = 0;
	if (findVideoEntry(mode, entry) != 0) {
		c.ax = 0xFC19;
		returnFar(16);
		return;
	}
	const uint16_t lib = kLibraryDataSegment, rec = recordSegment, at = recordOffset;
	const uint8_t planes = rb(lib, (uint16_t)(entry + kEntryPlanes)), bits = rb(lib, (uint16_t)(entry + kEntryBitsPerPixel));
	ww(rec, at, kRecordSignature);
	wb(rec, (uint16_t)(at + 2), 0x65);
	wb(rec, (uint16_t)(at + 3), 0);
	ww(rec, (uint16_t)(at + 4), mode);
	ww(rec, (uint16_t)(at + 6), 0);
	ww(rec, (uint16_t)(at + 8), 0);
	ww(rec, (uint16_t)(at + kRecordMemoryWidth), width);
	ww(rec, (uint16_t)(at + 0x0A), (uint16_t)(width - 1));
	ww(rec, (uint16_t)(at + kRecordMemoryHeight), height);
	ww(rec, (uint16_t)(at + 0x0C), (uint16_t)(height - 1));
	wb(rec, (uint16_t)(at + kRecordPlanes), planes);
	ww(rec, (uint16_t)(at + kRecordPlaneRows), (uint16_t)(planes * height));
	ww(rec, (uint16_t)(at + 0x0E), rw(lib, (uint16_t)(entry + kEntryWidth)));
	ww(rec, (uint16_t)(at + 0x10), rw(lib, (uint16_t)(entry + kEntryHeight)));
	wb(rec, (uint16_t)(at + kRecordBits), bits);
	const uint32_t rowBits = (uint32_t)bits * width;                      // (a row in bytes, rounded up; the unused bits of its last byte give the masks)
	const uint16_t rowBytes = (uint16_t)((rowBits >> 3) + ((rowBits & 7) != 0 ? 1 : 0));
	ww(rec, (uint16_t)(at + kRecordBytesPerRow), rowBytes);
	ww(rec, (uint16_t)(at + kRecordRowStride), rowBytes);
	const uint8_t unused = (uint8_t)((((rowBits & 7) ^ 7) + 1) & 7);
	const uint8_t lastMask = (uint8_t)(0xFF << unused);
	ww(rec, (uint16_t)(at + kRecordEdgeMasks), (uint16_t)(((uint8_t)~lastMask << 8) | lastMask));
	ww(rec, (uint16_t)(at + kRecordFlags), flags);
	ww(rec, (uint16_t)(at + kRecordData), blockOffset);
	ww(rec, (uint16_t)(at + kRecordData + 2), blockSegment);
	ww(rec, (uint16_t)(at + 0x1C), rw(lib, (uint16_t)(entry + kEntryDataWords)));
	ww(rec, (uint16_t)(at + 0x1E), 0);
	ww(rec, (uint16_t)(at + 0x20), 0);
	c.ax = 0;
	returnFar(16);
}

/* ------------------------------------------------------------------ Video_ClearScreen */

/** what the drivers that clear the screen get to know (the frame the original's front routine builds) */
struct ClearJob {
	uint16_t videoMode;                    // the number of the video table entry
	uint16_t colour;
	uint16_t rowsInPlanes;                 // planes * height
	uint16_t height, rowStride;
	uint16_t segment, offset;              // where the page starts
};

/** sub_2AC2C: the CGA modes: the colour (2 bits for the 4 colour mode) replicated over the whole 16 KB */
void clearCga(const ClearJob &job) {
	uint16_t pattern;
	if (job.videoMode == 0) {
		pattern = (job.colour & 1) != 0 ? 0xFFFF : 0;
	} else {
		static const uint8_t kReplicated[4] = {0x00, 0x55, 0xAA, 0xFF};
		pattern = (uint16_t)(kReplicated[job.colour & 3] * 0x0101);
	}
	uint16_t at = job.offset;
	for (int i = 0; i < 0x2000; i++) {
		ww(job.segment, at, pattern);
		at = (uint16_t)(at + 2);
	}
}

/** sub_2AC7B: the planar modes: the first byte is written through write mode 2 to fill every plane, then the rest copies the latches (write mode 1) */
void clearPlanar(const ClearJob &job) {
	const uint16_t count = (uint16_t)(job.rowStride * job.height);
	if (job.segment == 0xA000 && hwPlanarReady() && hwPlanarFill(job.offset, count, (uint8_t)job.colour))
		return;
	setSequencerRegister(2, 0x0F);
	setGraphicsRegister(8, 0xFF);
	setGraphicsRegister(5, 2);
	setGraphicsRegister(3, 0);
	c.df = false;
	wb(job.segment, job.offset, (uint8_t)job.colour);
	setGraphicsRegister(5, 1);
	const uint8_t latched = rb(job.segment, job.offset);
	uint16_t at = job.offset;
	for (uint16_t i = 0; i < count; i++) {
		wb(job.segment, at, latched);
		at = (uint16_t)(at + 1);
	}
	setGraphicsRegister(3, 0);
	setGraphicsRegister(5, 0);
}

/** sub_2ACE9: the modes with a byte (or more) for each pixel: words of the colour (the same byte twice) */
void clearLinear(const ClearJob &job) {
	const uint16_t words = (uint16_t)((uint16_t)(job.rowStride * job.rowsInPlanes) >> 1);
	const uint16_t pattern = (uint16_t)(((job.colour & 0xFF) << 8) | (job.colour & 0xFF));
	uint16_t at = job.offset;
	for (uint16_t i = 0; i < words; i++) {
		ww(job.segment, at, pattern);
		at = (uint16_t)(at + 2);
	}
}

/** Video_ClearScreen(page, colour); retf 4: fills a page of the screen with a colour (or, for CGA, with the pattern of it); 0 or an error */
void videoClearScreenRoutine(uint16_t) {
	const uint16_t page = farArg(0), colour = farArg(1);
	KeepRegs keep;
	c.ds = kLibraryDataSegment;
	if (rb(kLibraryDataSegment, kClearReadyVariable) != 1)
		callRoutine(kInitClearEa);
	const uint16_t checksMode = rw(kLibraryDataSegment, kBiosCheckVariable);
	const int16_t index = videoIndexInUse();
	if (index < 0) {
		c.ax = (uint16_t)index;
		returnFar(4);
		return;
	}
	uint16_t entry = 0;
	if (findVideoEntry((uint16_t)index, entry) != 0) {
		c.ax = 0xFC19;
		returnFar(4);
		return;
	}
	if (checksMode == 1 && !biosInModeOf(entry)) {
		c.ax = 0xFFF9;
		returnFar(4);
		return;
	}
	const uint16_t lib = kLibraryDataSegment;
	ClearJob job;
	job.videoMode = (uint16_t)index;
	job.colour = colour;
	job.height = rw(lib, (uint16_t)(entry + kEntryHeight));
	job.rowsInPlanes = (uint16_t)(rb(lib, (uint16_t)(entry + kEntryPlanes)) * job.height);
	job.rowStride = rw(lib, (uint16_t)(entry + kEntryRowStride));
	job.offset = (uint16_t)(rw(lib, (uint16_t)(entry + kEntryPageSize)) * page);
	job.segment = rw(lib, (uint16_t)(entry + kEntryVideoSegment));
	const uint32_t driver = lin(rw(lib, (uint16_t)(entry + kClearRoutineField + 2)), rw(lib, (uint16_t)(entry + kClearRoutineField)));
	static const bool logCalls = getenv("GW_REWRITELOG") != 0;
	if (logCalls)
		fprintf(stderr, "[rewrite] call %lu Video_ClearScreen page %u colour %u: driver %05X%c", g_emuCalls, page, colour, (unsigned)driver, 10);
	switch (driver) {
	case kClearCgaEa: clearCga(job); break;
	case kClearPlanarDriverEa: clearPlanar(job); break;
	case kClearLinearEa: clearLinear(job); break;
	default:
		fprintf(stderr, "[rewrite] Video_ClearScreen: the clearing routine %05X is not known%c", (unsigned)driver, 10);
		break;
	}
	c.ax = 0;
	returnFar(4);
}

/* ------------------------------------------------------------------ Surface_draw2: a rectangle of the screen into a picture */

/** what the drivers of Surface_draw2 get to know (the frame the original's front routine builds) */
struct ReadJob {
	uint16_t page, left, top;
	uint16_t entry;                        // the video table entry (in the library's data segment)
	uint16_t recordSegment, recordOffset;
	uint16_t rowBytes;                     // bytes to copy for each row of each plane
	uint16_t rows;
	uint16_t screenRowStride, screenSkip, pictureSkip;
};

/** the address in the video memory of the pixel of the screen the rectangle starts at: the segment (the pixel routine of the entry sets es) and the offset (bx) */
void screenAddressOfStart(const ReadJob &job, uint16_t &segment, uint16_t &offset) {
	c.bx = job.left;
	c.ax = job.top;
	callFar(rw(kLibraryDataSegment, (uint16_t)(job.entry + kEntryAddressRoutine + 2)), rw(kLibraryDataSegment, (uint16_t)(job.entry + kEntryAddressRoutine)), 0);
	segment = c.es;
	offset = c.bx;
}

/** the byte of a bit stream that starts the given number of bits (0..7) into the word at the address */
uint8_t shiftedByte(uint16_t segment, uint16_t offset, unsigned shift) {
	const uint16_t word = rw(segment, offset);
	return (uint8_t)(((unsigned)word << shift | (unsigned)word >> (16 - shift)) & 0xFF);
}

/** sub_2B484: the planar modes: for each row the bytes of each plane one after the other (the plane is chosen with the read map select) */
void readPlanar(const ReadJob &job) {
	const uint16_t lib = kLibraryDataSegment, entry = job.entry;
	setGraphicsRegister(5, 0);
	setGraphicsRegister(4, 0);
	setGraphicsRegister(8, 0xFF);
	const unsigned shift = job.left & 7;
	uint16_t segment, offset;
	screenAddressOfStart(job, segment, offset);
	uint16_t source = (uint16_t)(rw(lib, (uint16_t)(entry + kEntryPageSize)) * job.page + offset);
	const uint8_t planes = rb(job.recordSegment, (uint16_t)(job.recordOffset + kRecordPlanes));
	uint16_t target = rw(job.recordSegment, (uint16_t)(job.recordOffset + kRecordData));
	const uint16_t targetSegment = rw(job.recordSegment, (uint16_t)(job.recordOffset + kRecordData + 2));
	c.df = false;
	unsigned plane = 0;
	uint16_t rows = job.rows;
	for (;;) {
		uint16_t at = source;
		for (uint16_t i = 0; i < job.rowBytes; i++) {
			wb(targetSegment, target, shiftedByte(segment, at, shift));
			target = (uint16_t)(target + 1);
			at = (uint16_t)(at + 1);
		}
		target = (uint16_t)(target + job.pictureSkip);
		if (++plane >= planes) {
			plane = 0;
			source = (uint16_t)(source + job.screenRowStride);
			if (--rows == 0)
				break;
		}
		setGraphicsRegister(4, (uint8_t)plane);
	}
}

/** sub_2B418: the CGA modes: the rows alternate between two banks of the video memory (the next row is 0x2000 on, or back 0x1FB0) */
void readCga(const ReadJob &job) {
	const uint16_t lib = kLibraryDataSegment, entry = job.entry;
	const unsigned shift = (unsigned)((job.left << (rb(lib, (uint16_t)(entry + kEntryBitsPerPixel)) - 1)) & 7);
	uint16_t segment, offset;
	screenAddressOfStart(job, segment, offset);
	uint16_t step = (job.top & 1) != 0 ? 0xE050 : 0x2000;
	uint16_t target = rw(job.recordSegment, (uint16_t)(job.recordOffset + kRecordData));
	const uint16_t targetSegment = rw(job.recordSegment, (uint16_t)(job.recordOffset + kRecordData + 2));
	c.df = false;
	uint16_t source = offset, rows = job.rows;
	do {
		uint16_t at = source;
		for (uint16_t i = 0; i < job.rowBytes; i++) {
			wb(targetSegment, target, shiftedByte(segment, at, shift));
			target = (uint16_t)(target + 1);
			at = (uint16_t)(at + 1);
		}
		target = (uint16_t)(target + job.pictureSkip);
		source = (uint16_t)(source + step);
		step ^= 0xC050;
	} while (--rows != 0);
}

/** sub_2B519: the modes that store the pixels the way the picture does: the rows are copied as they are */
void readLinear(const ReadJob &job) {
	uint16_t segment, offset;
	screenAddressOfStart(job, segment, offset);
	uint16_t target = rw(job.recordSegment, (uint16_t)(job.recordOffset + kRecordData));
	const uint16_t targetSegment = rw(job.recordSegment, (uint16_t)(job.recordOffset + kRecordData + 2));
	c.df = false;
	uint16_t source = offset, rows = job.rows;
	do {
		for (uint16_t i = 0; i < job.rowBytes; i++) {
			wb(targetSegment, target, rb(segment, source));
			target = (uint16_t)(target + 1);
			source = (uint16_t)(source + 1);
		}
		source = (uint16_t)(source + job.screenSkip);
		target = (uint16_t)(target + job.pictureSkip);
	} while (--rows != 0);
}

/** Surface_draw2(page, bottom, right, top, left, picture record far pointer); retf 14: copies the rectangle of the screen (clipped to the screen and the picture) into the picture;
 *  0, or an error: -999/-6 for a bad mode, -7 when the BIOS is in another mode, -6 (0xFFFA) when the picture is for another kind of display, -27 for an empty rectangle */
void surfaceReadRoutine(uint16_t) {
	const uint16_t page = farArg(0), bottom = farArg(1), right = farArg(2), top = farArg(3), left = farArg(4), recordOffset = farArg(5), recordSegment = farArg(6);
	KeepRegs keep;
	const uint16_t lib = kLibraryDataSegment;
	c.ds = lib;
	if (rb(lib, kDraw2ReadyVariable) != 1)
		callRoutine(kInitDraw2Ea);
	const uint16_t checksMode = rw(lib, kBiosCheckVariable);
	const uint16_t check[5] = {1, 0, 0, recordOffset, recordSegment};
	const uint32_t checked = callWithWords(kGetPixelOffsetEa, check, 5);
	if ((checked >> 16) == 0) {                                  // (the record is not valid: the error is in ax)
		c.ax = (uint16_t)checked;
		returnFar(14);
		return;
	}
	const int16_t index = videoIndexInUse();
	if (index < 0) {
		c.ax = (uint16_t)index;
		returnFar(14);
		return;
	}
	uint16_t entry = 0;
	if (findVideoEntry((uint16_t)index, entry) != 0) {
		c.ax = 0xFC19;
		returnFar(14);
		return;
	}
	if (checksMode == 1 && !biosInModeOf(entry)) {
		c.ax = 0xFFF9;
		returnFar(14);
		return;
	}
	if (rb(lib, (uint16_t)(entry + kEntryPlanes)) != rb(recordSegment, (uint16_t)(recordOffset + kRecordPlanes)) ||
	    rb(lib, (uint16_t)(entry + kEntryBitsPerPixel)) != rb(recordSegment, (uint16_t)(recordOffset + kRecordBits))) {
		c.ax = 0xFFFA;
		returnFar(14);
		return;
	}
	const uint16_t screenWidth = rw(lib, (uint16_t)(entry + kEntryWidth)), screenHeight = rw(lib, (uint16_t)(entry + kEntryHeight));
	if (left >= screenWidth || top >= screenHeight) {              // (nothing of the rectangle is on the screen)
		c.ax = 0;
		returnFar(14);
		return;
	}
	const uint16_t clippedRight = right < screenWidth ? right : (uint16_t)(screenWidth - 1);
	uint16_t rowBytes = rw(recordSegment, (uint16_t)(recordOffset + kRecordBytesPerRow));
	const int16_t width = (int16_t)(clippedRight - left + 1);
	if (width <= 0) {
		c.ax = 0xFFE5;
		returnFar(14);
		return;
	}
	if (width < (int16_t)rw(recordSegment, (uint16_t)(recordOffset + kRecordMemoryWidth))) {          // (a narrower rectangle than the picture: fewer bytes in a row)
		const uint32_t bits = (uint32_t)rb(lib, (uint16_t)(entry + kEntryBitsPerPixel)) * (uint16_t)width;
		rowBytes = (uint16_t)((bits >> 3) + ((bits & 7) != 0 ? 1 : 0));
	}
	const uint16_t clippedBottom = bottom < screenHeight ? bottom : (uint16_t)(screenHeight - 1);
	uint16_t rows = rw(recordSegment, (uint16_t)(recordOffset + kRecordMemoryHeight));
	const int16_t height = (int16_t)(clippedBottom - top + 1);
	if (height <= 0) {
		c.ax = 0xFFE5;
		returnFar(14);
		return;
	}
	if (height < (int16_t)rows)
		rows = (uint16_t)height;
	ReadJob job;
	job.page = page;
	job.left = left;
	job.top = top;
	job.entry = entry;
	job.recordSegment = recordSegment;
	job.recordOffset = recordOffset;
	job.rowBytes = rowBytes;
	job.rows = rows;
	job.screenRowStride = rw(lib, (uint16_t)(entry + kEntryRowStride));
	job.screenSkip = (uint16_t)(job.screenRowStride - rowBytes);
	job.pictureSkip = (uint16_t)(rw(recordSegment, (uint16_t)(recordOffset + kRecordRowStride)) - rowBytes);
	const uint32_t driver = lin(rw(lib, (uint16_t)(entry + kDraw2RoutineField + 2)), rw(lib, (uint16_t)(entry + kDraw2RoutineField)));
	static const bool logCalls = getenv("GW_REWRITELOG") != 0;
	if (logCalls)
		fprintf(stderr, "[rewrite] call %lu Surface_draw2 page %u: %u,%u to %u,%u: driver %05X%c", g_emuCalls, page, left, top, right, bottom, (unsigned)driver, 10);
	switch (driver) {
	case kReadCgaEa: readCga(job); break;
	case kReadPlanarEa: readPlanar(job); break;
	case kReadLinearEa: readLinear(job); break;
	default:
		fprintf(stderr, "[rewrite] Surface_draw2: the routine %05X is not known%c", (unsigned)driver, 10);
		break;
	}
	c.ax = 0;
	returnFar(14);
}

/* ------------------------------------------------------------------ the comparison of the translated routines with the rewrites (GW_SELFTEST=1) */

/** runs the body once with the translated routines and once with the rewrites from the same state of the machine and compares what it returns, the memory (all but the dead part of the
 *  stack), the video memory and the registers of the video hardware */
class RunComparer {
public:
	RunComparer() : _memory(g_mem, g_mem + kImageSize), _video(hwVideoSize()), _cases(0), _failures(0), _changed(0), _hashOn(g_hashOn), _hashVideo(g_hashVideo) { hwVideoSave(&_video[0]); }
	~RunComparer() {
		std::copy(_memory.begin(), _memory.end(), g_mem);
		hwVideoRestore(&_video[0]);
		g_hashOn = _hashOn;
		g_hashVideo = _hashVideo;
	}
	void run(const char *label, int detail, const std::function<uint32_t()> &body) {
		uint32_t result[2];
		uint64_t hash[2];
		std::vector<uint8_t> after[2], videoAfter[2];
		const Cpu savedCpu = c;
		for (int run = 0; run < 2; run++) {
			std::copy(_memory.begin(), _memory.end(), g_mem);
			hwVideoRestore(&_video[0]);
			setGraphicsRegister(5, 0);
			setGraphicsRegister(3, 0);
			setGraphicsRegister(8, 0xFF);
			setGraphicsRegister(4, 0);
			setGraphicsRegister(1, 0);
			setGraphicsRegister(7, 0x0F);
			setSequencerRegister(2, 0x0F);
			g_rewriteSuspended = run == 0;
			g_hashOn = true;                              // (the traces of the game compare every write to memory: so does this)
			g_hashVideo = true;
			g_hashVal = 1;
			result[run] = body();
			g_rewriteSuspended = false;
			hash[run] = hwVideoHash() ^ g_hashVal;
			after[run].assign(g_mem, g_mem + kImageSize);
			const uint32_t deadEnd = lin(c.ss, c.sp), deadStart = deadEnd > 0x300 ? deadEnd - 0x300 : 0;
			std::fill(after[run].begin() + deadStart, after[run].begin() + deadEnd, 0);
			videoAfter[run].resize(_video.size());
			hwVideoSave(&videoAfter[run][0]);
			c = savedCpu;
		}
		_cases++;
		if (after[1] != _memory || videoAfter[1] != _video)
			_changed++;
		if (result[0] != result[1] || hash[0] != hash[1] || after[0] != after[1] || videoAfter[0] != videoAfter[1]) {
			size_t first = 0;
			while (first < after[0].size() && after[0][first] == after[1][first])
				first++;
			size_t video = 0;
			while (video < videoAfter[0].size() && videoAfter[0][video] == videoAfter[1][video])
				video++;
			if (_failures < 12 && getenv("GW_SELFTEST_DETAIL"))
				for (size_t i = 0, shown = 0; i < after[0].size() && shown < 8; i++)
					if (after[0][i] != after[1][i]) {
						fprintf(stderr, "[selftest]   memory %05X: before %02X, translated %02X, rewrite %02X%c", (unsigned)i, _memory[i], after[0][i], after[1][i], 10);
						shown++;
					}
			if (_failures < 12 && getenv("GW_SELFTEST_DETAIL"))
				for (int run = 0; run < 2; run++) {
					size_t n = 0, lo = 0, hi = 0;
					for (size_t i = 0; i < after[run].size(); i++)
						if (after[run][i] != _memory[i]) {
							if (n++ == 0)
								lo = i;
							hi = i;
						}
					fprintf(stderr, "[selftest]   %s run changed %u bytes between %05X and %05X%c", run == 0 ? "translated" : "rewrite", (unsigned)n, (unsigned)lo, (unsigned)hi, 10);
					size_t start = 0, last = 0;
					bool open = false;
					for (size_t i = 0; i <= after[run].size(); i++) {
						const bool changedHere = i < after[run].size() && after[run][i] != _memory[i];
						if (changedHere) {
							if (!open || i - last > 64) {
								if (open)
									fprintf(stderr, "[selftest]     range %05X-%05X%c", (unsigned)start, (unsigned)last, 10);
								start = i;
								open = true;
							}
							last = i;
						}
					}
					if (open)
						fprintf(stderr, "[selftest]     range %05X-%05X%c", (unsigned)start, (unsigned)last, 10);
				}
			if (_failures < 12)
				fprintf(stderr, "[selftest] %s differs (case %d, detail %d): result %08X/%08X, registers+planes %s, memory %s (first at %05X), video %s (first at %05X)%c", label, _cases - 1, detail,
				        (unsigned)result[0], (unsigned)result[1], hash[0] != hash[1] ? "differ" : "same", after[0] != after[1] ? "differs" : "same", (unsigned)first, videoAfter[0] != videoAfter[1] ? "differs" : "same",
				        (unsigned)video, 10);
			_failures++;
		}
	}
	int cases() const { return _cases; }
	int failures() const { return _failures; }
	int changed() const { return _changed; }

private:
	std::vector<uint8_t> _memory, _video;
	int _cases, _failures, _changed;
	bool _hashOn, _hashVideo;
};

class SelfTestRandom {
public:
	SelfTestRandom() : _s(98765) {}
	unsigned next(unsigned n) {
		_s = _s * 1103515245u + 12345u;
		return (_s >> 16) % n;
	}

private:
	uint32_t _s;
};

/** GW_SELFTEST=1: the record, clear and read routines in each of the video modes, with random sizes and contents */
void selfTestSurfaceRoutines() {
	static bool done = false;
	if (done)
		return;
	done = true;
	RunComparer t;
	SelfTestRandom rng;
	const uint16_t savedIndex = rw(kLibraryDataSegment, kVideoIndexVariable), savedChecks = rw(kLibraryDataSegment, kBiosCheckVariable);
	const uint16_t recordSegment = 0xFB00, dataSegment = 0xD000;                    // (a data segment that does not wrap around the 1 MB limit)
	for (int trial = 0; trial < 160; trial++) {
		const uint16_t mode = (uint16_t)(trial % 9);                   // (8 is no mode)
		const uint16_t width = (uint16_t)(1 + rng.next(trial % 5 == 0 ? 700 : 120)), height = (uint16_t)(1 + rng.next(trial % 7 == 0 ? 400 : 60));
		const uint16_t flags = (uint16_t)rng.next(3);
		t.run("surface record", mode, [&]() {
			const uint16_t args[8] = {height, width, mode, 0x0010, dataSegment, 0, recordSegment, flags};
			return callWithWords(kFillSurfaceRecordEa, args, 8) & 0xFFFF;                 // (dx is not a result)
		});
		if (mode > 7)
			continue;
		const uint16_t page = (uint16_t)rng.next(2), colour = (uint16_t)rng.next(256);
		t.run("Video_ClearScreen", mode, [&]() {
			ww(kLibraryDataSegment, kVideoIndexVariable, mode);
			ww(kLibraryDataSegment, kBiosCheckVariable, 0);
			const uint16_t args[2] = {page, colour};
			return callWithWords(0x2AB1C, args, 2) & 0xFFFF;
		});
		const uint32_t seed = rng.next(1000000);
		const uint16_t left = (uint16_t)rng.next(trial % 3 == 0 ? 700 : 100), top = (uint16_t)rng.next(trial % 3 == 0 ? 400 : 60);
		const uint16_t right = (uint16_t)(left + rng.next(trial % 4 == 0 ? 700 : 150)), bottom = (uint16_t)(top + rng.next(trial % 4 == 0 ? 400 : 90));
		t.run("Surface_draw2", mode, [&]() {
			ww(kLibraryDataSegment, kVideoIndexVariable, mode);
			ww(kLibraryDataSegment, kBiosCheckVariable, 0);
			const uint16_t make[8] = {height, width, mode, 0x0010, dataSegment, 0, recordSegment, flags};
			g_rewriteSuspended = true;
			callWithWords(kFillSurfaceRecordEa, make, 8);
			g_rewriteSuspended = false;
			SelfTestRandom fill;
			for (uint32_t i = 0; i < 0x10000; i++)
				g_mem[lin(dataSegment, (uint16_t)i)] = 0xEE;
			uint32_t s = seed;
			for (uint32_t plane = 0; plane < 4; plane++)
				for (uint32_t i = 0; i < 0x2800; i++) {
					s = s * 1103515245u + 12345u;
					wb(0xA000, (uint16_t)(plane * 0x2800 + i), (uint8_t)(s >> 16));
				}
			const uint16_t args[7] = {page, bottom, right, top, left, 0, recordSegment};
			const uint32_t r = callWithWords(0x2B256, args, 7) & 0xFFFF;
			uint32_t sum = 0;
			for (uint32_t i = 0; i < 0x10000; i++)
				sum = sum * 31 + g_mem[lin(dataSegment, (uint16_t)i)];
			return r ^ sum;
		});
	}
	for (int trial = 0; trial < 240; trial++) {                      // (Surface_draw in the modes of the CGA and the linear drivers)
		const uint16_t mode = (trial & 1) != 0 ? 3 : 0;
		const uint16_t width = (uint16_t)(1 + rng.next(trial % 5 == 0 ? 700 : 150)), height = (uint16_t)(1 + rng.next(trial % 7 == 0 ? 300 : 40));
		const uint16_t x = (uint16_t)((int)rng.next(trial % 3 == 0 ? 800 : 300) - 60), y = (uint16_t)((int)rng.next(trial % 3 == 0 ? 450 : 100) - 20);
		const uint16_t function = (uint16_t)(trial / 2 % 4), page = (uint16_t)rng.next(2);
		const uint32_t seed = rng.next(1000000);
		t.run("Surface_draw (CGA and linear)", mode * 4 + function, [&]() {
			ww(kLibraryDataSegment, kVideoIndexVariable, mode);
			ww(kLibraryDataSegment, kBiosCheckVariable, 0);
			const uint16_t make[8] = {height, width, mode, 0x0010, dataSegment, 0, recordSegment, 0};
			g_rewriteSuspended = true;
			callWithWords(kFillSurfaceRecordEa, make, 8);
			g_rewriteSuspended = false;
			uint32_t s = seed;
			for (uint32_t i = 0; i < 0x10000; i++) {
				s = s * 1103515245u + 12345u;
				g_mem[lin(dataSegment, (uint16_t)i)] = (uint8_t)(s >> 16);
			}
			uint16_t entry = 0;
			findVideoEntry(mode, entry);
			const uint16_t videoSegment = rw(kLibraryDataSegment, (uint16_t)(entry + kEntryVideoSegment));
			for (uint32_t i = 0; i < 0x8000; i++) {
				s = s * 1103515245u + 12345u;
				wb(videoSegment, (uint16_t)i, (uint8_t)(s >> 16));
			}
			const uint16_t args[6] = {page, y, x, function, 0, recordSegment};
			return callWithWords(0x2AD0E, args, 6) & 0xFFFF;
		});
	}
	for (int trial = 0; trial < 400; trial++) {                      // (sub_2B6D4: pictures of each mode copied into each other, sometimes the same picture)
		const uint16_t mode = (uint16_t)(trial % 8);
		const uint16_t width = (uint16_t)(1 + rng.next(60)), height = (uint16_t)(1 + rng.next(60));
		const bool same = trial % 5 == 0;
		const uint16_t function = (uint16_t)rng.next(4);
		const uint32_t seed = rng.next(1000000);
		const uint16_t srcFast0 = (uint16_t)rng.next(height + 3), srcFast1 = (uint16_t)(srcFast0 + rng.next(50)), srcSlow0 = (uint16_t)rng.next(width + 3), srcSlow1 = (uint16_t)(srcSlow0 + rng.next(50));
		const uint16_t dstSlow = (uint16_t)rng.next(width + 3), dstFast = (uint16_t)rng.next(height + 3);
		t.run("sub_2B6D4", mode, [&]() {
			ww(kLibraryDataSegment, kVideoIndexVariable, mode);
			ww(kLibraryDataSegment, kBiosCheckVariable, 0);
			const uint16_t source = 0xFB00, dest = same ? source : 0xFB40, sourceData = 0xD000, destData = same ? sourceData : 0xD800;
			g_rewriteSuspended = true;
			const uint16_t makeSource[8] = {height, width, mode, 0, sourceData, 0, source, 0};
			callWithWords(kFillSurfaceRecordEa, makeSource, 8);
			const uint16_t makeDest[8] = {height, width, mode, 0, destData, 0, dest, 0};
			callWithWords(kFillSurfaceRecordEa, makeDest, 8);
			g_rewriteSuspended = false;
			uint32_t s = seed;
			for (uint32_t i = 0; i < 0x10000; i++) {
				s = s * 1103515245u + 12345u;
				g_mem[lin(sourceData, (uint16_t)i)] = (uint8_t)(s >> 16);
			}
			const uint16_t args[11] = {function, dstSlow, dstFast, 0, dest, srcSlow1, srcFast1, srcSlow0, srcFast0, 0, source};
			const uint32_t r = callWithWords(kSurfaceCopyEa, args, 11) & 0xFFFF;
			uint32_t sum = 0;
			for (uint32_t i = 0; i < 0x10000; i++)
				sum = sum * 31 + g_mem[lin(destData, (uint16_t)i)];
			return r ^ sum;
		});
	}
	ww(kLibraryDataSegment, kVideoIndexVariable, savedIndex);
	ww(kLibraryDataSegment, kBiosCheckVariable, savedChecks);
	selfTestDriverRoutines();
	fprintf(stderr, "[selftest] surface records, Video_ClearScreen, Surface_draw2, Surface_draw drivers: %d cases (%d changed the machine), %d differences%c", t.cases(), t.changed(), t.failures(), 10);
}

/* ------------------------------------------------------------------ Surface_draw: a picture onto the screen (the drivers of the CGA and linear modes) */

enum { kDrawCgaEa = 0x2AE9A, kDrawLinearEa = 0x2B1C6, kFunctionCopy = 0, kFunctionAnd = 1, kFunctionOr = 2, kFunctionXor = 3 };

/** what the drivers get to know: the picture clipped to the screen (the frame the original's front routine builds) */
struct DrawJob {
	uint16_t page, x, y, function;
	uint16_t entry, pictureSegment, pictureOffset;
	uint16_t rowBytes, rows;
	uint16_t edgeMasks;                    // low byte: the mask of the last byte of a row, high byte: its complement (both the mask when the picture is cut at the screen edge)
	uint16_t pictureSkip, screenSkip;
};

uint16_t rotateRight(uint16_t value, unsigned count) {
	count &= 15;
	return count != 0 ? (uint16_t)((value >> count) | (value << (16 - count))) : value;
}

/** the address of the pixel the picture starts at: the segment (the pixel routine of the entry sets es) and the offset */
void screenAddressOf(const DrawJob &job, uint16_t &segment, uint16_t &offset) {
	c.bx = job.x;
	c.ax = job.y;
	callFar(rw(kLibraryDataSegment, (uint16_t)(job.entry + kEntryAddressRoutine + 2)), rw(kLibraryDataSegment, (uint16_t)(job.entry + kEntryAddressRoutine)), 0);
	segment = c.es;
	offset = c.bx;
}

/** sub_2B1C6: the modes with the pixels stored as in the picture: rows copied, or combined with the screen with AND, OR or XOR */
void drawLinear(const DrawJob &job) {
	uint16_t segment, offset;
	screenAddressOf(job, segment, offset);
	uint16_t source = rw(job.pictureSegment, (uint16_t)(job.pictureOffset + kRecordData));
	const uint16_t sourceSegment = rw(job.pictureSegment, (uint16_t)(job.pictureOffset + kRecordData + 2));
	c.df = false;
	uint16_t rows = job.rows;
	do {
		for (uint16_t i = 0; i < job.rowBytes; i++) {
			const uint8_t pixels = rb(sourceSegment, source);
			source = (uint16_t)(source + 1);
			switch (job.function) {
			case kFunctionCopy: wb(segment, offset, pixels); break;
			case kFunctionXor: wb(segment, offset, (uint8_t)(rb(segment, offset) ^ pixels)); break;
			case kFunctionAnd: wb(segment, offset, (uint8_t)(rb(segment, offset) & pixels)); break;
			default: wb(segment, offset, (uint8_t)(rb(segment, offset) | pixels)); break;
			}
			offset = (uint16_t)(offset + 1);
		}
		source = (uint16_t)(source + job.pictureSkip);
		offset = (uint16_t)(offset + job.screenSkip);
	} while (--rows != 0);
}

/** sub_2AE9A: the CGA modes: the rows alternate between two banks of the video memory; a picture that does not start at a byte boundary of the screen is shifted, the bits that
 *  do not belong to it are kept with masks (words, so that the shifted bits of one byte can reach into the next) */
void drawCga(const DrawJob &job) {
	const uint8_t pictureBits = rb(job.pictureSegment, (uint16_t)(job.pictureOffset + kRecordBits));
	const unsigned shift = (unsigned)(((pictureBits == 1 ? job.x : job.x << 1)) & 7);
	const uint8_t lastMask = (uint8_t)(job.edgeMasks & 0xFF);
	uint16_t segment, offset;
	screenAddressOf(job, segment, offset);
	uint16_t step = (job.y & 1) != 0 ? 0xE050 : 0x2000;
	uint16_t source = rw(job.pictureSegment, (uint16_t)(job.pictureOffset + kRecordData));
	const uint16_t sourceSegment = rw(job.pictureSegment, (uint16_t)(job.pictureOffset + kRecordData + 2));
	c.df = false;
	uint16_t rows = job.rows;
	const uint16_t middle = (uint16_t)(job.rowBytes - 1);
	const uint16_t keep = rotateRight(0xFF00, shift);
	const uint8_t tailMask = job.function == kFunctionAnd ? (uint8_t)~lastMask : lastMask;
	do {
		uint16_t at = offset;
		if (job.function == kFunctionCopy && shift == 0 && lastMask == 0xFF) {
			for (uint16_t i = 0; i < job.rowBytes; i++) {
				wb(segment, at, rb(sourceSegment, source));
				source = (uint16_t)(source + 1);
				at = (uint16_t)(at + 1);
			}
		} else {
			for (uint16_t i = 0; i < middle; i++) {
				const uint8_t pixels = rb(sourceSegment, source);
				source = (uint16_t)(source + 1);
				const uint16_t shifted = rotateRight(job.function == kFunctionAnd ? (uint16_t)(0xFF00 | pixels) : pixels, shift);
				const uint16_t old = rw(segment, at);
				switch (job.function) {
				case kFunctionCopy: ww(segment, at, (uint16_t)((old & keep) | shifted)); break;
				case kFunctionXor: ww(segment, at, (uint16_t)(old ^ shifted)); break;
				case kFunctionAnd: ww(segment, at, (uint16_t)(old & shifted)); break;
				default: ww(segment, at, (uint16_t)(old | shifted)); break;
				}
				at = (uint16_t)(at + 1);
			}
			if (job.function == kFunctionCopy) {                           // (the last byte: the bits outside the picture stay)
				const uint16_t outside = rotateRight((uint16_t)(0xFF00 | (uint8_t)~lastMask), shift);
				ww(segment, at, (uint16_t)(rw(segment, at) & outside));
			}
			uint8_t pixels = rb(sourceSegment, source);
			source = (uint16_t)(source + 1);
			pixels = job.function == kFunctionAnd ? (uint8_t)(pixels | tailMask) : (uint8_t)(pixels & tailMask);
			const uint16_t shifted = rotateRight(job.function == kFunctionAnd ? (uint16_t)(0xFF00 | pixels) : pixels, shift);
			const uint16_t old = rw(segment, at);
			switch (job.function) {
			case kFunctionXor: ww(segment, at, (uint16_t)(old ^ shifted)); break;
			case kFunctionAnd: ww(segment, at, (uint16_t)(old & shifted)); break;
			default: ww(segment, at, (uint16_t)(old | shifted)); break;       // (copy and or)
			}
		}
		source = (uint16_t)(source + job.pictureSkip);
		offset = (uint16_t)(offset + step);
		step ^= 0xC050;
	} while (--rows != 0);
}

/** Surface_draw for the modes whose blit routine is not the planar one of blit.cpp: the front routine's clipping and the driver of the entry */
void drawWithLibraryDriver(const DrawRequest &request) {
	const uint16_t lib = kLibraryDataSegment, entry = request.entry, ps = request.pictureSegment, po = request.pictureOffset;
	if (request.blitRoutine != kDrawCgaEa && request.blitRoutine != kDrawLinearEa) {
		fprintf(stderr, "[rewrite] Surface_draw: the blit routine %05X is not known%c", (unsigned)request.blitRoutine, 10);
		return;
	}
	DrawJob job;
	job.page = request.page;
	job.x = request.x;
	job.y = request.y;
	job.function = request.function;
	job.entry = entry;
	job.pictureSegment = ps;
	job.pictureOffset = po;
	job.edgeMasks = rw(ps, (uint16_t)(po + kRecordEdgeMasks));
	job.rowBytes = rw(ps, (uint16_t)(po + kRecordBytesPerRow));
	const int16_t columns = (int16_t)(rw(lib, (uint16_t)(entry + kEntryWidth)) - request.x);
	if (columns <= 0)
		return;
	if (columns < (int16_t)rw(ps, (uint16_t)(po + kRecordMemoryWidth))) {          // (the picture reaches over the right edge of the screen: fewer bytes, and a mask for the last)
		const uint32_t bits = (uint32_t)rb(lib, (uint16_t)(entry + kEntryBitsPerPixel)) * (uint16_t)columns;
		job.rowBytes = (uint16_t)((bits >> 3) + ((bits & 7) != 0 ? 1 : 0));
		const uint8_t unused = (uint8_t)((((bits & 7) ^ 7) + 1) & 7);
		const uint8_t mask = (uint8_t)(0xFF << unused);
		job.edgeMasks = (uint16_t)((mask << 8) | mask);
	}
	const int16_t lines = (int16_t)(rw(lib, (uint16_t)(entry + kEntryHeight)) - request.y);
	if (lines <= 0)
		return;
	job.rows = rw(ps, (uint16_t)(po + kRecordMemoryHeight));
	if (lines < (int16_t)job.rows)
		job.rows = (uint16_t)lines;
	job.pictureSkip = (uint16_t)(rw(ps, (uint16_t)(po + kRecordRowStride)) - job.rowBytes);
	job.screenSkip = (uint16_t)(rw(lib, (uint16_t)(entry + kEntryRowStride)) - job.rowBytes);
	if (request.blitRoutine == kDrawCgaEa)
		drawCga(job);
	else
		drawLinear(job);
}

/* ------------------------------------------------------------------ sub_2B6D4: a rectangle of one picture into another */

enum {
	kCopyFunctionXor = 3, kCopyFunctionAnd = 1, kCopyFunctionOr = 2,         // (0 replaces)
	kRecordFastLimit = 0x0A, kRecordSlowLimit = 0x0C,                        // the last valid number in the two directions of a picture (the one the bits of a row are packed in, the other)
	kRecordStateWords = 0x28
};

/** stores the source byte combined with the byte at the destination: replace (only the bits of the mask; the first and last byte of a row are done with an AND and then an OR, the ones in between
 *  are stored as they are), AND, OR or XOR (the same writes as the original makes, since the traces compare them) */
void storeCombined(uint16_t segment, uint16_t offset, unsigned function, uint8_t source, uint8_t mask, bool middle) {
	const uint8_t old = rb(segment, offset);
	switch (function) {
	case kCopyFunctionXor: wb(segment, offset, (uint8_t)(old ^ (source & mask))); break;
	case kCopyFunctionAnd: wb(segment, offset, (uint8_t)(old & (source | ~mask))); break;
	case kCopyFunctionOr: wb(segment, offset, (uint8_t)(old | (source & mask))); break;
	default:
		if (middle) {
			wb(segment, offset, source);
		} else {
			wb(segment, offset, (uint8_t)(old & ~mask));
			wb(segment, offset, (uint8_t)(rb(segment, offset) | (source & mask)));
		}
		break;
	}
}

/** the part of sub_2B6D4 after the arguments were looked at: returns 0 or the error */
int16_t surfaceCopyBody(const uint16_t *a) {
	const unsigned function = a[0];
	const uint16_t dstSlow = a[1], dstFast = a[2], dstOffset = a[3], dstSegment = a[4];
	uint16_t srcSlowEnd = a[5], srcFastEnd = a[6];
	const uint16_t srcSlowStart = a[7], srcFastStart = a[8], srcOffset = a[9], srcSegment = a[10];
	if (rb(srcSegment, (uint16_t)(srcOffset + kRecordPlanes)) != rb(dstSegment, (uint16_t)(dstOffset + kRecordPlanes)))
		return (int16_t)0xFFFA;
	const uint8_t bits = rb(srcSegment, (uint16_t)(srcOffset + kRecordBits));
	if (bits != rb(dstSegment, (uint16_t)(dstOffset + kRecordBits)))
		return (int16_t)0xFFFA;
	uint16_t limit = rw(srcSegment, (uint16_t)(srcOffset + kRecordFastLimit));
	if (limit < srcFastStart)
		return (int16_t)0xFFE5;
	if (limit < srcFastEnd)
		srcFastEnd = limit;
	if (rw(dstSegment, (uint16_t)(dstOffset + kRecordFastLimit)) < dstFast)
		return (int16_t)0xFFE5;
	uint16_t fastCount = (uint16_t)(srcFastEnd - srcFastStart + 1);                    // how many are copied in the packed direction
	{
		const uint16_t room = (uint16_t)(rw(dstSegment, (uint16_t)(dstOffset + kRecordFastLimit)) - dstFast + 1);
		if (fastCount > room)
			fastCount = room;
	}
	const uint16_t totalBits = (uint16_t)(fastCount * bits);
	uint16_t bytesPerRow = (uint16_t)(totalBits / 8);
	uint16_t partialFlag = 0;
	if (totalBits % 8 != 0) {
		bytesPerRow++;
		partialFlag = 1;
	}
	uint16_t sourceBytes = bytesPerRow, destBytes = bytesPerRow;
	uint16_t sourceReads = 1, middleBytes = (uint16_t)(bytesPerRow - 1), extraRead = partialFlag;
	limit = rw(srcSegment, (uint16_t)(srcOffset + kRecordSlowLimit));
	if (limit < srcSlowStart)
		return (int16_t)0xFFE5;
	if (limit < srcSlowEnd)
		srcSlowEnd = limit;
	const uint16_t dstSlowLimit = rw(dstSegment, (uint16_t)(dstOffset + kRecordSlowLimit));
	if (dstSlow > dstSlowLimit)
		return (int16_t)0xFFE5;
	if ((uint16_t)(dstSlow + (srcSlowEnd - srcSlowStart)) > dstSlowLimit)
		srcSlowEnd = (uint16_t)(dstSlowLimit - dstSlow + srcSlowStart);
	const uint8_t planes = rb(srcSegment, (uint16_t)(srcOffset + kRecordPlanes));
	uint16_t rowsLeft = (uint16_t)((uint16_t)(srcSlowEnd - srcSlowStart + 1) * planes);
	const uint16_t flags = rw(srcSegment, (uint16_t)(srcOffset + kRecordFlags));
	const bool bigSurface = flags == rw(dstSegment, (uint16_t)(dstOffset + kRecordFlags)) && flags != 0;     // (pictures of more than 64 KB: the segment is advanced at 0x8000)
	const uint16_t srcLimit = bigSurface ? 0x8000 : 0, dstLimit = bigSurface ? 0x8000 : 0;
	uint8_t firstMask = 0xFF, lastMask = 0;
	uint16_t shift = 0;
	if (bits != 8) {                                               // (pictures with the pixels packed in a byte: the masks of the first and last byte and the shift between source and destination)
		const uint16_t dstBitOffset = (uint16_t)((uint16_t)(dstFast * bits) & 7);
		firstMask = (uint8_t)(0xFF >> dstBitOffset);
		uint16_t firstBits = (uint16_t)(8 - dstBitOffset);
		lastMask = (uint8_t)~(0xFF >> (((uint16_t)(dstFast * bits) + totalBits) & 7));
		if (!((int16_t)firstBits < (int16_t)totalBits)) {            // (everything is in the first byte)
			firstBits = totalBits;
			if (lastMask != 0) {
				firstMask &= lastMask;
				lastMask = 0;
			}
		}
		shift = (uint16_t)(((uint16_t)(dstFast - srcFastStart) * bits) & 7);
		sourceReads = 1;
		if ((int16_t)((uint16_t)(srcFastStart * bits) & 7) > (int16_t)dstBitOffset)
			sourceReads = 2;
		const uint16_t rest = (uint16_t)(totalBits - firstBits);
		middleBytes = (uint16_t)(rest / 8);
		const uint16_t restBits = (uint16_t)(rest % 8);
		if (restBits == 0)
			lastMask = 0;
		extraRead = restBits > shift ? 1 : 0;
		sourceBytes = (uint16_t)(sourceReads + middleBytes + extraRead);
		destBytes = (uint16_t)(middleBytes + 1 + (lastMask != 0 ? 1 : 0));
	}
	const uint16_t sourceSkip = (uint16_t)(rw(srcSegment, (uint16_t)(srcOffset + kRecordRowStride)) - sourceBytes);
	const uint16_t destSkip = (uint16_t)(rw(dstSegment, (uint16_t)(dstOffset + kRecordRowStride)) - destBytes);
	// where the rectangle starts in both pictures
	const uint16_t from[5] = {1, srcSlowStart, srcFastStart, srcOffset, srcSegment};
	uint32_t address = callWithWords(kGetPixelOffsetEa, from, 5);
	if ((address >> 16) == 0)
		return (int16_t)address;
	uint16_t sSeg = (uint16_t)(address >> 16), src = (uint16_t)address;
	const uint16_t to[5] = {1, dstSlow, dstFast, dstOffset, dstSegment};
	address = callWithWords(kGetPixelOffsetEa, to, 5);
	if ((address >> 16) == 0)
		return (int16_t)address;
	uint16_t dSeg = (uint16_t)(address >> 16), dst = (uint16_t)address;
	uint16_t pair = 0;                                             // (ah: the byte before, al: the one now)
	uint8_t previous = 0;                                          // ch
	for (;;) {
		// the first byte of the row
		if (sourceReads != 1) {
			pair = (uint16_t)(rb(sSeg, src) * 0x0101);
			src = (uint16_t)(src + 1);
			if (src == srcLimit)
				sSeg = (uint16_t)(sSeg + 0x1000);
		}
		uint8_t current = rb(sSeg, src);
		src = (uint16_t)(src + 1);
		previous = current;
		pair = (uint16_t)((pair & 0xFF00) | current);
		pair = rotateRight(pair, shift);
		storeCombined(dSeg, dst, function, (uint8_t)pair, firstMask, false);
		dst = (uint16_t)(dst + 1);
		// the bytes in between
		for (uint16_t i = 0; i < middleBytes; i++) {
			if (dst == dstLimit)
				dSeg = (uint16_t)(dSeg + 0x1000);
			if (src == srcLimit)
				sSeg = (uint16_t)(sSeg + 0x1000);
			const uint8_t next = rb(sSeg, src);
			src = (uint16_t)(src + 1);
			pair = (uint16_t)((previous << 8) | next);
			previous = next;
			pair = rotateRight(pair, shift);
			storeCombined(dSeg, dst, function, (uint8_t)pair, 0xFF, true);
			dst = (uint16_t)(dst + 1);
		}
		// the last byte, when only some of its bits belong to the rectangle
		if (lastMask != 0) {
			if (dst == dstLimit)
				dSeg = (uint16_t)(dSeg + 0x1000);
			if (extraRead != 0) {
				if (src == srcLimit)
					sSeg = (uint16_t)(sSeg + 0x1000);
				pair = (uint16_t)((pair & 0xFF00) | rb(sSeg, src));
				src = (uint16_t)(src + 1);
			}
			pair = (uint16_t)((previous << 8) | (pair & 0xFF));
			pair = rotateRight(pair, shift);
			storeCombined(dSeg, dst, function, (uint8_t)pair, lastMask, false);
			dst = (uint16_t)(dst + 1);
		}
		if (--rowsLeft == 0)
			return 0;
		if (dst == dstLimit)
			dSeg = (uint16_t)(dSeg + 0x1000);
		if (src == srcLimit)
			sSeg = (uint16_t)(sSeg + 0x1000);
		const uint32_t nextSource = (uint32_t)src + sourceSkip;
		src = (uint16_t)nextSource;
		if ((nextSource >> 16) != 0 || (srcLimit != 0 && src >= srcLimit))
			sSeg = (uint16_t)(sSeg + 0x1000);
		const uint32_t nextDest = (uint32_t)dst + destSkip;
		dst = (uint16_t)nextDest;
		if ((nextDest >> 16) != 0 || (dstLimit != 0 && dst >= dstLimit))
			dSeg = (uint16_t)(dSeg + 0x1000);
	}
}

/** sub_2B6D4(function, dest x, dest y, dest record far pointer, source bottom, source right, source top, source left, source record far pointer); retf 22: copies a rectangle of
 *  one picture into another with a function (0 replace, 1 AND, 2 OR, 3 XOR); 0, or -6 when the pictures are of different kinds, -27 for a rectangle outside */
void surfaceCopyRoutine(uint16_t) {
	uint16_t a[11];
	for (int i = 0; i < 11; i++)
		a[i] = farArg(i);
	KeepRegs keep;
	c.ds = kLibraryDataSegment;
	const int16_t result = surfaceCopyBody(a);
	// (whatever happened, the pictures are left with their state words as the original does)
	ww(a[10], (uint16_t)(a[9] + kRecordStateWords), 0);
	ww(a[10], (uint16_t)(a[9] + kRecordStateWords + 2), 4);
	ww(a[4], (uint16_t)(a[3] + kRecordStateWords), 0);
	ww(a[4], (uint16_t)(a[3] + kRecordStateWords + 2), 4);
	c.ax = (uint16_t)result;
	returnFar(22);
}
