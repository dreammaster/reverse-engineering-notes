/* The map: the rooms the player has been to, as they lie around the one where he is. It is drawn where the room's picture is, from the exits of the rooms;
 * the Catacombs are one room for the rules but have a place for each of their 10 x 10 cells. */
#include "dgate/mainscreen.h"

#include <algorithm>

namespace DGate {

enum { kMazeSize = 10 };

/** By direction, from 1. */
static const int8 kSteps[11][2] = {{0, 0}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, 0}, {0, 0}};

/** Where the player comes into the Catacombs. */
static void mazeStart(const SavedVars &v, int from, int &row, int &column) {
	row = v.mazeRow;
	column = v.mazeColumn;
	if (from == Obj::OutsideCatacombs) {
		row = 1;
		column = 4;
	} else if (from == Obj::ColossusRoom) {
		row = 8;
		column = 1;
	}
}

/** From one place in the Catacombs to the next. */
bool MainScreen::mapExit(const MapPlace &from, const Logic::MapExit &exit, MapPlace &to, bool &visited) {
	to = MapPlace{0, 0, 0};
	visited = false;
	if (from.row == 1 && from.column == 4 && exit.direction == Logic::kSouth) {
		to.room = Obj::OutsideCatacombs;
		return true;
	}
	if (from.row == 8 && from.column == 1 && exit.direction == Logic::kNorth) {
		to.room = Obj::ColossusRoom;
		return true;
	}
	int way = 0;
	to.row = from.row;
	to.column = from.column;
	switch (exit.direction) {
	case Logic::kNorth: way = 8; to.row++; break;
	case Logic::kEast: way = 2; to.column++; break;
	case Logic::kSouth: way = 4; to.row--; break;
	case Logic::kWest: way = 1; to.column--; break;
	default: break;
	}
	if (to.row >= 0 && to.row < kMazeSize && to.column >= 0 && to.column < kMazeSize)
		visited = (vars().mazeVisited[to.row] >> to.column & 1) != 0;
	if (vars().mazeMap[from.row][from.column] & way)
		to.room = Obj::Catacombs;
	return to.room != 0;
}

int MainScreen::mapIcon(const MapPlace &place) {
	if (place.room != Obj::Catacombs)
		return World(_state).icon(place.room);
	if (place.row == 8 && place.column == 1)
		return Tables::kMazeIcons[6].picture;
	const int ways = vars().mazeMap[place.row][place.column] & 11;
	for (int i = 0; i < 8; i++) {
		if (Tables::kMazeIcons[i].exits == ways)
			return Tables::kMazeIcons[i].picture;
	}
	return 0;
}

void MainScreen::clearMap() {
	const Box &w = window(Layout::kPictureWindow);
	_screen.clear(w);
	Picture colors;
	if (_pictures.load(_layout.mapPalettePicture, 0, colors) && colors.hasPalette) {
		_screen.applyPalette(colors.palette);
	}
	showPalette();
}

void MainScreen::drawMap() {
	if (leaving() || !_regions.hasWindow(Layout::kPictureWindow))
		return;
	MapPlace here = {vars().currentRoom, 0, 0};
	if (here.room == Obj::Catacombs) {
		here.row = vars().mazeRow;
		here.column = vars().mazeColumn;
	}
	if (here == _mapPlace)
		return;
	_mapPlace = here;
	clearMap();
	const Box &w = window(Layout::kPictureWindow);
	_regions.addWindow(Layout::kPictureWindow, w);
	_exitUp = _exitDown = false;
	const std::vector<Logic::MapExit> exits = _logic->mapExits(here.room);
	for (size_t i = 0; i < exits.size(); i++) {
		_exitUp = _exitUp || (exits[i].direction == Logic::kUp && exits[i].target);
		_exitDown = _exitDown || (exits[i].direction == Logic::kDown && exits[i].target);
	}
	drawMapRooms();
}

static bool roomDistance(int room, int other, int &x, int &y) {
	x = y = 1;
	for (int i = 0; i < Tables::kMapDistanceCount; i++) {
		const Tables::MapDistance &d = Tables::kMapDistances[i];
		if ((d.room == room && d.room2 == other) || (d.room == other && d.room2 == room)) {
			x = d.x;
			y = d.y;
			return true;
		}
	}
	return false;
}

/** Follows each exit to rooms where the player has been, and back again. */
void MainScreen::drawMapRooms() {
	const Layout::MapSizes &m = _layout.map;
	struct Step {
		MapPlace place;
		int x, y;
		std::vector<Logic::MapExit> exits;
		size_t next;
	};
	const Box &w = window(Layout::kPictureWindow);
	std::vector<Step> way(1);
	way[0].place = _mapPlace;
	way[0].x = _layout.mapX;
	way[0].y = _layout.mapY;
	way[0].next = 0;
	bool arrived = true, inMaze = false;
	while (!way.empty()) {
		const MapPlace place = way.back().place;
		const int x = way.back().x, y = way.back().y;
		const int hx = m.halfX, hy = m.halfY;
		const bool fits = x - hx >= w.x1 && y - hy >= w.y1 && x + hx <= w.x2 && y + hy <= w.y2;
		if (arrived) {
			arrived = false;
			inMaze = place.room == Obj::Catacombs;
			if (way.size() == 1) {
				const Box around = {x - hx - 1, y - hy - 1, x + hx, y + hy};
				_screen.frame(around, Screen::kHighlight);
			}
			if (fits) {
				const int icon = mapIcon(place);
				const Box box = {x - hx, y - hy, x + hx - 1, y + hy - 1};
				if (icon > 0)
					drawPart(icon, box.x1, box.y1);
				else
					_screen.bevel(box, Screen::kButton);
			}
			way.back().exits = _logic->mapExits(place.room);
		}
		if (way.back().next >= way.back().exits.size()) {
			way.pop_back();
			inMaze = !way.empty() && way.back().place.room == Obj::Catacombs;
			continue;
		}
		const Logic::MapExit exit = way.back().exits[way.back().next++];
		MapPlace to = {exit.target, 0, 0};
		bool visited = false;
		if (inMaze)
			mapExit(place, exit, to, visited);
		// As in the original: after the way out of the Catacombs the other exits of that place are taken for those of a common room
		inMaze = inMaze && (!to.room || to.room == place.room);
		bool known = false;
		for (size_t i = 0; i + 1 < way.size(); i++)
			known = known || (way[i].place.room == to.room && (!inMaze || way[i].place == to));
		if (known || !to.room)
			continue;
		if (exit.direction == Logic::kUp || exit.direction == Logic::kDown) {
			const bool up = exit.direction == Logic::kUp;
			const int px = up ? x + m.upX : x - m.downX, py = up ? y - m.upY : y + m.downY, side = up ? m.tipY : -m.tipX;
			const int half = up ? m.tipX : -m.tipX;
			mapLine(px, py, px + half, py + side, Screen::kLight);
			mapLine(px + half, py + side, px - half, py + side, Screen::kLight);
			mapLine(px - half, py + side, px, py, Screen::kLight);
			continue;
		}
		const int dx = kSteps[exit.direction][0], dy = kSteps[exit.direction][1];
		int lengthX = 1, lengthY = 1;
		if (!inMaze)
			roomDistance(place.room, to.room, lengthX, lengthY);
		if (fits)
			drawConnection(x, y, dx, dy, lengthX, lengthY);
		if (inMaze ? !visited : to.room == place.room || !World(_state).hasAttr(to.room, kAttrDone))
			continue;
		if (to.room == Obj::Catacombs && !inMaze)
			mazeStart(vars(), place.room, to.row, to.column);
		Step step;
		step.place = to;
		step.x = x + m.cellX * dx * lengthX;
		step.y = y + m.cellY * dy * lengthY;
		step.next = 0;
		way.push_back(step);
		arrived = true;
	}
}

void MainScreen::mapLine(int x1, int y1, int x2, int y2, int color) {
	_screen.line(x1, y1, x2, y2, (byte)color, window(Layout::kPictureWindow));
}

/** Six or seven lines next to each other from the edge of one room to the next. */
void MainScreen::drawConnection(int x, int y, int dx, int dy, int lengthX, int lengthY) {
	const Layout::MapSizes &m = _layout.map;
	x -= dx < 0 ? 1 : 0;
	y -= dy < 0 ? 1 : 0;
	lengthX -= lengthX > 0 ? 1 : 0;
	lengthY -= lengthY > 0 ? 1 : 0;
	if (dx && dy) {
		int x1 = x + m.diagonalX * dx, y1 = y + m.diagonalY * dy;
		int x2 = x1 + m.diagonalLength * dx + m.cellX * lengthX * dx, y2 = y1 + m.diagonalLength * dy + m.cellY * lengthY * dy;
		mapLine(x1, y1, x2, y2, dy < 0 ? Screen::kLight : Screen::kDark);
		x1 += dx;
		y2 -= dy;
		mapLine(x1, y1, x2, y2, Screen::kPlain);
		x1 += dx;
		y2 -= dy;
		mapLine(x1, y1, x2, y2, Screen::kPlain);
		y2 -= dy;
		y1 -= dy;
		mapLine(x1, y1, x2, y2, Screen::kPlain);
		y1 -= dy;
		x2 += dx;
		mapLine(x1, y1, x2, y2, Screen::kPlain);
		y1 -= dy;
		x2 += dx;
		mapLine(x1, y1, x2, y2, dy < 0 ? Screen::kDark : Screen::kLight);
	} else {
		const int last = dx ? m.lastX : m.lastY;
		for (int i = -3; i <= last; i++) {
			const int color = i == -3 ? Screen::kLight : i == last ? Screen::kDark : Screen::kPlain;
			if (dx)
				mapLine(x + m.startX * dx, y + i, x + m.endX * dx + m.cellX * lengthX * dx, y + i, color);
			else
				mapLine(x + i, y + m.startY * dy, x + i, y + m.endY * dy + m.cellY * lengthY * dy, color);
		}
	}
}

/** The direction from the middle of the map; near it up and down. */
int MainScreen::clickMap(int px, int py) {
	const Layout::MapSizes &m = _layout.map;
	const int x = px - _layout.mapX, y = (_layout.mapY - py) * m.clickScale / 10;
	if (std::abs(x) <= m.middleX && std::abs(y) <= m.middleY) {
		if (x >= y)
			return _exitUp ? Logic::kUp : 0;
		return _exitDown ? Logic::kDown : 0;
	}
	// the angle in steps: 0 near the horizontal line
	int angle = 0;
	if (x) {
		const int steep = std::abs(y) * 100 / std::abs(x);
		angle = steep < 41 ? 2 : steep < 241 ? 1 : 0;
	}
	if (x >= 0)
		return (y < 0 && angle != 2 ? 4 - angle : angle) + 1;
	if (y < 0)
		return angle + 5;
	return (angle ? 8 - angle : 0) + 1;
}

} // namespace DGate
