/* Gateway savegame files (GATE001.SAV ...): the layout written by the original's synchronize_save (0x62C8A) and the undo snapshot.
 *
 *   34 bytes   header: the description typed by the player, space padded, NUL terminated
 *   734 x      per-entity data: one record of EntitySave::bytes bytes each (the first section of the entity's data in its data segment)
 *   261 x      SaveField blobs: the globals listed in kSaveFields (turn count, clock, score, flags ...), each of its table size
 *   2 bytes    word at DS:38D4
 *   N x 4      the event queue (N = the value of the queue-count global, which is a SaveField itself; here derived from the file size)
 *
 * The tables are generated from the original (tools/gen_save_tables.py). SaveGame only slices the bytes; interpreting them is the engine's job.
 */
#ifndef GATEWAY_SAVEGAME_H
#define GATEWAY_SAVEGAME_H

#include "common/types.h"

namespace Gateway {

struct SaveField {
	uint16 segment, offset, size;
	const char *name;
};

struct EntitySave {
	uint8 sectionCount;
	uint16 segment, offset;
	uint8 bytes;
};

enum {
	kHeaderSize = 0x22,
	kNumSaveFields = 261,
	kNumEntities = 734
};

extern const SaveField *const saveFields;
extern const EntitySave *const entitySaves;

class SaveGame {
public:
	SaveGame() : extraWord(0) { memset(header, 0, sizeof header); }

	/** Splits a savegame file into its parts; false if the size does not match the tables. */
	bool parse(const Common::Bytes &file);
	/** The inverse of parse(). */
	Common::Bytes serialize() const;
	/** Size in bytes of everything except the queue. */
	static size_t fixedSize();

	/** The description as text (up to the NUL, trailing spaces removed). */
	std::string description() const;
	void setDescription(const std::string &text);

	byte header[kHeaderSize];
	std::vector<Common::Bytes> entities;   // kNumEntities records
	std::vector<Common::Bytes> fields;     // kNumSaveFields blobs
	uint16 extraWord;
	std::vector<uint32> queue;
};

} // namespace Gateway

#endif
