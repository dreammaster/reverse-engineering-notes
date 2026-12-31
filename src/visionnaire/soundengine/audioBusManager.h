// The audio busses that are playing and the mixer busses. In the original these are the functions about busses of TSoundBase
// (BusActivate, FadeInBus, FadeOutBus, BusValuesUpdate) with its list of soundengine::AudioBusBridge, and soundengine::AudioMixer
// with TSoundFFMPEG::LoadMixers (engine 5.3). The names of the classes here are not the original ones where those are taken
// (soundengine::AudioMixer is the output mixer in this code).
#pragma once

#include <memory>
#include <vector>

#include "datastruct/visobjref.h"
#include "datastruct/vlist.h"
#include "soundengine/audioBus.h"
#include "soundengine/audioMixer.h"

namespace Visionnaire {
namespace Shared {

enum class TSoundTypeEnum;

namespace soundengine {

/** A mixer bus (the bus kind "mixer"; the original's soundengine::AudioMixer): volume, pitch, balance and filters for every
 *  sound that goes through it, on top of those of the mixer it is in. The four at the top take the general volumes. */
struct BusMixer {
	TVisObjRef object;
	const BusMixer *parent = nullptr;
	int master = -1;  ///< which general volume: 0 music, 1 sounds, 2 speech, 3 movies

	// its settings
	float volumeDb = 0.0f;
	float pitch = 0.0f;
	float pan = 0.0f;
	float lpf = 0.0f;
	float hpf = 0.0f;

	/** With the mixers above and the general volume: what a bus goes through. */
	BusMixerValues values;
	/** The volume of the settings alone, without the general volume: for the sounds that have it already. */
	float settingsGain = 1.0f;
};

/** A bus that is active: renders it into the output mixer, with its fades (soundengine::AudioBusBridge). */
class AudioBusBridge : public AudioSource {
public:
	AudioBusBridge(const TVisObjRef &object, std::unique_ptr<AudioBus> bus, const BusMixer *mixer);

	/** Fades in or out over `milliseconds` (at once for 0) on the curve: 1 square root, 2 square, 3 the sixth power, else a line. */
	void FadeIn(int curve, int milliseconds);
	void FadeOut(int curve, int milliseconds);
	void Pause() {
		_paused = true;
	}
	void Play() {
		_paused = false;
	}

	void Mix(float *out, int frames) override;

	const TVisObjRef &object() const {
		return _object;
	}
	AudioBus &bus() {
		return *_bus;
	}
	bool isFinished() const {
		return _finished;
	}
	bool isFadingOut() const {
		return _fadingOut;
	}

	bool _activatedByScene = false;
	float _listenerGain = 1.0f;  ///< the volume of the whole engine

private:
	void startFade(int curve, int milliseconds, bool out);
	float fadeGain() const;
	/** Renders the next block. */
	void render();

	TVisObjRef _object;
	std::unique_ptr<AudioBus> _bus;
	const BusMixer *_mixer;

	int _fadeCurve = 0;
	long long _fadeFrames = 0;
	long long _fadeElapsed = 0;
	bool _fadingOut = false;
	bool _paused = false;
	bool _finished = false;

	float _previousGain = 0.0f;
	std::vector<float> _block;
	int _blockPosition = 0;  ///< the frames of the block that have gone out
};

class AudioBusManager {
public:
	AudioBusManager() = default;
	~AudioBusManager();

	AudioBusManager(const AudioBusManager &) = delete;
	AudioBusManager &operator=(const AudioBusManager &) = delete;

	/** Reads the mixer busses of the game (and stops the busses that play). */
	void loadMixers(const TVisObjRef &game);
	/** The general volumes (percent) and whether all is muted. */
	void setVolumes(int music, int sound, int speech, int movie, int global, bool muted);

	/** The busses of a scene: those that play already go on, those of the scene before fade out, the new ones fade in. */
	void activate(TVList *busses);
	void fadeIn(const TVisObjRef &bus, int curve, int milliseconds);
	void fadeOut(const TVisObjRef &bus, int curve, int milliseconds);
	/** Reads the values the busses follow and lets go of those that are over; once a frame. */
	void update();
	void pauseAll();
	void continueAll();
	/** Stops and lets go of every bus. */
	void clear();

	/** The volume (a factor) that the mixer busses give an ordinary sound of the kind that is on the bus `bus` (a bus, a
	 *  character, or nothing). */
	float mixerGain(const TVisObjRef &bus, TSoundTypeEnum type) const;

private:
	const BusMixer *findMixer(const TVisObjRef &object) const;
	void updateMixer(BusMixer &mixer);
	void updateMixers();
	AudioBusBridge *findBridge(const TVisObjRef &object);
	void add(const TVisObjRef &object, bool byScene, int curve, int milliseconds);

	std::vector<std::unique_ptr<BusMixer>> _mixers;  // a mixer comes after its parent
	std::vector<std::unique_ptr<AudioBusBridge>> _active;
	TVisObjRef _game;

	int _volumes[5] = { 100, 100, 100, 100, 100 };  // music, sounds, speech, movies, the whole engine
	bool _muted = false;
};

} // End of namespace soundengine

} // End of namespace Shared
} // End of namespace Visionnaire
