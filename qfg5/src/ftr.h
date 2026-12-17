/*
 * FTR polygon lists (CDN type 1): the clickable noun outlines of a panorama, see docs/formats.md.
 * Loader sub_456A10, polygon objects sub_456620/sub_4567A0, list vtable off_50A320 (FindById +4, HitTest +8, HitTestFlagged +0xC).
 *
 *   s16 count;  count * { s16 id; s16 zero; u16 flag; s16 numPoints; numPoints * { s16 x, y } }
 */
#ifndef QFG5_FTR_H
#define QFG5_FTR_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

struct FtrPoint {
	int16_t x, y;
};

struct FtrPolygon {
	int id;                       ///< noun number
	unsigned flag;                ///< bit 0 is tested by FtrList::hitFlagged
	std::vector<FtrPoint> points;
	int minX, minY, maxX, maxY;   ///< bounding box (half open on the max side in the engine's test)

	bool contains(int x, int y) const;
};

struct FtrList {
	std::vector<FtrPolygon> polygons;   ///< file order

	/// Engine FindById (vtbl +4): the polygon with this id (the engine walks newest first), or NULL.
	const FtrPolygon *find(int id) const;
	/// Engine HitTest (vtbl +8): id of the polygon containing the point, or 0. The engine walks the list newest first, so the
	/// last polygon in the file wins.
	int hit(int x, int y) const;
	/// Engine vtbl +0xC: true if a polygon with flag bit 0 contains the point.
	bool hitFlagged(int x, int y) const;
};

bool ftrParse(const uint8_t *data, size_t size, FtrList *out, std::string *err);

#endif
