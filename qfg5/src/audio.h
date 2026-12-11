/*
 * Sound data: the RIFF WAVE files in the SPKs. Type 11 (sound effects, HDN.SPK) are plain PCM; type 10 (voices, CDA.SPK) are Microsoft ADPCM (format tag 2, mono, 22050 Hz,
 * 512-byte blocks of 1012 samples, the 7 standard coefficient pairs stored in the fmt chunk). Both decode to 16-bit PCM here.
 */
#ifndef QFG5_AUDIO_H
#define QFG5_AUDIO_H

#include <stddef.h>
#include <stdint.h>
#include <vector>

struct PcmAudio {
	int rate, channels;
	std::vector<int16_t> samples;   /* interleaved */
	PcmAudio() : rate(0), channels(0) {}
	uint32_t durationMs() const {
		return rate && channels ? (uint32_t)((uint64_t)samples.size() / channels * 1000 / rate) : 0;
	}
};

/* Decodes a RIFF WAVE file (PCM 8/16 bit or MS-ADPCM). Returns false on a malformed or unsupported file. */
bool wavDecode(const uint8_t *data, size_t size, PcmAudio *out);

/* Writes 16-bit PCM as a canonical WAVE file; returns false if the file cannot be written. */
bool wavWrite(const char *path, const PcmAudio &a);

#endif
