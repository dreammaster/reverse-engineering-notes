#include "frontend/audio.h"

#include <algorithm>

static const double kFadeTime = 0.8;

bool Audio::open(const std::string &folder) {
	Common::GameFiles files;
	files.setFolder(folder);
	Common::Bytes d;
	const bool music = files.load("DGATE001.MUS", d) && _mus.load(d);
	return _voc.open(files, "DGATE001.VOC") && music;
}

bool Audio::load(int id, Channel &c) {
	c = Channel();
	if (id < 0 || !_voc.samples((size_t)id, c.data))
		return false;
	c.id = id;
	return true;
}

void Audio::playSound(int id, bool loop) {
	Channel c;
	if (isSoundPlaying(id) || !load(id, c))
		return;
	c.loop = loop;
	_sounds.push_back(c);
}

void Audio::stopSound(int id) {
	for (size_t i = _sounds.size(); i-- > 0;) {
		if (id < 0 || _sounds[i].id == id)
			_sounds.erase(_sounds.begin() + (int)i);
	}
}

bool Audio::isSoundPlaying(int id) const {
	for (const Channel &c : _sounds) {
		if (c.id == id)
			return true;
	}
	return false;
}

void Audio::setSoundVolume(int id, int volume) {
	for (Channel &c : _sounds) {
		if (c.id == id)
			c.volume = std::max(0, std::min<int>(kMaxVolume, volume));
	}
}

bool Audio::playVoice(int id) { return load(id, _voice); }

/** The original looks at blocks of this size as it hands them to the sound card. */
bool Audio::isVoiceSilent() const {
	enum { kBlock = 4096 };
	const size_t from = _voice.at / kBlock * kBlock, to = std::min(_voice.data.size(), from + kBlock);
	size_t quiet = 0;
	for (size_t i = from; i < to; i++)
		quiet += _voice.data[i] >= 0x7F && _voice.data[i] <= 0x81;
	return quiet > kBlock * 7 / 8;
}

void Audio::add(Channel &c, std::vector<int> &sum) {
	for (size_t i = 0; i < sum.size() && c.id >= 0; i++) {
		sum[i] += (c.data[c.at] - 128) * 256 * c.volume / kMaxVolume;
		if (++c.at == c.data.size()) {
			c.at = 0;
			if (!c.loop)
				c.id = -1;
		}
	}
}

void Audio::mix(int16 *samples, size_t count) {
	_sum.assign(count, 0);
	for (size_t i = _sounds.size(); i-- > 0;) {
		add(_sounds[i], _sum);
		if (_sounds[i].id < 0)
			_sounds.erase(_sounds.begin() + (int)i);
	}
	add(_voice, _sum);
	for (size_t i = 0; i < count; i++)
		samples[i] = (int16)std::max(-32768, std::min(32767, _sum[i]));
}

void Audio::startTune(int tune) {
	Common::Bytes data;
	_player.stop();
	_player.setVolume(_volume);
	if (tune >= 0 && _mus.xmidi((size_t)tune, data) && _player.load(data))
		_player.start();
}

/** A tune that has ended still counts as the one that plays. */
void Audio::playMusic(int tune) {
	if (tune == _tune)
		return;
	_tune = tune;
	if (!_player.playing())
		startTune(tune);
	else if (_fade <= 0)
		_fade = kFadeTime;
}

void Audio::setMusicVolume(int volume) {
	_volume = std::max(0, std::min<int>(kMaxVolume, volume));
	if (_fade <= 0)
		_player.setVolume(_volume);
}

void Audio::advanceMusic(double seconds) {
	if (_fade > 0) {
		_fade -= seconds;
		if (_fade <= 0)
			startTune(_tune);
		else
			_player.setVolume((int)(_volume * _fade / kFadeTime));
	}
	_player.advance(seconds);
}
