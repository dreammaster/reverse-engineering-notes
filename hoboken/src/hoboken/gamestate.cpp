#include "hoboken/gamestate.h"

#include "hoboken/tables/layout.inc"

namespace Hoboken {

static const size_t kHeaderSize = 32;
static const size_t kMinTail = 8;

static size_t regionBytes() {
	size_t n = 0;
	for (size_t i = 0; i < sizeof(kSaveRegions) / sizeof(kSaveRegions[0]); i++)
		n += kSaveRegions[i][1];
	return n;
}

GameState::GameState() : _header(kHeaderSize, 0), _tail(kMinTail, 0) {
	size_t n = 0;
	_recordOffset.push_back(0);
	for (int id = 1; id <= kObjectCount; id++) {
		_recordOffset.push_back((uint32)n);
		n += recordSize(id);
	}
	_records.assign(n, 0);
	_regions.assign(regionBytes(), 0);
}

size_t GameState::recordSize(int id) const {
	return id > 0 && id <= kObjectCount ? kTypeTable[kObjectType[id] - 1][1] : 0;
}

bool GameState::load(const Common::Bytes &data) {
	if (data.size() < kHeaderSize + _records.size() + _regions.size() + kMinTail)
		return false;
	Common::Bytes::const_iterator p = data.begin();
	_header.assign(p, p + kHeaderSize);
	p += kHeaderSize;
	_records.assign(p, p + _records.size());
	p += _records.size();
	_regions.assign(p, p + _regions.size());
	p += _regions.size();
	_tail.assign(p, data.end());
	return true;
}

void GameState::save(Common::Bytes &out) const {
	out = _header;
	out.insert(out.end(), _records.begin(), _records.end());
	out.insert(out.end(), _regions.begin(), _regions.end());
	out.insert(out.end(), _tail.begin(), _tail.end());
}

const byte *GameState::record(int id) const {
	return id > 0 && id <= kObjectCount ? &_records[_recordOffset[id]] : nullptr;
}

byte *GameState::record(int id) {
	return id > 0 && id <= kObjectCount ? &_records[_recordOffset[id]] : nullptr;
}

int GameState::locate(uint32 address) const {
	size_t at = 0;
	for (size_t i = 0; i < sizeof(kSaveRegions) / sizeof(kSaveRegions[0]); i++) {
		if (address >= kSaveRegions[i][0] && address < kSaveRegions[i][0] + kSaveRegions[i][1])
			return (int)(at + (address - kSaveRegions[i][0]));
		at += kSaveRegions[i][1];
	}
	return -1;
}

byte GameState::getByte(uint32 address) const {
	int at = locate(address);
	return at < 0 ? 0 : _regions[at];
}

void GameState::setByte(uint32 address, byte value) {
	int at = locate(address);
	if (at >= 0)
		_regions[at] = value;
}

void GameState::setWord(uint32 address, uint16 value) {
	setByte(address, (byte)value);
	setByte(address + 1, (byte)(value >> 8));
}

} // namespace Hoboken
