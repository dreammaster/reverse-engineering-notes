#include "dgate/region.h"

#include <algorithm>

namespace DGate {

void Region::addCorner(int x, int y) {
	if (corners.empty())
		box.x1 = box.x2 = x, box.y1 = box.y2 = y;
	corners.push_back(Common::Point((int16)x, (int16)y));
	box.x1 = std::min(box.x1, x);
	box.y1 = std::min(box.y1, y);
	box.x2 = std::max(box.x2, x);
	box.y2 = std::max(box.y2, y);
}

bool Region::contains(int x, int y) const {
	if (!box.contains(x, y))
		return false;
	const size_t n = corners.size();
	if (!n)
		return true;
	// how many edges cross the line y to the left and to the right of the point
	int left = 0, right = 0;
	for (size_t i = 0; i < n; i++) {
		const Common::Point &a = corners[(i + n - 1) % n], &b = corners[i];
		int crossing;
		if (y == a.y && y == b.y) {
			if (x >= std::min(a.x, b.x) && x <= std::max(a.x, b.x))
				return true;
			continue;
		}
		if (y == b.y) {
			// a corner on the line only counts if the edges leave it in different directions
			const int next = corners[(i + 1) % n].y, other = b.y != next ? next : corners[(i + 2) % n].y;
			if ((a.y > b.y && other > b.y) || (a.y < b.y && other < b.y))
				continue;
			crossing = b.x;
		} else {
			if (!((y > a.y && y < b.y) || (y < a.y && y > b.y)))
				continue;
			crossing = (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x;
		}
		if (crossing == x)
			return true;
		(crossing < x ? left : right)++;
	}
	return (left & 1) && (right & 1);
}

void RegionMap::addWindow(int window, const Box &box) {
	if ((int)_windows.size() <= window)
		_windows.resize((size_t)window + 1);
	_windows[(size_t)window].assign(1, Region(Region::kPlain, box));
}

int RegionMap::add(int window, const Region &region) {
	_windows[(size_t)window].push_back(region);
	return (int)_windows[(size_t)window].size() - 1;
}

void RegionMap::remove(int window, int from) {
	if (hasWindow(window) && from < (int)_windows[(size_t)window].size())
		_windows[(size_t)window].resize((size_t)from);
}

Region *RegionMap::get(int window, int region) {
	return hasWindow(window) && region >= 0 && region < (int)_windows[(size_t)window].size() ? &_windows[(size_t)window][(size_t)region] : nullptr;
}

void RegionMap::setPicture(int window, const Legend::RgnFile::Scene &scene) {
	remove(window, 1);
	Region *whole = get(window, 0);
	// where there is nothing to point at the picture is no thing either
	if (!whole || (scene.regions.empty() && !scene.baseId))
		return;
	whole->type = Region::kObject;
	whole->id = scene.baseId;
	const int left = whole->box.x1, top = whole->box.y1;
	for (size_t i = 0; i < scene.regions.size(); i++) {
		const Legend::RgnFile::Region &from = scene.regions[i];
		Region r;
		r.type = Region::kObject;
		r.id = from.id;
		std::vector<Common::Point> points;
		for (size_t k = 0; k + 1 < from.pts.size(); k += 2)
			points.push_back(Common::Point((int16)((_small ? from.pts[k] : PictureStore::scaleX(from.pts[k])) + left), (int16)((_small ? from.pts[k + 1] : PictureStore::scaleY(from.pts[k + 1])) + top)));
		if (points.empty())
			points.push_back(Common::Point((int16)left, (int16)top));
		r.box.x1 = r.box.x2 = points[0].x;
		r.box.y1 = r.box.y2 = points[0].y;
		for (size_t k = 1; k < points.size(); k++) {
			r.box.x1 = std::min<int>(r.box.x1, points[k].x);
			r.box.x2 = std::max<int>(r.box.x2, points[k].x);
			r.box.y1 = std::min<int>(r.box.y1, points[k].y);
			r.box.y2 = std::max<int>(r.box.y2, points[k].y);
		}
		if (!from.rect)
			r.corners.swap(points);
		add(window, r);
	}
}

void RegionMap::disableObject(int window, int id) {
	if (!hasWindow(window))
		return;
	std::vector<Region> &regions = _windows[(size_t)window];
	for (size_t i = 0; i < regions.size(); i++) {
		if (regions[i].id == id)
			regions[i].disabled = true;
	}
}

void RegionMap::disableRegion(int window, int region) {
	if (Region *r = get(window, region))
		r->disabled = true;
}

void RegionMap::move(int window, int region, const Box &box) {
	if (Region *r = get(window, region)) {
		r->box = box;
		r->corners.clear();
	}
}

RegionMap::Hit RegionMap::find(int x, int y) const {
	Hit hit;
	for (size_t w = 0; w < _windows.size(); w++) {
		for (size_t i = 0; i < _windows[w].size(); i++) {
			const Region &r = _windows[w][i];
			if (!r.disabled && r.contains(x, y)) {
				hit.window = (int)w;
				hit.region = (int)i;
				hit.what = &r;
			}
		}
	}
	return hit;
}

} // namespace DGate
