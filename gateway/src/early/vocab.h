/* VOCAB.DAT of the Early engine games: the parser's vocabulary (see gateway/docs/file-formats.md).
 *
 *   u16 treeWords; treeWords x s16 Huffman tree; u16 streamBytes; the bit stream (LSB first), which decodes to a pool of NUL terminated words;
 *   u16 count; count x {u16 textOffset, u8 flags, u8 spare}; u16 count; for each word: {u16 canonicalId, u8 linkCount, u8 spare}
 *   followed by linkCount x {u16 wordId, u8 logicNumber, u8 spare}.
 *
 * A link record says: vocabulary entry `wordId` resolves to `canonicalId` (synonyms) and optionally names a logic hook.
 */
#ifndef EARLY_VOCAB_H
#define EARLY_VOCAB_H

#include "common/types.h"

namespace Early {

struct VocabEntry {
	std::string text;
	uint8 flags;
	uint16 altVocabId;    // canonical vocabulary id (initialised to the entry's own id)
	uint16 logicNum;      // logic hook number, 0 if none
};

class VocabFile {
public:
	bool load(const Common::Bytes &data);
	size_t size() const { return _entries.size(); }
	const VocabEntry &entry(size_t i) const { return _entries[i]; }
	/** Index of an entry whose text equals `word` (case-sensitive, the file stores lower case), or -1. */
	int find(const std::string &word) const;

private:
	std::vector<VocabEntry> _entries;
};

} // namespace Early

#endif
