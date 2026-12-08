/* The picture decompressor of the Legend engines: PKWARE's Data Compression Library "implode" format (a 3 byte header - literal coding 0 = binary / 1 = ASCII, dictionary
 * size 4..6 = 1K..4K - and then a stream of literals and (length, distance) matches, coded with fixed Huffman-like tables), read by pieces from a source and written
 * by pieces to a sink.  This is the readable form of the interpreted routines at 0x2142A..0x218A7 of the original (sub_2142A, PictureDecoder_unpack / fetch /
 * getBlockOffset / skipBits / setup / setupArray); it has no connection to the emulated machine, so it can be used as it is by an engine.
 */
#ifndef GATEWAY_DCL_H
#define GATEWAY_DCL_H

#include <stdint.h>

namespace GW {

/** where the compressed bytes come from: the original asks for blocks of up to 0x800 bytes */
class DclSource {
public:
	virtual ~DclSource() {}
	/** fills buffer with up to maxSize bytes and returns how many it got (0 = no more data) */
	virtual uint16_t read(uint8_t *buffer, uint16_t maxSize) = 0;
};

/** where the decompressed bytes go: blocks of 0x1000 bytes and a last shorter one */
class DclSink {
public:
	virtual ~DclSink() {}
	virtual void write(const uint8_t *data, uint16_t size) = 0;
};

/** the constant tables of the format (found in the code segment of the original; the same for every Legend game that uses it) */
struct DclTables {
	uint8_t literalBits[256];        // length in bits of the code of every ASCII literal                         (original: cs:015A)
	uint16_t literalCodes[256];      // the codes (the bits as they are read, lowest bit first)                   (cs:025A)
	uint8_t lengthCodeBits[16];      // bits of the 16 length codes                                               (cs:013A)
	uint8_t lengthCodes[16];         // the length codes themselves                                               (cs:014A)
	uint8_t lengthExtraBits[16];     // extra bits that follow a length code                                      (cs:010A)
	uint16_t lengthBase[16];         // the length that a code starts at                                          (cs:011A)
	uint8_t distanceCodeBits[64];    // bits of the 64 distance codes                                             (cs:008A)
	uint8_t distanceCodes[64];       // the distance codes                                                        (cs:00CA)
};

enum DclResult {
	kDclOk = 0,
	kDclBadDictionarySize = 1,       // not 4..6
	kDclBadLiteralMode = 2,          // not 0 or 1
	kDclTooShort = 3,                // the first block has only the 3 header bytes (or fewer)
	kDclCorrupt = 4                  // a match with an invalid distance
};

/** decompresses the whole stream; the sink gets the data in blocks of 0x1000 bytes */
DclResult dclExplode(const DclTables &tables, DclSource &source, DclSink &sink);

} // namespace GW

#endif
