/* The music player of a front end: the tunes of SHAN001.MUS (XMIDI) through an XMIDI sequencer into a MIDI sink. */
#ifndef SHANNARA_MUSIC_H
#define SHANNARA_MUSIC_H

#include "common/files.h"
#include "legend/xmidi.h"
#include "shannara/datafiles.h"
#include "shannara/game.h"

namespace Shannara {

class Music : public Game::MusicHost {
public:
	/** Loads SHAN001.MUS from the game folder. */
	bool open(Common::GameFiles &files) {
		Common::Bytes d;
		return files.load("SHAN001.MUS", d) && _mus.load(d);
	}
	void setSink(const std::function<void(uint32)> &s) { _player.setSink(s); }
	/** Plays tune `track` (0-based) once, replacing what plays. */
	void play(int track) override {
		Common::Bytes x;
		_player.stop();
		_last = track;
		if (track >= 0 && _mus.xmidi((size_t)track, x) && _player.load(x))
			_player.start();
	}
	void stop() override { _player.stop(); }
	bool playing() override { return _player.playing(); }
	void setVolume(int v) override { if (_volume) _volume(v); }
	/** How the front end's synthesizer is turned up or down (0..10). */
	void setVolumeControl(const std::function<void(int)> &f) { _volume = f; }
	int lastTrack() const { return _last; }
	size_t trackCount() const { return _mus.trackCount(); }
	/** Time passes (and the game's waiting tune may start). */
	void advance(Game &g, double seconds) {
		_player.advance(seconds);
		g.musicTick();
	}

private:
	MusFile _mus;
	Legend::XmidiPlayer _player;
	int _last = 0;
	std::function<void(int)> _volume;
};

} // namespace Shannara

#endif
