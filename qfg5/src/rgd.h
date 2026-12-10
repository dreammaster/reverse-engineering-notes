/* RGD (CDN type 6): per room-set region/navigation data. Header + entry points are decoded (docs/formats.md, "RGD"). */
#ifndef QFG5_RGD_H
#define QFG5_RGD_H
#include <stdint.h>
#include <stddef.h>
#include <vector>

struct RgdEntry { double orientation; uint32_t posIndex, region; double pos[3]; };

/* Walk region: convex-ish polygon in (x,y) with a floor height. Edge i runs from vertex i to i+1; neighbour[i] is the region across it or -1. */
struct RgdRegion {
	double floorZ, ceilZ;             /* ceil = floor + 300 for most (headroom), less under bridges etc. */
	double stepHeight, radius, slope; /* constants 0.3, 0.8, 0.342 (= sin 20 deg) in every record */
	uint32_t group;                   /* record word 12 (region group / zone id) */
	uint32_t flags;                   /* record +0x40 (copy at +0x44): bit0 = enabled (EnableRegion/DisableRegion), bit1 = listed in the extra link table, bit4 tested by the path finder,
	                                     0x1000 = SetRegionFlag; typical values 0x61, 0x64 (starts disabled), 0x51, 0x66, 0x62 */
	std::vector<double> poly;         /* x,y pairs */
	std::vector<int32_t> neighbour;
};

struct RgdFile {
	std::vector<RgdRegion> regions;
	uint32_t hdr[24];                 /* raw header words */
	uint32_t numRegions;              /* hdr[2]; 16-byte records at hdr[3] (not decoded) */
	std::vector<double> positions;    /* 3 doubles each (hdr[15] of them at hdr[16]); points in feet, or unit vectors (rays) for early ones */
	std::vector<RgdEntry> entries;    /* entry points (hdr[6]) */
};

/* region containing (x,y) with the highest floor not above z+maxStep (or any if z is NaN-free large); -1 if none */
int rgd_find_region(const RgdFile &f, double x, double y, double z = 1e9, double maxStep = 1e9);
bool rgd_parse(const uint8_t *d, size_t size, RgdFile &out);
#endif
