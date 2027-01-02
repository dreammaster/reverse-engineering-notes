#include "hoboken/gamestate.h"

#include "hoboken/tables/image.inc"
#include "hoboken/tables/layout.inc"

namespace Hoboken {

static const size_t kHeaderSize = 32;
static const size_t kMinTail = 8;

static const int kRegionCount = (int)(sizeof(kSaveRegions) / sizeof(kSaveRegions[0]));
static const uint32 kObjectTable = 0xA5CC6;      // holds the segment of {type, far pointer to the record} by object id, from +0xEE
static const uint32 kObjectCountSegment = 0xA5CC4, kObjectCountWord = 0x9E666 - 0x9E420, kDataSegment = 0x9E42;

static size_t regionBytes() {
	size_t n = 0;
	for (int i = 0; i < kRegionCount; i++)
		n += kSaveRegions[i][1];
	return n;
}

GameState::GameState() : _memory(kMemorySize, 0), _header(kHeaderSize, 0), _tail(kMinTail, 0) {
	size_t n = 0;
	_recordOffset.push_back(0);
	for (int id = 1; id <= kObjectCount; id++) {
		_recordOffset.push_back((uint32)n);
		n += recordSize(id);
	}
	_recordBytes = n;
	placeObjects();
}

// the table the original finds its records through
void GameState::placeObjects() {
	if (!getWord(kObjectTable))
		setWord(kObjectTable, 0xB000);
	if (!getWord(kObjectCountSegment))
		setWord(kObjectCountSegment, kDataSegment);
	setWord(getWord(kObjectCountSegment) * 16 + kObjectCountWord, kObjectCount);
	uint32 table = getWord(kObjectTable) * 16 + 0xEE;
	for (int id = 1; id <= kObjectCount; id++) {
		uint32 entry = table + 6 * id, record = recordAddress(id);
		at(entry) = kObjectType[id];
		setWord(entry + 2, (uint16)(record & 15));
		setWord(entry + 4, (uint16)(record >> 4));
	}
}

bool GameState::loadProgram(const Common::Bytes &exe) {
	for (size_t i = 0; i < sizeof(kImageRanges) / sizeof(kImageRanges[0]); i++) {
		const unsigned long *r = kImageRanges[i];
		if (r[2] >= exe.size())
			return false;
		// the file may end inside the last range: the rest of it starts as zeros
		for (size_t n = 0; n < r[1] && r[2] + n < exe.size(); n++)
			at((uint32)(r[0] + n)) = exe[r[2] + n];
	}
	for (size_t i = 0; i < sizeof(kImageFixups) / sizeof(kImageFixups[0]); i++)
		setWord(kImageFixups[i][0], (uint16)kImageFixups[i][1]);
	placeObjects();
	return true;
}

size_t GameState::recordSize(int id) const {
	return id > 0 && id <= kObjectCount ? kTypeTable[kObjectType[id] - 1][1] : 0;
}

bool GameState::load(const Common::Bytes &data) {
	if (data.size() < kHeaderSize + _recordBytes + regionBytes() + kMinTail)
		return false;
	Common::Bytes::const_iterator p = data.begin();
	_header.assign(p, p + kHeaderSize);
	p += kHeaderSize;
	for (size_t i = 0; i < _recordBytes; i++)
		at((uint32)(kRecordBase + i)) = *p++;
	for (int i = 0; i < kRegionCount; i++)
		for (size_t n = 0; n < kSaveRegions[i][1]; n++)
			at((uint32)(kSaveRegions[i][0] + n)) = *p++;
	_tail.assign(p, data.end());
	return true;
}

void GameState::save(Common::Bytes &out) const {
	out = _header;
	for (size_t i = 0; i < _recordBytes; i++)
		out.push_back(at((uint32)(kRecordBase + i)));
	for (int i = 0; i < kRegionCount; i++)
		for (size_t n = 0; n < kSaveRegions[i][1]; n++)
			out.push_back(at((uint32)(kSaveRegions[i][0] + n)));
	out.insert(out.end(), _tail.begin(), _tail.end());
}

const byte *GameState::record(int id) const {
	return id > 0 && id <= kObjectCount ? &_memory[recordAddress(id)] : nullptr;
}

byte *GameState::record(int id) {
	return id > 0 && id <= kObjectCount ? &_memory[recordAddress(id)] : nullptr;
}

void GameState::setWord(uint32 address, uint16 value) {
	setByte(address, (byte)value);
	setByte(address + 1, (byte)(value >> 8));
}

} // namespace Hoboken
