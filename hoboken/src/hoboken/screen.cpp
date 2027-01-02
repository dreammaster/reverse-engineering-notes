#include "hoboken/screen.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "legend/draw.h"
#include "legend/textwindow.h"

namespace Hoboken {

namespace {

// picture numbers: file * 256 + entry
const uint16 kBackground = 32, kGreys = 0x3246, kCompass = 0, kCompassParts = 1, kButtonArt = 21, kCompassPanel = 0x101, kMiddlePanel = 0x102;
const int kDirections = 10;
// where things are
const int kRoomX = 51, kRoomY = 4, kCompassX = 4, kCompassY = 129;
const int kTextX1 = 51, kTextY1 = 128, kTextX2 = 314, kTextShort = 149, kTextTall = 196, kPanelTop = 151;
const int kListX = 1, kListY = 4, kListWidth = 49;
const byte kInk = 15, kShadow = 0, kTextFill = 23;

// the parts of the palette: greys for the interface, the background's, and the room picture's
void setColours(Legend::Surface &screen, const Legend::PicImage &image, int first, int last) {
	if (image.hasPalette)
		memcpy(screen.palette + first * 3, image.palette + first * 3, (size_t)(last - first + 1) * 3);
}

bool readFont(const Common::GameFiles &files, const char *name, Legend::Font &font) {
	Common::Bytes data;
	return files.load(name, data) && font.load(data);
}

} // namespace

bool Screen::load() {
	Legend::PicImage background;
	return readFont(_files, "HOBO_10.FNT", _textFont) && readFont(_files, "HOBO_01.FNT", _listFont) && picture(kBackground, background) &&
	       picture(kGreys, _greys);
}

bool Screen::picture(uint16 number, Legend::PicImage &out) {
	int file = number >> 8;
	if (!_pictureFiles.count(file)) {
		char name[16];
		snprintf(name, sizeof(name), "HOBO_%02d.PIC", file);
		Common::Bytes data;
		if (!_files.load(name, data) || !_pictureFiles[file].load(data)) {
			_pictureFiles.erase(file);
			return false;
		}
	}
	const Legend::PicFile &pictures = _pictureFiles[file];
	size_t entry = number & 0xFF;
	return entry < pictures.size() && pictures.decode(entry, out);
}

void Screen::place(Legend::Surface &screen, uint16 number, int x, int y) {
	Legend::PicImage image;
	if (picture(number, image) && !image.pixels.empty())
		Legend::drawPicture(screen, x + image.x, y + image.y, &image.pixels[0], image.width, image.height, (image.flags & 0x40) != 0);
}

// the layers are composed in the first one's frame; a layer's own position is within it
void Screen::drawRoom(Legend::Surface &screen, const std::vector<uint16> &pictures) {
	for (size_t i = 0; i < pictures.size(); i++) {
		Legend::PicImage image;
		if (!picture(pictures[i], image) || image.pixels.empty())
			continue;
		setColours(screen, image, 80, 255);
		Legend::drawPicture(screen, kRoomX + image.x, kRoomY + image.y, &image.pixels[0], image.width, image.height, (image.flags & 0x40) != 0);
	}
}

// where the text window's frame ends: two lines, or as many as the text takes
int Screen::textBottom(const std::string &text) {
	Legend::Surface scratch;
	Legend::TextWindow measure;
	measure.setup(kTextX1, kTextY1, kTextX2, kTextTall - 1, &_textFont, kInk, -1);
	measure.print(scratch, text);
	int lines = (measure.penOffsetY() - _textFont.yCenter()) / _textFont.lineHeight() + 1;
	int bottom = kTextY1 + lines * _textFont.lineHeight() + 5;
	return measure.scrolled() || bottom > kTextTall ? kTextTall : std::max(bottom, kTextShort);
}

void Screen::drawText(Legend::Surface &screen, const std::string &text, int bottom) {
	Legend::bevelFrame(screen, kTextX1 - 1, kTextY1, kTextX2 + 1, bottom);
	Legend::fillArea(screen, kTextX1, kTextY1 + 1, kTextX2, bottom - 1, kTextFill);
	Legend::TextWindow window;
	window.setup(kTextX1, kTextY1, kTextX2, bottom - 1, &_textFont, kInk, -1);
	window.print(screen, text);
}

void Screen::draw(Legend::Surface &screen, const ScreenState &state) {
	Legend::PicImage background;
	if (picture(kBackground, background) && !background.pixels.empty()) {
		setColours(screen, background, 16, 31);
		screen.blit(0, 0, &background.pixels[0], background.width, background.height);
	}
	setColours(screen, _greys, 0, 15);
	Legend::bevelFrame(screen, kTextX1 - 1, kRoomY - 1, kTextX2 + 1, 126);
	drawRoom(screen, state.pictures);

	// the panels along the bottom, unless the text reaches down to them
	int bottom = state.text.empty() ? 0 : textBottom(state.text);
	if (bottom < kPanelTop) {
		Legend::bevelFrame(screen, 50, kPanelTop, 83, 196);
		place(screen, kCompassPanel, 51, 152);
		Legend::bevelFrame(screen, 87, kPanelTop, 288, 196);
		place(screen, kMiddlePanel, 88, 152);
		Legend::bevelFrame(screen, 292, kPanelTop, 315, 196);
	}

	// the compass, with a part for each way out, and the buttons under it
	Legend::bevelFrame(screen, 3, 128, 46, 196);
	place(screen, kCompass, kCompassX, kCompassY);
	for (int i = 0; i < kDirections; i++)
		if (state.exits & (1 << i))
			place(screen, (uint16)(kCompassParts + i), kCompassX, kCompassY);
	static const int kButtons[4][4] = {{4, 168, 24, 181}, {25, 168, 45, 181}, {4, 182, 24, 195}, {25, 182, 45, 195}};
	for (int i = 0; i < 4; i++) {
		const int *b = kButtons[i];
		Legend::buttonFrame(screen, b[0], b[1], b[2], b[3], true);
		place(screen, (uint16)(kButtonArt + i), b[0] + 2, b[1] + 2);
	}

	if (bottom)
		drawText(screen, state.text, bottom);

	int y = kListY;
	for (size_t i = 0; i < state.commands.size(); i++) {
		std::string name = state.commands[i];
		while (_listFont.textWidth(name) > kListWidth && name.rfind(' ') != std::string::npos)
			name.erase(name.rfind(' '));
		_listFont.drawText(screen, kListX + 1, y + 1, name, kShadow);
		_listFont.drawText(screen, kListX, y, name, kInk);
		y += _listFont.lineHeight();
	}
}

} // namespace Hoboken
