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
	g_sp = 0x8000;     // top of the emulated stack segment (0xE0000..0xE7FFF), the heap follows at 0xE8000
	return true;
}

} // namespace GW
