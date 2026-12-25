/* The life of a speaker's portrait (show_dialog?, sub_25CD4): the mouth moves while the voice plays, and now and then the face stirs.
 * The table at 0xC2876 (0x4E-byte records) holds for each speaker: +4 byte the number of idle sequences, +5 byte the number of talking ones;
 * from +6 the idle ones (word first picture, byte count, byte direction); from +16h the talking ones, 12 bytes each, the looping sequence first.
 * The frames are patches laid over the portrait, colour 254 letting it show through (not XOR pictures like a room's animations). (Opening and closing gestures have places in the record; no speaker has any.) */
#ifndef SHANNARA_PORTRAIT_H
#define SHANNARA_PORTRAIT_H

#include "legend/pic.h"
#include "shannara/game.h"

namespace Shannara {

class PortraitAnimator {
public:
	/** The speaker of record `record` with the unchanged portrait `base`. Nothing happens if it is the one already shown. */
	void show(uint32_t record, const Legend::PicImage &base) {
		if (record == _record)
			return;
		_record = record;
		_base = base;
		rest();
	}
	/** Forgets the speaker (the next line starts afresh). */
	void clear() { _record = 0; }
	uint32_t record() const { return _record; }
	const Legend::PicImage &image() const { return _image; }
	/** `ms` pass. `frames` gives a picture by id (NULL if it cannot be read). Returns true when the portrait changed. */
	template <class Frames> bool advance(Game &g, uint32_t ms, bool talking, Frames frames) {
		if (!_record)
			return false;
		_clock += ms;
		const int idle = g.rd8(_record + 4), talk = g.rd8(_record + 5);
		bool changed = false;
		if (talking && talk) {
			if (_mode != kTalk)
				changed = start(g, kTalk, _record + 0x16 + 12 * random((uint32_t)talk));
		} else if (_mode == kTalk) {
			rest();                       // (the voice has ended: the face as it was)
			return true;
		} else if (_mode == kRest && idle && _clock >= _next)
			changed = start(g, kIdle, _record + 6 + 4 * random((uint32_t)idle));
		if (_mode == kRest || _clock < _next)
			return changed;
		const Legend::PicImage *f = frames(_first + (uint32_t)_frame);
		if (f) {
			for (int y = 0; y < f->height; y++)
				for (int x = 0; x < f->width; x++) {
					const int px = f->x - _base.x + x, py = f->y - _base.y + y;
					const byte c = f->pixels[(size_t)y * f->width + x];
					if (c != 254 && px >= 0 && py >= 0 && px < _image.width && py < _image.height)
						_image.pixels[(size_t)py * _image.width + px] = c;
				}
			_next = _clock + 50u * f->delayBase + random(50u * f->delayRandom + 1);
		}
		if (++_frame >= _count) {
			if (_mode == kTalk)
				_frame = 0;
			else {
				_mode = kRest;
				_next = _clock + pause();
			}
		}
		return true;
	}

private:
	enum Mode { kRest, kIdle, kTalk };
	uint32_t pause() { return 1500 + random(2500); }
	uint32_t random(uint32_t n) {
		_seed = _seed * 1103515245u + 12345u;
		return n ? (_seed >> 8) % n : 0;
	}
	void rest() {
		_image = _base;
		_mode = kRest;
		_next = _clock + pause();
	}
	bool start(Game &g, Mode mode, uint32_t seq) {
		_image = _base;
		_first = g.rd16(seq);
		_count = g.rd8(seq + 2);
		_frame = 0;
		_next = _clock;
		_mode = _count ? mode : kRest;
		return true;
	}
	uint32_t _record = 0, _clock = 0, _next = 0, _first = 0, _seed = 1;
	int _count = 0, _frame = 0;
	Mode _mode = kRest;
	Legend::PicImage _base, _image;
};

} // namespace Shannara

#endif
