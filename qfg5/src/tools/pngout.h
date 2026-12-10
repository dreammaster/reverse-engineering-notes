/* Minimal PNG writer (RGBA8, stored deflate blocks, no zlib). */
#ifndef QFG5_PNGOUT_H
#define QFG5_PNGOUT_H
#include <stdint.h>
#include <stdio.h>
#include <vector>

static uint32_t crcTab[256];
static inline uint32_t crc32(uint32_t c, const uint8_t *p, size_t n) {
	if (!crcTab[1])
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t v = i;
			for (int k = 0; k < 8; k++) v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1;
			crcTab[i] = v;
		}
	c = ~c;
	while (n--) c = crcTab[(c ^ *p++) & 255] ^ (c >> 8);
	return ~c;
}
static inline void be32(std::vector<uint8_t> &v, uint32_t x) { for (int i = 3; i >= 0; i--) v.push_back((uint8_t)(x >> (i * 8))); }
static inline void chunk(FILE *f, const char *t, const std::vector<uint8_t> &d) {
	std::vector<uint8_t> b, c(t, t + 4);
	c.insert(c.end(), d.begin(), d.end());
	be32(b, (uint32_t)d.size());
	fwrite(&b[0], 1, 4, f);
	fwrite(&c[0], 1, c.size(), f);
	b.clear();
	be32(b, crc32(0, &c[0], c.size()));
	fwrite(&b[0], 1, 4, f);
}
/* rgba: w*h*4 */
static inline bool writePng(const char *path, int w, int h, const std::vector<uint8_t> &rgba) {
	FILE *f = fopen(path, "wb");
	if (!f) return false;
	std::vector<uint8_t> raw;
	for (int y = 0; y < h; y++) {
		raw.push_back(0);
		raw.insert(raw.end(), rgba.begin() + (size_t)y * w * 4, rgba.begin() + (size_t)(y + 1) * w * 4);
	}
	std::vector<uint8_t> z;
	z.push_back(0x78); z.push_back(1);
	uint32_t a = 1, b = 0;
	for (size_t i = 0; i < raw.size(); i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
	for (size_t o = 0; o < raw.size() || o == 0; o += 65535) {
		size_t n = raw.size() - o > 65535 ? 65535 : raw.size() - o;
		z.push_back(o + n >= raw.size());
		z.push_back(n & 255); z.push_back(n >> 8); z.push_back(~n & 255); z.push_back((~n >> 8) & 255);
		z.insert(z.end(), raw.begin() + o, raw.begin() + o + n);
		if (!n) break;
	}
	be32(z, (b << 16) | a);
	static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
	fwrite(sig, 1, 8, f);
	std::vector<uint8_t> ih;
	be32(ih, w); be32(ih, h);
	ih.push_back(8); ih.push_back(6); ih.push_back(0); ih.push_back(0); ih.push_back(0);
	chunk(f, "IHDR", ih); chunk(f, "IDAT", z); chunk(f, "IEND", std::vector<uint8_t>());
	fclose(f);
	return true;
}

#endif
