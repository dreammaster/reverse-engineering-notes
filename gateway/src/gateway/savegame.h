/* Savegame files of the Early engine games (Gateway: GATE001.SAV, Gateway II: HOME_001.SAV): the layout written by the original's
 * synchronize_save (Gateway 0x62C8A) and also used for the undo snapshot.
 *
 *   34 bytes      header: the description typed by the player, space padded, NUL terminated
 *   E records     per-entity data: one record of EntitySave::bytes bytes each (Gateway E = 734, Gateway II E = 521)
 *   F blobs       the globals listed in the SaveField table (turn count, clock, score, flags ...), each of its table size (261 / 295)
 *   extra bytes   fixed words of the data segment (Gateway: 2 bytes at DS:38D4; Gateway II: 10 bytes, five words)
 *   N x 4         the event queue (N = the queue-count global, derived here from the file size)
 *
 * The tables are generated from the original (tools/gen_save_tables.py). SaveGame only slices the bytes; interpreting them is the engine's job.
 * The mechanism is the same in both games (table driven); only the tables and the extra words differ, hence the SaveLayout.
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

enum { kHeaderSize = 0x22 };

struct SaveLayout {
	const char *game;
	const SaveField *fields;
	int numFields;
	const EntitySave *entities;
	int numEntities;
	int extraBytes;
};

extern const SaveLayout kGatewayLayout;
extern const SaveLayout kGateway2Layout;

class SaveGame {
public:
	explicit SaveGame(const SaveLayout &layout) : _layout(&layout) { memset(header, 0, sizeof header); }

	const SaveLayout &layout() const { return *_layout; }

	/** Splits a savegame file into its parts; false if the size does not match the layout. */
	bool parse(const Common::Bytes &file);
	/** The inverse of parse(). */
	Common::Bytes serialize() const;
	/** Size in bytes of everything except the queue. */
	size_t fixedSize() const;

	/** The description as text (up to the NUL, trailing spaces removed). */
	std::string description() const;
	void setDescription(const std::string &text);

	byte header[kHeaderSize];
	std::vector<Common::Bytes> entities;
	std::vector<Common::Bytes> fields;
	Common::Bytes extra;
	std::vector<uint32> queue;

private:
	const SaveLayout *_layout;
};

} // namespace Gateway

#endif
