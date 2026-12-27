#include "mixer.h"
#include <algorithm>
#include <stdlib.h>
#include <string.h>

SoundPtr SoundBank::get(uint32_t id) {
	const std::map<uint32_t, SoundPtr>::const_iterator it = _cache.find(id);
	if (it != _cache.end())
		return it->second;
	SoundPtr sound;
	const SpkEntry *e = spkFindId(_hdn, 11, id);
	uint8_t *data = e ? spkRead(_hdn, e) : NULL;
	if (data) {
		std::shared_ptr<PcmAudio> pcm(new PcmAudio());
		if (wavDecode(data, e->size, pcm.get()))
			sound = pcm;
	}
	free(data);
	return _cache[id] = sound;
}

void Mixer::play(uint32_t handle, const SoundPtr &sound, double volume, int loops, uint32_t delayMs, Group group) {
	if (!sound || sound->samples.empty()) {
		_channels.erase(handle);
		return;
	}
	Channel c = Channel();
	c.sound = sound;
	c.loops = loops;
	c.delay = (uint32_t)((uint64_t)delayMs * kRate / 1000);
	c.volume = c.target = volume;
	c.group = group;
	_channels[handle] = c;
}

void Mixer::queue(uint32_t handle, const SoundPtr &next) {
	const std::map<uint32_t, Channel>::iterator c = _channels.find(handle);
	if (c != _channels.end())
		c->second.next = next;
}

void Mixer::stop(uint32_t handle) {
	_channels.erase(handle);
}

void Mixer::setVolume(uint32_t handle, double volume) {
	const std::map<uint32_t, Channel>::iterator c = _channels.find(handle);
	if (c != _channels.end()) {
		c->second.volume = c->second.target = volume;
		c->second.step = 0;
		c->second.stopAtTarget = false;
	}
}

void Mixer::fade(uint32_t handle, double volume, uint32_t ms, bool stopAfter) {
	const std::map<uint32_t, Channel>::iterator c = _channels.find(handle);
	if (c == _channels.end())
		return;
	Channel &ch = c->second;
	const double frames = (double)ms * kRate / 1000;
	ch.target = volume;
	ch.stopAtTarget = stopAfter;
	if (frames < 1) {
		ch.volume = volume;
		ch.step = 0;
		if (stopAfter)
			_channels.erase(c);
	} else
		ch.step = (volume - ch.volume) / frames;
}

void Mixer::render(int16_t *out, size_t frames) {
	std::vector<int32_t> sum(frames * 2, 0);
	for (std::map<uint32_t, Channel>::iterator it = _channels.begin(); it != _channels.end();) {
		Channel &c = it->second;
		bool ended = false;
		for (size_t i = 0; i < frames && !ended; i++) {
			if (c.delay) {
				c.delay--;
				continue;
			}
			size_t length = c.sound->samples.size() / c.sound->channels;
			while ((size_t)c.position >= length) {
				if (c.next) {
					c.sound = c.next;
					c.next.reset();
				} else if (c.loops) {
					if (c.loops > 0)
						c.loops--;
				} else {
					ended = true;
					break;
				}
				c.position = 0;
				length = c.sound->samples.size() / c.sound->channels;
			}
			if (ended)
				break;
			const int16_t *s = &c.sound->samples[(size_t)c.position * c.sound->channels];
			const double gain = c.volume * _groups[c.group];
			sum[2 * i] += (int32_t)(s[0] * gain);
			sum[2 * i + 1] += (int32_t)(s[c.sound->channels - 1] * gain);
			c.position += (double)c.sound->rate / kRate;
			if (c.step != 0) {
				c.volume += c.step;
				if ((c.step > 0 && c.volume >= c.target) || (c.step < 0 && c.volume <= c.target)) {
					c.volume = c.target;
					c.step = 0;
					ended = c.stopAtTarget;
				}
			}
		}
		if (ended)
			_channels.erase(it++);
		else
			++it;
	}
	for (size_t i = 0; i < sum.size(); i++)
		out[i] = (int16_t)std::max(-32768, std::min(32767, sum[i]));
}
