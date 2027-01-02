/* The memory of a game and its state.
 *
 * The memory is the original program's as the analysis database has it (so that the translated logic can read tables and variables where the original
 * does), built from the user's SLH.EXE, with the object records at kRecordBase. The state is the part of it that the original saves.
 *
 * A saved state is {32 byte header; every object record, in id order; the saved memory regions, in the order of the original's table; a tail of at least 8 bytes
 * (four words and the scheduled events)}. RESTART.DAT is such a file holding the state of a new game. The tail is kept as it is: its fields are not decoded yet.
 * Variables are addressed as in the analysis database (reversing/analysis/variables.tsv) until they are named.
 */
#ifndef HOBOKEN_GAMESTATE_H
#define HOBOKEN_GAMESTATE_H

#include "common/types.h"

namespace Hoboken {

class GameState {
public:
	GameState();

	/** Loads a saved state or RESTART.DAT; false (and unchanged) if it is too short. */
	bool load(const Common::Bytes &data);
	void save(Common::Bytes &out) const;

	/** Fills the memory from SLH.EXE: initial variables, constant tables and strings. Without it they are all zero. */
	bool loadProgram(const Common::Bytes &exe);

	/** Any address of the memory, and the byte there. */
	byte &at(uint32 address) { return _memory[address & (kMemorySize - 1)]; }
	byte at(uint32 address) const { return _memory[address & (kMemorySize - 1)]; }

	/** Where an object's record is, as the segment:offset the original would hold. */
	uint32 recordAddress(int id) const { return kRecordBase + _recordOffset[id]; }

	static const uint32 kMemorySize = 0x100000, kRecordBase = 0xC0000;

	/** The record of an object, or nullptr for an id that does not exist. */
	byte *record(int id);
	const byte *record(int id) const;
	size_t recordSize(int id) const;

	/** A variable by its address in the database. */
	byte getByte(uint32 address) const { return at(address); }
	void setByte(uint32 address, byte value) { at(address) = value; }
	uint16 getWord(uint32 address) const { return (uint16)(getByte(address) | (getByte(address + 1) << 8)); }
	void setWord(uint32 address, uint16 value);

private:
	void placeObjects();

	Common::Bytes _memory, _header, _tail;
	size_t _recordBytes;
	std::vector<uint32> _recordOffset;   // by id
};

} // namespace Hoboken

#endif
