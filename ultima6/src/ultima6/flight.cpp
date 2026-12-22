#include "ultima6/flight.h"

#include <algorithm>
#include <cstdlib>

namespace Ultima6 {
namespace Ultima6 {

namespace {

// The shapes that have their own way of flying, the first entry standing for every other one; the direction the tile is drawn pointing, the turn at each frame, the point it turns
// about and the pixels between two frames (Ultima VI ds:2B5C on, Martian Dreams ds:0930 on, Savage Empire ds:25F4 on)
struct Tables {
	int kinds;
	int shape[23], points[23], spin[23], centreX[23], centreY[23], every[23];
};

const Tables U6_TABLES = {
	18,
	{0, 0x223, 0x224, 0x225, 0x230, 0x236, 0x237, 0x188, 0x189, 0x235, 0x18A, 0x18B, 0x18C, 0x18D, 0x17C, 0x17D, 0x17E, 0x17F},
	{64, 16, 0, 16, 0, 0, 0, 32, 32, 0, 32, 32, 32, 32, 0, 0, 0, 0},
	{0, 0, 10, 10, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 10, 10, 10},
	{127, 117, 127, 134, 122, 113, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127},
	{127, 127, 127, 139, 127, 70, 61, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127},
	{6, 3, 2, 2, 4, 4, 4, 2, 2, 3, 2, 2, 2, 2, 2, 2, 2, 2}};

const Tables SE_TABLES = {
	18,
	{0, 0x223, 0x224, 0x225, 0x230, 0x236, 0x237, 0x188, 0x189, 0x235, 0x18A, 0x18B, 0x18C, 0x18D, 0x17C, 0x17D, 0x18D, 0x17F},
	{64, 16, 0, 16, 0, 0, 0, 32, 32, 0, 32, 32, 32, 32, 0, 0, 0, 0},
	{0, 0, 10, 10, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 10, 10, 10},
	{127, 117, 127, 134, 122, 113, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127},
	{127, 127, 127, 139, 127, 70, 61, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127},
	{6, 3, 2, 2, 4, 4, 4, 2, 2, 3, 2, 2, 2, 2, 2, 2, 2, 2}};

const Tables MD_TABLES = {
	23,
	{0, 0x101, 0x104, 0x105, 0x107, 0x103, 0x106, 0x14E, 0x14F, 0x16B, 0x16A, 0x10A, 0x23E, 0x23F, 0x235, 0x230, 0x18A, 0x18E, 0x10B, 0x16F, 0x16C, 0x16D, 0x16E},
	{32, 0, 32, 0, 0, 0, 80, 0, 0, 32, 32, 0, 0, 0, 32, 32, 0, 0, 32, 0, 0, 0, 0},
	{0, 3, 0, 0, 0, 0, 0, 3, 3, 0, 0, 7, 0, 0, 2, 2, 2, 2, 0, 2, 0, 0, 0},
	{127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127},
	{127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127},
	{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}};

// ds:2A63: the direction (0 east, 32 north, 64 west, 96 south) to a square dx (-7..7) and dy (-7..7) away, rows of dy
const uint8_t DIRECTION[15][15] = {
	{48, 46, 45, 43, 40, 38, 35, 32, 29, 26, 24, 21, 19, 18, 16},
	{50, 48, 46, 44, 41, 38, 35, 32, 29, 26, 23, 20, 18, 16, 14},
	{52, 50, 48, 46, 43, 39, 36, 32, 28, 25, 21, 18, 16, 14, 13},
	{53, 52, 50, 48, 45, 41, 37, 32, 27, 23, 19, 16, 14, 12, 11},
	{56, 55, 53, 51, 48, 44, 38, 32, 26, 20, 16, 13, 11, 9, 8},
	{58, 58, 57, 55, 52, 48, 41, 32, 23, 16, 12, 9, 7, 6, 6},
	{61, 61, 60, 59, 58, 55, 48, 32, 16, 9, 6, 5, 4, 3, 3},
	{64, 64, 64, 64, 64, 64, 64, 0, 0, 0, 0, 0, 0, 0, 0},
	{67, 67, 68, 69, 70, 73, 80, 96, 112, 119, 122, 123, 124, 125, 125},
	{70, 70, 71, 73, 76, 80, 87, 96, 105, 112, 116, 119, 121, 122, 122},
	{72, 73, 75, 77, 80, 84, 90, 96, 102, 108, 112, 115, 117, 119, 120},
	{75, 76, 78, 80, 83, 87, 91, 96, 101, 105, 109, 112, 114, 116, 117},
	{77, 78, 80, 82, 85, 89, 92, 96, 100, 103, 107, 110, 112, 114, 115},
	{78, 80, 82, 84, 87, 90, 93, 96, 99, 102, 105, 108, 110, 112, 114},
	{80, 82, 83, 85, 88, 90, 93, 96, 99, 102, 104, 107, 109, 110, 112}};

// U6MCGA.DRV cs:26E4: round(64 sin) of the 128 steps of a turn
const int8_t SINE[128] = {0, 3, 6, 9, 12, 16, 19, 22, 24, 27, 30, 33, 36, 38, 41, 43, 45, 47, 49, 51, 53, 55, 56, 58, 59, 60, 61, 62, 63, 63, 64, 64,
						  64, 64, 64, 63, 63, 62, 61, 60, 59, 58, 56, 55, 53, 51, 49, 47, 45, 43, 41, 38, 36, 33, 30, 27, 24, 22, 19, 16, 12, 9, 6, 3,
						  0, -3, -6, -9, -12, -16, -19, -22, -24, -27, -30, -33, -36, -38, -41, -43, -45, -47, -49, -51, -53, -55, -56, -58, -59, -60, -61, -62, -63, -63, -64, -64,
						  -64, -64, -64, -63, -63, -62, -61, -60, -59, -58, -56, -55, -53, -51, -49, -47, -45, -43, -41, -38, -36, -33, -30, -27, -24, -22, -19, -16, -12, -9, -6, -3};

struct State {
	int length = 0; // pixels of the longer way; cut to where it was stopped
	int x = 0, y = 0, err = 0;
	int stepX[2] = {0, 0}, stepY[2] = {0, 0}, add[2] = {0, 0};
	int lastX = 0, lastY = 0;
	size_t next = 0; // the square of Missile::squares to enter next
	int angle = 0, drawnX = 0, drawnY = 0;
	bool seen = false;
};

} // namespace

void turnTile(const uint8_t *src, int angle, int cx, int cy, uint8_t *dst) {
	const int sine = SINE[angle & 0x7F], cosine = SINE[(angle + 0x20) & 0x7F];
	for (int v = -15; v < 16; v += 2)
		for (int u = -15; u < 16; u += 2) {
			const uint16_t fx = (uint16_t)(u * cosine - v * sine + cx * 8), fy = (uint16_t)(u * sine + v * cosine + cy * 8);
			const int col = (uint16_t)(fx << 1) >> 8, row = (uint16_t)(fy << 1) >> 8;
			*dst++ = (col | row) & 0xF0 ? 0xFF : src[row * 16 + col];
		}
}

std::vector<MissileFrame> missileFlight(int tile, int flags, int fromX, int fromY, const std::vector<Missile> &missiles, int viewX, int viewY, FlightGame game) {
	std::vector<MissileFrame> frames;
	const Tables &t = game == FLIGHT_MD ? MD_TABLES : game == FLIGHT_SE ? SE_TABLES : U6_TABLES;
	int kind = 0;
	for (int i = 0; i < t.kinds; ++i)
		if (t.shape[i] == tile) {
			kind = i;
			break;
		}
	const int every = (flags & FLIGHT_BURST) ? 6 : t.every[kind];
	std::vector<State> state(missiles.size());
	int longest = 0;
	for (size_t j = 0; j < missiles.size(); ++j) {
		State &s = state[j];
		const int dx = missiles[j].toX - fromX, dy = missiles[j].toY - fromY;
		int major = std::abs(dx) * 16, minor = std::abs(dy) * 16;
		const int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
		s.stepX[0] = sx;
		s.stepX[1] = sx;
		s.stepY[1] = sy;
		if (major < minor) {
			std::swap(major, minor);
			s.stepX[0] = 0;
			s.stepY[0] = sy;
		}
		s.length = major;
		s.err = 2 * minor - major;
		s.add[0] = 2 * minor;
		s.add[1] = 2 * (minor - major);
		s.x = fromX * 16 + 8;
		s.y = fromY * 16 + 8;
		s.lastX = fromX;
		s.lastY = fromY;
		const int row = std::max(-7, std::min(7, dy)) + 7, column = std::max(-7, std::min(7, dx)) + 7;
		s.angle = DIRECTION[row][column] - t.points[kind];
		longest = std::max(longest, major);
	}
	std::vector<MissileSprite> trail;
	const int web = flags & FLIGHT_STAYS;
	for (int step = 0; step < longest; ++step) {
		bool drawn = false;
		MissileFrame frame;
		for (size_t j = 0; j < state.size(); ++j) {
			State &s = state[j];
			if (s.length <= step)
				continue;
			const int which = s.err >= 0 ? 1 : 0;
			s.err += s.add[which];
			s.x += s.stepX[which];
			s.y += s.stepY[which];
			if (tile && every && step % every == 0) {
				const int x = s.x - (viewX - 5) * 16, y = s.y - (viewY - 5) * 16;
				if (x >= 8 && x < 0xA8 && y >= 8 && y < 0xA8) {
					if (!drawn && j == 0 && game == FLIGHT_U6) {
						frame.sound = (flags & FLIGHT_BANG) ? 16 : 5;
						frame.param = (flags & FLIGHT_BANG) || !(flags & FLIGHT_RETURN) ? step : longest - step;
					}
					drawn = true;
					if (flags & FLIGHT_BURST)
						trail.push_back({tile, s.angle, t.centreX[kind], t.centreY[kind], x, y});
					s.drawnX = x;
					s.drawnY = y;
					s.seen = true;
				}
				if (!(flags & (FLIGHT_BURST | FLIGHT_STAYS))) // (only these are turned again as they go)
					s.angle += t.spin[kind];
			}
			const int cx = s.x >> 4, cy = s.y >> 4;
			if (cx != s.lastX || cy != s.lastY) {
				const std::vector<std::pair<int, int>> &way = missiles[j].squares;
				if (s.next < way.size() && way[s.next].first == cx && way[s.next].second == cy) {
					++s.next;
					s.lastX = cx;
					s.lastY = cy;
				} else {
					s.length = step;
					break; // (37CBD 38636: the missiles after the one stopped wait for the next pixel)
				}
			}
		}
		if (!drawn)
			continue;
		if (flags & FLIGHT_BURST)
			frame.sprites = trail;
		else
			for (const State &s : state)
				if (s.seen && (web || s.length > step))
					// (a web's strands are all one picture, the middle tile not turned)
					frame.sprites.push_back(web ? MissileSprite{tile, 0, 0x7F, 0x7F, s.drawnX, s.drawnY} : MissileSprite{tile, s.angle, t.centreX[kind], t.centreY[kind], s.drawnX, s.drawnY});
		frames.push_back(std::move(frame));
	}
	return frames;
}

} // namespace Ultima6
} // namespace Ultima6
