/* Autodesk FLI/FLC animation files (the .FLC cut scenes and effects of the later engine): a 128-byte header, then frames made of chunks that draw into a paletted
 * 8-bit screen. Supported chunk types: COLOR_256 (4), COLOR_64 (11), DELTA_FLC / SS2 (7), DELTA_FLI / LC (12), BYTE_RUN (15), COPY (16), BLACK (13), STAMP (18, ignored).
 * Palette entries are 6-bit VGA values (the files store 8-bit-looking 0..63 components, as the original's PALETTE chunk does).
 */
#ifndef LEGEND_FLIC_H
#define LEGEND_FLIC_H

#include <vector>

#include "common/types.h"

namespace Legend {

class FlicPlayer {
public:
	FlicPlayer();

	/** Takes the file's bytes (kept by reference-free copy) and reads the header; false if it is not a FLI/FLC. */
	bool load(const Common::Bytes &data);
	int width() const { return _w; }
	int height() const { return _h; }
	int frameCount() const { return _frames; }
	/** Time to the next frame in milliseconds (header speed field: FLC in ms, FLI in 1/70 s). */
	int frameDelay() const { return _delay; }

	/** Decodes the next frame onto the screen and palette (the first call decodes frame 1). Returns false after the last frame. */
	bool nextFrame();
	/** The 8-bit screen, width * height. */
	const byte *pixels() const { return &_screen[0]; }
	/** 6-bit VGA palette (768 bytes). */
	const byte *palette() const { return _palette; }
	int currentFrame() const { return _current; }

private:
	void chunk(uint16 type, const byte *p, const byte *end);
	void color(const byte *p, const byte *end, int scale);
	void deltaFlc(const byte *p, const byte *end);
	void deltaFli(const byte *p, const byte *end);
	void byteRun(const byte *p, const byte *end);

	std::vector<byte> _data, _screen;
	byte _palette[768];
	int _w, _h, _frames, _delay, _current;
	size_t _pos;
	bool _fli;
};

} // namespace Legend

#endif
