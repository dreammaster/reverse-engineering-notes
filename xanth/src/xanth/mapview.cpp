// The map of the rooms (the button at the bottom left, F3): the picture window shows the rooms the player has been to around the current one instead of the room.
// sub_42F8E draws it (the marble as the background, the current room at (183, 65)), sub_43597 walks the exits depth first and sub_432D6 draws the connection between
// two rooms; a click on the map walks in the direction of the click (sub_42F00).
#include "xanth/display.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

#include "legend/draw.h"
#include "xanth/logic/logic.h"

namespace Xanth {

using namespace Legend;

namespace {

const int kClipX1 = 51, kClipY1 = 4, kClipX2 = 314, kClipY2 = 125;     // Gfx_SetBounds of the map

/** The step of a compass direction code on the map (the table of the original's data segment: code, dx, dy; one record per direction 1..8, the stairs have none). */
bool directionStep(int code, int &dx, int &dy) {
	static const signed char kSteps[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
	if (code < 1 || code > 8)
		return false;
	dx = kSteps[code - 1][0];
	dy = kSteps[code - 1][1];
	return true;
}

bool cellInside(int x, int y) {
	return x - 12 >= 0x33 && y - 10 >= 4 && x + 12 <= 0x13A && y + 10 <= 0x7D;
}

} // namespace

bool Display::mapMode() const {
	return _game && _game->rt.word_85016 == 1;
}

void Display::setMapMode(bool map) {
	if (!_game || map == mapMode())
		return;
	Runtime &rt = _game->rt;
	if (!map)
		rt.word_85018 = 1;
	rt.word_85016 = map ? 1 : 0;
	_game->RoomItem_Draw(0x20);
	rt.word_85018 = 0;
	_ms.drawMapButton(_screen, map);
}

int Display::mapArrowAt(int x, int y) const {
	if (x < kClipX1 || x > kClipX2 || y < kClipY1 || y > kClipY2)
		return -1;
	int ay = (0x41 - y) * 6 / 5, ax = x - 0xB7;               // (up is positive, the map is a little wider than high)
	if (abs(ax) <= 0x10 && abs(ay) <= 0x0A)
		return ay > ax ? 9 : 8;                                // (the room's own icon: up or down)
	int v;
	if (ax == 0) {
		v = 0;
	} else {
		int t = abs(ay) * 100 / abs(ax);
		v = t < 0x29 ? 2 : t < 0xF1 ? 1 : 0;
	}
	if (ax >= 0) {
		if (ay < 0 && v != 2)
			v = 4 - v;
	} else if (ay < 0) {
		v += 4;
	} else if (v != 0) {
		v = 8 - v;
	}
	return v;
}

void Display::mapLine(int x1, int y1, int x2, int y2, int colour) {
	// (a line between two points, both included, cut to the picture window)
	int dx = abs(x2 - x1), dy = -abs(y2 - y1), sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1, err = dx + dy;
	for (;;) {
		if (x1 >= kClipX1 && x1 <= kClipX2 && y1 >= kClipY1 && y1 <= kClipY2)
			_screen.put(x1, y1, (byte)colour);
		if (x1 == x2 && y1 == y2)
			break;
		int e2 = 2 * err;
		if (e2 >= dy) {
			err += dy;
			x1 += sx;
		}
		if (e2 <= dx) {
			err += dx;
			y1 += sy;
		}
	}
}

void Display::mapConnector(int X, int Y, int DX, int DY, int LX, int LY) {
	// sub_432D6: the way between two rooms, a bar six pixels wide (light edge, four of the button colour, dark edge) or, on a diagonal, six lines
	if (DX < 0)
		X--;
	if (DY < 0)
		Y--;
	if (LX > 0)
		LX--;
	if (LY > 0)
		LY--;
	if (DX != 0 && DY != 0) {
		int x1 = X + 10 * DX, y1 = Y + 10 * DY, x2 = x1 + (30 * LX + 7) * DX, y2 = y1 + (25 * LY + 7) * DY;
		mapLine(x1, y1, x2, y2, DY < 0 ? 15 : 6);
		mapLine(x1 + DX, y1, x2, y2 - DY, 10);
		mapLine(x1 + 2 * DX, y1, x2, y2 - 2 * DY, 10);
		mapLine(x1 + 2 * DX, y1 - DY, x2, y2 - 3 * DY, 10);
		mapLine(x1 + 2 * DX, y1 - 2 * DY, x2 + DX, y2 - 3 * DY, 10);
		mapLine(x1 + 2 * DX, y1 - 3 * DY, x2 + 2 * DX, y2 - 3 * DY, DY < 0 ? 6 : 15);
	} else if (DX != 0) {
		int y = Y - 3, x1 = X + 12 * DX, x2 = x1 + (30 * LX + 5) * DX;
		mapLine(x1, y, x2, y, 15);
		for (int i = 1; i <= 4; i++)
			mapLine(x1, y + i, x2, y + i, 10);
		mapLine(x1, y + 5, x2, y + 5, 6);
	} else {
		int x = X - 3, y1 = Y + 10 * DY, y2 = y1 + (25 * LY + 4) * DY;
		mapLine(x, y1, x, y2, 15);
		for (int i = 1; i <= 4; i++)
			mapLine(x + i, y1, x + i, y2, 10);
		mapLine(x + 5, y1, x + 5, y2, 6);
	}
}

void Display::drawMapRooms(int room, int x, int y) {
	struct Frame {
		int room, cell, x, y, left, exit;
	};
	Game &g = *_game;
	Vars &v = g.state.v;
	const int seg = g.rt.seg_8AA06;
	std::vector<Frame> stack;
	int cur = room, left = 0, exit = 0;
	bool arrived = true;
	// the length of a connection in cells (sub_4326F): one by default, the table of the original's data lists the longer ones
	auto lengths = [&](int a, int b, int &lx, int &ly) {
		lx = ly = 1;
		for (int off = 0x26F0; g.exe16(0x3000, off) != 0; off += 6) {
			int p = g.exe16(0x3000, off), q = g.exe16(0x3000, off + 2);
			if ((p == a && q == b) || (q == a && p == b)) {
				lx = g.exe8(0x3000, off + 4);
				ly = g.exe8(0x3000, off + 5);
				return;
			}
		}
	};
	// The maze (room 0xCD, the only room of the original's list of rooms that are drawn cell by cell): the room is a grid of 9 x 10 cells, (col, row) is the cell that is drawn,
	// a bit of a table of the data segment says if a cell has been visited and a wall mask which of its four sides are open (sub_1CDF0, sub_1CE59, sub_1CF1F, sub_1D054, sub_1D08E).
	const int kMaze = 0xCD;
	bool maze = false;
	int col = 0, row = 0, cell = 0;
	auto mazeEnter = [&](int mazeRoom, int from) {                       // sub_1CDF0: where in the maze the map starts
		if (mazeRoom != kMaze)
			return 0;
		if (from == 0) {
			col = (int16)v.flag_852AA_exit_fn_12;
			row = (int16)v.flag_852AC_exit_fn_12;
		} else if (from == 0xC9) {
			col = 1;
			row = 4;
		} else if (from == 0xED) {
			col = 4;
			row = 1;
		} else if (from == 0xF4) {
			col = 8;
			row = 6;
		}
		return col * 10 + row;
	};
	auto mazePicture = [&]() {                                           // sub_1CE59: the picture of the cell
		for (int at = 0x22; at < 0x46; at += 6)
			if ((int16)g.exe16(0x325E, at) == col && (int16)g.exe16(0x325E, at + 2) == row)
				return (int)(int16)g.exe16(0x325E, at + 4);
		int mask = g.exe8(DS, 0x2C90 + (col * 10 + row) * 2) & 0x0B;
		for (int at = 2; at < 0x22; at += 4)
			if (g.exe16(0x325E, at) == mask)
				return (int)(int16)g.exe16(0x325E, at + 2);
		return 0;
	};
	struct MazeExit {
		int lenX, lenY, visited, cell;
	};
	auto mazeExit = [&](int code, MazeExit &out) {                      // sub_1CF1F: where an exit of the maze leads (0: a wall)
		if (col == 4 && row == 1 && code == 10)
			return 0xED;
		if (col == 8 && row == 6 && code == 1)
			return v.flag_852D1_agony_moss >= 1 ? 0xF4 : 0;
		if (col == 1 && row == 4 && code == 5) {
			out.lenX = 0;
			out.lenY = 2;
			return 0xC9;
		}
		int nc = col, nr = row, wall = 0;
		if (code == 1) {
			nc++;
			wall = 8;
		} else if (code == 3) {
			nr++;
			wall = 2;
		} else if (code == 5) {
			nc--;
			wall = 4;
		} else if (code == 7) {
			nr--;
			wall = 1;
		}
		if (nc >= 0 && nc < 9 && nr >= 0 && nr < 10) {
			out.cell = nc * 10 + nr;
			out.visited = (g.exe16(DS, 0x2C7E + nc * 2) & (1 << nr)) ? 1 : 0;
		}
		return (g.exe16(DS, 0x2C90 + (col * 10 + row) * 2) & wall) ? kMaze : 0;
	};
	auto mazeStep = [&](int code) {                                      // sub_1D054
		if (code == 1)
			col++;
		else if (code == 3)
			row++;
		else if (code == 5)
			col--;
		else if (code == 7)
			row--;
	};
	while (cur) {
		if (arrived) {
			if (!maze && cur == kMaze) {                                       // (a room of the list: drawn cell by cell from here)
				cell = mazeEnter(cur, stack.empty() ? 0 : stack.back().room);
				maze = true;
			}
			if (stack.empty()) {                                           // (the room the player is in has a yellow frame)
				const int x1 = x - 13, y1 = y - 11, x2 = x + 12, y2 = y + 10;
				mapLine(x1, y1, x2, y1, 0x10);
				mapLine(x2, y1, x2, y2, 0x10);
				mapLine(x2, y2, x1, y2, 0x10);
				mapLine(x1, y2, x1, y1, 0x10);
			}
			if (cellInside(x, y)) {
				int pic = maze ? mazePicture() : (int16)g.object_get_prop_a(cur);
				if (pic > 0) {
					PicImage icon;
					if (MainScreen::loadPicture(_files, pic, icon))
						drawPicture(_screen, x - 12 + icon.x, y - 10 + icon.y, &icon.pixels[0], icon.width, icon.height, (icon.flags & 0x40) != 0);
				} else {
					buttonFrame(_screen, x - 12, y - 10, x + 11, y + 9, true);        // (a room without a picture is a plain button)
				}
			}
			int first = g.sub_1B8C5(cur);
			left = g.sub_1B877(cur);
			if (!first || !left)
				return;
			exit = first - 1;
			arrived = false;
		}
		const int at = 0x10FA + exit * 4;
		const int code = g.exe8(seg, at), kind = g.exe8(seg, at + 1), arg = g.exe16(seg, at + 2);
		int dx = 0, dy = 0;
		directionStep(code, dx, dy);
		int target = 0, lx = 0, ly = 0, targetCell = 0, visited = 0;
		if (kind == 1) {
			target = (int16)arg;
		} else if (kind == 2) {
			target = (int16)g.exe16(0x84FC, 0x84E + arg * 4);
		} else if (kind == 4) {
			if (maze) {
				MazeExit m = {0, 0, 0, 0};
				target = mazeExit(code, m);
				lx = m.lenX;
				ly = m.lenY;
				targetCell = m.cell;
				visited = m.visited;
			} else {
				uint8 saved = g.rt.byte_8BE1C;
				g.rt.byte_8BE1C = (uint8)code;
				target = (int16)g.sub_1FB15(arg, 1);
				g.rt.byte_8BE1C = saved;
			}
		}
		if (maze && target != 0 && target != cur)
			maze = false;                                                      // (the way leads out of the maze)
		bool onPath = false;
		for (size_t i = 0; i < stack.size(); i++)
			if (stack[i].room == target && (!maze || stack[i].cell == targetCell))
				onPath = true;
		bool descend = false;
		if (!onPath) {
			if (target != 0 && (code == 9 || code == 10)) {                    // (stairs: a small arrow beside the room, the other floor is not drawn)
				if (code == 9) {
					mapLine(x + 14, y - 8, x + 15, y - 7, 15);
					mapLine(x + 15, y - 7, x + 13, y - 7, 15);
					mapLine(x + 13, y - 7, x + 14, y - 8, 15);
				} else {
					mapLine(x - 15, y + 7, x - 16, y + 6, 15);
					mapLine(x - 16, y + 6, x - 14, y + 6, 15);
					mapLine(x - 14, y + 6, x - 15, y + 7, 15);
				}
			} else if (target > 0 && target <= g.rt.object_count) {
				if (!lx && !ly)
					lengths(target, cur, lx, ly);
				if (cellInside(x, y) && (dx || dy))
					mapConnector(x, y, dx, dy, lx, ly);
				if (maze ? visited != 0 : (target != cur && g.object_has_attr(target, 5))) {      // (only rooms and cells that have been visited)
					Frame f = {cur, cell, x, y, left, exit};
					stack.push_back(f);
					if (maze) {
						cell = targetCell;
						mazeStep(code);
					}
					cur = target;
					x += lx * dx * 30;
					y += ly * dy * 25;
					arrived = descend = true;
				}
			}
		}
		if (descend)
			continue;
		while (left == 1) {                                                    // (the last exit of a room: back to the room before)
			if (stack.empty())
				return;
			Frame f = stack.back();
			stack.pop_back();
			if (maze && f.room != cur) {
				maze = false;
			} else if (!maze && f.room == kMaze) {                             // (back in the maze from a room beside it)
				mazeEnter(kMaze, cur);
				maze = true;
			}
			cur = f.room;
			cell = f.cell;
			x = f.x;
			y = f.y;
			left = f.left;
			exit = f.exit;
			if (maze) {                                                        // sub_1D08E
				col = cell / 10;
				row = cell % 10;
			}
		}
		exit++;
		left--;
	}
}

void Display::drawMap() {
	_ms.drawMapBackground(_screen);
	byte pal[768];
	_ms.framePalette(pal);
	_screen.setPalette(pal);
	_ms.drawMapButton(_screen, true);
	drawMapRooms(_game->state.v.current_room, 183, 65);
}

} // namespace Xanth
