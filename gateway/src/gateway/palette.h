/* Setting the colours of the screen: the readable form of Screen_setEGAPalette (0x22AFC) of the original.
 *
 * The game keeps its palette as a list of colours in the format of the video card that it found: EGA (one byte per colour, "rgbRGB" in the six low bits) or, for other
 * cards, three bytes per colour.  The routine turns that into what the card in the PC wants: the sixteen attribute registers of an EGA/VGA card, or the colour registers
 * of the VGA DAC.  The code has no connection to the emulated machine: the colour data come from a PaletteSource and the card is a PaletteHardware.
 */
#ifndef GATEWAY_PALETTE_H
#define GATEWAY_PALETTE_H

#include <stdint.h>

namespace GW {

/** the colour data (an array of bytes in the program's memory) */
class PaletteSource {
public:
	virtual ~PaletteSource() {}
	virtual uint8_t byteAt(uint16_t index) const = 0;
	/** the grey levels for a monochrome display, indexed by how bright a colour is (0..9; DS:132A for component 0, DS:1334 for component 1); the third component is always 0 */
	virtual uint8_t greyLevel(int component, uint16_t index) const = 0;
};

/** what the graphics card is told */
class PaletteHardware {
public:
	virtual ~PaletteHardware() {}
	virtual void waitForVerticalRetrace() = 0;
	/** starts a load of the DAC colour registers at colour 0 */
	virtual void dacStart() = 0;
	/** the next DAC colour component (six bits): red, green, blue of one colour in turn */
	virtual void dacComponent(uint8_t value) = 0;
	/** resets the index/data flip flop of the attribute controller */
	virtual void attributeReset() = 0;
	/** writes the attribute controller register index (a palette entry 0..15, or 0x11 for the border colour) */
	virtual void attribute(uint8_t index, uint8_t value) = 0;
	/** turns the screen on again (the palette is no longer addressed by the program) */
	virtual void attributeEnable() = 0;
};

/** the settings of the game that the routine depends on */
struct PaletteSettings {
	uint16_t type;                // DS:0FCE: 0 no palette at all, 1 EGA colours (one byte each), other types: three bytes per colour
	uint16_t entries;             // DS:0FD2 + 2 * type: how many bytes of colour data there are (a third of that many colours for the types of three bytes)
	bool dac;                     // DS:0A242 == 5: the card has a colour DAC (VGA), else only the attribute registers are loaded
	bool monochrome;              // the flag in the video segment (DS:908A): the display is monochrome, the colours are mapped to grey levels
};

/** sets the palette; the bytes of source start at index 0 */
void setPalette(const PaletteSettings &settings, const PaletteSource &source, PaletteHardware &hardware);

} // namespace GW

#endif
