#include "ftr.h"

static int16_t rdS16(const uint8_t *p) {
	return (int16_t)(p[0] | (p[1] << 8));
}

bool FtrPolygon::contains(int x, int y) const {
	if (points.size() < 3)
		return false;
	// bounding box prefilter: the engine compares (x - min) < (max - min) unsigned, so max is exclusive
	if ((unsigned)(x - minX) >= (unsigned)(maxX - minX) || (unsigned)(y - minY) >= (unsigned)(maxY - minY))
		return false;
	// even-odd crossing test
	bool inside = false;
	size_t n = points.size();
	for (size_t i = 0, j = n - 1; i < n; j = i++) {
		int yi = points[i].y, yj = points[j].y;
		if ((yi > y) != (yj > y)) {
			long long lhs = (long long)(x - points[i].x) * (yj - yi);
			long long rhs = (long long)(points[j].x - points[i].x) * (y - yi);
			if (yj > yi ? lhs < rhs : lhs > rhs)
				inside = !inside;
		}
	}
	return inside;
}

const FtrPolygon *FtrList::find(int id) const {
	for (size_t i = polygons.size(); i-- > 0;)
		if (polygons[i].id == id)
			return &polygons[i];
	return nullptr;
}

int FtrList::hit(int x, int y) const {
	for (size_t i = polygons.size(); i-- > 0;)
		if (polygons[i].contains(x, y))
			return polygons[i].id;
	return 0;
}

bool FtrList::hitFlagged(int x, int y) const {
	for (size_t i = polygons.size(); i-- > 0;)
		if ((polygons[i].flag & 1) && polygons[i].contains(x, y))
			return true;
	return false;
}

bool ftrParse(const uint8_t *d, size_t size, FtrList *out, std::string *err) {
	auto fail = [&](const char *m) {
		if (err)
			*err = m;
		return false;
	};
	out->polygons.clear();
	if (size < 2)
		return fail("short file");
	int count = rdS16(d);
	if (count < 0)
		return fail("negative count");
	size_t p = 2;
	for (int i = 0; i < count; i++) {
		if (p + 8 > size)
			return fail("truncated polygon header");
		FtrPolygon poly;
		poly.id = rdS16(d + p);
		poly.flag = (uint16_t)(d[p + 4] | (d[p + 5] << 8));
		int n = rdS16(d + p + 6);
		p += 8;
		if (n < 0 || p + (size_t)n * 4 > size)
			return fail("truncated points");
		poly.minX = poly.minY = 0x7FFFFFFF;
		poly.maxX = poly.maxY = -0x7FFFFFFF;
		for (int k = 0; k < n; k++) {
			FtrPoint pt;
			pt.x = rdS16(d + p);
			pt.y = rdS16(d + p + 2);
			p += 4;
			poly.points.push_back(pt);
			if (pt.x < poly.minX)
				poly.minX = pt.x;
			if (pt.x > poly.maxX)
				poly.maxX = pt.x;
			if (pt.y < poly.minY)
				poly.minY = pt.y;
			if (pt.y > poly.maxY)
				poly.maxY = pt.y;
		}
		out->polygons.push_back(poly);
	}
	if (p != size)
		return fail("trailing data");
	return true;
}
