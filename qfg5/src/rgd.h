/* RGD (CDN type 6): per room-set region/navigation data. Header + entry points are decoded (docs/formats.md, "RGD"). */
#ifndef QFG5_RGD_H
#define QFG5_RGD_H
#include <stdint.h>
#include <stddef.h>
#include <vector>

struct RgdEntry { double orientation; uint32_t posIndex, region; double pos[3]; };

struct RgdFile {
	uint32_t hdr[24];                 /* raw header words */
	uint32_t numRegions;              /* hdr[2]; 16-byte records at hdr[3] (not decoded) */
	std::vector<double> positions;    /* 3 doubles each (hdr[15] of them at hdr[16]); points in feet, or unit vectors (rays) for early ones */
	std::vector<RgdEntry> entries;    /* entry points (hdr[6]) */
};

bool rgd_parse(const uint8_t *d, size_t size, RgdFile &out);
#endif
