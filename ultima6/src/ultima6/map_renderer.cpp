#include "ultima6/map_renderer.h"
#include "ultima6/game_tables.h"

#include <algorithm>
#include <cstdlib>

namespace Ultima6 {
namespace Ultima6 {

// sub_12023 12040-12090: for every entry of ANIMDATA the driver is told (call 0x4B) to show frame `first + ((mask & counter) >> shift)` in place of the tile; an entry that is switched
// off shows its first frame (the bell 0xEC, 0x120 and 0x125 of Ultima VI)
void MapRenderer::buildRemap() {
	for (int i = 0; i < TileSet::COUNT; ++i)
		_remap[i] = (uint16_t)i;
	const AnimData &a = _world.anim;
	for (int i = 0; i < (int)a.count && i < AnimData::MAX; ++i) {
		int tile = a.tileToAnimate[i];
		if (tile >= TileSet::COUNT)
			continue;
		bool still = false;
		if (_world.game == GameId::Ultima6)
			for (int type : {0x125, 0x120, 0xEC})
				still |= tile == _world.baseTile.firstTile[type] && !(type == 0xEC && bellSwings);
		int first = a.firstFrame[i], mask = a.andMasks[i];
		if (_world.game == GameId::MartianDreams) {
			// sub_32831 (on loading a game), sub_14722 (the power panel's levers), sub_1F39A (the hour) and the underground power's on and off change the entries: without the power underground
			// (bit 4 of the flags of actor 0x73) the machines of the types 0xBC, 0xBF, 0x1B0 and 0x1B3 stand still; the canals' water (tiles 0x10-0x17 and 0xC0-0xC3) does not move and shows its next
			// frame once the lenses are aligned and the canals work (0x20 and 0x40 of actor 0x76), tiles 1-4 once the lenses are aligned; the pocketwatch (0x62) shows the hour
			const auto &t = _world.actors.talkFlags;
			auto of = [&](int type) { return tile >= _world.baseTile.firstTile[type] && tile < _world.baseTile.firstTile[type + 1]; };
			if (!(t[0x73] & 4) && (of(0xBC) || of(0xBF) || of(0x1B0) || of(0x1B3)))
				still = true;
			else if ((tile >= 0x10 && tile <= 0x17) || (tile >= 0xC0 && tile <= 0xC3)) {
				mask = 0;
				first += (t[0x76] & 0x60) == 0x60;
			} else if (tile >= 1 && tile <= 4) {
				mask = 0;
				first += (t[0x76] & 0x20) != 0;
			} else if (tile == _world.baseTile.firstTile[0x62]) {
				mask = 0;
				first = 0x1A0 + _hour % 12;
			}
		}
		int frame = still ? 0 : (int)((mask & _frame) >> a.shiftValues[i]);
		_remap[tile] = (uint16_t)((first + frame) & (TileSet::COUNT - 1));
	}
	if (_extraTile >= 0 && _extraTile < TileSet::COUNT)
		_remap[_extraTile] = (uint16_t)(_extraShown & (TileSet::COUNT - 1));
}

// With `halo` (the driver's tile flags 0x0800, 0x1000 and 0x1800, entry 0x42: colours 0x0B, 0x0C and 9) only the black pixels of the tile are drawn, in that colour: the outline of
// the thing, put over the thing itself
void MapRenderer::drawTile(int tile, int px, int py, int halo) {
	if (tile < 0 || tile >= TileSet::COUNT)
		return;
	tile = _remap[tile];
	const uint8_t *src = _world.tiles.pixels[tile];
	bool transparent = _world.tiles.transparent(tile);
	for (int j = 0; j < CELL_SIZE; ++j) {
		int y = py + j;
		if (y < 0 || y >= BUFFER_SIZE)
			continue;
		for (int i = 0; i < CELL_SIZE; ++i) {
			int x = px + i;
			if (x < 0 || x >= BUFFER_SIZE)
				continue;
			uint8_t v = src[j * CELL_SIZE + i];
			if (halo) {
				if (v == 0)
					_buffer[y * BUFFER_SIZE + x] = (uint8_t)halo;
			} else if (!transparent || v != TileSet::TRANSPARENT_PIXEL) {
				_buffer[y * BUFFER_SIZE + x] = v;
			}
		}
	}
}

void MapRenderer::drawObject(const World::Obj &o, int cellX, int cellY) {
	int tile = _world.baseTile.firstTile[o.type] + o.frame;
	int px = cellX * CELL_SIZE, py = cellY * CELL_SIZE;
	uint8_t f2 = _world.flags.flags2[tile & (TileSet::COUNT - 1)];
	bool wide = f2 & 0x80, tall = f2 & 0x40;
	// sub_1CB82 1CD1D-1CD9E: an invisible thing of the party is drawn as its outline alone (colour 0x0B); a protected person has its outline in 0x0C and a cursed one in 9
	int halo = 0;
	if ((o.status & 0x02) && o.type < 0x1AA)
		halo = 0x0B;
	if (o.actor >= 0 && o.actor < 0x100) {
		if (_world.actors.status[o.actor] & 0x01)
			halo = 0x0C;
		if (o.status & 0x40)
			halo = 9;
	}
	for (int pass = 0; pass < 2; ++pass) {
		int h = pass ? halo : 0;
		if ((pass == 0 && (o.status & 0x02)) || (pass == 1 && !halo))
			continue;
		drawTile(tile, px, py, h);
		// a double-width or double-height tile is drawn together with the tiles that precede it
		if (wide)
			drawTile(tile - 1, px - CELL_SIZE, py, h);
		if (tall) {
			drawTile(tile - (wide ? 2 : 1), px, py - CELL_SIZE, h);
			if (wide)
				drawTile(tile - 3, px - CELL_SIZE, py - CELL_SIZE, h);
		}
	}
}

void MapRenderer::draw(Framebuffer &screen, int x, int y, int z, const uint8_t *darkness) {
	composite(screen, x, y, z, nullptr, false, darkness);
}

void MapRenderer::draw(Framebuffer &screen, int x, int y, int z, const ViewGrid &view, bool infravision) {
	composite(screen, x, y, z, &view, infravision, nullptr);
}

// A tile word as the driver's entry 0x42 takes it: the tile in the low 11 bits, 0x800 / 0x1000 / 0x1800 for the outline alone in colour 0x0B / 0x0C / 9
void MapRenderer::drawWord(int word, int px, int py) {
	int halo = 0;
	switch (word & 0x1800) {
	case 0x800:
		halo = 0x0B;
		break;
	case 0x1000:
		halo = 0x0C;
		break;
	case 0x1800:
		halo = 9;
		break;
	}
	drawTile(word & 0x7FF, px, py, halo);
}

// Ultima VI's map view as draw_map_view (1CB82) and redraw_screen (1297E) make it: every square of the 11 x 11 has its terrain tile and a chain of tiles; the things in the 12 x 12 squares from the
// party's (x - 5, y - 5) are visited in the order of the game's list of things (row by row, the first of a square's chain first), each puts its tile (put_object_tiles_in_cell) and, for a double
// width and / or height tile, the tiles it completes on the squares to its left and above (put_tile_in_cell, which leaves out a square that is unseen or dark, turns a tile with flags3 0x20 into
// the square's terrain, and puts a tile in front of the chain, except a top tile (flags2 0x10) that goes in front of the other top tiles and a part (mode 1) or a shade (mode 3) that goes last);
// a square is drawn as its terrain and then its chain from the front, so what was put first is drawn last
void MapRenderer::drawU6View(const ViewGrid &view, int left, int top, int z, int mask, bool infravision) {
	const TileFlags &fl = _world.flags;
	const bool u6 = _world.game == GameId::Ultima6;
	const int eggTile = _world.baseTile.firstTile[u6 ? 0x14F : activeTables().eggType];
	// Martian Dreams' put_tile_in_cell (sub_2ECCD) puts no tile from the type 0x1CD on: the squares of the dreams and the eggs are not seen
	const int unseenFrom = _world.game == GameId::MartianDreams ? _world.baseTile.firstTile[0x1CD] : TileFlags::TILES;
	uint16_t terrain[CELLS][CELLS];
	std::vector<uint16_t> chain[CELLS][CELLS];
	int nodes = 0; // the original has 255 of them (byte_4BE30): when they are gone nothing more is put
	for (int cy = 0; cy < CELLS; ++cy)
		for (int cx = 0; cx < CELLS; ++cx)
			terrain[cy][cx] = view.tile[cy][cx];

	auto put = [&](int mode, int cy, int cx, int word) {
		if (cx < 0 || cx >= CELLS || cy < 0 || cy >= CELLS)
			return;
		const int t = word & 0x7FF;
		if (t == eggTile || t >= unseenFrom)
			return;
		const uint16_t ter = terrain[cy][cx];
		if (ter == ViewGrid::UNSEEN)
			return;
		if (ter == view.dark && (!infravision || !(fl.flags3[t & (TileFlags::TILES - 1)] & 1)))
			return;
		if (fl.flags3[t & (TileFlags::TILES - 1)] & 0x20) {
			terrain[cy][cx] = (uint16_t)word;
			return;
		}
		if (nodes >= 255)
			return;
		++nodes;
		std::vector<uint16_t> &c = chain[cy][cx];
		auto isTop = [&](uint16_t w) { return (fl.flags2[(w & 0x7FF) & (TileFlags::TILES - 1)] & 0x10) != 0; };
		if (!(isTop((uint16_t)word) || mode == 2)) {
			c.insert(c.begin(), (uint16_t)word);
		} else if (!(mode & 1)) {
			size_t i = 0;
			while (i < c.size() && !isTop(c[i]))
				++i;
			c.insert(c.begin() + i, (uint16_t)word);
		} else if (!infravision || mode != 3) {
			c.push_back((uint16_t)word);
		} else {
			size_t at = 0;
			for (size_t i = 0; i < c.size(); ++i)
				if (!(fl.flags3[(c[i] & 0x7FF) & (TileFlags::TILES - 1)] & 1)) {
					at = i + 1;
					break;
				}
			c.insert(c.begin() + at, (uint16_t)word);
		}
	};
	// put_object_tiles_in_cell: the tile itself on a square of the view, the parts it completes (flags2 0x80 wide, 0x40 tall) on the squares to the left and above
	auto putObject = [&](int cy, int cx, int flags, int tile) {
		if (cx < CELLS && cy < CELLS)
			put(0, cy, cx, tile + flags);
		const int f2 = fl.flags2[tile & (TileFlags::TILES - 1)];
		if (f2 & 0x80) {
			if (cx != 0 && cy < CELLS)
				put(1, cy, cx - 1, tile + flags - 1);
			if (f2 & 0x40) {
				if (cx < CELLS && cy != 0)
					put(1, cy - 1, cx, tile + flags - 2);
				if (cx != 0 && cy != 0)
					put(1, cy - 1, cx - 1, tile + flags - 3);
			}
		} else if (cx < CELLS && cy != 0 && (f2 & 0x40)) {
			put(1, cy - 1, cx, tile + flags - 1);
		}
	};
	// first_living_actor_at (1A000): the first of the people from 1 on that is not dead (status 0x10) and stands on the square
	auto livingActorAt = [&](int x, int y) {
		for (int a = 1; a < 0x100; ++a) {
			int k = _world.actorObject(a);
			if (k < 0)
				continue;
			const World::Obj &p = _world.objects[k];
			if ((p.type == 0 && p.frame == 0) || (_world.actors.status[a] & 0x10))
				continue;
			if ((p.x & 0x3FF) == (x & 0x3FF) && (p.y & 0x3FF) == (y & 0x3FF) && p.z == z)
				return true;
		}
		return false;
	};

	// Martian Dreams' psychic numbers of the member in control (ds:16B0 = globals[0x3E], two bytes a member): the second shows what is marked (status bit 0), the third the invisible
	const bool md = _world.game == GameId::MartianDreams, se = _world.game == GameId::SavageEmpire;
	const std::vector<uint8_t> &g = _world.actors.globals;
	const size_t psychic = 0x3E + 2 * (size_t)std::max(0, std::min(15, _viewer));
	const bool seesMarks = md && psychic + 1 < g.size() && (g[psychic] >> 4) != 0;
	const bool seesInvisible = md && psychic + 1 < g.size() && (g[psychic + 1] & 15) != 0;
	std::vector<int> here;
	for (int ty = 0; ty <= CELLS; ++ty)
		for (int tx = 0; tx <= CELLS; ++tx) {
			_world.objectsAt((left + tx) & mask, (top + ty) & mask, z, here);
			for (size_t k = here.size(); k-- > 0;) { // the chain's first is the top of the square: the last of objectsAt
				if (!hidden.empty() && std::find(hidden.begin(), hidden.end(), here[k]) != hidden.end())
					continue;
				const World::Obj &o = _world.objects[here[k]];
				const bool person = o.actor >= 0 && o.actor < 0x100;
				if (o.invisible() && !(person && (_world.actors.status[o.actor] & 0x80)) && !seesInvisible)
					continue; // what is invisible shows only when it is a person of the party (or to Martian Dreams' psychic sight)
				if (person && (_world.actors.movementFlags[o.actor] & 0x10))
					continue; // somebody dragged under
				int frame = o.frame;
				if (u6 && o.type == 0x7B && frame < 2) // a chair (or whatever 0x7B is) shows another frame when somebody stands south of it
					frame = livingActorAt(o.x, o.y + 1) ? 1 : 0;
				const int tile = _world.baseTile.firstTile[o.type] + frame;
				int halo = 0;
				if (u6) { // draw_map_view 1CD1D-1CD3B
					if (o.invisible() && o.type < 0x1AA)
						halo = 0x800;
					if (person) {
						if (_world.actors.status[o.actor] & 0x01)
							halo = 0x1000;
						if (o.status & 0x40)
							halo = 0x1800;
					}
				} else if (md) { // Martian Dreams' draw_map_view (2F443-2F495): the status bits of the thing, not of the actor (whose bit 0 is the cold)
					if (o.invisible())
						halo = 0x1000;
					if ((o.status & 0x01) && seesMarks)
						halo = 0x1800;
					if (person && (o.status & 0x04))
						halo = 0x800;
				} else if (se) { // Savage Empire's draw_map_view (1DC32-1DCBC)
					if (o.invisible())
						halo = 0x800;
					if (person) {
						const int st = _world.actors.status[o.actor];
						if (st & 0x01)
							halo = 0x800;
						if (o.status & 0x40)
							halo = 0x1800;
						if (o.status & 0x04)
							halo = 0x800;
						if (g.size() > 0x13 && g[0x13] && (st & 0x20)) // byte_4225B
							halo = 0x1000;
						if (o.status & 0x80)
							halo = 0x1800;
						if ((o.actor == 0x2F || o.actor == 0x37 || o.actor == 0x1F) && !(_world.actors.talkFlags[1] & 0x04)) {
							_flicker = _flicker * 1103515245u + 12345u;
							halo = (_flicker >> 16) & 1 ? 0x1800 : 0x800;
						}
					}
				}
				if (halo)
					putObject(ty, tx, halo, tile);
				if (!o.invisible())
					putObject(ty, tx, 0, tile);
				// the two kinds of thing that put a frame tile on the squares beside them at one place of the map (draw_map_view 1CD9E-1CE80)
				if (u6 && (o.type == 0x18A || o.type == 0x18C) && o.z == 0 && o.y + 5 == 0x358 && ty < CELLS) {
					if (o.type == 0x18A && o.x + 5 == 0x39E) {
						if (tx != 0)
							put(1, ty, tx + 1, 0x1BA);
						if (tx < CELLS - 1)
							put(1, ty, tx - 1, 0x1BB);
					} else if (o.type == 0x18C && o.x + 5 == 0x3A2) {
						if (tx != 0)
							put(1, ty, tx + 1, 0x1B8);
						if (tx < CELLS - 1)
							put(1, ty, tx - 1, 0x1B9);
					}
				}
			}
		}
	// 1CE97-1CF8E: a wall that has an unseen square east or south of it does not show what is on it, then the shade of a square that is lit 1 to 3
	for (int cy = 0; cy < CELLS; ++cy)
		for (int cx = 0; cx < CELLS; ++cx) {
			if (view.unseenBeside[cy][cx] && (fl.flags1[terrain[cy][cx] & 0x7FF & (TileFlags::TILES - 1)] & 4)) {
				nodes -= (int)chain[cy][cx].size();
				chain[cy][cx].clear();
			}
			const int l = view.light[cy][cx];
			if (l > 0 && l < 4)
				put(3, cy, cx, view.dark + l);
		}
	for (int cy = 0; cy < CELLS; ++cy)
		for (int cx = 0; cx < CELLS; ++cx) {
			drawWord(terrain[cy][cx], cx * CELL_SIZE, cy * CELL_SIZE);
			for (uint16_t w : chain[cy][cx]) {
				drawWord(w, cx * CELL_SIZE, cy * CELL_SIZE);
				if (u6 && (w & 0x7FF) == _world.baseTile.firstTile[0x9F])
					drawClockHands(cx * CELL_SIZE, cy * CELL_SIZE);
			}
		}
	if (sparkle.shown > 0) {
		const uint8_t *src = _world.tiles.pixels[_remap[sparkle.tile & (TileSet::COUNT - 1)]];
		for (int p = 0; p < CELL_SIZE * CELL_SIZE; ++p) // (the dissolve takes the pixels in a scattered order)
			if (src[p] == 0 && ((p * 97 + 13) & 255) < sparkle.shown * 32)
				_buffer[(sparkle.row * CELL_SIZE + p / CELL_SIZE) * BUFFER_SIZE + sparkle.col * CELL_SIZE + p % CELL_SIZE] = (uint8_t)sparkle.colour;
	}
	if (missiles.empty())
		return;
	// fly_missile: the sprites (entry 0x36 of the driver draws the turned picture with its middle at the place), then over the squares they touch the tiles that stand above and the dark
	// again (sub_37BBB)
	bool touched[CELLS][CELLS] = {};
	for (const MissileSprite &m : missiles) {
		if (m.tile < 0 || m.tile >= TileSet::COUNT)
			continue;
		uint8_t picture[256];
		turnTile(_world.tiles.pixels[_remap[m.tile]], m.angle, m.cx, m.cy, picture);
		for (int j = 0; j < CELL_SIZE; ++j)
			for (int i = 0; i < CELL_SIZE; ++i) {
				const int px = m.x - 8 + i, py = m.y - 8 + j;
				if (px < 0 || py < 0 || px >= BUFFER_SIZE || py >= BUFFER_SIZE || picture[j * CELL_SIZE + i] == TileSet::TRANSPARENT_PIXEL)
					continue;
				_buffer[py * BUFFER_SIZE + px] = picture[j * CELL_SIZE + i];
				touched[py / CELL_SIZE][px / CELL_SIZE] = true;
			}
	}
	for (int cy = 0; cy < CELLS; ++cy)
		for (int cx = 0; cx < CELLS; ++cx) {
			if (!touched[cy][cx])
				continue;
			for (uint16_t w : chain[cy][cx])
				if (fl.flags2[(w & 0x7FF) & (TileFlags::TILES - 1)] & 0x10)
					drawTile(w & 0x7FF, cx * CELL_SIZE, cy * CELL_SIZE);
			if (terrain[cy][cx] == ViewGrid::UNSEEN || terrain[cy][cx] == view.dark)
				drawTile(ViewGrid::UNSEEN, cx * CELL_SIZE, cy * CELL_SIZE);
		}
}

// sub_128E1: after the clock's tile (the first tile of type 0x9F) three pixels in colour word_402A8 (0): the middle (4, 14) of the tile and the tips of the hands, one step of the eight-way
// tables ds:01A2 / 01AA away, the hour hand by the table ds:034B (the hour mod 12) and the minute hand by minute * 2 / 15
void MapRenderer::drawClockHands(int px, int py) {
	static const uint8_t HOUR_STEP[12] = {0, 1, 1, 2, 3, 3, 4, 5, 5, 6, 7, 7};
	static const int DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	auto plot = [&](int x, int y) {
		if (x >= 0 && y >= 0 && x < BUFFER_SIZE && y < BUFFER_SIZE)
			_buffer[y * BUFFER_SIZE + x] = 0;
	};
	const int x = px + 4, y = py + 14;
	plot(x, y);
	const int h = HOUR_STEP[_hour % 12], m = (_minute * 2) / 15;
	plot(x + DX[h], y + DY[h]);
	plot(x + DX[m & 7], y + DY[m & 7]);
}

// APPROX(14): not the original's exact behaviour, see docs/approximations.md
void MapRenderer::composite(Framebuffer &screen, int x, int y, int z, const ViewGrid *view, bool infravision, const uint8_t *darkness) {
	int left = x - CELLS / 2, top = y - CELLS / 2;
	int mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
	buildRemap();
	// Martian Dreams' turn of the world (word_4115E, sub_33E5C / sub_3442D): the cell at (dx, dy) from the middle is shown at (dx cos + dy sin, dy cos - dx sin) of the eight-step tables at ds:1BB8 /
	// ds:1BC0; only the quarter turns (2, 4, 6) are drawn (the tiles themselves are not turned)
	static const int COS[8] = {1, 1, 0, -1, -1, -1, 0, 1}, SIN[8] = {0, 1, 1, 1, 0, -1, -1, -1};
	const int turn = (_turn & 1) ? 0 : (_turn & 7), tc = COS[turn], ts = SIN[turn], mid = CELLS / 2;
	auto screenCell = [&](int cx, int cy, int &sx, int &sy) {
		int dx = cx - mid, dy = cy - mid;
		sx = mid + dx * tc + dy * ts;
		sy = mid + dy * tc - dx * ts;
	};

	if (view && (_world.game == GameId::Ultima6 || (turn == 0 && !darkness))) { // (Martian Dreams and Savage Empire draw the map with the same routine; a turned world and the darkness spells are drawn the old way)
		drawU6View(*view, left, top, z, mask, infravision);
	} else {
	for (int cy = 0; cy < CELLS; ++cy)
		for (int cx = 0; cx < CELLS; ++cx) {
			int sx, sy;
			screenCell(cx, cy, sx, sy);
			drawTile(view ? view->tile[cy][cx] : _world.map.tile(z, (left + cx) & mask, (top + cy) & mask), sx * CELL_SIZE, sy * CELL_SIZE);
		}

	// objects: rows from the top so that taller pieces overlap the cell above correctly; the ring one
	// cell outside the view is included because of the double-size tiles
	std::vector<int> here;
	for (int pass = 0; pass < 2; ++pass) {
		for (int cy = -1; cy <= CELLS; ++cy) {
			for (int cx = -1; cx <= CELLS; ++cx) {
				_world.objectsAt((left + cx) & mask, (top + cy) & mask, z, here);
				for (int idx : here) {
					const World::Obj &o = _world.objects[idx];
					if (o.type == 335) // eggs are never drawn
						continue;
					// sub_1CB82 1CC41-1CC6F: what is invisible shows only when it is a person of the party; somebody dragged under (movement flag 0x10) does not show
					if (o.invisible() && !(o.actor >= 0 && o.actor < 0x100 && (_world.actors.status[o.actor] & 0x80)))
						continue;
					if (o.actor >= 0 && o.actor < 0x100 && (_world.actors.movementFlags[o.actor] & 0x10))
						continue;
					int tile = _world.baseTile.firstTile[o.type] + o.frame;
					if (view && cx >= 0 && cx < CELLS && cy >= 0 && cy < CELLS) {
						// sub_1C93C: nothing is put on a square that is not seen, nor on a dark one unless it is a warm thing and the party sees by infravision; sub_1CB82 takes
						// the things off a wall that is not seen from the east or the south
						int t = view->tile[cy][cx];
						if (t == ViewGrid::UNSEEN || (view->unseenBeside[cy][cx] && (_world.flags.flags1[t & (TileSet::COUNT - 1)] & 4)))
							continue;
						if (t == view->dark && !(infravision && (_world.flags.flags3[tile & (TileSet::COUNT - 1)] & 1)))
							continue;
					}
					bool topTile = _world.flags.flags2[tile & (TileSet::COUNT - 1)] & 0x10;
					if ((pass == 1) == topTile) {
						int sx, sy;
						screenCell(cx, cy, sx, sy);
						drawObject(o, sx, sy);
					}
				}
			}
		}
	}

	if (view) {
		// the shade of a square that is lit only a little (sub_1CB82 1CF55-1CF8E): the overlay tile after DARK by the light, over what is there
		for (int cy = 0; cy < CELLS; ++cy)
			for (int cx = 0; cx < CELLS; ++cx) {
				int l = view->light[cy][cx];
				if (l > 0 && l < 4 && view->tile[cy][cx] != ViewGrid::UNSEEN && view->tile[cy][cx] != view->dark) {
					int sx, sy;
					screenCell(cx, cy, sx, sy);
					drawTile(view->dark + l, sx * CELL_SIZE, sy * CELL_SIZE);
				}
			}
	}
	}
	if (darkness) {
		for (int cy = 0; cy < CELLS; ++cy)
			for (int cx = 0; cx < CELLS; ++cx) {
				int d = darkness[cy * CELLS + cx];
				if (!d)
					continue;
				int sx, sy;
				screenCell(cx, cy, sx, sy);
				for (int j = 0; j < CELL_SIZE; ++j)
					for (int i = 0; i < CELL_SIZE; ++i)
						if (d == 2 || ((i + j) & 1))
							_buffer[(sy * CELL_SIZE + j) * BUFFER_SIZE + sx * CELL_SIZE + i] = 0;
			}
	}
	if (_world.game == GameId::Ultima6) {
		// redraw_screen 12B12-12BC9: the last thing put on the offscreen map is the ragged frame, the eight tiles 0x1B0-0x1B7 (colour 255 is see-through) over the 11 x 11 squares' outer ring; only the
		// 160 x 160 pixels inside (8 to 0xA7) are copied to the screen, so what shows is the ring's inner half with the frayed edge. Corners: 1B0 (0, 0), 1B2 (160, 0), 1B3 (0, 160), 1B5 (160, 160);
		// the sides, for 1 to 9: 1B1 (16 n, 0), 1B4 (16 n, 160), 1B6 (0, 16 n), 1B7 (160, 16 n)
		const int far = (CELLS - 1) * CELL_SIZE;
		drawTile(0x1B0, 0, 0);
		drawTile(0x1B2, far, 0);
		drawTile(0x1B3, 0, far);
		drawTile(0x1B5, far, far);
		for (int n = 1; n < CELLS - 1; ++n) {
			drawTile(0x1B1, n * CELL_SIZE, 0);
			drawTile(0x1B4, n * CELL_SIZE, far);
			drawTile(0x1B6, 0, n * CELL_SIZE);
			drawTile(0x1B7, far, n * CELL_SIZE);
		}
	}
	if (_world.game == GameId::Ultima6) {
		screen.blit(SCREEN_X, SCREEN_Y, &_buffer[SCREEN_Y * BUFFER_SIZE + SCREEN_X], VIEW_SIZE, VIEW_SIZE, BUFFER_SIZE);
	} else {
		// Martian Dreams and Savage Empire show 160 x 144 pixels of the map (rows 16 to 159 of the screen, compared with the originals' screens): the frame's top and bottom strips (the sky, the
		// ornaments) are theirs
		const int skip = 8;
		screen.blit(SCREEN_X, SCREEN_Y + skip, &_buffer[(SCREEN_Y + skip) * BUFFER_SIZE + SCREEN_X], VIEW_SIZE, VIEW_SIZE - 2 * skip, BUFFER_SIZE);
	}
}

} // namespace Ultima6
} // namespace Ultima6
