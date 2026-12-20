/* The interface: turns the game's state into the screen. Room pictures come from what the translated room entry asked for (Game::roomPicture / overlays),
 * the click regions from Game::picRegions(). Pictures are read from the unpacked PIC files of a folder (PictureSource). */
#ifndef SHANNARA_INTERFACE_H
#define SHANNARA_INTERFACE_H

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "common/files.h"
#include "legend/pic.h"
#include "shannara/game.h"
#include "shannara/screen.h"

namespace Shannara {

class PictureSource {
public:
	explicit PictureSource(Common::GameFiles &files) : _files(files) {}
	/** The picture `id` = file number << 8 | entry (SHANxxx.PIC); NULL if it cannot be read. */
	const Legend::PicImage *get(uint32_t id);

private:
	Common::GameFiles &_files;
	std::map<int, std::unique_ptr<Legend::PicFile> > _pics;
	std::map<uint32_t, std::unique_ptr<Legend::PicImage> > _cache;
};

class Interface {
public:
	Interface(Game &game, PictureSource &pics) : _game(game), _pics(pics) {}
	/** The room's picture and its overlays in the picture window. */
	void drawRoom(Screen &screen);
	/** The verbs offered for an object (the popup menu, sub_105B0) as the words the menu shows (sub_101E8 trims the verb's name at its first blank-separated tail). */
	std::vector<std::string> verbMenu(int obj);

private:
	Game &_game;
	PictureSource &_pics;
};

} // namespace Shannara

#endif
