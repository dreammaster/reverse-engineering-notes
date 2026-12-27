/*
 * Mixes the sounds being played into one stream. A sound is known by a handle of the caller's choosing; starting one under a handle that is in use
 * replaces it. Volumes run from 0 to 1 and fades are linear. Nothing here knows about the machine's sound output: render() fills buffers for it.
 */
#ifndef QFG5_MIXER_H
#define QFG5_MIXER_H

#include "audio.h"
#include "spk.h"
#include <map>
#include <memory>

typedef std::shared_ptr<const PcmAudio> SoundPtr;

/// The sound effects and music of HDN.SPK (resources of type 11), decoded when first asked for.
class SoundBank {
public:
	/// The archive must stay open while the bank is used.
	explicit SoundBank(const SpkArchive *hdn) : _hdn(hdn) {
	}
	/// NULL if there is no such sound.
	SoundPtr get(uint32_t id);
	/// Forget what has been decoded (the music is large). Sounds still playing keep theirs.
	void flush() {
		_cache.clear();
	}

private:
	const SpkArchive *_hdn;
	std::map<uint32_t, SoundPtr> _cache;
};

class Mixer {
public:
	enum { kRate = 22050 };
	/// What the player sets the volume of, as on the original's Controls page.
	enum Group { kEffects, kSpeech, kMusic, kGroups };

	Mixer() {
		for (int i = 0; i < kGroups; i++)
			_groups[i] = 1.0;
	}
	/// Start a sound after `delayMs`. `loops` is how often it is played again: -1 for ever.
	void play(uint32_t handle, const SoundPtr &sound, double volume, int loops = 0, uint32_t delayMs = 0, Group group = kEffects);
	/// How loud everything of a group is, 0 to 1, over and above each sound's own volume.
	void setGroupVolume(Group group, double volume) {
		_groups[group] = volume < 0 ? 0 : volume > 1 ? 1 : volume;
	}
	double groupVolume(Group group) const {
		return _groups[group];
	}
	/// What is to be played when the sound of `handle` has ended; the loop count is then that of `handle`, the first sound being played once.
	void queue(uint32_t handle, const SoundPtr &next);
	void stop(uint32_t handle);
	void stopAll() {
		_channels.clear();
	}
	void setVolume(uint32_t handle, double volume);
	/// Go to `volume` over `ms` milliseconds, then stop if `stopAfter`.
	void fade(uint32_t handle, double volume, uint32_t ms, bool stopAfter);
	bool playing(uint32_t handle) const {
		return _channels.count(handle) != 0;
	}
	size_t playingCount() const {
		return _channels.size();
	}
	/// The next `frames` of stereo output at kRate (2 * frames samples).
	void render(int16_t *out, size_t frames);

private:
	struct Channel {
		SoundPtr sound, next;
		int loops;
		uint32_t delay;            ///< frames still to wait
		double position;           ///< in frames of the sound
		double volume, target, step;   ///< step is the change of volume per output frame
		bool stopAtTarget;
		Group group;
	};
	std::map<uint32_t, Channel> _channels;
	double _groups[kGroups];
};

#endif
