#include "gateway/palette.h"

namespace GW {

namespace {

/** one colour of an EGA palette byte (bits 5..0 = r g b R G B) as a 6 bit DAC level: the two bits of a colour give 0, 21, 42 or 63 */
uint8_t egaLevel(unsigned high, unsigned low) {
	return (uint8_t)(((high & 1) << 1 | (low & 1)) * 21);
}

} // namespace

void setPalette(const PaletteSettings &s, const PaletteSource &source, PaletteHardware &hw) {
	if (s.type == 0)
		return;
	hw.waitForVerticalRetrace();
	if (!s.dac) {                                                     // an EGA card: the 16 colours go into the attribute registers
		hw.attributeReset();
		for (uint16_t i = 0; i < 16; i++)
			hw.attribute((uint8_t)i, source.byteAt(i));
		hw.attributeReset();
		hw.attribute(0x11, 0);                                        // the border colour
		hw.attributeEnable();
		return;
	}
	const uint8_t border = source.byteAt(0) != 0 ? 0x0F : 0;
	int16_t colours = (int16_t)s.entries;
	if (s.type != 1)
		colours = (int16_t)(colours / 3);
	hw.dacStart();
	uint16_t next = 0;                                                // (the data of the types of three bytes are read through a pointer that advances)
	for (int16_t i = 0; i < colours; i++) {
		if (!s.monochrome) {
			if (s.type == 1) {                                        // EGA colour byte: red (bits 2, 5), green (bits 1, 4), blue (bits 0, 3)
				const unsigned b = source.byteAt((uint16_t)i);
				hw.dacComponent(egaLevel(b >> 2, b >> 5));
				hw.dacComponent(egaLevel(b >> 1, b >> 4));
				hw.dacComponent(egaLevel(b >> 0, b >> 3));
			} else {
				hw.dacComponent(source.byteAt(next++));
				hw.dacComponent(source.byteAt(next++));
				hw.dacComponent(source.byteAt(next++));
			}
		} else {
			uint16_t level;                                           // how bright the colour is: an index into the grey tables
			if (s.type == 1) {
				const unsigned b = source.byteAt((uint16_t)i);
				level = (uint16_t)(((b & 1) ? 2 : 0) + ((b & 2) ? 2 : 0) + ((b & 4) ? 2 : 0) + ((b & 8) != 0) + ((b & 0x10) != 0) + ((b & 0x20) != 0));
			} else {
				const int8_t v = (int8_t)source.byteAt(next);
				level = (uint16_t)((v / 0x1F) * 3);
				next = (uint16_t)(next + 3);
			}
			hw.dacComponent(source.greyLevel(0, level));
			hw.dacComponent(source.greyLevel(1, level));
			hw.dacComponent(0);
		}
	}
	if (s.type == 3)
		return;
	hw.attributeReset();
	hw.attribute(0x11, border);
	hw.attributeEnable();
}

} // namespace GW
