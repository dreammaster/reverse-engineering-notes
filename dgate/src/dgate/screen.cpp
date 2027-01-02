#include "dgate/screen.h"

#include <algorithm>
#include <cstdlib>

namespace DGate {

// drawing is cut at the edges of the screen, whatever its size
const Box Screen::kWhole = {0, 0, 0x7FFF, 0x7FFF};

Screen::Screen(int width, int height) : _s(width, height), _large(width == kWidth), _black(true), _changed(true) {
	memset(_shown, 0, sizeof(_shown));
}

bool Screen::takeChanged() {
	const bool changed = _changed;
	_changed = false;
	return changed;
}

void Screen::setBackdrop(const Picture &picture) {
	_backdrop = picture;
	// it is dark when the interface starts: only the colors matter
	memcpy(_s.palette, picture.palette, sizeof(_s.palette));
	keepInterfaceColors();
}

void Screen::clear(const Box &box) {
	draw(_backdrop, 0, 0, box);
}

void Screen::fill(const Box &box, byte color) {
	const int right = std::min(box.x2, width() - 1), bottom = std::min(box.y2, height() - 1);
	for (int y = box.y1; y <= bottom; y++) {
		for (int x = box.x1; x <= right; x++)
			_s.put(x, y, color);
	}
	_changed = true;
}

void Screen::line(int x1, int y1, int x2, int y2, byte color, const Box &clip) {
	const int width = x2 - x1, height = y2 - y1, steps = std::max(std::abs(width), std::abs(height));
	for (int i = 0; i <= steps; i++) {
		const int x = x1 + (steps ? width * i / steps : 0), y = y1 + (steps ? height * i / steps : 0);
		if (clip.contains(x, y))
			_s.put(x, y, color);
	}
	_changed = true;
}

void Screen::frame(const Box &box, byte color) {
	line(box.x1, box.y1, box.x2, box.y1, color);
	line(box.x1, box.y2, box.x2, box.y2, color);
	line(box.x1, box.y1, box.x1, box.y2, color);
	line(box.x2, box.y1, box.x2, box.y2, color);
}

void Screen::bevel(const Box &box, int kind) {
	const bool raised = (kind & 4) != 0;
	if (kind == kButton)
		fill(box, kPlain);
	// twice as thick on the large screen: inwards if it stands out
	const int in = raised ? 1 : -1;
	const Box second = {box.x1 + in, box.y1 + in, box.x2 - in, box.y2 - in};
	if (kind & 0x10) {
		bevelPass(box, raised);
		if (_large)
			bevelPass(second, raised);
	} else {
		framePass(box, raised);
		if (_large)
			framePass(second, raised);
	}
	_changed = true;
}

void Screen::framePass(const Box &box, bool raised) {
	const byte upper = raised ? kLight : kDark, lower = raised ? kDark : kLight;
	line(box.x1, box.y2, box.x1, box.y1, upper);
	line(box.x1, box.y1, box.x2, box.y1, upper);
	line(box.x1 + 1, box.y2, box.x2, box.y2, lower);
	line(box.x2, box.y2, box.x2, box.y1 + 1, lower);
}

/** The backdrop is made of the grays 0x11 .. 0x19: its edges are drawn by making it lighter or darker. */
void Screen::bevelPass(const Box &box, bool raised) {
	enum { kMin = 0x11, kMax = 0x19, kUp = 4, kDown = 3 };
	byte lighter[256], darker[256];
	for (int i = 0; i < 256; i++)
		lighter[i] = darker[i] = (byte)i;
	for (int i = kMin; i < kMax; i++) {
		lighter[i] = (byte)std::min<int>(i + kUp, kMax);
		darker[i] = (byte)std::max<int>(i - kDown, kMin);
	}
	const byte *upper = raised ? lighter : darker, *lower = raised ? darker : lighter;
	for (int x = box.x1; x <= box.x2; x++)
		_s.put(x, box.y1, upper[_s.get(x, box.y1)]);
	for (int y = box.y1 + 1; y < box.y2; y++) {
		_s.put(box.x1, y, upper[_s.get(box.x1, y)]);
		_s.put(box.x2, y, lower[_s.get(box.x2, y)]);
	}
	for (int x = box.x1; x <= box.x2; x++)
		_s.put(x, box.y2, lower[_s.get(x, box.y2)]);
}

void Screen::draw(const Picture &picture, int x, int y, const Box &clip) {
	if (picture.empty())
		return;
	x += picture.x;
	y += picture.y;
	const int left = std::max(std::max(x, clip.x1), 0), right = std::min(std::min(x + picture.width - 1, clip.x2), width() - 1);
	const int top = std::max(std::max(y, clip.y1), 0), bottom = std::min(std::min(y + picture.height - 1, clip.y2), height() - 1);
	for (int row = top; row <= bottom; row++) {
		const byte *from = &picture.pixels[(size_t)(row - y) * picture.width];
		byte *to = _s.pixels() + (size_t)row * width();
		for (int column = left; column <= right; column++)
			to[column] = picture.invert ? to[column] ^ from[column - x] : from[column - x];
	}
	_changed = true;
}

void Screen::drawOver(const Picture &picture, int x, int y) {
	for (int row = 0; row < picture.height; row++) {
		for (int column = 0; column < picture.width; column++) {
			const byte color = picture.pixels[(size_t)row * picture.width + column];
			if (color != kTransparent)
				_s.put(x + picture.x + column, y + picture.y + row, color);
		}
	}
	_changed = true;
}

void Screen::recolor(const Box &box, byte from, byte to) {
	for (int y = box.y1; y <= box.y2; y++) {
		for (int x = box.x1; x <= box.x2; x++) {
			if (_s.get(x, y) == from)
				_s.put(x, y, to);
		}
	}
	_changed = true;
}

Picture Screen::grab(const Box &box) const {
	Picture out;
	out.x = box.x1;
	out.y = box.y1;
	out.width = box.width();
	out.height = box.height();
	out.pixels.resize((size_t)out.width * out.height);
	for (int y = 0; y < out.height; y++) {
		for (int x = 0; x < out.width; x++)
			out.pixels[(size_t)y * out.width + x] = _s.get(box.x1 + x, box.y1 + y);
	}
	return out;
}

int Screen::drawText(const Legend::Font &font, int x, int y, const std::string &text, int color, int outline) {
	_changed = true;
	return outline == kNoOutline ? font.drawText(_s, x, y, text, (byte)color) : font.drawTextOutlined(_s, x, y, text, (byte)color, (byte)outline);
}

int Screen::textWidth(const Legend::Font &font, const std::string &text, bool outlined) {
	return outlined ? font.textWidthOutlined(text) : font.textWidth(text);
}

void Screen::applyPalette(const byte *palette) {
	memcpy(_s.palette, palette, sizeof(_s.palette));
	keepInterfaceColors();
}

void Screen::applyPersonPalette(const byte *palette) {
	applyPalette(palette);
	memcpy(_s.palette, palette, 16 * 3);
	memcpy(_s.palette + 32 * 3, palette + 32 * 3, 224 * 3);
}

void Screen::applySmallPalette(const byte *palette) {
	applyPalette(palette);
	memcpy(_s.palette + 16 * 3, _backdrop.palette + 16 * 3, 3);
	memcpy(_s.palette + 32 * 3, palette + 32 * 3, 224 * 3);
}

void Screen::applyPicturePalette(const byte *palette) {
	keepInterfaceColors();
	memcpy(_s.palette + 16 * 3, palette + 16 * 3, 240 * 3);
}

void Screen::keepInterfaceColors() {
	byte *p = _s.palette;
	for (int i = 0; i < 16 * 3; i++)
		p[i] = (byte)(i / 3 * 63 / 15);
	memcpy(p + 16 * 3, _backdrop.palette + 16 * 3, 64 * 3);
	p[kHighlight * 3] = p[kHighlight * 3 + 1] = 63;
	p[kHighlight * 3 + 2] = 0;
	memset(p + kIconBackground * 3, 16, 3);
	memset(p + kWhite * 3, 63, 3);
}

void Screen::makeGray() {
	byte *p = _s.palette;
	for (int i = 26 * 3; i < kIconBackground * 3; i += 3)
		p[i] = p[i + 1] = p[i + 2] = (byte)((52 * p[i + 1] + 31 * p[i] + 17 * p[i + 2] + 50) / 100);
}

void Screen::showPalette() {
	showFade(kFadeSteps);
}

void Screen::showFade(int step) {
	for (int i = 0; i < 768; i++)
		_shown[i] = (byte)(_s.palette[i] * step / kFadeSteps);
	_black = step == 0;
	_changed = true;
}

} // namespace DGate
