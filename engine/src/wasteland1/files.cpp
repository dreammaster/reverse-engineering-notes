#include "wasteland1/files.h"
#include "wasteland1/globals.h"
#include "wasteland1/helpers.h"
#include "wasteland1/legacy.h"
#include "wasteland1/pictures.h"

namespace wl {
namespace {

constexpr uint16_t diskState = 0x9168;    // IDB _gameNumState: 0x80 = GAME1, 0x40 = GAME2
constexpr uint16_t checksum = 0x9176;     // IDB _gameEncryptionMarker
constexpr uint16_t blockSize = 0x92EA;    // IDB _allPicsBytesToRead
constexpr uint16_t locationsPtr = 0x46B0;
constexpr uint16_t buffer1 = 0xC062;      // the 0xA00 bytes saved after the savegame
constexpr uint16_t otherImage = 0x2700;   // the savegame of GAME2 while the two are compared

// 11445: dl = file number; CF set after a failed attempt, so that the disk is asked for
void openGame(Machine &m, bool retry) {
	X86Regs x;
	x.dl = 1;
	x.cf = retry;
	legacy::call(m, 0x1445, x);
}

void fileCall(Machine &m, uint16_t address, uint16_t dx, uint16_t cx) {
	X86Regs x;
	x.setDx(dx);
	x.setCx(cx);
	legacy::call(m, address, x);
}
void seek(Machine &m, uint32_t position) { fileCall(m, 0x1534, uint16_t(position), uint16_t(position >> 16)); }
void read(Machine &m, uint16_t buffer, uint16_t count) { fileCall(m, 0x15E5, buffer, count); }
void write(Machine &m, uint16_t buffer, uint16_t count) { fileCall(m, 0x1730, buffer, count); }
void close(Machine &m) {
	X86Regs x;
	legacy::call(m, 0x18C3, x);
}

uint32_t savegamePosition(bool disk1) { return disk1 ? 0x253C5 : 0x28BC7; }

// the original counts with `loop`, so 0 means 65536
uint32_t loops(uint16_t count) { return count ? count : 0x10000; }

// XORs `count` bytes with the rolling key and returns the key for the next byte
uint8_t crypt(Machine &m, uint16_t at, uint16_t count, uint8_t key) {
	for (uint32_t i = 0; i != loops(count); ++i) {
		m.d8(uint16_t(at + i)) ^= key;
		key = uint8_t(key + 0x1F);
	}
	return key;
}
uint16_t negatedSum(Machine &m, uint16_t at, uint16_t count) {
	uint16_t sum = 0;
	for (uint32_t i = 0; i != loops(count); ++i) sum = uint16_t(sum - m.d8(uint16_t(at + i)));
	return sum;
}
uint8_t keyOf(uint16_t sum) { return uint8_t(sum ^ (sum >> 8)); }

// opens the disk that holds location `id` and seeks to it
void seekLocation(Machine &m, uint16_t idAddress, bool retry) {
	const uint8_t side = m.d8(uint16_t(0xBEC9 + m.d8(idAddress))) & 0xC0;
	if (!(m.d8(diskState) & side)) m.d8(diskState) ^= 0xC0;
	openGame(m, retry);
	const uint16_t entry = uint16_t((m.d8(uint16_t(0xBEC9 + m.d8(idAddress))) & 0x3F) * 4);
	const uint16_t table = m.d8(diskState) == 0x80 ? 0xBC7A : 0xBCCA;
	seek(m, uint32_t(m.d16(uint16_t(table + entry))) | (uint32_t(m.d16(uint16_t(table + entry + 2))) << 16));
}

} // namespace

bool readBlockHeader(Machine &m) {
	constexpr uint16_t header = 0x92F5;
	read(m, header, 4);
	if (m.d8(0xA414) != 0) return true;
	return m.d16(header) == ('m' | ('s' << 8)) && m.d16(header + 2) == uint16_t('q' | (uint8_t(m.d8(0x92E3) + '0') << 8));
}

bool readEncrypted(Machine &m, uint16_t buffer, uint16_t count) {
	read(m, checksum, 2);
	read(m, buffer, count);
	crypt(m, buffer, count, keyOf(m.d16(checksum)));
	return negatedSum(m, buffer, count) == m.d16(checksum);
}

void writeEncrypted(Machine &m, uint16_t buffer, uint16_t count) {
	m.setD16(checksum, negatedSum(m, buffer, count));
	crypt(m, buffer, count, keyOf(m.d16(checksum)));
	write(m, checksum, 2);
	write(m, buffer, count);
	crypt(m, buffer, count, keyOf(m.d16(checksum)));
}

bool decryptLocation(Machine &m) {
	// the block is loaded at ds:0: everything up to the word at locationsPtr, which holds the end of the encrypted part
	const uint16_t ptr = m.d16(locationsPtr);
	const uint8_t key = crypt(m, 0, uint16_t(ptr + 2), keyOf(m.d16(checksum)));
	const uint16_t end = m.d16(ptr);
	crypt(m, uint16_t(ptr + 2), uint16_t(end - ptr - 2), key);
	return negatedSum(m, 0, end) == m.d16(checksum);
}

void saveShopStock(Machine &m) {
	constexpr uint16_t map = 0x46C5, stock = 0x7A31, stockSize = 0x2F8;
	for (bool retry = false;; retry = true) {
		const bool second = m.d8(map) == 4;
		m.d8(diskState) = second ? 0x40 : 0x80;
		openGame(m, retry);
		uint32_t at = savegamePosition(!second) + 0x1206;
		if (!second) at += m.d16(uint16_t(0xBE20 + m.d8(map) * 2));
		seek(m, at);
		m.setD16(blockSize, 4);
		if (readBlockHeader(m)) break;
	}
	writeEncrypted(m, stock, stockSize);
	close(m);
}

void saveGame(Machine &m) {
	for (uint16_t i = 0; i != 14; ++i) m.d8(uint16_t(g::saved + 0x78 + i)) = m.d8(uint16_t(g::saved2 + i));
	for (bool retry = false;; retry = true) {
		openGame(m, retry);
		seek(m, savegamePosition(m.d8(diskState) == 0x80));
		m.setD16(blockSize, 4);
		if (readBlockHeader(m)) break;
	}
	// a 32 bit save counter, to tell which of the two disks is newer
	m.setD16(uint16_t(g::saved + 0xF5), uint16_t(m.d16(uint16_t(g::saved + 0xF5)) + 1));
	if (m.d16(uint16_t(g::saved + 0xF5)) == 0) m.setD16(uint16_t(g::saved + 0xF7), uint16_t(m.d16(uint16_t(g::saved + 0xF7)) + 1));
	writeEncrypted(m, g::saved, 0x800);
	write(m, buffer1, 0xA00);
	close(m);
}

void loadSavegame(Machine &m) {
	for (bool retry = false;; retry = true) {
		m.d8(diskState) = 0x80;
		openGame(m, retry);
		seek(m, savegamePosition(true));
		m.setD16(blockSize, 4614);
		if (readBlockHeader(m) && readEncrypted(m, g::saved, 0x800)) break;
	}
	read(m, buffer1, 0xA00);
	close(m);
	for (bool retry = false;; retry = true) {
		m.d8(diskState) = 0x40;
		openGame(m, retry);
		seek(m, savegamePosition(false));
		m.setD16(blockSize, 0x1206);
		if (readBlockHeader(m) && readEncrypted(m, otherImage, 0x800)) break;
	}
	read(m, 0, 0xA00);
	close(m);
	auto counter = [&](uint16_t image) { return uint32_t(m.d16(uint16_t(image + 0xF5))) | (uint32_t(m.d16(uint16_t(image + 0xF7))) << 16); };
	if (counter(g::saved) < counter(otherImage)) {
		for (uint16_t i = 0; i != 0x800; ++i) m.d8(uint16_t(g::saved + i)) = m.d8(uint16_t(otherImage + i));
		for (uint16_t i = 0; i != 0xA00; ++i) m.d8(uint16_t(buffer1 + i)) = m.d8(i);
	}
	for (uint16_t i = 0; i != 14; ++i) m.d8(uint16_t(g::saved2 + i)) = m.d8(uint16_t(g::saved + 0x78 + i));
	clearLineBuffer(m);
}

void saveLocation(Machine &m) {
	constexpr uint16_t current = 0x46E0;
	if (m.d8(current) & 0x80) return;
	saveGame(m);
	for (bool retry = false;; retry = true) {
		seekLocation(m, current, retry);
		m.setD16(blockSize, 4);
		if (readBlockHeader(m)) break;
	}
	writeEncrypted(m, 0, m.d16(m.d16(locationsPtr)));
	close(m);
}

void loadItemDetails(Machine &m) {
	constexpr uint16_t wanted = 0x46C4, loaded = 0x46C5, itemTable = 0x7A31;
	const uint8_t section = m.d8(wanted);
	if (section == m.d8(loaded)) return;
	m.d8(loaded) = section;
	for (bool retry = false;; retry = true) {
		m.d8(diskState) = section == 4 ? 0x40 : 0x80;
		openGame(m, retry);
		uint32_t at = savegamePosition(section != 4) + 0x1206;   // the item tables follow the savegame
		if (section != 4) at += m.d16(uint16_t(0xBE20 + section * 2));
		seek(m, at);
		m.setD16(blockSize, 766);
		if (readBlockHeader(m) && readEncrypted(m, itemTable, 95 * 8)) break;
	}
	close(m);
}

void loadLocation(Machine &m) {
	constexpr uint16_t location = 0x4655, ids = 0xBF1C;
	m.setD16(locationsPtr, !(m.d8(location) & 0x80) && m.d8(uint16_t(ids + m.d8(location))) == 0x40 ? 0x1800 : 0x600);
	if (m.d8(location) & 0x80) m.d8(location) = m.d8(uint16_t(ids + m.d8(location)));
	for (bool retry = false;; retry = true) {
		seekLocation(m, location, retry);
		m.setD16(blockSize, m.d16(uint16_t(0xBD86 + m.d8(location) * 2)));
		if (!readBlockHeader(m)) continue;
		read(m, checksum, 2);
		read(m, 0, uint16_t(m.d16(uint16_t(0xBD22 + m.d8(location) * 2)) - 6));
		if (decryptLocation(m)) break;
	}
	openPackedBlock(m, false);   // the Huffman coded tile map that follows
	unpack(m, 0x1CE2, 0x3448, 0x1000);
	close(m);
	m.d8(0x916A) = m.d8(location);
	m.d8(location) = m.d8(0x46E0);
}

} // namespace wl
