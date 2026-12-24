/*
 * Which music is played: the original's QGGame StartMusic (0x47C700) and the playlist it hands over to (0x47C2C0). Rooms ask for a track by number.
 * Most tracks are one piece played for ever. Track 0 is the music of the countryside, which follows the time of day: a theme at dawn and at dusk
 * and pieces drawn from four lists in between, a different list each time round; in the town (rooms up to 230) a theme is played first. Track 14
 * is a list of nine pieces.
 */
#ifndef QFG5_MUSIC_H
#define QFG5_MUSIC_H

#include <functional>
#include <stdint.h>

struct MusicCue {
	uint32_t sound;      ///< resource to play, 0 nothing
	uint32_t then;       ///< what follows it, 0 nothing
	int loops;           ///< Mixer loop count: -1 for ever
	double volume;
	uint32_t delayMs;    ///< silence before it
	bool fadeIn;         ///< over the time StartMusic was given
	bool playlist;       ///< ask next() for another piece when this one ends
};

class MusicPlaylist {
public:
	/// `random(n)` gives 0 .. n - 1.
	typedef std::function<uint32_t(uint32_t)> Random;

	MusicPlaylist() {
		reset();
	}
	void reset() {
		_track = -1;
		_count = 1;
		_day = false;
		_last = _lastOther = 0;
	}
	/// The track asked for last, -1 none.
	int track() const {
		return _track;
	}
	/// StartMusic(track) in room `room` at `time` seconds after midnight.
	MusicCue start(int track, int room, double time, const Random &random);
	/// The piece after the one that has ended.
	MusicCue next(int room, double time, const Random &random);

private:
	int _track;
	int _count;                 ///< QGGame+0x10
	bool _day;                  ///< QGGame+0x20
	uint32_t _last, _lastOther; ///< the pieces not to repeat

	MusicCue pick(int room, double time, const Random &random, bool soon);
};

#endif
