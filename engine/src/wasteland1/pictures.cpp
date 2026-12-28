#include "wasteland1/pictures.h"
#include "wasteland1/legacy.h"

namespace wl {
namespace {

constexpr uint16_t diskState = 0x9168, blockSize = 0x92EA, bufferEnd = 0x92F1, bytesLeft = 0x92F9;
constexpr uint16_t streamAt = 0x9505, bitMask = 0x9507, bitByte = 0x9508, treeNodes = 0x9301, tree = 0x9509;

// the read buffer: `at` is the next byte, ds:92F1 the end of what has been read
struct Stream {
	Machine &m;
	uint16_t at;
	void refill() {   // 118D2: does nothing until the buffer is used up
		X86Regs x;
		x.si = at;
		legacy::call(m, 0x18D2, x);
		at = x.si;
	}
	uint8_t next() {
		if (at == m.d16(bufferEnd)) refill();
		return m.d8(at++);
	}
};

// 11C54: the next bit, most significant first
bool readBit(Machine &m) {
	uint8_t mask = m.d8(bitMask), byte = m.d8(bitByte);
	if (mask == 0) {
		Stream s{m, m.d16(streamAt)};
		byte = s.next();
		m.d8(bitByte) = byte;
		m.setD16(streamAt, s.at);
		mask = 0x80;
	}
	m.d8(bitMask) = uint8_t(mask >> 1);
	return (byte & mask) != 0;
}

// 11CA4: a tree node is 5 bytes: left, right (0 for a leaf), value
uint16_t newNode(Machine &m) {
	const uint16_t n = m.d16(treeNodes);
	if (int16_t(n) >= 0x300) return 0;
	m.setD16(treeNodes, uint16_t(n + 1));
	const uint16_t node = uint16_t(0x950E + n * 5);
	m.setD16(node, 0);
	return node;
}

// 11C28: a 0 bit is an inner node (left subtree, a separator bit, right subtree), a 1 bit a leaf with its 8 bit value
void readTree(Machine &m, uint16_t node, int depth) {
	if (depth > 0x300) return;   // a damaged file
	if (!readBit(m)) {
		const uint16_t left = newNode(m), right = newNode(m);
		m.setD16(node, left);
		m.setD16(uint16_t(node + 2), right);
		readTree(m, left, depth + 1);
		readBit(m);
		readTree(m, right, depth + 1);
	} else {
		uint8_t value = 0;
		for (int i = 0; i < 8; ++i) value = uint8_t((value << 1) | (readBit(m) ? 1 : 0));
		m.d8(uint16_t(node + 4)) = value;
	}
}

// opens ALLPICS (0) or ALLHTDS (2) of the current disk
void openFileNumber(Machine &m, uint8_t file, bool retry) {
	X86Regs x;
	x.dl = file;
	x.cf = retry;
	legacy::call(m, 0x1445, x);
}
void seek(Machine &m, uint32_t position) {
	X86Regs x;
	x.setDx(uint16_t(position));
	x.setCx(uint16_t(position >> 16));
	legacy::call(m, 0x1534, x);
}
void close(Machine &m) {
	X86Regs x;
	legacy::call(m, 0x18C3, x);
}
uint32_t dword(Machine &m, uint16_t at) { return uint32_t(m.d16(at)) | (uint32_t(m.d16(uint16_t(at + 2))) << 16); }

} // namespace

bool openPackedBlock(Machine &m, bool checkHeader) {
	Stream s{m, uint16_t(m.d16(0x472F) + m.d16(0x92E8))};
	s.refill();
	for (uint16_t i = 0; i != 8; ++i) {   // 32 bit unpacked size, "msq", disk number
		m.d8(uint16_t(bytesLeft + i)) = m.d8(s.at++);
		if (s.at == m.d16(bufferEnd)) s.refill();
	}
	if (checkHeader && m.d8(0xA414) == 0 &&
	    (m.d16(bytesLeft + 4) != ('m' | ('s' << 8)) || m.d16(bytesLeft + 6) != uint16_t('q' | (m.d8(0x92E3) << 8))))
		return false;
	m.setD16(treeNodes, 0);
	m.d8(bitByte) = m.d8(s.at++);
	m.setD16(streamAt, s.at);
	m.d8(bitMask) = 0x80;
	readTree(m, tree, 0);
	s.at = m.d16(streamAt);
	s.refill();
	return true;
}

void unpack(Machine &m, uint16_t segment, uint16_t offset, uint16_t count) {
	const uint32_t base = uint32_t(segment) << 4;
	const uint32_t left = dword(m, bytesLeft);
	const uint16_t n = int32_t(count) < int32_t(left) ? count : uint16_t(left);
	m.setD16(0xA40E, offset);
	m.setD16(0xA410, n);
	Stream s{m, m.d16(streamAt)};
	for (uint16_t done = 0; m.setD16(0xA412, done), done != n; ++done) {
		uint8_t mask = m.d8(bitMask), byte = m.d8(bitByte);
		uint16_t node = tree;
		while (m.d16(node) != 0) {
			if (mask == 0) {
				byte = s.next();
				m.d8(bitByte) = byte;
				mask = 0x80;
			}
			node = m.d16((byte & mask) ? uint16_t(node + 2) : node);
			mask = uint8_t(mask >> 1);
		}
		m.d8(bitMask) = mask;
		m.mem[base + uint16_t(offset + done)] = m.d8(uint16_t(node + 4));
		m.setD16(0xA40E, uint16_t(offset + done + 1));
	}
	const uint32_t after = left - n;
	m.setD16(bytesLeft, uint16_t(after));
	m.setD16(bytesLeft + 2, uint16_t(after >> 16));
	s.refill();
	m.setD16(streamAt, s.at);
}

void copyStored(Machine &m, uint16_t offset, uint16_t count) {
	Stream s{m, uint16_t(m.d16(0x472F) + m.d16(0x92E8))};
	s.refill();
	uint16_t n = count;
	do {   // the original counts with `loop`
		m.d8(offset++) = m.d8(s.at++);
		if (s.at == m.d16(bufferEnd)) s.refill();
	} while (--n != 0);
	s.refill();
}

void xorDecodePicture(Machine &m) {
	// each row of 48 bytes is XORed with the one above, 83 times
	uint16_t at = m.d16(0x472D);
	for (uint16_t i = 0; i != 1992; ++i, at = uint16_t(at + 2))
		m.setD16(uint16_t(at + 48), uint16_t(m.d16(uint16_t(at + 48)) ^ m.d16(at)));
}

bool loadPicture(Machine &m, uint8_t picture) {
	constexpr uint16_t wanted = 0xBF12, loaded = 0xBEFB;
	// the animation window
	m.d8(0x470F) = 8;
	m.d8(0x4713) = 10;
	m.d8(0x4710) = 91;
	m.d8(0x4711) = 1;
	m.d8(0x4712) = 13;
	m.d8(0x4714) = 83;
	picture &= 0x7F;
	m.d8(wanted) = picture;
	const bool same = picture == m.d8(loaded);
	m.d8(loaded) = picture;
	if (same) return false;
	for (bool retry = false;; retry = true) {
		uint8_t index;
		for (;;) {   // the number of the picture within the file of the current disk, or "on the other disk"
			const uint16_t table = (m.d8(diskState) & 0x80) ? 0xBE2A : 0xBE7A;
			index = m.d8(uint16_t(table + m.d8(wanted)));
			if (!(index & 0x80)) break;
			m.d8(diskState) ^= 0xC0;
		}
		openFileNumber(m, 0, retry);
		seek(m, dword(m, uint16_t((m.d8(diskState) == 0x80 ? 0xBA90 : 0xBB18) + index * 4)));
		m.setD16(blockSize, m.d16(uint16_t(0xBBDC + m.d8(wanted) * 2)));
		if (openPackedBlock(m, true)) break;
	}
	unpack(m, 0x1CE2, m.d16(0x472D), 0xFC0);   // the first frame
	// the second block holds the animation; picture 52 puts it at ds:0
	const uint16_t animation = m.d8(wanted) == 52 ? 0 : 0x2700;
	if (m.d8(0x9167) < 2) {
		openPackedBlock(m, false);
		unpack(m, 0x1CE2, animation, m.d8(wanted) == 52 ? 0x4648 : 0xD48);
	} else {
		copyStored(m, 0x2700, 2);
		copyStored(m, animation, m.d16(0x2700));
	}
	close(m);
	xorDecodePicture(m);
	X86Regs x;
	x.al = m.d8(wanted);
	legacy::call(m, 0x0030, x);
	return true;
}

void loadTiles(Machine &m) {
	constexpr uint16_t set = 0x4655, offsets = 0xBDFC;
	constexpr uint16_t segment = 0x2AE2, start = 0x2F60;   // where the tiles go (IDB seg003)
	for (bool retry = false;; retry = true) {
		m.d8(diskState) = m.d8(set) < 4 ? 0x80 : 0x40;
		openFileNumber(m, 2, retry);
		uint32_t at = dword(m, uint16_t(offsets + m.d8(set) * 4));
		if (m.d8(set) >= 4) at -= dword(m, offsets + 0x10);
		seek(m, at);
		m.setD16(blockSize, m.d16(uint16_t(0xBDEA + m.d8(set) * 2)));
		if (openPackedBlock(m, true)) break;
	}
	unpack(m, segment, start, 0x5180);
	// 163 tiles of 128 bytes, 16 rows of 8: each row is XORed with the one above
	const uint32_t base = uint32_t(segment) << 4;
	uint16_t from = start, to = uint16_t(start + 8);
	for (int tile = 0; tile != 163; ++tile, from = uint16_t(from + 8), to = uint16_t(to + 8))
		for (int i = 0; i != 60; ++i, from = uint16_t(from + 2), to = uint16_t(to + 2)) {
			m.mem[base + to] ^= m.mem[base + from];
			m.mem[base + uint16_t(to + 1)] ^= m.mem[base + uint16_t(from + 1)];
		}
	close(m);
}

} // namespace wl
