#include "nav.h"
#include <math.h>
#include <queue>

bool Nav::load(const uint8_t *d, size_t size) {
	if (!rgdParse(d, size, _rgd))
		return false;
	_flags.resize(_rgd.regions.size());
	_centroid.resize(_rgd.regions.size());
	for (size_t i = 0; i < _rgd.regions.size(); i++) {
		const RgdRegion &r = _rgd.regions[i];
		_flags[i] = r.flags;
		double cx = 0, cy = 0;
		size_t n = r.poly.size() / 2;
		for (size_t k = 0; k < n; k++) {
			cx += r.poly[2 * k];
			cy += r.poly[2 * k + 1];
		}
		_centroid[i].x = n ? cx / n : 0;
		_centroid[i].y = n ? cy / n : 0;
		_centroid[i].z = r.floorAt(_centroid[i].x, _centroid[i].y);
	}
	return true;
}

bool Nav::getEntryPoint(int id, NavPoint *pos, double *orientation, int *region) const {
	if (id < 0 || id >= (int)_rgd.entries.size())
		return false;
	const RgdEntry &e = _rgd.entries[id];
	if (pos) {
		pos->x = e.pos[0];
		pos->y = e.pos[1];
		pos->z = e.pos[2];
	}
	if (orientation)
		*orientation = e.orientation;
	if (region)
		*region = (int)e.region;
	return true;
}

void Nav::enableRegion(int i) {
	if (i >= 0 && i < (int)_flags.size())
		_flags[i] = (_flags[i] & ~(uint32_t)FLAG_TEMP) | FLAG_CLOSED;
}
void Nav::disableRegion(int i) {
	if (i >= 0 && i < (int)_flags.size())
		_flags[i] &= ~(uint32_t)(FLAG_TEMP | FLAG_CLOSED);
}
void Nav::setRegionFlag(int i) {
	if (i >= 0 && i < (int)_flags.size())
		_flags[i] |= FLAG_TEMP;
}

static bool inPoly(const RgdRegion &r, double x, double y) {
	bool in = false;
	size_t n = r.poly.size() / 2;
	for (size_t a = 0, b = n - 1; a < n; b = a++) {
		double x1 = r.poly[2 * a], y1 = r.poly[2 * a + 1], x2 = r.poly[2 * b], y2 = r.poly[2 * b + 1];
		if ((y1 > y) != (y2 > y) && x < (x2 - x1) * (y - y1) / (y2 - y1) + x1)
			in = !in;
	}
	return in;
}

static double distToPoly(const RgdRegion &r, double x, double y) {
	double best = 1e30;
	size_t n = r.poly.size() / 2;
	for (size_t a = 0, b = n - 1; a < n; b = a++) {
		double x1 = r.poly[2 * b], y1 = r.poly[2 * b + 1], dx = r.poly[2 * a] - x1, dy = r.poly[2 * a + 1] - y1;
		double l2 = dx * dx + dy * dy, t = l2 > 0 ? ((x - x1) * dx + (y - y1) * dy) / l2 : 0;
		t = t < 0 ? 0 : t > 1 ? 1 : t;
		double ex = x - (x1 + t * dx), ey = y - (y1 + t * dy);
		best = fmin(best, sqrt(ex * ex + ey * ey));
	}
	return best;
}

int Nav::findRegion(double x, double y, double z, double maxStep, bool onlyOpen, NavPoint *snapped) const {
	int nearest = -1;
	double nd = 1e30;
	for (int i = (int)_rgd.regions.size() - 1; i >= 0; i--) {
		const RgdRegion &r = _rgd.regions[i];
		if ((_flags[i] & FLAG_TEMP) || (onlyOpen && (_flags[i] & FLAG_CLOSED)) || r.poly.size() < 6)
			continue;
		double fz = r.floorAt(x, y), cz = r.ceilAt(x, y);
		if (inPoly(r, x, y)) {
			if (z <= cz && fz - z < maxStep) {
				if (snapped) {
					snapped->x = x;
					snapped->y = y;
					snapped->z = fz;
				}
				return i;
			}
			double d = fabs(fz - z);   /* inside but at the wrong height: candidate by height gap */
			if (d < nd) {
				nd = d;
				nearest = i;
			}
		} else {
			double d = distToPoly(r, x, y) + fabs(fz - z) * 0.0;
			if (d < nd) {
				nd = d;
				nearest = i;
			}
		}
	}
	if (nearest >= 0 && snapped) {
		snapped->x = x;
		snapped->y = y;
		snapped->z = _rgd.regions[nearest].floorAt(x, y);
	}
	return nearest;
}

int Nav::neighbour(int r, int edge) const {
	const RgdRegion &g = _rgd.regions[r];
	if (edge < 0 || edge >= (int)g.neighbour.size())
		return -1;
	int n = g.neighbour[edge];
	return (n >= 0 && n < (int)_flags.size() && !(_flags[n] & FLAG_CLOSED)) ? n : -1;
}

bool Nav::walkStraight(int start, double ax, double ay, double bx, double by, double maxStep) const {
	int r = start;
	double tCur = 0;
	for (int guard = 0; guard < 400; guard++) {
		const RgdRegion &g = _rgd.regions[r];
		if (inPoly(g, bx, by))
			return true;
		size_t n = g.poly.size() / 2;
		double bestT = 2;
		int bestE = -1;
		double dx = bx - ax, dy = by - ay;
		for (size_t e = 0; e < n; e++) {
			size_t e2 = (e + 1) % n;
			double ex = g.poly[2 * e2] - g.poly[2 * e], ey = g.poly[2 * e2 + 1] - g.poly[2 * e + 1];
			double den = dx * ey - dy * ex;
			if (fabs(den) < 1e-12)
				continue;
			double wx = g.poly[2 * e] - ax, wy = g.poly[2 * e + 1] - ay;
			double t = (wx * ey - wy * ex) / den, u = (wx * dy - wy * dx) / den;
			if (u < -1e-9 || u > 1 + 1e-9 || t <= tCur + 1e-9 || t >= bestT)
				continue;
			bestT = t;
			bestE = (int)e;
		}
		if (bestE < 0 || bestT > 1)
			return false;
		double cx = ax + dx * bestT, cy = ay + dy * bestT;
		double len = sqrt(dx * dx + dy * dy);
		double px = cx + dx / len * 1e-4, py = cy + dy / len * 1e-4;
		int next = -1;
		for (size_t m = 0; m < g.neighbours[bestE].size(); m++) {
			int v = g.neighbours[bestE][m];
			if (v < 0 || v >= (int)_flags.size() || (_flags[v] & (FLAG_CLOSED | FLAG_TEMP)))
				continue;
			if (!inPoly(_rgd.regions[v], px, py))
				continue;
			if (fabs(_rgd.regions[v].floorAt(cx, cy) - g.floorAt(cx, cy)) > maxStep)
				continue;
			next = v;
			break;
		}
		if (next < 0)
			return false;
		r = next;
		tCur = bestT;
	}
	return false;
}

bool Nav::inRegion(int r, double x, double y) const {
	return inPoly(_rgd.regions[r], x, y);
}

bool Nav::findPath(const NavPoint &from, const NavPoint &to, std::vector<NavPoint> &wp, std::vector<int> *outRegions) const {
	int a = findRegion(from.x, from.y, from.z, 1.0), b = findRegion(to.x, to.y, to.z, 1.0);
	if (planPath(from, a, to, b, wp, outRegions) && wp.size() >= 2 && hypot(wp.back().x - to.x, wp.back().y - to.y) < 0.01)
		return true;
	return searchPath(from, to, wp, outRegions);
}

bool Nav::searchPath(const NavPoint &from, const NavPoint &to, std::vector<NavPoint> &wp, std::vector<int> *outRegions) const {
	wp.clear();
	int a = findRegion(from.x, from.y, from.z, 1.0), b = findRegion(to.x, to.y, to.z, 1.0);
	if (a < 0 || b < 0)
		return false;
	size_t N = _rgd.regions.size();
	std::vector<double> g(N, 1e30);
	std::vector<int> prev(N, -1), prevEdge(N, -1);
	typedef std::pair<double, int> QE;
	std::priority_queue<QE, std::vector<QE>, std::greater<QE> > q;
	g[a] = 0;
	q.push(QE(hypot(_centroid[a].x - to.x, _centroid[a].y - to.y), a));
	while (!q.empty()) {
		int u = q.top().second;
		q.pop();
		if (u == b)
			break;
		const RgdRegion &r = _rgd.regions[u];
		size_t n = r.poly.size() / 2;
		for (size_t e = 0; e < n; e++) {
			for (size_t m = 0; m < r.neighbours[e].size(); m++) {
				int v = r.neighbours[e][m];
				if (v < 0 || v >= (int)_flags.size() || (_flags[v] & (FLAG_CLOSED | FLAG_TEMP)))
					continue;
				double cost = g[u] + hypot(_centroid[u].x - _centroid[v].x, _centroid[u].y - _centroid[v].y);
				if (cost < g[v]) {
					g[v] = cost;
					prev[v] = u;
					prevEdge[v] = (int)e;
					q.push(QE(cost + hypot(_centroid[v].x - to.x, _centroid[v].y - to.y), v));
				}
			}
		}
	}
	if (a != b && prev[b] < 0)
		return false;
	std::vector<int> seq;
	std::vector<int> viaRegion, viaEdge;   /* crossing k leaves viaRegion[k] through its edge viaEdge[k] */
	for (int v = b; v != a; v = prev[v]) {
		seq.push_back(v);
		viaRegion.push_back(prev[v]);
		viaEdge.push_back(prevEdge[v]);
	}
	seq.push_back(a);
	for (size_t i = 0; i < seq.size() / 2; i++) {
		int t = seq[i];
		seq[i] = seq[seq.size() - 1 - i];
		seq[seq.size() - 1 - i] = t;
	}
	for (size_t i = 0; i < viaRegion.size() / 2; i++) {
		std::swap(viaRegion[i], viaRegion[viaRegion.size() - 1 - i]);
		std::swap(viaEdge[i], viaEdge[viaEdge.size() - 1 - i]);
	}
	/* string pulling (simple funnel) through the shared edges: portal k = (left, right) as seen when walking out of viaRegion[k] */
	struct P2 {
		double x, y;
	};
	std::vector<P2> L, R;
	L.push_back({from.x, from.y});
	R.push_back({from.x, from.y});
	for (size_t k = 0; k < viaRegion.size(); k++) {
		const RgdRegion &r = _rgd.regions[viaRegion[k]];
		size_t n = r.poly.size() / 2, e = viaEdge[k], e2 = (e + 1) % n;
		double area = 0;
		for (size_t i = 0; i < n; i++) {
			size_t j = (i + 1) % n;
			area += r.poly[2 * i] * r.poly[2 * j + 1] - r.poly[2 * j] * r.poly[2 * i + 1];
		}
		P2 A = {r.poly[2 * e], r.poly[2 * e + 1]}, B = {r.poly[2 * e2], r.poly[2 * e2 + 1]};
		if (area > 0) {
			L.push_back(B);    /* CCW: interior left of A->B, so leaving, B is on the left */
			R.push_back(A);
		} else {
			L.push_back(A);
			R.push_back(B);
		}
	}
	L.push_back({to.x, to.y});
	R.push_back({to.x, to.y});
	std::vector<P2> pts;
	{
		struct T {
			static double area2(P2 a, P2 b, P2 c) {
				return (c.x - a.x) * (b.y - a.y) - (b.x - a.x) * (c.y - a.y);
			}
		};
		P2 apex = L[0], left = L[0], right = R[0];
		size_t apexI = 0, leftI = 0, rightI = 0;
		pts.push_back(apex);
		for (size_t i = 1; i < L.size(); i++) {
			P2 nl = L[i], nr = R[i];
			if (T::area2(apex, right, nr) <= 0) {
				if ((apex.x == right.x && apex.y == right.y) || T::area2(apex, left, nr) > 0) {
					right = nr;
					rightI = i;
				} else {
					pts.push_back(left);
					apex = left;
					apexI = leftI;
					left = apex;
					right = apex;
					leftI = rightI = apexI;
					i = apexI;
					continue;
				}
			}
			if (T::area2(apex, left, nl) >= 0) {
				if ((apex.x == left.x && apex.y == left.y) || T::area2(apex, right, nl) < 0) {
					left = nl;
					leftI = i;
				} else {
					pts.push_back(right);
					apex = right;
					apexI = rightI;
					left = apex;
					right = apex;
					leftI = rightI = apexI;
					i = apexI;
					continue;
				}
			}
		}
		pts.push_back({to.x, to.y});
	}
	/* shortcut pass: from each point jump to the furthest later point that is visible by a straight walk over open regions */
	{
		std::vector<P2> out;
		size_t i = 0;
		out.push_back(pts[0]);
		while (i + 1 < pts.size()) {
			int ri = findRegion(pts[i].x, pts[i].y, from.z + 50, 1e9, true);
			size_t j = pts.size() - 1;
			if (ri >= 0) {
				while (j > i + 1 && !walkStraight(ri, pts[i].x, pts[i].y, pts[j].x, pts[j].y))
					j--;
			} else {
				j = i + 1;
			}
			out.push_back(pts[j]);
			i = j;
		}
		pts = out;
	}
	/* heights: look the point up in the region sequence (nearest region containing it, else the plane of the region it was taken from) */
	wp.push_back(from);
	for (size_t i = 1; i < pts.size(); i++) {
		NavPoint q = {pts[i].x, pts[i].y, to.z};
		if (i + 1 < pts.size()) {
			int rg = findRegion(q.x, q.y, from.z + 50, 1e9, true);
			if (rg >= 0)
				q.z = _rgd.regions[rg].floorAt(q.x, q.y);
		}
		wp.push_back(q);
	}
	if (outRegions)
		*outRegions = seq;
	return true;
}
