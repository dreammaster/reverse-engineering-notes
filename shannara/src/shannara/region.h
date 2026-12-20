/* A click / hover region of the interface (the original's 32-byte region record, library code at 0x7C334 / 0x7D4A8): a rectangle, or for type 3 a polygon
 * inside its rectangle. The point test is a port of in_region_ including its quirks (a point on an edge counts, a hit needs crossings on both sides). */
#ifndef SHANNARA_REGION_H
#define SHANNARA_REGION_H

#include <vector>

namespace Shannara {

struct RegionPoint { int x, y; };

class Region {
public:
	Region() : type(0), flags(0), x1(0), y1(0), x2(0), y2(0) {}
	int type;           // the region kind (1 button, 3 polygon, 4 picture region ...)
	int flags;          // bit 0x80: disabled (get_region_ skips it)
	int x1, y1, x2, y2; // inclusive bounding rectangle
	std::vector<RegionPoint> poly;

	/** in_region_(region, x, y) */
	bool contains(int x, int y) const;
};

} // namespace Shannara

#endif
