// The game's screen: the command list down the left, the room's picture, the text
// window, and along the bottom the compass and the buttons.

#ifndef HOBOKEN_SCREEN_H
#define HOBOKEN_SCREEN_H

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
	ScreenState() : exits(0) {}
};

class Screen {
public:
	explicit Screen(const Common::GameFiles &files) : _files(files) {}
	/** False if a font or the interface pictures cannot be read. */
	bool load();
	void draw(Legend::Surface &screen, const ScreenState &state);

private:
	bool picture(uint16 number, Legend::PicImage &out);
	void place(Legend::Surface &screen, uint16 number, int x, int y);
	void drawRoom(Legend::Surface &screen, const std::vector<uint16> &pictures);
	int textBottom(const std::string &text);
	void drawText(Legend::Surface &screen, const std::string &text, int bottom);

	const Common::GameFiles &_files;
	std::map<int, Legend::PicFile> _pictureFiles;
	Legend::Font _textFont, _listFont;
	Legend::PicImage _greys;             // a picture with the interface's colours 0 to 15
};

} // namespace Hoboken

#endif
