#include "early/vocab.h"

#include "common/stream.h"

namespace Early {

bool VocabFile::load(const Common::Bytes &data) {
	_entries.clear();
	Common::ReadStream s(data);
	unsigned treeWords = s.readUint16LE();
	std::vector<int16> tree;
	for (unsigned i = 0; i < treeWords; i++)
		tree.push_back(s.readSint16LE());
	unsigned streamBytes = s.readUint16LE();
	size_t streamPos = s.pos();
	if (s.err() || treeWords < 2 || streamPos + streamBytes > data.size())
		return false;

	// Huffman decode (same walk as huffman_decompress: root is the last node pair, LSB first, negative value = leaf -(symbol + 1))
	std::vector<byte> pool;
	size_t root = tree.size() - 2, node = root;
	for (size_t bit = 0; bit < (size_t)streamBytes * 8; bit++) {
		int v = (data[streamPos + (bit >> 3)] >> (bit & 7)) & 1;
		size_t at = node | (size_t)v;
		if (at >= tree.size())
			return false;
		int t = tree[at];
		if (t < 0) {
			pool.push_back((byte)(-t - 1));
			node = root;
		} else {
			node = (size_t)t;
		}
	}
	s.seek(streamPos + streamBytes);

	unsigned count = s.readUint16LE();
	if (s.err())
		return false;
	_entries.resize(count);
	for (unsigned i = 0; i < count; i++) {
		unsigned off = s.readUint16LE();
		VocabEntry &e = _entries[i];
		e.flags = s.readByte();
		s.readByte();
		e.altVocabId = (uint16)i;
		e.logicNum = 0;
		if (off >= pool.size())
			return false;
		size_t end = off;
		while (end < pool.size() && pool[end])
			end++;
		e.text.assign((const char *)&pool[off], end - off);
	}
	unsigned count2 = s.readUint16LE();
	for (unsigned i = 0; i < count2 && !s.err(); i++) {
		unsigned canonical = s.readUint16LE();
		unsigned links = s.readByte();
		s.readByte();
		for (unsigned k = 0; k < links; k++) {
			unsigned id = s.readUint16LE();
			unsigned logic = s.readByte();
			s.readByte();
			if (id >= _entries.size())
				return false;
			_entries[id].altVocabId = (uint16)canonical;
			_entries[id].logicNum = (uint16)logic;
		}
	}
	return !s.err();
}

int VocabFile::find(const std::string &word) const {
	for (size_t i = 0; i < _entries.size(); i++)
		if (_entries[i].text == word)
			return (int)i;
	return -1;
}

} // namespace Early
