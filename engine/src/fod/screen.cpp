#include "fod/screen.h"
#include "fod/lzss.h"
#include <algorithm>
#include <cstdio>

namespace fod {

Image Screen::toImage() const {
	Image img(W, H);
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x) img.set(x, y, videoColour(mode, get(x, y), x, y));
	return img;
}

size_t PictureSet::frameOffset(int frame) const {
	const size_t at = 3 + 2 * size_t(frame);
	if (frame < 0 || size_t(frame) >= count() || at + 2 > _d.size()) return 0;
	const size_t off = _d[at] | (_d[at + 1] << 8);
	return off + 4 <= _d.size() ? off : 0;
}

int PictureSet::frameWidth(int frame) const { const size_t o = frameOffset(frame); return o ? _d[o] * 2 : 0; }
int PictureSet::frameHeight(int frame) const { const size_t o = frameOffset(frame); return o ? _d[o + 1] : 0; }

void PictureSet::blit(Screen &s, int frame, int x, int y) const {
	const size_t o = frameOffset(frame);
	if (!o) return;
	const int wb = _d[o], h = _d[o + 1];
	const int px = x + _d[o + 2], py = y + _d[o + 3];
	size_t p = o + 4;
	for (int row = 0; row < h; ++row)
		for (int col = 0; col < wb; ++col, ++p) {
			if (p >= _d.size()) return;
			s.put(px + col * 2, py + row, _d[p] >> 4);
			s.put(px + col * 2 + 1, py + row, _d[p] & 15);
		}
}

Assets::Assets(const std::string &dir)
    : tiles(lzssDecode(readFile(dir + "/TILES"))), borders(readFile(dir + "/BORDERS")) {
	Bytes f = readFile(dir + "/FONT");
	font.assign(f.begin() + 2, f.end());
}

void drawTile(Screen &s, const Assets &a, int x, int y, int tile) {
	if (tile < 0 || size_t(tile + 1) * 128 > a.tiles.size()) return;
	const uint8_t *t = &a.tiles[size_t(tile) * 128];
	for (int row = 0; row < 16; ++row)
		for (int col = 0; col < 8; ++col) {
			s.put(x + col * 2, y + row, t[row * 8 + col] >> 4);
			s.put(x + col * 2 + 1, y + row, t[row * 8 + col] & 15);
		}
}

void drawGlyph(Screen &s, const Assets &a, int x, int y, int ch, bool inverse) {
	if (ch < 0 || size_t(ch + 1) * 32 > a.font.size()) return;
	const uint8_t *g = &a.font[size_t(ch) * 32];
	for (int row = 0; row < 8; ++row)
		for (int col = 0; col < 4; ++col) {
			uint8_t v = g[row * 4 + col];
			if (inverse) v ^= 0xFF;
			s.put(x + col * 2, y + row, v >> 4);
			s.put(x + col * 2 + 1, y + row, v & 15);
		}
}

void drawText(Screen &s, const Assets &a, int col, int row, const std::string &text, bool inverse) {
	for (size_t i = 0; i < text.size(); ++i) drawGlyph(s, a, (col + int(i)) * 8, row * 8, uint8_t(text[i]), inverse);
}

void drawBorders(Screen &s, const Assets &a, int variant) {
	if (a.borders.size() < size_t(variant + 1) * 1000) return;
	for (int r = 0; r < 25; ++r)
		for (int c = 0; c < 40; ++c) {
			const uint8_t ch = a.borders[size_t(variant) * 1000 + r * 40 + c];
			if (ch) drawGlyph(s, a, c * 8, r * 8, ch);
		}
}

// Overlay entity id -> tile number in TILES (KEH table at dseg:9E1A holds paragraph offsets; /8 = tile).
static int overlayTile(int id) {
	static const uint16_t kPara[32] = {0,      0x1E68, 0x1E60, 0x1F38, 0x1E48, 0x1E50, 0x1E58, 0x1EC8, 0x1ED0, 0x1ED8, 0x1EE0,
	                                   0x1EE8, 0x1EF0, 0x1EF8, 0x1F00, 0x1F08, 0x1F10, 0x1F18, 0x1F20, 0x1F28, 0x1F30};
	return id > 0 && id < 21 ? kPara[id] / 8 : -1;
}

static void drawSprite(Screen &s, const Assets &a, int x, int y, int tile) {
	if (tile < 0 || size_t(tile + 1) * 128 > a.tiles.size()) return;
	const uint8_t *t = &a.tiles[size_t(tile) * 128];
	for (int row = 0; row < 16; ++row)
		for (int col = 0; col < 8; ++col) {
			const uint8_t v = t[row * 8 + col];
			if (v >> 4) s.put(x + col * 2, y + row, v >> 4);
			if (v & 15) s.put(x + col * 2 + 1, y + row, v & 15);
		}
}

// The party's sprite (overlay 1) depends on the direction it last turned to and on the sprite set of the save
// (KEH setPartyFacing, table at dseg:1A36).
static int partyOverlay(const World &w) {
	static const uint16_t kPara[8] = {0x1E70, 0x1E68, 0x1E78, 0x1E80, 0x1E90, 0x1E88, 0x1E98, 0x1EA0};
	return w.partyDir ? kPara[(w.disk.facing & 1) * 4 + w.partyDir - 1] / 8 : overlayTile(1);
}

void drawMapView(Screen &s, const Assets &a, const World &w) {
	if (!w.map) return;
	const int px = w.disk.mapX, py = w.disk.mapY;
	const int ox = px - 9, oy = py - 4;
	const int defaultTile = w.map->flags() & 0x7FF;
	int overlay[9][19] = {};
	auto mark = [&](int x, int y, int id, int radius) {
		if (std::abs(x - px) > radius || std::abs(y - py) > radius) return;
		const int tx = x - ox, ty = y - oy;
		if (tx >= 0 && tx < 19 && ty >= 0 && ty < 9) overlay[ty][tx] = id;
	};
	for (const auto &m : w.map->monsters())
		if (m.x() >= 0) mark(m.x(), m.y(), m.raw[0x65], m.raw[0x5F]);
	for (const auto &g : w.map->groups())
		if (g.raw[9] & 0xF) mark(g.x(), g.y(), g.raw[0xC], g.raw[5]);
	for (int ty = 0; ty < 9; ++ty)
		for (int tx = 0; tx < 19; ++tx) {
			const int mx = ox + tx, my = oy + ty;
			int tile = defaultTile;
			int ov = overlay[ty][tx];
			if (mx >= 0 && my >= 0 && mx < w.map->width() && my < w.map->height()) {
				const MapCell &c = w.map->cell(mx, my);
				tile = c.tileIndex();
				if (c.flags & 0x40) ov = 3;
				else if (c.flags & 0x80) ov = 2;
			}
			drawTile(s, a, 8 + tx * 16, 24 + ty * 16, tile);
			if (tx == 9 && ty == 4) ov = 1;   // the party replaces whatever stands on its cell (KEH buildMapView)
			if (ov) drawSprite(s, a, 8 + tx * 16, 24 + ty * 16, tx == 9 && ty == 4 ? partyOverlay(w) : overlayTile(ov));
		}
}

void drawPartyNames(Screen &s, const Assets &a, const World &w) {
	for (int i = 0; i < 5; ++i) {
		const int x1 = i == 0 ? 1 : 1 + 7 * i;
		std::string name = i < w.partyCount() ? w.party(i).name() : "";
		if (name.size() > 6) name.resize(6);
		name = std::string(size_t(6 - int(name.size())) / 2, ' ') + name;
		name.resize(6, ' ');   // an afflicted member's whole tab is highlighted
		drawText(s, a, x1, 1, name, i < w.partyCount() && w.party(i).u8(0x58) != 0);
	}
}

void drawClock(Screen &s, const Assets &a, const World &w) {
	static const char *days[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
	drawText(s, a, 2, 22, days[w.disk.weekday % 7]);
	char buf[16];
	std::snprintf(buf, sizeof buf, "%02d:%02d", w.disk.hours, w.disk.minutes);
	drawText(s, a, 1, 23, buf);
}

void drawTextAt(Screen &s, const Assets &a, int x, int y, const std::string &text, bool inverse) {
	for (size_t k = 0; k < text.size(); ++k) drawGlyph(s, a, x + int(k) * 8, y, uint8_t(text[k]), inverse);
}

void drawPartyStatus(Screen &s, const Assets &a, const World &w, int highlight, const std::string *commands) {
	static const char *kState[6] = {"OK ", "UNC", "SER", "CRT", "COM", "DED"};
	for (int i = 0; i < w.partyCount() && i < 5; ++i) {
		const Member &m = w.party(i);
		const int row = 19 + i, slot = m.u8(0x4A);
		const bool bare = slot == 0xFF, afflicted = m.u8(0x58) != 0;
		char buf[40];
		// the status window's text sits 4 pixels below the character grid
		auto text = [&](int col, const std::string &t, bool inverse = false) {
			drawTextAt(s, a, col * 8, row * 8 + 4, t, inverse);
		};
		std::snprintf(buf, sizeof buf, "F%d>", i + 1);
		text(1, buf, i == highlight);
		if (commands && !commands[i].empty()) {
			text(4, commands[i].substr(0, 35));
			continue;
		}
		std::snprintf(buf, sizeof buf, "%-12.12s %2d %3d", m.name().c_str(), w.armorClass(m), bare ? 0 : m.u8(0x64 + 6 * size_t(slot)));
		text(4, buf);
		std::snprintf(buf, sizeof buf, "%3d", m.hpMax());
		text(24, buf, afflicted);
		const int cond = World::conState(m);
		if (cond > 0) text(28, kState[cond], true);
		else {
			std::snprintf(buf, sizeof buf, "%3d", m.hp());
			text(28, buf);
		}
		const std::string weapon = bare ? "Hands" : w.item(m.u8(0x62 + 6 * size_t(slot))).name;
		std::snprintf(buf, sizeof buf, "%-7.7s", weapon.c_str());
		text(32, buf, !bare && (m.u8(0x65 + 6 * size_t(slot)) & 1));
	}
}

void renderEncounterScreen(Screen &s, const Assets &a, const World &w, int highlight, int borders, const std::string *commands) {
	s.clear();
	drawBorders(s, a, borders);
	// the headings sit on the top edge of the status window, with border showing between them (KEH writeStringRow)
	static const struct { int col; const char *text; } kHeadings[5] = {{17, "AC"}, {20, "AMM"}, {24, "MAX"}, {28, "CON"}, {32, "WEAPON"}};
	for (const auto &h : kHeadings)
		for (int k = 0; h.text[k]; ++k) drawGlyph(s, a, (h.col + k) * 8, 18 * 8 + 2, uint8_t(h.text[k]));
	drawPartyStatus(s, a, w, highlight, commands);
}

void drawPortraitName(Screen &s, const Assets &a, const std::string &name) {
	const std::string shown = name.substr(0, 12);
	drawText(s, a, 1 + (12 - int(shown.size())) / 2, 12, shown);
}

void renderMainScreen(Screen &s, const Assets &a, const World &w, const std::vector<std::string> &messages) {
	s.clear();
	drawBorders(s, a, 0);
	drawMapView(s, a, w);
	drawPartyNames(s, a, w);
	drawClock(s, a, w);
	// message window: (7,22)-(39,24) = 3 rows of 33 chars
	const size_t first = messages.size() > 3 ? messages.size() - 3 : 0;
	for (size_t i = first; i < messages.size(); ++i) {
		std::string m = messages[i];
		if (m.size() > 33) m.resize(33);
		drawText(s, a, 7, 22 + int(i - first), m);
	}
}

} // namespace fod
