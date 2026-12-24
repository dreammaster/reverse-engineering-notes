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

} // namespace DGate
