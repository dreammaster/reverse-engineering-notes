/* The sounds and the music of RoomEngine: the QGSound objects rooms make and QGGame's StartMusic. */
#include "roomengine.h"
#include <string.h>

namespace {
/* offsets in a sound object */
enum {
	kSoundImpl = 0x1C, kImplPlaying = 0x4A
};
enum {
	kGameTrack = 0x0C, kGameMusic = 0x24, kObjSecondary = 0x10
};

double asDouble(const uint32_t *a) {
	double v;
	memcpy(&v, a, sizeof(v));
	return v;
}
} // End of anonymous namespace

std::vector<uint32_t> RoomEngine::playingSounds() const {
	std::vector<uint32_t> out;
	const std::map<uint32_t, SoundState>::const_iterator music = _soundStates.find(_music);
	if (music != _soundStates.end() && music->second.playing)
		out.push_back(music->second.id);
	for (const auto &s : _soundStates)
		if (s.first != _music && s.second.playing)
			out.push_back(s.second.id);
	return out;
}

uint32_t RoomEngine::newSound(uint32_t id) {
	const uint32_t o = make(kVmSound, 0x40);
	if (!o)
		return 0;
	write32(o + kObjSecondary, vtable(kVmNodeSub));
	write32(o + kSoundImpl, make(kVmNull, 0x400));
	const SoundState s = {id, 0, 1.0, 0, 0, false, false};
	_soundStates[o] = s;
	return o;
}

uint32_t RoomEngine::soundLength(uint32_t id) {
	const SoundPtr sound = _client->sound(id);
	return sound ? sound->durationMs() : 1000;
}

uint32_t RoomEngine::channelOf(uint32_t object) const {
	return object == _music ? _musicChannel : object;
}

/// Rooms read the playing flag in the sound's implementation as well as asking.
void RoomEngine::setSoundPlaying(uint32_t object, bool playing) {
	_soundStates[object].playing = playing;
	cpu.write8(read32(object + kSoundImpl) + kImplPlaying, playing ? 1 : 0);
}

void RoomEngine::startSound(uint32_t object, uint32_t delayMs) {
	SoundState &s = _soundStates[object];
	s.endMs = _clock + delayMs + soundLength(s.id) * (uint32_t)(s.loops > 0 ? s.loops + 1 : 1);
	if (s.next)
		s.endMs += soundLength(s.next);
	setSoundPlaying(object, true);
	if (Mixer *mixer = _client->mixer()) {
		mixer->play(channelOf(object), _client->sound(s.id), s.volume, s.loops, delayMs, object == _music ? Mixer::kMusic : Mixer::kEffects);
		if (s.next)
			mixer->queue(channelOf(object), _client->sound(s.next));
	}
}

void RoomEngine::stopSound(uint32_t object) {
	setSoundPlaying(object, false);
	if (_client->mixer())
		_client->mixer()->stop(channelOf(object));
}

uint32_t RoomEngine::soundCall(int offset, uint32_t self, const uint32_t *a, int n) {
	const std::map<uint32_t, SoundState>::iterator it = _soundStates.find(self);
	// the music object answers like any other while there is music
	if (it == _soundStates.end())
		return 0;
	SoundState &s = it->second;
	switch (offset) {
	case 0x00:   // destroy
	case 0x04:   // unlink
	case 0x4C:   // reset
		stopSound(self);
		break;
	case 0x08:
	case 0x14:   // IsPlaying
		return s.playing ? 1 : 0;
	case 0x1C:   // IsLooping
		return s.loops != 0 ? 1 : 0;
	case 0x2C:   // load and play
	case 0x34:   // play
	case 0x50:   // play at a point
	case 0x54:   // play where an object is
		startSound(self, 0);
		break;
	case 0x30:   // play after a time
		startSound(self, a[0]);
		break;
	case 0x40:
		s.loops = (int32_t)a[0];
		if (s.playing)
			startSound(self, 0);
		break;
	case 0x44:   // SetVolume(double)
		s.volume = asDouble(a);
		if (_client->mixer())
			_client->mixer()->setVolume(channelOf(self), s.volume);
		break;
	case 0x48: { // FadeTo(volume, ms, stop)
		s.volume = asDouble(a);
		if (_client->mixer())
			_client->mixer()->fade(channelOf(self), s.volume, a[2], a[3] != 0);
		if (a[3] && s.playing) {
			s.loops = 0;
			s.playlist = false;
			s.endMs = _clock + a[2];
		}
		break;
	}
	case 0x58:   // what follows it
		s.next = a[0];
		break;
	default:
		break;
	}
	return 0;
}

/// Called every frame: what has been played to its end calls its callback, and the playlist goes on to its next piece.
void RoomEngine::updateSounds() {
	std::vector<uint32_t> ended;
	for (const auto &s : _soundStates)
		if (s.second.playing && s.second.loops >= 0 && s.second.endMs <= _clock)
			ended.push_back(s.first);
	for (size_t i = 0; i < ended.size(); i++) {
		const std::map<uint32_t, SoundState>::iterator s = _soundStates.find(ended[i]);
		if (s == _soundStates.end() || !s->second.playing)
			continue;
		setSoundPlaying(ended[i], false);
		if (ended[i] == _music) {
			if (s->second.playlist)
				playCue(_playlist.next(_number, timeOfDay(), [this](uint32_t range) {
				return random(range);
			}), 0);
			continue;
		}
		const std::map<uint32_t, NodeCallback>::const_iterator c = _nodeCallbacks.find(ended[i]);
		if (c != _nodeCallbacks.end()) {
			Later l = later(0);
			l.fn = c->second.fn;
			l.a = ended[i] + kObjSecondary;
			l.b = c->second.arg;
			_later.push_back(l);
		}
	}
}

void RoomEngine::playCue(const MusicCue &cue, uint32_t fadeInMs) {
	if (!cue.sound) {
		write32(_game + kGameMusic, 0);
		return;
	}
	SoundState s = {cue.sound, cue.then, cue.volume, cue.loops, 0, false, cue.playlist};
	_soundStates[_music] = s;
	write32(_game + kGameMusic, _music);
	startSound(_music, cue.delayMs);
	if (cue.fadeIn && fadeInMs && _client->mixer()) {
		_client->mixer()->setVolume(_musicChannel, 0);
		_client->mixer()->fade(_musicChannel, cue.volume, fadeInMs, false);
	}
}

void RoomEngine::startMusic(int track, uint32_t fadeInMs, uint32_t fadeOutMs) {
	const std::map<uint32_t, SoundState>::const_iterator m = _soundStates.find(_music);
	if (track == _playlist.track() && m != _soundStates.end() && m->second.playing)
		return;
	stopMusic(fadeOutMs);
	_musicChannel = _musicChannel == 1 ? 2 : 1;
	write32(_game + kGameTrack, (uint32_t)track);
	playCue(_playlist.start(track, _number, timeOfDay(), [this](uint32_t range) {
		return random(range);
	}), fadeInMs);
}

void RoomEngine::stopMusic(uint32_t fadeMs) {
	if (_client->mixer())
		_client->mixer()->fade(_musicChannel, 0, fadeMs, true);
	_soundStates.erase(_music);
	write32(_game + kGameMusic, 0);
}
