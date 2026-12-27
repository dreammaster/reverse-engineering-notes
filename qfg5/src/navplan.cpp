/*
 * The engine's path planner (sub_487FB0), ported: a route through the walk mesh's hub regions (sub_488500, sub_488B30), a check that each leg can be walked straight (sub_488F70)
 * and the smoothing that cuts corners (sub_489140).
 */
#include "nav.h"
#include <math.h>

namespace {

const double kStepUp = 0.8;       /* a region higher than this than the one left cannot be stepped into */
const double kHeadroom = 0.3;     /* nor one with less room than this between floor and ceiling */
const double kNudge = 0.2;        /* how far a walk starting outside its region is moved to get inside */
const double kIntoRegion = 1e-4;  /* the point on a hub's portal is moved this far back into the hub */

bool normalize(double &x, double &y) {
	double len = sqrt(x * x + y * y);
	if (len <= 0)
		return false;
	x /= len;
	y /= len;
	return true;
}

/* area centroid of a region's outline: the point the engine stands for the region with */
Nav::Leg centre(const RgdRegion &r, int index) {
	double a = 0, cx = 0, cy = 0;
	size_t n = r.poly.size() / 2;
	for (size_t i = 0; i < n; i++) {
		size_t j = (i + 1) % n;
		double cross = r.poly[2 * i] * r.poly[2 * j + 1] - r.poly[2 * j] * r.poly[2 * i + 1];
		a += cross;
		cx += (r.poly[2 * i] + r.poly[2 * j]) * cross;
		cy += (r.poly[2 * i + 1] + r.poly[2 * j + 1]) * cross;
	}
	Nav::Leg c = {n ? r.poly[0] : 0, n ? r.poly[1] : 0, index};
	if (fabs(a) > 1e-12) {
		c.x = cx / (3 * a);
		c.y = cy / (3 * a);
	}
	return c;
}

} // End of anonymous namespace

/* StraightPathTo (sub_48A0A0, sub_48A500): walk from (ax, ay) in `region` straight towards (bx, by). On success `region` is the one reached; otherwise it is the last one
   entered and (stopX, stopY) is where the way was barred. Given the heights of the two ends (z), the walk is along the line in space: a floor well above the one being left
   can still be stepped onto if the line has climbed to it, which is how stairs and ramps are crossed. Without them (the hub test, sub_487B50) only the floors count. */
bool Nav::straightPath(double ax, double ay, int &region, double bx, double by, const double *z, double *stopX, double *stopY) const {
	int r = region;
	if (stopX)
		*stopX = ax;
	if (stopY)
		*stopY = ay;
	if (r < 0 || r >= (int)_rgd.regions.size())
		return false;
	if (!inRegion(r, ax, ay)) {
		double nx = ax - bx, ny = ay - by;
		normalize(nx, ny);
		if (inRegion(r, ax + kNudge * nx, ay + kNudge * ny)) {
			ax += kNudge * nx;
			ay += kNudge * ny;
		} else if (inRegion(r, ax - kNudge * nx, ay - kNudge * ny)) {
			ax -= kNudge * nx;
			ay -= kNudge * ny;
		} else {
			r = findRegion(ax, ay);
			if (r < 0)
				return false;
		}
	}
	double dx = bx - ax, dy = by - ay, done = 0;
	/* the far end is in this region, at a height it holds */
	region = r;
	if (inRegion(r, bx, by)) {
		const RgdRegion &g = _rgd.regions[r];
		if (!z || (z[1] + kHeadroom < g.ceilAt(bx, by) && g.floorAt(bx, by) - kStepUp <= z[1]))
			return true;
	}
	for (int guard = 0; guard < 400; guard++) {
		const RgdRegion &g = _rgd.regions[r];
		region = r;
		size_t n = g.poly.size() / 2;
		double bestT = 2;
		int bestE = -1;
		for (size_t e = 0; e < n; e++) {
			size_t e2 = (e + 1) % n;
			double ex = g.poly[2 * e2] - g.poly[2 * e], ey = g.poly[2 * e2 + 1] - g.poly[2 * e + 1];
			double den = dx * ey - dy * ex;
			if (fabs(den) < 1e-12)
				continue;
			double wx = g.poly[2 * e] - ax, wy = g.poly[2 * e + 1] - ay;
			double t = (wx * ey - wy * ex) / den, u = (wx * dy - wy * dx) / den;
			if (u < -1e-9 || u > 1 + 1e-9 || t <= done + 1e-9 || t >= bestT)
				continue;
			bestT = t;
			bestE = (int)e;
		}
		if (bestE < 0 || bestT > 1 + 1e-9)
			return false;
		if (bestT > 1 - 1e-7)
			return true;   /* the far end is on the edge of this region, which counts as in it */
		double cx = ax + dx * bestT, cy = ay + dy * bestT;
		if (stopX)
			*stopX = cx;
		if (stopY)
			*stopY = cy;
		int next = -1;
		for (size_t m = 0; m < g.neighbours[bestE].size(); m++) {
			int v = g.neighbours[bestE][m];
			if (!regionOpen(v))
				continue;
			const RgdRegion &o = _rgd.regions[v];
			double floor = o.floorAt(cx, cy);
			if (floor - g.floorAt(cx, cy) > kStepUp && (!z || floor > z[0] + (z[1] - z[0]) * bestT + kStepUp))
				continue;
			if (o.ceilAt(cx, cy) - floor < kHeadroom)
				continue;
			next = v;
			break;
		}
		if (next < 0)
			return false;
		r = next;
		done = bestT;
		if (inRegion(r, bx, by)) {
			region = r;
			return true;
		}
	}
	return false;
}

/* sub_488B30: the hub nearest the point that can be walked to from its region (towards) or from which its region can be walked to, and then only one the first hub leads to. */
int Nav::nearestHub(double x, double y, int region, bool towards, int firstHub) const {
	int best = -1;
	double bestD = 1e7;
	Leg own = centre(_rgd.regions[region], region);
	for (size_t i = 0; i < _rgd.special.size(); i++) {
		int hub = (int)_rgd.special[i];
		Leg c = centre(_rgd.regions[hub], hub);
		double z = _rgd.regions[hub].floorAt(c.x, c.y);   /* the engine compares with a point of height 0 */
		double d = (c.x - x) * (c.x - x) + (c.y - y) * (c.y - y) + z * z;
		if (d >= bestD)
			continue;
		int r = towards ? region : hub;
		const Leg &a = towards ? own : c, &b = towards ? c : own;
		if (!straightPath(a.x, a.y, r, b.x, b.y) || r != (towards ? hub : region))
			continue;
		if (firstHub >= 0 && (int)i != firstHub && specialHop((int)i, firstHub) < 0)
			continue;
		best = (int)i;
		bestD = d;
	}
	return best;
}

bool Nav::planPath(const NavPoint &from, int fromRegion, const NavPoint &to, int toRegion, std::vector<NavPoint> &wp, std::vector<int> *outRegions) const {
	wp.clear();
	if (fromRegion < 0 || toRegion < 0 || fromRegion >= (int)_rgd.regions.size() || toRegion >= (int)_rgd.regions.size())
		return false;

	/* the route: the two ends, the centres of their regions and of the hubs between, with the portal between hubs that touch */
	std::vector<Leg> legs;
	legs.push_back({from.x, from.y, fromRegion});
	if (fromRegion != toRegion) {
		if (!_rgd.hasPlannerTables)
			return false;
		int first = (_rgd.regions[fromRegion].flags & 2) ? specialIndex(fromRegion) : nearestHub(from.x, from.y, fromRegion, true, -1);
		if (first < 0)
			return false;
		int last = (_rgd.regions[toRegion].flags & 2) ? specialIndex(toRegion) : nearestHub(to.x, to.y, toRegion, false, first);
		if (last < 0)
			return false;
		legs.push_back(centre(_rgd.regions[fromRegion], fromRegion));
		int hub = (int)_rgd.special[first];
		if (hub != fromRegion)
			legs.push_back(centre(_rgd.regions[hub], hub));
		int cur = first;
		while (cur != last) {
			int next = specialHop(last, cur);
			if (next < 0 || legs.size() >= 200)
				return false;
			if (next == cur)
				break;
			int edge = specialLinkEdge(next, cur), region = (int)_rgd.special[cur];
			const RgdRegion &g = _rgd.regions[region];
			if (edge >= 0 && (size_t)edge < g.poly.size() / 2) {
				size_t e2 = (edge + 1) % (g.poly.size() / 2);
				double mx = (g.poly[2 * edge] + g.poly[2 * e2]) * 0.5, my = (g.poly[2 * edge + 1] + g.poly[2 * e2 + 1]) * 0.5;
				Leg c = centre(g, region);
				double nx = c.x - mx, ny = c.y - my;
				normalize(nx, ny);
				legs.push_back({mx + kIntoRegion * nx, my + kIntoRegion * ny, region});
			}
			int to2 = (int)_rgd.special[next];
			legs.push_back(centre(_rgd.regions[to2], to2));
			cur = next;
		}
		if (toRegion != (int)_rgd.special[last])
			legs.push_back(centre(_rgd.regions[toRegion], toRegion));
	}
	legs.push_back({to.x, to.y, toRegion});

	/* each leg has to be walkable; the route ends where one is not */
	for (size_t i = 0; i + 1 < legs.size(); i++) {
		int r = legs[i].region;
		double sx, sy;
		const double z[2] = {floorHeight(r, legs[i].x, legs[i].y), floorHeight(legs[i + 1].region, legs[i + 1].x, legs[i + 1].y)};
		if (!straightPath(legs[i].x, legs[i].y, r, legs[i + 1].x, legs[i + 1].y, z, &sx, &sy)) {
			legs[i + 1] = {sx, sy, r};
			legs.resize(i + 2);
			break;
		}
	}
	smoothPath(legs);

	wp.push_back(from);
	if (outRegions)
		outRegions->assign(1, fromRegion);
	for (size_t i = 1; i < legs.size(); i++) {
		if (fabs(legs[i].x - legs[i - 1].x) < 1e-9 && fabs(legs[i].y - legs[i - 1].y) < 1e-9)
			continue;
		NavPoint p = {legs[i].x, legs[i].y, _rgd.regions[legs[i].region].floorAt(legs[i].x, legs[i].y)};
		wp.push_back(p);
		if (outRegions)
			outRegions->push_back(legs[i].region);
	}
	return true;
}

/* sub_489140: from a point that moves along the path in short steps, look for the farthest part of the path that can be walked to straight, and go by that. */
void Nav::smoothPath(std::vector<Leg> &pts) const {
	if (pts.size() < 3)
		return;
	double length = 0;
	for (size_t i = 1; i < pts.size(); i++)
		length += hypot(pts[i].x - pts[i - 1].x, pts[i].y - pts[i - 1].y);
	/* the length of a step: a thirtieth of the path, between 2 feet and a limit that depends on the detail setting and on the length */
	double limit = length > 900 ? 9.0 : _coarsePaths ? 6.0 : 2.5;
	double step = length / 30;
	if (step < 2)
		step = 2;
	if (step > limit)
		step = limit;

	const size_t most = 2 * pts.size() + 19;
	size_t i = 0;                /* the point of the path the walker is at, or has just left */
	Leg at = pts[0];             /* where the walker is */
	double atZ = floorHeight(at.region, at.x, at.y);
	double nextZ = floorHeight(pts[1].region, pts[1].x, pts[1].y);   /* height the walker takes on reaching the next point */
	bool atPoint = true;
	while (true) {
		for (size_t j = pts.size() - 1; j > i + 1; j--) {
			/* try the point itself, then points back along the leg that ends there */
			Leg probe = pts[j];
			double dx = pts[j - 1].x - probe.x, dy = pts[j - 1].y - probe.y;
			int steps = (int)(sqrt(dx * dx + dy * dy) / step - 0.05);
			normalize(dx, dy);
			bool found = false, whole = true;
			double probeZ = floorHeight(probe.region, probe.x, probe.y);
			for (int k = 1;;) {
				int r = at.region;
				const double z[2] = {atZ, probeZ};
				if (straightPath(at.x, at.y, r, probe.x, probe.y, z)) {
					found = true;
					break;
				}
				if (++k > steps)
					break;
				Leg next = probe;
				next.x = pts[j].x + dx * step * k;
				next.y = pts[j].y + dy * step * k;
				int walk = probe.region;
				const double back[2] = {probeZ, floorHeight(walk, next.x, next.y)};
				if (!straightPath(probe.x, probe.y, walk, next.x, next.y, back))
					break;
				next.region = walk;
				probeZ = floorHeight(walk, next.x, next.y);
				probe = next;
				whole = false;
			}
			if (!found)
				continue;
			/* replace what lies between with the way just found */
			std::vector<Leg> mid;
			if (!atPoint)
				mid.push_back(at);
			if (!whole)
				mid.push_back(probe);
			pts.erase(pts.begin() + i + 1, pts.begin() + j);
			pts.insert(pts.begin() + i + 1, mid.begin(), mid.end());
			if (!atPoint) {
				i++;
				at = pts[i];
			}
			break;
		}
		if (pts.size() >= most || i + 2 >= pts.size())
			return;
		/* one step on */
		double dx = pts[i + 1].x - at.x, dy = pts[i + 1].y - at.y;
		double wx = dx, wy = dy;
		normalize(dx, dy);
		Leg next = at;
		next.x += dx * step;
		next.y += dy * step;
		if ((pts[i + 1].x - next.x) * wx + (pts[i + 1].y - next.y) * wy > 0) {
			int r = at.region;
			const double z[2] = {atZ, floorHeight(r, next.x, next.y)};
			if (!straightPath(at.x, at.y, r, next.x, next.y, z))
				return;
			next.region = r;
			at = next;
			atZ = floorHeight(r, next.x, next.y);
			atPoint = false;
		} else {
			i++;
			at = pts[i];
			atZ = nextZ;
			nextZ = floorHeight(at.region, pts[i + 1].x, pts[i + 1].y);
			atPoint = true;
		}
	}
}
