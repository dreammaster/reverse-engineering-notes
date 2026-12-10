/* gfxdump: render QfG5 GRA / panorama / depth resources to PNG (uncompressed deflate, no zlib needed).
 *   gfxdump gra  <CDN.SPK> <id> <out.png> [frame [sub [columnMajor]]]   (ids >= 200000 are column-major overlays)
 *   gfxdump pano <CDN.SPK> <id> <out.png>         panorama (IMG + NOD palette)
 *   gfxdump zzz  <CDN.SPK> <id> <out.png>         depth map
 *   gfxdump nod  <CDN.SPK> <id>                   print the NOD header */
#include "../gfx.h"
#include "../spk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t crcTab[256];
static uint32_t crc32(uint32_t c, const uint8_t *p, size_t n) {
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
static void be32(std::vector<uint8_t> &v, uint32_t x) { for (int i = 3; i >= 0; i--) v.push_back((uint8_t)(x >> (i * 8))); }
static void chunk(FILE *f, const char *t, const std::vector<uint8_t> &d) {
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
static bool writePng(const char *path, int w, int h, const std::vector<uint8_t> &rgba) {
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

static void put(std::vector<uint8_t> &o, const uint16_t *pal, int idx, bool transparent) {
	uint8_t r, g, b;
	rgb555(pal[idx], r, g, b);
	o.push_back(r); o.push_back(g); o.push_back(b); o.push_back(transparent ? 0 : 255);
}

static uint8_t *load(SpkArchive &ar, uint32_t type, uint32_t id, size_t &size) {
	const SpkEntry *e = spk_find_id(&ar, type, id);
	if (!e) { fprintf(stderr, "resource %u/%u not found\n", type, id); return NULL; }
	size = e->size;
	return spk_read(&ar, e);
}

int main(int argc, char **argv) {
	if (argc < 4) { fprintf(stderr, "usage: gfxdump gra|pano|zzz|nod <archive> <id> [out.png ...]\n"); return 2; }
	SpkArchive ar;
	char err[128];
	if (spk_open(&ar, argv[2], err, sizeof(err))) { fprintf(stderr, "%s\n", err); return 1; }
	uint32_t id = (uint32_t)atoi(argv[3]);
	const char *mode = argv[1];
	size_t sz = 0;
	std::vector<uint8_t> rgba;
	int rc = 1;

	if (!strcmp(mode, "gra") && argc >= 5) {
		uint8_t *d = load(ar, 2, id, sz);
		GraImage g;
		if (d && gra_decode(d, sz, g, id >= 200000 || (argc > 7 && atoi(argv[7])))) {
			size_t fi = argc > 5 ? atoi(argv[5]) : 0, si = argc > 6 ? atoi(argv[6]) : 0;
			if (fi < g.frames.size() && si < g.frames[fi].subs.size()) {
				const GraFrame &f = g.frames[fi];
				printf("mode %u, %zu frames, frame %zu: %dx%d at (%d,%d), %zu sub-frames\n", g.mode, g.frames.size(), fi, f.w, f.h, f.x, f.y, f.subs.size());
				for (size_t i = 0; i < f.subs[si].size(); i++) put(rgba, g.palette, f.subs[si][i], g.mode >= 3 && f.subs[si][i] == GRA_TRANSPARENT);
				rc = writePng(argv[4], f.w, f.h, rgba) ? 0 : 1;
			}
		} else fprintf(stderr, "GRA decode failed\n");
		free(d);
	} else if (!strcmp(mode, "pano") && argc >= 5) {
		uint8_t *n = load(ar, 4, id, sz); size_t nsz = sz;
		uint8_t *d = load(ar, 3, id, sz);
		NodInfo ni; ImgPano im;
		if (n && d && nod_parse(n, nsz, ni) && img_decode(d, sz, im)) {
			printf("%u columns x %u, first %u of %u\n", im.columns, im.height, im.firstColumn, im.circumference);
			for (uint32_t y = 0; y < im.height; y++)
				for (uint32_t x = 0; x < im.columns; x++) put(rgba, ni.palette, im.pix[(size_t)x * im.height + y], false);
			rc = writePng(argv[4], im.columns, im.height, rgba) ? 0 : 1;
		} else fprintf(stderr, "decode failed\n");
		free(n); free(d);
	} else if (!strcmp(mode, "zzz") && argc >= 5) {
		uint8_t *d = load(ar, 3, id, sz);
		ImgPano im; im.columns = 0;
		bool ok = d && img_decode(d, sz, im);
		free(d);
		d = ok ? load(ar, 8, id, sz) : NULL;
		std::vector<uint8_t> depth;
		if (d && zzz_decode(d, sz, im.columns, im.height, depth)) {
			for (uint32_t y = 0; y < im.height; y++)
				for (uint32_t x = 0; x < im.columns; x++) {
					uint8_t v = depth[(size_t)y * im.columns + x];
					rgba.push_back(v); rgba.push_back(v); rgba.push_back(v); rgba.push_back(255);
				}
			rc = writePng(argv[4], im.columns, im.height, rgba) ? 0 : 1;
		} else fprintf(stderr, "decode failed\n");
		free(d);
	} else if (!strcmp(mode, "nod")) {
		uint8_t *d = load(ar, 4, id, sz);
		NodInfo ni;
		if (d && nod_parse(d, sz, ni)) {
			printf("set %u index %u flags %u %u camera %.3f %.3f %.3f  unk38 %.2f near %.2f far %.2f\n", ni.roomSet, ni.index, ni.flags[0], ni.flags[1],
				ni.camera[0], ni.camera[1], ni.camera[2], ni.unknown38, ni.nearDepth, ni.farDepth);
			rc = 0;
		}
		free(d);
	}
	spk_close(&ar);
	return rc;
}
