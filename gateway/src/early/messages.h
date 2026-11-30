/* Early-generation message files (GATESTR.DAT, HOMESTR.DAT, and presumably the Spellcasting / Timequest / Eric equivalents).
 *
 * Thin adapter over the shared Huffman string decoder (Legend::MessageFile, which lives in the Later-generation code in xanth/src/legend and
 * must not be modified from here): it knows the Early message ids, (section << 10) | index, and which block-size width a game uses.
 */
#ifndef EARLY_MESSAGES_H
#define EARLY_MESSAGES_H

#include "legend/messages.h"

namespace Early {

class Messages {
public:
	/** Gateway: u16 section sizes. Gateway II: u32 section sizes. */
	enum Variant { kGateway, kGateway2 };

	bool load(const Common::Bytes &data, Variant v) { return _file.load(data, v == kGateway2); }
	size_t sectionCount() const { return _file.blockCount(); }
	size_t stringCount(size_t section) const { return _file.stringCount(section); }
	std::string string(size_t section, size_t index) const { return _file.string(section, index); }
	/** Message id as used by the game code. Empty string if it does not exist. */
	std::string string(uint32 id) const { return _file.string((id >> 10) & 0x3F, id & 0x3FF); }
	static uint32 makeId(size_t section, size_t index) { return (uint32)((section << 10) | index); }

private:
	Legend::MessageFile _file;
};

} // namespace Early

#endif
