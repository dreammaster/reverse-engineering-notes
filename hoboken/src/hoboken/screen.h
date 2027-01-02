// The game's screen: the command list down the left, the room's picture, the text
// window, and along the bottom the compass and the buttons.

#ifndef HOBOKEN_SCREEN_H
#define HOBOKEN_SCREEN_H

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "common/files.h"
#include "legend/font.h"
#include "legend/pic.h"
#include "legend/surface.h"

namespace Hoboken {

/** What the screen shows. */
struct ScreenState {
	std::vector<uint16> pictures;        // the room's layers, bottom first (see scene.h)
	uint16 exits;                        // a bit for each direction the compass offers
	std::vector<std::string> commands;   // listed at the top left
	std::string text;                    // in the text window
	std::vector<std::string> items;      // what is carried, in the middle panel
	ScreenState() : exits(0) {}
};

class Screen {
public:
	explicit Screen(const Common::GameFiles &files) : _files(files) {}
	/** False if a font or the interface pictures cannot be read. */
	bool load();
	/** `more` is called when the text window is full, before it scrolls. */
	void draw(Legend::Surface &screen, const ScreenState &state, const std::function<bool()> &more = std::function<bool()>());
	/** The text window with things to choose between; `bottoms` gets where each of them ends. */
	void drawChoices(Legend::Surface &screen, const std::vector<std::string> &options, int highlighted, std::vector<int> &bottoms);

	// ---- what is at a point of the screen ----
	/** The line of the command list, or -1. */
	int commandAt(const ScreenState &state, int x, int y) const;
	/** The compass direction (1 north, clockwise to 8, 9 up, 10 down), or 0. */
	int directionAt(int x, int y);
	/** The buttons under the compass: 0 wait, 1 save, 2 rest, 3 undo, or -1. */
	static int buttonAt(int x, int y);
	/** What is carried, or -1. */
	int itemAt(const ScreenState &state, int x, int y);
	static bool inPicture(int x, int y, int &pictureX, int &pictureY);
	/** True if the text takes more room than its two lines and covers the panels. */
	bool textCoversPanels(const std::string &text) { return !text.empty() && textBottom(text) >= 151; }

private:
	bool picture(uint16 number, Legend::PicImage &out);
	void place(Legend::Surface &screen, uint16 number, int x, int y);
	void drawRoom(Legend::Surface &screen, const std::vector<uint16> &pictures);
	int textBottom(const std::string &text);
	void drawText(Legend::Surface &screen, const std::string &text, int bottom, const std::function<bool()> &more);

	const Common::GameFiles &_files;
	std::map<int, Legend::PicFile> _pictureFiles;
	Legend::Font _textFont, _listFont;
	Legend::PicImage _greys;             // a picture with the interface's colours 0 to 15
};

} // namespace Hoboken

#endif
