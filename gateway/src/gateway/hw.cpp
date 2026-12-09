/* The hardware the interpreted code (cpu86.cpp) talks to: an EGA/VGA card (planar video memory at segment 0xA000, sequencer / graphics controller / attribute
 * controller / DAC ports, BIOS int 10h) and the few DOS / BIOS interrupts the graphics and sound routines use.
 *
 * The flat image of the original program occupies the linear addresses 0xA0000..0xBFFFF too (overlay code and data), so video memory is not in g_mem: the
 * interpreter sends accesses through a segment register that holds exactly 0xA000 here.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "gateway/cpu86_ops.h"
#include <time.h>
#include "gateway/rt.h"
#include "gateway/sound.h"
#include "gateway/host.h"

namespace GW {

namespace {

enum { kPlaneSize = 0x10000 };

struct Video {
	uint8_t mode;                  // BIOS mode number
	uint8_t plane[4][kPlaneSize];
	uint8_t latch[4];
	// sequencer
	uint8_t seqIndex, seq[8];
	// graphics controller
	uint8_t gcIndex, gc[9];
	// attribute controller
	bool attrFlip;
	uint8_t attrIndex, attr[32];
	// CRT controller
	uint8_t crtIndex, crt[32];
	// DAC
	uint8_t dac[256][3];
	uint8_t dacWriteIndex, dacReadIndex, dacComp;
	uint8_t miscOutput;
	uint8_t status;
	unsigned statusReads;
	uint8_t cga[0x4000];           // a sink for segment 0xB800
	uint8_t curRow, curCol;        // BIOS text cursor (a cell of the character grid, also in the graphics modes)
};

Video v;

void defaultPalette() {
	static const uint8_t kCga[16][3] = {{0, 0, 0}, {0, 0, 42}, {0, 42, 0}, {0, 42, 42}, {42, 0, 0}, {42, 0, 42}, {42, 21, 0}, {42, 42, 42},
	                                    {21, 21, 21}, {21, 21, 63}, {21, 63, 21}, {21, 63, 63}, {63, 21, 21}, {63, 21, 63}, {63, 63, 21}, {63, 63, 63}};
	::memset(v.dac, 0, sizeof v.dac);
	// the EGA compatible attribute palette of the BIOS: 0..5, 0x14, 7, 0x38..0x3F select these DAC entries
	static const uint8_t kAttr[16] = {0, 1, 2, 3, 4, 5, 0x14, 7, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F};
	for (int i = 0; i < 16; i++) {
		v.attr[i] = kAttr[i];
		::memcpy(v.dac[i], kCga[i], 3);              // the VGA BIOS default: the first sixteen DAC entries are the EGA colours in order too
		::memcpy(v.dac[kAttr[i]], kCga[i], 3);
	}
}

void setMode(uint8_t mode) {
	v.mode = mode;
	::memset(v.plane, 0, sizeof v.plane);
	::memset(v.gc, 0, sizeof v.gc);
	v.gc[8] = 0xFF;
	v.seq[2] = 0x0F;
	v.gc[7] = 0x0F;
	defaultPalette();
}

uint8_t rotr8(uint8_t x, int n) { return (uint8_t)((x >> n) | (x << (8 - n))); }

uint8_t logicOp(uint8_t data, uint8_t latch, int fn) {
	switch (fn) {
	case 1: return data & latch;
	case 2: return data | latch;
	case 3: return data ^ latch;
	default: return data;
	}
}

/** the ROM fonts of the BIOS (8x16 and 8x8, see tools/extract_vgafont.py): the BIOS draws its characters in the graphics modes with them */
const uint8_t *romFont(int height) {
	static std::vector<uint8_t> data;
	static bool tried = false;
	if (!tried) {
		tried = true;
		std::string path;
		if (const char *e = getenv("GW_VGAFONT"))
			path = e;
		else if (const char *g = getenv("GW_GAME"))
			path = std::string(g) + "/VGAFONT.BIN";
		if (FILE *f = fopen(path.c_str(), "rb")) {
			data.resize(256 * 16 + 256 * 8);
			if (fread(&data[0], 1, data.size(), f) != data.size())
				data.clear();
			fclose(f);
		}
		if (data.empty())
			fprintf(stderr, "[hw] no VGA ROM font (GW_VGAFONT, or VGAFONT.BIN in the game folder): BIOS text is not drawn%c", 10);
	}
	if (data.empty())
		return 0;
	return height >= 14 ? &data[0] : &data[256 * 16];
}

int cellHeight() {
	switch (v.mode) {
	case 0x0D:
	case 0x0E:
		return 8;
	case 0x10:
		return 14;
	default:
		return 16;
	}
}

/** one pixel of the planar graphics modes (colour 0..15; with `xorIt` the colour is xored into the pixel) */
void putPixel(int x, int y, uint8_t color, bool xorIt) {
	int width = v.mode == 0x0D ? 40 : 80;
	uint32_t off = (uint32_t)y * width + (uint32_t)x / 8 + (((uint32_t)v.crt[0x0C] << 8) | v.crt[0x0D]);
	uint8_t mask = (uint8_t)(0x80 >> (x & 7));
	if (off >= kPlaneSize)
		return;
	for (int p = 0; p < 4; p++) {
		uint8_t bit = ((color >> p) & 1) ? mask : 0;
		if (xorIt)
			v.plane[p][off] ^= bit;
		else
			v.plane[p][off] = (uint8_t)((v.plane[p][off] & ~mask) | bit);
	}
}

/** BIOS write character at a cell (graphics modes): a set bit of the glyph is drawn in the attribute colour, a clear bit in colour 0 (bit 7 of the attribute: xor) */
void writeChar(int col, int row, uint8_t ch, uint8_t attr) {
	const uint8_t *font = romFont(cellHeight());
	if (!font || v.mode < 0x0D)
		return;
	int h = cellHeight();
	const uint8_t *g = font + (size_t)ch * (h >= 14 ? 16 : 8);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < 8; x++) {
			bool on = ((g[y] >> (7 - x)) & 1) != 0;
			if (on)
				putPixel(col * 8 + x, row * h + y, attr & 0x0F, (attr & 0x80) != 0);
			else if (!(attr & 0x80))
				putPixel(col * 8 + x, row * h + y, 0, false);
		}
}

} // namespace

bool hwIsVideoSegment(uint16_t seg) { return seg == 0xA000 || seg == 0xB800; }

bool hwPlanarReady() {
	// a planar mode with the registers as the graphics library leaves them: write mode 0, no rotation, bit mask all, set/reset off, all planes enabled
	return v.mode >= 0x0D && v.mode != 0x13 && v.gc[1] == 0 && v.gc[3] == 0 && (v.gc[5] & 0x0B) == 0 && v.gc[8] == 0xFF && (v.seq[2] & 0x0F) == 0x0F && v.gc[7] == 0x0F;
}

void hwPlanarOp(uint16_t off, uint8_t mask, uint8_t color, int function) {
	for (int p = 0; p < 4; p++) {
		const uint8_t data = (color & (1 << p)) ? 0xFF : 0;
		const uint8_t old = v.plane[p][off];
		v.plane[p][off] = (uint8_t)((logicOp(data, old, function) & mask) | (old & ~mask));
		v.latch[p] = old;          // (the read of a read-modify-write loads the latches)
	}
}

void hwPlanarCombine(uint16_t off, uint8_t bitMask, uint8_t planeMask, uint8_t data, int function) {
	for (int p = 0; p < 4; p++) {
		if (!(planeMask & (1 << p)))
			continue;
		const uint8_t old = v.plane[p][off];
		v.plane[p][off] = (uint8_t)((logicOp(data, old, function) & bitMask) | (old & ~bitMask));
		v.latch[p] = old;
	}
}

bool hwPlanarFill(uint16_t offset, uint16_t count, uint8_t colour) {
	// the original sets map mask F, bit mask FF, write mode 2 (a byte of the colour into the first byte), function replace, then write mode 1 (the latches go to count bytes) and
	// write mode 0 again: the registers end up as hwPlanarReady wants them, with the mode register 0 and the latches holding the colour
	if (!hwPlanarReady() || v.gc[5] != 0 || v.seq[2] != 0x0F)
		return false;
	for (int p = 0; p < 4; p++) {
		const uint8_t data = (colour & (1 << p)) ? 0xFF : 0;
		for (unsigned i = 0; i < (count ? count : 1u); i++)
			v.plane[p][(uint16_t)(offset + i)] = data;
		v.latch[p] = data;
	}
	v.seqIndex = 2;                // (the index registers stay where the original leaves them: map mask, mode register)
	v.gcIndex = 5;
	return true;
}

size_t hwVideoSize() { return sizeof v.plane + sizeof v.cga; }
void hwVideoSave(uint8_t *buffer) {
	::memcpy(buffer, v.plane, sizeof v.plane);
	::memcpy(buffer + sizeof v.plane, v.cga, sizeof v.cga);
}
void hwVideoRestore(const uint8_t *buffer) {
	::memcpy(v.plane, buffer, sizeof v.plane);
	::memcpy(v.cga, buffer + sizeof v.plane, sizeof v.cga);
}

void hwVideoDump(const char *path) {
	FILE *f = fopen(path, "wb");
	if (f) {
		fwrite(v.plane, 1, sizeof v.plane, f);
		fwrite(v.gc, 1, sizeof v.gc, f);
		fclose(f);
	}
}

uint64_t hwVideoHash() {
	uint64_t h = 0xCBF29CE484222325ULL;
	const uint64_t *w = (const uint64_t *)v.plane;
	for (size_t i = 0; i < sizeof v.plane / 8; i++)
		h = (h ^ w[i]) * 0x100000001B3ULL;
	for (int i = 0; i < 9; i++)
		h = (h ^ v.gc[i]) * 0x100000001B3ULL;
	for (int i = 0; i < 8; i++)
		h = (h ^ v.seq[i]) * 0x100000001B3ULL;
	return h;
}

uint8_t hwVideoRead(uint16_t seg, uint16_t off) {
	if (seg == 0xB800)
		return v.cga[off & 0x3FFF];
	if (v.mode == 0x13)
		return v.plane[0][off];          // chain-4 layout is not modelled: mode 13h is plane 0, linearly (hwVideoWrite does the same)
	for (int p = 0; p < 4; p++)
		v.latch[p] = v.plane[p][off];
	if (!(v.gc[5] & 8))
		return v.latch[v.gc[4] & 3];
	// read mode 1: colour compare
	uint8_t result = 0xFF;
	for (int p = 0; p < 4; p++) {
		if (!(v.gc[7] & (1 << p)))
			continue;
		uint8_t want = (v.gc[2] & (1 << p)) ? 0xFF : 0;
		result &= (uint8_t)~(v.latch[p] ^ want);
	}
	return result;
}

void hwVideoWrite(uint16_t seg, uint16_t off, uint8_t val) {
	if (seg == 0xB800) {
		v.cga[off & 0x3FFF] = val;
		return;
	}
	if (v.mode == 0x13) {
		v.plane[0][(uint16_t)off] = val;
		return;
	}
	int wm = v.gc[5] & 3;
	int fn = (v.gc[3] >> 3) & 3;
	int rot = v.gc[3] & 7;
	uint8_t mapMask = v.seq[2] & 0x0F;
	for (int p = 0; p < 4; p++) {
		if (!(mapMask & (1 << p)))
			continue;
		uint8_t data, mask = v.gc[8];
		switch (wm) {
		case 0:
			if (v.gc[1] & (1 << p))
				data = (v.gc[0] & (1 << p)) ? 0xFF : 0;
			else
				data = rot ? rotr8(val, rot) : val;
			data = logicOp(data, v.latch[p], fn);
			break;
		case 1:
			v.plane[p][off] = v.latch[p];
			continue;
		case 2:
			data = (val & (1 << p)) ? 0xFF : 0;
			data = logicOp(data, v.latch[p], fn);
			break;
		default:
			mask = (uint8_t)((rot ? rotr8(val, rot) : val) & v.gc[8]);
			data = (v.gc[0] & (1 << p)) ? 0xFF : 0;
			data = logicOp(data, v.latch[p], fn);
			break;
		}
		v.plane[p][off] = (uint8_t)((data & mask) | (v.latch[p] & ~mask));
	}
}

uint64_t g_oplTraffic = 1;

uint8_t hwIn(uint16_t port) {
	{
		uint8_t sv;
		if (soundIn(port, sv)) {
			g_oplTraffic = (g_oplTraffic ^ (0xF1000 + port)) * 0x100000001B3ULL;          // (every read of the status register advances the chip's clock: the number of them counts)
			return sv;
		}
	}
	switch (port) {
	case 0x3C0: return v.attrIndex;
	case 0x3C1: return v.attr[v.attrIndex & 31];
	case 0x3C4: return v.seqIndex;
	case 0x3C5: return v.seq[v.seqIndex & 7];
	case 0x3C7: return 3;
	case 0x3C8: return v.dacWriteIndex;
	case 0x3C9: {
		uint8_t r = v.dac[v.dacReadIndex][v.dacComp];
		if (++v.dacComp == 3) {
			v.dacComp = 0;
			v.dacReadIndex++;
		}
		return r;
	}
	case 0x3CC: return v.miscOutput;
	case 0x3CE: return v.gcIndex;
	case 0x3CF: return v.gc[v.gcIndex % 9];
	case 0x3D4: case 0x3B4: return v.crtIndex;
	case 0x3D5: case 0x3B5: return v.crt[v.crtIndex & 31];
	case 0x3DA: case 0x3BA:
		v.attrFlip = false;
		// the vertical retrace and display enable bits toggle so that the busy waits of the original end
		v.statusReads++;
		return (uint8_t)(((v.statusReads >> 1) & 1) ? 0x09 : 0x00);
	case 0x3CD: return 0;
	default: return 0xFF;
	}
}

void hwOut(uint16_t port, uint8_t val) {
	if (g_hashOn && !(g_hashVideo && (port == 0x3CE || port == 0x3CF || port == 0x3C4 || port == 0x3C5)))          // (the graphics controller and sequencer are part of the video hash)
		hashMix(0xF0000 + port, val);
	if (soundOut(port, val)) {
		g_oplTraffic = (g_oplTraffic ^ (((uint64_t)port << 8) + val)) * 0x100000001B3ULL;
		return;
	}
	switch (port) {
	case 0x3C0:
		if (!v.attrFlip) {
			v.attrIndex = val & 0x3F;
		} else {
			v.attr[v.attrIndex & 31] = val;
		}
		v.attrFlip = !v.attrFlip;
		break;
	case 0x3C2: v.miscOutput = val; break;
	case 0x3C4: v.seqIndex = val; break;
	case 0x3C5: v.seq[v.seqIndex & 7] = val; break;
	case 0x3C6: break;
	case 0x3C7: v.dacReadIndex = val; v.dacComp = 0; break;
	case 0x3C8: v.dacWriteIndex = val; v.dacComp = 0; break;
	case 0x3C9:
		if (getenv("GW_DACDBG") && v.dacWriteIndex == (uint8_t)strtoul(getenv("GW_DACDBG"), 0, 10))          // debugging: writes of one DAC entry
			fprintf(stderr, "[dac] %d comp %d = %02X (cs:ip %04X:%04X, last host call %s)%c", v.dacWriteIndex, v.dacComp, val, g_cpu.cs, g_cpu.ip, hostLastCall(), 10);
		v.dac[v.dacWriteIndex][v.dacComp] = val & 0x3F;
		if (++v.dacComp == 3) {
			v.dacComp = 0;
			v.dacWriteIndex++;
		}
		break;
	case 0x3CE: v.gcIndex = val; break;
	case 0x3CF:
		if (v.gcIndex < 9)
			v.gc[v.gcIndex] = val;
		break;
	case 0x3D4: case 0x3B4: v.crtIndex = val; break;
	case 0x3D5: case 0x3B5: v.crt[v.crtIndex & 31] = val; break;
	default: break;
	}
}

static uint16_t rdw(uint32_t at) { return (uint16_t)(g_mem[at] | (g_mem[at + 1] << 8)); }

void hwInterrupt(Cpu &c, int n) {
	uint8_t ah = (uint8_t)(c.ax >> 8), al = (uint8_t)c.ax;
	static const bool intDbg = getenv("GW_INTDBG") != 0;
	if (intDbg)
		fprintf(stderr, "[int %02X] ax=%04X bx=%04X cx=%04X dx=%04X%c", n, c.ax, c.bx, c.cx, c.dx, 10);
	if (intDbg && n == 0x21 && ah == 0x40 && c.cx < 200)          // debugging: what the program writes (the C runtime's error messages go to handle 2)
		fprintf(stderr, "[dos write] '%.*s'%c", (int)c.cx, (const char *)&g_mem[((uint32_t)c.ds << 4) + c.dx], 10);
	switch (n) {
	case 0x10:
		switch (ah) {
		case 0x00: setMode(al & 0x7F); break;
		case 0x02: v.curRow = (uint8_t)(c.dx >> 8); v.curCol = (uint8_t)c.dx; break;
		case 0x03: c.dx = (uint16_t)((v.curRow << 8) | v.curCol); c.cx = 0x0607; break;
		case 0x09:
		case 0x0A:
			for (unsigned i = 0; i < (c.cx ? c.cx : 1u); i++)
				writeChar(v.curCol + (int)i, v.curRow, al, ah == 0x09 ? (uint8_t)c.bx : (uint8_t)0x0F);
			break;
		case 0x0E:
			if (al == 13)
				v.curCol = 0;
			else if (al == 10)
				v.curRow++;
			else if (al == 8) {
				if (v.curCol)
					v.curCol--;
			} else if (al != 7) {
				writeChar(v.curCol, v.curRow, al, (uint8_t)c.bx ? (uint8_t)c.bx : (uint8_t)0x0F);
				if (++v.curCol >= 80) {
					v.curCol = 0;
					v.curRow++;
				}
			}
			break;
		case 0x0F: c.ax = (uint16_t)((80 << 8) | v.mode); c.bx = (uint16_t)(c.bx & 0x00FF); break;
		case 0x10: {
			uint32_t table = ((uint32_t)c.es << 4) + c.dx;
			switch (al) {
			case 0x00: v.attr[c.bx & 15 & 0xFF] = (uint8_t)(c.bx >> 8); break;
			case 0x02:
				for (int i = 0; i < 16; i++)
					v.attr[i] = g_mem[table + i];
				break;
			case 0x10:
				v.dac[c.bx & 0xFF][0] = (uint8_t)(c.dx >> 8);
				v.dac[c.bx & 0xFF][1] = (uint8_t)(c.cx >> 8);
				v.dac[c.bx & 0xFF][2] = (uint8_t)c.cx;
				break;
			case 0x12:
				for (unsigned i = 0; i < c.cx; i++)
					for (int k = 0; k < 3; k++)
						v.dac[(c.bx + i) & 0xFF][k] = g_mem[table + 3 * i + k];
				break;
			case 0x15:
				c.dx = (uint16_t)((v.dac[c.bx & 0xFF][0] << 8) | 0);
				c.cx = (uint16_t)((v.dac[c.bx & 0xFF][1] << 8) | v.dac[c.bx & 0xFF][2]);
				break;
			case 0x17:
				for (unsigned i = 0; i < c.cx; i++)
					for (int k = 0; k < 3; k++)
						g_mem[table + 3 * i + k] = v.dac[(c.bx + i) & 0xFF][k];
				break;
			default: break;
			}
			break;
		}
		case 0x12:
			if ((c.bx & 0xFF) == 0x10) {        // EGA information: colour, 256K, the switches
				c.bx = 0x0003;
				c.cx = 0x0009;
			}
			break;
		case 0x1A:
			if (al == 0) {
				c.ax = 0x1A1A;
				c.bx = 0x0008;       // VGA with colour display
			}
			break;
		case 0x6F: break;                         // Video 7 installation check: not there (bx unchanged)
		default: break;
		}
		break;
	case 0x1A:
		if (ah == 0) {
			uint16_t t = getenv("GW_TIME") ? (uint16_t)(hostVirtualMs() * 18 / 1000) : (uint16_t)((uint64_t)clock() * 18 / CLOCKS_PER_SEC);
			c.dx = t;
			c.cx = 0;
			c.ax = 0;
		}
		break;
	case 0x21:
		switch (ah) {
		case 0x30: c.ax = 0x0005; break;
		case 0x02: if (getenv("GW_CONSOLE")) fputc((int)(c.dx & 0xFF), stderr); break;          // DOS console output (debugging: GW_CONSOLE=1 shows it)
		case 0x09: if (getenv("GW_CONSOLE")) for (uint32_t at = ((uint32_t)c.ds << 4) + c.dx; g_mem[at] != '$'; at++) fputc(g_mem[at], stderr); break;
		case 0x35: c.es = 0; c.bx = 0; break;
		case 0x48: {                     // allocate memory (the C runtime's far heap)
			uint16_t seg = 0;
			if (dosAllocate(c.bx, seg)) {
				c.ax = seg;
				c.cf = false;
			} else {
				c.ax = 8;
				c.bx = 0x1000;
				c.cf = true;
			}
			break;
		}
		case 0x49: dosFree(c.es); c.cf = false; break;
		case 0x4A: c.cf = false; break;      // resize: the blocks are not moved; asked sizes are assumed to fit
		default: break;
		}
		break;
	case 0x33:
		c.ax = 0;               // no mouse driver
		break;
	case 0x16:
		if (ah == 1)
			c.zf = true;          // no key
		else if (ah == 0)
			c.ax = 0;
		break;
	default: break;
	}
	(void)rdw;
}

uint8_t hwVideoMode() { return v.mode; }

/** 640x200 / 640x350 EGA/VGA planar: one byte per pixel with the colour index 0..15 */
bool hwDumpIndexed(int *width, int *height, uint8_t *pixels, int maxPixels) {
	int w = 640, h = v.mode == 0x0E ? 200 : (v.mode == 0x10 ? 350 : (v.mode == 0x12 ? 480 : 200));
	if (v.mode == 0x0D || v.mode == 0x13) {
		w = 320;
		h = 200;
	}
	if (w * h > maxPixels)
		return false;
	if (v.mode == 0x13) {          // the ship console: 320x200 with 256 colours, one byte per pixel (mode 13h is modelled linearly in plane 0)
		for (int i = 0; i < w * h; i++)
			pixels[i] = v.plane[0][i];
		*width = w;
		*height = h;
		return true;
	}
	uint16_t start = (uint16_t)((v.crt[0x0C] << 8) | v.crt[0x0D]);
	int stride = w / 8;
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			uint16_t at = (uint16_t)(start + y * stride + (x >> 3));
			int bit = 7 - (x & 7);
			int c = 0;
			for (int p = 0; p < 4; p++)
				c |= ((v.plane[p][at] >> bit) & 1) << p;
			pixels[y * w + x] = (uint8_t)c;
		}
	*width = w;
	*height = h;
	return true;
}

/** the visible screen as a binary PPM (P6) */
bool hwSavePPM(const char *path) {
	static uint8_t px[640 * 480];
	int w, h;
	if (!hwDumpIndexed(&w, &h, px, sizeof px))
		return false;
	if (getenv("GW_HWDBG")) {
		unsigned nz[4] = {0, 0, 0, 0};
		for (int p = 0; p < 4; p++)
			for (int i = 0; i < kPlaneSize; i++)
				nz[p] += v.plane[p][i] != 0;
		fprintf(stderr, "[hw] mode %02X, nonzero bytes per plane %u %u %u %u, start %02X%02X, palette:", v.mode, nz[0], nz[1], nz[2], nz[3], v.crt[12], v.crt[13]);
		for (int i = 0; i < 16; i++)
			fprintf(stderr, " %02X", v.attr[i]);
		fprintf(stderr, " dac:");
		for (int i = 0; i < 16; i++)
			fprintf(stderr, " %02X%02X%02X", v.dac[v.attr[i] & 0x3F][0], v.dac[v.attr[i] & 0x3F][1], v.dac[v.attr[i] & 0x3F][2]);
		fprintf(stderr, "\n");
	}
	if (getenv("GW_HWDBG") && v.mode == 0x13) {          // debugging: the palette index and DAC entry of the pixel GW_HWPIX=x,y
		unsigned hist[256] = {0};
		for (int i = 0; i < w * h; i++)
			hist[px[i]]++;
		fprintf(stderr, "[hw] palette indexes in use:");
		for (int i = 0; i < 256; i++)
			if (hist[i])
				fprintf(stderr, " %d:%u(%02X%02X%02X)", i, hist[i], v.dac[i][0], v.dac[i][1], v.dac[i][2]);
		fprintf(stderr, "%c", 10);
		const char *pp = getenv("GW_HWPIX");
		int px0 = 0, py0 = 0;
		if (pp && sscanf(pp, "%d,%d", &px0, &py0) == 2) {
			int idx = px[py0 * w + px0];
			fprintf(stderr, "[hw] pixel %d,%d index %d dac %02X %02X %02X%c", px0, py0, idx, v.dac[idx][0], v.dac[idx][1], v.dac[idx][2], 10);
		}
	}
	FILE *f = fopen(path, "wb");
	if (!f)
		return false;
	const int sx = v.mode == 0x13 ? 2 : 1;          // DOSBox shows the 320x200 modes doubled (640x400): the screenshots of both sides have the same size
	fprintf(f, "P6 %d %d 255 ", w * sx, h * sx);
	for (int y = 0; y < h * sx; y++)
		for (int x = 0; x < w * sx; x++) {
			uint8_t rgb[3];
			hwPaletteRGB(px[(y / sx) * w + x / sx], rgb);
			fwrite(rgb, 1, 3, f);
		}
	fclose(f);
	return true;
}

void hwPaletteRGB(int index, uint8_t *rgb) {
	const uint8_t *e = v.mode == 0x13 ? v.dac[index & 255] : v.dac[v.attr[index & 15] & 0x3F];
	for (int k = 0; k < 3; k++)
		rgb[k] = (uint8_t)((e[k] << 2) | (e[k] >> 4));
}

} // namespace GW
