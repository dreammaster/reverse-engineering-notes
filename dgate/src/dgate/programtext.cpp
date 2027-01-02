#include "dgate/programtext.h"

namespace DGate {

static uint32 crc32(const Common::Bytes &d) {
	uint32 crc = 0xFFFFFFFF;
	for (size_t i = 0; i < d.size(); i++) {
		crc ^= d[i];
		for (int k = 0; k < 8; k++)
			crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0);
	}
	return ~crc;
}

bool ProgramText::load(const Common::Bytes &exe) {
	_segments.clear();
	const uint32 crc = crc32(exe);
	if (crc != 0xC8C7C958 && crc != 0x7244E83F)
		return false;
	_vga = crc == 0x7244E83F;
	_exe = exe;
	const auto u32 = [this](size_t o) { return o + 4 <= _exe.size() ? _exe[o] | _exe[o + 1] << 8 | _exe[o + 2] << 16 | (uint32)_exe[o + 3] << 24 : 0; };

	// The file is a DOS extender followed by the game, a small MZ program with a linear executable (LE) behind it
	size_t stub = 0, le = 0;
	for (size_t p = 0; p + 0x40 <= _exe.size(); p++) {
		if (_exe[p] != 'M' || _exe[p + 1] != 'Z')
			continue;
		const size_t header = p + u32(p + 0x3C);
		if (header < _exe.size() && u32(header) == 0x454C) {      // "LE", 0, 0
			stub = p;
			le = header;
		}
	}
	if (!le)
		return false;
	const uint32 pageSize = u32(le + 0x28), pages = stub + u32(le + 0x80);
	for (uint32 i = 0; i < u32(le + 0x44); i++) {
		const size_t entry = le + u32(le + 0x40) + 24 * i;        // {size, address, flags, first page, pages, 0}
		Segment s;
		s.address = u32(entry + 4);
		s.size = u32(entry + 16) * pageSize;
		s.offset = pages + (u32(entry + 12) - 1) * pageSize;
		_segments.push_back(s);
	}
	return true;
}

// The VGA version's data is the SVGA version's with two pieces left out, of 4 and of 272 bytes
enum : uint32 { kFirstGap = 0x83818, kSecondGap = 0x83C08, kFirstShift = 4, kSecondShift = 276 };

// Tables that lie among the code, which is not the same: the corners of the clock's signs, the pieces of the pipes, the corners of the board's
// places and of the lenses
static const uint32 kCodeTables[][2] = {{0x55983, 0x557E0}, {0x566E5, 0x56524}, {0x5A9E1, 0x5A7E2}, {0x5B830, 0x5B613}};

uint32 ProgramText::local(uint32 address) const {
	if (!_vga)
		return address;
	for (size_t i = 0; i < ARRAYSIZE(kCodeTables); i++) {
		if (address == kCodeTables[i][0])
			return kCodeTables[i][1];
	}
	if (address < kFirstGap)
		return address;
	return address - (address < kSecondGap ? kFirstShift : kSecondShift);
}

uint32 ProgramText::fromProgram(uint32 address) const {
	if (!_vga || address < kFirstGap - kFirstShift)
		return address;
	return address + (address < kSecondGap - kSecondShift ? kFirstShift : kSecondShift);
}

std::string ProgramText::string(uint32 address) const {
	address = local(address);
	std::string out;
	for (size_t i = 0; i < _segments.size(); i++) {
		const Segment &s = _segments[i];
		if (address < s.address || address >= s.address + s.size)
			continue;
		for (size_t p = s.offset + (address - s.address); p < _exe.size() && _exe[p]; p++)
			out.push_back((char)_exe[p]);
		break;
	}
	return out;
}

std::string ProgramText::bytes(uint32 address, uint32 size) const {
	address = local(address);
	for (size_t i = 0; i < _segments.size(); i++) {
		const Segment &s = _segments[i];
		const size_t from = s.offset + (address - s.address);
		if (address >= s.address && address + size <= s.address + s.size && from + size <= _exe.size())
			return std::string((const char *)&_exe[from], size);
	}
	return std::string();
}

} // namespace DGate
