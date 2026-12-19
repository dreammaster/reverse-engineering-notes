#include "ultima6/map_renderer.h"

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
				still |= tile == _world.baseTile.firstTile[type];
		int frame = still ? 0 : (int)((a.andMasks[i] & _frame) >> a.shiftValues[i]);
		_remap[tile] = (uint16_t)((a.firstFrame[i] + frame) & (TileSet::COUNT - 1));
	}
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
				// (redraw_screen draws the things of the 11 x 11 squares only: what stands on the ring beyond the east and south edge does not spill its left and upper halves into the view; the original's
				// screen, compared in tests/test_dos_original_game.cpp, shows black there. The other games keep the ring.)
				if (_world.game == GameId::Ultima6 && (cx == CELLS || cy == CELLS))
					continue;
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
						if (t == ViewGrid::UNSEEN || view->hideThings[cy][cx])
							continue;
						if (t == ViewGrid::DARK && !(infravision && (_world.flags.flags3[tile & (TileSet::COUNT - 1)] & 1)))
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
		// the shade of a square that is lit only a little (sub_1CB82 1CF55-1CF8E): the overlay tile 0x1BC + the light, over what is there
		for (int cy = 0; cy < CELLS; ++cy)
			for (int cx = 0; cx < CELLS; ++cx) {
				int l = view->light[cy][cx];
				if (l > 0 && l < 4 && view->tile[cy][cx] != ViewGrid::UNSEEN && view->tile[cy][cx] != ViewGrid::DARK) {
					int sx, sy;
					screenCell(cx, cy, sx, sy);
					drawTile(ViewGrid::DARK + l, sx * CELL_SIZE, sy * CELL_SIZE);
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
	screen.blit(SCREEN_X, SCREEN_Y, &_buffer[SCREEN_Y * BUFFER_SIZE + SCREEN_X], VIEW_SIZE, VIEW_SIZE, BUFFER_SIZE);
}

} // namespace Ultima6
} // namespace Ultima6
