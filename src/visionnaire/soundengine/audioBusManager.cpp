#include "soundengine/audioBusManager.h"

#include <algorithm>
#include <cmath>

#include "soundengine/TSoundManager.h"
#include "stubs/WxStub.h"
#include "vstables/fieldIds.h"

namespace Visionnaire {
namespace Shared {

namespace soundengine {

namespace {

/** How long the busses of a scene take to fade in and out. */
const int kSceneFadeMs = 400;
/** The kind of bus (kAudioBusType) that is a mixer. */
const int kMixerBusKind = 1;

const wchar_t *const kMasterNames[] = { L"eMusicVolume", L"eSoundVolume", L"eSpeechVolume", L"eMovieVolume" };

float gainOfDecibels(float decibels) {
	return decibels <= -100.0f ? 0.0f : std::pow(10.0f, decibels / 20.0f);
}

/** A general volume as the original gives it to its mixer: ln(percent / 100) * 10 decibels. */
float gainOfPercent(int percent) {
	return percent <= 0 ? 0.0f : gainOfDecibels(std::log(percent / 100.0f) * 10.0f);
}

} // End of anonymous namespace

AudioBusBridge::AudioBusBridge(const TVisObjRef &object, std::unique_ptr<AudioBus> bus, const BusMixer *mixer)
	: _object(object), _bus(std::move(bus)), _mixer(mixer) {
	_bus->_mixer = mixer ? &mixer->values : nullptr;
}

void AudioBusBridge::startFade(int curve, int milliseconds, bool out) {
	_fadeCurve = curve;
	_fadeFrames = static_cast<long long>(std::max(milliseconds, 0)) * kBusSampleRate / 1000;
	_fadeElapsed = 0;
	_fadingOut = out;

	if (out && _fadeFrames == 0)
		_finished = true;
}

void AudioBusBridge::FadeIn(int curve, int milliseconds) {
	startFade(curve, milliseconds, false);
}

void AudioBusBridge::FadeOut(int curve, int milliseconds) {
	startFade(curve, milliseconds, true);
}

float AudioBusBridge::fadeGain() const {
	const float time = _fadeFrames > 0 ? std::min(static_cast<float>(_fadeElapsed) / _fadeFrames, 1.0f) : 1.0f;
	float value = time;

	switch (_fadeCurve) {
	case 1:
		value = std::sqrt(time);
		break;
	case 2:
		value = time * time;
		break;
	case 3:
		value = time * time * time * time * time * time;
		break;
	default:
		break;
	}

	return _fadingOut ? 1.0f - value : value;
}

void AudioBusBridge::render() {
	_block.assign(kBusBlockFrames * 2, 0.0f);
	_blockPosition = 0;

	float *buffer = _block.data();
	std::vector<float> made(kBusBlockFrames * 2, 0.0f);
	const int frames = _bus->Process(made.data(), kBusBlockFrames);
	float gain = _bus->_volume * fadeGain() * _listenerGain;
	float pan = _bus->_pan;

	if (_mixer) {
		gain *= _mixer->values.gain;
		pan = std::max(-1.0f, std::min(pan + _mixer->values.pan, 1.0f));
	}

	mixBusFrames(buffer, made.data(), frames, gain, pan, _previousGain);

	_fadeElapsed += kBusBlockFrames;

	// (a bus that made next to nothing is over, and so is one that has faded out)
	if (frames <= 1 || (_fadingOut && _fadeElapsed >= _fadeFrames + kBusBlockFrames))
		_finished = true;
}

void AudioBusBridge::Mix(float *out, int frames) {
	if (_paused)
		return;

	for (int done = 0; done < frames;) {
		if (_block.empty() || _blockPosition >= kBusBlockFrames) {
			if (_finished)
				return;

			render();
		}

		const int count = std::min(frames - done, kBusBlockFrames - _blockPosition);

		for (int i = 0; i < count * 2; i++)
			out[done * 2 + i] += _block[_blockPosition * 2 + i];

		done += count;
		_blockPosition += count;
	}
}

AudioBusManager::~AudioBusManager() {
	clear();
}

void AudioBusManager::loadMixers(const TVisObjRef &game) {
	clear();

	auto lock = AudioMixer::Get().Lock();

	_mixers.clear();
	_game = game;

	TVList busses;

	game.GetLinks(kGameAudioMixLinks, TypeOrder::kValue0, busses);

	for (TVisionaireObject *link : busses) {
		std::unique_ptr<BusMixer> mixer(new BusMixer());

		mixer->object.Set(link);

		if (mixer->object.GetInt(kAudioBusType) != kMixerBusKind)
			continue;

		const wxString name = mixer->object.GetName().c_str();

		for (int i = 0; i < 4; i++) {
			if (name.ToStdWstring() == kMasterNames[i])
				mixer->master = i;
		}

		JsonValue settings;

		if (parseBusSettings(mixer->object.GetStrHolder(kAudioBusSettings).mb_str(), settings)) {
			for (const JsonValue &entry : settings.items()) {
				if (entry["type"].asString() != "mixer")
					continue;

				mixer->volumeDb = entry["volume"].asFloat();
				mixer->pitch = entry["pitch"].asFloat();
				mixer->pan = entry["pan"].asFloat();
				mixer->lpf = entry["lpf"].asFloat();
				mixer->hpf = entry["hpf"].asFloat();
			}
		}

		_mixers.push_back(std::move(mixer));
	}

	// the links of a mixer are the mixers in it
	for (const std::unique_ptr<BusMixer> &mixer : _mixers) {
		TVList children;

		mixer->object.GetLinks(kAudioBusLinks, TypeOrder::kValue0, children);

		for (TVisionaireObject *link : children) {
			for (const std::unique_ptr<BusMixer> &child : _mixers) {
				if (child->object.GetObjectPointer() == link)
					child->parent = mixer.get();
			}
		}
	}

	// a mixer after its parent, so that one pass gives each its values
	std::vector<std::unique_ptr<BusMixer>> ordered;

	for (bool moved = true; moved;) {
		moved = false;

		for (std::unique_ptr<BusMixer> &mixer : _mixers) {
			if (!mixer)
				continue;

			const bool ready = !mixer->parent ||
			                   std::any_of(ordered.begin(), ordered.end(), [&mixer](const std::unique_ptr<BusMixer> &other) {
				return other.get() == mixer->parent;
			});

			if (ready) {
				ordered.push_back(std::move(mixer));
				moved = true;
			}
		}
	}

	// (mixers that are in each other keep their own values)
	for (std::unique_ptr<BusMixer> &mixer : _mixers) {
		if (mixer) {
			mixer->parent = nullptr;
			ordered.push_back(std::move(mixer));
		}
	}

	_mixers = std::move(ordered);
	updateMixers();
}

void AudioBusManager::updateMixer(BusMixer &mixer) {
	float gain = gainOfDecibels(mixer.volumeDb);
	float settingsGain = gain;

	if (mixer.master != -1)
		gain *= gainOfPercent(_volumes[mixer.master]);

	mixer.values.gain = gain;
	mixer.values.pitch = mixer.pitch;
	mixer.values.pan = mixer.pan;
	mixer.values.lpf = mixer.lpf;
	mixer.values.hpf = mixer.hpf;

	if (mixer.parent) {
		mixer.values.gain *= mixer.parent->values.gain;
		mixer.values.pitch += mixer.parent->values.pitch;
		mixer.values.lpf = std::max(mixer.values.lpf, mixer.parent->values.lpf);
		mixer.values.hpf = std::max(mixer.values.hpf, mixer.parent->values.hpf);
		settingsGain *= mixer.parent->settingsGain;
	}

	mixer.settingsGain = settingsGain;
}

void AudioBusManager::updateMixers() {
	for (const std::unique_ptr<BusMixer> &mixer : _mixers)
		updateMixer(*mixer);
}

void AudioBusManager::setVolumes(int music, int sound, int speech, int movie, int global, bool muted) {
	auto lock = AudioMixer::Get().Lock();

	_volumes[0] = music;
	_volumes[1] = sound;
	_volumes[2] = speech;
	_volumes[3] = movie;
	_volumes[4] = global;
	_muted = muted;
	updateMixers();

	for (const std::unique_ptr<AudioBusBridge> &bridge : _active)
		bridge->_listenerGain = _muted ? 0.0f : _volumes[4] / 100.0f;
}

const BusMixer *AudioBusManager::findMixer(const TVisObjRef &object) const {
	if (object.IsEmpty())
		return nullptr;

	for (const std::unique_ptr<BusMixer> &mixer : _mixers) {
		if (mixer->object.GetObjectPointer() == object.GetObjectPointer())
			return mixer.get();
	}

	return nullptr;
}

float AudioBusManager::mixerGain(const TVisObjRef &bus, TSoundTypeEnum type) const {
	const BusMixer *mixer = findMixer(bus);

	if (!mixer && !_game.IsEmpty()) {
		int field = kGameDefaultSoundBus;

		switch (type) {
		case TSoundTypeEnum::kMusic:
			field = kGameDefaultMusicBus;
			break;
		case TSoundTypeEnum::kSpeech:
			field = kGameDefaultSpeechBus;
			break;
		case TSoundTypeEnum::kSound2:
			field = kGameWalksoundBus;
			break;
		case TSoundTypeEnum::kMovie:
			field = kGameDefaultMovieBus;
			break;
		default:
			break;
		}

		TVisObjRef named;

		// (a character has a bus of its own)
		if (!bus.IsEmpty())
			named = bus.GetLink(kCharacterAudioBus);

		mixer = findMixer(named.IsEmpty() ? _game.GetLink(field) : named);
	}

	return mixer ? mixer->settingsGain : 1.0f;
}

AudioBusBridge *AudioBusManager::findBridge(const TVisObjRef &object) {
	for (const std::unique_ptr<AudioBusBridge> &bridge : _active) {
		if (bridge->object().GetObjectPointer() == object.GetObjectPointer())
			return bridge.get();
	}

	return nullptr;
}

void AudioBusManager::add(const TVisObjRef &object, bool byScene, int curve, int milliseconds) {
	// (the files are read here, outside the lock of the mixer)
	std::unique_ptr<AudioBus> bus = BusFromObject(object);

	if (!bus) {
		if (wxLog::loglevel >= 0)
			wxLog::logexpanded(L"The audio bus '%s' cannot be made.", object.GetName().c_str().wc_str());

		return;
	}

	const BusMixer *mixer = findMixer(object.GetLink(kAudioBusOutputBus));
	std::unique_ptr<AudioBusBridge> bridge(new AudioBusBridge(object, std::move(bus), mixer));

	bridge->_activatedByScene = byScene;
	bridge->_listenerGain = _muted ? 0.0f : _volumes[4] / 100.0f;
	bridge->FadeIn(curve, milliseconds);

	auto lock = AudioMixer::Get().Lock();

	AudioMixer::Get().AddSource(bridge.get());
	_active.push_back(std::move(bridge));
}

void AudioBusManager::activate(TVList *busses) {
	std::vector<TVisObjRef> wanted;

	if (busses) {
		for (TVisionaireObject *link : *busses) {
			wanted.emplace_back();
			wanted.back().Set(link);
		}
	}

	{
		auto lock = AudioMixer::Get().Lock();

		for (const std::unique_ptr<AudioBusBridge> &bridge : _active) {
			auto same = std::find_if(wanted.begin(), wanted.end(), [&bridge](const TVisObjRef &object) {
				return object.GetObjectPointer() == bridge->object().GetObjectPointer();
			});

			if (same != wanted.end())
				wanted.erase(same);
			else if (bridge->_activatedByScene && !bridge->isFadingOut())
				bridge->FadeOut(0, kSceneFadeMs);
		}
	}

	for (const TVisObjRef &object : wanted)
		add(object, true, 0, kSceneFadeMs);
}

void AudioBusManager::fadeIn(const TVisObjRef &bus, int curve, int milliseconds) {
	if (bus.IsEmpty() || findBridge(bus))
		return;

	add(bus, false, curve, milliseconds);
}

void AudioBusManager::fadeOut(const TVisObjRef &bus, int curve, int milliseconds) {
	auto lock = AudioMixer::Get().Lock();

	if (AudioBusBridge *bridge = findBridge(bus))
		bridge->FadeOut(curve, milliseconds);
}

void AudioBusManager::update() {
	auto lock = AudioMixer::Get().Lock();

	for (auto it = _active.begin(); it != _active.end();) {
		if ((*it)->isFinished()) {
			AudioMixer::Get().RemoveSource(it->get());
			it = _active.erase(it);
		} else {
			(*it)->bus().Update();
			++it;
		}
	}
}

void AudioBusManager::pauseAll() {
	auto lock = AudioMixer::Get().Lock();

	for (const std::unique_ptr<AudioBusBridge> &bridge : _active)
		bridge->Pause();
}

void AudioBusManager::continueAll() {
	auto lock = AudioMixer::Get().Lock();

	for (const std::unique_ptr<AudioBusBridge> &bridge : _active)
		bridge->Play();
}

void AudioBusManager::clear() {
	auto lock = AudioMixer::Get().Lock();

	for (const std::unique_ptr<AudioBusBridge> &bridge : _active)
		AudioMixer::Get().RemoveSource(bridge.get());

	_active.clear();
}

} // End of namespace soundengine

} // End of namespace Shared
} // End of namespace Visionnaire
