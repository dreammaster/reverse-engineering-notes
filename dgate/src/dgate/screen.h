/* The 640 x 480 screen, or one of 320 x 200: 256 colors, bevels, pictures and texts on it, fades (original: 0x60690 - 0x61490, 0x67EF0 - 0x68590).
 *
 * Each picture that fills the picture window brings a palette for everything; the colors 0-79 and the last two belong to the interface and are put back
 * by applyPalette(). Rectangles are inclusive on all sides, as in the original. */
#ifndef DGATE_SCREEN_H
#define DGATE_SCREEN_H

#include "dgate/picture.h"
#include "legend/font.h"
#include "legend/surface.h"

namespace DGate {

struct Box {
	int x1, y1, x2, y2;
	bool contains(int x, int y) const { return x >= x1 && x <= x2 && y >= y1 && y <= y2; }
	int width() const { return x2 - x1 + 1; }
	int height() const { return y2 - y1 + 1; }
};

class Screen {
public:
	enum { kWidth = 640, kHeight = 480 };
	enum Color { kDark = 6, kPlain = 10, kLight = 15, kHighlight = 16, kSpeech = 31, kBoxColor = 21, kPointer = 15, kIconBackground = 254, kWhite = 255 };
	enum Bevel { kSunken = 0x10, kRaised = 0x14, kButton = 4, kButtonPressed = 8, kInset = 0x18 };
	enum { kNoOutline = -1 };
	/** A pixel of this color isn't drawn by drawOver(). */
	enum { kTransparent = 254 };

	explicit Screen(int width = kWidth, int height = kHeight);
	int width() const { return _s.width(); }
	int height() const { return _s.height(); }

	Legend::Surface &surface() { return _s; }
	const Legend::Surface &surface() const { return _s; }
	/** What is seen: the surface with this palette. All black after fadeOut(). */
	const byte *shownPalette() const { return _shown; }
	/** Something has been drawn since the last call. */
	bool takeChanged();
	/** Something has been drawn on the surface directly. */
	void touch() { _changed = true; }

	void setBackdrop(const Picture &picture);
	/** Puts the backdrop back. */
	void clear(const Box &box);
	void fill(const Box &box, byte color);
	void frame(const Box &box, byte color);
	void bevel(const Box &box, int kind);
	void line(int x1, int y1, int x2, int y2, byte color, const Box &clip = kWhole);

	/** The picture at its place in a window that starts at (x, y); what is outside of clip isn't drawn. */
	void draw(const Picture &picture, int x, int y, const Box &clip = kWhole);
	/** The same, but what is transparent in the picture stays as it is. */
	void drawOver(const Picture &picture, int x, int y);
	/** Replaces one color by another. */
	void recolor(const Box &box, byte from, byte to);
	/** What is there now, as a picture that belongs there. */
	Picture grab(const Box &box) const;

	int drawText(const Legend::Font &font, int x, int y, const std::string &text, int color, int outline = kNoOutline);
	static int textWidth(const Legend::Font &font, const std::string &text, bool outlined);

	// Palette
	byte *palette() { return _s.palette; }
	/** The palette of a picture for all colors, then the interface's; it is seen with showPalette(). */
	void applyPalette(const byte *palette);
	/** Of a person in a conversation or a map: only 16 colors, 16-31, are the interface's. */
	void applyPersonPalette(const byte *palette);
	/** Of a small screen: 0-31 are the interface's, and the color for highlights is that of the backdrop. */
	void applySmallPalette(const byte *palette);
	/** Of a book: only the grays, 0-15, are the interface's. */
	void applyPicturePalette(const byte *palette);
	void keepInterfaceColors();
	/** What a dog sees. */
	void makeGray();
	bool isBlack() const { return _black; }
	void showPalette();
	/** Step 0 (black) .. kFadeSteps of a fade; the caller waits between them. */
	enum { kFadeSteps = 16 };
	void showFade(int step);

	static const Box kWhole;

private:
	void bevelPass(const Box &box, bool raised);
	void framePass(const Box &box, bool raised);

	Legend::Surface _s;
	bool _large;
	Picture _backdrop;
	byte _shown[768];
	bool _black, _changed;
};

} // namespace DGate

#endif
