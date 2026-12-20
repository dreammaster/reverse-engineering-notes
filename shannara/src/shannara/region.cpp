#include "shannara/region.h"

namespace Shannara {

bool Region::contains(int x, int y) const {
	if (x < x1 || x > x2 || y < y1 || y > y2)
		return false;
	int n = (int)poly.size();
	if (type != 3 || n == 0)
		return true;
	int left = 0, right = 0;        // edges crossing the scan line to the left / right of the point
	for (int i = 0; i < n; i++) {
		const RegionPoint &prev = poly[(i + n - 1) % n], &cur = poly[i];
		int px = prev.x, py = prev.y, cx = cur.x, cy = cur.y, at;
		if (y == py && py == cy) {          // horizontal edge on the scan line
			if (x >= px ? x <= cx : false)
				return true;
			if (x >= cx && x <= px)
				return true;
			continue;
		}
		if (y == cy) {                      // a vertex on the scan line: count it unless both neighbours lie on the same side
			int next = poly[(i + 1) % n].y;
			int other = cy != next ? next : poly[(i + 2) % n].y;
			if ((py > cy && other > cy) || (py < cy && other < cy))
				continue;
			at = cx;
		} else {
			if (!((y > py && y < cy) || (y < py && y > cy)))
				continue;
			at = (cx - px) * (y - py) / (cy - py) + px;
		}
		int d = at - x;
		if (d < 0)
			left++;
		else if (d == 0)
			return true;
		else
			right++;
	}
	return (left & 1) && (right & 1);
}

bool RegionSet::find(int x, int y, int &type, int &window, int &index) const {
	bool found = false;
	for (size_t w = 0; w < windows.size(); w++) {
		const Window &win = windows[w];
		if (x < win.x1 || x > win.x2 || y < win.y1 || y > win.y2)
			continue;
		for (size_t r = 0; r < win.regions.size(); r++) {
			const Region &reg = win.regions[r];
			if ((reg.flags & 0x80) || !reg.contains(x, y))
				continue;
			type = reg.type;
			window = (int)w;
			index = (int)r;
			found = true;
		}
	}
	return found;
}

} // namespace Shannara
