#include "rgd.h"
#include <string.h>

static bool rd(const uint8_t *d, size_t size, size_t off, void *dst, size_t n) {
	if (off > size || n > size - off) return false;
	memcpy(dst, d + off, n);
	return true;
}

bool rgd_parse(const uint8_t *d, size_t size, RgdFile &o) {
	if (!rd(d, size, 0, o.hdr, sizeof(o.hdr))) return false;
	o.numRegions = o.hdr[2];
	uint32_t posN = o.hdr[15], posOff = o.hdr[16], eo = o.hdr[6];
	o.positions.resize((size_t)posN * 3);
	for (uint32_t i = 0; i < posN * 3; i++)
		if (!rd(d, size, posOff + (size_t)i * 8, &o.positions[i], 8)) return false;
	uint32_t n;
	if (!rd(d, size, eo, &n, 4)) return false;
	o.entries.resize(n);
	for (uint32_t i = 0; i < n; i++) {
		RgdEntry &e = o.entries[i];
		if (!rd(d, size, eo + 8 + 16 * (size_t)i, &e.orientation, 8) || !rd(d, size, eo + 16 + 16 * (size_t)i, &e.posIndex, 4) || !rd(d, size, eo + 20 + 16 * (size_t)i, &e.region, 4)) return false;
		if (e.posIndex >= posN) return false;
		memcpy(e.pos, &o.positions[(size_t)e.posIndex * 3], 24);
	}
	return true;
}
