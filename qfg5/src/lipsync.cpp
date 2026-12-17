#include "lipsync.h"

static uint16_t rd16(const uint8_t *p) {
	return (uint16_t)(p[0] | (p[1] << 8));
}

bool lipSyncParse(const uint8_t *d, size_t size, LipSync *out, std::string *err) {
	auto fail = [&](const char *m) {
		if (err)
			*err = m;
		return false;
	};
	out->visemes.clear();
	out->phonemes.clear();
	if (size < 8 || rd16(d) != 0x8E)
		return fail("not a sync track");
	size_t p = 2;
	for (;;) {
		if (p + 2 > size)
			return fail("truncated viseme list");
		uint16_t t = rd16(d + p);
		p += 2;
		if (t == 0xFFFF)
			break;
		if (p + 2 > size)
			return fail("truncated viseme list");
		LipVisemeKey k;
		k.time = t;
		k.viseme = rd16(d + p);
		p += 2;
		out->visemes.push_back(k);
	}
	if (p + 2 > size || d[p] != '{' || d[p + 1] != '{')
		return fail("no phoneme list");
	p += 2;
	while (p + 2 <= size && !(d[p] == '}' && d[p + 1] == '}')) {
		if (p + 4 > size)
			return fail("truncated phoneme list");
		LipPhoneme ph;
		ph.name[0] = (char)d[p];
		ph.name[1] = (char)d[p + 1];
		ph.name[2] = 0;
		ph.time = rd16(d + p + 2);
		p += 4;
		out->phonemes.push_back(ph);
	}
	if (p + 2 != size)
		return fail("missing terminator or trailing data");
	return true;
}
