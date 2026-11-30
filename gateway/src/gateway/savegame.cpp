#include "gateway/savegame.h"

namespace Gateway {

#include "gateway/tables/save_tables_gw1.inc"
#include "gateway/tables/save_tables_gw2.inc"

const SaveLayout kGatewayLayout = {"Gateway", kGatewayFields, ARRAYSIZE(kGatewayFields), kGatewayEntities, ARRAYSIZE(kGatewayEntities), 2};
const SaveLayout kGateway2Layout = {"Gateway II", kGateway2Fields, ARRAYSIZE(kGateway2Fields), kGateway2Entities, ARRAYSIZE(kGateway2Entities), 10};

static size_t entityBytes(const EntitySave &e) {
	return e.sectionCount ? e.bytes : 0;
}

size_t SaveGame::fixedSize() const {
	size_t n = kHeaderSize + _layout->extraBytes;
	for (int i = 0; i < _layout->numEntities; i++)
		n += entityBytes(_layout->entities[i]);
	for (int i = 0; i < _layout->numFields; i++)
		n += _layout->fields[i].size;
	return n;
}

bool SaveGame::parse(const Common::Bytes &file) {
	size_t fixed = fixedSize();
	if (file.size() < fixed || (file.size() - fixed) % 4)
		return false;
	memcpy(header, &file[0], kHeaderSize);
	size_t pos = kHeaderSize;
	entities.assign(_layout->numEntities, Common::Bytes());
	for (int i = 0; i < _layout->numEntities; i++) {
		size_t n = entityBytes(_layout->entities[i]);
		entities[i].assign(file.begin() + pos, file.begin() + pos + n);
		pos += n;
	}
	fields.assign(_layout->numFields, Common::Bytes());
	for (int i = 0; i < _layout->numFields; i++) {
		size_t n = _layout->fields[i].size;
		fields[i].assign(file.begin() + pos, file.begin() + pos + n);
		pos += n;
	}
	extra.assign(file.begin() + pos, file.begin() + pos + _layout->extraBytes);
	pos += _layout->extraBytes;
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
	out.insert(out.end(), extra.begin(), extra.end());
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
