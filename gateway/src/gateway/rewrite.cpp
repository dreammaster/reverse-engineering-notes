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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

/** the drivers are the translated routines of the original; they read the state from the emulated memory, so it is written back before and read again after a call */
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
			return kLineDriverPlanar;
		}
		if (fast == fastRoutineOf((uint16_t)(kDriverTableOffset + kGenericDriverIndex * kDriverEntrySize)))
			return kLineDriverGeneric;
		return kLineDriverOther;
	}
	virtual PlanarRaster &raster(const ScreenState &s) {
		_raster._color = (uint8_t)(s.penColor & 0x0F);
		_raster._function = s.writeMode & 3;
		return _raster;
	}

private:
	/** the planar frame buffer (A000:0, one byte of 8 pixels per plane) */
	struct Raster : PlanarRaster {
		uint16_t _stride;
		uint8_t _color;
		int _function;
		virtual void pixel(int16_t x, int16_t y) {
			hwPlanarOp((uint16_t)(((uint16_t)x >> 3) + (uint16_t)((uint16_t)y * _stride)), (uint8_t)(0x80 >> (x & 7)), _color, _function);
		}
		virtual void span(int16_t y, int16_t x0, int16_t x1, uint8_t pattern) {
			const uint16_t row = (uint16_t)((uint16_t)y * _stride);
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
	} _raster;
};

/** the routines keep ds, es, si and di (the original saves and restores them); bx, cx and dx are lost, which the callers (generated code) do not rely on */
struct KeepRegs {
	uint16_t si, di, ds, es;
	KeepRegs() : si(c.si), di(c.di), ds(c.ds), es(c.es) {}
	~KeepRegs() { c.si = si; c.di = di; c.ds = ds; c.es = es; }
};

/** Screen_dispatchSpanFill(x0, y0, x1, y1); retf 8.  A video mode whose drivers the readable code does not know goes to the translated routine. */
void screenSpanRoutine(uint16_t spl) {
	if (g_mem[lin(c.ds, kVTableReady)] != 1)
		callFar(kSpanFillSeg, kSetVTableOff, 0);
	{
		ScreenState s;
		loadState(s);
		EmulatedScreenDriver driver;
		const LineDriverKind kind = driver.lineDriver(s);
		static bool seen[4];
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
			translatedOnly(0x2C6D1)(spl);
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
    {0x2142A, pictureDecode, kLogAx | kLogSp, pictureDecodeScratch, "PictureDecoder_decode"},
    {0x2C6D1, screenSpanRoutine, kLogAx | kLogSp, 0, "Screen_dispatchSpanFill"},
    {0x2CDCE, screenFillRectRoutine, kLogAx | kLogSp, 0, "Screen_fillRect"},
    {0x2C696, screenDrawLineRoutine, kLogAx | kLogSp, 0, "Screen_drawLine"},
    {0x2C1BC, screenPlotRoutine, kLogSp, 0, "Screen_plot"},          // (ax is undefined for a pixel outside the clipping rectangle)
#endif
    {0, 0, 0, 0, 0}};

} // namespace GW
