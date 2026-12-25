#include "legend/flic.h"

#include <cstring>

namespace Legend {

static unsigned u16(const byte *p) { return p[0] | (p[1] << 8); }
static int s16(const byte *p) { return (int16)(p[0] | (p[1] << 8)); }
static unsigned long u32(const byte *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned long)p[3] << 24); }

FlicPlayer::FlicPlayer() : _w(0), _h(0), _frames(0), _delay(0), _current(0), _pos(0), _fli(false) {
	memset(_palette, 0, sizeof(_palette));
}

bool FlicPlayer::load(const Common::Bytes &data) {
	if (data.size() < 128)
		return false;
	const byte *h = &data[0];
	unsigned magic = u16(h + 4);
	if (magic != 0xAF11 && magic != 0xAF12)
		return false;
	_fli = magic == 0xAF11;
	_frames = (int)u16(h + 6);
	_w = (int)u16(h + 8);
	_h = (int)u16(h + 10);
	unsigned long speed = u32(h + 16);
	_delay = _fli ? (int)(speed * 1000 / 70) : (int)speed;
	if (_w <= 0 || _h <= 0)
		return false;
	_data.assign(data.begin(), data.end());
	_screen.assign((size_t)_w * _h, 0);
	memset(_palette, 0, sizeof(_palette));
	_pos = 128;
	_current = 0;
	return true;
}

// A colour chunk. Type 4 should hold 8-bit components and type 11 6-bit ones, but the values decide: any over 63 means 8 bits.
void FlicPlayer::color(const byte *p, const byte *end) {
	if (p + 2 > end)
		return;
	const byte *q = p + 2;
	unsigned packets = u16(p);
	int shift = 0;
	for (unsigned k = 0; k < packets && q + 2 <= end; k++) {
		const int count = q[1] ? q[1] : 256;
		q += 2;
		for (int i = 0; i < count * 3 && q < end; i++)
			if (*q++ > 63)
				shift = 2;
	}
	p += 2;
	int index = 0;
	while (packets-- && p + 2 <= end) {
		index += p[0];
		int count = p[1] ? p[1] : 256;
		p += 2;
		for (int i = 0; i < count && p + 3 <= end && index < 256; i++, p += 3, index++)
			for (int c = 0; c < 3; c++)
				_palette[index * 3 + c] = (byte)(p[c] >> shift);
	}
}

void FlicPlayer::byteRun(const byte *p, const byte *end) {
	for (int y = 0; y < _h && p < end; y++) {
		p++;                                       // packet count (ignored: lines end at the width)
		byte *row = &_screen[(size_t)y * _w];
		int x = 0;
		while (x < _w && p < end) {
			int n = (int8)*p++;
			if (n >= 0) {
				if (p >= end)
					return;
				byte v = *p++;
				for (int i = 0; i < n && x < _w; i++)
					row[x++] = v;
			} else {
				for (int i = 0; i < -n && x < _w && p < end; i++)
					row[x++] = *p++;
			}
		}
	}
}

void FlicPlayer::deltaFli(const byte *p, const byte *end) {
	if (p + 4 > end)
		return;
	int y = (int)u16(p), lines = (int)u16(p + 2);
	p += 4;
	for (; lines-- > 0 && p < end && y < _h; y++) {
		int packets = *p++;
		int x = 0;
		byte *row = &_screen[(size_t)y * _w];
		while (packets-- > 0 && p + 2 <= end) {
			x += *p++;
			int n = (int8)*p++;
			if (n >= 0) {
				for (int i = 0; i < n && x < _w && p < end; i++)
					row[x++] = *p++;
			} else {
				if (p >= end)
					return;
				byte v = *p++;
				for (int i = 0; i < -n && x < _w; i++)
					row[x++] = v;
			}
		}
	}
}

void FlicPlayer::deltaFlc(const byte *p, const byte *end) {
	if (p + 2 > end)
		return;
	int lines = (int)u16(p);
	p += 2;
	int y = 0;
	while (lines > 0 && p + 2 <= end) {
		int word = s16(p);
		p += 2;
		unsigned kind = (unsigned)word & 0xC000;
		if (kind == 0) {                           // packet count for this line
			int packets = word;
			byte *row = y < _h ? &_screen[(size_t)y * _w] : NULL;
			int x = 0;
			while (packets-- > 0 && p + 2 <= end) {
				x += *p++;
				int n = (int8)*p++;
				if (n >= 0) {
					for (int i = 0; i < n && p + 2 <= end; i++, p += 2)
						if (row && x + 1 < _w + 1) {
							if (x < _w)
								row[x] = p[0];
							if (x + 1 < _w)
								row[x + 1] = p[1];
							x += 2;
						}
				} else {
					if (p + 2 > end)
						return;
					byte a = p[0], b = p[1];
					p += 2;
					for (int i = 0; i < -n; i++) {
						if (row && x < _w)
							row[x] = a;
						if (row && x + 1 < _w)
							row[x + 1] = b;
						x += 2;
					}
				}
			}
			y++;
			lines--;
		} else if (kind == 0xC000) {               // skip lines
			y += -word;
		} else if (kind == 0x8000) {               // last byte of the line
			if (y < _h)
				_screen[(size_t)y * _w + _w - 1] = (byte)(word & 0xFF);
		}
	}
}

void FlicPlayer::chunk(uint16 type, const byte *p, const byte *end) {
	switch (type) {
	case 4:
	case 11:
		color(p, end);
		break;
	case 7:
		deltaFlc(p, end);
		break;
	case 12:
		deltaFli(p, end);
		break;
	case 15:
		byteRun(p, end);
		break;
	case 13:
		memset(&_screen[0], 0, _screen.size());
		break;
	case 16: {
		size_t n = _screen.size();
		if ((size_t)(end - p) < n)
			n = (size_t)(end - p);
		memcpy(&_screen[0], p, n);
		break;
	}
	default:
		break;
	}
}

bool FlicPlayer::nextFrame() {
	if (_current >= _frames)
		return false;
	while (_pos + 16 <= _data.size()) {
		const byte *f = &_data[_pos];
		unsigned long size = u32(f);
		unsigned type = u16(f + 4);
		unsigned chunks = u16(f + 6);
		_pos += size;
		if (type != 0xF1FA)
			continue;                              // prefix / unknown chunk: skip it
		const byte *p = f + 16, *fend = f + size;
		if (fend > &_data[0] + _data.size())
			fend = &_data[0] + _data.size();
		for (unsigned i = 0; i < chunks && p + 6 <= fend; i++) {
			unsigned long csize = u32(p);
			unsigned ctype = u16(p + 4);
			if (csize < 6)
				break;
			chunk((uint16)ctype, p + 6, p + csize < fend ? p + csize : fend);
			p += csize;
		}
		_current++;
		return true;
	}
	return false;
}

} // namespace Legend
