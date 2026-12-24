#include "legend/xmidi.h"

#include <algorithm>

namespace Legend {

static uint32 be32(const Common::Bytes &d, size_t o) { return ((uint32)d[o] << 24) | ((uint32)d[o + 1] << 16) | ((uint32)d[o + 2] << 8) | d[o + 3]; }

XmidiPlayer::XmidiPlayer() : _pos(0), _playing(false), _now(0), _nextTime(0), _tempoUs(500000), _volume(127) {
	memset(_chanVol, 127, sizeof _chanVol);
	memset(_chanUsed, 0, sizeof _chanUsed);
}

bool XmidiPlayer::load(const Common::Bytes &d, int number) {
	stop();
	_evnt.clear();
	if (d.size() < 32 || memcmp(&d[0], "FORM", 4))
		return false;
	size_t p = 12;
	while (p + 8 <= d.size() && memcmp(&d[p], "CAT ", 4))
		p += 8 + be32(d, p + 4) + (be32(d, p + 4) & 1);
	if (p + 12 > d.size())
		return false;
	size_t catEnd = std::min(d.size(), p + 8 + be32(d, p + 4));
	p += 12;
	int k = 0;
	while (p + 12 <= catEnd) {
		uint32 len = be32(d, p + 4);
		if (!memcmp(&d[p], "FORM", 4) && !memcmp(&d[p + 8], "XMID", 4) && k++ == number) {
			size_t q = p + 12, end = std::min(catEnd, p + 8 + len);
			while (q + 8 <= end) {
				uint32 cl = be32(d, q + 4);
				if (!memcmp(&d[q], "EVNT", 4)) {
					_evnt.assign(d.begin() + q + 8, d.begin() + std::min(end, q + 8 + cl));
					return true;
				}
				q += 8 + cl + (cl & 1);
			}
			return false;
		}
		p += 8 + len + (len & 1);
	}
	return false;
}

void XmidiPlayer::readDelay() {
	while (_pos < _evnt.size() && _evnt[_pos] < 0x80)
		_nextTime += _evnt[_pos++];
}

void XmidiPlayer::start() {
	_pos = 0;
	_now = _nextTime = 0;
	_tempoUs = 500000;
	_loops.clear();
	_offs.clear();
	memset(_chanVol, 127, sizeof _chanVol);
	memset(_chanUsed, 0, sizeof _chanUsed);
	readDelay();
	_playing = !_evnt.empty();
}

void XmidiPlayer::silence() {
	for (size_t i = 0; i < _offs.size(); i++)
		send(0x80 | _offs[i].chan | (_offs[i].note << 8));
	_offs.clear();
	for (int c = 0; c < 16; c++)
		if (_chanUsed[c]) {
			send(0xB0 | c | (123 << 8));    // all notes off
			send(0xB0 | c | (121 << 8));    // reset controllers
		}
}

void XmidiPlayer::stop() {
	if (_playing)
		silence();
	_playing = false;
}

void XmidiPlayer::setVolume(int v) {
	_volume = v < 0 ? 0 : v > 127 ? 127 : v;
	for (int c = 0; c < 16; c++)
		if (_chanUsed[c])
			send(0xB0 | c | (7 << 8) | ((uint32)(_chanVol[c] * _volume / 127) << 16));
}

void XmidiPlayer::step() {
	for (size_t i = 0; i < _offs.size();) {
		if (_offs[i].at <= _now) {
			send(0x80 | _offs[i].chan | (_offs[i].note << 8));
			_offs.erase(_offs.begin() + i);
		} else
			i++;
	}
	while (_pos < _evnt.size() && _nextTime <= _now) {
		byte st = _evnt[_pos++];
		byte ch = st & 15;
#define RD() (_pos < _evnt.size() ? _evnt[_pos++] : (byte)0)
		if (st >= 0x80 && st < 0xF0) {
			_chanUsed[ch] = true;
			switch (st & 0xF0) {
			case 0x90: {
				byte note = RD(), vel = RD();
				uint32 dur = 0;
				for (int k = 0; k < 4; k++) {
					byte b = RD();
					dur = (dur << 7) | (b & 0x7F);
					if (!(b & 0x80))
						break;
				}
				send(0x90 | ch | (note << 8) | ((uint32)vel << 16));
				Off o = {_now + dur, ch, note};
				_offs.push_back(o);
				break;
			}
			case 0xB0: {
				byte cc = RD(), v = RD();
				if (cc == 7) {
					_chanVol[ch] = v;
					send(0xB0 | ch | (7 << 8) | ((uint32)(v * _volume / 127) << 16));
				} else if (cc == 116) {
					Loop lp = {_pos, v};
					_loops.push_back(lp);
				} else if (cc == 117) {
					if (!_loops.empty()) {
						Loop &lp = _loops.back();
						if (v < 64)                              // below 64 breaks out of the loop, from 64 on it is the next round
							_loops.pop_back();
						else if (lp.count == 0 || --lp.count > 0)
							_pos = lp.pos;
						else
							_loops.pop_back();
					}
				} else if (cc < 110 || cc > 120)
					send(0xB0 | ch | (cc << 8) | ((uint32)v << 16));
				break;
			}
			case 0xC0: case 0xD0: {
				byte a = RD();
				send(st | (a << 8));
				break;
			}
			case 0xA0: case 0xE0: {
				byte a = RD(), b = RD();
				send(st | (a << 8) | ((uint32)b << 16));
				break;
			}
			}
		} else if (st == 0xFF) {
			byte type = RD();
			uint32 len = 0;
			for (int k = 0; k < 4; k++) {
				byte b = RD();
				len = (len << 7) | (b & 0x7F);
				if (!(b & 0x80))
					break;
			}
			if (type == 0x51 && len == 3 && _pos + 3 <= _evnt.size())
				_tempoUs = (_evnt[_pos] << 16) | (_evnt[_pos + 1] << 8) | _evnt[_pos + 2];
			if (type == 0x2F) {
				_pos = _evnt.size();
				break;
			}
			_pos += len;
		} else if (st == 0xF0 || st == 0xF7) {
			uint32 len = 0;
			for (int k = 0; k < 4; k++) {
				byte b = RD();
				len = (len << 7) | (b & 0x7F);
				if (!(b & 0x80))
					break;
			}
			_pos += len;
		}
#undef RD
		readDelay();
	}
	if (_pos >= _evnt.size() && _offs.empty() && _playing) {
		_playing = false;
		silence();
	}
}

void XmidiPlayer::advance(double seconds) {
	if (!_playing)
		return;
	_now += seconds * 1e6 / (_tempoUs / 60.0);     // intervals: 120 per second at the default tempo
	step();
}

} // namespace Legend
