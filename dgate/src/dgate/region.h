/* What can be clicked: the windows of a screen, and the regions in them (original: 0x64474 - 0x65A90; the test for polygons is Shannara's region.cpp). */
#ifndef DGATE_REGION_H
#define DGATE_REGION_H

#include "dgate/screen.h"
#include "legend/rgn.h"

namespace DGate {

struct Region {
	enum Type { kPlain = 1, kObject = 3, kButton = 5, kCompass = 6, kIcon = 7, kVerbs = 8, kAction = 9 };
	Region() : type(kPlain), id(0), disabled(false) { box.x1 = box.y1 = box.x2 = box.y2 = 0; }
	Region(Type t, const Box &b, int i = 0) : type(t), id(i), disabled(false), box(b) {}

	Type type;
	int id;                          // object, or number of the action
	bool disabled;
	Box box;
	std::vector<Common::Point> corners;      // of a polygon; empty for a rectangle

	/** Of a polygon; the box grows with it. */
	void addCorner(int x, int y);
	/** A point on the edge is inside. */
	bool contains(int x, int y) const;
};

/** Region 0 of a window is the window itself. */
class RegionMap {
public:
	struct Hit {
		int window = -1, region = 0;
		const Region *what = nullptr;
	};

	void clear() { _windows.clear(); }
	void addWindow(int window, const Box &box);
	bool hasWindow(int window) const { return window >= 0 && window < (int)_windows.size() && !_windows[(size_t)window].empty(); }
	/** Returns its number in the window. */
	int add(int window, const Region &region);
	/** All from this number on. */
	void remove(int window, int from);
	Region *get(int window, int region);
	/** The regions of a picture; what is under none of them is `scene.baseId`. */
	void setPicture(int window, const Legend::RgnFile::Scene &scene);
	/** For a screen of 320 x 200, whose coordinates the regions of pictures have. */
	void setSmall(bool small) { _small = small; }
	void disableObject(int window, int id);
	void disableRegion(int window, int region);
	void move(int window, int region, const Box &box);

	/** What was added last is on top. */
	Hit find(int x, int y) const;

private:
	std::vector<std::vector<Region> > _windows;
	bool _small = false;
};

} // namespace DGate

#endif
