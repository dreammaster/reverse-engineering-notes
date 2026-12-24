#include "music.h"

namespace {
/* seconds after midnight, and the milliseconds a second of the game lasts */
const double kDawnEarliest = 15900, kDawn = 17400, kDusk = 68700, kNight = 70200;
const double kMsPerSecond = 13.88888;

const uint32_t kDawnTheme = 0x11171, kDuskTheme = 0x11173;

MusicCue piece(uint32_t sound, double volume = 1.0) {
	const MusicCue c = {sound, 0, 0, volume, 0, false, true};
	return c;
}

MusicCue forEver(uint32_t sound, uint32_t then = 0) {
	const MusicCue c = {sound, then, -1, 1.0, 0, true, false};
	return c;
}

/// One of `n` pieces from `first` on, but not `last`.
uint32_t draw(uint32_t first, uint32_t n, uint32_t *last, const MusicPlaylist::Random &random) {
	uint32_t sound;
	do {
		sound = first + random(n);
	} while (sound == *last);
	return *last = sound;
}
} // End of anonymous namespace

MusicCue MusicPlaylist::start(int track, int room, double time, const Random &random) {
	_track = track;
	_count = 1;
	switch (track) {
	case 0: {
		if (room > 230)
			return pick(room, time, random, false);
		// the town: the theme of the hour, once
		if (time >= kDawn && time < kDusk && !_day) {
			_day = true;
			return piece(kDawnTheme);
		}
		if ((time >= kNight || time < kDawnEarliest) && _day) {
			_day = false;
			return piece(kDuskTheme);
		}
		if (time >= kDusk && _day) {
			MusicCue c = piece(kDuskTheme);
			c.delayMs = (uint32_t)((kNight - time > 0 ? kNight - time : 0) * kMsPerSecond);
			_day = false;
			return c;
		}
		if (time < kDawn && !_day) {
			MusicCue c = piece(kDawnTheme);
			c.delayMs = (uint32_t)((kDawn - time) * kMsPerSecond);
			_day = true;
			return c;
		}
		return pick(room, time, random, true);
	}
	case 1:
		return forEver(0x1120D);
	case 2:
		return forEver(0x11178);
	case 3:
		return forEver(0x111C8);
	case 4:
		return forEver(0x111E9);
	case 5:
		return forEver(0x111EA);
	case 6:
		return forEver(0x111DD);
	case 7:
		return forEver(0x11231);
	case 8:
		return forEver(0x11229);
	case 9:
		return forEver(0x1123E);
	case 10:
		return forEver(0x111E0, 0x111E1);
	case 11:
		return forEver(0x111DF);
	case 12:
		return forEver(0x11240, 0x1123F);
	case 13: {
		MusicCue c = forEver(0x11221);
		c.loops = 0;
		return c;
	}
	case 14:
		return pick(room, time, random, true);
	case 15:
		return forEver(0x1122D);
	case 16:
		return forEver(0x11230);
	case 17:
		return forEver(0x1120B);
	case 18:
		return forEver(0x1122A);
	default: {
		const MusicCue none = {0, 0, 0, 0, 0, false, false};
		return none;
	}
	}
}

MusicCue MusicPlaylist::next(int room, double time, const Random &random) {
	return pick(room, time, random, false);
}

MusicCue MusicPlaylist::pick(int room, double time, const Random &random, bool soon) {
	const bool town = room == 200 || room == 210 || room == 220 || room == 230;
	if (_track == 14) {
		MusicCue c = piece(0, 0.7);
		do {
			c.sound = 0x11243 + random(9);
		} while (c.sound == _last || c.sound == _lastOther);
		_lastOther = _last;
		_last = c.sound;
		if (soon) {
			c.delayMs = 2000;
			_count = 3;
		} else if (_count < 7)
			c.delayMs = _count++ * 1000;
		else
			c.delayMs = 7000 + random(3001);
		return c;
	}

	_count = (_count - 1) & 1;
	const bool day = time >= kDawnEarliest && time < kDusk;
	if (town && ((day && time < kDawn) || (!day && time >= kDawn && time < kNight))) {
		// the theme of the turning of the day, at its hour
		MusicCue c = piece(day ? kDawnTheme : kDuskTheme);
		c.delayMs = (uint32_t)(((day ? kDawn : kNight) - time) * kMsPerSecond);
		_count = 1;
		_day = day;
		return c;
	}
	uint32_t sound;
	if (day)
		sound = _count == 0 ? draw(0x1118B, 13, &_last, random) : draw(0x11198, 6, &_lastOther, random);
	else
		sound = _count == 0 ? draw(0x11186, 5, &_last, random) : draw(0x1117E, 8, &_lastOther, random);
	MusicCue c = piece(sound, 0.7);
	if (!soon)
		c.delayMs = 8000 + random(4097);
	_day = day;
	return c;
}
