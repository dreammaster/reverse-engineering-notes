/* The complete mutable state of the game and its savegame/undo format.
 *
 *   [0x20 bytes header: the save title] [the object record prefixes: 33/41/48/24/49 bytes for types 1-5, objects 1..744]
 *   [the 92 registered regions, 9,512 bytes] [4 bytes at 0xADDEC] [0x30 bytes at 0xCCBB8]   = 32,668 bytes
 * Older builds (the shipped HELP.DAT) omit the regions 89 and 90 (-8 bytes); load() accepts both sizes and keeps the initial value for what is missing.
 * The regions are the original's saved data-segment variables, kept as raw bytes addressed by their original address until the logic names them.
 */
#ifndef SHANNARA_GAMESTATE_H
#define SHANNARA_GAMESTATE_H

#include "common/types.h"
#include "shannara/tables/tables.h"

namespace Shannara {

enum ObjectType { kRoom = 1, kItem = 2, kContainer = 3, kProp = 4, kCharacter = 5 };

struct ObjectRecord {
	int id;                // 1-based
	int type;              // 1..5
	Common::Bytes raw;     // 36/44/48/24/52 bytes for types 1-5

	ObjectRecord() : id(0), type(0) {}
	static size_t recordSize(int type) { static const size_t sz[6] = {0, 36, 44, 48, 24, 52}; return sz[type]; }
	static size_t savedSize(int type) { static const size_t sz[6] = {0, 33, 41, 48, 24, 49}; return sz[type]; }
	uint16 u16(size_t o) const { return (uint16)(raw[o] | (raw[o + 1] << 8)); }
	uint32 u32(size_t o) const { return u16(o) | ((uint32)u16(o + 2) << 16); }
	void setU16(size_t o, uint16 v) { raw[o] = (byte)(v & 0xFF); raw[o + 1] = (byte)(v >> 8); }
	uint32 nameOffset() const { return u32(0); }     // 1-based offset into the OBJECT.DAT pool, 0 = none
	uint32 descOffset() const { return u32(4); }
	/** 1-based index into the compiled handlers (0 = none). */
	uint32 handlerIndex() const { static const int off[6] = {0, 0x10, 0x25, 0x2C, 0x14, 0x2D}; return u32(off[type]); }
};

class GameState {
public:
	static const size_t kHeaderSize = 0x20;
	static const uint32 kFullSize = 32668, kLegacySize = 32660;

	GameState();
	/** The power-on state (from the generated tables). */
	void reset();
	/** False unless the size is kFullSize or kLegacySize. */
	bool load(const Common::Bytes &file);
	Common::Bytes save(bool legacy = false) const;

	byte header[kHeaderSize];
	std::vector<ObjectRecord> objects;
	std::vector<Common::Bytes> regions;
	Common::Bytes tailA, tailB;

	/** The byte at an address of the original's data segment inside a saved region (nullptr if it is not saved). */
	byte *at(uint32 addr);
	const byte *at(uint32 addr) const { return const_cast<GameState *>(this)->at(addr); }
	/** The high word of _current_room: the room the player is in. */
	int currentRoom() const;
	uint32 score() const;
	bool flag(int n) const;              // 1-based bit of the 800 game flags
	void setFlag(int n, bool v);
};

} // namespace Shannara

#endif
