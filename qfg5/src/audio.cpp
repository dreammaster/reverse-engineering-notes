#include "audio.h"
#include <stdio.h>
#include <string.h>

static uint32_t rd16(const uint8_t *p) {
	return p[0] | (p[1] << 8);
}

static uint32_t rd32(const uint8_t *p) {
	return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int16_t clamp16(int v) {
	return (int16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v);
}

namespace {
struct AdpcmChannel {
	int coef1, coef2, delta, s1, s2;
};

const int kAdaptTable[16] = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};

int16_t adpcmNibble(AdpcmChannel &c, int nibble) {
	int pred = (c.s1 * c.coef1 + c.s2 * c.coef2) / 256;
	int signedNibble = nibble >= 8 ? nibble - 16 : nibble;
	int s = pred + signedNibble * c.delta;
	int16_t out = clamp16(s);
	c.s2 = c.s1;
	c.s1 = out;
	c.delta = c.delta * kAdaptTable[nibble] / 256;
	if (c.delta < 16)
		c.delta = 16;
	return out;
}
} // namespace

bool wavDecode(const uint8_t *d, size_t size, PcmAudio *out) {
	if (size < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4))
		return false;
	uint32_t format = 0, channels = 0, rate = 0, blockAlign = 0, bits = 0, samplesPerBlock = 0, factSamples = 0;
	std::vector<int> coefs;
	const uint8_t *pcm = 0;
	size_t pcmSize = 0;
	size_t pos = 12;
	while (pos + 8 <= size) {
		uint32_t len = rd32(d + pos + 4);
		const uint8_t *c = d + pos + 8;
		size_t avail = size - (pos + 8);
		if (len > avail)
			len = (uint32_t)avail;   /* truncated final chunk */
		if (!memcmp(d + pos, "fmt ", 4) && len >= 16) {
			format = rd16(c);
			channels = rd16(c + 2);
			rate = rd32(c + 4);
			blockAlign = rd16(c + 12);
			bits = rd16(c + 14);
			if (format == 2 && len >= 22) {
				samplesPerBlock = rd16(c + 18);
				uint32_t n = rd16(c + 20);
				if (len < 22 + n * 4)
					return false;
				for (uint32_t i = 0; i < n * 2; i++)
					coefs.push_back((int16_t)rd16(c + 22 + 2 * i));
			}
		} else if (!memcmp(d + pos, "fact", 4) && len >= 4) {
			factSamples = rd32(c);
		} else if (!memcmp(d + pos, "data", 4)) {
			pcm = c;
			pcmSize = len;
			break;
		}
		pos += 8 + len + (len & 1);
	}
	if (!pcm || !channels || !rate || channels > 2)
		return false;
	out->rate = (int)rate;
	out->channels = (int)channels;
	out->samples.clear();
	if (format == 1 && (bits == 16 || bits == 8)) {
		size_t n = pcmSize / (bits / 8);
		out->samples.resize(n);
		for (size_t i = 0; i < n; i++)
			out->samples[i] = bits == 16 ? (int16_t)rd16(pcm + 2 * i) : (int16_t)((pcm[i] - 128) << 8);
		return true;
	}
	if (format != 2 || bits != 4 || coefs.size() < 2 || blockAlign < 7 * channels || !samplesPerBlock)
		return false;
	size_t numCoef = coefs.size() / 2;
	for (size_t b = 0; b + blockAlign <= pcmSize || b < pcmSize; b += blockAlign) {
		size_t len = pcmSize - b < blockAlign ? pcmSize - b : blockAlign;
		if (len < 7 * channels)
			break;
		const uint8_t *blk = pcm + b;
		AdpcmChannel ch[2];
		size_t p = 0;
		for (uint32_t k = 0; k < channels; k++) {
			unsigned pi = blk[p++];
			if (pi >= numCoef)
				return false;
			ch[k].coef1 = coefs[2 * pi];
			ch[k].coef2 = coefs[2 * pi + 1];
		}
		for (uint32_t k = 0; k < channels; k++, p += 2)
			ch[k].delta = (int16_t)rd16(blk + p);
		for (uint32_t k = 0; k < channels; k++, p += 2)
			ch[k].s1 = (int16_t)rd16(blk + p);
		for (uint32_t k = 0; k < channels; k++, p += 2)
			ch[k].s2 = (int16_t)rd16(blk + p);
		/* the two stored samples come first, oldest (s2) before s1 */
		for (uint32_t k = 0; k < channels; k++)
			out->samples.push_back((int16_t)ch[k].s2);
		for (uint32_t k = 0; k < channels; k++)
			out->samples.push_back((int16_t)ch[k].s1);
		uint32_t produced = 2;
		for (; p < len && produced < samplesPerBlock; p++) {
			int hi = blk[p] >> 4, lo = blk[p] & 15;
			if (channels == 1) {
				out->samples.push_back(adpcmNibble(ch[0], hi));
				produced++;
				if (produced < samplesPerBlock) {
					out->samples.push_back(adpcmNibble(ch[0], lo));
					produced++;
				}
			} else {
				out->samples.push_back(adpcmNibble(ch[0], hi));
				out->samples.push_back(adpcmNibble(ch[1], lo));
				produced++;
			}
		}
	}
	/* the last block is padded: the `fact` chunk gives the real length (it is sometimes one sample more than the nibbles hold) */
	if (factSamples && out->samples.size() > (size_t)factSamples * channels)
		out->samples.resize((size_t)factSamples * channels);
	return true;
}

std::vector<uint8_t> wavImage(const PcmAudio &a) {
	const uint32_t dataBytes = (uint32_t)(a.samples.size() * 2);
	std::vector<uint8_t> out(44 + (size_t)dataBytes);
	size_t at = 0;
	const auto text = [&](const char *t) {
		memcpy(&out[at], t, strlen(t));
		at += strlen(t);
	};
	const auto number = [&](uint32_t v, int bytes) {
		for (int i = 0; i < bytes; i++)
			out[at++] = (uint8_t)(v >> (8 * i));
	};
	text("RIFF");
	number(36 + dataBytes, 4);
	text("WAVEfmt ");
	number(16, 4);
	number(1, 2);   // PCM
	number((uint32_t)a.channels, 2);
	number((uint32_t)a.rate, 4);
	number((uint32_t)(a.rate * a.channels * 2), 4);
	number((uint32_t)(a.channels * 2), 2);
	number(16, 2);
	text("data");
	number(dataBytes, 4);
	for (size_t i = 0; i < a.samples.size(); i++)
		number((uint16_t)a.samples[i], 2);
	return out;
}

bool wavWrite(const char *path, const PcmAudio &a) {
	FILE *f = fopen(path, "wb");
	if (!f)
		return false;
	const std::vector<uint8_t> image = wavImage(a);
	const bool ok = fwrite(&image[0], 1, image.size(), f) == image.size();
	return fclose(f) == 0 && ok;
}
