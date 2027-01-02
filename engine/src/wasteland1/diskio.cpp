#include "wasteland1/diskio.h"
#include "wasteland1/host.h"
#include <stdexcept>
#include <string>

namespace wl {
namespace {

constexpr uint16_t diskState = 0x9168, handle = 0x9174, fileTable = 0x92AA, sectorsRead = 0x92E7, position = 0x92E8,
                   wanted = 0x92EA, remaining = 0x92EC, readCount = 0x92EF, bufferEnd = 0x92F1, buffer = 0x472F;
constexpr uint32_t dsBase = kDsLinear;

void readIntoBuffer(Machine &m, uint16_t count) {   // 119A8
	const uint16_t got = readHostFile(m, dsBase + m.d16(buffer), count > 0x1200 ? 0x1200 : count);
	m.setD16(remaining, uint16_t(m.d16(remaining) - got));
	m.setD16(readCount, got);
}

} // namespace

void openGameFile(Machine &m, uint8_t number, bool retry) {
	m.d8(sectorsRead) = 0;
	m.setD16(readCount, 0);
	m.setD16(position, 0);
	uint16_t index = number;
	if (index < 6 && m.d8(diskState) == 0x40) index += 3;
	const uint16_t name = m.d16(uint16_t(fileTable + index * 8 + 6));
	std::string file;
	for (uint16_t i = 0; i < 80 && m.d8(uint16_t(name + i)); ++i) file += char(m.d8(uint16_t(name + i)));
	if (retry) throw std::runtime_error(file + " does not hold the expected data");
	if (!openHostFile(m, file)) throw std::runtime_error("cannot open " + file);
	m.setD16(handle, uint16_t(m.host->nextHandle++));
}

void seekGameFile(Machine &m, uint32_t distance) {
	m.setD16(position, 0);
	m.setD16(readCount, 0);
	seekHostFile(m, int32_t(distance));
}

void readGameFile(Machine &m, uint16_t to, uint16_t count) { readHostFile(m, dsBase + to, count); }
void writeGameFile(Machine &m, uint16_t from, uint16_t count) {
	// as DOS: a handle that is not the open file writes nothing (the original can destroy ds:9174 with a zero sized block)
	if (m.d16(handle) != uint16_t(m.host->nextHandle - 1)) return;
	writeHostFile(m, dsBase + from, count);
}
void closeGameFile(Machine &m) { closeHostFile(m); }

uint16_t refillReadBuffer(Machine &m, uint16_t at) {
	if (m.d16(readCount) != 0) {
		const uint16_t used = uint16_t(at - m.d16(buffer));
		m.setD16(position, used);
		if (m.d16(readCount) > used) {   // still something in the buffer
			const uint16_t end = uint16_t(m.d16(buffer) + m.d16(readCount));
			m.setD16(bufferEnd, end);
			return uint16_t(m.d16(buffer) + used);
		}
	}
	m.setD16(position, 0);
	m.setD16(readCount, 0);
	if (m.d16(wanted) != 0) readIntoBuffer(m, m.d16(wanted));
	m.setD16(bufferEnd, uint16_t(m.d16(readCount) + m.d16(buffer)));
	return m.d16(buffer);
}

} // namespace wl
