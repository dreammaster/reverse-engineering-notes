/*
 * QGM message tree reader (loose DATA\Qgm\*.QGM files and type 5 resources of CDN.SPK).
 *
 * Reverse engineered from QGMessageTree loader sub_4D5AD0 (see docs/formats.md, tools/qgm.py).
 *
 *   u32 magic    ' MGQ' (0x51474D20)
 *   u32 version  >= 3 (4 in every shipped file)
 *   u32 count
 *   u16 unknown
 *   u16 treeId   (stored at QGMessageTree+0xC; equals the resource id; used to build voice file names, see sub_4D6130)
 *   count * record:
 *     u16 noun, verb, cond, seq        the key (QGMessageTree_CompareKey compares these four in order)
 *     u16 mode                         0/1 sequential, 2 random (QGMessageTree_NextIndex)
 *     u16 subCount, nameCount, flags   flags bit 2 (value 4) = text is encoded; version 3 masks flags with 1
 *     u32 id, textLen, hasName
 *     [char name[13]]  if hasName;  char names[nameCount][13];  text[textLen];  u32 trailer (ignored)
 *
 * Encoded text: per little endian dword x ^= 0x0F1ACC1D then rotate right by 15; the trailing 1..3 bytes are inverted.
 */
#ifndef QFG5_QGM_H
#define QFG5_QGM_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

struct QgmNode {
	int16_t noun, verb, cond, seq;
	uint16_t mode, subCount, flags;
	uint32_t id;
	std::string name;                 // optional 13 byte name (empty if none)
	std::vector<std::string> names;   // per sub-message voice/sound names
	std::string text;                 // decoded text (Windows-1252 bytes)
};

struct QgmTree {
	uint32_t version;
	uint16_t treeId, unknown;
	std::vector<QgmNode> nodes;       // file order
};

/* Decode an in-memory ' MGQ' file. Returns false (and a message in err) on malformed data. */
bool qgm_parse(const uint8_t *data, size_t size, QgmTree *out, std::string *err);

/* In-place decoder of QGM text, exposed for tests. */
void qgm_decode_text(uint8_t *p, size_t len);

/* Voice file name of a message (sub_4D6130): prefix + treeId(3 base-36 digits) + noun(2) + verb(2) + '.' + cond(2) + seq(1).
 * prefix 's' = lip-sync track (CDA.SPK type 9), 'a' = speech WAV (type 10); CDA lookups are case-insensitive. */
std::string qgm_voice_name(char prefix, int treeId, int noun, int verb, int cond, int seq);

/* Find a node (linear search; the engine uses a BST on the same key order). */
const QgmNode *qgm_find(const QgmTree &t, int noun, int verb, int cond, int seq);

#endif
