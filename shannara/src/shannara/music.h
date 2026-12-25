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
	void setSink(const std::function<void(uint32)> &s) {
		_sink = s;
		_player.setSink([this](uint32 m) {
			if ((m & 0xF0) == 0xB0 && ((m >> 8) & 0x7F) == 7) {      // a channel's volume: remembered, and scaled by the player's choice and the fade
				_channel[m & 15] = (byte)((m >> 16) & 0x7F);
				m = volumeMessage((int)(m & 15));
			}
			if (_sink)
				_sink(m);
		});
	}
	/** Plays tune `track` (0-based) once, replacing what plays (after the fade, if one runs). */
	void play(int track) override {
		_last = track;
		if (_fade > 0) {
			_after = track;
			return;
		}
		Common::Bytes x;
		_player.stop();
		if (track >= 0 && _mus.xmidi((size_t)track, x) && _player.load(x))
			_player.start();
	}
	void stop() override {
		_fade = 0;
		_after = -1;
		_player.stop();
		sendVolumes();
	}
	void fadeOut() override {
		if (_player.playing() && _fade <= 0)
			_fade = 1.0;
		_after = -1;
	}
	bool playing() override { return _player.playing() || _after >= 0; }
	void setVolume(int v) override {
		_volume = v;
		sendVolumes();
	}
	int lastTrack() const { return _last; }
	size_t trackCount() const { return _mus.trackCount(); }
	/** Time passes (and the game's waiting tune may start). */
	void advance(Game &g, double seconds) {
		_player.advance(seconds);
		if (_fade > 0) {
			_fade -= seconds;
			if (_fade > 0)
				sendVolumes();
			else {
				const int next = _after;
				stop();
				if (next >= 0)
					play(next);
			}
		}
		g.musicTick();
	}

private:
	MusFile _mus;
	Legend::XmidiPlayer _player;
	int _last = 0;
	uint32 volumeMessage(int channel) const {
		const double scale = _volume / 10.0 * (_fade > 0 ? _fade : 1.0);
		return 0xB0u | (uint32)channel | (7u << 8) | ((uint32)(_channel[channel] * scale) << 16);
	}
	void sendVolumes() {
		for (int c = 0; _sink && c < 16; c++)
			_sink(volumeMessage(c));
	}
	std::function<void(uint32)> _sink;
	byte _channel[16] = {100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100};
	int _volume = 10, _after = -1;
	double _fade = 0;                  // the seconds the fade still takes
};

} // namespace Shannara

#endif
