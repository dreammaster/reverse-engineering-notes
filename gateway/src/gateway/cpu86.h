/* A small 8086/80186 interpreter for the routines of the original program that the decompiler could not turn into C++ (the graphics library, the picture
 * decoder, the sound drivers ...): hand written assembly with register calling conventions, port I/O and BIOS calls.
 *
 * It works on the same flat image (g_mem) as the generated code.  Calls out of the interpreted code reach generated functions (functable.inc) and host functions
 * through emuBridge(); the video hardware (ports, video memory at segment 0xA000, BIOS int 10h) is hw.cpp.
 */
#ifndef GATEWAY_CPU86_H
#define GATEWAY_CPU86_H

#include <stddef.h>
#include <stdint.h>

namespace GW {

struct Cpu {
	uint16_t ax, bx, cx, dx, sp, bp, si, di;
	uint16_t es, cs, ss, ds;
	uint16_t ip;
	bool cf, pf, af, zf, sf, tf, ifl, df, of;
};
extern Cpu g_cpu;

/** runs the function at cs:ip with cdecl style arguments (one word each) and returns ax (dx:ax when dwordRet) */
/** a call of the interpreted code to a C library helper that works on registers (__aFlshl: dx:ax <<= cl); true = done */
bool emuRegisterHelper(uint32_t target, uint16_t &ax, uint16_t &dx, uint16_t cx);
intptr_t emuCall(uint16_t entryCs, uint16_t entryIp, bool farCall, bool dwordRet, const intptr_t *args, int nargs);

/** a call of the interpreted code to `target` (linear): true when it was done by C++ (a generated or host function; the result goes to result), false to interpret it */
/** the bytes of arguments the callee at `ea` removes from the stack when it returns (ret N) */
unsigned emuPopBytes(uint32_t ea);
bool emuBridge(uint32_t target, const uint16_t *stackArgs, intptr_t *result);

/** hardware: software interrupts, port I/O and video memory (segment 0xA000) */
void hwInterrupt(Cpu &cpu, int n);
/** DOS memory of the host heap (int 21h 48h/49h) */
bool dosAllocate(uint16_t paragraphs, uint16_t &segment);
void dosFree(uint16_t segment);
uint8_t hwIn(uint16_t port);
void hwOut(uint16_t port, uint8_t v);
bool hwIsVideoSegment(uint16_t seg);
uint8_t hwVideoRead(uint16_t seg, uint16_t off);
void hwVideoWrite(uint16_t seg, uint16_t off, uint8_t v);
uint8_t hwVideoMode();
/** the planar graphics modes as the readable graphics code uses them (rewrite.cpp): ready = the graphics controller is in the state the original's routines leave it in */
bool hwPlanarReady();
/** for the pixels of the byte at `off` in mask: the colour is combined with the pixel by the function (0 replace, 1 and, 2 or, 3 xor) */
void hwPlanarOp(uint16_t off, uint8_t mask, uint8_t color, int function);
/** in the planes of planeMask the bits of the byte at off that are set in bitMask become function(data, old pixels) */
void hwPlanarCombine(uint16_t off, uint8_t bitMask, uint8_t planeMask, uint8_t data, int function);
/** fills count bytes from offset (wrapping at 64K) of all planes with the colour; false (nothing done) unless the graphics controller is in the state the clearing routine of the original expects */
bool hwPlanarFill(uint16_t offset, uint16_t count, uint8_t colour);
/** a hash of the video memory and the graphics controller (the traces of GW_EMUHASHVIDEO) */
uint64_t hwVideoHash();
void hwVideoDump(const char *path);
/** the planes of the planar modes, for tests that run a routine twice on the same screen */
size_t hwVideoSize();
void hwVideoSave(uint8_t *buffer);
void hwVideoRestore(const uint8_t *buffer);
/** the visible screen as colour indexes 0..15 (one byte per pixel) */
bool hwDumpIndexed(int *width, int *height, uint8_t *pixels, int maxPixels);
void hwPaletteRGB(int index, uint8_t *rgb);
bool hwSavePPM(const char *path);

/** a name/address table of the functions that are not generated (emutable.inc) */
struct EmuFn {
	uint32_t ea;
	uint16_t seg;          // paragraph of the segment of the disassembly the function is in (cs when it runs)
	const char *name;
	bool farProc;
	bool dwordRet;
};
const EmuFn *emuFind(uint32_t ea);
const EmuFn *emuFindName(const char *name);
/** the whole table (ends with an entry without a name) */
const EmuFn *emuTable();
void listMissingRewrites();          // GW_LISTMISSING=1 of gw_run: the translated routines without a readable rewrite
/** true for the code ranges that are interpreted even where a generated function exists (the graphics library, the picture decoder ...) */
bool emuForcedAt(uint32_t ea);

} // namespace GW

#endif
