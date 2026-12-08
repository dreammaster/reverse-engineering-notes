/* Routines of the original's assembly code that were rewritten as readable C++ (the rest runs as the translation of reversing/asm2cpp.py).
 *
 * A rewritten routine is entered like a translated one (the registers and the stack as the caller left them, the return address on top) and leaves the same way:
 * the adapters here read the arguments from the stack, call the readable code and set the results.  kRewriteTable lists them with the registers that count as
 * results (logMask) and the memory that is only scratch (the work area of the routine, which the readable code does not keep): the comparison of a run that uses the
 * rewrites with one that does not (GW_NOREWRITE=1, see cpu86.cpp: GW_EMUHASH) looks at those and nothing else.
 */
#include "gateway/cpu86_ops.h"
#include "gateway/dcl.h"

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

} // namespace

const RewriteEntry kRewriteTable[] = {
#ifndef GW_GAME2          // (the addresses are those of Gateway; Gateway II has none yet)
    {0x2142A, pictureDecode, kLogAx | kLogSp, pictureDecodeScratch, "PictureDecoder_decode"},
#endif
    {0, 0, 0, 0, 0}};

} // namespace GW
