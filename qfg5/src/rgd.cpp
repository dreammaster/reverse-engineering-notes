#include "rgd.h"
#include <string.h>

static bool rd(const uint8_t *d, size_t size, size_t off, void *dst, size_t n) {
	if (off > size || n > size - off)
		return false;
	memcpy(dst, d + off, n);
	return true;
}

bool rgdParse(const uint8_t *d, size_t size, RgdFile &o) {
	if (!rd(d, size, 0, o.hdr, sizeof(o.hdr)))
		return false;
	o.numRegions = o.hdr[2];
	uint32_t posN = o.hdr[15], posOff = o.hdr[16], eo = o.hdr[6];
	o.positions.resize((size_t)posN * 3);
	for (uint32_t i = 0; i < posN * 3; i++)
		if (!rd(d, size, posOff + (size_t)i * 8, &o.positions[i], 8))
			return false;
	uint32_t n;
	if (!rd(d, size, eo, &n, 4))
		return false;
	o.entries.resize(n);
	for (uint32_t i = 0; i < n; i++) {
		RgdEntry &e = o.entries[i];
		if (!rd(d, size, eo + 8 + 16 * (size_t)i, &e.orientation, 8) || !rd(d, size, eo + 16 + 16 * (size_t)i, &e.posIndex, 4) || !rd(d, size, eo + 20 + 16 * (size_t)i, &e.region, 4))
			return false;
		if (e.posIndex >= posN)
			return false;
		memcpy(e.pos, &o.positions[(size_t)e.posIndex * 3], 24);
	}
	/* regions: 72-byte records at hdr[3]; edges: 24-byte records at hdr[12] {f64 0.8, u32 vertexA, u32 vertexB, u32 neighbourOffset, u32 0};
	   points: 2 x f64 at hdr[14] (count hdr[13]) */
	uint32_t nPts = o.hdr[13], nEdges = o.hdr[11];
	std::vector<double> pts((size_t)nPts * 2);
	for (uint32_t i = 0; i < nPts * 2; i++)
		if (!rd(d, size, o.hdr[14] + (size_t)i * 8, &pts[i], 8))
			return false;
	o.regions.resize(o.numRegions);
	for (uint32_t i = 0; i < o.numRegions; i++) {
		RgdRegion &r = o.regions[i];
		size_t b = o.hdr[3] + 72 * (size_t)i;
		uint32_t w[6];
		if (!rd(d, size, b, &r.floorZ, 8) || !rd(d, size, b + 8, &r.ceilZ, 8) || !rd(d, size, b + 16, &r.stepHeight, 8) || !rd(d, size, b + 24, &r.radius, 8) ||
		        !rd(d, size, b + 32, &r.slope, 8) || !rd(d, size, b + 40, &r.gravity, 8) || !rd(d, size, b + 48, w, 24))
			return false;
		r.planeIndex = w[0];
		if (w[0] >= o.positions.size() / 3)
			return false;
		for (int k = 0; k < 3; k++)
			r.normal[k] = o.positions[(size_t)w[0] * 3 + k];
		r.flags = w[4];
		uint32_t cnt;
		if (!rd(d, size, w[2], &cnt, 4) || cnt > 64)
			return false;
		for (uint32_t k = 0; k < cnt; k++) {
			uint32_t ei, va, noff;
			if (!rd(d, size, w[2] + 4 + 4 * (size_t)k, &ei, 4) || ei >= nEdges)
				return false;
			if (!rd(d, size, o.hdr[12] + 24 * (size_t)ei + 8, &va, 4) || !rd(d, size, o.hdr[12] + 24 * (size_t)ei + 16, &noff, 4) || va >= nPts)
				return false;
			r.poly.push_back(pts[2 * va]);
			r.poly.push_back(pts[2 * va + 1]);
			int32_t nb = -1;
			uint32_t nc, nr;
			if (noff != 0xFFFFFFFFu && rd(d, size, noff, &nc, 4) && nc >= 1 && rd(d, size, noff + 4, &nr, 4))
				nb = (int32_t)nr;
			r.neighbour.push_back(nb);
			std::vector<int32_t> all;
			if (noff != 0xFFFFFFFFu && rd(d, size, noff, &nc, 4) && nc <= 16)
				for (uint32_t m = 0; m < nc; m++) {
					uint32_t x;
					if (rd(d, size, noff + 4 + 4 * (size_t)m, &x, 4))
						all.push_back((int32_t)x);
				}
			r.neighbours.push_back(all);
		}
	}
	/* triggers: u32 count, u32 offset[count]; record = u32 type, a, b, c, d, n, u32 position[n] */
	o.triggers.clear();
	uint32_t nTrig = 0;
	if (o.hdr[4] && (!rd(d, size, o.hdr[4], &nTrig, 4) || nTrig > 1024))
		return false;
	for (uint32_t i = 0; i < nTrig; i++) {
		uint32_t at, w[6];
		if (!rd(d, size, o.hdr[4] + 4 + 4 * (size_t)i, &at, 4) || !rd(d, size, at, w, sizeof w))
			return false;
		if (w[0] > RgdTrigger::kScript)
			continue;   // two records of type -1 in the game data
		RgdTrigger t;
		t.type = (int)w[0];
		t.room = t.type == RgdTrigger::kExit ? (int)w[1] : 0;
		t.view = t.type == RgdTrigger::kScript ? 0 : (int)w[2];
		t.entry = t.type == RgdTrigger::kExit ? (int)w[3] : 0;
		t.id = t.type == RgdTrigger::kScript ? (int)w[4] : 0;
		if (w[5] > 64)
			return false;
		for (uint32_t k = 0; k < w[5]; k++) {
			uint32_t pi;
			if (!rd(d, size, at + 24 + 4 * (size_t)k, &pi, 4) || pi >= posN)
				return false;
			t.poly.insert(t.poly.end(), &o.positions[(size_t)pi * 3], &o.positions[(size_t)pi * 3] + 3);
		}
		o.triggers.push_back(t);
	}
	o.hasPlannerTables = false;
	if (o.hdr[17] && o.hdr[18] && o.hdr[18] < 4096) {
		uint32_t n = o.hdr[18];
		o.special.resize(n);
		o.hop.resize((size_t)n * n);
		o.link.resize((size_t)n * n);
		bool ok = rd(d, size, o.hdr[21], &o.special[0], 4u * n) && rd(d, size, o.hdr[19], &o.hop[0], 4u * n * n) && rd(d, size, o.hdr[20], &o.link[0], 4u * n * n);
		o.hasPlannerTables = ok;
		if (!ok) {
			o.special.clear();
			o.hop.clear();
			o.link.clear();
		}
	}
	return true;
}

int rgdFindRegion(const RgdFile &f, double x, double y, double z, double maxStep) {
	int best = -1;
	for (size_t i = 0; i < f.regions.size(); i++) {
		const RgdRegion &r = f.regions[i];
		if (r.poly.size() < 6 || r.floorAt(x, y) - z >= maxStep)
			continue;
		bool in = false;
		size_t n = r.poly.size() / 2;
		for (size_t a = 0, b = n - 1; a < n; b = a++) {
			double x1 = r.poly[2 * a], y1 = r.poly[2 * a + 1], x2 = r.poly[2 * b], y2 = r.poly[2 * b + 1];
			if ((y1 > y) != (y2 > y) && x < (x2 - x1) * (y - y1) / (y2 - y1) + x1)
				in = !in;
		}
		if (in && (best < 0 || r.floorAt(x, y) > f.regions[best].floorAt(x, y)))
			best = (int)i;
	}
	return best;
}
