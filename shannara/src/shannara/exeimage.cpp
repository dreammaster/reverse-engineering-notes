#include "shannara/exeimage.h"

namespace Shannara {

static uint32 rd32(const Common::Bytes &d, size_t o) {
	return o + 4 <= d.size() ? (uint32)(d[o] | (d[o + 1] << 8) | (d[o + 2] << 16) | ((uint32)d[o + 3] << 24)) : 0;
}

bool ExeImage::load(const Common::Bytes &exe) {
	_d = exe;
	_pageSize = 0;
	// the LE header sits in an MZ stub: find an "MZ" whose e_lfanew points at "LE\0\0"
	size_t stub = 0, hdr = 0;
	for (size_t o = 0; o + 0x40 < _d.size() && !hdr; o++) {
		if (_d[o] == 'M' && _d[o + 1] == 'Z') {
			size_t h = o + rd32(_d, o + 0x3C);
			if (h + 4 < _d.size() && _d[h] == 'L' && _d[h + 1] == 'E' && !_d[h + 2] && !_d[h + 3]) {
				stub = o;
				hdr = h;
			}
		}
	}
	if (!hdr)
		return false;
	_pageSize = rd32(_d, hdr + 0x28);
	uint32 pages = rd32(_d, hdr + 0x14);
	_dataOffset = (uint32)(stub + rd32(_d, hdr + 0x80));
	uint32 objCount = rd32(_d, hdr + 0x44);
	_objects.clear();
	for (uint32 i = 0; i < objCount; i++) {
		size_t e = hdr + rd32(_d, hdr + 0x40) + 24 * i;
		Object o;
		o.size = rd32(_d, e);
		o.base = rd32(_d, e + 4);
		o.firstPage = rd32(_d, e + 12);
		o.pageCount = rd32(_d, e + 16);
		_objects.push_back(o);
	}
	_pageMap.clear();
	for (uint32 i = 0; i < pages; i++) {
		size_t e = hdr + rd32(_d, hdr + 0x48) + 4 * i;
		if (e + 3 > _d.size())
			return false;
		_pageMap.push_back(((uint32)_d[e] << 16) | ((uint32)_d[e + 1] << 8) | _d[e + 2]);
	}
	return _pageSize != 0;
}

bool ExeImage::byteAt(uint32 address, byte &out) const {
	for (size_t k = 0; k < _objects.size(); k++) {
		const Object &o = _objects[k];
		if (address < o.base || address >= o.base + o.size)
			continue;
		uint32 rel = address - o.base, page = o.firstPage - 1 + rel / _pageSize;
		if (page >= _pageMap.size() || !_pageMap[page])
			return false;
		size_t off = _dataOffset + (size_t)(_pageMap[page] - 1) * _pageSize + rel % _pageSize;
		if (off >= _d.size())
			return false;
		out = _d[off];
		return true;
	}
	return false;
}

std::string ExeImage::cstring(uint32 address) const {
	std::string s;
	byte b;
	while (s.size() < 2000 && byteAt(address + (uint32)s.size(), b) && b)
		s += (char)b;
	return s;
}

} // namespace Shannara
