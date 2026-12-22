/* RGD (CDN type 6): per room-set region/navigation data. Header + entry points are decoded (docs/formats.md, "RGD"). */
#ifndef QFG5_RGD_H
#define QFG5_RGD_H
#include <stdint.h>
#include <stddef.h>
#include <vector>

struct RgdEntry {
	double orientation;
	uint32_t posIndex, region;
	double pos[3];
};

/* Walk region: convex-ish polygon in (x,y) with a floor height. Edge i runs from vertex i to i+1; neighbour[i] is the region across it or -1. */
struct RgdRegion {
	double floorZ, ceilZ;             /* plane constants A (floor) and B (ceiling): z = (A - nx*x - ny*y) / nz; for flat regions A is the height; B = A + 300 for open ground */
	double normal[3];                 /* unit plane normal = positions[planeIndex] */
	double floorAt(double x, double y) const {
		return (floorZ - normal[0] * x - normal[1] * y) / normal[2];
	}
	double ceilAt(double x, double y) const {
		return (ceilZ - normal[0] * x - normal[1] * y) / normal[2];
	}
	double gravity;                   /* record +0x28: vertical acceleration in feet per ms^2; -3.2152e-05 (= -32.15 ft/s^2) in all but a few regions (0 in rgds 420/440/450/460/790/791/795, -1e-7 in 690/691) */
	double stepHeight, radius, slope; /* constants 0.3, 0.8, 0.342 (= sin 20 deg) in every record */
	uint32_t planeIndex;              /* record word 12: index into the position table of the plane normal */
	uint32_t flags;                   /* record +0x40 (copy at +0x44): bit0 = enabled (EnableRegion/DisableRegion), bit1 = listed in the extra link table, bit4 tested by the path finder,
                                         0x1000 = SetRegionFlag; typical values 0x61, 0x64 (starts disabled), 0x51, 0x66, 0x62 */
	std::vector<double> poly;         /* x,y pairs */
	std::vector<int32_t> neighbour;
	std::vector<std::vector<int32_t> > neighbours;   /* all regions across each edge (788 edges in the game data have 2, 13 have 3); neighbour[i] = first or -1 */
};

/* A polygon the walking character can cross (table at hdr[4], handled by sub_492E70). */
struct RgdTrigger {
	enum Type {
		kExit = 0,     /* go to (room, view, entry) */
		kView = 1,     /* switch to view `view` of this room */
		kScript = 2    /* call the room object's vtable +0x24 with `id` */
	};
	int type;
	int room, view, entry;       /* kExit: the destination; kView: only `view` */
	int id;                      /* kScript */
	std::vector<double> poly;    /* x,y,z triples (position table); flat on the floor or an upright doorway */
};

struct RgdFile {
	std::vector<RgdTrigger> triggers;
	std::vector<RgdRegion> regions;
	uint32_t hdr[24];                 /* raw header words */
	uint32_t numRegions;              /* hdr[2]; 16-byte records at hdr[3] (not decoded) */
	std::vector<double> positions;    /* 3 doubles each (hdr[15] of them at hdr[16]); points in feet, or unit vectors (rays) for early ones */
	std::vector<RgdEntry> entries;
	/* path planner tables (hdr[17] != 0): `special` = hub regions (flag bit 1; hdr[21]); `hop` and `link` = n x n int32 matrices (hdr[19], hdr[20]), both indexed [target][current] (verified against the engine's route builder sub_488500):
	   link[next][cur] >= 0: hub `next` is adjacent to hub `cur`; the value is the index into cur's polygon edge list of the edge that leads to it (the route passes through that edge's midpoint); -1 on the diagonal, -2 otherwise.
	   hop[target][cur]: the next hub to go to from hub `cur` on the way to hub `target` (not necessarily adjacent: the stretch in between is routed over ordinary regions). */
	bool hasPlannerTables;
	std::vector<uint32_t> special;
	std::vector<int32_t> hop, link;
	RgdFile() : numRegions(0), hasPlannerTables(false) {}    /* entry points (hdr[6]) */
};

/* region containing (x,y) with the highest floor not above z+maxStep (or any if z is NaN-free large); -1 if none */
int rgdFindRegion(const RgdFile &f, double x, double y, double z = 1e9, double maxStep = 1e9);
bool rgdParse(const uint8_t *d, size_t size, RgdFile &out);
#endif
