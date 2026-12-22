/*
 * The world map (engine "overland" screen): a 2304x1600 bitmap (HDN.SPK image 9000), the outlines of the things that can be looked at (FTR
 * 9000, lines in message tree 900) and the walk regions of HDN.SPK resource 900 ("overland.rgn").  Walking into a location's region takes the
 * hero to a room; which one is a switch in sub_4D0930 keyed by the region number.
 */
#ifndef QFG5_WORLDMAP_H
#define QFG5_WORLDMAP_H

#include "ftr.h"
#include "qgm.h"
#include "spk.h"
#include <stdint.h>
#include <string>
#include <vector>

/// A destination on the map. Where the engine picks between rooms by story state, this is the one for a hero who has been to town.
struct MapLocation {
	int region;    ///< region number in overland.rgn
	int room;
	int view;
	int entry;     ///< entry point in the room's region data
};

struct MapRegion {
	int id;
	int terrain;              ///< second word of the record (terrain number of the large areas)
	int flags;                ///< bit 0: a location
	std::vector<int> poly;    ///< x,y pairs, map pixels
};

struct WorldMap {
	enum {
		kRoom = 900,      ///< exits to this "room" open the map
		kTree = 900,      ///< message tree of the look lines
		kResource = 9000  ///< bitmap and outlines
	};

	int width, height;
	std::vector<uint8_t> pixels;     ///< palette indices, top down
	uint8_t palette[256][3];         ///< RGB
	std::vector<MapRegion> regions;
	FtrList outlines;                ///< nouns, in map pixels
	QgmTree names;                   ///< tree 900; empty if missing

	WorldMap() : width(0), height(0), palette() {
	}

	/// The bitmap and the regions are required (false with a message otherwise).
	bool load(const SpkArchive &cdn, const SpkArchive &hdn, std::string *err);

	/// The whole map scaled into a w x h RGBA image, centred with black margins.
	std::vector<uint8_t> render(int w, int h) const;
	/// Screen pixel of render() <-> map pixel.
	void toMap(int w, int h, double sx, double sy, double &mx, double &my) const;
	void toScreen(int w, int h, double mx, double my, double &sx, double &sy) const;

	/// The location at or within `slack` map pixels of a point, NULL if none.
	const MapLocation *locationAt(double mx, double my, double slack) const;
	const MapRegion *region(int id) const;
	static const std::vector<MapLocation> &locations();
};

#endif
