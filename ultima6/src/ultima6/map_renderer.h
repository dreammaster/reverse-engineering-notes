#ifndef ULTIMA6_ULTIMA6_MAP_RENDERER_H
#define ULTIMA6_ULTIMA6_MAP_RENDERER_H

#include "engine/framebuffer.h"
#include "ultima6/flight.h"
#include "ultima6/view.h"
#include "ultima6/world.h"

namespace Ultima6 {
namespace Ultima6 {

/**
 * Draws the map view the way GAME.EXE's redraw_screen (sub_1297E) composes it: an 11 x 11 grid of
 * 16 x 16 cells (a 176 x 176 buffer) around the party, terrain first and then the objects of each cell
 * from the bottom of the pile up, copied to the screen as the 160 x 160 pixel region (8,8)-(167,167)
 * of the buffer (so half a cell of each outer ring shows). Tiles of objects flagged double width or
 * double height in TILEFLAG's second block (bits 0x80 and 0x40) are completed with the tiles before them.
 *
 * Not done yet: tile animation, darkness and line of sight, and the effects tints.
 */
class MapRenderer {
public:
	enum { CELLS = 11, CELL_SIZE = 16, BUFFER_SIZE = CELLS * CELL_SIZE, SCREEN_X = 8, SCREEN_Y = 8, VIEW_SIZE = 160 };

	explicit MapRenderer(const World &world) : _world(world) {
		_buffer.assign(BUFFER_SIZE * BUFFER_SIZE, 0);
	}

	/**
	 * The frame counter (word_3DB88 of sub_12023, which counts the redraws): the tiles of ANIMDATA show the frame (counter & mask) >> shift after their first frame; a tile whose
	 * entry is switched off shows its first frame. Ultima VI's bell, the 0x120 and the 0x125 only move when something makes them (sub_11FF9), which is not done: they stand still.
	 */
	bool bellSwings = false; // Ultima VI: the bell 0xEC moves while it is rung
	void setFrame(unsigned counter) {
		_frame = counter;
	}

	/** Draws the view centred on tile (x, y, z) onto the screen. */
	void draw(Framebuffer &screen, int x, int y, int z, const uint8_t *darkness = nullptr);

	/**
	 * The same as the original lays it out (sub_18F86, sub_1CB82): the terrain is what `view` says (black where nothing is seen or lit), things stand only on squares that are seen
	 * and lit (with infravision on the dark ones too, if they are warm: tile flags3 bit 0x01), a wall that has an unseen square east or south of it does not show what is on it, and a
	 * square lit 1 to 3 is shaded by the overlay tile 0x1BC + the light.
	 */
	void draw(Framebuffer &screen, int x, int y, int z, const ViewGrid &view, bool infravision);

	/** Missiles in flight over Ultima VI's map, under what stands above (sub_37BBB) and the dark. */
	std::vector<MissileSprite> missiles;
	/** Things that are not drawn (a party that has gone into a moongate). */
	std::vector<int> hidden;
	/** The flash of one thing (sub_37940): the outline of its tile in `colour` on cell (col, row) of Ultima VI's view, `shown` eighths of it (the driver's dissolve, entry 0x48). */
	struct Sparkle {
		int col = 0, row = 0, tile = 0, colour = 0, shown = 0;
	} sparkle;

	/** Martian Dreams' turn of the world in eighths of a turn (word_4115E): the quarter turns 2, 4 and 6 turn the cells of the view round the middle. */
	void setTurn(int turn) {
		_turn = turn;
	}

	/** The time of day (byte_4049D hour, byte_4049C minute) for the hands of Ultima VI's clock tile (sub_128E1) and Martian Dreams' pocketwatch. */
	/** The member in control: in Martian Dreams what is seen of invisible things goes by their psychic numbers (byte_4112A). */
	void setViewer(int actor) {
		_viewer = actor;
	}
	void setClock(int hour, int minute) {
		_hour = hour;
		_minute = minute;
	}

private:
	void drawTile(int tile, int px, int py, int halo = 0);
	void drawObject(const World::Obj &o, int cellX, int cellY);
	void drawWord(int tileWord, int px, int py);
	void drawClockHands(int px, int py);
public:
	/** The tile the driver shows in place of `tile` (the animated ones, `buildRemap`) at the frame the map was drawn last. */
	int shownTile(int tile) const {
		return tile >= 0 && tile < TileSet::COUNT ? _remap[tile] : tile;
	}

private:
	void drawU6View(const ViewGrid &view, int left, int top, int z, int mask, bool infravision);

	void buildRemap();
public:
	/** One more tile the driver shows in place of another, kept until it is changed (Savage Empire's compass needle, entry 0x4B of the driver called by sub_135C0); -1 for none. */
	void setExtraRemap(int tile, int shown) {
		_extraTile = tile;
		_extraShown = shown;
	}

private:
	int _extraTile = -1, _extraShown = -1;
	void composite(Framebuffer &screen, int x, int y, int z, const ViewGrid *view, bool infravision, const uint8_t *darkness);

	const World &_world;
	std::vector<uint8_t> _buffer;
	unsigned _frame = 0;
	int _turn = 0;
	int _hour = 0, _minute = 0;
	int _viewer = 1;
	uint32_t _flicker = 1; // (Savage Empire picks the outline of three kinds of people at random at every drawing)
	uint16_t _remap[TileSet::COUNT];
};

} // namespace Ultima6
} // namespace Ultima6

#endif
