#include "soundengine/audioBus.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

#include "baselib/TComposedFileManager.h"
#include "baselib/TMemoryBuffer.h"
#include "baselib/file.h"
#include "datastruct/vlist.h"
#include "stubs/WxStub.h"
#include "vstables/fieldIds.h"

namespace Visionnaire {
namespace Shared {

namespace soundengine {

namespace {

/** The frames over which a new gain takes over from the one before. */
const int kRampFrames = 64;
/** The quietest a bus goes, in decibels: it is silent there. */
const float kSilentDb = -100.0f;
const float kSilentGain = 0.00001f;
/** The corner of the two shelf filters, in Hz. */
const float kShelfFrequency = 500.0f;
/** The most busses one inside the other (the data has no loops; this ends one that has). */
const int kMaxBusDepth = 16;

float clampValue(float value, float low, float high) {
	return std::max(low, std::min(value, high));
}

float gainOfDecibels(float decibels) {
	return decibels <= kSilentDb ? 0.0f : std::pow(10.0f, decibels / 20.0f);
}

float decibelsOfGain(float gain) {
	return gain > kSilentGain ? 20.0f * std::log10(gain) : kSilentDb;
}

/** The sounds a random bus has played lately, by the id of the bus: the history outlasts the bus (the original's is static). */
std::vector<int> &historyOf(int id) {
	static std::map<int, std::vector<int>> histories;

	return histories[id];
}

int idOf(const TVisObjRef &object) {
	int id = -1;

	std::memcpy(&id, object.GetId(), sizeof(id));
	return id;
}

} // End of anonymous namespace

void BusValue::refresh() {
	value = object.GetFloat(kValueFloat);
	intValue = object.GetInt(kValueInt);
	minimum = static_cast<float>(object.GetInt(kValueRandomMin));
	maximum = static_cast<float>(object.GetInt(kValueRandomMax));
}

/** The value that "sx" (an index into the values of the bus) or "sid" (the id of one of them) names. */
static BusValueRef valueOf(const JsonValue &entry, const std::vector<BusValueRef> &values) {
	if (entry.has("sid")) {
		const int id = entry["sid"].asInt(-1);

		for (const BusValueRef &value : values) {
			// (the low part of the id of an object is its number in the table)
			if ((idOf(value->object) & 0xFFFFFF) == id)
				return value;
		}

		return BusValueRef();
	}

	const int index = entry["sx"].asInt(-1);

	if (index < 0 || index >= static_cast<int>(values.size()))
		return BusValueRef();

	return values[index];
}

void BusAutomation::load(const JsonValue &entry, const std::vector<BusValueRef> &values) {
	value = valueOf(entry, values);
	target = entry["tid"].asInt(-1);
	parameter = entry["t"].asInt(0);
	mode = entry["m"].asInt(2);

	for (const JsonValue &time : entry["c"].items())
		curve._times.push_back(time.asFloat());

	for (const JsonValue &point : entry["cv"].items())
		curve._values.push_back(point.asFloat());

	// (a curve has a value for each of its times)
	const size_t count = std::min(curve._times.size(), curve._values.size());

	curve._times.resize(count);
	curve._values.resize(count);
}

float BusAutomation::evaluate() const {
	const float input = value ? value->value : 0.0f;

	switch (mode) {
	case 0:
		return curve.eval(input);
	case 1:
		return std::pow(10.0f, input / 20.0f);
	case 3:
		return std::sqrt(std::max(input, 0.0f));
	case 4:
		return input * 0.01f;
	case 5:
		return input * 100.0f;
	default:
		return input;
	}
}

/** Sets the parameter of an automation on the bus it changes. */
static void applyAutomation(const BusAutomation &automation, AudioBus &bus) {
	float value = automation.evaluate();

	switch (automation.parameter) {
	case 0:
		value = std::min(value, 2.0f);
		bus._volume = value;
		bus._volumeDb = decibelsOfGain(value);
		break;
	case 1:
		bus._pan = clampValue(value, -1.0f, 1.0f);
		break;
	case 2:
		bus._pitch = clampValue(value, -24.0f, 24.0f);
		break;
	case 3:
		bus._lpf = clampValue(value, 0.0f, 100.0f);
		break;
	case 4:
		bus._hpf = clampValue(value, 0.0f, 100.0f);
		break;
	case 5:
	case 6:
		bus.setCycleDelay(clampValue(value, 0.001f, 100000.0f));
		break;
	default:
		break;
	}
}

void mixBusFrames(float *out, const float *in, int frames, float gain, float pan, float &previousGain) {
	const float left = clampValue(1.0f - pan, 0.0f, 1.0f);
	const float right = clampValue(1.0f + pan, 0.0f, 1.0f);
	const float step = (gain - previousGain) / kRampFrames;
	float now = previousGain;

	for (int i = 0; i < frames; i++) {
		if (i < kRampFrames)
			now += step;
		else
			now = gain;

		out[i * 2] += in[i * 2] * left * now;
		out[i * 2 + 1] += in[i * 2 + 1] * right * now;
	}

	previousGain = gain;
}

void AudioBus::UpdateValues() {
	float pitch = _pitch;

	_lpfNow = _lpf;
	_hpfNow = _hpf;

	if (_mixer) {
		pitch += _mixer->pitch;
		_lpfNow = std::max(_lpfNow, _mixer->lpf);
		_hpfNow = std::max(_hpfNow, _mixer->hpf);
	}

	// (a semitone is the twelfth root of two)
	_pitchRatio = std::pow(2.0f, pitch / 12.0f);

	if (_parent) {
		_lpfNow = std::max(_lpfNow, _parent->_lpfNow);
		_hpfNow = std::max(_hpfNow, _parent->_hpfNow);
		_pitchRatio *= _parent->_pitchRatio;
	}

	_volume = gainOfDecibels(_volumeDb);
}

void AudioBus::addChild(std::unique_ptr<AudioBus> child) {
	child->_parent = this;
	_children.push_back(std::move(child));
}

void AudioBus::Update() {
	for (const std::unique_ptr<AudioBus> &child : _children)
		child->Update();
}

void AudioBus::Load(const JsonValue &settings, const std::vector<BusValueRef> &/*values*/) {
	if (!settings.has("volume"))
		return;

	_volumeDb = settings["volume"].asFloat();
	_pan = settings["pan"].asFloat();
	_pitch = settings["pitch"].asFloat();
	_hpf = settings["hpf"].asFloat();
	_lpf = settings["lpf"].asFloat();

	if (settings.has("loops")) {
		_loops = settings["loops"].asInt();
		_looping = settings["looping"].asBool();
	}
}

void AudioBus::CloneFrom(const AudioBus &other) {
	_id = other._id;
	_pitch = other._pitch;
	_volumeDb = other._volumeDb;
	_pan = other._pan;
	_lpf = other._lpf;
	_hpf = other._hpf;
	_loops = other._loops;
	_looping = other._looping;
	_volume = gainOfDecibels(_volumeDb);

	for (const std::unique_ptr<AudioBus> &child : other._children)
		addChild(child->Clone());
}

float *AudioBus::scratch(int frames) {
	_scratch.assign(static_cast<size_t>(frames) * 2, 0.0f);
	return _scratch.data();
}

// The shelf filters of OpenAL Soft 1.16 (ALfilterState_setParams), which the original uses, with the slope 0.75.
void BusFilter::setShelf(bool high, float gain) {
	gain = std::max(gain, kSilentGain);

	const float w0 = 6.28318530718f * kShelfFrequency / kBusSampleRate;
	const float cosine = std::cos(w0);
	const float alpha = std::sin(w0) / 2.0f * std::sqrt((gain + 1.0f / gain) * (1.0f / 0.75f - 1.0f) + 2.0f);
	const float beta = 2.0f * std::sqrt(gain) * alpha;
	const float sign = high ? 1.0f : -1.0f;
	const float a0 = (gain + 1.0f) - sign * (gain - 1.0f) * cosine + beta;

	b0 = gain * ((gain + 1.0f) + sign * (gain - 1.0f) * cosine + beta) / a0;
	b1 = -sign * 2.0f * gain * ((gain - 1.0f) + sign * (gain + 1.0f) * cosine) / a0;
	b2 = gain * ((gain + 1.0f) + sign * (gain - 1.0f) * cosine - beta) / a0;
	a1 = sign * 2.0f * ((gain - 1.0f) - sign * (gain + 1.0f) * cosine) / a0;
	a2 = ((gain + 1.0f) - sign * (gain - 1.0f) * cosine - beta) / a0;
}

float BusFilter::process(float sample, int channel) {
	const float result = b0 * sample + b1 * x1[channel] + b2 * x2[channel] - a1 * y1[channel] - a2 * y2[channel];

	x2[channel] = x1[channel];
	x1[channel] = sample;
	y2[channel] = y1[channel];
	y1[channel] = result;
	return result;
}

std::unique_ptr<AudioBus> AudioSourceBus::Clone() const {
	std::unique_ptr<AudioSourceBus> copy(new AudioSourceBus());

	copy->CloneFrom(*this);
	copy->_data = _data;
	return copy;
}

void AudioSourceBus::Load(const JsonValue &settings, const std::vector<BusValueRef> &values) {
	AudioBus::Load(settings, values);

	const std::string &name = settings["src"].asString();

	if (name.empty())
		return;

	const wxString path(name.c_str());
	TFile input;
	TMemoryBuffer buffer;

	if (!TComposedFileManager::Open(input, wxFileName(path.ToStdWstring()))) {
		if (wxLog::loglevel >= 0)
			wxLog::logexpanded(L"The sound '%s' of an audio bus cannot be opened.", path.wc_str());

		return;
	}

	input.ReadToBuf(buffer, 0);

	const char *bytes = reinterpret_cast<const char *>(buffer.GetData());

	_data = std::make_shared<std::vector<char>>(bytes, bytes + buffer.GetLen());
}

bool AudioSourceBus::open() {
	if (_source)
		return true;

	if (!_data || _data->empty())
		return false;

	_source.reset(AudioDataSource::TestOpen(_data->data(), _data->size()));

	if (_source && (_source->GetChannels() < 1 || _source->GetSampleRate() <= 0))
		_source.reset();

	if (!_source)
		_data.reset();

	return _source != nullptr;
}

bool AudioSourceBus::readFrame() {
	const int channels = _source->GetChannels();

	if (_decodedPosition + channels > _decoded.size()) {
		_decoded.resize(static_cast<size_t>(2048) * channels);
		_decodedPosition = 0;

		int bytes = _source->FillBuffer(reinterpret_cast<char *>(_decoded.data()), _decoded.size() * sizeof(short));

		if (bytes <= 0 && _looping && (_loops == 0 || _loopsDone < _loops)) {
			_source->Seek(0);
			_loopsDone++;
			bytes = _source->FillBuffer(reinterpret_cast<char *>(_decoded.data()), _decoded.size() * sizeof(short));
		}

		_decoded.resize(bytes > 0 ? bytes / sizeof(short) : 0);

		if (_decoded.size() < static_cast<size_t>(channels))
			return false;
	}

	_next[0] = _decoded[_decodedPosition] / 32768.0f;
	_next[1] = channels > 1 ? _decoded[_decodedPosition + 1] / 32768.0f : _next[0];
	_decodedPosition += channels;
	return true;
}

int AudioSourceBus::Process(float *out, int frames) {
	UpdateValues();

	if (_ended || !open())
		return 0;

	const double step = static_cast<double>(_source->GetSampleRate()) * std::max(_pitchRatio, 0.01f) / kBusSampleRate;
	int made = 0;

	if (!_primed) {
		if (!readFrame()) {
			_ended = true;
			return 0;
		}

		_current[0] = _next[0];
		_current[1] = _next[1];
		_primed = true;
		_fraction = 0.0;

		if (!readFrame())
			_ended = true;
	}

	for (; made < frames; made++) {
		while (_fraction >= 1.0 && !_ended) {
			_current[0] = _next[0];
			_current[1] = _next[1];
			_fraction -= 1.0;

			if (!readFrame())
				_ended = true;
		}

		if (_ended)
			break;

		const float fraction = static_cast<float>(_fraction);

		out[made * 2] = _current[0] + (_next[0] - _current[0]) * fraction;
		out[made * 2 + 1] = _current[1] + (_next[1] - _current[1]) * fraction;
		_fraction += step;
	}

	// (the volume of the sound itself is applied by the bus it is in)
	const float highGain = 1.0f - std::sqrt(_lpfNow / 101.0f);
	const float lowGain = 1.0f - std::sqrt(_hpfNow / 101.0f);

	if (highGain < 1.0f) {
		_lowPass.setShelf(true, highGain);

		for (int i = 0; i < made * 2; i++)
			out[i] = _lowPass.process(out[i], i & 1);
	}

	if (lowGain < 1.0f) {
		_highPass.setShelf(false, lowGain);

		for (int i = 0; i < made * 2; i++)
			out[i] = _highPass.process(out[i], i & 1);
	}

	return made;
}

void AudioSourceBus::Seek(double seconds) {
	if (!open())
		return;

	_source->Seek(static_cast<int>(std::max(seconds, 0.0) * 1000.0));
	_decoded.clear();
	_decodedPosition = 0;
	_primed = false;
	_ended = false;
}

std::unique_ptr<AudioBus> MixBus::Clone() const {
	std::unique_ptr<MixBus> copy(new MixBus());

	copy->CloneFrom(*this);
	copy->_tracks = _tracks;
	copy->_automations = _automations;
	return copy;
}

void MixBus::Load(const JsonValue &settings, const std::vector<BusValueRef> &values) {
	AudioBus::Load(settings, values);

	for (const JsonValue &entry : settings["auto"].items()) {
		_automations.emplace_back();
		_automations.back().load(entry, values);
	}

	for (const JsonValue &entry : settings["blendtracks"].items()) {
		BlendTrack track;

		track.value = valueOf(entry, values);

		for (const JsonValue &part : entry["c"].items()) {
			Clip clip;

			clip.child = part["id"].asInt(-1);
			clip.start = part["s"].asFloat();
			clip.length = part["l"].asFloat();
			clip.fadeIn = part["mi"].asBool();
			clip.fadeOut = part["mo"].asBool();
			clip.fadeInEnd = part["bi"].asFloat();
			clip.fadeOutStart = part["bo"].asFloat(1.0f);
			track.clips.push_back(clip);
		}

		_tracks.push_back(track);
	}
}

void MixBus::Update() {
	for (BlendTrack &track : _tracks) {
		if (track.value)
			track.value->refresh();
	}

	for (BusAutomation &automation : _automations) {
		if (automation.value)
			automation.value->refresh();
	}

	AudioBus::Update();
}

int MixBus::Process(float *out, int frames) {
	const int count = static_cast<int>(_children.size());

	for (const BusAutomation &automation : _automations) {
		if (automation.target == -1)
			applyAutomation(automation, *this);
		else if (automation.target >= 0 && automation.target < count)
			applyAutomation(automation, *_children[automation.target]);
	}

	UpdateValues();

	std::vector<float> gains(count);

	for (int i = 0; i < count; i++)
		gains[i] = gainOfDecibels(_children[i]->_volumeDb);

	for (const BlendTrack &track : _tracks) {
		if (!track.value)
			continue;

		const BusValue &value = *track.value;
		const float range = value.maximum - value.minimum;
		const float position = range != 0.0f ? (value.value - value.minimum) / range : 0.0f;

		for (size_t i = 0; i < track.clips.size(); i++) {
			const Clip &clip = track.clips[i];

			if (clip.child < 0 || clip.child >= count)
				continue;

			const float end = clip.start + clip.length;

			if (position < clip.start - 0.01f || position > end + 0.01f) {
				gains[clip.child] = 0.0f;
				continue;
			}

			float gain = 1.0f;

			if (clip.fadeIn && position < clip.start + clip.fadeInEnd * clip.length) {
				const float part = (position - clip.start) / (clip.fadeInEnd * clip.length);

				gain = std::sqrt(clampValue(part, 0.0f, 1.0f));
			} else if (clip.fadeOut) {
				const float from = clip.start + clip.length * clip.fadeOutStart;

				if (position > from) {
					const float part = (position - from) / (clip.length * (1.0f - clip.fadeOutStart));

					gain = 1.0f - std::sqrt(clampValue(part, 0.0f, 1.0f));
				}
			} else if (!clip.fadeIn && i > 0 && track.clips[i - 1].start + track.clips[i - 1].length > position) {
				// (where two clips overlap, one goes over into the other)
				const float overlap = track.clips[i - 1].start + track.clips[i - 1].length - clip.start;

				gain = overlap > 0.0f ? std::sqrt(clampValue((position - clip.start) / overlap, 0.0f, 1.0f)) : 1.0f;
			} else if (i + 1 < track.clips.size() && position > track.clips[i + 1].start) {
				const float overlap = end - track.clips[i + 1].start;

				if (overlap > 0.0f)
					gain = 1.0f - std::sqrt(clampValue((position - track.clips[i + 1].start) / overlap, 0.0f, 1.0f));
			}

			gains[clip.child] = gainOfDecibels(_children[clip.child]->_volumeDb) * gain;
		}
	}

	for (int i = 0; i < count; i++) {
		AudioBus &child = *_children[i];

		// (a bus that is silent does not go on)
		if (gains[i] < kSilentGain && child._previousGain < kSilentGain)
			continue;

		// (the volume of the mix is in its busses, and again where the mix itself is mixed: as the original has it)
		const float gain = gains[i] * _volume;
		float *buffer = scratch(frames);
		const int made = child.Process(buffer, frames);

		mixBusFrames(out, buffer, made, gain, child._pan, child._previousGain);
	}

	return frames;
}

void MixBus::Seek(double seconds) {
	for (const std::unique_ptr<AudioBus> &child : _children)
		child->Seek(seconds);
}

std::unique_ptr<AudioBus> SwitchBus::Clone() const {
	std::unique_ptr<SwitchBus> copy(new SwitchBus());

	copy->CloneFrom(*this);
	copy->_value = _value;
	copy->_continuous = _continuous;
	copy->_crossFade = _crossFade;
	copy->_crossFadeLength = _crossFadeLength;
	return copy;
}

void SwitchBus::Load(const JsonValue &settings, const std::vector<BusValueRef> &values) {
	AudioBus::Load(settings, values);
	_value = valueOf(settings, values);
	_continuous = settings["cont"].asBool();
	_crossFade = settings["cfade"].asBool();
	_crossFadeLength = settings["cflen"].asInt();
}

void SwitchBus::Update() {
	if (_value)
		_value->refresh();

	AudioBus::Update();
}

int SwitchBus::selection() const {
	const int index = _value ? static_cast<int>(_value->value) - 1 : -1;

	return (index >= 0 && index < static_cast<int>(_children.size())) ? index : -1;
}

std::unique_ptr<AudioBus> SwitchBus::makeChild(int index) {
	std::unique_ptr<AudioBus> bus = _children[index]->Clone();

	bus->_parent = this;

	if (_seeked)
		bus->Seek(_elapsed);

	return bus;
}

bool SwitchBus::emitBus() {
	const int index = selection();

	_currentBus.reset();

	if (index < 0)
		return false;

	_currentBus = makeChild(index);
	_currentIndex = index;
	return true;
}

int SwitchBus::Process(float *out, int frames) {
	UpdateValues();

	const double seconds = static_cast<double>(frames) / kBusSampleRate;

	if (_first) {
		_first = false;
		emitBus();
	}

	if (!_currentBus && !_fading) {
		if (!_seeked && !_continuous && !_crossFade)
			return 0;

		// (a switch that waits for its value is silent, not over)
		if (!emitBus()) {
			_elapsed += seconds;
			return frames;
		}
	}

	if (_crossFade && !_fading) {
		const int index = selection();

		if (index != _currentIndex) {
			if (index >= 0)
				_nextBus = makeChild(index);

			_currentIndex = index;
			_fading = true;
			_fadeStart = _elapsed;
		}
	}

	if (_fading) {
		const double length = std::max(_crossFadeLength, 1) / 1000.0;
		const float part = static_cast<float>((_elapsed - _fadeStart) / length);

		if (part >= 1.0f) {
			_currentBus = std::move(_nextBus);
			_fading = false;

			if (!_currentBus) {
				_elapsed += seconds;
				return frames;
			}
		} else {
			const float in = std::sqrt(std::max(part, 0.0f));
			AudioBus *busses[] = { _currentBus.get(), _nextBus.get() };
			const float gains[] = { 1.0f - in, in };

			for (int i = 0; i < 2; i++) {
				if (!busses[i])
					continue;

				float *buffer = scratch(frames);
				const int made = busses[i]->Process(buffer, frames);

				mixBusFrames(out, buffer, made, gains[i] * busses[i]->_volume, busses[i]->_pan, busses[i]->_previousGain);
			}

			_elapsed += seconds;
			return frames;
		}
	}

	float *buffer = scratch(frames);
	int made = _currentBus->Process(buffer, frames);

	mixBusFrames(out, buffer, made, _currentBus->_volume, 0.0f, _currentBus->_previousGain);
	_elapsed += seconds;

	// (a continuous switch begins its sound again when it is over)
	if (made < frames && _continuous && emitBus()) {
		buffer = scratch(frames - made);
		const int rest = _currentBus->Process(buffer, frames - made);

		_currentBus->_previousGain = _currentBus->_volume;
		mixBusFrames(out + made * 2, buffer, rest, _currentBus->_volume, 0.0f, _currentBus->_previousGain);
		made += rest;
	}

	return made;
}

void SwitchBus::Seek(double seconds) {
	_elapsed = seconds;
	_seeked = true;

	if (_currentBus)
		_currentBus->Seek(seconds);

	if (_nextBus)
		_nextBus->Seek(seconds);
}

std::unique_ptr<AudioBus> RandomBus::Clone() const {
	std::unique_ptr<RandomBus> copy(new RandomBus());

	copy->CloneFrom(*this);
	copy->_random = _random;
	copy->_continuous = _continuous;
	copy->_cycleType = _cycleType;
	copy->_cycleDelay = _cycleDelay;
	copy->_delay = _delay;
	copy->_pitchRange = _pitchRange;
	copy->_volumeRange = _volumeRange;
	copy->_dontRepeat = _dontRepeat;
	return copy;
}

void RandomBus::Load(const JsonValue &settings, const std::vector<BusValueRef> &values) {
	AudioBus::Load(settings, values);

	if (!settings.has("random"))
		return;

	_random = settings["random"].asInt() == 1;
	_continuous = settings["continuous"].asInt() == 1;
	_cycleType = settings["ctype"].asInt(1);
	_cycleDelay = settings["cdelay"].asFloat(1.0f);
	_delay = settings["delay"].asFloat(1.0f);

	if (settings.has("pitchr")) {
		_pitchRange = settings["pitchr"].asFloat();
		_volumeRange = settings["volr"].asFloat();
		_dontRepeat = settings["dontrp"].asInt();
	}
}

void RandomBus::startOne() {
	const int count = static_cast<int>(_children.size());

	_playing.clear();

	if (!count)
		return;

	std::vector<int> &history = historyOf(_id);
	int index = 0;

	if (_random) {
		const size_t keep = static_cast<size_t>(std::max(0, std::min(_dontRepeat, count - 1)));

		while (history.size() > keep)
			history.erase(history.begin());

		do {
			index = std::min(static_cast<int>(RandF(count - 0.001f)), count - 1);
		} while (std::find(history.begin(), history.end(), index) != history.end());
	} else {
		if (!history.empty())
			index = (history.back() + 1) % count;

		history.clear();
	}

	std::unique_ptr<AudioBus> bus = _children[index]->Clone();

	bus->_parent = this;

	if (_pitchRange != 0.0f)
		bus->_pitch = (RandF(2.0f) - 1.0f) * _pitchRange;

	if (_volumeRange != 0.0f)
		bus->_volumeDb = -RandF(1.0f) * _volumeRange;

	history.push_back(index);
	_playing.push_back(std::move(bus));
}

int RandomBus::Process(float *out, int frames) {
	UpdateValues();

	const double seconds = static_cast<double>(frames) / kBusSampleRate;

	if (_first) {
		if (_continuous && _cycleType == 1) {
			_elapsed += seconds;

			if (_elapsed <= _delay)
				return frames;
		}

		_first = false;
		_elapsed = 0.0;
		startOne();
	} else if (_continuous && (_cycleType == 3 || (_cycleType == 1 && _playing.empty()))) {
		_elapsed += seconds;

		if (_elapsed > _cycleDelay) {
			_elapsed = 0.0;
			startOne();
		}
	}

	int produced = 0;
	bool ended = false;

	for (size_t i = 0; i < _playing.size();) {
		AudioBus &bus = *_playing[i];
		float *buffer = scratch(frames);
		const int made = bus.Process(buffer, frames);

		mixBusFrames(out, buffer, made, bus._volume, bus._pan, bus._previousGain);
		produced = std::max(produced, made);

		if (made < frames) {
			_playing.erase(_playing.begin() + i);
			ended = true;
		} else {
			i++;
		}
	}

	// (sounds that follow each other: the next one begins where this one ends)
	if (ended && _continuous && _cycleType == 2 && produced < frames) {
		startOne();

		if (!_playing.empty()) {
			AudioBus &bus = *_playing.back();
			float *buffer = scratch(frames - produced);
			const int made = bus.Process(buffer, frames - produced);

			bus._previousGain = bus._volume;
			mixBusFrames(out + produced * 2, buffer, made, bus._volume, bus._pan, bus._previousGain);
		}
	}

	return _continuous ? frames : produced;
}

std::unique_ptr<AudioBus> SyncBus::Clone() const {
	std::unique_ptr<SyncBus> copy(new SyncBus());

	copy->CloneFrom(*this);
	copy->_tracks = _tracks;
	copy->_markers = _markers;
	copy->_automations = _automations;
	return copy;
}

void SyncBus::Load(const JsonValue &settings, const std::vector<BusValueRef> &values) {
	AudioBus::Load(settings, values);

	for (const JsonValue &entry : settings["tracks"].items()) {
		Track track;

		track.position = entry["p"].asNumber();
		track.length = entry["l"].asNumber();
		track.offset = entry["s"].asNumber();
		track.child = entry["i"].asInt(-1);
		_tracks.push_back(track);
	}

	for (const JsonValue &entry : settings["markers"].items()) {
		Marker marker;

		marker.id = entry["id"].asInt(-1);
		marker.position = entry["p"].asNumber();
		marker.type = entry["typ"].asInt();
		marker.target = entry["tar"].asInt(-1);
		marker.comparison = entry["o"].asInt();
		marker.wanted = entry["v"].asInt();

		if (entry.has("sx") || entry.has("sid"))
			marker.value = valueOf(entry, values);

		// (the kinds 3, the beats, and 4, a place to change at the next beat, are in no game)
		if (marker.type > 2 && wxLog::loglevel >= 0)
			wxLog::logexpanded(L"A marker of an audio bus of a kind that is not reconstructed (%i) is ignored.", marker.type);

		_markers.push_back(marker);
	}

	for (const JsonValue &entry : settings["auto"].items()) {
		_automations.emplace_back();
		_automations.back().load(entry, values);
	}
}

void SyncBus::Update() {
	for (Marker &marker : _markers) {
		if (marker.value)
			marker.value->refresh();
	}

	for (BusAutomation &automation : _automations) {
		if (automation.value)
			automation.value->refresh();
	}

	AudioBus::Update();
}

bool SyncBus::isActive(const Marker &marker) const {
	if (!marker.value)
		return true;

	const int value = marker.value->intValue;

	switch (marker.comparison) {
	case 0:
		return value == marker.wanted;
	case 1:
		return value != marker.wanted;
	case 2:
		return value <= marker.wanted;
	case 3:
		return value < marker.wanted;
	case 4:
		return value >= marker.wanted;
	case 5:
		return value > marker.wanted;
	default:
		return true;
	}
}

bool SyncBus::findJump(double seconds, double &at, double &to) const {
	bool found = false;

	for (const Marker &marker : _markers) {
		if (marker.type != 1 && marker.type != 2)
			continue;

		if (marker.position < _position || marker.position >= _position + seconds)
			continue;

		if ((found && marker.position >= at) || !isActive(marker))
			continue;

		double target = 0.0;

		if (marker.type == 1) {
			bool known = false;

			for (const Marker &other : _markers) {
				if (other.id == marker.target) {
					target = other.position;
					known = true;
					break;
				}
			}

			if (!known)
				continue;
		}

		at = marker.position;
		to = target;
		found = true;
	}

	return found;
}

void SyncBus::start(size_t track, double offset, int wait) {
	const int child = _tracks[track].child;

	if (child < 0 || child >= static_cast<int>(_children.size()))
		return;

	Playing playing;

	playing.track = track;
	playing.wait = wait;
	playing.bus = _children[child]->Clone();
	playing.bus->_parent = this;

	if (offset > 0.0)
		playing.bus->Seek(offset);

	_playing.push_back(std::move(playing));
}

void SyncBus::render(float *out, int frames) {
	const double rate = std::max(_pitchRatio, 0.01f);
	const double seconds = static_cast<double>(frames) / kBusSampleRate * rate;

	for (size_t i = 0; i < _tracks.size(); i++) {
		const Track &track = _tracks[i];

		if (track.position >= _position && track.position < _position + seconds)
			start(i, track.offset, static_cast<int>((track.position - _position) / rate * kBusSampleRate));
	}

	for (const BusAutomation &automation : _automations) {
		if (automation.target == -1)
			applyAutomation(automation, *this);

		for (Playing &playing : _playing) {
			if (_tracks[playing.track].child == automation.target)
				applyAutomation(automation, *playing.bus);
		}
	}

	for (size_t i = 0; i < _playing.size();) {
		Playing &playing = _playing[i];
		const int wait = std::min(playing.wait, frames);
		const int wanted = frames - wait;
		float *buffer = scratch(wanted);
		const int made = playing.bus->Process(buffer, wanted);

		mixBusFrames(out + wait * 2, buffer, made, playing.bus->_volume, playing.bus->_pan, playing.bus->_previousGain);
		playing.wait -= wait;

		const Track &track = _tracks[playing.track];

		if (made < wanted || _position + seconds > track.position + track.length)
			_playing.erase(_playing.begin() + i);
		else
			i++;
	}

	_position += seconds;
}

int SyncBus::Process(float *out, int frames) {
	UpdateValues();

	double end = 0.0;

	for (const Track &track : _tracks)
		end = std::max(end, track.position + track.length);

	for (const Marker &marker : _markers)
		end = std::max(end, marker.position);

	if (_position > end) {
		if (!_looping || (_loops != 0 && _loopsDone >= _loops))
			return 0;

		_loopsDone++;
		Seek(0.0);
	}

	const double rate = std::max(_pitchRatio, 0.01f);
	int done = 0;

	// (a block has a few jumps at most: markers that jump to each other cannot hold the mixer)
	for (int jumps = 0; done < frames && jumps < 8; jumps++) {
		const double seconds = static_cast<double>(frames - done) / kBusSampleRate * rate;
		double at = 0.0;
		double to = 0.0;

		if (!findJump(seconds, at, to)) {
			render(out + done * 2, frames - done);
			break;
		}

		const int part = std::max(0, std::min(static_cast<int>((at - _position) / rate * kBusSampleRate), frames - done));

		if (part > 0)
			render(out + done * 2, part);

		done += part;
		Seek(to);
	}

	return frames;
}

void SyncBus::Seek(double seconds) {
	_playing.clear();
	_position = seconds;

	for (size_t i = 0; i < _tracks.size(); i++) {
		const Track &track = _tracks[i];

		if (track.position < seconds && seconds < track.position + track.length)
			start(i, std::max(seconds - track.position + track.offset, 0.0), 0);
	}
}

bool parseBusSettings(const char *text, JsonValue &out) {
	std::string json = text ? text : "";

	for (char &c : json) {
		if (c == '\'')
			c = '"';
		else if (c == '`')
			c = '\'';
	}

	return JsonValue::parse(json, out);
}

/** The settings an object without any has, for its kind. */
static const char *defaultSettings(int kind) {
	switch (kind) {
	case 0:
		return "[{'type':'mix'}]";
	case 2:
		return "[{'type':'random'}]";
	case 3:
		return "[{'type':'sound'}]";
	case 4:
		return "[{'type':'sync'}]";
	case 5:
		return "[{'type':'switch'}]";
	default:
		return "[]";
	}
}

/** The bus of the kind the settings name, or null. */
static std::unique_ptr<AudioBus> createBus(const std::string &type) {
	if (type == "sound")
		return std::unique_ptr<AudioBus>(new AudioSourceBus());

	if (type == "mix")
		return std::unique_ptr<AudioBus>(new MixBus());

	if (type == "random")
		return std::unique_ptr<AudioBus>(new RandomBus());

	if (type == "switch")
		return std::unique_ptr<AudioBus>(new SwitchBus());

	if (type == "sync")
		return std::unique_ptr<AudioBus>(new SyncBus());

	return std::unique_ptr<AudioBus>();
}

static std::unique_ptr<AudioBus> busFromObject(const TVisObjRef &object, int depth) {
	if (object.IsEmpty() || depth > kMaxBusDepth)
		return std::unique_ptr<AudioBus>();

	std::string text = object.GetStrHolder(kAudioBusSettings).mb_str();

	if (text.empty())
		text = defaultSettings(object.GetInt(kAudioBusType));

	JsonValue settings;

	if (!parseBusSettings(text.c_str(), settings)) {
		if (wxLog::loglevel >= 0)
			wxLog::logexpanded(L"The settings of the audio bus '%s' cannot be read.", object.GetName().c_str().wc_str());

		return std::unique_ptr<AudioBus>();
	}

	std::vector<BusValueRef> values;
	TVList links;

	object.GetLinks(kAudioBusLinkedObjects, TypeOrder::kValue0, links);

	for (TVisionaireObject *link : links) {
		BusValueRef value = std::make_shared<BusValue>();

		value->object.Set(link);
		value->refresh();
		values.push_back(value);
	}

	std::unique_ptr<AudioBus> bus;

	for (const JsonValue &entry : settings.items()) {
		bus = createBus(entry["type"].asString());

		if (bus) {
			bus->Load(entry, values);
			break;
		}
	}

	if (!bus)
		return bus;

	bus->_id = idOf(object);

	TVList children;

	object.GetLinks(kAudioBusLinks, TypeOrder::kValue0, children);

	for (TVisionaireObject *link : children) {
		TVisObjRef child;

		child.Set(link);

		std::unique_ptr<AudioBus> made = busFromObject(child, depth + 1);

		// (the settings name the busses by their place: one that cannot be made keeps its place, silent)
		if (!made)
			made.reset(new AudioSourceBus());

		bus->addChild(std::move(made));
	}

	return bus;
}

std::unique_ptr<AudioBus> BusFromObject(const TVisObjRef &object) {
	return busFromObject(object, 0);
}

} // End of namespace soundengine

} // End of namespace Shared
} // End of namespace Visionnaire
