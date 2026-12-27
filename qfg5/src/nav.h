/*
 * Nav: the game-facing navigation manager of a room (the engine's g_navMgr, QGGame slots +0x1C GetEntryPoint, +0x20 EnableRegion, +0x24 DisableRegion,
 * +0x28 SetRegionFlag), built on the decoded RGD walk mesh (rgd.h).  Region indices are the RGD region table indices that room scripts use.
 */
#ifndef QFG5_NAV_H
#define QFG5_NAV_H

#include "rgd.h"
#include <vector>

struct NavPoint {
	double x, y, z;
};

class Nav {
public:
	enum { FLAG_CLOSED = 0x1, FLAG_TEMP = 0x1000 };

	bool load(const uint8_t *rgdData, size_t size);

	/* QGGame slot +0x1C.  Returns false for an invalid id (the engine prints "... is greater than the number of entry points" / "is negative"). */
	bool getEntryPoint(int id, NavPoint *pos, double *orientation, int *region) const;
	size_t numEntryPoints() const {
		return _rgd.entries.size();
	}

	/* QGGame slots +0x20/+0x24/+0x28: Enable sets bit 0 and clears 0x1000, Disable clears 0x1001, SetFlag1000 sets 0x1000. */
	void enableRegion(int i);
	void disableRegion(int i);
	void setRegionFlag(int i);
	void openAll() {
		for (size_t i = 0; i < _flags.size(); i++)
			_flags[i] &= ~(uint32_t)(FLAG_CLOSED | FLAG_TEMP);    /* test helper, not an engine call */
	}
	/* Flag bit 0 CLOSES a region for walking (verified live with navtrace: PathTo/StraightPathTo/FindRegion skip regions with bit0 set; entry points and hubs have it clear). Script \"EnableRegion\" sets it. */
	bool regionOpen(int i) const {
		return i >= 0 && i < (int)_flags.size() && !(_flags[i] & (FLAG_CLOSED | FLAG_TEMP));
	}
	size_t numRegions() const {
		return _rgd.regions.size();
	}
	const RgdRegion &region(int i) const {
		return _rgd.regions[i];
	}

	/* Port of the nav manager's FindRegion (vtbl +0x0C, sub_4864F0): walks the regions from the last to the first, skipping those with the temporary flag 0x1000 (and, if onlyOpen, the closed ones (bit 0)),
	   and returns the first whose polygon contains (x, y) and whose floor plane lies no more than maxStep above z; with none, the region nearest to the point (distance to its boundary / height gap).
	   `snapped` (optional) receives the position on that region's floor. Returns -1 if there are no usable regions. */
	int findRegion(double x, double y, double z = 1e9, double maxStep = 1e9, bool onlyOpen = true, NavPoint *snapped = 0) const;
	/* Straight walk (engine: StraightPathTo, sub_48A450/48A500): follow the segment a->b from region `start` across open neighbour regions whose floor is at most maxStep away at the crossing. */
	bool walkStraight(int start, double ax, double ay, double bx, double by, double maxStep = 1.0) const;
	/* StraightPathTo with the region reached and, on failure, the point the way was barred at. */
	bool straightPath(double ax, double ay, int &region, double bx, double by, const double *z = 0, double *stopX = 0, double *stopY = 0) const;
	/* a point of a path and the region it is in */
	struct Leg {
		double x, y;
		int region;
	};
	/* The engine's path planner (sub_487FB0): hub route, check of each leg, smoothing. False if there is no route; a route that is barred part of the way ends where it is. */
	bool planPath(const NavPoint &from, int fromRegion, const NavPoint &to, int toRegion, std::vector<NavPoint> &waypoints, std::vector<int> *outRegions = 0) const;
	/* the detail setting: paths are smoothed in coarser steps below the middle one */
	void setCoarsePaths(bool coarse) {
		_coarsePaths = coarse;
	}
	/* Height of the floor plane of region r at (x, y). */
	double gravity(int r) const {
		return _rgd.regions[r].gravity;
	}
	double floorHeight(int r, double x, double y) const {
		return _rgd.regions[r].floorAt(x, y);
	}
	/* Planner hubs ('special' regions = flag bit 1, listed in the RGD): index of region r in that list or -1; link edge between two hubs or -1. */
	int specialIndex(int r) const {
		for (size_t i = 0; i < _rgd.special.size(); i++)
			if ((int)_rgd.special[i] == r)
				return (int)i;
		return -1;
	}
	size_t numSpecial() const {
		return _rgd.special.size();
	}
	int specialLinkEdge(int i, int j) const {
		size_t n = _rgd.special.size();
		return (i < 0 || j < 0 || i >= (int)n || j >= (int)n) ? -2 : _rgd.link[(size_t)i * n + j];
	}
	int specialHop(int i, int j) const {
		size_t n = _rgd.special.size();
		return (i < 0 || j < 0 || i >= (int)n || j >= (int)n) ? -2 : _rgd.hop[(size_t)i * n + j];
	}
	const RgdFile &rgd() const {
		return _rgd;
	}

	/* Region across edge `edge` of region r, or -1 (also if that region is disabled). */
	int neighbour(int r, int edge) const;

	/* Region path (A* over the adjacency graph through enabled regions) from region a to b; returns the waypoints (midpoints of the crossed edges, then `to`).
	   Returns false if unreachable. outRegions (optional) receives the region sequence. */
	bool findPath(const NavPoint &from, const NavPoint &to, std::vector<NavPoint> &waypoints, std::vector<int> *outRegions = 0) const;

private:
	bool inRegion(int r, double x, double y) const;
	int nearestHub(double x, double y, int region, bool towards, int firstHub) const;
	void smoothPath(std::vector<Leg> &pts) const;
	/* shortest way over the region graph: used when the planner finds no way to the end */
	bool searchPath(const NavPoint &from, const NavPoint &to, std::vector<NavPoint> &waypoints, std::vector<int> *outRegions) const;

	RgdFile _rgd;
	bool _coarsePaths = false;
	std::vector<uint32_t> _flags;
	std::vector<NavPoint> _centroid;
};

#endif
