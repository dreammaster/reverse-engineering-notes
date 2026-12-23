#include "shannara/picregions.h"

#include <algorithm>

namespace Shannara {

PictureRegions::PictureRegions() {
	_window.type = 3;
	_window.x1 = 10; _window.y1 = 9; _window.x2 = 538; _window.y2 = 302;
	reset();
}

void PictureRegions::reset() {
	_regions.clear();
	Region r = _window;
	r.id = 0;
	_regions.push_back(r);
}

void PictureRegions::load(const Legend::RgnFile::Scene &scene) {
	if (!scene.present)
		return;
	reset();
	_regions[0].id = scene.baseId;
	for (size_t i = 0; i < scene.regions.size(); i++) {
		const Legend::RgnFile::Region &src = scene.regions[i];
		Region r;
		r.id = src.id;
		r.type = 3;
		r.flags = 0;
		const std::vector<int16> &p = src.pts;
		if (src.rect) {
			r.x1 = std::min<int>(p[0], p[2]) + _window.x1;
			r.x2 = std::max<int>(p[0], p[2]) + _window.x1;
			r.y1 = std::min<int>(p[1], p[3]) + _window.y1;
			r.y2 = std::max<int>(p[1], p[3]) + _window.y1;
		} else {
			for (size_t k = 0; k + 1 < p.size(); k += 2) {
				RegionPoint pt = {p[k] + _window.x1, p[k + 1] + _window.y1};
				r.poly.push_back(pt);
			}
			r.x1 = r.x2 = r.poly[0].x;
			r.y1 = r.y2 = r.poly[0].y;
			for (size_t k = 1; k < r.poly.size(); k++) {
				r.x1 = std::min(r.x1, r.poly[k].x);
				r.x2 = std::max(r.x2, r.poly[k].x);
				r.y1 = std::min(r.y1, r.poly[k].y);
				r.y2 = std::max(r.y2, r.poly[k].y);
			}
		}
		_regions.push_back(r);
	}
}

void PictureRegions::setObject(int id, bool off) {
	for (size_t i = 0; i < _regions.size(); i++)
		if ((int16)_regions[i].id == (int16)id)
			_regions[i].flags = off ? (_regions[i].flags | 0x80) : (_regions[i].flags & 0x7F);
}

void PictureRegions::setRegion(int index, bool off) {
	if (index < 0 || index >= (int)_regions.size())
		return;
	Region &r = _regions[(size_t)index];
	r.flags = off ? (r.flags | 0x80) : (r.flags & 0x7F);
}

void PictureRegions::moveRegion(int index, int x, int y) {
	if (index < 0 || index >= (int)_regions.size())
		return;
	Region &r = _regions[(size_t)index];
	const int dx = x - r.x1, dy = y - r.y1;
	r.x1 += dx;
	r.x2 += dx;
	r.y1 += dy;
	r.y2 += dy;
	for (size_t i = 0; i < r.poly.size(); i++) {
		r.poly[i].x += dx;
		r.poly[i].y += dy;
	}
}

int PictureRegions::objectAt(int x, int y) const {
	// handle_move_event?: the last region under the pointer wins; the window's own region (0) names no object unless a command is being built
	int found = 0;
	for (size_t i = 1; i < _regions.size(); i++)
		if (!(_regions[i].flags & 0x80) && _regions[i].contains(x, y))
			found = _regions[i].id;
	return found;
}

int PictureRegions::clickTarget(int x, int y) const {
	int obj = objectAt(x, y);
	if (!obj && !_regions.empty() && _regions[0].contains(x, y))
		obj = _regions[0].id;
	return obj;
}

} // namespace Shannara
