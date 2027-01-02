#include "dgate/datafiles.h"

#include <cstdio>

namespace DGate {

static uint32 rd16(const Common::Bytes &d, size_t p) { return d[p] | (d[p + 1] << 8); }
static uint32 rd32(const Common::Bytes &d, size_t p) { return rd16(d, p) | (rd16(d, p + 2) << 16); }

std::string dataFileName(int number, const char *extension) {
	char b[32];
	snprintf(b, sizeof(b), "DGATE%03d.%s", number, extension);
	return b;
}

bool MusFile::load(const Common::Bytes &data) {
	_d = data;
	_tracks.clear();
	if (_d.size() < 2)
		return false;
	size_t count = rd16(_d, 0);
	if (2 + count * 6 > _d.size())
		return false;
	for (size_t i = 0; i < count; i++) {
		Track t;
		t.offset = rd32(_d, 2 + i * 6);
		t.size = (uint16)rd16(_d, 6 + i * 6);
		if (t.size == 0)
			continue;                                  // the terminator entry
		if ((size_t)t.offset + t.size > _d.size())
			return false;
		const byte *p = &_d[t.offset];
		// FORM(XDIR){INFO} at 0, CAT(XMID) at 22: size == 30 + big-endian CAT length
		uint32 cat = t.size >= 34 ? ((uint32)p[26] << 24) | ((uint32)p[27] << 16) | ((uint32)p[28] << 8) | p[29] : 0;
		t.validXmidi = t.size >= 34 && !memcmp(p, "FORM", 4) && !memcmp(p + 8, "XDIR", 4) && !memcmp(p + 22, "CAT ", 4) && !memcmp(p + 30, "XMID", 4) &&
		               (uint32)t.size == 30 + cat;
		_tracks.push_back(t);
	}
	return true;
}

bool MusFile::xmidi(size_t i, Common::Bytes &out) const {
	if (i >= _tracks.size())
		return false;
	out.assign(_d.begin() + _tracks[i].offset, _d.begin() + _tracks[i].offset + _tracks[i].size);
	return true;
}

bool ObjectDat::load(const Common::Bytes &data) {
	_pool.clear();
	if (data.size() < 2)
		return false;
	size_t n = rd16(data, 0);
	if (data.size() < 2 + n)
		return false;
	_pool.assign(data.begin() + 2, data.begin() + 2 + n);
	return true;
}

bool ObjectDat::text(uint32 offset1, std::string &out) const {
	out.clear();
	if (!offset1)
		return true;
	size_t o = offset1 - 1;
	if (o >= _pool.size())
		return false;
	size_t e = o;
	while (e < _pool.size() && _pool[e])
		e++;
	out.assign((const char *)&_pool[o], e - o);
	return true;
}

size_t ObjectDat::stringCount() const {
	size_t n = 0;
	for (size_t i = 0; i < _pool.size(); i++)
		n += _pool[i] == 0;
	return n;
}

bool VocFile::open(const Common::GameFiles &files, const std::string &name) {
	_offsets.clear();
	Common::Bytes d;
	if (!files.open(name, _file))
		return false;
	d.resize(2);
	if (_file.readAt(0, &d[0], 2) != 2)
		return false;
	size_t n = rd16(d, 0);
	d.resize(n * 4);
	if (n < 2 || _file.readAt(2, &d[0], n * 4) != n * 4)
		return false;
	std::vector<uint32> offsets(n);
	for (size_t i = 0; i < n; i++) {
		offsets[i] = rd32(d, i * 4);
		if (offsets[i] < (i ? offsets[i - 1] : 2 + n * 4))
			return false;
	}
	if (offsets[n - 1] != _file.size())
		return false;
	_offsets.swap(offsets);
	return true;
}

bool VocFile::samples(size_t i, Common::Bytes &out) {
	out.resize(size(i));
	return !out.empty() && _file.readAt(_offsets[i], &out[0], out.size()) == out.size();
}

bool Q3File::load(const Common::Bytes &data) {
	_d = data;
	_frames.clear();
	_palette = 0;
	if (_d.size() < 0x16 || rd16(_d, 0) != 0x6839 || rd16(_d, 2) != 3)
		return false;
	_w = (int)rd16(_d, 4);
	_h = (int)rd16(_d, 6);
	_headerFrames = (int)rd16(_d, 10);
	_fps = _d[16];
	for (size_t p = 0x16; p + 6 <= _d.size();) {
		uint32 type = rd16(_d, p), size = rd32(_d, p + 2);
		p += 6;
		if (type == 0xFFFF)
			return _palette != 0;
		if (size > _d.size() - p)
			return false;
		if (type == 1 && size == 768) {
			_palette = p;
		} else if (type == 2) {
			Chunk c = { p, size };
			_frames.push_back(c);
		} else {
			return false;                              // none of the game's files has another one
		}
		p += size;
	}
	return false;                                      // no end chunk
}

bool Q3File::decode(size_t frame, Common::Bytes &picture) const {
	const int columns = _w / 4, rows = _h / 4, count = columns * rows;
	if (frame >= _frames.size() || picture.size() != (size_t)(_w * _h))
		return false;
	const byte *start = &_d[_frames[frame].offset], *p = start, *end = p + _frames[frame].size;
	// what lies behind the frame is another chunk or the end mark, so four bytes can always be read
	const auto block = [&](int index) { return &picture[(size_t)(index / columns * 4 * _w + index % columns * 4)]; };
	const auto copy = [&](int to, int from) {
		if (from < 0 || from >= count)
			return false;
		for (int y = 0; y < 4; y++)
			memmove(block(to) + y * _w, block(from) + y * _w, 4);
		return true;
	};
	for (int index = 0; index < count;) {
		if (p >= end)
			return false;
		int from = -1, size = 2;
		switch (p[0]) {
		case 0xF8:
			index++;
			p += 2;
			continue;
		case 0xF9: {
			// again: a block that stays as it is, or the last one
			const int again = p[1];
			if (again > columns - index % columns || (index == 0 && again))
				return false;
			const bool stays = p > start && p[-1] == 0xFF;
			for (int i = 0; i < again && !stays; i++)
				copy(index + i, index - 1);
			index += again;
			p += 2;
			continue;
		}
		case 0xFA:
			from = index + (p[1] | p[2] << 8);
			size = 3;
			break;
		case 0xFB:
			from = index - (p[1] | p[2] << 8);
			size = 3;
			break;
		case 0xFC: {
			// 0-7 to the right or down, 9-15: 1-7 to the left or up, 8: 8 to the left or up
			const int x = p[1] & 15, y = p[1] >> 4;
			const auto distance = [](int n) { return n < 8 ? n : n == 8 ? -8 : 8 - n; };
			from = index + distance(y) * columns + distance(x);
			break;
		}
		case 0xFD:
			from = index + 1 + p[1];
			break;
		case 0xFE:
			from = index - 1 - p[1];
			break;
		case 0xFF:
			index++;
			p++;
			continue;
		default: {
			byte *to = block(index);
			const bool solid = p[0] == p[1];
			// a bit for each pixel, the highest is the first
			const int bits = solid ? 0 : p[3] << 8 | p[2];
			for (int i = 0; i < 16; i++)
				to[i / 4 * _w + i % 4] = p[bits >> (15 - i) & 1];
			index++;
			p += solid ? 2 : 4;
			continue;
		}
		}
		if (!copy(index, from))
			return false;
		index++;
		p += size;
	}
	return p == end;
}

} // namespace DGate
