/* The overland map. Its logic is the original's (sub_6A83C and the routines around it, translated with the handlers); here are the library
 * services it calls: the regions of the map window (they scroll with the picture), the sprites it draws, and the events that drive it.
 * The map picture itself is not drawn into a buffer as the original does (sub_68EAC): the interface crops it at the scroll position. */
#include "shannara/game.h"

namespace Shannara {

#ifdef SHANNARA_GEN_HANDLERS
uint32_t sub_6A83C(Game &g, uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t argp = 0);
uint32_t sub_6A0C4(Game &g, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t argp = 0);
#endif

static const uint32_t kEventRecord = 0x7E400000u;      // scratch memory for the record the handler reads

bool Game::onMap() {
	if (inFight)
		return false;
	// the stack of window handlers (word_A7E9C is its top, 3 is the map's)
	const int top = (int16_t)rd16(0xA7E9C);
	return top >= 0 && top < 4 && rd16(0xA7E88 + 2 * (uint32_t)top) == 3;
}

void Game::mapEvent(uint32_t type, uint32_t key) {
#ifdef SHANNARA_GEN_HANDLERS
	if (!onMap())
		return;
	const uint32_t save = sp;
	sp -= 512;
	for (uint32_t i = 0; i < 16; i += 4)
		wr32(kEventRecord + i, 0);
	wr32(kEventRecord, type);
	wr32(kEventRecord + 0xC, key);
	Shannara::sub_6A83C(*this, kEventRecord, 0, 0, sp + 256);
	sp = save;
#else
	(void)type;
	(void)key;
#endif
}

void Game::mapWalk(int dx, int dy) {
#ifdef SHANNARA_GEN_HANDLERS
	if (!onMap())
		return;
	_clockMs += 200;                  // (a step is taken only so often)
	const uint32_t save = sp;
	sp -= 512;
	Shannara::sub_6A0C4(*this, (uint32_t)dy, (uint32_t)dx, 0, sp + 256);
	sp = save;
#else
	(void)dx;
	(void)dy;
#endif
}

void Game::mapKey(int code) {
	_clockMs += 200;
	mapEvent(1, (uint32_t)code);
}

void Game::mapTick() {
	_clockMs += 200;
	mapEvent(0, 0);
}

void Game::mapClick(int x, int y) {
	wr32(0xCC718, (uint32_t)x);
	wr32(0xCC71C, (uint32_t)y);
	mapEvent(4, 0);
}

// What the map's picture needs after a game was loaded: its regions and sprites are built again (as load_game? does with sub_6ACF8 / sub_6AD30).
void Game::mapReload() {
	if (!onMap())
		return;
	wr32(0xD0260, 0);
	wr16(0xC65F8, 1);
	mapEvent(0x40, 0);
}

void Game::countPicRegions() {
	wr32(0xD4AE8, (uint32_t)_picRegions.regions().size());       // _num_regions[1], which the map's loops read
}

uint32_t Game::send_event_code_(uint32_t eax, uint32_t, uint32_t, uint32_t) {
	mapEvent(eax, 0);
	// opening the map's window (event 0x10) is followed by its first redraw (0x40), which lays the map out: a route the game walks by itself is made of
	// the map's regions and is set up straight after (sub_69F8C)
	if (eax == 0x10)
		mapEvent(0x40, 0);
	return 0;
}

uint32_t Game::get_region_xy_(uint32_t, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t) {
	if (edx >= _picRegions.regions().size())
		return 0;
	const Region &r = _picRegions.regions()[edx];
	wr32(ebx, (uint32_t)r.x1);
	wr32(ecx, (uint32_t)r.y1);
	return 1;
}

uint32_t Game::move_region_(uint32_t, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t) {
	_picRegions.moveRegion((int)edx, (int32_t)ebx, (int32_t)ecx);
	return 1;
}

uint32_t Game::get_region_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t s) {
	const std::vector<Region> &list = _picRegions.regions();
	for (size_t i = list.size(); i-- > 0;)
		if (!(list[i].flags & 0x80) && list[i].contains((int32_t)eax, (int32_t)edx)) {
			wr32(ebx, 1);                                  // the window
			wr32(ecx, (uint32_t)i);                        // the region
			wr32(rd32(s), (uint32_t)list[i].type);
			return 1;
		}
	return 0;
}

uint32_t Game::sub_7D7D4(uint32_t edx, uint32_t) {
	return edx < _picRegions.regions().size() ? (uint32_t)_picRegions.regions()[edx].id : 0;
}

uint32_t Game::get_window_xy(uint32_t, uint32_t edx, uint32_t ebx, uint32_t) {
	wr32(edx, 10);
	wr32(ebx, 9);
	return 0;
}

uint32_t Game::sub_79E98(uint32_t, uint32_t edx, uint32_t ebx, uint32_t) {
	wr32(edx, 526);
	wr32(ebx, 292);
	return 0;
}

uint32_t Game::load_palette(uint32_t eax, uint32_t, uint32_t) {
	if (eax >= 0x800 && eax < 0x900) {
		int w = 0, h = 0;
		if (pictureSize && pictureSize(eax, w, h)) {          // (the original leaves the size of the picture it loaded here)
			wr16(0xD443E, (uint32_t)w);
			wr16(0xD4440, (uint32_t)h);
		}
		return 1;
	}
	return eax == 0x24 ? 1 : 0;
}

uint32_t Game::sub_786E8(uint32_t eax, uint32_t) {
	_spriteFile = eax >> 8;
	return 0;
}

uint32_t Game::sub_786F4(uint32_t eax, uint32_t, uint32_t) {
	if (onMap()) {
		MapSprite s = {eax < 0x100 ? (_spriteFile << 8 | eax) : eax, _cbX, _cbY};
		mapSprites.push_back(s);
	}
	return 0;
}

uint32_t Game::gxVirtualDisplay(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) {
	mapSprites.clear();                 // the picture is laid down again, the sprites follow
	return 0;
}

} // namespace Shannara
