#include "legend/adlibmusic.h"

#include <algorithm>
#include <math.h>
#include <string.h>

namespace Legend {

namespace {

// the register offset of the modulator of each voice (the carrier is 3 further)
const int kOperatorOffset[9] = {0, 1, 2, 8, 9, 10, 16, 17, 18};

bool readVlq(const Common::Bytes &d, size_t &p, size_t end, uint32 &v) {
	v = 0;
	for (int i = 0; i < 4; i++) {
		if (p >= end)
			return false;
		byte b = d[p++];
		v = (v << 7) | (b & 0x7F);
		if (!(b & 0x80))
			return true;
	}
	return false;
}

uint32 be32(const byte *p) { return ((uint32)p[0] << 24) | ((uint32)p[1] << 16) | ((uint32)p[2] << 8) | p[3]; }

} // namespace

AdlibMusic::AdlibMusic() : _division(480), _playing(false), _loop(false), _ended(false), _next(0), _tickPos(0), _ticksPerSample(0), _samples(0), _tail(0), _gain(1), _master(1) {
	memset(_inst, 0, sizeof(_inst));
	memset(_vol, 0, sizeof(_vol));
	memset(_note, 0, sizeof(_note));
	memset(_keyOn, 0, sizeof(_keyOn));
	memset(_block, 0, sizeof(_block));
	memset(_fnum, 0, sizeof(_fnum));
	_opl.setGain(8000.0);
}

bool AdlibMusic::load(const Common::Bytes &d) {
	_events.clear();
	_instruments.clear();
	_playing = false;
	if (d.size() < 14 || memcmp(&d[0], "MThd", 4) != 0)
		return false;
	size_t p = 8 + be32(&d[4]);
	unsigned tracks = (d[10] << 8) | d[11];
	_division = (d[12] << 8) | d[13];
	if (_division == 0 || (_division & 0x8000))
		return false;
	for (unsigned t = 0; t < tracks; t++) {
		if (p + 8 > d.size() || memcmp(&d[p], "MTrk", 4) != 0)
			return false;
		size_t q = p + 8, end = std::min(d.size(), q + be32(&d[p + 4]));
		p = end;
		uint32 tick = 0;
		byte status = 0;
		while (q < end) {
			uint32 dt;
			if (!readVlq(d, q, end, dt) || q >= end)
				return false;
			tick += dt;
			if (d[q] & 0x80)
				status = d[q++];
			Event e;
			memset(&e, 0, sizeof(e));
			e.tick = tick;
			if (status == 0xFF) {
				if (q >= end)
					return false;
				byte type = d[q++];
				uint32 len;
				if (!readVlq(d, q, end, len) || q + len > end)
					return false;
				const byte *data = &d[q];
				q += len;
				if (type == 0x2F) {
					e.kind = kEnd;
					_events.push_back(e);
					break;
				} else if (type == 0x51 && len == 3) {
					e.kind = kTempo;
					e.arg = ((uint32)data[0] << 16) | ((uint32)data[1] << 8) | data[2];
					_events.push_back(e);
				} else if (type == 0x7F && len >= 6 + 28 && data[0] == 0 && data[1] == 0 && data[2] == 0x3F && data[3] == 0 && data[4] == 1 && data[5] < 9) {
					Instrument in;
					memcpy(in.op[0], data + 6, 13);
					memcpy(in.op[1], data + 6 + 13, 13);
					in.ws[0] = data[6 + 26];
					in.ws[1] = data[6 + 27];
					e.kind = kInstrument;
					e.chan = data[5];
					e.arg = (uint32)_instruments.size();
					_instruments.push_back(in);
					_events.push_back(e);
				}
			} else if (status == 0xF0 || status == 0xF7) {
				uint32 len;
				if (!readVlq(d, q, end, len) || q + len > end)
					return false;
				q += len;
			} else {
				byte hi = status & 0xF0;
				e.chan = status & 0x0F;
				int bytes = (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
				if (q + bytes > end)
					return false;
				e.a = d[q];
				e.b = bytes == 2 ? d[q + 1] : 0;
				q += bytes;
				if (e.chan >= 9)
					continue;
				if (hi == 0x90 && e.b)
					e.kind = kNoteOn;
				else if (hi == 0x90 || hi == 0x80)
					e.kind = kNoteOff;
				else if (hi == 0xD0)
					e.kind = kPressure;
				else
					continue;                    // program changes, controllers and pitch bends (always centred in the files) do nothing
				_events.push_back(e);
			}
		}
	}
	std::stable_sort(_events.begin(), _events.end(), [](const Event &a, const Event &b) { return a.tick < b.tick; });
	if (_events.empty() || _events.back().kind != kEnd) {
		Event e;
		memset(&e, 0, sizeof(e));
		e.kind = kEnd;
		e.tick = _events.empty() ? 0 : _events.back().tick;
		_events.push_back(e);
	}
	return true;
}

double AdlibMusic::lengthSeconds() const {
	double us = 0, tempo = 500000;
	uint32 last = 0;
	for (size_t i = 0; i < _events.size(); i++) {
		us += (double)(_events[i].tick - last) * tempo / _division;
		last = _events[i].tick;
		if (_events[i].kind == kTempo)
			tempo = _events[i].arg;
	}
	return us / 1e6;
}

void AdlibMusic::restart() {
	_opl.reset();
	reg(0x01, 0x20);                             // the wave select registers are enabled
	reg(0x08, 0);
	reg(0xBD, 0);
	for (int v = 0; v < 9; v++) {
		_inst[v] = -1;
		_vol[v] = 0x7F;
		_note[v] = -1;
		_keyOn[v] = false;
		_block[v] = _fnum[v] = 0;
	}
	_next = 0;
	_tickPos = 0;
	_ended = false;
	_tail = 0;
	_ticksPerSample = (double)_division * 1e6 / 500000.0 / Opl2::Rate;
}

void AdlibMusic::start(bool loop, int volume) {
	if (!loaded())
		return;
	_loop = loop;
	_gain = volume < 0 ? 0 : volume > 127 ? 1.0 : volume / 127.0;
	_samples = 0;
	restart();
	_playing = true;
}

void AdlibMusic::stop() {
	_playing = false;
	_opl.reset();
}

void AdlibMusic::setTimbre(int v) {
	if (_inst[v] < 0)
		return;
	const Instrument &in = _instruments[_inst[v]];
	for (int k = 0; k < 2; k++) {
		const byte *o = in.op[k];
		int off = kOperatorOffset[v] + 3 * k;
		reg(0x20 + off, (o[9] ? 0x80 : 0) | (o[10] ? 0x40 : 0) | (o[5] ? 0x20 : 0) | (o[11] ? 0x10 : 0) | (o[1] & 15));
		reg(0x60 + off, (byte)(o[3] << 4) | (o[6] & 15));
		reg(0x80 + off, (byte)(o[4] << 4) | (o[7] & 15));
		reg(0xE0 + off, in.ws[k] & 3);
	}
	reg(0xC0 + v, (in.op[0][2] << 1) | (in.op[0][12] == 0 ? 1 : 0));
	setLevel(v);
}

void AdlibMusic::setLevel(int v) {
	if (_inst[v] < 0)
		return;
	const Instrument &in = _instruments[_inst[v]];
	for (int k = 0; k < 2; k++) {
		const byte *o = in.op[k];
		int tl = o[8] & 0x3F;
		// the carrier always follows the volume; the modulator only when the operators are added (connection 0)
		if (k == 1 || o[12] == 0)
			tl = 0x3F - ((_vol[v] * (0x3F - tl) + 0x40) >> 7);
		reg(0x40 + kOperatorOffset[v] + 3 * k, (byte)((o[0] << 6) | tl));
	}
}

void AdlibMusic::keyOff(int v) {
	if (_keyOn[v])
		reg(0xB0 + v, (_block[v] << 2) | (_fnum[v] >> 8));
	_keyOn[v] = false;
}

void AdlibMusic::handle(const Event &e) {
	int v = e.chan;
	switch (e.kind) {
	case kInstrument:
		_inst[v] = (int)e.arg;
		setTimbre(v);
		break;
	case kTempo:
		_ticksPerSample = (double)_division * 1e6 / (double)e.arg / Opl2::Rate;
		break;
	case kPressure:
		_vol[v] = e.a;
		setLevel(v);
		break;
	case kNoteOn: {
		_vol[v] = e.b;
		setLevel(v);
		keyOff(v);
		int note = std::min<int>(e.a, 95);
		// the notes are an octave above the MIDI ones: 880 Hz for 69. The block is the octave, or the next ones when the frequency number does not fit.
		double freq = 880.0 * pow(2.0, (note - 69) / 12.0);
		int block = std::max(note / 12 - 1, 0);
		int fnum = (int)floor(freq * (double)(1 << (20 - block)) / 49716.0 + 0.5);
		while (fnum > 1023 && block < 7) {
			block++;
			fnum = (int)floor(freq * (double)(1 << (20 - block)) / 49716.0 + 0.5);
		}
		_block[v] = block;
		_fnum[v] = std::min(fnum, 1023);
		_note[v] = e.a;
		reg(0xA0 + v, _fnum[v] & 0xFF);
		reg(0xB0 + v, 0x20 | (block << 2) | (_fnum[v] >> 8));
		_keyOn[v] = true;
		break;
	}
	case kNoteOff:
		if (_note[v] == e.a)
			keyOff(v);
		break;
	default:
		break;
	}
}

void AdlibMusic::render(int16_t *out, unsigned n) {
	while (n) {
		if (!_playing) {
			memset(out, 0, n * sizeof(int16_t));
			return;
		}
		unsigned chunk = n;
		if (!_ended) {
			while (_next < _events.size() && (double)_events[_next].tick <= _tickPos + 1e-9) {
				const Event &e = _events[_next++];
				if (e.kind == kEnd) {
					if (_loop) {
						restart();                // (the notes still sounding are cut: the files end with silence)
					} else {
						for (int v = 0; v < 9; v++)
							keyOff(v);
						_ended = true;
					}
					break;
				}
				handle(e);
			}
			if (!_ended) {
				if (_next >= _events.size())
					_next = _events.size() - 1;
				double need = ((double)_events[_next].tick - _tickPos) / _ticksPerSample;
				chunk = std::min<unsigned>(n, need < 1 ? 1u : (unsigned)ceil(need));
			}
		}
		// after the last event the notes die away; one with a release rate of 0 (or a very slow one) would sound for ever or for half a minute, so the tail is cut
		// after kTail samples with a fade over the last kFade of them
		const unsigned kTail = 2 * Opl2::Rate, kFade = Opl2::Rate / 2;
		if (_ended && (_opl.activeOps() == 0 || _tail >= kTail)) {
			stop();
			continue;
		}
		if (_ended)
			chunk = std::min(chunk, std::min(64u, kTail - _tail));
		_opl.generate(out, (int)chunk);
		if (_gain * _master < 1.0)
			for (unsigned i = 0; i < chunk; i++)
				out[i] = (int16_t)(out[i] * _gain * _master);
		if (_ended) {
			for (unsigned i = 0; i < chunk; i++) {
				unsigned at = _tail + i;
				if (at + kFade > kTail)
					out[i] = (int16_t)(out[i] * (double)(kTail - at) / kFade);
			}
			_tail += chunk;
		}
		if (!_ended)
			_tickPos += (double)chunk * _ticksPerSample;
		_samples += chunk;
		out += chunk;
		n -= chunk;
	}
}

} // namespace Legend
