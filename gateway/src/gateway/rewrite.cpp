/* Routines of the original's assembly code that were rewritten as readable C++ (the rest runs as the translation of reversing/asm2cpp.py).
 *
 * A rewritten routine is entered like a translated one (the registers and the stack as the caller left them, the return address on top) and leaves the same way:
 * the adapters here read the arguments from the stack, call the readable code and set the results.  kRewriteTable lists them with the registers that count as
 * results (logMask) and the memory that is only scratch (the work area of the routine, which the readable code does not keep): the comparison of a run that uses the
 * rewrites with one that does not (GW_NOREWRITE=1, see cpu86.cpp: GW_EMUHASH) looks at those and nothing else.
 */
#include "gateway/cpu86_ops.h"
#include "gateway/dcl.h"
#include "gateway/screen.h"
#include "gateway/blit.h"
#include "gateway/palette.h"
#include "gateway/scroll.h"
#include "gateway/opl2.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <functional>

namespace GW {

namespace {

/** the arguments of a far routine: the words above the return address (ip, cs) */
inline uint16_t farArg(int index) {
	return rw(c.ss, (uint16_t)(c.sp + 4 + 2 * index));
}
/** `retf n` */
inline void returnFar(unsigned argBytes) {
	c.ip = pop();
	c.cs = pop();
	c.sp = (uint16_t)(c.sp + argBytes);
}

/** a call of a far routine with arguments that are already pushed (the callee removes them); its result is in c.ax */
inline void callFarCallback(uint16_t seg, uint16_t off) {
	callFar(seg, off, 0);
}

/* ------------------------------------------------------------------ the picture decoder (sub_2142A) */

enum {
	kDecoderIoBuffer = 0x221E,          // the buffer behind the work area's tables where the read callback puts the compressed bytes
	kDecoderOutBuffer = 0x101A,         // where the original keeps the second half of its window: the write callback gets the data from here
	kDecoderSizeWord = 0x0E,            // the size the read callback is told, in the work area
	kDecoderWorkArea = 0x3200,          // size of the work area (state, window, tables) behind the pointer that the caller passes
	kDecoderStateAddress = 0xC8698      // dword_C8698: the pointer to the work area (the interpreted routines used it as a global)
};

/** the compressed data comes from the read callback, which fills a buffer in the work area; the code segment of the decoder holds the tables */
class EmulatedSource : public DclSource {
public:
	EmulatedSource(uint16_t seg, uint16_t off, uint16_t cbSeg, uint16_t cbOff) : _seg(seg), _off(off), _cbSeg(cbSeg), _cbOff(cbOff) {}
	virtual uint16_t read(uint8_t *buffer, uint16_t maxSize) {
		ww(_seg, (uint16_t)(_off + kDecoderSizeWord), maxSize);
		push(_seg);
		push((uint16_t)(_off + kDecoderIoBuffer));
		push(_seg);
		push((uint16_t)(_off + kDecoderSizeWord));
		callFarCallback(_cbSeg, _cbOff);
		uint16_t n = c.ax;
		if (n > maxSize)
			n = maxSize;
		for (uint16_t i = 0; i < n; i++)
			buffer[i] = rb(_seg, (uint16_t)(_off + kDecoderIoBuffer + i));
		return n;
	}

private:
	uint16_t _seg, _off, _cbSeg, _cbOff;
};

/** the decompressed data goes to the write callback, which takes it from a buffer in the work area and gets its size through a pointer to a word on the stack */
class EmulatedSink : public DclSink {
public:
	EmulatedSink(uint16_t seg, uint16_t off, uint16_t cbSeg, uint16_t cbOff) : _seg(seg), _off(off), _cbSeg(cbSeg), _cbOff(cbOff) {}
	virtual void write(const uint8_t *data, uint16_t size) {
		for (uint16_t i = 0; i < size; i++)
			wb(_seg, (uint16_t)(_off + kDecoderOutBuffer + i), data[i]);
		push(size);                          // the size word the callee gets a pointer to
		uint16_t sizeAt = c.sp;
		push(_seg);
		push((uint16_t)(_off + kDecoderOutBuffer));
		push(c.ss);
		push(sizeAt);
		callFarCallback(_cbSeg, _cbOff);
		c.sp = (uint16_t)(c.sp + 2);
	}

private:
	uint16_t _seg, _off, _cbSeg, _cbOff;
};

void loadTables(DclTables &t, uint16_t seg) {
	const uint32_t base = lin(seg, 0);
	::memcpy(t.literalBits, &g_mem[base + 0x15A], sizeof t.literalBits);
	for (int i = 0; i < 256; i++)
		t.literalCodes[i] = (uint16_t)(g_mem[base + 0x25A + 2 * i] | (g_mem[base + 0x25B + 2 * i] << 8));
	::memcpy(t.lengthCodeBits, &g_mem[base + 0x13A], sizeof t.lengthCodeBits);
	::memcpy(t.lengthCodes, &g_mem[base + 0x14A], sizeof t.lengthCodes);
	::memcpy(t.lengthExtraBits, &g_mem[base + 0x10A], sizeof t.lengthExtraBits);
	for (int i = 0; i < 16; i++)
		t.lengthBase[i] = (uint16_t)(g_mem[base + 0x11A + 2 * i] | (g_mem[base + 0x11B + 2 * i] << 8));
	::memcpy(t.distanceCodeBits, &g_mem[base + 0x8A], sizeof t.distanceCodeBits);
	::memcpy(t.distanceCodes, &g_mem[base + 0xCA], sizeof t.distanceCodes);
}

/** sub_2142A(work area far pointer, write callback far pointer, read callback far pointer) -> 0 or an error code (DclResult); retf 0Ch */
void pictureDecode(uint16_t) {
	const uint16_t workOff = farArg(0), workSeg = farArg(1);
	const uint16_t writeOff = farArg(2), writeSeg = farArg(3);
	const uint16_t readOff = farArg(4), readSeg = farArg(5);
	static const bool logCalls = getenv("GW_REWRITELOG") != 0;
	if (logCalls)
		fprintf(stderr, "[rewrite] PictureDecoder_decode work area %04X:%04X%c", workSeg, workOff, 10);
	ww(c.ds, 0x0778, workOff);          // dword_C8698 (DS:0778)
	ww(c.ds, 0x077A, workSeg);
	DclTables tables;
	loadTables(tables, c.cs);
	EmulatedSource source(workSeg, workOff, readSeg, readOff);
	EmulatedSink sink(workSeg, workOff, writeSeg, writeOff);
	c.ax = (uint16_t)dclExplode(tables, source, sink);
	returnFar(12);
}

void pictureDecodeScratch(uint16_t retSp, uint32_t *lo, uint32_t *hi) {
	uint16_t off = rw(c.ss, (uint16_t)(retSp + 4)), seg = rw(c.ss, (uint16_t)(retSp + 6));
	*lo = lin(seg, off);
	*hi = *lo + kDecoderWorkArea;
}

/* ------------------------------------------------------------------ the front end of the graphics library (screen.cpp) */

enum {
	kScreenStateOffset = 0x2CEE,        // DS:2CEE, the drawing state
	kPatternTableOffset = 0x2D3F,       // 12 fill patterns of 8 bytes
	kVideoModeOffset = 0x18DC,          // DS word_C97FC: the video mode (0..4), which selects the driver
	kDriverTableOffset = 0x2D9F,        // the driver tables: 0x14 bytes per video mode (the far pointer to the pixel routine at +4), ...
	kCustomDriverTableOffset = 0x2E3F,  // ... and the same for the one custom driver
	kSpanFillSeg = 0x2C66, kSpanFillOff = 0x71,     // Screen_dispatchSpanFill (0x2C6D1): draws a line with the state
	kSetVTableOff = 0x144,                          // Screen_setVTable (0x2C7A4): fills in the fast routines of the driver tables
	kVTableReady = 0x2D3D,                          // DS byte_CAC5D: 1 once the driver tables are filled in
	kLinearFillRoutine = 0x2CCD9,                   // the fast line routine of the 320 x 200 mode (sub_2CCD9)
	kPlanarFillRoutine = 0x2CB40,                   // the fast line routine of the EGA modes (sub_2CB40), which the readable code replaces
	kDriverEntrySize = 0x14, kGenericDriverIndex = 8
};

void loadState(ScreenState &s) {
	const uint8_t *p = &g_mem[lin(c.ds, kScreenStateOffset)];
	uint16_t *w = (uint16_t *)&s;
	for (int i = 0; i < kScreenStateSize / 2; i++)
		w[i] = (uint16_t)(p[2 * i] | (p[2 * i + 1] << 8));
}
void storeState(const ScreenState &s) {
	uint8_t *p = &g_mem[lin(c.ds, kScreenStateOffset)];
	const uint16_t *w = (const uint16_t *)&s;
	for (int i = 0; i < kScreenStateSize / 2; i++) {
		p[2 * i] = (uint8_t)w[i];
		p[2 * i + 1] = (uint8_t)(w[i] >> 8);
	}
}

/** the planar (EGA) frame buffer at A000:0: one byte holds 8 pixels of one plane; a pixel is combined with the pen colour by the write mode */
class EmulatedPlanarRaster : public PlanarRaster {
public:
	EmulatedPlanarRaster() : _stride(0x50), _page(0), _color(0), _function(0) {}
	uint16_t _stride;          // bytes per row
	uint16_t _page;            // offset of the page that is drawn on
	uint8_t _color;
	int _function;
	virtual void pixel(int16_t x, int16_t y) {
		hwPlanarOp((uint16_t)(((uint16_t)x >> 3) + (uint16_t)((uint16_t)y * _stride) + _page), (uint8_t)(0x80 >> (x & 7)), _color, _function);
	}
	virtual void span(int16_t y, int16_t x0, int16_t x1, uint8_t pattern) {
		const uint16_t row = (uint16_t)((uint16_t)y * _stride + _page);
		const uint16_t first = (uint16_t)((uint16_t)x0 >> 3), last = (uint16_t)((uint16_t)x1 >> 3);
		const uint8_t leftMask = (uint8_t)(0xFF >> (x0 & 7)), rightMask = (uint8_t)(0xFF << (7 - (x1 & 7)));
		if (first == last) {
			hwPlanarOp((uint16_t)(row + first), (uint8_t)(leftMask & rightMask & pattern), _color, _function);
			return;
		}
		hwPlanarOp((uint16_t)(row + first), (uint8_t)(leftMask & pattern), _color, _function);
		for (uint16_t b = (uint16_t)(first + 1); b != last; b++)
			hwPlanarOp((uint16_t)(row + b), pattern, _color, _function);
		hwPlanarOp((uint16_t)(row + last), (uint8_t)(rightMask & pattern), _color, _function);
	}
};

/** the drivers are the translated routines of the original; they read the state from the emulated memory, so it is written back before and read again after a call */
/** the offset of a pixel in the 320 x 200 mode (sub_2B5A5: x + 320 * y, with the byte swap of the original for the row) */
static uint16_t linearOffset(uint16_t x, uint16_t y) {
	const uint16_t swapped = (uint16_t)((y >> 8) | (y << 8));
	return (uint16_t)(x + swapped + (swapped >> 2));
}

/** a solid line in the 320 x 200 mode (the readable form of sub_2CCD9, which the original uses when the write mode is 0): vertical and horizontal lines are filled, the others
 *  are Bresenham lines that step along the longer of the two axes */
static void drawLinearLine(int16_t sx0, int16_t sy0, int16_t sx1, int16_t sy1, uint8_t colour) {
	const uint16_t kSegment = 0xA000, kRowBytes = 320;
	uint16_t x0 = (uint16_t)sx0, y0 = (uint16_t)sy0, x1 = (uint16_t)sx1, y1 = (uint16_t)sy1;
	uint16_t across = (uint16_t)(x1 - x0);
	if (across == 0) {                                          // vertical: from the upper end down
		int rows = (int)(int16_t)y1 - (int)(int16_t)y0;
		uint16_t top = y0;
		if (rows < 0) {
			rows = -rows;
			top = y1;
		}
		uint16_t at = linearOffset(x0, top);
		for (uint16_t n = (uint16_t)(rows + 1); n != 0; n--) {
			wb(kSegment, at, colour);
			at = (uint16_t)(at + kRowBytes);
		}
		return;
	}
	if (across & 0x8000) {                                      // from the left end
		std::swap(x0, x1);
		std::swap(y0, y1);
		across = (uint16_t)-across;
	}
	uint16_t down = (uint16_t)(y1 - y0);
	uint16_t at = linearOffset(x0, y0);
	if (down == 0) {                                            // horizontal
		for (uint16_t n = (uint16_t)(across + 1); n != 0; n--)
			wb(kSegment, at++, colour);
		return;
	}
	uint16_t rowStep = kRowBytes;
	if (down & 0x8000) {
		down = (uint16_t)-down;
		rowStep = (uint16_t)-kRowBytes;
	}
	const bool steep = (int16_t)down > (int16_t)across;
	uint16_t major = steep ? down : across, minor = steep ? across : down;
	const uint16_t stepMinor = (uint16_t)(2 * minor), stepBoth = (uint16_t)(2 * minor - 2 * major);
	uint16_t error = (uint16_t)(stepMinor - major);
	for (uint16_t n = (uint16_t)(major + 1); n != 0; n--) {
		wb(kSegment, at, colour);
		const bool moveMinor = (error & 0x8000) == 0;           // (the error is not negative: the line moves along the shorter axis as well)
		error = (uint16_t)(error + (moveMinor ? stepBoth : stepMinor));
		if (!steep) {
			at++;
			if (moveMinor)
				at = (uint16_t)(at + rowStep);
		} else {
			at = (uint16_t)(at + rowStep + (moveMinor ? 1 : 0));
		}
	}
}

class EmulatedScreenDriver : public ScreenDriver {
public:
	virtual uint16_t drawLine(ScreenState &s, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
		storeState(s);
		push(x0);
		push(y0);
		push(x1);
		push(y1);
		callFar(kSpanFillSeg, kSpanFillOff, 0);
		loadState(s);
		return c.ax;
	}
	virtual uint16_t plot(ScreenState &s, uint16_t x, uint16_t y, uint16_t value) {
		static bool logged = getenv("GW_REWRITELOG") == 0;
		if (!logged) {
			logged = true;
			fprintf(stderr, "[rewrite] first pixel plotted through the translated driver (%d,%d) mode %04X%c", (int16_t)x, (int16_t)y, rw(c.ds, kVideoModeOffset), 10);
		}
		uint16_t table, index;
		if (s.customDriver == 1) {
			table = kCustomDriverTableOffset;
			index = s.driverIndex;
		} else {
			table = kDriverTableOffset;
			index = rw(c.ds, kVideoModeOffset);
			if (index > 4)
				return 0xFFFA;
		}
		const uint16_t entry = (uint16_t)(table + index * 0x14);
		storeState(s);
		push(x);
		push(y);
		push(value);
		c.ax = x;
		c.bx = y;
		c.dx = index;
		c.si = entry;
		callFar(rw(c.ds, (uint16_t)(entry + 6)), rw(c.ds, (uint16_t)(entry + 4)), 0);
		loadState(s);
		return c.ax;
	}
	virtual const uint8_t *pattern(unsigned index) {
		return &g_mem[lin(c.ds, (uint16_t)(kPatternTableOffset + index * 8))];
	}
	/** the driver table entry of the current video mode; false when there is none */
	bool entryOf(const ScreenState &s, uint16_t &entry) const {
		uint16_t table, index;
		if (s.customDriver == 1) {
			table = kCustomDriverTableOffset;
			index = s.driverIndex;
		} else {
			table = kDriverTableOffset;
			index = rw(c.ds, kVideoModeOffset);
			if (index > 4)
				return false;
		}
		entry = (uint16_t)(table + index * kDriverEntrySize);
		return true;
	}
	uint32_t fastRoutineOf(uint16_t entry) const {
		return lin(rw(c.ds, (uint16_t)(entry + 0x0E)), rw(c.ds, (uint16_t)(entry + 0x0C)));
	}
	virtual LineDriverKind lineDriver(const ScreenState &s) {
		uint16_t entry;
		if (!entryOf(s, entry))
			return kLineDriverNone;
		const uint32_t fast = fastRoutineOf(entry);
		if (fast == kPlanarFillRoutine && hwPlanarReady()) {
			_raster._stride = rw(c.ds, (uint16_t)(entry + 2));
			_raster._page = 0;                    // (the fast line routine does not add the page offset)
			return kLineDriverPlanar;
		}
		if (fast == fastRoutineOf((uint16_t)(kDriverTableOffset + kGenericDriverIndex * kDriverEntrySize)))
			return kLineDriverGeneric;
		if (fast == kLinearFillRoutine)
			return kLineDriverLinear;
		return kLineDriverOther;
	}
	virtual void linearLine(const ScreenState &s, int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
		drawLinearLine(x0, y0, x1, y1, (uint8_t)s.penColor);
	}
	virtual PlanarRaster &raster(const ScreenState &s) {
		_raster._color = (uint8_t)(s.penColor & 0x0F);
		_raster._function = s.writeMode & 3;
		return _raster;
	}

private:
	EmulatedPlanarRaster _raster;
};

/** the routines keep ds, es, si and di (the original saves and restores them); bx, cx and dx are lost, which the callers (generated code) do not rely on */
struct KeepRegs {
	uint16_t si, di, ds, es;
	KeepRegs() : si(c.si), di(c.di), ds(c.ds), es(c.es) {}
	~KeepRegs() { c.si = si; c.di = di; c.ds = ds; c.es = es; }
};

/** the drawing routines of a video mode that the readable code does not know (the port reports a VGA card, the game never selects these): the original runs the translated routine
 *  when the build has one, else the port stops */
void drawWithTranslation(uint32_t ea, uint16_t spl) {
	if (TransFn translated = translatedOnly(ea)) {
		translated(spl);
		return;
	}
	fprintf(stderr, "[rewrite] the video mode needs the routine %05X, which has no readable version%c", (unsigned)ea, 10);
	exit(5);
}

/** the pixel routines of the EGA modes (sub_2C28E for the 640 x 350 modes, sub_2C341 for the 800 pixel wide one): pixel(x, y, colour); retf 6.  They are entered with the
 *  graphics controller in the state the readable code expects (hwPlanarReady), else the translated routine runs. */
template <unsigned Ea, unsigned Stride, bool UsesPage> void planarPlotRoutine(uint16_t spl) {
	if (!hwPlanarReady()) {
		drawWithTranslation(Ea, spl);
		return;
	}
	KeepRegs keep;
	EmulatedPlanarRaster raster;
	raster._stride = Stride;
	raster._page = UsesPage ? rw(c.ds, kScreenStateOffset + 0x0A) : 0;
	raster._color = (uint8_t)(farArg(0) & 0x0F);
	raster._function = rw(c.ds, kScreenStateOffset + 0x16) & 3;
	raster.pixel((int16_t)farArg(2), (int16_t)farArg(1));
	c.ax = 0;
	returnFar(6);
}

/** Screen_dispatchSpanFill(x0, y0, x1, y1); retf 8.  A video mode whose drivers the readable code does not know goes to the translated routine. */
void screenSpanRoutine(uint16_t spl) {
	if (g_mem[lin(c.ds, kVTableReady)] != 1)
		callFar(kSpanFillSeg, kSetVTableOff, 0);
	{
		ScreenState s;
		loadState(s);
		EmulatedScreenDriver driver;
		const LineDriverKind kind = driver.lineDriver(s);
		static bool seen[5];
		static const bool logCalls = getenv("GW_REWRITELOG") != 0;
		if (logCalls && !seen[kind]) {
			seen[kind] = true;
			fprintf(stderr, "[rewrite] Screen_dispatchSpanFill: first line with the driver kind %d%c", (int)kind, 10);
		}
		static bool clipLogged = getenv("GW_REWRITELOG") == 0;
		if (!clipLogged && s.clipEnabled == 1) {
			clipLogged = true;
			fprintf(stderr, "[rewrite] first line with clipping on%c", 10);
		}
		if (kind == kLineDriverOther) {
			drawWithTranslation(0x2C6D1, spl);
			return;
		}
	}
	KeepRegs keep;
	ScreenState s;
	loadState(s);
	EmulatedScreenDriver driver;
	c.ax = screenSpan(s, driver, (int16_t)farArg(3), (int16_t)farArg(2), (int16_t)farArg(1), (int16_t)farArg(0));
	storeState(s);
	returnFar(8);
}


/* ------------------------------------------------------------------ Surface_draw: pictures on the EGA screen (blit.cpp) */

enum {
	kVideoInitDrawEa = 0x2AE22, kGetPixelOffsetEa = 0x2A933, kGetValidIndexEa = 0x2A597, kGetVideoEntryEa = 0x2A5C6,
	kPlanarBlitEa = 0x2B000,                       // sub_2B000: the blit routine of the EGA modes in the video table
	kPixelOffset80Ea = 0x2B584, kPixelOffset100Ea = 0x2B5B7,          // their pixel address routines: y * 0x50 (or 0x64) + x / 8
	kDrawInitialised = 0x2AF9,                     // DS byte_CAA19: 1 once video_init_draw has filled in the blit routines
	kDrawChecksMode = 0x18E2                       // DS word_C9802: 1 = refuse to draw when the BIOS video mode is not the one of the video table entry
};

/** calls a routine of the original by its address (the generated functions and host functions are bridged, the others run translated) */
void callRoutine(uint32_t ea) {
	const EmuFn *f = emuFind(ea);
	const uint16_t seg = f ? f->seg : (uint16_t)(ea >> 4);
	callFar(seg, (uint16_t)(ea - ((uint32_t)seg << 4)), 0);
}

class EmulatedPlanarTarget : public PlanarTarget {
public:
	virtual void combine(uint16_t offset, uint8_t bitMask, uint8_t planeMask, uint8_t data, int function) {
		hwPlanarCombine(offset, bitMask, planeMask, data, function);
	}
};


/** GW_SELFTEST=1: at the first Surface_draw the readable blit and the translated one draw random pictures (any position, size, function, colour or one bit, cut off at
 *  the screen edges) on random screen contents; any difference is reported.  Covers what the walkthroughs do not. */
void selfTestSurfaceDraw() {
	static bool done = false;
	if (done)
		return;
	done = true;
	const uint16_t pictureSeg = 0xFB00, dataSeg = 0xFC00;
	const size_t size = hwVideoSize();
	std::vector<uint8_t> original(size), start(size), expected(size), actual(size);
	hwVideoSave(&original[0]);
	uint32_t seed = 12345;
	struct Rng {
		uint32_t &s;
		unsigned next(unsigned n) { s = s * 1103515245u + 12345u; return (s >> 16) % n; }
	} rng = {seed};
	int failures = 0, trials = 0, drawn = 0;
	for (int t = 0; t < 400; t++) {
		const unsigned planes = rng.next(3) == 0 ? 1 : 4;
		const bool big = t >= 300;                                          // full screen pictures
		const unsigned bytes = big ? 60 + rng.next(21) : 1 + rng.next(12);
		const unsigned validBits = 1 + rng.next(8);                          // bits of the last byte that belong to the picture
		const unsigned width = (bytes - 1) * 8 + validBits;
		const unsigned height = big ? 100 + rng.next(50) : 1 + rng.next(30);
		const unsigned stride = bytes + rng.next(3);
		const uint8_t lastMask = (uint8_t)(0xFF00 >> validBits);
		uint8_t *h = &g_mem[lin(pictureSeg, 0)];
		::memset(h, 0, 0x40);
		h[0] = 0x00; h[1] = 0xCA;
		h[0x0A] = (uint8_t)(width - 1); h[0x0B] = (uint8_t)((width - 1) >> 8);
		h[0x0C] = (uint8_t)(height - 1); h[0x0D] = 0;
		h[0x12] = (uint8_t)planes; h[0x14] = (uint8_t)stride;
		h[0x18] = 0; h[0x19] = 0; h[0x1A] = (uint8_t)dataSeg; h[0x1B] = (uint8_t)(dataSeg >> 8);
		h[0x2C] = (uint8_t)width; h[0x2D] = (uint8_t)(width >> 8);
		h[0x2E] = (uint8_t)height; h[0x2F] = 0;
		h[0x30] = (uint8_t)bytes; h[0x31] = 0;
		h[0x32] = lastMask; h[0x33] = lastMask;
		for (unsigned i = 0; i < planes * stride * height; i++)
			g_mem[lin(dataSeg, (uint16_t)i)] = (uint8_t)rng.next(256);
		for (size_t i = 0; i < size; i++)
			start[i] = (uint8_t)rng.next(256);
		const int x = big ? (int)rng.next(16) : (int)rng.next(720) - 40, y = big ? (int)rng.next(300) : (int)rng.next(400) - 20, function = (int)rng.next(4);
		for (int run = 0; run < 2; run++) {
			hwVideoRestore(&start[0]);
			Cpu saved = c;
			g_rewriteSuspended = run == 0;
			push(pictureSeg);
			push(0);
			push((uint16_t)function);
			push((uint16_t)x);
			push((uint16_t)y);
			push(0);
			callFar(0x2AD0, 0x0E, 0);
			g_rewriteSuspended = false;
			c = saved;
			hwVideoSave(run == 0 ? &expected[0] : &actual[0]);
		}
		trials++;
		if (expected != start)
			drawn++;
		if (expected != actual) {
			size_t at = 0;
			while (expected[at] == actual[at])
				at++;
			fprintf(stderr, "[selftest] Surface_draw differs: x %d y %d function %d planes %u width %u (%u bytes, stride %u, last mask %02X) height %u; first difference plane %d offset %04X: %02X expected, %02X got%c",
			        x, y, function, planes, width, bytes, stride, lastMask, height, (int)(at / 0x10000), (unsigned)(at % 0x10000), expected[at], actual[at], 10);
			if (getenv("GW_SELFTEST_DETAIL")) {
				size_t n = 0, lo = size, hi = 0;
				for (size_t i = 0; i < size; i++)
					if (expected[i] != actual[i]) {
						n++;
						if (i < lo) lo = i;
						hi = i;
					}
				fprintf(stderr, "[selftest]   %u bytes differ, from plane %d offset %04X (row %u col %u) to plane %d offset %04X (row %u col %u)%c", (unsigned)n,
				        (int)(lo / 0x10000), (unsigned)(lo % 0x10000), (unsigned)((lo % 0x10000) / 80), (unsigned)((lo % 0x10000) % 80),
				        (int)(hi / 0x10000), (unsigned)(hi % 0x10000), (unsigned)((hi % 0x10000) / 80), (unsigned)((hi % 0x10000) % 80), 10);
			}
			if (++failures >= 10)
				break;
		}
	}
	hwVideoRestore(&original[0]);
	fprintf(stderr, "[selftest] Surface_draw: %d trials (%d changed the screen), %d differences%c", trials, drawn, failures, 10);
}

/** what Surface_draw hands to the drivers of the modes that blit.cpp does not do (rewrite_surface.inc) */
struct DrawRequest {
	uint16_t page, y, x, function;
	uint16_t entry;                                // the video table entry (in the library's data segment)
	uint16_t pictureSegment, pictureOffset;
	uint32_t blitRoutine;                          // the entry's blit routine (linear address)
};
void drawWithLibraryDriver(const DrawRequest &request);
void selfTestSurfaceRoutines();

/** Surface_draw(page, y, x, function, picture far pointer); retf 0Ch.  Pictures for the EGA modes are blitted by blit.cpp, the other modes by their drivers (rewrite_surface.inc). */
void surfaceDrawRoutine(uint16_t spl) {
	if (g_mem[lin(c.ds, kDrawInitialised)] != 1)
		callRoutine(kVideoInitDrawEa);
	static const bool selfTest = getenv("GW_SELFTEST") != 0;
	if (selfTest && hwPlanarReady()) {
		selfTestSurfaceDraw();
		selfTestSurfaceRoutines();                    // (after the other one: it would else run inside one of the comparisons, and it uses the memory)
	}
	const uint16_t page = farArg(0), y = farArg(1), x = farArg(2), function = farArg(3);
	const uint16_t pictureOff = farArg(4), pictureSeg = farArg(5);
	const uint16_t checksMode = rw(c.ds, kDrawChecksMode);
	{
		KeepRegs keep;
		push(pictureSeg);
		push(pictureOff);
		push(0);
		push(0);
		push(0);
		callRoutine(kGetPixelOffsetEa);
		if (c.dx == 0) {                                            // (the picture is not valid: the error code is in ax)
			returnFar(12);
			return;
		}
		callRoutine(kGetValidIndexEa);
		if ((int16_t)c.ax < 0) {
			returnFar(12);
			return;
		}
		push(c.ax);
		c.cf = false;
		callRoutine(kGetVideoEntryEa);
		if (c.cf) {
			c.ax = 0xFC19;
			returnFar(12);
			return;
		}
		const uint16_t entrySeg = c.dx, entry = c.ax;
		if (checksMode == 1) {
			c.ax = 0x0F00;
			softInt(0x10);
			if ((uint8_t)c.ax != rb(entrySeg, (uint16_t)(entry + 0x16))) {
				c.ax = 0xFFF9;
				returnFar(12);
				return;
			}
		}
		const uint32_t blitRoutine = lin(rw(entrySeg, (uint16_t)(entry + 0x2C)), rw(entrySeg, (uint16_t)(entry + 0x2A)));
		const uint32_t pixelRoutine = lin(rw(entrySeg, (uint16_t)(entry + 0x28)), rw(entrySeg, (uint16_t)(entry + 0x26)));
		ScreenInfo screen;
		screen.bitsPerPixel = rb(entrySeg, (uint16_t)(entry + 0x17));
		screen.width = (int16_t)rw(entrySeg, (uint16_t)(entry + 0x18));
		screen.height = (int16_t)rw(entrySeg, (uint16_t)(entry + 0x1A));
		screen.rowStride = rw(entrySeg, (uint16_t)(entry + 0x1C));
		screen.pageSize = rw(entrySeg, (uint16_t)(entry + 0x22));
		const bool known = blitRoutine == kPlanarBlitEa && hwPlanarReady() &&
		                   ((pixelRoutine == kPixelOffset80Ea && screen.rowStride == 0x50) || (pixelRoutine == kPixelOffset100Ea && screen.rowStride == 0x64));
		if (known) {
			SurfaceInfo picture;
			const uint32_t base = lin(pictureSeg, pictureOff);
			picture.type = g_mem[base + 0x12];
			picture.rowStride = (uint16_t)(g_mem[base + 0x14] | (g_mem[base + 0x15] << 8));
			picture.width = (int16_t)(g_mem[base + 0x2C] | (g_mem[base + 0x2D] << 8));
			picture.height = (int16_t)(g_mem[base + 0x2E] | (g_mem[base + 0x2F] << 8));
			picture.bytesPerRow = (uint16_t)(g_mem[base + 0x30] | (g_mem[base + 0x31] << 8));
			picture.edgeMask = (uint16_t)(g_mem[base + 0x32] | (g_mem[base + 0x33] << 8));
			picture.dataOffset = (uint16_t)(g_mem[base + 0x18] | (g_mem[base + 0x19] << 8));
			const uint16_t dataSeg = (uint16_t)(g_mem[base + 0x1A] | (g_mem[base + 0x1B] << 8));
			PlanarBlit blit;
			c.ax = 0;
			if (planSurfaceDraw(picture, screen, (int16_t)x, (int16_t)y, page, function, blit)) {
				static bool seen[2][2][2][4];
				static const bool logCalls = getenv("GW_REWRITELOG") != 0;
				const int fn = blit.function & 3;
				bool &first = seen[blit.mono][(blit.x & 7) != 0][blit.lastByteMask != 0xFF][fn];
				if (logCalls && !first) {
					first = true;
					fprintf(stderr, "[rewrite] Surface_draw: mono %d shifted %d partial last byte %d function %d (%dx%d bytes)%c", blit.mono, (blit.x & 7) != 0, blit.lastByteMask != 0xFF, fn, blit.rowBytes, blit.rows, 10);
				}
				if (logCalls)
					fprintf(stderr, "[rewrite] call %lu Surface_draw x %d y %d page %u function %u: type %u stride %u width %d height %d bytes %u edge %04X data %04X:%04X; screen %dx%d rows of %u%c", g_emuCalls, (int16_t)x, (int16_t)y, page, function,
					        picture.type, picture.rowStride, picture.width, picture.height, picture.bytesPerRow, picture.edgeMask, dataSeg, picture.dataOffset, screen.width, screen.height, screen.rowStride, 10);
				EmulatedPlanarTarget target;
				const uint32_t window = lin(dataSeg, 0);
				if (window + 0x10000 <= 0x100000) {
					blitPlanar(target, &g_mem[window], blit);
				} else {                                          // (a window across the 1 MB limit: the addresses wrap around to the start of the memory as in real mode)
					std::vector<uint8_t> copy(0x10000);
					for (uint32_t i = 0; i < 0x10000; i++)
						copy[i] = g_mem[(window + i) & 0xFFFFF];
					blitPlanar(target, &copy[0], blit);
				}
			}
			returnFar(12);
			return;
		}
		DrawRequest request;
		request.page = page;
		request.y = y;
		request.x = x;
		request.function = function;
		request.entry = entry;
		request.pictureSegment = pictureSeg;
		request.pictureOffset = pictureOff;
		request.blitRoutine = blitRoutine;
		drawWithLibraryDriver(request);
		c.ax = 0;
		returnFar(12);
	}
}

/* ------------------------------------------------------------------ Screen_setEGAPalette (palette.cpp) */

enum {
	kPaletteTypeOffset = 0x0FCE, kPaletteEntriesOffset = 0x0FD2, kCardTypeOffset = 0xA242, kStatusPortOffset = 0xA240, kMonochromeSegmentOffset = 0x908A, kMonochromeFlagOffset = 0x3C,
	kGreyTableOffset = 0x132A, kWaitForRetraceEa = 0x22954
};

class EmulatedPaletteSource : public PaletteSource {
public:
	EmulatedPaletteSource(uint16_t seg, uint16_t off) : _seg(seg), _off(off) {}
	virtual uint8_t byteAt(uint16_t index) const { return rb(_seg, (uint16_t)(_off + index)); }
	virtual uint8_t greyLevel(int component, uint16_t index) const { return rb(c.ds, (uint16_t)(kGreyTableOffset + component * 10 + index)); }
private:
	uint16_t _seg, _off;
};

class EmulatedPaletteHardware : public PaletteHardware {
public:
	virtual void waitForVerticalRetrace() { callRoutine(kWaitForRetraceEa); }
	virtual void dacStart() { hwOut(0x3C8, 0); }
	virtual void dacComponent(uint8_t value) { hwOut(0x3C9, value); }
	virtual void attributeReset() { hwIn(rw(c.ds, kStatusPortOffset)); }
	virtual void attribute(uint8_t index, uint8_t value) { hwOut(0x3C0, index); hwOut(0x3C0, value); }
	virtual void attributeEnable() { hwOut(0x3C0, 0x20); }
};

/** GW_SELFTEST=1: at the first Screen_setEGAPalette the readable routine and the translated one load random palettes (every type, with and without DAC, monochrome or not)
 *  and the hashes of all their port writes are compared. */
void selfTestPalette() {
	static bool done = false;
	if (done)
		return;
	done = true;
	const uint16_t dataSeg = 0xFB00, flagSeg = 0xFB80;
	const uint16_t typeOff = kPaletteTypeOffset, cardOff = kCardTypeOffset, segOff = kMonochromeSegmentOffset;
	uint8_t saved[0x100];
	::memcpy(saved, &g_mem[lin(dataSeg, 0)], sizeof saved);
	const uint16_t savedType = rw(c.ds, typeOff), savedCard = rw(c.ds, cardOff), savedSeg = rw(c.ds, segOff), savedFlag = rw(flagSeg, kMonochromeFlagOffset);
	uint16_t savedEntries[5];
	for (int i = 0; i < 5; i++)
		savedEntries[i] = rw(c.ds, (uint16_t)(kPaletteEntriesOffset + 2 * i));
	uint32_t seed = 4242;
	struct Rng {
		uint32_t &s;
		unsigned next(unsigned n) { s = s * 1103515245u + 12345u; return (s >> 16) % n; }
	} rng = {seed};
	const bool hashing = g_hashOn;
	const uint32_t savedStateLo = g_hashStateLo, savedStateLen = g_hashStateLen;
	if (g_hashStateLen == 0)                       // (a call hashes the state block from its end on: set it up before the first one)
		rewriteStateRange(&g_hashStateLo, &g_hashStateLen);
	int failures = 0;
	for (int t = -2; t < 300; t++) {                                        // (the first two trials only warm up: the first call of a routine sets up some state)
		const unsigned type = rng.next(5);
		const unsigned entries = type == 1 ? 1 + rng.next(40) : 3 + rng.next(90);
		ww(c.ds, typeOff, (uint16_t)type);
		ww(c.ds, cardOff, rng.next(2) ? 5 : 3);
		ww(c.ds, segOff, flagSeg);
		ww(flagSeg, kMonochromeFlagOffset, (uint16_t)rng.next(2));
		for (int i = 0; i < 5; i++)
			ww(c.ds, (uint16_t)(kPaletteEntriesOffset + 2 * i), (uint16_t)entries);
		for (unsigned i = 0; i < 0x100; i++)
			g_mem[lin(dataSeg, (uint16_t)i)] = (uint8_t)(rng.next(4) == 0 ? 0 : rng.next(256));
		const unsigned offset = rng.next(8);
		uint64_t result[2];
		for (int run = 0; run < 2; run++) {
			Cpu savedCpu = c;
			g_hashOn = true;
			g_hashVal = 1;
			g_rewriteSuspended = run == 0;
			push(dataSeg);
			push((uint16_t)offset);
			callRoutine(0x22AFC);
			g_rewriteSuspended = false;
			result[run] = g_hashVal;
			c = savedCpu;
		}
		if (t >= 0 && result[0] != result[1]) {
			fprintf(stderr, "[selftest] Screen_setEGAPalette differs (trial %d): type %u entries %u dac %d monochrome %d%c", t, type, entries, rw(c.ds, cardOff) == 5, rw(flagSeg, kMonochromeFlagOffset) != 0, 10);
			if (getenv("GW_SELFTEST_DETAIL")) {
				for (int run = 0; run < 2; run++) {
					g_wlog = fopen(run == 0 ? "palA.txt" : "palB.txt", "w");
					Cpu savedCpu = c;
					g_hashOn = true;
					g_rewriteSuspended = run == 0;
					push(dataSeg);
					push((uint16_t)offset);
					callRoutine(0x22AFC);
					g_rewriteSuspended = false;
					c = savedCpu;
					fclose(g_wlog);
					g_wlog = 0;
				}
				fprintf(stderr, "[selftest]   hashes %016llX %016llX, data offset %u:", (unsigned long long)result[0], (unsigned long long)result[1], offset);
				for (unsigned i = 0; i < 12; i++)
					fprintf(stderr, " %02X", g_mem[lin(dataSeg, (uint16_t)(offset + i))]);
				fprintf(stderr, "%c", 10);
			}
			if (++failures >= 10)
				break;
		}
	}
	g_hashOn = hashing;
	g_hashStateLo = savedStateLo;
	g_hashStateLen = savedStateLen;
	ww(c.ds, typeOff, savedType);
	ww(c.ds, cardOff, savedCard);
	ww(c.ds, segOff, savedSeg);
	ww(flagSeg, kMonochromeFlagOffset, savedFlag);
	for (int i = 0; i < 5; i++)
		ww(c.ds, (uint16_t)(kPaletteEntriesOffset + 2 * i), savedEntries[i]);
	::memcpy(&g_mem[lin(dataSeg, 0)], saved, sizeof saved);
	fprintf(stderr, "[selftest] Screen_setEGAPalette: 300 palettes, %d differences%c", failures, 10);
}

/** Screen_setEGAPalette(palette far pointer); retf */
void screenSetPaletteRoutine(uint16_t) {
	static const bool selfTest = getenv("GW_SELFTEST") != 0;
	if (selfTest)
		selfTestPalette();
	const uint16_t off = farArg(0), seg = farArg(1);
	KeepRegs keep;
	PaletteSettings s;
	s.type = rw(c.ds, kPaletteTypeOffset);
	s.entries = rw(c.ds, (uint16_t)(kPaletteEntriesOffset + s.type * 2));
	s.dac = rw(c.ds, kCardTypeOffset) == 5;
	s.monochrome = rw(rw(c.ds, kMonochromeSegmentOffset), kMonochromeFlagOffset) != 0;
	static bool logged[2][2][8];
	static const bool logCalls = getenv("GW_REWRITELOG") != 0;
	if (logCalls && s.type < 8 && !logged[s.dac][s.monochrome][s.type]) {
		logged[s.dac][s.monochrome][s.type] = true;
		fprintf(stderr, "[rewrite] Screen_setEGAPalette: type %u, %u entries, dac %d, monochrome %d%c", s.type, s.entries, s.dac, s.monochrome, 10);
	}
	EmulatedPaletteHardware hardware;
	setPalette(s, EmulatedPaletteSource(seg, off), hardware);
	returnFar(0);
}

/* ------------------------------------------------------------------ the text window scroller sub_23162 (scroll.cpp) */

enum { kScrollEa = 0x23162, kPixelAddressEa = 0x228A6 };

class EmulatedScrollTarget : public ScrollTarget {
public:
	explicit EmulatedScrollTarget(uint16_t seg) : _seg(seg) {}
	virtual uint8_t read(uint16_t offset) { return rb(_seg, offset); }
	virtual void write(uint16_t offset, uint8_t value) { wb(_seg, offset, value); }
	virtual void copyThroughLatches() { hwOut(0x3CE, 5); hwOut(0x3CF, 1); }
	virtual void writeNormally() { hwOut(0x3CE, 5); hwOut(0x3CF, 0); hwOut(0x3C4, 2); hwOut(0x3C5, 0x0F); }
private:
	uint16_t _seg;
};

/** GW_SELFTEST=1: at the first scroll both versions scroll random rectangles of random video memory in every layout (CGA, EGA 80 and 100 bytes per row, 320 pixels) with
 *  any number of lines; the video memory, the controller registers and the hash of all writes are compared. */
void selfTestWindowScroll() {
	static bool done = false;
	if (done)
		return;
	done = true;
	const size_t size = hwVideoSize();
	std::vector<uint8_t> original(size), start(size), after[2];
	after[0].resize(size);
	after[1].resize(size);
	hwVideoSave(&original[0]);
	const uint16_t savedType = rw(c.ds, kPaletteTypeOffset);
	const bool hashing = g_hashOn;
	const uint32_t savedStateLo = g_hashStateLo, savedStateLen = g_hashStateLen;
	if (g_hashStateLen == 0)
		rewriteStateRange(&g_hashStateLo, &g_hashStateLen);
	uint32_t seed = 777;
	struct Rng {
		uint32_t &s;
		unsigned next(unsigned n) { s = s * 1103515245u + 12345u; return (s >> 16) % n; }
	} rng = {seed};
	int failures = 0;
	for (int t = -2; t < 300; t++) {
		const unsigned type = rng.next(5);
		ww(c.ds, kPaletteTypeOffset, (uint16_t)type);
		for (size_t i = 0; i < size; i++)
			start[i] = (uint8_t)rng.next(256);
		const int lines = (int)rng.next(14) - 1, left = (int)rng.next(200), top = (int)rng.next(400);
		const int right = left + (int)rng.next(120) - 5, bottom = top + (int)rng.next(40) - 3;
		uint64_t result[2], videoHash[2];
		for (int run = 0; run < 2; run++) {
			hwVideoRestore(&start[0]);
			Cpu savedCpu = c;
			g_hashOn = true;
			g_hashVal = 1;
			g_rewriteSuspended = run == 0;
			push((uint16_t)bottom);
			push((uint16_t)right);
			push((uint16_t)top);
			push((uint16_t)left);
			push((uint16_t)lines);
			callRoutine(kScrollEa);
			g_rewriteSuspended = false;
			c = savedCpu;
			result[run] = g_hashVal;
			videoHash[run] = hwVideoHash();
			hwVideoSave(&after[run][0]);
		}
		if (t >= 0 && (result[0] != result[1] || videoHash[0] != videoHash[1] || after[0] != after[1])) {
			fprintf(stderr, "[selftest] window scroll differs (trial %d): type %u lines %d rectangle (%d, %d) - (%d, %d); writes %s, registers %s, memory %s%c", t, type, lines, left, top, right, bottom, result[0] != result[1] ? "differ" : "same", videoHash[0] != videoHash[1] ? "differ" : "same", after[0] != after[1] ? "differ" : "same", 10);
			if (getenv("GW_SELFTEST_DETAIL") && failures == 0) {
				for (int run = 0; run < 2; run++) {
					hwVideoRestore(&start[0]);
					g_wlog = fopen(run == 0 ? "scrollA.txt" : "scrollB.txt", "w");
					Cpu savedCpu = c;
					g_hashOn = true;
					g_rewriteSuspended = run == 0;
					push((uint16_t)bottom);
					push((uint16_t)right);
					push((uint16_t)top);
					push((uint16_t)left);
					push((uint16_t)lines);
					callRoutine(kScrollEa);
					g_rewriteSuspended = false;
					c = savedCpu;
					fclose(g_wlog);
					g_wlog = 0;
				}
			}
			if (++failures >= 10)
				break;
		}
	}
	g_hashOn = hashing;
	g_hashStateLo = savedStateLo;
	g_hashStateLen = savedStateLen;
	ww(c.ds, kPaletteTypeOffset, savedType);
	hwVideoRestore(&original[0]);
	fprintf(stderr, "[selftest] window scroll: 300 scrolls, %d differences%c", failures, 10);
}

/** sub_23162(lines, left, top, right, bottom); retf (the caller removes the arguments) */
void windowScrollRoutine(uint16_t) {
	static const bool selfTest = getenv("GW_SELFTEST") != 0;
	if (selfTest)
		selfTestWindowScroll();
	const int16_t lines = (int16_t)farArg(0), left = (int16_t)farArg(1), top = (int16_t)farArg(2), right = (int16_t)farArg(3), bottom = (int16_t)farArg(4);
	KeepRegs keep;
	push((uint16_t)top);
	push((uint16_t)left);
	callRoutine(kPixelAddressEa);
	c.sp = (uint16_t)(c.sp + 4);
	const uint16_t seg = c.dx, origin = c.ax;
	const uint16_t type = rw(c.ds, kPaletteTypeOffset);
	if (type <= 4) {
		static const ScrollLayout layouts[5] = {kScrollCga, kScrollPlanar80, kScrollPlanar80, kScrollLinear320, kScrollPlanar100};
		EmulatedScrollTarget target(seg);
		scrollUp(layouts[type], lines, left, top, right, bottom, origin, target);
	}
	returnFar(0);
}

/* ------------------------------------------------------------------ the C library routines of the original (strcpy, strcat, strcmp, strlwr, memset, long shift) */

/** a far pointer in real mode: the offset wraps around within its segment */
struct FarPtr {
	uint16_t segment, offset;
	uint8_t at(unsigned i) const { return rb(segment, (uint16_t)(offset + i)); }
	void set(unsigned i, uint8_t value) const { wb(segment, (uint16_t)(offset + i), value); }
	unsigned length() const { unsigned n = 0; while (at(n) != 0) n++; return n; }
};
/** the argument that starts at the given word of the argument list: offset, then segment */
FarPtr farPointerArg(int index) {
	FarPtr p = {farArg(index + 1), farArg(index)};
	return p;
}
/** the C routines return their far pointer in dx:ax and leave no other registers changed (si, di, ds are saved) */
void returnPointer(const FarPtr &p) {
	c.ax = p.offset;
	c.dx = p.segment;
	returnFar(0);
}

/** GW_SELFTEST=1: at the first call of one of them every C library routine runs through both versions on random strings (in the memory behind the image, with
 *  offsets that wrap and a memset that crosses into the next segment); memory and the returned registers are compared. */
void selfTestCLibrary() {
	static bool done = false;
	if (done)
		return;
	done = true;
	const uint32_t base = 0xE0000, size = 0x20000;
	std::vector<uint8_t> original(g_mem + base, g_mem + base + size), start(size), after[2];
	uint32_t seed = 99;
	struct Rng {
		uint32_t &s;
		unsigned next(unsigned n) { s = s * 1103515245u + 12345u; return (s >> 16) % n; }
	} rng = {seed};
	static const uint8_t alphabet[] = {0, 0, 'a', 'B', 'z', 'Z', '@', '[', 0x80, 0xFF, 'A', '`', 'Y'};
	struct Case { uint32_t ea; const char *name; int words; };
	static const Case cases[] = {{0x1AD54, "strcat", 4}, {0x1AD9A, "strcpy", 4}, {0x1C2BC, "strcmp", 4}, {0x1C600, "strlwr", 2}, {0x1C650, "memset", 4}, {0x1BF64, "long shift", 0}};
	int failures = 0, trials = 0;
	for (int t = 0; t < 600 && failures < 10; t++) {
		const Case &test = cases[t % 6];
		for (uint32_t i = 0; i < size; i++)
			start[i] = alphabet[rng.next(sizeof alphabet)];
		// (the strings are short: a zero in the first 300 bytes of every buffer)
		uint16_t words[4] = {0, 0xE000, 0, 0xF000};
		words[0] = (uint16_t)(rng.next(4) == 0 ? 0xFF00 + rng.next(0xFF) : rng.next(0xFE00));
		words[2] = (uint16_t)(rng.next(4) == 0 ? 0xFF00 + rng.next(0xFF) : rng.next(0xFE00));
		if (test.ea == 0x1C650) {
			words[1] = 0xE000;
			words[2] = (uint16_t)rng.next(256);
			words[3] = (uint16_t)(rng.next(3) == 0 ? rng.next(0x1000) : rng.next(0x300));
			words[0] = (uint16_t)(0xFE00 + rng.next(0x100));
		}
		for (int b = 0; b < 2; b++) {                         // terminators near the start of the strings
			const uint16_t seg = b == 0 ? 0xE000 : 0xF000, off = words[b == 0 ? 0 : 2];
			if (test.ea == 0x1C650 && b == 1)
				continue;
			const unsigned at = (unsigned)(seg - 0xE000) * 16 + off + rng.next(250);
			if (at < size)
				start[at] = 0;
			else
				start[at - 0x10000 < size ? at - 0x10000 : 0] = 0;
		}
		uint16_t axIn = (uint16_t)rng.next(65536), dxIn = (uint16_t)rng.next(65536), cxIn = (uint16_t)rng.next(40);
		uint16_t result[2][2];
		for (int run = 0; run < 2; run++) {
			std::copy(start.begin(), start.end(), g_mem + base);
			Cpu savedCpu = c;
			g_rewriteSuspended = run == 0;
			for (int i = test.words - 1; i >= 0; i--)
				push(words[i]);
			c.ax = axIn; c.dx = dxIn; c.cx = cxIn;
			callRoutine(test.ea);
			g_rewriteSuspended = false;
			result[run][0] = c.ax;
			result[run][1] = c.dx;
			c = savedCpu;
			after[run].assign(g_mem + base, g_mem + base + size);
		}
		trials++;
		const bool lookAtDx = test.ea != 0x1C2BC;
		if (after[0] != after[1] || result[0][0] != result[1][0] || (lookAtDx && result[0][1] != result[1][1])) {
			fprintf(stderr, "[selftest] C library %s differs (trial %d, args %04X %04X %04X %04X): memory %s, ax %04X/%04X dx %04X/%04X%c", test.name, t, words[0], words[1], words[2], words[3],
				after[0] != after[1] ? "differs" : "same", result[0][0], result[1][0], result[0][1], result[1][1], 10);
			failures++;
		}
	}
	std::copy(original.begin(), original.end(), g_mem + base);
	fprintf(stderr, "[selftest] C library: %d trials, %d differences%c", trials, failures, 10);
}

/** strcat(destination, source) */
void strcatRoutine(uint16_t) {
	static const bool selfTest = getenv("GW_SELFTEST") != 0;
	if (selfTest)
		selfTestCLibrary();
	const FarPtr destination = farPointerArg(0), source = farPointerArg(2);
	const unsigned end = destination.length(), count = source.length() + 1;
	for (unsigned i = 0; i < count; i++)
		destination.set(end + i, source.at(i));
	returnPointer(destination);
}

/** strcpy(destination, source) */
void strcpyRoutine(uint16_t) {
	const FarPtr destination = farPointerArg(0), source = farPointerArg(2);
	const unsigned count = source.length() + 1;
	for (unsigned i = 0; i < count; i++)
		destination.set(i, source.at(i));
	returnPointer(destination);
}

/** strcmp(a, b): -1, 0 or 1 by the first differing byte (unsigned) */
void strcmpRoutine(uint16_t) {
	const FarPtr a = farPointerArg(0), b = farPointerArg(2);
	int16_t result = 0;
	for (unsigned i = 0;; i++) {
		const uint8_t x = a.at(i), y = b.at(i);
		if (x != y) {
			result = x < y ? -1 : 1;
			break;
		}
		if (x == 0)
			break;
	}
	c.ax = (uint16_t)result;
	returnFar(0);
}

/** strlwr(string): the upper case letters of the string become lower case; returns the string */
void strlwrRoutine(uint16_t) {
	const FarPtr string = farPointerArg(0);
	for (unsigned i = 0; string.at(i) != 0; i++)
		if (string.at(i) >= 'A' && string.at(i) <= 'Z')
			string.set(i, (uint8_t)(string.at(i) + ('a' - 'A')));
	returnPointer(string);
}

/** memset(destination, value, count): the destination may cross the end of a segment (the next segment follows 0x1000 paragraphs on, as with a huge pointer) */
void memsetRoutine(uint16_t) {
	const FarPtr destination = farPointerArg(0);
	const uint8_t value = (uint8_t)farArg(2);
	const unsigned count = farArg(3);
	for (unsigned i = 0; i < count; i++) {
		const unsigned at = destination.offset + i;
		wb((uint16_t)(destination.segment + 0x1000 * (at >> 16)), (uint16_t)at, value);
	}
	returnPointer(destination);
}

/** the compiler's long shift left helper: dx:ax <<= cl (the arguments are in registers) */
void longShiftLeftRoutine(uint16_t) {
	uint32_t value = ((uint32_t)c.dx << 16) | c.ax;
	for (uint16_t n = (uint16_t)(c.cx & 0xFF); n > 0; n--) {
		c.cf = (value & 0x80000000u) != 0;
		value <<= 1;
	}
	c.ax = (uint16_t)value;
	c.dx = (uint16_t)(value >> 16);
	c.cx = (uint16_t)(c.cx & 0xFF00);
	c.ip = pop();
	c.cs = pop();
}

/* ------------------------------------------------------------------ surface records (Image_allocateSurface, Memory_Release) */

enum {
	kLibraryDataSegment = 0xC7F2,       // the data segment of the library's code (the routines set DS to it)
	kSurfaceSizeEa = 0x2A9C7,           // sub_2A9C7(width, height, mode): the size in bytes of a picture, a dword (more than 64K is too much)
	kAllocateBlockEa = 0x242F8,         // new_handle(size): a far pointer to a new memory block, 0:0 when there is none
	kFillSurfaceRecordEa = 0x2BBBA,     // sub_2BBBA(width, height, mode, block offset, block segment, record offset, record segment, flags): sets up the record
	kFreeBlockEa = 0x2437E,             // kill_handle(offset, segment): frees a block, 0 when it worked
	kSurfaceRecordSignature = 0xCA00,   // the first word of a surface record
	kSurfaceRecordBlock = 0x18,         // the far pointer to the picture's memory block in it
	kSurfaceRecordSize = 0x80,
	kErrorNoMemory = -26, kErrorBadRecord = -28
};

/** calls a routine of the original with word arguments (the first is nearest to the return address); the stack is as it was afterwards, the result is dx:ax */
uint32_t callWithWords(uint32_t ea, const uint16_t *args, int count) {
	const uint16_t savedSp = c.sp;
	for (int i = count - 1; i >= 0; i--)
		push(args[i]);
	callRoutine(ea);
	c.sp = savedSp;
	return ((uint32_t)c.dx << 16) | c.ax;
}

/** Image_allocateSurface(width, height, mode, record offset, record segment, flags); retf 12: allocates the memory of a picture and sets up its record; 0 or an error */
void imageAllocateSurfaceRoutine(uint16_t) {
	uint16_t arg[6];
	for (int i = 0; i < 6; i++)
		arg[i] = farArg(i);
	KeepRegs keep;
	c.ds = kLibraryDataSegment;
	c.di = arg[3];
	c.es = arg[4];
	int16_t result = kErrorNoMemory;
	const uint32_t size = callWithWords(kSurfaceSizeEa, arg, 3);
	if ((size >> 16) == 0) {
		const uint16_t bytes = (uint16_t)size;
		const uint32_t block = callWithWords(kAllocateBlockEa, &bytes, 1);
		if ((block >> 16) != 0) {
			const uint16_t fill[8] = {arg[0], arg[1], arg[2], (uint16_t)block, (uint16_t)(block >> 16), arg[3], arg[4], arg[5]};
			callWithWords(kFillSurfaceRecordEa, fill, 8);
			result = 0;
		}
	}
	c.ax = (uint16_t)result;
	returnFar(12);
}

/** Memory_Release(record offset, record segment); retf 4: frees the memory of a picture and wipes its record; 0 or an error */
void memoryReleaseRoutine(uint16_t) {
	const uint16_t offset = farArg(0), segment = farArg(1);
	KeepRegs keep;
	c.ds = kLibraryDataSegment;
	int16_t result = kErrorBadRecord;
	if (rw(segment, offset) == kSurfaceRecordSignature) {
		const uint16_t block[2] = {rw(segment, (uint16_t)(offset + kSurfaceRecordBlock)), rw(segment, (uint16_t)(offset + kSurfaceRecordBlock + 2))};
		result = (int16_t)callWithWords(kFreeBlockEa, block, 2);
		if (result == 0)
			for (uint16_t i = 0; i < kSurfaceRecordSize; i++)
				wb(segment, (uint16_t)(offset + i), 0xFF);
	}
	c.ax = (uint16_t)result;
	returnFar(4);
}

/* ------------------------------------------------------------------ init_graphics (0x2262E) */

enum {
	kVideoModeVariable = 0x0FCE,        // DS word_C8F4E.. : the video mode the library is set up for (0xFFFF while none; also what the palette routines read)
	kHasEgaVariable = 0x0FD0,           // 1 when the adapter is an EGA or better with a colour (or monochrome) monitor of at least 350 lines
	kModeLimitTable = 0x12E2,           // per adapter type: the highest mode it can show
	kMonitorLimitTable = 0x12EE,        // per monitor type: the same
	kDisplayTables = 0x12F8,            // five word tables, 10 bytes apart (width - 1, height - 1, x aspect, y aspect, and the flags' table), indexed by mode
	kAdapterTypeVariable = 0xA242, kStatusPortVariable = 0xA240,
	kHardwareQueryEa = 0x2A6F8,         // sub_2A6F8(far pointer to 8 bytes): the BIOS equipment data (byte 0 the adapter type, byte 1 the monitor)
	kDetectEgaEa = 0x2A622,             // sub_2A622(): 1..5 for what kind of display is behind an EGA/VGA
	kSetBiosModeEa = 0x2A4E6, kSetPaletteModeEa = 0x2A51C, kSetUpDriverEa = 0x2297C,
	kSetClipEa = 0x2BFF2, kEnableClipEa = 0x2BFC0,
	kDisplayFieldCount = 12
};

/** the display's variables: twelve words, each reached through a segment variable of its own (DS:9072 + 2 * index) at the given offset */
const uint16_t kDisplayFieldOffsets[kDisplayFieldCount] = {0x3A, 0x3E, 0x40, 0x42, 0x38, 0x44, 0x46, 0x48, 0x4A, 0x4C, 0x4E, 0x50};
enum { kFieldWidth, kFieldHeight, kFieldAspectX, kFieldAspectY, kFieldColumns, kFieldRows, kFieldBits, kFieldA, kFieldB, kFieldC, kFieldD, kFieldE };
uint16_t displaySegment(int index) { return rw(c.ds, (uint16_t)(0x9072 + 2 * index)); }
uint16_t displayField(int index) { return rw(displaySegment(index), kDisplayFieldOffsets[index]); }
void setDisplayField(int index, uint16_t value) { ww(displaySegment(index), kDisplayFieldOffsets[index], value); }

/* ------------------------------------------------------------------ the video helpers of init_graphics: video table entries, BIOS mode, display detection */

enum {
	kVideoIndexVariable = 0x18DC,       // DS: the number of the video table entry in use (0..7)
	kBiosKindVariable = 0x18DE, kBiosExtraVariable = 0x18E0,    // what sub_2A51C(kind) did last: 1 = the graphics mode was set, 0 = text mode 3
	kVideoTable = 0x2AFE,               // DS: eight entries
	kVideoEntrySize = 0x3E,
	kEntryBiosMode = 0x16,              // the BIOS mode number of an entry
	kEntryBitsPerPixel = 0x17,          // bits per pixel (of one plane)
	kEntryPlanes = 0x1E,
	kSurfaceHeightField = 0x0A, kSurfaceWidthField = 0x0C,     // of a picture's record
	kSurfacePlanesField = 0x12, kSurfaceBitsField = 0x13, kSurfaceStrideField = 0x14,
	kErrorBadMode = -6, kErrorModeNotSet = -7, kErrorOutside = -27, kErrorNoEntry = -999
};

/** the video table entry (in the library's data segment) of a video mode number: 0 and the offset of the entry, or an error code */
int16_t findVideoEntry(uint16_t index, uint16_t &entry) {
	if (index > 7)
		return kErrorBadMode;
	entry = (uint16_t)(kVideoTable + kVideoEntrySize * index);
	return rb(kLibraryDataSegment, entry) == (uint8_t)index ? 0 : kErrorNoEntry;
}

/** sub_2A4E6(index); retf 2: chooses the video table entry (0..7) that the other routines use; 0, or -6 */
void setVideoIndexRoutine(uint16_t) {
	const uint16_t index = farArg(0);
	int16_t result = kErrorBadMode;
	if (index <= 7) {
		ww(kLibraryDataSegment, kVideoIndexVariable, index);
		result = 0;
	}
	c.ax = (uint16_t)result;
	returnFar(2);
}

/** sub_2A597(); plain retf: the video table entry in use, -6 when it is not a number from 0 to 7 */
void validIndexRoutine(uint16_t) {
	const int16_t index = (int16_t)rw(kLibraryDataSegment, kVideoIndexVariable);
	c.ax = (uint16_t)(index >= 0 && index <= 7 ? index : kErrorBadMode);
	returnFar(0);
}

/** sub_2A5C6(index); retf 2: dx:ax is the address of the video table entry and the carry flag is clear; when there is none ax is an error code and the carry flag is set */
void videoEntryRoutine(uint16_t) {
	const uint16_t index = farArg(0);
	uint16_t entry = 0;
	const int16_t result = findVideoEntry(index, entry);
	if (index <= 7)
		c.dx = kLibraryDataSegment;
	c.ax = result == 0 ? entry : (uint16_t)result;
	c.cf = result != 0;
	returnFar(2);
}

/** sub_2A51C(kind); retf 2: kind 1 sets the BIOS video mode of the video table entry in use (when the BIOS is not in it yet), kind 0 text mode 3; 0 or an error */
void setBiosModeRoutine(uint16_t) {
	const uint16_t kind = farArg(0);
	KeepRegs keep;
	uint16_t entry = 0;
	int16_t result = findVideoEntry(rw(kLibraryDataSegment, kVideoIndexVariable), entry);
	if (result == 0) {
		if (kind == 1) {
			ww(kLibraryDataSegment, kBiosKindVariable, kind);
			ww(kLibraryDataSegment, kBiosExtraVariable, 0);
			c.ax = (uint16_t)((c.ax & 0xFF) | 0x0F00);              // int 10h function 0Fh: the current mode
			softInt(0x10);
			const uint8_t wanted = rb(kLibraryDataSegment, (uint16_t)(entry + kEntryBiosMode));
			if ((uint8_t)c.ax != wanted) {
				c.ax = wanted;
				softInt(0x10);                                      // function 0: set the mode
			}
		} else if (kind == 0) {
			ww(kLibraryDataSegment, kBiosKindVariable, 0);
			ww(kLibraryDataSegment, kBiosExtraVariable, 0);
			c.ax = 3;
			softInt(0x10);
		} else
			result = kErrorModeNotSet;
	}
	c.ax = (uint16_t)result;
	returnFar(2);
}

/** sub_2A622(): what kind of display is behind the EGA/VGA: 3 and 2 for the chipsets that tell (int 10h function 6Fh answers 5637h, or "VGA=" in the ROM), 1 a VGA with
 *  extended registers (5 when the 6845 register 33h holds its values), 4 for "31" in the ROM, 0 otherwise */
int16_t detectDisplayKind() {
	c.ax = 0x6F00;
	softInt(0x10);
	if (c.bx == 0x5637)
		return 3;
	static const uint8_t kSignature[4] = {'V', 'G', 'A', '='};
	bool signature = true;
	for (int i = 0; i < 4; i++)
		signature = signature && rb(0xC000, (uint16_t)(0x7D + i)) == kSignature[i];
	if (signature)
		return 2;
	const uint16_t probe = 0x3CD;
	const uint8_t saved = hwIn(probe);
	hwOut(probe, 0xAA);
	if (hwIn(probe) == 0xAA) {
		hwOut(probe, 0x55);
		if (hwIn(probe) == 0x55) {
			hwOut(probe, saved);
			const uint16_t crtc = 0x3D4;
			hwOut(crtc, 0x33);
			const uint8_t register33 = hwIn((uint16_t)(crtc + 1));
			static const uint8_t kPatterns[2] = {0x0A, 0x05};
			for (int i = 0; i < 2; i++) {
				hwOut(crtc, 0x33);
				hwOut((uint16_t)(crtc + 1), kPatterns[i]);
				hwOut(crtc, 0x33);
				if ((hwIn((uint16_t)(crtc + 1)) & 0x0F) != kPatterns[i])
					return 1;
			}
			hwOut(crtc, 0x33);
			hwOut((uint16_t)(crtc + 1), register33);
			return 5;
		}
	}
	return rb(0xC000, 0x40) == '3' && rb(0xC000, 0x41) == '1' ? 4 : 0;
}

void detectDisplayRoutine(uint16_t) {
	KeepRegs keep;
	const int16_t kind = detectDisplayKind();
	c.ax = (uint16_t)kind;
	returnFar(0);
}

/** the list of two displays that the hardware query fills in: adapter type and monitor type of each (0 = none) */
struct DisplayList {
	uint16_t segment, offset;
	uint8_t adapter(int i) const { return rb(segment, (uint16_t)(offset + 2 * i)); }
	uint8_t monitor(int i) const { return rb(segment, (uint16_t)(offset + 2 * i + 1)); }
	void set(int i, uint8_t adapterType, uint8_t monitorType) const {
		wb(segment, (uint16_t)(offset + 2 * i), adapterType);
		wb(segment, (uint16_t)(offset + 2 * i + 1), monitorType);
	}
	/** sub_2A8FE: a display goes to the first free place */
	void add(uint8_t adapterType, uint8_t monitorType) const { set(adapter(0) == 0 ? 0 : 1, adapterType, monitorType); }
};

/** sub_2A75D: the VGA BIOS (int 10h function 1Ah) names the active and the other display by a code; false when there is no such BIOS */
bool vgaBiosDisplays(const DisplayList &list) {
	c.ax = 0x1A00;
	softInt(0x10);
	if ((uint8_t)c.ax != 0x1A)
		return false;
	static const int8_t kTypes[13][2] = {{0, 0}, {1, 1}, {2, 2}, {-1, -1}, {3, 3}, {3, 1}, {-1, -1}, {5, 4}, {5, 5}, {-1, -1}, {4, 3}, {4, 4}, {4, 5}};
	const uint8_t codes[2] = {(uint8_t)c.bx, (uint8_t)(c.bx >> 8)};
	for (int i = 0; i < 2; i++)
		if (codes[i] < 13 && kTypes[codes[i]][0] >= 0)
			list.set(i, (uint8_t)kTypes[codes[i]][0], (uint8_t)kTypes[codes[i]][1]);
	return true;
}

/** sub_2A842: the EGA BIOS (int 10h function 12h, subfunction 10h) knows the switches of an EGA; false when it does not answer.  `colour` is cleared for a monochrome monitor... */
bool egaBiosDisplay(const DisplayList &list, bool &probeCga) {
	c.bx = (uint16_t)((c.bx & 0xFF00) | 0x10);
	c.ax = (uint16_t)((c.ax & 0xFF) | 0x1200);
	softInt(0x10);
	if ((uint8_t)c.bx == 0x10)
		return false;
	const uint8_t switches = (uint8_t)c.cx;
	uint8_t monitor;
	if (switches <= 1) monitor = 2;
	else if (switches <= 3) monitor = 3;
	else if (switches <= 5) monitor = 1;
	else if (switches <= 7) monitor = 2;
	else if (switches <= 9) monitor = 3;
	else monitor = 1;
	list.add(3, monitor);
	if (monitor != 1)
		probeCga = false;
	return true;
}

/** sub_2A8A6: is there a 6845 at this port (a register that keeps what is written to it)? */
bool has6845(uint16_t port) {
	hwOut(port, 0x0F);
	const uint8_t saved = hwIn((uint16_t)(port + 1));
	hwOut((uint16_t)(port + 1), 0x66);
	const uint8_t readBack = hwIn((uint16_t)(port + 1));
	hwOut((uint16_t)(port + 1), saved);
	return readBack == 0x66;
}

/** sub_2A8C3: when there are two displays, the one that shows the current BIOS mode (monochrome text mode 7 or not) comes first */
void orderDisplays(const DisplayList &list) {
	if (list.adapter(1) == 0)
		return;
	if ((int8_t)list.adapter(0) >= 4 || (int8_t)list.adapter(1) >= 4)
		return;
	c.ax = (uint16_t)((c.ax & 0xFF) | 0x0F00);
	softInt(0x10);
	const bool monochromeMode = ((uint8_t)c.ax & 7) == 7;
	if (monochromeMode ? list.monitor(0) == 1 : list.monitor(0) != 1)
		return;
	const uint16_t first = rw(list.segment, list.offset);
	ww(list.segment, list.offset, rw(list.segment, (uint16_t)(list.offset + 2)));
	ww(list.segment, (uint16_t)(list.offset + 2), first);
}

/** sub_2A6F8(far pointer to the list); retf 4: finds the displays of the machine (adapter type, monitor type; two of them at most) through the BIOS and the 6845's registers */
void hardwareQueryRoutine(uint16_t) {
	const DisplayList list = {farArg(1), farArg(0)};
	KeepRegs keep;
	ww(list.segment, list.offset, 0);
	ww(list.segment, (uint16_t)(list.offset + 2), 0);
	bool probeEga = true, probeCga = true;
	if (vgaBiosDisplays(list)) {
		probeEga = probeCga = false;
		for (int i = 0; i < 2; i++)
			if (list.adapter(i) == 1) {                // (a monochrome adapter next to the VGA is not listed)
				ww(list.segment, (uint16_t)(list.offset + 2 * i), 0);
				break;
			}
	}
	if (probeEga)
		egaBiosDisplay(list, probeCga);
	if (probeCga && has6845(0x3D4))
		list.add(2, 2);
	orderDisplays(list);
	c.ax = 0;
	returnFar(4);
}

/** sub_2A933(?, x, y, record far pointer); retf 10: the address of the pixel (x, y) in the memory block of a picture (dx:ax), or an error code (dx 0): -28 for a bad record, -27 outside */
void surfacePixelAddressRoutine(uint16_t) {
	const uint16_t x = farArg(1), y = farArg(2);
	const FarPtr record = farPointerArg(3);
	KeepRegs keep;
	const uint16_t seg = record.segment, off = record.offset;
	int16_t error = 0;
	uint16_t address = 0, addressSegment = 0;
	if (rw(seg, off) != kSurfaceRecordSignature)
		error = kErrorBadRecord;
	else if (y > rw(seg, (uint16_t)(off + kSurfaceHeightField)) || x > rw(seg, (uint16_t)(off + kSurfaceWidthField)))
		error = kErrorOutside;
	else {
		const uint16_t rowPart = (uint16_t)((uint16_t)(rb(seg, (uint16_t)(off + kSurfaceBitsField)) * y) >> 3);
		const uint16_t columnSize = (uint16_t)(rb(seg, (uint16_t)(off + kSurfacePlanesField)) * rw(seg, (uint16_t)(off + kSurfaceStrideField)));
		const uint32_t sum = (uint32_t)columnSize * x + rowPart;
		const uint32_t withOffset = (sum & 15) + rw(seg, (uint16_t)(off + kSurfaceRecordBlock));
		address = (uint16_t)withOffset;
		addressSegment = (uint16_t)((sum >> 4) + (withOffset >> 16) + rw(seg, (uint16_t)(off + kSurfaceRecordBlock + 2)));
	}
	c.ax = error != 0 ? (uint16_t)error : address;
	c.dx = error != 0 ? 0 : addressSegment;
	returnFar(10);
}

/** sub_2A9C7(width?, height?, mode index); retf 6: the size in bytes of a picture (dx:ax): the rows of height * bits per pixel bits rounded up to an even number of bytes, times the planes
 *  and the width; -999 (dx 0xFFFF) for a mode without a video table entry */
void surfaceSizeRoutine(uint16_t) {
	const uint16_t width = farArg(0), height = farArg(1), index = farArg(2);
	KeepRegs keep;
	uint16_t entry = 0;
	if (findVideoEntry(index, entry) != 0) {
		c.ax = (uint16_t)kErrorNoEntry;
		c.dx = 0xFFFF;
	} else {
		const uint32_t bits = (uint32_t)rb(kLibraryDataSegment, (uint16_t)(entry + kEntryBitsPerPixel)) * height;
		uint16_t bytes = (uint16_t)(bits / 8);
		if (bits % 8 != 0)
			bytes++;
		if (bytes & 1)
			bytes++;
		const uint16_t plane = (uint16_t)(bytes * rb(kLibraryDataSegment, (uint16_t)(entry + kEntryPlanes)));
		const uint32_t size = (uint32_t)plane * width;
		c.ax = (uint16_t)size;
		c.dx = (uint16_t)(size >> 16);
	}
	returnFar(6);
}

/** waits for the start of the next vertical retrace: first until the display is out of the retrace, then until the next one begins (bit 3 of the status port) */
void waitForRetraceStart() {
	const uint16_t port = rw(c.ds, kStatusPortVariable);
	uint8_t status;
	do
		status = hwIn(port);
	while (status & 8);
	do
		status = hwIn(rw(c.ds, kStatusPortVariable));
	while (!(status & 8));
	c.ax = (uint16_t)((c.ax & 0xFF00) | status);
	c.dx = port;
}

void waitForRetraceRoutine(uint16_t) {
	waitForRetraceStart();
	returnFar(0);
}

/** sub_2297C(): on a VGA in a graphics mode other than 3 the attribute controller's palette registers are set to the identity (register n shows colour n) during a retrace and the
 *  video is turned on again */
void resetAttributePaletteRoutine(uint16_t) {
	const uint16_t mode = rw(c.ds, kVideoModeVariable);
	if (rw(c.ds, kAdapterTypeVariable) == 5 && mode != 0 && mode != 3) {
		waitForRetraceStart();
		hwIn(rw(c.ds, kStatusPortVariable));                // (reading the status port makes the controller expect an index)
		for (int i = 0; i < 16; i++) {
			hwOut(0x3C0, (uint8_t)i);
			hwOut(0x3C0, (uint8_t)i);
		}
		hwOut(0x3C0, 0x20);
		c.ax = 0x20;
		c.dx = 0x3C0;
	}
	returnFar(0);
}

#include "gateway/rewrite_screen.inc"
#include "gateway/rewrite_surface.inc"
#include "gateway/rewrite_drivers.inc"
#include "gateway/rewrite_commset.inc"
#include "gateway/rewrite_prompt.inc"

/** GW_SELFTEST=1: at the first call of init_graphics, both versions of these routines run on the same inputs (the mode numbers around the valid ones, random pictures, the
 *  detection with the BIOS of the emulation); the registers, all memory, the video state and the port writes must be the same. */
void selfTestVideoHelpers() {
	static bool done = false;
	if (done)
		return;
	done = true;
	struct Case {
		uint32_t ea;
		uint16_t args[6];
		int count;
		uint16_t bx;                      // 0: as it is
		bool regs;                        // a register routine: ax, bx, cx are given (and ax, bx, cx, es compared)
		uint16_t ax, cx;
		std::vector<std::pair<uint32_t, uint8_t> > pokes;
	};
	std::vector<Case> cases;
	uint32_t seed = 7;
	struct Rng {
		uint32_t &s;
		unsigned next(unsigned n) { s = s * 1103515245u + 12345u; return (s >> 16) % n; }
	} rng = {seed};
	const uint32_t base = lin(kLibraryDataSegment, 0);
	const uint32_t scratch = 0xE0000;
	struct Add {
		std::vector<Case> &cases;
		void operator()(uint32_t ea, int count, uint16_t a0, uint16_t a1, uint16_t a2, uint16_t a3 = 0, uint16_t a4 = 0, uint16_t bx = 0) {
			Case k;
			k.ea = ea;
			k.args[0] = a0; k.args[1] = a1; k.args[2] = a2; k.args[3] = a3; k.args[4] = a4; k.args[5] = 0;
			k.count = count;
			k.bx = bx;
			k.regs = false;
			k.ax = k.cx = 0;
			cases.push_back(k);
		}
	} add = {cases};
	const uint16_t modes[] = {0xFFFF, 0, 1, 2, 3, 4, 5, 6, 7, 8, 0x100};
	for (size_t i = 0; i < sizeof modes / sizeof modes[0]; i++) {
		const uint16_t m = modes[i];
		add(0x2A4E6, 1, m, 0, 0);
		add(0x2A5C6, 1, m, 0, 0);
		add(0x2A9C7, 3, (uint16_t)(1 + rng.next(700)), (uint16_t)(1 + rng.next(400)), m);
		add(0x2A9C7, 3, (uint16_t)(1 + rng.next(700)), (uint16_t)(1 + rng.next(400)), m);
		for (int kind = 0; kind < 3; kind++) {
			add(0x2A51C, 1, (uint16_t)kind, 0, 0);
			cases.back().pokes.push_back(std::make_pair(base + kVideoIndexVariable, (uint8_t)m));
			cases.back().pokes.push_back(std::make_pair(base + kVideoIndexVariable + 1, (uint8_t)(m >> 8)));
		}
		add(0x2A597, 0, 0, 0, 0);
		cases.back().pokes.push_back(std::make_pair(base + kVideoIndexVariable, (uint8_t)m));
		cases.back().pokes.push_back(std::make_pair(base + kVideoIndexVariable + 1, (uint8_t)(m >> 8)));
	}
	for (int i = 0; i < 40; i++) {                       // pictures: a record of random sizes at E000:0000
		add(0x2A933, 5, 0, (uint16_t)rng.next(700), (uint16_t)rng.next(500), 0, 0xE000);
		Case &k = cases.back();
		const uint16_t fields[][2] = {{0, (uint16_t)(i % 5 == 0 ? 0xCA01 : 0xCA00)}, {0x0A, (uint16_t)(300 + rng.next(200))}, {0x0C, (uint16_t)(500 + rng.next(300))},
			{0x12, (uint16_t)(1 + rng.next(4))}, {0x13, (uint16_t)(1 + rng.next(8))}, {0x14, (uint16_t)(1 + rng.next(100))}, {0x18, (uint16_t)rng.next(65536)}, {0x1A, (uint16_t)rng.next(65536)}};
		for (int f = 0; f < 8; f++) {
			k.pokes.push_back(std::make_pair(scratch + fields[f][0], (uint8_t)fields[f][1]));
			k.pokes.push_back(std::make_pair(scratch + fields[f][0] + 1, (uint8_t)(fields[f][1] >> 8)));
		}
	}
	for (int i = 0; i < 3; i++) {
		add(0x2A622, 0, 0, 0, 0, 0, 0, i == 0 ? 0x5637 : 0);
		if (i == 2) {
			static const char sig[] = "VGA=";
			for (int j = 0; j < 4; j++)
				cases.back().pokes.push_back(std::make_pair((uint32_t)(0xC0000 + 0x7D + j), (uint8_t)sig[j]));
		}
	}
	add(0x2A6F8, 2, 0x0100, 0xE000, 0);
	add(0x22954, 0, 0, 0, 0);
	cases.back().pokes.push_back(std::make_pair(base + kStatusPortVariable, (uint8_t)0xDA));          // (init_graphics has not set the port yet)
	cases.back().pokes.push_back(std::make_pair(base + kStatusPortVariable + 1, (uint8_t)3));
	for (int i = 0; i < 4; i++) {
		add(0x2297C, 0, 0, 0, 0);
		cases.back().pokes.push_back(std::make_pair(base + kStatusPortVariable, (uint8_t)0xDA));
		cases.back().pokes.push_back(std::make_pair(base + kStatusPortVariable + 1, (uint8_t)3));
		cases.back().pokes.push_back(std::make_pair(base + kAdapterTypeVariable, (uint8_t)(i == 3 ? 4 : 5)));
		cases.back().pokes.push_back(std::make_pair(base + kVideoModeVariable, (uint8_t)(i == 0 ? 0 : i == 1 ? 3 : 2)));
	}
	for (int i = 0; i < 3; i++) {
		add(i == 0 ? 0x2ABB4 : i == 1 ? 0x2AE22 : 0x2B3A0, 0, 0, 0, 0);
	}
	add(0x2C7A4, 0, 0, 0, 0);
	for (int i = 0; i < 4; i++) {
		add(0x2BFC0, 1, (uint16_t)i, 0, 0);
		add(0x2BFF2, 4, (uint16_t)rng.next(400), (uint16_t)rng.next(640), (uint16_t)rng.next(100), (uint16_t)rng.next(100));
		add(0x2BECC, 2, (uint16_t)rng.next(5), (uint16_t)rng.next(65536), 0);
		add(0x2C666, 2, (uint16_t)rng.next(400), (uint16_t)rng.next(640), 0);
	}
	const uint32_t kRegisterRoutines[] = {0x2B584, 0x2B5B7, 0x2B5A5, 0x2B55C, 0x2C02E};
	for (size_t r = 0; r < sizeof kRegisterRoutines / sizeof kRegisterRoutines[0]; r++)
		for (int i = 0; i < 12; i++) {
			add(kRegisterRoutines[r], 0, 0, 0, 0);
			Case &k = cases.back();
			k.regs = true;
			k.ax = (uint16_t)(i < 6 ? rng.next(350) : rng.next(65536));
			k.bx = (uint16_t)(i < 6 ? rng.next(800) : rng.next(65536));
			if (k.bx == 0)
				k.bx = 1;
			k.cx = (uint16_t)rng.next(65536);
			if (kRegisterRoutines[r] == 0x2C02E) {                       // the clipping rectangle
				static const uint16_t kClip[4] = {100, 50, 500, 300};
				for (int f = 0; f < 4; f++) {
					k.pokes.push_back(std::make_pair(base + kScreenStateOffset + kStateClipLeft + 2 * f, (uint8_t)kClip[f]));
					k.pokes.push_back(std::make_pair(base + kScreenStateOffset + kStateClipLeft + 2 * f + 1, (uint8_t)(kClip[f] >> 8)));
				}
				k.ax = (uint16_t)(40 + rng.next(520));
				k.bx = (uint16_t)(20 + rng.next(330));
			}
		}
	std::vector<uint8_t> memory(g_mem, g_mem + 0x100000);
	const size_t videoSize = hwVideoSize();
	std::vector<uint8_t> video(videoSize);
	hwVideoSave(&video[0]);
	const bool hashing = g_hashOn;
	int failures = 0;
	for (size_t t = 0; t < cases.size() && failures < 10; t++) {
		const Case &k = cases[t];
		static const bool detail = getenv("GW_SELFTEST_DETAIL") != 0;
		if (detail)
			fprintf(stderr, "[selftest] video helper case %d: %05X%c", (int)t, (unsigned)k.ea, 10);
		uint32_t result[2];
		bool carry[2];
		uint16_t regsOut[2][4];
		uint64_t ports[2];
		std::vector<uint8_t> after[2], videoAfter[2];
		for (int run = 0; run < 2; run++) {
			std::copy(memory.begin(), memory.end(), g_mem);
			hwVideoRestore(&video[0]);
			for (size_t p = 0; p < k.pokes.size(); p++)
				g_mem[k.pokes[p].first] = k.pokes[p].second;
			Cpu savedCpu = c;
			if (k.bx)
				c.bx = k.bx;
			if (k.regs) {
				c.ax = k.ax;
				c.cx = k.cx;
			}
			c.cf = false;
			g_hashOn = true;
			g_hashVal = 1;
			g_rewriteSuspended = run == 0;
			result[run] = callWithWords(k.ea, k.args, k.count);
			g_rewriteSuspended = false;
			carry[run] = c.cf;
			regsOut[run][0] = c.ax; regsOut[run][1] = c.bx; regsOut[run][2] = c.cx; regsOut[run][3] = c.es;
			ports[run] = g_hashVal ^ hwVideoHash();
			c = savedCpu;
			after[run].assign(g_mem, g_mem + 0x100000);
			std::fill(after[run].begin() + lin(c.ss, 0), after[run].begin() + lin(c.ss, c.sp), 0);          // (the dead part of the stack)
			videoAfter[run].resize(videoSize);
			hwVideoSave(&videoAfter[run][0]);
		}
		const bool wantsDx = k.ea == 0x2A5C6 || k.ea == 0x2A933 || k.ea == 0x2A9C7;
		const bool wantsCarry = k.ea == 0x2A5C6 || k.ea == 0x2C02E;
		const bool sameRegs = !k.regs || (regsOut[0][0] == regsOut[1][0] && regsOut[0][1] == regsOut[1][1] && regsOut[0][2] == regsOut[1][2] && regsOut[0][3] == regsOut[1][3]);
		const bool noResult = k.ea == 0x2ABB4 || k.ea == 0x2AE22 || k.ea == 0x2B3A0;                  // (they leave the entry address in ax; no caller looks at it)
		const bool same = sameRegs && (k.regs || noResult || (uint16_t)result[0] == (uint16_t)result[1]) && (!wantsDx || (result[0] >> 16) == (result[1] >> 16)) && (!wantsCarry || carry[0] == carry[1]) &&
			ports[0] == ports[1] && after[0] == after[1] && videoAfter[0] == videoAfter[1];
		if (!same) {
			size_t first = 0;
			while (first < after[0].size() && after[0][first] == after[1][first])
				first++;
			fprintf(stderr, "[selftest] video helper %05X differs (case %d, args %04X %04X %04X): result %08X/%08X, carry %d/%d, ports %s, memory %s (first at %05X), video %s%c", (unsigned)k.ea, (int)t,
				k.args[0], k.args[1], k.args[2], (unsigned)result[0], (unsigned)result[1], carry[0], carry[1], ports[0] != ports[1] ? "differ" : "same", after[0] != after[1] ? "differs" : "same",
				(unsigned)first, videoAfter[0] != videoAfter[1] ? "differs" : "same", 10);
			failures++;
		}
	}
	std::copy(memory.begin(), memory.end(), g_mem);
	hwVideoRestore(&video[0]);
	g_hashOn = hashing;
	fprintf(stderr, "[selftest] video helpers: %d cases, %d differences%c", (int)cases.size(), failures, 10);
}

/** the part of init_graphics after the hardware has been looked at; false when the mode cannot be shown */
bool initGraphicsDisplay(int16_t mode) {
	const uint16_t entrySp = c.sp;
	c.sp = (uint16_t)(c.sp - 10);                    // (the original's frame: 8 bytes for the hardware data, the saved bp)
	const uint16_t frame = c.sp;
	const uint16_t query[2] = {frame, c.ss};
	callWithWords(kHardwareQueryEa, query, 2);
	const uint16_t adapter = rb(c.ss, frame), monitor = rb(c.ss, (uint16_t)(frame + 1));
	ww(c.ds, kAdapterTypeVariable, adapter);
	int16_t useMode = mode;                          // the mode as the drivers know it (an EGA with 256K+ shows modes 4..7 as variants)
	if (mode == 4 && adapter == 5 && monitor >= 4) {
		switch (callWithWords(kDetectEgaEa, 0, 0) & 0xFFFF) {
		case 1: case 5: useMode = 4; break;
		case 2: useMode = 5; break;
		case 3: useMode = 6; break;
		case 4: useMode = 7; break;
		default: c.sp = entrySp; return false;
		}
	}
	const bool ega = (adapter == 4 || adapter == 5) && monitor >= 4;
	ww(c.ds, kHasEgaVariable, ega ? 1 : 0);
	if (mode != 3) {
		if (!ega) { c.sp = entrySp; return false; }
	} else {
		if ((int16_t)rw(c.ds, (uint16_t)(kModeLimitTable + 2 * adapter)) < mode || (int16_t)rw(c.ds, (uint16_t)(kMonitorLimitTable + 2 * monitor)) < mode) { c.sp = entrySp; return false; }
	}
	ww(c.ds, kStatusPortVariable, monitor == 4 ? 0x3BA : 0x3DA);
	const uint16_t biosMode = (uint16_t)useMode;
	if (callWithWords(kSetBiosModeEa, &biosMode, 1) & 0xFFFF) { c.sp = entrySp; return false; }
	const uint16_t one = 1;
	if (callWithWords(kSetPaletteModeEa, &one, 1) & 0xFFFF) { c.sp = entrySp; return false; }
	ww(c.ds, kVideoModeVariable, (uint16_t)mode);
	callWithWords(kSetUpDriverEa, 0, 0);
	const uint16_t at = (uint16_t)(2 * mode);
	for (int i = 0; i < 4; i++)                      // width, height, aspect ratios from the tables
		setDisplayField(i, rw(c.ds, (uint16_t)(kDisplayTables + 10 * i + at)));
	const int16_t rowsValue = (int16_t)(displayField(kFieldHeight) + 1);
	const int16_t divisor = (int16_t)displayField(kFieldAspectY);
	const int16_t columns = divisor != 0 ? (int16_t)(rowsValue / divisor) : 0;
	setDisplayField(kFieldColumns, (uint16_t)columns);
	setDisplayField(kFieldRows, (uint16_t)(((int16_t)((uint16_t)columns - (columns < 0 ? 0xFFFF : 0))) >> 1));
	setDisplayField(kFieldBits, rw(c.ds, (uint16_t)(kDisplayTables + 40 + at)));
	static const uint16_t kFlags[3][5] = {{0, 0, 1, 1, 1}, {0, 2, 1, 0xFF, 0xFF}, {0xF, 2, 1, 0, 0xF}};
	const uint16_t *flags = kFlags[mode == 0 ? 0 : mode == 3 ? 1 : 2];
	for (int i = 0; i < 5; i++)
		setDisplayField(kFieldA + i, flags[i]);
	ww(c.ds, 0xA23E, flags[4]);
	ww(c.ds, 0xA23C, flags[4]);
	ww(c.ds, 0xA23A, 0);
	ww(c.ds, 0x12DC, 0);
	const uint16_t clip[4] = {displayField(kFieldHeight), displayField(kFieldWidth), 0, 0};
	callWithWords(kSetClipEa, clip, 4);
	const uint16_t enable = 1;
	callWithWords(kEnableClipEa, &enable, 1);
	c.sp = entrySp;
	return true;
}

/** GW_SELFTEST=1: at the first call both versions set up every mode number (-1 .. 5) from the same machine state; all memory, the video state, the hash of the port writes and
 *  the result are compared. */
void selfTestInitGraphics() {
	static bool done = false;
	if (done)
		return;
	done = true;
	std::vector<uint8_t> memory(g_mem, g_mem + 0x100000), after[2];
	const size_t videoSize = hwVideoSize();
	std::vector<uint8_t> video(videoSize), videoAfter[2];
	hwVideoSave(&video[0]);
	const bool hashing = g_hashOn;
	int failures = 0;
	for (int mode = -1; mode <= 5; mode++) {
		uint64_t ports[2];
		uint16_t result[2];
		for (int run = 0; run < 2; run++) {
			std::copy(memory.begin(), memory.end(), g_mem);
			hwVideoRestore(&video[0]);
			Cpu savedCpu = c;
			g_hashOn = true;
			g_hashVal = 1;
			g_rewriteSuspended = run == 0;
			push((uint16_t)mode);
			callRoutine(0x2262E);
			g_rewriteSuspended = false;
			result[run] = c.ax;
			c = savedCpu;
			ports[run] = g_hashVal ^ hwVideoHash();
			after[run].assign(g_mem, g_mem + 0x100000);
			std::fill(after[run].begin() + lin(c.ss, 0), after[run].begin() + lin(c.ss, c.sp), 0);          // (the dead part of the stack holds the original's locals)
			videoAfter[run].resize(videoSize);
			hwVideoSave(&videoAfter[run][0]);
		}
		if (result[0] != result[1] || ports[0] != ports[1] || after[0] != after[1] || videoAfter[0] != videoAfter[1]) {
			size_t first = 0;
			while (first < after[0].size() && after[0][first] == after[1][first])
				first++;
			fprintf(stderr, "[selftest] init_graphics(%d) differs: result %u/%u, ports %s, memory %s (first at %05X), video %s%c", mode, result[0], result[1], ports[0] != ports[1] ? "differ" : "same",
				after[0] != after[1] ? "differs" : "same", (unsigned)first, videoAfter[0] != videoAfter[1] ? "differs" : "same", 10);
			failures++;
		}
	}
	std::copy(memory.begin(), memory.end(), g_mem);
	hwVideoRestore(&video[0]);
	g_hashOn = hashing;
	fprintf(stderr, "[selftest] init_graphics: 7 modes, %d differences%c", failures, 10);
}

/** init_graphics(mode) (0x2262E): 1 when the mode could be set up; retf (the caller removes the argument) */
void initGraphicsRoutine(uint16_t) {
	static const bool selfTest = getenv("GW_SELFTEST") != 0;
	if (selfTest) {
		selfTestVideoHelpers();
		selfTestInitGraphics();
	}
	const int16_t mode = (int16_t)farArg(0);
	const uint16_t savedSi = c.si;
	ww(c.ds, kVideoModeVariable, 0xFFFF);
	const bool done = mode >= 0 && mode <= 4 && initGraphicsDisplay(mode);
	c.ax = done ? 1 : 0;
	if (done)
		c.es = displaySegment(kFieldHeight);
	c.si = savedSi;
	returnFar(0);
}

/* ------------------------------------------------------------------ the item lists of the text windows (sub_170F6) */

enum {
	// the variables of the item menus: DS word/byte tables with one entry per menu window
	kMenuCurrentWindow = 0x8572,        // the window handle that the mouse routine is asked about
	kMenuLastWindow = 0x8832, kMenuLastFirst = 0x8834, kMenuLastSelected = 0x8836,   // what was drawn the last time (the first item and the selected item; -1 = nothing)
	kMenuEntrySize = 0xB1D4,            // word: the number of words (or bytes) one item takes in its table
	kMenuTextLength = 0xB1D8,           // word: the characters of an item that are shown
	kMenuRows = 0xB1DC,                 // word: the number of rows shown
	kMenuFirstItem = 0xB1EC,            // word: the first item shown
	kMenuSelected = 0xB1F0,             // word: the selected item (drawn highlighted)
	kMenuTable = 0xB1F4,                // far pointer (4 bytes per window): the items; first word 0xFFFF = the text is in the table, else word string numbers
	kMenuFocusItem = 0xB1FC,            // byte: the item with the dashed frame (0 = none)
	kMenuItemCount = 0xB1FE,            // word: the number of items
	kMenuFlags = 0xB20A,                // byte: bit 0 = the first letter of an item is capitalised
	kCharacterClass = 0x3707,           // byte per character: bit 1 = lower case
	kStringTableSegment = 0x9B9C,       // word: the segment of the table of far string pointers (10 bytes per string, the pointer at +0x552)
	kFontSegment = 0x9B96,              // word: the segment with the text window's font metrics (the row height at +0x38)
	kJoinSelected = 0x883A, kPrefixOne = 0x883C, kJoinFocus = 0x883E, kPrefixTwo = 0x8840, kJoinAll = 0x8842, kPrefixThree = 0x8844,   // the strings between and before the words of an item
	kMenuWindowIndexEa = 0x16930,       // sub_16930(window handle): the index of the menu window, -1 when there is none
	kStringCopyEa = 0x1AD9A, kStringAppendEa = 0x1AD54,
	kWindowOriginEa = 0x28D17,          // (window handle, far pointer to the column, far pointer to the row): the text origin of a window
	kHideCursorEa = 0x24DE8, kRestoreCursorEa = 0x24CB0,
	kClearTextEa = 0x16394, kPrintHighlightedEa = 0x1621F, kMoveTextCursorEa = 0x22E78, kPrintTextEa = 0x22F26,
	kSetColourEa = 0x230D6, kMovePenEa = 0x2C666, kDrawLineToEa = 0x2C696, kSetLinePatternEa = 0x2BECC
};

/** one run of the item menu refresh: draws the items of the window that changed since last time and the dashed frame of the focus item */
class MenuRefresh {
public:
	MenuRefresh(uint16_t mode, uint16_t bp) : _mode(mode), _bp(bp), _window(0), _entrySize(0), _textLength(0), _rows(0), _first(0), _selected(0), _row(0), _left(0), _top(0) {}
	int16_t run();
private:
	uint16_t buffer1() const { return (uint16_t)(_bp - 0x62); }      // the item's text on the stack (as in the original's frame)
	uint16_t buffer2() const { return (uint16_t)(_bp - 0x2A); }      // the text with its prefix
	uint16_t windowWord(uint16_t table) const { return rw(c.ds, (uint16_t)(table + 2 * _window)); }
	uint16_t windowByte(uint16_t table) const { return rb(c.ds, (uint16_t)(table + _window)); }
	uint16_t tableOffset() const { return rw(c.ds, (uint16_t)(kMenuTable + 4 * _window)); }
	uint16_t tableSegment() const { return rw(c.ds, (uint16_t)(kMenuTable + 4 * _window + 2)); }
	void copyString(uint16_t destination, uint16_t segment, uint16_t offset) { const uint16_t a[4] = {destination, c.ss, offset, segment}; callWithWords(kStringCopyEa, a, 4); }
	void appendString(uint16_t destination, uint16_t segment, uint16_t offset) { const uint16_t a[4] = {destination, c.ss, offset, segment}; callWithWords(kStringAppendEa, a, 4); }
	/** the far string with the number that the item list gives (strings are 10 bytes apart in the table) */
	void stringOf(uint16_t number, uint16_t &segment, uint16_t &offset) const {
		const uint16_t at = (uint16_t)(10 * number), table = rw(c.ds, kStringTableSegment);
		offset = rw(table, (uint16_t)(at + 0x552));
		segment = rw(table, (uint16_t)(at + 0x554));
	}
	void buildItem(uint16_t item, uint16_t joiner);
	void buildLine(uint16_t prefix);
	void clearAndPrint(uint16_t row);
	void printHighlighted(uint16_t row);
	void drawItem(uint16_t item, uint16_t joiner, uint16_t prefix, bool highlight);
	void drawFocusFrame();
	uint16_t at(uint16_t offset) const { return (uint16_t)(offset); }

	uint16_t _mode, _bp;
	uint16_t _window, _entrySize, _textLength, _rows, _first, _selected;
	uint16_t _row;                 // the row of the item that is drawn, relative to the first one
	uint16_t _left, _top;          // the text origin of the window (from the mouse routine: column, row)
};

/** the text of an item into the first buffer: the characters in the table, or the strings with the numbers in the table, joined by the joiner string */
void MenuRefresh::buildItem(uint16_t item, uint16_t joiner) {
	uint16_t record = (uint16_t)(_entrySize * (uint16_t)(item + 1));
	const uint16_t tableOff = tableOffset(), tableSeg = tableSegment();
	if (rw(tableSeg, tableOff) == 0xFFFF) {
		for (uint16_t i = 0; (int16_t)i < (int16_t)_textLength; i++)
			wb(c.ss, (uint16_t)(buffer1() + i), rb(tableSeg, (uint16_t)((uint16_t)(tableOff + record) + i)));
	} else {
		uint16_t segment, offset;
		stringOf(rw(tableSeg, (uint16_t)(tableOff + 2 * record)), segment, offset);
		record++;
		copyString(buffer1(), segment, offset);
		for (uint16_t i = 1; (int16_t)_entrySize > (int16_t)i; i++) {
			const uint16_t number = rw(tableSeg, (uint16_t)(tableOff + 2 * record));
			if (number == 0)
				break;
			appendString(buffer1(), c.ds, joiner);
			record++;
			stringOf(number, segment, offset);
			appendString(buffer1(), segment, offset);
		}
	}
	if (windowByte(kMenuFlags) & 1) {                           // a capital first letter
		const int8_t first = (int8_t)rb(c.ss, buffer1());
		if (rb(c.ds, (uint16_t)(kCharacterClass + (int16_t)first)) & 2)
			wb(c.ss, buffer1(), (uint8_t)(first - 0x20));
	}
	wb(c.ss, (uint16_t)(buffer1() + _textLength), 0);
}

/** the line to print: the prefix (only at the left edge of the window) and the item's text */
void MenuRefresh::buildLine(uint16_t prefix) {
	if (_left == 0)
		copyString(buffer2(), c.ds, prefix);
	else
		wb(c.ss, buffer2(), 0);
	appendString(buffer2(), c.ss, buffer1());
	wb(c.ss, (uint16_t)(buffer2() + _textLength), 0);
}

void MenuRefresh::clearAndPrint(uint16_t row) {
	const uint16_t x = (uint16_t)(_left + 1), y = (uint16_t)(_top + row + 1);
	const uint16_t clear[3] = {x, y, _textLength};
	callWithWords(kClearTextEa, clear, 3);
	const uint16_t place[2] = {x, y};
	callWithWords(kMoveTextCursorEa, place, 2);
	const uint16_t text[2] = {buffer2(), c.ss};
	callWithWords(kPrintTextEa, text, 2);
}

void MenuRefresh::printHighlighted(uint16_t row) {
	const uint16_t args[5] = {(uint16_t)(_left + 1), (uint16_t)(_top + row + 1), buffer2(), c.ss, _textLength};
	callWithWords(kPrintHighlightedEa, args, 5);
}

/** draws one item of the list (highlighted when it is the selected one and the mode asks for it) */
void MenuRefresh::drawItem(uint16_t item, uint16_t joiner, uint16_t prefix, bool highlight) {
	if ((int16_t)windowWord(kMenuItemCount) > (int16_t)item)
		buildItem(item, joiner);
	else
		wb(c.ss, buffer1(), 0);
	buildLine(prefix);
	if (highlight)
		printHighlighted(_row);
	else
		clearAndPrint(_row);
}

/** the dashed frame of the focus item: erased with the colour 0, then drawn with the pattern 0xF0F0 in colour 15 */
void MenuRefresh::drawFocusFrame() {
	const uint16_t height = rw(rw(c.ds, kFontSegment), 0x38);
	const uint16_t top = (uint16_t)((uint16_t)(_top + _row) * height);
	const uint16_t left = (uint16_t)(_left << 3), right = (uint16_t)((uint16_t)((uint16_t)(_left + _textLength) << 3) + 3);
	const uint16_t from[2] = {top, left}, to[2] = {top, right};
	uint16_t colour = 0;
	callWithWords(kSetColourEa, &colour, 1);
	callWithWords(kMovePenEa, from, 2);
	callWithWords(kDrawLineToEa, to, 2);
	const uint16_t dashed[2] = {1, 0xF0F0};
	callWithWords(kSetLinePatternEa, dashed, 2);
	colour = 0xF;
	callWithWords(kSetColourEa, &colour, 1);
	callWithWords(kMovePenEa, from, 2);
	callWithWords(kDrawLineToEa, to, 2);
	const uint16_t solid[2] = {1, 0xFFFF};
	callWithWords(kSetLinePatternEa, solid, 2);
}

int16_t MenuRefresh::run() {
	static const bool log = getenv("GW_REWRITELOG") != 0;
	const uint16_t handle = rw(c.ds, kMenuCurrentWindow);
	const int16_t window = (int16_t)callWithWords(kMenuWindowIndexEa, &handle, 1);
	if (window < 0)
		return window;
	_window = (uint16_t)window;
	_first = windowWord(kMenuFirstItem);
	_selected = windowWord(kMenuSelected);
	_rows = windowWord(kMenuRows);
	_entrySize = windowWord(kMenuEntrySize);
	_textLength = windowWord(kMenuTextLength);
	const uint16_t origin[5] = {handle, (uint16_t)(_bp - 0x34), c.ss, (uint16_t)(_bp - 0x3A), c.ss};
	callWithWords(kWindowOriginEa, origin, 5);
	const uint16_t cursor = (uint16_t)callWithWords(kHideCursorEa, 0, 0);
	// (the mouse routine wrote the origin onto the stack: the column at bp - 0x34, the row at bp - 0x3A)
	_left = rw(c.ss, (uint16_t)(_bp - 0x34));
	_top = rw(c.ss, (uint16_t)(_bp - 0x3A));
	const bool sameMenu = window == (int16_t)rw(c.ds, kMenuLastWindow) && _first == rw(c.ds, kMenuLastFirst);
	if (sameMenu) {
		const uint16_t lastSelected = rw(c.ds, kMenuLastSelected);
		if (_selected != lastSelected && (int16_t)lastSelected >= 0 && (int16_t)windowWord(kMenuItemCount) > (int16_t)lastSelected) {
			if (log) fprintf(stderr, "[menu] plain redraw of the old selection%c", 10);
			_row = (uint16_t)(lastSelected - _first);
			drawItem(lastSelected, kJoinSelected, kPrefixOne, false);          // the previously selected item is drawn plainly again
		}
		if (log) fprintf(stderr, "[menu] redraw of the selection, mode %u%c", _mode, 10);
		_row = (uint16_t)(_selected - _first);
		drawItem(_selected, kJoinFocus, kPrefixTwo, _mode == 1);
		const int16_t focus = (int8_t)windowByte(kMenuFocusItem);
		if ((int16_t)rw(c.ds, kMenuLastSelected) == focus || (int16_t)_selected == focus)
			ww(c.ds, kMenuLastFirst, 0xFFFF);                                  // the frame has to be drawn again
	} else {
		if (log) fprintf(stderr, "[menu] all rows%c", 10);
		for (_row = 0; (int16_t)_row < (int16_t)_rows; _row++) {
			const uint16_t item = (uint16_t)(_row + _first);
			drawItem(item, kJoinAll, kPrefixThree, _selected == item && _mode == 1);
		}
	}
	if (windowByte(kMenuFocusItem) != 0 && !(window == (int16_t)rw(c.ds, kMenuLastWindow) && _first == rw(c.ds, kMenuLastFirst))) {
		_row = (uint16_t)((int8_t)windowByte(kMenuFocusItem) - (int16_t)_first);
		if ((int16_t)_row >= 0 && (int16_t)_row <= (int16_t)_rows) {
			if (log) fprintf(stderr, "[menu] focus frame%c", 10);
			drawFocusFrame();
		}
	}
	callWithWords(kRestoreCursorEa, &cursor, 1);
	ww(c.ds, kMenuLastWindow, _window);
	ww(c.ds, kMenuLastFirst, _first);
	ww(c.ds, kMenuLastSelected, _selected);
	return (int16_t)_selected;
}

/** sub_170F6(mode): refreshes the item list of the current menu window (mode 1 highlights the selected item); retf (the caller removes the argument) */
void menuRefreshRoutine(uint16_t) {
	const uint16_t mode = farArg(0);
	const uint16_t entrySp = c.sp, savedSi = c.si;
	const uint16_t bp = (uint16_t)(entrySp - 2);                  // the original's frame: saved bp, 0x6A bytes of locals, saved si
	c.sp = (uint16_t)(bp - 0x6A - 2);
	MenuRefresh menu(mode, bp);
	c.ax = (uint16_t)menu.run();
	c.si = savedSi;
	c.sp = entrySp;
	returnFar(0);
}

/* ------------------------------------------------------------------ the AdLib driver's register level (opl2.cpp) */

enum { kOpl2PatchSegmentVariable = 0x8FE6, kOpl2BuiltinPatchSegment = 0x401A, kOpl2UpdateChannelFrequencyEa = 0x1D7DA };

class EmulatedOpl2Host : public Opl2Host {
public:
	EmulatedOpl2Host() : lastRead(0), lastPort(0) {}
	virtual uint8_t variable8(uint16_t offset) { return rb(c.ds, offset); }
	virtual uint16_t variable16(uint16_t offset) { return rw(c.ds, offset); }
	virtual void setVariable8(uint16_t offset, uint8_t value) { wb(c.ds, offset, value); }
	virtual void setVariable16(uint16_t offset, uint16_t value) { ww(c.ds, offset, value); }
	virtual uint8_t patch8(uint16_t offset) { return rb(rw(c.ds, kOpl2PatchSegmentVariable), offset); }
	virtual uint8_t builtinPatch8(uint16_t offset) { return rb(kOpl2BuiltinPatchSegment, offset); }
	virtual void setBuiltinPatch8(uint16_t offset, uint8_t value) { wb(kOpl2BuiltinPatchSegment, offset, value); }
	virtual void portOut(uint16_t port, uint8_t value) { hwOut(port, value); }
	virtual uint8_t portIn(uint16_t port) { lastPort = port; return lastRead = hwIn(port); }
	virtual void callWriteRegister(uint8_t reg, uint8_t value) {          // (a host call of the generated code: it counts for the sound's time base)
		const intptr_t args[2] = {reg, value};
		hostCall("Opl2_writeRegister", args, 2);
	}
	virtual void updateChannelFrequency(uint16_t channel) {
		push(channel);
		callRoutine(kOpl2UpdateChannelFrequencyEa);
		c.sp = (uint16_t)(c.sp + 2);
	}
	uint8_t lastRead;
	uint16_t lastPort;
};

/** the values of a patch given as an array of words in memory (the low bytes count) or of bytes */
class EmulatedPatchSource : public Opl2PatchSource {
public:
	EmulatedPatchSource(uint16_t seg, uint16_t off, unsigned stride) : _seg(seg), _off(off), _stride(stride) {}
	virtual uint8_t value(unsigned index) { return rb(_seg, (uint16_t)(_off + index * _stride)); }
private:
	uint16_t _seg, _off;
	unsigned _stride;
};

/** GW_SELFTEST=1: at the first register write both versions of every AdLib routine run from random driver state (random variables and patch tables, random arguments); the
 *  chip port traffic (writes and the number of status reads), the memory of the driver, the result and the registers that the callers can see are compared. */
void selfTestOpl2() {
	static bool done = false;
	if (done)
		return;
	done = true;
	struct Case { uint32_t ea; const char *name; int args; };
	static const Case cases[] = {
		{0x1CAF6, "writeRegister", 2}, {0x1CD72, "detect", 0}, {0x1CE20, "initialise", 0}, {0x1CEC0, "setRhythmMode", 1}, {0x1CF1C, "enableWaveformSelect", 1},
		{0x1CF6E, "setMasterVolume", 1}, {0x1CF90, "setDepths", 3}, {0x1D1FE, "loadDefaultPatches", 0}, {0x1D2FC, "loadPatch", 4}, {0x1D366, "loadPatchBytes", 4},
		{0x1D448, "applyPatch", 1}, {0x1D492, "setOperatorVolume", 1}
	};
	struct Range { uint16_t seg; uint16_t from, to; };
	const uint16_t patchSeg = rw(c.ds, kOpl2PatchSegmentVariable);
	fprintf(stderr, "[selftest] AdLib: patch segment variable %04X, built in %04X%c", patchSeg, kOpl2BuiltinPatchSegment, 10);
	const Range ranges[3] = {{c.ds, 0x9D30, 0x9D70}, {patchSeg, 0, 0x600}, {kOpl2BuiltinPatchSegment, 0, 0x600}};
	std::vector<uint8_t> original[3];
	for (int r = 0; r < 3; r++)
		for (uint16_t a = ranges[r].from; a < ranges[r].to; a++)
			original[r].push_back(rb(ranges[r].seg, a));
	const uint16_t savedPort = rw(c.ds, 0xBCB0), savedVolume = rw(c.ds, 0xBCB2);
	const bool hashing = g_hashOn;
	const uint32_t savedStateLo = g_hashStateLo, savedStateLen = g_hashStateLen;
	g_hashStateLen = 0;
	uint32_t seed = 4242;
	struct Rng {
		uint32_t &s;
		unsigned next(unsigned n) { s = s * 1103515245u + 12345u; return (s >> 16) % n; }
	} rng = {seed};
	int failures = 0, trials = 0;
	for (int t = 0; t < 60 * (int)(sizeof cases / sizeof cases[0]) && failures < 20; t++) {
		const Case &test = cases[t % (sizeof cases / sizeof cases[0])];
		// the same random start for both versions: a variable area, tables and arguments
		std::vector<uint8_t> start[3];
		for (int r = 0; r < 3; r++)
			for (uint16_t a = ranges[r].from; a < ranges[r].to; a++)
				start[r].push_back((uint8_t)rng.next(256));
		const bool rhythm = rng.next(2) != 0;
		const uint16_t args[4] = {(uint16_t)rng.next(18), (uint16_t)(0x400 + rng.next(0x40)), kOpl2BuiltinPatchSegment, (uint16_t)rng.next(256)};
		uint16_t argument[4] = {args[0], args[1], args[2], args[3]};
		if (test.ea == 0x1CAF6) { argument[0] = (uint16_t)rng.next(256); argument[1] = (uint16_t)rng.next(256); }
		if (test.ea == 0x1CF6E) argument[0] = (uint16_t)rng.next(20);
		if (test.ea == 0x1CEC0 || test.ea == 0x1CF1C || test.ea == 0x1CF90) { argument[0] = (uint16_t)rng.next(2); argument[1] = (uint16_t)rng.next(2); argument[2] = (uint16_t)rng.next(2); }
		uint64_t traffic[2];
		std::vector<uint8_t> after[2][3];
		uint16_t axAfter[2], bxAfter[2], cxAfter[2], dxAfter[2];
		for (int run = 0; run < 2; run++) {
			for (int r = 0; r < 3; r++)
				for (uint16_t a = ranges[r].from; a < ranges[r].to; a++)
					wb(ranges[r].seg, a, start[r][a - ranges[r].from]);
			wb(c.ds, 0x9D33, rhythm ? 1 : 0);
			ww(c.ds, 0xBCB0, savedPort);
			ww(c.ds, 0xBCB2, savedVolume);
			Cpu savedCpu = c;
			g_oplTraffic = 1;
			g_rewriteSuspended = run == 0;
			for (int i = test.args - 1; i >= 0; i--)
				push(argument[i]);
			c.ax = 0x1234; c.bx = 0x2345; c.cx = 0x3456; c.dx = 0x4567;
			callRoutine(test.ea);
			g_rewriteSuspended = false;
			axAfter[run] = c.ax; bxAfter[run] = c.bx; cxAfter[run] = c.cx; dxAfter[run] = c.dx;
			c = savedCpu;
			traffic[run] = g_oplTraffic;
			for (int r = 0; r < 3; r++)
				for (uint16_t a = ranges[r].from; a < ranges[r].to; a++)
					after[run][r].push_back(rb(ranges[r].seg, a));
		}
		trials++;
		bool memoryDiffers = false;
		for (int r = 0; r < 3; r++)
			memoryDiffers = memoryDiffers || after[0][r] != after[1][r];
		if (traffic[0] != traffic[1] || memoryDiffers || (test.ea == 0x1CD72 && axAfter[0] != axAfter[1])) {
			fprintf(stderr, "[selftest] AdLib %s differs (trial %d, rhythm %d, args %u %u %u %u): ports %s, memory %s, ax %04X/%04X bx %04X/%04X cx %04X/%04X dx %04X/%04X%c", test.name, t, rhythm,
				argument[0], argument[1], argument[2], argument[3], traffic[0] != traffic[1] ? "differ" : "same", memoryDiffers ? "differs" : "same",
				axAfter[0], axAfter[1], bxAfter[0], bxAfter[1], cxAfter[0], cxAfter[1], dxAfter[0], dxAfter[1], 10);
			failures++;
		}
	}
	for (int r = 0; r < 3; r++)
		for (uint16_t a = ranges[r].from; a < ranges[r].to; a++)
			wb(ranges[r].seg, a, original[r][a - ranges[r].from]);
	ww(c.ds, 0xBCB0, savedPort);
	ww(c.ds, 0xBCB2, savedVolume);
	g_hashOn = hashing;
	g_hashStateLo = savedStateLo;
	g_hashStateLen = savedStateLen;
	fprintf(stderr, "[selftest] AdLib: %d trials, %d differences%c", trials, failures, 10);
}

/** the AdLib routines: (entry, name) -> one adapter each; all return with a plain retf */
void opl2WriteRegisterRoutine(uint16_t) {
	static const bool selfTest = getenv("GW_SELFTEST") != 0;
	if (selfTest) {
		selfTestOpl2();
		selfTestCLibrary();          // (the first routine that runs in every walk; the C library is tested from here as well)
	}
	const uint16_t reg = farArg(0), value = farArg(1);
	EmulatedOpl2Host host;
	Opl2Driver(host).writeRegister((uint8_t)reg, (uint8_t)value);
	c.dx = rw(c.ds, 0xBCB0);
	c.ax = (uint16_t)((value & 0xFF00) | host.lastRead);
	returnFar(0);
}
void opl2DetectRoutine(uint16_t) {
	KeepRegs keep;
	EmulatedOpl2Host host;
	c.ax = Opl2Driver(host).detect();
	returnFar(0);
}
void opl2InitRoutine(uint16_t) {
	KeepRegs keep;
	EmulatedOpl2Host host;
	Opl2Driver(host).initialise();
	returnFar(0);
}
void opl2SetRhythmModeRoutine(uint16_t) {
	const uint16_t on = farArg(0);
	KeepRegs keep;
	EmulatedOpl2Host host;
	Opl2Driver(host).setRhythmMode(on);
	returnFar(0);
}
void opl2EnableWaveformSelectRoutine(uint16_t) {
	const uint16_t on = farArg(0);
	KeepRegs keep;
	EmulatedOpl2Host host;
	Opl2Driver(host).enableWaveformSelect(on);
	returnFar(0);
}
void opl2SetMasterVolumeRoutine(uint16_t) {
	const uint16_t volume = farArg(0);
	EmulatedOpl2Host host;
	Opl2Driver(host).setMasterVolume(volume);
	returnFar(0);
}
void opl2SetDepthsRoutine(uint16_t) {
	const uint8_t tremolo = (uint8_t)farArg(0), vibrato = (uint8_t)farArg(1), noteSelect = (uint8_t)farArg(2);
	EmulatedOpl2Host host;
	Opl2Driver(host).setDepths(tremolo, vibrato, noteSelect);
	returnFar(0);
}
void opl2LoadDefaultPatchesRoutine(uint16_t) {
	KeepRegs keep;
	EmulatedOpl2Host host;
	Opl2Driver(host).loadDefaultPatches();
	returnFar(0);
}
/** loadPatch(operator, far pointer to 13 words, extra): the values are the low bytes of words */
void opl2LoadPatchRoutine(uint16_t) {
	const uint16_t op = farArg(0), off = farArg(1), seg = farArg(2), extra = farArg(3);
	KeepRegs keep;
	EmulatedOpl2Host host;
	EmulatedPatchSource source(seg, off, 2);
	Opl2Driver(host).loadPatch(op, source, extra);
	returnFar(0);
}
/** the same for 13 bytes */
void opl2LoadPatchBytesRoutine(uint16_t) {
	const uint16_t op = farArg(0), off = farArg(1), seg = farArg(2), extra = farArg(3);
	KeepRegs keep;
	EmulatedOpl2Host host;
	EmulatedPatchSource source(seg, off, 1);
	Opl2Driver(host).loadPatch(op, source, extra);
	returnFar(0);
}
void opl2ApplyPatchRoutine(uint16_t) {
	const uint16_t op = farArg(0);
	EmulatedOpl2Host host;
	Opl2Driver(host).applyPatch(op);
	returnFar(0);
}
void opl2SetOperatorVolumeRoutine(uint16_t) {
	const uint16_t op = farArg(0);
	KeepRegs keep;
	EmulatedOpl2Host host;
	Opl2Driver(host).setOperatorVolume(op);
	returnFar(0);
}

/** Screen_fillRect(left, top, right, bottom, flags); retf 0Ah */
void screenFillRectRoutine(uint16_t) {
	KeepRegs keep;
	ScreenState s;
	loadState(s);
	EmulatedScreenDriver driver;
	c.ax = screenFillRect(s, driver, farArg(4), farArg(3), farArg(2), farArg(1), (int16_t)farArg(0));
	storeState(s);
	returnFar(10);
}
/** Screen_drawLine(x, y); retf 4 */
void screenDrawLineRoutine(uint16_t) {
	KeepRegs keep;
	ScreenState s;
	loadState(s);
	EmulatedScreenDriver driver;
	c.ax = screenDrawLine(s, driver, farArg(1), farArg(0));
	storeState(s);
	returnFar(4);
}
/** sub_2C1BC(x, y, value): sets a pixel; retf 6 */
void screenPlotRoutine(uint16_t) {
	KeepRegs keep;
	ScreenState s;
	loadState(s);
	EmulatedScreenDriver driver;
	c.ax = screenPlot(s, driver, farArg(2), farArg(1), farArg(0));
	storeState(s);
	returnFar(6);
}


} // namespace

/** the drawing state of the screen layer is in the emulated data segment; its bytes are compared at the end of every call, not write by write (the rewrite stores it in one go) */
void rewriteStateRange(uint32_t *lo, uint32_t *len) {
#ifndef GW_GAME2
	*lo = lin(kDataSeg, kScreenStateOffset);
	*len = kScreenStateSize;
#else
	*lo = *len = 0;
#endif
}

const RewriteEntry kRewriteTable[] = {
#ifndef GW_GAME2          // (the addresses are those of Gateway; Gateway II has none yet)
    {0x1CAF6, opl2WriteRegisterRoutine, kLogSp, 0, "Opl2_writeRegister"},
    {0x1CD72, opl2DetectRoutine, kLogAx | kLogSp, 0, "Opl2_detect"},
    {0x1CE20, opl2InitRoutine, kLogSp, 0, "Opl2_initialise"},
    {0x1CEC0, opl2SetRhythmModeRoutine, kLogSp, 0, "Opl2_setRhythmMode"},
    {0x1CF1C, opl2EnableWaveformSelectRoutine, kLogSp, 0, "Opl2_enableWaveformSelect"},
    {0x1CF6E, opl2SetMasterVolumeRoutine, kLogSp, 0, "Opl2_setMasterVolume"},
    {0x1CF90, opl2SetDepthsRoutine, kLogSp, 0, "Opl2_setDepths"},
    {0x1D1FE, opl2LoadDefaultPatchesRoutine, kLogSp, 0, "Opl2_loadDefaultPatches"},
    {0x1D2FC, opl2LoadPatchRoutine, kLogSp, 0, "Opl2_loadOperatorPatch"},
    {0x1D366, opl2LoadPatchBytesRoutine, kLogSp, 0, "Opl2_loadOperatorPatchBytes"},
    {0x1D448, opl2ApplyPatchRoutine, kLogSp, 0, "Opl2_applyOperatorSettings"},
    {0x1D492, opl2SetOperatorVolumeRoutine, kLogSp, 0, "Opl2_setOperatorVolume"},
    {0x2BCA5, imageAllocateSurfaceRoutine, kLogAx | kLogSp, 0, "Image_allocateSurface"},
    {0x2BD18, memoryReleaseRoutine, kLogAx | kLogSp, 0, "Memory_Release"},
    {0x2A4E6, setVideoIndexRoutine, kLogAx | kLogSp, 0, "sub_2A4E6"},
    {0x2A51C, setBiosModeRoutine, kLogAx | kLogSp, 0, "sub_2A51C"},
    {0x2A597, validIndexRoutine, kLogAx | kLogSp, 0, "sub_2A597"},
    {0x2A5C6, videoEntryRoutine, kLogAx | kLogDx | kLogSp, 0, "sub_2A5C6"},
    {0x2A622, detectDisplayRoutine, kLogAx | kLogSp, 0, "sub_2A622"},
    {0x2A6F8, hardwareQueryRoutine, kLogAx | kLogSp, 0, "sub_2A6F8"},
    {0x2A933, surfacePixelAddressRoutine, kLogAx | kLogDx | kLogSp, 0, "sub_2A933"},
    {0x2A9C7, surfaceSizeRoutine, kLogAx | kLogDx | kLogSp, 0, "sub_2A9C7"},
    {0x2ABB4, initClearRoutinesRoutine, kLogSp, 0, "Video_InitClearScreen"},
    {0x2AE22, initDrawRoutinesRoutine, kLogSp, 0, "video_init_draw"},
    {0x2B3A0, initDraw2RoutinesRoutine, kLogSp, 0, "video_init_proc2"},
    {0x2C7A4, initDriverTableRoutine, kLogSp, 0, "Screen_setVTable"},
    {0x2BFC0, screenEnableClipRoutine, kLogAx | kLogSp, 0, "sub_2BFC0"},
    {0x2BFF2, screenSetClipRoutine, kLogAx | kLogSp, 0, "sub_2BFF2"},
    {0x2BECC, screenSetLineStyleRoutine, kLogAx | kLogSp, 0, "sub_2BECC"},
    {0x2C666, screenMoveToRoutine, kLogAx | kLogSp, 0, "sub_2C666"},
    {0x2C02E, screenOutsideClipRoutine, kLogAx | kLogBx | kLogSp, 0, "sub_2C02E"},
    {0x2B584, pixelAddress80Routine, kLogAx | kLogBx | kLogCx | kLogEs | kLogSp, 0, "sub_2B584"},
    {0x2B5B7, pixelAddress100Routine, kLogAx | kLogBx | kLogCx | kLogEs | kLogSp, 0, "sub_2B5B7"},
    {0x2B5A5, pixelAddress320Routine, kLogAx | kLogBx | kLogEs | kLogSp, 0, "sub_2B5A5"},
    {0x2B55C, pixelAddressCgaRoutine, kLogAx | kLogBx | kLogCx | kLogEs | kLogSp, 0, "sub_2B55C"},
    {0x22954, waitForRetraceRoutine, kLogSp, 0, "sub_22954"},
    {0x2297C, resetAttributePaletteRoutine, kLogSp, 0, "sub_2297C"},
    {0x2262E, initGraphicsRoutine, kLogAx | kLogSp, 0, "init_graphics"},
    {0x170F6, menuRefreshRoutine, kLogAx | kLogSp, 0, "sub_170F6"},
    {0x1AD54, strcatRoutine, kLogAx | kLogDx | kLogSp, 0, "_strcat"},
    {0x1AD9A, strcpyRoutine, kLogAx | kLogDx | kLogSp, 0, "_strcpy"},
    {0x1C2BC, strcmpRoutine, kLogAx | kLogSp, 0, "_strcmp"},
    {0x1C600, strlwrRoutine, kLogAx | kLogDx | kLogSp, 0, "_strlwr"},
    {0x1C650, memsetRoutine, kLogAx | kLogDx | kLogSp, 0, "_memset"},
    {0x1BF64, longShiftLeftRoutine, kLogAx | kLogCx | kLogDx | kLogSp, 0, "__aFlshl"},
    {0x2142A, pictureDecode, kLogAx | kLogSp, pictureDecodeScratch, "PictureDecoder_decode"},
    {0x2AD0E, surfaceDrawRoutine, kLogAx | kLogSp, 0, "Surface_draw"},
    {0x2AB1C, videoClearScreenRoutine, kLogAx | kLogSp, 0, "Video_ClearScreen"},
    {0x2BBBA, surfaceRecordRoutine, kLogAx | kLogSp, 0, "sub_2BBBA"},
    {0x2B256, surfaceReadRoutine, kLogAx | kLogSp, 0, "Surface_draw2"},
    {0x2B6D4, surfaceCopyRoutine, kLogAx | kLogSp, 0, "sub_2B6D4"},
    {0x2C055, clipLineRoutine, kLogAx | kLogBx | kLogCx | kLogDx | kLogSp, 0, "sub_2C055"},
    {0x2C2EB, plotLinearRoutine, kLogAx | kLogSp, 0, "sub_2C2EB"},
    {kCommsetShowEa, commsetShowRoutine, kLogSp, 0, "Commset_show"},
    {kPromptForFilenameEa, promptForFilenameRoutine, kLogAx | kLogDx | kLogSp, 0, "prompt_for_filename"},
    {0x22AFC, screenSetPaletteRoutine, kLogSp, 0, "Screen_setEGAPalette"},
    {kScrollEa, windowScrollRoutine, kLogSp, 0, "Window_scroll"},
    {0x2C28E, planarPlotRoutine<0x2C28E, 0x50, true>, kLogAx | kLogSp, 0, "Screen_plotEga"},
    {0x2C341, planarPlotRoutine<0x2C341, 0x64, false>, kLogAx | kLogSp, 0, "Screen_plotEga800"},
    {0x2C6D1, screenSpanRoutine, kLogAx | kLogSp, 0, "Screen_dispatchSpanFill"},
    {0x2CDCE, screenFillRectRoutine, kLogAx | kLogSp, 0, "Screen_fillRect"},
    {0x2C696, screenDrawLineRoutine, kLogAx | kLogSp, 0, "Screen_drawLine"},
    {0x2C1BC, screenPlotRoutine, kLogSp, 0, "Screen_plot"},          // (ax is undefined for a pixel outside the clipping rectangle)
#endif
    {0, 0, 0, 0, 0}};

} // namespace GW
