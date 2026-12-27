/*
 * Decoders for the QfG5 2-D / panorama resources (see docs/formats.md):
 *   GRA (SPK type 2)  paletted sprites / UI art
 *   IMG (SPK type 3)  360 degree room panorama, RLE, palette comes from the NOD
 *   NOD (SPK type 4)  room node header ('QFG5'): palette, camera, depth range
 *   ZZZ (SPK type 8)  8-bit per-pixel depth map of the panorama
 * All decoders are bounds checked and return false on malformed data.
 */
#ifndef QFG5_GFX_H
#define QFG5_GFX_H

#include <stddef.h>
#include <stdint.h>
#include <vector>

/* RGB555 palette entry -> 8 bit components */
inline void rgb555(uint16_t v, uint8_t &r, uint8_t &g, uint8_t &b) {
	r = (uint8_t)(((v >> 10) & 31) << 3 | ((v >> 10) & 31) >> 2);
	g = (uint8_t)(((v >> 5) & 31) << 3 | ((v >> 5) & 31) >> 2);
	b = (uint8_t)((v & 31) << 3 | (v & 31) >> 2);
}

/* ---- GRA ---- */
enum { GRA_TRANSPARENT = 0xFF };   /* palette index treated as transparent in modes 3 and 4 */

struct GraFrame {
	int32_t x, y, w, h;
	uint32_t delay;                              /* header dword +0x14 (units not yet known) */
	std::vector<std::vector<uint8_t> > subs;     /* each w*h palette indexes */
	std::vector<std::vector<uint8_t> > depths;   /* mode 1 only: the depth of each pixel of each sub, as in the room's ZZZ map */
};

struct GraImage {
	uint32_t mode;           /* 0 raw, 1 raw with a depth byte after each index, 2 RLE, 3 RLE transparent, 4 RLE over background */
	uint16_t palette[256];   /* RGB555 */
	std::vector<GraFrame> frames;
};

/* columnMajor: room overlay sprites (ids >= 200000, positioned in panorama coordinates) store w runs of h pixels
 * (like the panorama columns); 'subs' are then still returned as w*h pixels, row-major. */
bool graDecode(const uint8_t *data, size_t size, GraImage &out, bool columnMajor = false);

/* ---- NOD ---- */
struct NodInfo {
	uint16_t palette[256];   /* RGB555, converted from the RGBA8 table at +0xA8 */
	uint32_t roomSet, index; /* resource id = roomSet * 10 + index */
	uint32_t overlays;       /* room overlay sprites the engine loads and draws with the view (NOD+0x60): ids set*1000 + 100*index + k */
	uint32_t unknown64;
	double camera[3];        /* x, y, z */
	double unknown38, nearDepth, farDepth;
};

bool nodParse(const uint8_t *data, size_t size, NodInfo &out);

/* ---- IMG ---- */
struct ImgPano {
	uint32_t height;         /* pixels per column (400) */
	uint32_t columns;        /* number of panorama columns present */
	uint32_t firstColumn;    /* index of the first column inside the full cylinder */
	uint32_t circumference;  /* columns of the full cylinder (4000) */
	std::vector<uint8_t> pix;   /* palette indexes, pix[column * height + y] */
};

bool imgDecode(const uint8_t *data, size_t size, ImgPano &out);

/* The image column a room graphic at header position x, w columns wide, starts at: x is mirrored within the columns the panorama has. */
inline int panoPatchColumn(const ImgPano &pano, int x, int w) {
	const int circ = (int)pano.circumference, columns = (int)pano.columns;
	int from = ((x - (int)pano.firstColumn) % circ + circ) % circ;
	if (from > columns)
		from -= circ;
	return columns - (from + w);
}

/* ---- ZZZ ---- */
/* depth[y * columns + x] for the panorama of 'columns' x 'height' pixels (pass the IMG's values). */
bool zzzDecode(const uint8_t *data, size_t size, uint32_t columns, uint32_t height, std::vector<uint8_t> &depth);

#endif
