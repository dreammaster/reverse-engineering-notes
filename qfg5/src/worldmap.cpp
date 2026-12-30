#include "worldmap.h"
#include <algorithm>
#include <stdlib.h>
#include <string.h>

/* The cases of the switch in sub_4D0930.  Region 76 is the town (another room before the hero has arrived there), 39 the other choice of 550,
   65 opens a dialog in the engine; 40, 65 and 90 are there only once their story flag is set (RoomEngine::mapShows).  The engine's numbers 704, 765, 766 and 767 have no
   panoramas of their own: they share the DLLs of rooms 700, 760, 761 and 762 (qgRoomDllNumber), which are given here. */
const std::vector<MapLocation> &WorldMap::locations() {
	static const MapLocation list[] = {
		{39, 551, 0, 0}, {40, 770, 0, 0}, {50, 762, 0, 0}, {65, 680, 0, 0}, {74, 480, 0, 0}, {76, 210, 0, 4}, {78, 610, 0, 0},
		{79, 600, 0, 0}, {80, 590, 0, 0}, {81, 580, 0, 0}, {82, 620, 0, 0}, {83, 470, 0, 0}, {84, 720, 0, 0}, {85, 730, 1, 0},
		{86, 761, 0, 0}, {87, 705, 0, 0}, {88, 530, 0, 0}, {89, 440, 0, 0}, {90, 780, 0, 0}, {91, 700, 0, 0}, {92, 760, 0, 0}
	};
	static const std::vector<MapLocation> v(list, list + sizeof(list) / sizeof(list[0]));
	return v;
}

static bool loadResource(const SpkArchive &ar, uint32_t type, uint32_t id, std::vector<uint8_t> &out) {
	const SpkEntry *e = spkFindId(&ar, type, id);
	if (!e)
		return false;
	uint8_t *p = spkRead(&ar, e);
	if (!p)
		return false;
	out.assign(p, p + e->size);
	free(p);
	return !out.empty();
}

static uint32_t le(const uint8_t *p, int bytes) {
	uint32_t v = 0;
	for (int i = 0; i < bytes; i++)
		v |= (uint32_t)p[i] << (8 * i);
	return v;
}

/// An uncompressed 8 bit Windows bitmap.
static bool parseBitmap(const std::vector<uint8_t> &d, WorldMap &m) {
	if (d.size() < 54 || d[0] != 'B' || d[1] != 'M' || le(&d[28], 2) != 8 || le(&d[30], 4) != 0)
		return false;
	const uint32_t at = le(&d[10], 4), header = le(&d[14], 4);
	const int32_t w = (int32_t)le(&d[18], 4), h = (int32_t)le(&d[22], 4);
	if (w <= 0 || w > 8192 || h == 0 || h > 8192 || h < -8192)
		return false;
	const size_t rows = (size_t)(h < 0 ? -h : h), stride = ((size_t)w + 3) & ~(size_t)3;
	if (14 + header + 1024 > d.size() || at > d.size() || stride * rows > d.size() - at)
		return false;
	for (int i = 0; i < 256; i++) {
		const uint8_t *c = &d[14 + header + 4 * i];
		m.palette[i][0] = c[2];
		m.palette[i][1] = c[1];
		m.palette[i][2] = c[0];
	}
	m.width = w;
	m.height = (int)rows;
	m.pixels.resize((size_t)w * rows);
	for (size_t y = 0; y < rows; y++)
		memcpy(&m.pixels[y * w], &d[at + (h > 0 ? rows - 1 - y : y) * stride], w);
	return true;
}

/// overland.rgn: s16 count; per region u16 id, terrain, flags, points; then u16 x, y per point.
static bool parseRegions(const std::vector<uint8_t> &d, std::vector<MapRegion> &out) {
	if (d.size() < 2)
		return false;
	const int n = (int)le(&d[0], 2);
	size_t at = 2;
	out.clear();
	for (int i = 0; i < n; i++) {
		if (at + 8 > d.size())
			return false;
		MapRegion r;
		r.id = (int)le(&d[at], 2);
		r.terrain = (int)le(&d[at + 2], 2);
		r.flags = (int)le(&d[at + 4], 2);
		const size_t points = le(&d[at + 6], 2);
		at += 8;
		if (at + 4 * points > d.size())
			return false;
		for (size_t k = 0; k < 2 * points; k++)
			r.poly.push_back((int)le(&d[at + 2 * k], 2));
		at += 4 * points;
		out.push_back(r);
	}
	return true;
}

bool WorldMap::load(const SpkArchive &cdn, const SpkArchive &hdn, std::string *err) {
	std::vector<uint8_t> buf;
	if (!loadResource(hdn, 3, kResource, buf) || !parseBitmap(buf, *this)) {
		if (err)
			*err = "no map bitmap";
		return false;
	}
	if (!loadResource(hdn, 6, kRoom, buf) || !parseRegions(buf, regions)) {
		if (err)
			*err = "no map regions";
		return false;
	}
	std::string msg;
	outlines.polygons.clear();
	if (loadResource(cdn, 1, kResource, buf) && !ftrParse(&buf[0], buf.size(), &outlines, &msg))
		outlines.polygons.clear();
	names.nodes.clear();
	if (loadResource(cdn, 5, kTree, buf) && !qgmParse(&buf[0], buf.size(), &names, &msg))
		names.nodes.clear();
	return true;
}

/* map pixels per screen pixel, and the margins, for a w x h picture of the whole map */
static void fit(const WorldMap &m, int w, int h, double &step, double &left, double &top) {
	step = std::max((double)m.width / w, (double)m.height / h);
	left = (w - m.width / step) / 2;
	top = (h - m.height / step) / 2;
}

void WorldMap::toMap(int w, int h, double sx, double sy, double &mx, double &my) const {
	double step, left, top;
	fit(*this, w, h, step, left, top);
	mx = (sx - left) * step;
	my = (sy - top) * step;
}

void WorldMap::toScreen(int w, int h, double mx, double my, double &sx, double &sy) const {
	double step, left, top;
	fit(*this, w, h, step, left, top);
	sx = left + mx / step;
	sy = top + my / step;
}

std::vector<uint8_t> WorldMap::render(int w, int h) const {
	const int kSamples = 4;   // per axis: the map is reduced about four times
	std::vector<uint8_t> out((size_t)w * h * 4, 0);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			int sum[3] = {0, 0, 0}, count = 0;
			for (int j = 0; j < kSamples; j++)
				for (int i = 0; i < kSamples; i++) {
					double mx, my;
					toMap(w, h, x + (i + 0.5) / kSamples, y + (j + 0.5) / kSamples, mx, my);
					if (mx < 0 || my < 0 || mx >= width || my >= height)
						continue;
					const uint8_t *c = palette[pixels[(size_t)my * width + (size_t)mx]];
					for (int k = 0; k < 3; k++)
						sum[k] += c[k];
					count++;
				}
			uint8_t *d = &out[((size_t)y * w + x) * 4];
			for (int k = 0; k < 3; k++)
				d[k] = count ? (uint8_t)(sum[k] / count) : 0;
			d[3] = 255;
		}
	return out;
}

const MapRegion *WorldMap::region(int id) const {
	for (size_t i = 0; i < regions.size(); i++)
		if (regions[i].id == id)
			return &regions[i];
	return NULL;
}

const MapLocation *WorldMap::locationAt(double mx, double my, double slack) const {
	const MapLocation *best = NULL;
	double bestDistance = 0;
	for (size_t i = 0; i < locations().size(); i++) {
		const MapRegion *r = region(locations()[i].region);
		if (!r || r->poly.size() < 2)
			continue;
		int x0 = r->poly[0], x1 = r->poly[0], y0 = r->poly[1], y1 = r->poly[1];
		for (size_t k = 2; k + 1 < r->poly.size(); k += 2) {
			x0 = std::min(x0, r->poly[k]);
			x1 = std::max(x1, r->poly[k]);
			y0 = std::min(y0, r->poly[k + 1]);
			y1 = std::max(y1, r->poly[k + 1]);
		}
		if (mx < x0 - slack || mx > x1 + slack || my < y0 - slack || my > y1 + slack)
			continue;
		const double dx = mx - (x0 + x1) / 2.0, dy = my - (y0 + y1) / 2.0;
		if (!best || dx * dx + dy * dy < bestDistance) {
			best = &locations()[i];
			bestDistance = dx * dx + dy * dy;
		}
	}
	return best;
}
