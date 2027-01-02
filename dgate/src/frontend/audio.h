/* The sounds, voices and tunes of the game, mixed for any device: samples come out of mix(), MIDI messages go to the sink.
 * Nothing here knows about threads; who calls it from two needs a lock. */
#ifndef FRONTEND_AUDIO_H
#define FRONTEND_AUDIO_H

#include <functional>
#include <vector>

#include "common/files.h"
#include "dgate/datafiles.h"
#include "legend/xmidi.h"

class Audio {
public:
	static const int kRate = DGate::VocFile::kSampleRate;

	bool open(const std::string &folder);
	bool hasSounds() const { return _voc.count() > 0; }

	void playSound(int id, bool loop);
	/** -1: all but the voice. */
	void stopSound(int id);
	bool isSoundPlaying(int id) const;
	void setSoundVolume(int id, int volume);

	bool hasVoice(int id) const { return id >= 0 && _voc.size((size_t)id) > 0; }
	bool playVoice(int id);
	void stopVoice() { _voice = Channel(); }
	bool isVoicePlaying() const { return _voice.id >= 0; }
	/** A pause within the line. */
	bool isVoiceSilent() const;

	/** Status | data << 8 | data << 16 of short MIDI messages. */
	void setSink(const std::function<void(uint32)> &sink) { _player.setSink(sink); }
	/** The tune that plays fades out first. -1: only that. */
	void playMusic(int tune);
	/** 0 .. 127 */
	void setMusicVolume(int volume);
	bool isMusicPlaying() const { return _player.playing(); }

	/** The next signed samples, mono. */
	void mix(int16 *samples, size_t count);
	void advanceMusic(double seconds);

private:
	enum { kVolume = 100, kMaxVolume = 127 };
	struct Channel {
		int id;
		Common::Bytes data;
		size_t at;
		bool loop;
		int volume;
		Channel() : id(-1), at(0), loop(false), volume(kVolume) {}
	};
	bool load(int id, Channel &c);
	static void add(Channel &c, std::vector<int> &sum);
	void startTune(int tune);

	DGate::VocFile _voc;
	DGate::MusFile _mus;
	Legend::XmidiPlayer _player;
	std::vector<Channel> _sounds;
	Channel _voice;
	std::vector<int> _sum;
	int _tune = -1, _volume = kVolume;
	double _fade = 0;           // seconds that are left of it
};

#endif
