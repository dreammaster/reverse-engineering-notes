// The audio busses (soundengine::AudioBus and the classes made from it), engine 5.0.3 and later. Reconstructed from the player of
// Nine Noir Lives (engine 5.3, which has its symbols). A bus is an object of the game (table 37): its settings are JSON text, its
// kind says what it does, its links are the busses it plays.
//
//   sound   plays a sound file (volume, balance, pitch, filters, loops)
//   mix     plays its busses together; clips on a blend track follow a value, and automations turn a value into a parameter
//   random  plays one of its busses at a time, by chance or in turn, with pauses between
//   switch  plays the bus that a value picks, crossfading to another when the value changes
//   sync    plays its busses at set times on a timeline, with jumps on it
//
// A sound is only made while the bus of a scene (or of the command "fade bus") is active: see audioBusManager.h. The busses of the
// kind "mixer" are not of these classes: they hold the volumes that the others and the ordinary sounds go through (BusMixer there).
//
// Differences from the original: the busses render at the rate of the output mixer (48000 Hz; the original renders at 44100 and
// OpenAL resamples); the sound files are read when the bus is made, on the engine's thread, not while it renders; the values that
// a bus follows are copied on the engine's thread (Update()), so that the rendering thread reads no game data. The kind "gen"
// (a generator written in script) and the sends to effects are not used by any of the games and are not here.
#pragma once

#include <memory>
#include <vector>

#include "datastruct/visobjref.h"
#include "graphicslib/particleHaduken.h"
#include "soundengine/audioDataSource.h"
#include "soundengine/audioMixer.h"
#include "utils/Json.h"

namespace Visionnaire {
namespace Shared {

namespace soundengine {

/** The rate the busses render at. */
const int kBusSampleRate = AudioMixer::kSampleRate;
/** The most frames a bus is asked for at once (the size of the blocks of a bus that is active). */
const int kBusBlockFrames = 1024;

/** A value of the game (table 20) that a bus follows, as it was at the last Update(). */
struct BusValue {
	TVisObjRef object;
	float value = 0.0f;
	int intValue = 0;
	float minimum = 0.0f;
	float maximum = 0.0f;

	void refresh();
};

typedef std::shared_ptr<BusValue> BusValueRef;

/** The general parameters of a mixer bus, with those of the mixers above it. */
struct BusMixerValues {
	float gain = 1.0f;
	float pitch = 0.0f;
	float pan = 0.0f;
	float lpf = 0.0f;
	float hpf = 0.0f;
};

/** A value that changes a parameter of a bus, or of one of its busses, along a curve. */
struct BusAutomation {
	BusValueRef value;
	int target = -1;    ///< the bus it changes, -1: the bus of the automation
	int parameter = 0;  ///< 0 volume, 1 balance, 2 pitch, 3 low-pass, 4 high-pass, 5 and 6 the pause of a random bus
	int mode = 2;       ///< how the value becomes the parameter: see apply()
	FloatCurveEvaluater curve;

	void load(const JsonValue &entry, const std::vector<BusValueRef> &values);
	/** The parameter's value now. */
	float evaluate() const;
};

class AudioBus {
public:
	AudioBus() = default;
	virtual ~AudioBus() = default;

	AudioBus(const AudioBus &) = delete;
	AudioBus &operator=(const AudioBus &) = delete;

	/** A bus of the same settings and busses, at its start. */
	virtual std::unique_ptr<AudioBus> Clone() const = 0;
	/** Adds nothing: writes up to `frames` frames (stereo, `out` is silent on entry) and returns how many it made; fewer than asked
	 *  for when the bus is over. Called with the output mixer locked. */
	virtual int Process(float *out, int frames) = 0;
	/** Goes to a place, in seconds. */
	virtual void Seek(double /*seconds*/) {
	}
	/** The pause of a random bus, which an automation changes; nothing for the others. */
	virtual void setCycleDelay(float /*seconds*/) {
	}
	/** Reads the values the bus follows (on the engine's thread). */
	virtual void Update();
	/** The settings, and the values that 'sx' (an index) and 'sid' (an id) in them name. */
	virtual void Load(const JsonValue &settings, const std::vector<BusValueRef> &values);

	/** The volume (as a factor), the pitch and the filters of the bus, with those of its parent or its mixer. */
	void UpdateValues();
	void addChild(std::unique_ptr<AudioBus> child);

	const AudioBus *_parent = nullptr;
	const BusMixerValues *_mixer = nullptr;  ///< only for a bus that is not in another one
	int _id = -1;                            ///< the id of the object the bus was made from
	std::vector<std::unique_ptr<AudioBus>> _children;

	// the settings
	float _pitch = 0.0f;     ///< semitones
	float _volumeDb = 0.0f;  ///< decibels
	float _pan = 0.0f;       ///< -1 (left) to 1 (right)
	float _lpf = 0.0f;       ///< 0 to 100
	float _hpf = 0.0f;       ///< 0 to 100
	int _loops = 0;          ///< 0: without end
	bool _looping = false;

	// what UpdateValues() makes of them
	float _volume = 1.0f;
	float _pitchRatio = 1.0f;
	float _lpfNow = 0.0f;
	float _hpfNow = 0.0f;

	/** The gain the bus had in the last block of its parent, to change it without a click. */
	float _previousGain = 0.0f;

protected:
	/** Copies the settings and the busses of `other` into this bus. */
	void CloneFrom(const AudioBus &other);
	/** A silent buffer of `frames` frames for what a bus of this one renders. */
	float *scratch(int frames);

private:
	std::vector<float> _scratch;
};

/** Adds `frames` frames of `in` to `out` with the gain and the balance, going from `previousGain` to `gain` over the first
 *  frames; `previousGain` becomes `gain`. */
void mixBusFrames(float *out, const float *in, int frames, float gain, float pan, float &previousGain);

/** A second order filter (the shelf filters of OpenAL Soft). */
struct BusFilter {
	float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
	float x1[2] = {}, x2[2] = {}, y1[2] = {}, y2[2] = {};

	void setShelf(bool high, float gain);
	float process(float sample, int channel);
};

/** "sound": a sound file. */
class AudioSourceBus : public AudioBus {
public:
	std::unique_ptr<AudioBus> Clone() const override;
	int Process(float *out, int frames) override;
	void Seek(double seconds) override;
	void Load(const JsonValue &settings, const std::vector<BusValueRef> &values) override;

private:
	bool open();
	/** The next frame of the file into `_next`; false at the end (after the loops). */
	bool readFrame();

	std::shared_ptr<std::vector<char>> _data;  ///< the file
	std::unique_ptr<AudioDataSource> _source;
	std::vector<short> _decoded;
	size_t _decodedPosition = 0;
	int _loopsDone = 0;
	double _fraction = 0.0;  ///< where the output is between `_current` and `_next`
	float _current[2] = {};
	float _next[2] = {};
	bool _primed = false;
	bool _ended = false;
	BusFilter _lowPass;
	BusFilter _highPass;
};

/** "mix": all the busses at once. */
class MixBus : public AudioBus {
public:
	std::unique_ptr<AudioBus> Clone() const override;
	int Process(float *out, int frames) override;
	void Seek(double seconds) override;
	void Update() override;
	void Load(const JsonValue &settings, const std::vector<BusValueRef> &values) override;

private:
	/** A part of a blend track: the bus `child` is heard while the value is between `start` and `start + length`. */
	struct Clip {
		int child = -1;
		float start = 0.0f;
		float length = 0.0f;
		bool fadeIn = false;
		bool fadeOut = false;
		float fadeInEnd = 0.0f;     ///< the part of the clip over which it fades in
		float fadeOutStart = 1.0f;  ///< the part of the clip after which it fades out
	};

	struct BlendTrack {
		BusValueRef value;
		std::vector<Clip> clips;
	};

	std::vector<BlendTrack> _tracks;
	std::vector<BusAutomation> _automations;
};

/** "switch": the bus that a value picks (the value 1 is the first one). */
class SwitchBus : public AudioBus {
public:
	std::unique_ptr<AudioBus> Clone() const override;
	int Process(float *out, int frames) override;
	void Seek(double seconds) override;
	void Update() override;
	void Load(const JsonValue &settings, const std::vector<BusValueRef> &values) override;

private:
	/** The index the value picks now, -1: none. */
	int selection() const;
	std::unique_ptr<AudioBus> makeChild(int index);
	/** Starts the bus of the selection anew; false when there is none. */
	bool emitBus();

	BusValueRef _value;
	bool _continuous = false;
	bool _crossFade = false;
	int _crossFadeLength = 0;  ///< milliseconds

	std::unique_ptr<AudioBus> _currentBus;
	std::unique_ptr<AudioBus> _nextBus;
	int _currentIndex = -1;
	double _elapsed = 0.0;
	double _fadeStart = 0.0;
	bool _fading = false;
	bool _first = true;
	bool _seeked = false;
};

/** "random": one bus after the other. */
class RandomBus : public AudioBus {
public:
	std::unique_ptr<AudioBus> Clone() const override;
	int Process(float *out, int frames) override;
	void Load(const JsonValue &settings, const std::vector<BusValueRef> &values) override;
	void setCycleDelay(float seconds) override {
		_cycleDelay = seconds;
	}

private:
	void startOne();

	bool _random = true;
	bool _continuous = false;
	int _cycleType = 1;  ///< 1: the pause follows a sound, 2: sounds follow each other, 3: a sound every `_cycleDelay`
	float _cycleDelay = 1.0f;  ///< seconds
	float _delay = 1.0f;       ///< seconds before the first sound
	float _pitchRange = 0.0f;
	float _volumeRange = 0.0f;
	int _dontRepeat = 0;

	std::vector<std::unique_ptr<AudioBus>> _playing;
	double _elapsed = 0.0;
	bool _first = true;
};

/** "sync": busses at set places of a timeline. */
class SyncBus : public AudioBus {
public:
	std::unique_ptr<AudioBus> Clone() const override;
	int Process(float *out, int frames) override;
	void Seek(double seconds) override;
	void Update() override;
	void Load(const JsonValue &settings, const std::vector<BusValueRef> &values) override;

private:
	struct Track {
		double position = 0.0;  ///< seconds
		double length = 0.0;
		double offset = 0.0;    ///< where in the bus the clip begins
		int child = -1;
	};

	struct Marker {
		int id = -1;
		double position = 0.0;
		int type = 0;    ///< 0: a place to jump to, 1: a jump to the marker `target`, 2: a jump to the start
		int target = -1;
		int comparison = 0;
		int wanted = 0;
		BusValueRef value;
	};

	struct Playing {
		size_t track;
		int wait;  ///< the frames before it begins
		std::unique_ptr<AudioBus> bus;
	};

	/** Whether the condition of the marker holds. */
	bool isActive(const Marker &marker) const;
	/** The first jump at or after the present place that is within `seconds`, and where it goes. */
	bool findJump(double seconds, double &at, double &to) const;
	void start(size_t track, double offset, int wait);
	/** Renders `frames` frames from the present place, starting the tracks that begin in them. */
	void render(float *out, int frames);

	std::vector<Track> _tracks;
	std::vector<Marker> _markers;
	std::vector<BusAutomation> _automations;
	std::vector<Playing> _playing;
	double _position = 0.0;
	int _loopsDone = 0;
};

/** The bus of an object of the game, with its busses; null when it has none that can be made. Reads the sound files. */
std::unique_ptr<AudioBus> BusFromObject(const TVisObjRef &object);

/** The settings of a bus (the text of the object: single quotes are double ones, backticks are single ones). */
bool parseBusSettings(const char *text, JsonValue &out);

} // End of namespace soundengine

} // End of namespace Shared
} // End of namespace Visionnaire
