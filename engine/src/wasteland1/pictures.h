#pragma once
// Pictures and tile sets: the "msq" blocks of ALLPICS / ALLHTDS, Huffman decoding and the XOR filters.
// The buffered DOS reads underneath (118D2) are still the original routine.
#include "wasteland1/machine.h"

namespace wl {

// 11AE8: reads the header of the block at the file position and its Huffman tree; false for a wrong "msq" header
bool openPackedBlock(Machine &m, bool checkHeader);
// 11B83: decodes up to `count` bytes of the open block to segment:offset
void unpack(Machine &m, uint16_t segment, uint16_t offset, uint16_t count);
// 11B5C: copies `count` bytes that are stored as they are
void copyStored(Machine &m, uint16_t offset, uint16_t count);
// 10144: undoes the vertical XOR filter of the picture at ds:[472D]
void xorDecodePicture(Machine &m);
// 184E8: loads location picture `picture` and starts its animation; false when it is loaded already
bool loadPicture(Machine &m, uint8_t picture);
// 186B6: loads the tile set ds:4655
void loadTiles(Machine &m);

} // namespace wl
