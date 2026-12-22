/* gfxdump: render QfG5 GRA / panorama / depth resources to PNG (uncompressed deflate, no zlib needed).
 *   gfxdump gra  <CDN.SPK> <id> <out.png> [frame [sub [columnMajor]]]   (ids >= 200000 are column-major overlays)
 *   gfxdump pano <CDN.SPK> <id> <out.png>         panorama (IMG + NOD palette)
 *   gfxdump zzz  <CDN.SPK> <id> <out.png>         depth map
 *   gfxdump nod  <CDN.SPK> <id>                   print the NOD header */
#include "../gfx.h"
#include "../spk.h"
#include "pngout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put(std::vector<uint8_t> &o, const uint16_t *pal, int idx, bool transparent) {
	uint8_t r, g, b;
	rgb555(pal[idx], r, g, b);
	o.push_back(r);
	o.push_back(g);
	o.push_back(b);
	o.push_back(transparent ? 0 : 255);
}

static uint8_t *load(SpkArchive &ar, uint32_t type, uint32_t id, size_t &size) {
	const SpkEntry *e = spkFindId(&ar, type, id);
	if (!e) {
		fprintf(stderr, "resource %u/%u not found\n", type, id);
		return NULL;
	}
	size = e->size;
	return spkRead(&ar, e);
}

int main(int argc, char **argv) {
	if (argc < 4) {
		fprintf(stderr, "usage: gfxdump gra|pano|zzz|nod <archive> <id> [out.png ...]\n");
		return 2;
	}
	SpkArchive ar;
	char err[128];
	if (spkOpen(&ar, argv[2], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	uint32_t id = (uint32_t)atoi(argv[3]);
	const char *mode = argv[1];
	size_t sz = 0;
	std::vector<uint8_t> rgba;
	int rc = 1;

	if (!strcmp(mode, "gra") && argc >= 5) {
		uint8_t *d = load(ar, 2, id, sz);
		GraImage g;
		if (d && graDecode(d, sz, g, id >= 200000 || (argc > 7 && atoi(argv[7])))) {
			size_t fi = argc > 5 ? atoi(argv[5]) : 0, si = argc > 6 ? atoi(argv[6]) : 0;
			if (fi < g.frames.size() && si < g.frames[fi].subs.size()) {
				const GraFrame &f = g.frames[fi];
				printf("mode %u, %zu frames, frame %zu: %dx%d at (%d,%d), %zu sub-frames\n", g.mode, g.frames.size(), fi, f.w, f.h, f.x, f.y, f.subs.size());
				for (size_t i = 0; i < f.subs[si].size(); i++)
					put(rgba, g.palette, f.subs[si][i], g.mode >= 3 && f.subs[si][i] == GRA_TRANSPARENT);
				rc = writePng(argv[4], f.w, f.h, rgba) ? 0 : 1;
			}
		} else
			fprintf(stderr, "GRA decode failed\n");
		free(d);
	} else if (!strcmp(mode, "pano") && argc >= 5) {
		uint8_t *n = load(ar, 4, id, sz);
		size_t nsz = sz;
		uint8_t *d = load(ar, 3, id, sz);
		NodInfo ni;
		ImgPano im;
		if (n && d && nodParse(n, nsz, ni) && imgDecode(d, sz, im)) {
			printf("%u columns x %u, first %u of %u\n", im.columns, im.height, im.firstColumn, im.circumference);
			for (uint32_t y = 0; y < im.height; y++)
				for (uint32_t x = 0; x < im.columns; x++)
					put(rgba, ni.palette, im.pix[(size_t)x * im.height + y], false);
			rc = writePng(argv[4], im.columns, im.height, rgba) ? 0 : 1;
		} else
			fprintf(stderr, "decode failed\n");
		free(n);
		free(d);
	} else if (!strcmp(mode, "zzz") && argc >= 5) {
		uint8_t *d = load(ar, 3, id, sz);
		ImgPano im;
		im.columns = 0;
		bool ok = d && imgDecode(d, sz, im);
		free(d);
		d = ok ? load(ar, 8, id, sz) : NULL;
		std::vector<uint8_t> depth;
		if (d && zzzDecode(d, sz, im.columns, im.height, depth)) {
			for (uint32_t y = 0; y < im.height; y++)
				for (uint32_t x = 0; x < im.columns; x++) {
					uint8_t v = depth[(size_t)y * im.columns + x];
					rgba.push_back(v);
					rgba.push_back(v);
					rgba.push_back(v);
					rgba.push_back(255);
				}
			rc = writePng(argv[4], im.columns, im.height, rgba) ? 0 : 1;
		} else
			fprintf(stderr, "decode failed\n");
		free(d);
	} else if (!strcmp(mode, "nod")) {
		uint8_t *d = load(ar, 4, id, sz);
		NodInfo ni;
		if (d && nodParse(d, sz, ni)) {
			printf("set %u index %u overlays %u %u camera %.3f %.3f %.3f  unk38 %.2f near %.2f far %.2f\n", ni.roomSet, ni.index, ni.overlays, ni.unknown64,
			       ni.camera[0], ni.camera[1], ni.camera[2], ni.unknown38, ni.nearDepth, ni.farDepth);
			rc = 0;
		}
		free(d);
	}
	spkClose(&ar);
	return rc;
}
