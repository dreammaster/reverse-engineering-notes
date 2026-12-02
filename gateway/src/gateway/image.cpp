#include "gateway/image.h"

#include "gateway/rt.h"

namespace GW {

static uint16 rd16(const Common::Bytes &d, size_t o) {
	return (uint16)(d[o] | (d[o + 1] << 8));
}

bool loadImage(const Common::Bytes &d) {
	if (d.size() < 0x20 || d[0] != 'M' || d[1] != 'Z')
		return false;
	size_t headerBytes = (size_t)rd16(d, 8) * 16;
	size_t nrel = rd16(d, 6), relOff = rd16(d, 0x18);
	if (headerBytes >= d.size() || relOff + nrel * 4 > d.size())
		return false;
	size_t bodySize = d.size() - headerBytes;
	size_t base = (size_t)kLoadParagraph * 16;
	if (base + bodySize > kStackBase)
		return false;
	::memset(g_mem, 0, sizeof g_mem);
	::memcpy(&g_mem[base], &d[headerBytes], bodySize);
	for (size_t i = 0; i < nrel; i++) {
		size_t at = base + (size_t)rd16(d, relOff + 4 * i + 2) * 16 + rd16(d, relOff + 4 * i);
		if (at + 2 > base + bodySize)
			return false;
		uint16 v = (uint16)(g_mem[at] | (g_mem[at + 1] << 8));
		v = (uint16)(v + kLoadParagraph);
		g_mem[at] = (byte)(v & 0xFF);
		g_mem[at + 1] = (byte)(v >> 8);
	}
	// Known flattening problem: seg_D1286 (word at 0xD1286) refers to seg094 (0x4569), whose bytes are code; the number word table that sub_651B3 reads through it
	// (27 records of word index, value, 0) is at 0x65D7C - 0x6C, so the paragraph of the table is 0x65D1.
	g_mem[0xD1286] = 0xD1;
	g_mem[0xD1287] = 0x65;
	// seg_D1322 / the word behind it refer to seg099 (0x4A07, 0xA3 bytes of code); the weekday and month name pointer tables (7 + 12 far pointers) that sub_6B2B0 reads
	// through them are at 0x6DA00, so the paragraph is 0x6DA0.
	g_mem[0xD1322] = 0xA0;
	g_mem[0xD1323] = 0x6D;
	g_mem[0xD1324] = 0xA0;
	g_mem[0xD1325] = 0x6D;
	g_sp = 0x8000;     // top of the emulated stack segment (0xE0000..0xE7FFF), the heap follows at 0xE8000
	return true;
}

} // namespace GW
