/*
 * Nav: the game-facing navigation manager of a room (the engine's g_navMgr, QGGame slots +0x1C GetEntryPoint, +0x20 EnableRegion, +0x24 DisableRegion,
 * +0x28 SetRegionFlag), built on the decoded RGD walk mesh (rgd.h).  Region indices are the RGD region table indices that room scripts use.
 */
#ifndef QFG5_NAV_H
#define QFG5_NAV_H

#include "rgd.h"
#include <vector>

struct NavPoint { double x, y, z; };

class Nav {
public:
	enum { FLAG_ENABLED = 0x1, FLAG_TEMP = 0x1000 };

	bool load(const uint8_t *rgdData, size_t size);

	/* QGGame slot +0x1C.  Returns false for an invalid id (the engine prints "... is greater than the number of entry points" / "is negative"). */
	bool getEntryPoint(int id, NavPoint *pos, double *orientation, int *region) const;
	size_t numEntryPoints() const { return _rgd.entries.size(); }

	/* QGGame slots +0x20/+0x24/+0x28: Enable sets bit 0 and clears 0x1000, Disable clears 0x1001, SetFlag1000 sets 0x1000. */
	void enableRegion(int i);
	void disableRegion(int i);
	void setRegionFlag(int i);
	void enableAll() { for (size_t i = 0; i < _flags.size(); i++) enableRegion((int)i); }   /* test helper, not an engine call */
	bool regionEnabled(int i) const { return i >= 0 && i < (int)_flags.size() && (_flags[i] & FLAG_ENABLED); }
	size_t numRegions() const { return _rgd.regions.size(); }
	const RgdRegion &region(int i) const { return _rgd.regions[i]; }

	/* Port of the nav manager's FindRegion (vtbl +0x0C, sub_4864F0): walks the regions from the last to the first, skipping those with the temporary flag 0x1000 (and, if onlyEnabled, the disabled ones),
	   and returns the first whose polygon contains (x, y) and whose floor plane lies no more than maxStep above z; with none, the region nearest to the point (distance to its boundary / height gap).
	   `snapped` (optional) receives the position on that region's floor. Returns -1 if there are no usable regions. */
	int findRegion(double x, double y, double z = 1e9, double maxStep = 1e9, bool onlyEnabled = true, NavPoint *snapped = 0) const;
	/* Height of the floor plane of region r at (x, y). */
	double floorHeight(int r, double x, double y) const { return _rgd.regions[r].floorAt(x, y); }
	/* Region across edge `edge` of region r, or -1 (also if that region is disabled). */
	int neighbour(int r, int edge) const;

	/* Region path (A* over the adjacency graph through enabled regions) from region a to b; returns the waypoints (midpoints of the crossed edges, then `to`).
	   Returns false if unreachable. outRegions (optional) receives the region sequence. */
	bool findPath(const NavPoint &from, const NavPoint &to, std::vector<NavPoint> &waypoints, std::vector<int> *outRegions = 0) const;

private:
	RgdFile _rgd;
	std::vector<uint32_t> _flags;
	std::vector<NavPoint> _centroid;
};

#endif
