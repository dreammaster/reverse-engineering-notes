#include "gateway/dcl.h"

#include <string.h>

namespace GW {

namespace {

enum {
	kInputBlock = 0x800,           // the original reads the compressed data in blocks of this size
	kHistory = 0x1000,             // the window starts with this many bytes of (empty) history ...
	kFlushSize = 0x1000,           // ... and is written out in blocks of this size
	kWindowSize = 2 * kHistory,
	kMaxMatch = 0x204,             // longest match (code 0x305 - 0x100 - 2 + 0x100 ..), room behind the window
	kEndOfStream = 0x305,
	kError = 0x306                 // what fetch() returns when the input runs out
};

class Exploder {
public:
	Exploder(const DclTables &tables, DclSource &source, DclSink &sink) : _t(tables), _source(source), _sink(sink) {
		memset(_window, 0, sizeof _window);
		memset(_inBuf, 0, sizeof _inBuf);
		memset(_lengthLookup, 0, sizeof _lengthLookup);
		memset(_distanceLookup, 0, sizeof _distanceLookup);
		memset(_literal8, 0, sizeof _literal8);
		memset(_literalPrefix, 0, sizeof _literalPrefix);
		memset(_literal4, 0, sizeof _literal4);
		memset(_literal6, 0, sizeof _literal6);
		memcpy(_literalBits, tables.literalBits, sizeof _literalBits);
	}

	DclResult run();

private:
	const DclTables &_t;
	DclSource &_source;
	DclSink &_sink;

	int _literalMode;                    // 0: literals are 8 raw bits, 1: ASCII (Huffman coded) literals
	unsigned _dictBits;                  // 4..6
	unsigned _dictMask;                  // the low _dictBits bits
	uint16_t _bitBuf;                    // the next bits of the stream, lowest bit first; at least 8 are always valid
	unsigned _extraBits;                 // valid bits above the low 8 of _bitBuf
	uint16_t _inPos, _inLen;             // position in / bytes in _inBuf
	uint8_t _inBuf[kInputBlock + 0x20];
	uint8_t _window[kWindowSize + kMaxMatch + 0x20];

	// decoding tables, indexed with the next 8 (or 7) bits of the stream
	uint8_t _lengthLookup[256];          // -> length code 0..15
	uint8_t _distanceLookup[256];        // -> distance code 0..63
	uint8_t _literalBits[256];           // bits of the literal codes; shortened by the bits that the first level tables consume
	uint8_t _literalPrefix[256];         // ASCII literals: first byte of the code -> literal, or 0xFF = longer code
	uint8_t _literal4[256];              //   longer codes with a 4 bit prefix
	uint8_t _literal6[128];              //   ... a 6 bit prefix
	uint8_t _literal8[256];              //   ... an 8 bit prefix (low 8 bits all zero)

	static void buildLookup(uint8_t *lookup, const uint8_t *bits, const uint8_t *codes, int count);
	void buildLiteralTables();
	bool skipBits(unsigned n);
	unsigned fetch();
	unsigned matchDistance(unsigned matchLength);
	DclResult unpack();
};

/** table[code | k << bits] = symbol for all k: a lookup of the next 8 bits of the stream (setupArray) */
void Exploder::buildLookup(uint8_t *lookup, const uint8_t *bits, const uint8_t *codes, int count) {
	for (int symbol = count - 1; symbol >= 0; symbol--) {
		unsigned step = 1u << bits[symbol];
		for (unsigned i = codes[symbol]; i <= 0xFF; i += step)
			lookup[i] = (uint8_t)symbol;
	}
}

/** the tables for ASCII literals (setup): codes of up to 8 bits go into _literalPrefix directly; longer codes are split in a prefix that selects one of
 *  the second level tables and the rest of the code, which indexes the table */
void Exploder::buildLiteralTables() {
	unsigned mask = 0xFF;
	for (int symbol = 255; symbol >= 0; symbol--) {
		unsigned code = _t.literalCodes[symbol];
		unsigned shift = 0;
		uint8_t *table = _literalPrefix;
		unsigned bits = _literalBits[symbol];
		if (bits > 8) {
			if ((code & mask) != 0) {
				_literalPrefix[code & mask] = (uint8_t)mask;          // 0xFF: the code goes on in a second level table
				shift = 4;
				table = _literal4;
				if ((code & 0x3F) == 0) {
					shift = 6;
					table = _literal6;
					mask = 0x7F;
				}
			} else {
				shift = 8;
				table = _literal8;
			}
		}
		code >>= shift;
		bits -= shift;
		_literalBits[symbol] = (uint8_t)bits;
		unsigned step = 1u << bits;
		for (unsigned i = code; i <= mask; i += step)
			table[i] = (uint8_t)symbol;
		mask = 0xFF;
	}
}

/** drops n (<= 8) bits from the front of the bit buffer; false when the input is used up (the original answers 1) */
bool Exploder::skipBits(unsigned n) {
	if (_extraBits >= n) {
		_bitBuf >>= n;
		_extraBits -= n;
		return true;
	}
	// not enough bits: use up the ones that are there, get the next byte of the input
	_bitBuf >>= _extraBits;
	n -= _extraBits;
	if (_inLen <= _inPos) {
		_inLen = _source.read(_inBuf, kInputBlock);
		if (_inLen == 0)
			return false;
		_inPos = 0;
	}
	_bitBuf |= (uint16_t)(_inBuf[_inPos++] << 8);
	_bitBuf >>= n;
	_extraBits = 8 - n;
	return true;
}

/** the next literal (0..0xFF), or a match length code (0x100 + length - 2, up to 0x304), or kEndOfStream / kError */
unsigned Exploder::fetch() {
	if (_bitBuf & 1) {                                      // a match: length code, extra bits
		if (!skipBits(1))
			return kError;
		unsigned code = _lengthLookup[_bitBuf & 0xFF];
		if (!skipBits(_t.lengthCodeBits[code]))
			return kError;
		unsigned extra = _t.lengthExtraBits[code];
		unsigned length = code;
		if (extra) {
			length = (_bitBuf & ((1u << extra) - 1)) + _t.lengthBase[code];
			if (!skipBits(extra))
				return kError;
		}
		return length + 0x100;
	}

	if (!skipBits(1))                                       // a literal
		return kError;
	if (_literalMode == 0) {
		unsigned literal = _bitBuf & 0xFF;
		return skipBits(8) ? literal : kError;
	}

	unsigned literal;
	unsigned first = _bitBuf & 0xFF;
	if (first == 0) {
		if (!skipBits(8))
			return kError;
		literal = _literal8[_bitBuf & 0xFF];
	} else {
		literal = _literalPrefix[first];
		if (literal == 0xFF) {                              // the code is longer than the 8 bits at hand
			if (_bitBuf & 0x3F) {
				if (!skipBits(4))
					return kError;
				literal = _literal4[_bitBuf & 0xFF];
			} else {
				if (!skipBits(6))
					return kError;
				literal = _literal6[_bitBuf & 0x7F];
			}
		}
	}
	return skipBits(_literalBits[literal]) ? literal : kError;
}

/** the distance of a match (1 .. dictionary size), 0 when the input is used up */
unsigned Exploder::matchDistance(unsigned matchLength) {
	unsigned code = _distanceLookup[_bitBuf & 0xFF];
	if (!skipBits(_t.distanceCodeBits[code]))
		return 0;
	unsigned low;
	if (matchLength == 2) {                                 // short matches have only 2 more bits
		low = (code << 2) | (_bitBuf & 3);
		if (!skipBits(2))
			return 0;
	} else {
		low = (code << _dictBits) | (_dictMask & _bitBuf);
		if (!skipBits(_dictBits))
			return 0;
	}
	return low + 1;
}

DclResult Exploder::unpack() {
	unsigned pos = kHistory;
	bool corrupt = false;
	for (;;) {
		unsigned symbol = fetch();
		if (symbol >= kEndOfStream)
			break;
		if (symbol < 0x100) {
			_window[pos++] = (uint8_t)symbol;
		} else {
			unsigned length = symbol - 0xFE;
			unsigned distance = matchDistance(length);
			if (distance == 0) {
				corrupt = true;
				break;
			}
			for (unsigned i = 0; i < length; i++, pos++)            // (the source may overlap what is written: byte by byte)
				_window[pos] = _window[pos - distance];
		}
		if (pos >= kWindowSize) {                           // a block is complete: write it, move the rest to the front
			_sink.write(_window + kHistory, kFlushSize);
			pos -= kFlushSize;
			memmove(_window, _window + kHistory, pos);
		}
	}
	_sink.write(_window + kHistory, (uint16_t)(pos - kHistory));
	return corrupt ? kDclCorrupt : kDclOk;
}

DclResult Exploder::run() {
	_inLen = _source.read(_inBuf, kInputBlock);
	if (_inLen <= 4)
		return kDclTooShort;
	_literalMode = _inBuf[0];
	_dictBits = _inBuf[1];
	_bitBuf = _inBuf[2];
	_extraBits = 0;
	_inPos = 3;
	if (_dictBits < 4 || _dictBits > 6)
		return kDclBadDictionarySize;
	_dictMask = 0xFFFFu >> (16 - _dictBits);
	if (_literalMode == 1)
		buildLiteralTables();
	else if (_literalMode != 0)
		return kDclBadLiteralMode;
	buildLookup(_lengthLookup, _t.lengthCodeBits, _t.lengthCodes, 16);
	buildLookup(_distanceLookup, _t.distanceCodeBits, _t.distanceCodes, 64);
	return unpack();
}

} // namespace

DclResult dclExplode(const DclTables &tables, DclSource &source, DclSink &sink) {
	Exploder *e = new Exploder(tables, source, sink);
	DclResult r = e->run();
	delete e;
	return r;
}

} // namespace GW
