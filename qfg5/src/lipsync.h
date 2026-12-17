/*
 * Lip-sync track reader (CDA.SPK type 9 "SNC", one track per speech line, see docs/formats.md).
 *
 *   u16 0x008E
 *   { u16 time, u16 viseme } ...   viseme keyframes (time ascending), ended by time 0xFFFF
 *   '{{'
 *   { char phoneme[2], u16 time } ...   one entry per viseme keyframe
 *   '}}'
 */
#ifndef QFG5_LIPSYNC_H
#define QFG5_LIPSYNC_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

struct LipVisemeKey {
	uint16_t time;     ///< about 1/240 s
	uint16_t viseme;   ///< mouth shape 0..14, 0 = closed
};

struct LipPhoneme {
	char name[3];      ///< two ASCII characters, NUL terminated ("IY", "K ", "A0", "/H")
	uint16_t time;     ///< coarser than the viseme time (about 1/60 s, not pinned down)
};

struct LipSync {
	std::vector<LipVisemeKey> visemes;
	std::vector<LipPhoneme> phonemes;
};

/// Decode a track. Returns false (and a message in err, if not NULL) on malformed data.
bool lipSyncParse(const uint8_t *data, size_t size, LipSync *out, std::string *err);

#endif
