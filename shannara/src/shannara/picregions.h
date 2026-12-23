/* The click regions of the room picture (window 1 of the original's region library): the .RGN scene of the picture plus the enabled / disabled state the
 * game logic gives them (sub_7D8A4 loads, disable_pic_object_ / enable_pic_object_ / disable_pic_region_ / enable_pic_region_ switch). Region 0 is the window itself. */
#ifndef SHANNARA_PICREGIONS_H
#define SHANNARA_PICREGIONS_H

#include "legend/rgn.h"
#include "shannara/region.h"

namespace Shannara {

class PictureRegions {
public:
	PictureRegions();
	/** The picture window's rectangle and the origin the picture's coordinates are drawn at. */
	void setWindow(int x1, int y1, int x2, int y2) { _window.x1 = x1; _window.y1 = y1; _window.x2 = x2; _window.y2 = y2; reset(); }
	/** remove_pic_regions_: only the window's own region stays, for no object. */
	void reset();
	/** sub_7D8A4 for a picture whose scene is given: the window region takes the scene's base id, every region of the scene follows (all enabled). */
	void load(const Legend::RgnFile::Scene &scene);
	void disableObject(int id) { setObject(id, true); }
	void enableObject(int id) { setObject(id, false); }
	void disableRegion(int index) { setRegion(index, true); }
	void enableRegion(int index) { setRegion(index, false); }
	const std::vector<Region> &regions() const { return _regions; }
	/** move_region_: the region's top left corner goes to (x, y). */
	void moveRegion(int index, int x, int y);
	/** The object under (x, y) (the last enabled region containing it wins), or 0. */
	int objectAt(int x, int y) const;
	/** What a click names: the object under the pointer, else the picture window's own object (the room: "Look at the fishing spot"). */
	int clickTarget(int x, int y) const;

private:
	void setObject(int id, bool off);
	void setRegion(int index, bool off);
	Region _window;
	std::vector<Region> _regions;
};

} // namespace Shannara

#endif
