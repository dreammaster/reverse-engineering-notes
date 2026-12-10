#include "nav.h"
#include <math.h>
#include <queue>

bool Nav::load(const uint8_t *d, size_t size) {
	if (!rgd_parse(d, size, _rgd)) return false;
	_flags.resize(_rgd.regions.size());
	_centroid.resize(_rgd.regions.size());
	for (size_t i = 0; i < _rgd.regions.size(); i++) {
		const RgdRegion &r = _rgd.regions[i];
		_flags[i] = r.flags;
		double cx = 0, cy = 0;
		size_t n = r.poly.size() / 2;
		for (size_t k = 0; k < n; k++) { cx += r.poly[2 * k]; cy += r.poly[2 * k + 1]; }
		_centroid[i].x = n ? cx / n : 0; _centroid[i].y = n ? cy / n : 0; _centroid[i].z = r.floorAt(_centroid[i].x, _centroid[i].y);
	}
	return true;
}

bool Nav::getEntryPoint(int id, NavPoint *pos, double *orientation, int *region) const {
	if (id < 0 || id >= (int)_rgd.entries.size()) return false;
	const RgdEntry &e = _rgd.entries[id];
	if (pos) { pos->x = e.pos[0]; pos->y = e.pos[1]; pos->z = e.pos[2]; }
	if (orientation) *orientation = e.orientation;
	if (region) *region = (int)e.region;
	return true;
}

void Nav::enableRegion(int i) { if (i >= 0 && i < (int)_flags.size()) _flags[i] = (_flags[i] & ~(uint32_t)FLAG_TEMP) | FLAG_ENABLED; }
void Nav::disableRegion(int i) { if (i >= 0 && i < (int)_flags.size()) _flags[i] &= ~(uint32_t)(FLAG_TEMP | FLAG_ENABLED); }
void Nav::setRegionFlag(int i) { if (i >= 0 && i < (int)_flags.size()) _flags[i] |= FLAG_TEMP; }

static bool inPoly(const RgdRegion &r, double x, double y) {
	bool in = false;
	size_t n = r.poly.size() / 2;
	for (size_t a = 0, b = n - 1; a < n; b = a++) {
		double x1 = r.poly[2 * a], y1 = r.poly[2 * a + 1], x2 = r.poly[2 * b], y2 = r.poly[2 * b + 1];
		if ((y1 > y) != (y2 > y) && x < (x2 - x1) * (y - y1) / (y2 - y1) + x1) in = !in;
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

int Nav::findRegion(double x, double y, double z, double maxStep, bool onlyEnabled, NavPoint *snapped) const {
	int nearest = -1;
	double nd = 1e30;
	for (int i = (int)_rgd.regions.size() - 1; i >= 0; i--) {
		const RgdRegion &r = _rgd.regions[i];
		if ((_flags[i] & FLAG_TEMP) || (onlyEnabled && !(_flags[i] & FLAG_ENABLED)) || r.poly.size() < 6) continue;
		double fz = r.floorAt(x, y), cz = r.ceilAt(x, y);
		if (inPoly(r, x, y)) {
			if (z <= cz && fz - z < maxStep) {
				if (snapped) { snapped->x = x; snapped->y = y; snapped->z = fz; }
				return i;
			}
			double d = fabs(fz - z);   /* inside but at the wrong height: candidate by height gap */
			if (d < nd) { nd = d; nearest = i; }
		} else {
			double d = distToPoly(r, x, y) + fabs(fz - z) * 0.0;
			if (d < nd) { nd = d; nearest = i; }
		}
	}
	if (nearest >= 0 && snapped) { snapped->x = x; snapped->y = y; snapped->z = _rgd.regions[nearest].floorAt(x, y); }
	return nearest;
}

int Nav::neighbour(int r, int edge) const {
	const RgdRegion &g = _rgd.regions[r];
	if (edge < 0 || edge >= (int)g.neighbour.size()) return -1;
	int n = g.neighbour[edge];
	return (n >= 0 && n < (int)_flags.size() && (_flags[n] & FLAG_ENABLED)) ? n : -1;
}

bool Nav::findPath(const NavPoint &from, const NavPoint &to, std::vector<NavPoint> &wp, std::vector<int> *outRegions) const {
	wp.clear();
	int a = findRegion(from.x, from.y, from.z, 1.0), b = findRegion(to.x, to.y, to.z, 1.0);
	if (a < 0 || b < 0) return false;
	size_t N = _rgd.regions.size();
	std::vector<double> g(N, 1e30);
	std::vector<int> prev(N, -1), prevEdge(N, -1);
	typedef std::pair<double, int> QE;
	std::priority_queue<QE, std::vector<QE>, std::greater<QE> > q;
	g[a] = 0;
	q.push(QE(hypot(_centroid[a].x - to.x, _centroid[a].y - to.y), a));
	while (!q.empty()) {
		int u = q.top().second; q.pop();
		if (u == b) break;
		const RgdRegion &r = _rgd.regions[u];
		size_t n = r.poly.size() / 2;
		for (size_t e = 0; e < n; e++) {
			int v = neighbour(u, (int)e);
			if (v < 0) continue;
			double cost = g[u] + hypot(_centroid[u].x - _centroid[v].x, _centroid[u].y - _centroid[v].y);
			if (cost < g[v]) {
				g[v] = cost; prev[v] = u; prevEdge[v] = (int)e;
				q.push(QE(cost + hypot(_centroid[v].x - to.x, _centroid[v].y - to.y), v));
			}
		}
	}
	if (a != b && prev[b] < 0) return false;
	std::vector<int> seq;
	std::vector<NavPoint> mids;
	for (int v = b; v != a; v = prev[v]) {
		seq.push_back(v);
		int u = prev[v], e = prevEdge[v];
		const RgdRegion &r = _rgd.regions[u];
		size_t n = r.poly.size() / 2, e2 = (e + 1) % n;
		NavPoint m = {(r.poly[2 * e] + r.poly[2 * e2]) / 2, (r.poly[2 * e + 1] + r.poly[2 * e2 + 1]) / 2, 0};
		m.z = r.floorAt(m.x, m.y);
		mids.push_back(m);
	}
	seq.push_back(a);
	for (size_t i = 0; i < seq.size() / 2; i++) { int t = seq[i]; seq[i] = seq[seq.size() - 1 - i]; seq[seq.size() - 1 - i] = t; }
	for (size_t i = mids.size(); i-- > 0;) wp.push_back(mids[i]);
	wp.push_back(to);
	if (outRegions) *outRegions = seq;
	return true;
}
