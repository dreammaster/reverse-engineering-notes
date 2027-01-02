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
const byte kInk = 15, kShadow = 0, kTextFill = 23, kChosen = 16;
const int kItemsX = 91, kItemsY = 155, kItemWidth = 66, kItemColumns = 3, kItemRows = 5;
const int kButtons[4][4] = {{4, 168, 24, 181}, {25, 168, 45, 181}, {4, 182, 24, 195}, {25, 182, 45, 195}};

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

void Screen::drawText(Legend::Surface &screen, const std::string &text, int bottom, const std::function<bool()> &more) {
	Legend::bevelFrame(screen, kTextX1 - 1, kTextY1, kTextX2 + 1, bottom);
	Legend::fillArea(screen, kTextX1, kTextY1 + 1, kTextX2, bottom - 1, kTextFill);
	Legend::TextWindow window;
	window.setup(kTextX1, kTextY1, kTextX2, bottom - 1, &_textFont, kInk, -1);
	if (more && bottom == kTextTall) {
		window.setPause();
		window.setMoreHandler(more);
	}
	window.print(screen, text);
}

void Screen::draw(Legend::Surface &screen, const ScreenState &state, const std::function<bool()> &more) {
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
	for (int i = 0; i < 4; i++) {
		const int *b = kButtons[i];
		Legend::buttonFrame(screen, b[0], b[1], b[2], b[3], true);
		place(screen, (uint16)(kButtonArt + i), b[0] + 2, b[1] + 2);
	}

	if (bottom)
		drawText(screen, state.text, bottom, more);
	if (bottom < kPanelTop)
		for (size_t i = 0; i < state.items.size() && i < (size_t)(kItemColumns * kItemRows); i++) {
			std::string name = state.items[i];
			while (!name.empty() && _listFont.textWidth(name) > kItemWidth - 3)
				name.erase(name.size() - 1);
			_listFont.drawText(screen, kItemsX + (int)(i / kItemRows) * kItemWidth, kItemsY + (int)(i % kItemRows) * _listFont.lineHeight(), name, kInk);
		}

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

void Screen::drawChoices(Legend::Surface &screen, const std::vector<std::string> &options, int highlighted, std::vector<int> &bottoms) {
	Legend::bevelFrame(screen, kTextX1 - 1, kTextY1, kTextX2 + 1, kTextTall);
	Legend::fillArea(screen, kTextX1, kTextY1 + 1, kTextX2, kTextTall - 1, kTextFill);
	Legend::TextWindow window;
	window.setup(kTextX1, kTextY1, kTextX2, kTextTall - 1, &_textFont, kInk, -1);
	bottoms.clear();
	for (size_t i = 0; i < options.size(); i++) {
		window.setColors(kInk, (int)i == highlighted ? kChosen : -1);
		window.print(screen, options[i]);
		bottoms.push_back(window.penY() - _textFont.yCenter() + _textFont.lineHeight());
		window.setColors(kInk, -1);
		window.newLine(screen);
	}
}

int Screen::commandAt(const ScreenState &state, int x, int y) const {
	if (x > kListX + kListWidth || y < kListY)
		return -1;
	int line = (y - kListY) / _listFont.lineHeight();
	return line < (int)state.commands.size() ? line : -1;
}

int Screen::directionAt(int x, int y) {
	for (int i = 0; i < kDirections; i++) {
		Legend::PicImage part;
		if (picture((uint16)(kCompassParts + i), part) && x >= kCompassX + part.x && x < kCompassX + part.x + part.width &&
		    y >= kCompassY + part.y && y < kCompassY + part.y + part.height)
			return i + 1;
	}
	return 0;
}

int Screen::buttonAt(int x, int y) {
	for (int i = 0; i < 4; i++)
		if (x >= kButtons[i][0] && y >= kButtons[i][1] && x <= kButtons[i][2] && y <= kButtons[i][3])
			return i;
	return -1;
}

int Screen::itemAt(const ScreenState &state, int x, int y) {
	if (x < kItemsX || y < kItemsY || x >= kItemsX + kItemColumns * kItemWidth || textCoversPanels(state.text))
		return -1;
	int row = (y - kItemsY) / _listFont.lineHeight();
	int index = (x - kItemsX) / kItemWidth * kItemRows + row;
	return row < kItemRows && index < (int)state.items.size() ? index : -1;
}

bool Screen::inPicture(int x, int y, int &pictureX, int &pictureY) {
	pictureX = x - kRoomX;
	pictureY = y - kRoomY;
	return x >= kRoomX && y >= kRoomY && x <= kTextX2 && y <= 125;
}

} // namespace Hoboken
