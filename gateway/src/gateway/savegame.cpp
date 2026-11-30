#include "gateway/savegame.h"

namespace Gateway {

#include "gateway/tables/save_tables.inc"

const SaveField *const saveFields = kSaveFields;
const EntitySave *const entitySaves = kEntitySaves;

size_t SaveGame::fixedSize() {
	size_t n = kHeaderSize + 2;
	for (int i = 0; i < kNumEntities; i++)
		n += kEntitySaves[i].sectionCount ? kEntitySaves[i].bytes : 0;
	for (int i = 0; i < kNumSaveFields; i++)
		n += kSaveFields[i].size;
	return n;
}

bool SaveGame::parse(const Common::Bytes &file) {
	size_t fixed = fixedSize();
	if (file.size() < fixed || (file.size() - fixed) % 4)
		return false;
	size_t pos = 0;
	memcpy(header, &file[0], kHeaderSize);
	pos = kHeaderSize;
	entities.assign(kNumEntities, Common::Bytes());
	for (int i = 0; i < kNumEntities; i++) {
		size_t n = kEntitySaves[i].sectionCount ? kEntitySaves[i].bytes : 0;
		entities[i].assign(file.begin() + pos, file.begin() + pos + n);
		pos += n;
	}
	fields.assign(kNumSaveFields, Common::Bytes());
	for (int i = 0; i < kNumSaveFields; i++) {
		size_t n = kSaveFields[i].size;
		fields[i].assign(file.begin() + pos, file.begin() + pos + n);
		pos += n;
	}
	extraWord = (uint16)(file[pos] | (file[pos + 1] << 8));
	pos += 2;
	queue.clear();
	while (pos < file.size()) {
		queue.push_back((uint32)file[pos] | ((uint32)file[pos + 1] << 8) | ((uint32)file[pos + 2] << 16) | ((uint32)file[pos + 3] << 24));
		pos += 4;
	}
	return true;
}

Common::Bytes SaveGame::serialize() const {
	Common::Bytes out(header, header + kHeaderSize);
	for (size_t i = 0; i < entities.size(); i++)
		out.insert(out.end(), entities[i].begin(), entities[i].end());
	for (size_t i = 0; i < fields.size(); i++)
		out.insert(out.end(), fields[i].begin(), fields[i].end());
	out.push_back((byte)(extraWord & 0xFF));
	out.push_back((byte)(extraWord >> 8));
	for (size_t i = 0; i < queue.size(); i++)
		for (int b = 0; b < 4; b++)
			out.push_back((byte)(queue[i] >> (8 * b)));
	return out;
}

std::string SaveGame::description() const {
	std::string s;
	for (int i = 0; i < kHeaderSize && header[i]; i++)
		s.push_back((char)header[i]);
	while (!s.empty() && s[s.size() - 1] == ' ')
		s.erase(s.size() - 1);
	return s;
}

void SaveGame::setDescription(const std::string &text) {
	memset(header, ' ', kHeaderSize);
	for (int i = 0; i < kHeaderSize - 1 && i < (int)text.size(); i++)
		header[i] = (byte)text[i];
	header[kHeaderSize - 1] = 0;
}

} // namespace Gateway
