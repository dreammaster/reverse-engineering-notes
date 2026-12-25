#pragma once
#include "fod/types.h"
#include "fod/map.h"

namespace fod {

// The 16-colour master palette (FOD MASTER_PALETTE, 6-bit VGA values scaled to 8 bit).
const Rgb *masterPalette();

// The video modes of the original, numbered as in the save's video mode byte (Disk1::gfxMode).
enum class VideoMode : uint8_t { Cga = 0, Tandy = 1, Ega = 2, Vga = 3 };

// The colour shown at (x, y) for a pixel of the given 16-colour index. All art is stored in 16 colours: VGA loads its
// own palette, Tandy and EGA show the standard RGBI colours, and CGA dithers each colour into its four.
Rgb videoColour(VideoMode mode, uint8_t index, int x, int y);

// "cga", "tandy", "ega" or "vga".
bool parseVideoMode(const std::string &name, VideoMode &mode);

// TILES: LZSS -> 1000 tiles of 16x16, 4bpp (high nibble = left pixel).
class Tiles {
public:
	explicit Tiles(const Bytes &file);
	size_t count() const { return _d.size() / 128; }
	void blit(Image &img, int x, int y, int tile) const;
private:
	Bytes _d;
};

// FONT: u16 count then 8x8 4bpp glyphs (32 bytes each).
class Font {
public:
	explicit Font(const Bytes &file);
	size_t count() const { return _glyphs.size() / 32; }
	void blit(Image &img, int x, int y, int ch, Rgb fg) const;
private:
	Bytes _glyphs;
};

Image renderMap(const Map &map, const Tiles &tiles);

} // namespace fod
