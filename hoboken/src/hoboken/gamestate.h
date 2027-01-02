/* The state of a game: the object records and the saved variables of the original, in the format of its save files.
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

	/** The record of an object, or nullptr for an id that does not exist. */
	byte *record(int id);
	const byte *record(int id) const;
	size_t recordSize(int id) const;

	/** A saved variable by its address in the database; 0 / ignored for an address that is not saved. */
	byte getByte(uint32 address) const;
	void setByte(uint32 address, byte value);
	uint16 getWord(uint32 address) const { return (uint16)(getByte(address) | (getByte(address + 1) << 8)); }
	void setWord(uint32 address, uint16 value);

private:
	/** Index into _regions of a variable's byte, or -1. */
	int locate(uint32 address) const;

	Common::Bytes _header, _records, _regions, _tail;
	std::vector<uint32> _recordOffset;   // by id
};

} // namespace Hoboken

#endif
