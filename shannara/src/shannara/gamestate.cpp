#include "shannara/gamestate.h"

namespace Shannara {

static const int kLegacySkipA = 89, kLegacySkipB = 90;    // regions missing from old files
static const uint32 kFlagsAddr = 0xCD8AC, kRoomAddr = 0xADE96, kScoreAddr = 0xADEAC;
static const int kFlagCount = 800;

GameState::GameState() {
	memset(header, 0, sizeof(header));
	reset();
}

void GameState::reset() {
	memset(header, 0, sizeof(header));
	objects.clear();
	const byte *p = Tables::kObjectRecords;
	for (int i = 0; i < Tables::kObjectCount; i++) {
		ObjectRecord r;
		r.id = i + 1;
		r.type = Tables::kObjectTypes[i];
		size_t n = ObjectRecord::recordSize(r.type);
		r.raw.assign(p, p + n);
		p += n;
		objects.push_back(r);
	}
	regions.clear();
	const byte *d = Tables::kRegionData;
	for (int i = 0; i < Tables::kRegionCount; i++) {
		regions.push_back(Common::Bytes(d, d + Tables::kRegions[i].size));
		d += Tables::kRegions[i].size;
	}
	tailA.assign(Tables::kTailA, Tables::kTailA + sizeof(Tables::kTailA));
	tailB.assign(Tables::kTailB, Tables::kTailB + sizeof(Tables::kTailB));
}

bool GameState::load(const Common::Bytes &file) {
	if (file.size() != kFullSize && file.size() != kLegacySize)
		return false;
	bool legacy = file.size() == kLegacySize;
	size_t pos = 0;
	memcpy(header, &file[0], kHeaderSize);
	pos += kHeaderSize;
	for (size_t i = 0; i < objects.size(); i++) {
		size_t n = ObjectRecord::savedSize(objects[i].type);
		memcpy(&objects[i].raw[0], &file[pos], n);
		pos += n;
	}
	for (int r = 0; r < Tables::kRegionCount; r++) {
		if (legacy && (r == kLegacySkipA || r == kLegacySkipB))
			continue;
		memcpy(&regions[r][0], &file[pos], regions[r].size());
		pos += regions[r].size();
	}
	memcpy(&tailA[0], &file[pos], tailA.size());
	pos += tailA.size();
	memcpy(&tailB[0], &file[pos], tailB.size());
	pos += tailB.size();
	return pos == file.size();
}

Common::Bytes GameState::save(bool legacy) const {
	Common::Bytes out(header, header + kHeaderSize);
	for (size_t i = 0; i < objects.size(); i++)
		out.insert(out.end(), objects[i].raw.begin(), objects[i].raw.begin() + ObjectRecord::savedSize(objects[i].type));
	for (int r = 0; r < Tables::kRegionCount; r++) {
		if (legacy && (r == kLegacySkipA || r == kLegacySkipB))
			continue;
		out.insert(out.end(), regions[r].begin(), regions[r].end());
	}
	out.insert(out.end(), tailA.begin(), tailA.end());
	out.insert(out.end(), tailB.begin(), tailB.end());
	return out;
}

byte *GameState::at(uint32 addr) {
	for (int i = 0; i < Tables::kRegionCount; i++)
		if (addr >= Tables::kRegions[i].addr && addr < Tables::kRegions[i].addr + Tables::kRegions[i].size)
			return &regions[i][addr - Tables::kRegions[i].addr];
	return nullptr;
}

int GameState::currentRoom() const {
	const byte *p = at(kRoomAddr);
	return p ? p[0] | (p[1] << 8) : 0;
}

uint32 GameState::score() const {
	const byte *p = at(kScoreAddr);
	return p ? p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32)p[3] << 24) : 0;
}

bool GameState::flag(int n) const {
	const byte *p = at(kFlagsAddr);
	if (!p || n < 1 || n > kFlagCount)
		return false;
	return (p[(n - 1) >> 3] >> ((n - 1) & 7)) & 1;
}

void GameState::setFlag(int n, bool v) {
	byte *p = at(kFlagsAddr);
	if (!p || n < 1 || n > kFlagCount)
		return;
	byte m = (byte)(1 << ((n - 1) & 7));
	if (v)
		p[(n - 1) >> 3] |= m;
	else
		p[(n - 1) >> 3] &= (byte)~m;
}

} // namespace Shannara
