// The game as the player meets it: the screen, and what clicks on it do. The platform
// only shows the picture and reports clicks and keys.

#ifndef HOBOKEN_INTERFACE_H
#define HOBOKEN_INTERFACE_H

#include <set>
#include <string>
#include <vector>

#include "common/files.h"
#include "hoboken/game.h"
#include "hoboken/gamestate.h"
#include "hoboken/platform.h"
#include "hoboken/screen.h"
#include "hoboken/text.h"
#include "legend/rgn.h"
#include "legend/surface.h"

namespace Hoboken {

class Interface : private LogicHost {
public:
	Interface(const Common::GameFiles &files, Platform &platform);
	/** Reads the game's files and sets up a new game; false if something is missing. */
	bool start();
	/** Plays until the player quits. */
	void run();

private:
	void print(const std::string &text) override;
	void showPictures(const std::vector<uint16> &pictures) override;
	void conversationBegins(int picture) override;
	void conversationEnds() override;
	void conversationLine(const std::string &text, int voice) override;
	int conversationChoice(const std::vector<std::string> &options, int highlighted) override;
	int32 service(const char *name, const Words &args) override;

	Event waitEvent();
	void pause();
	void command(int verb, int direct, int indirect);
	void click(int x, int y);
	void chooseCommand(size_t index);
	void chooseObject(int object);
	int objectInPicture(int x, int y);
	std::vector<int> carried();
	std::string objectName(int object);
	std::string commandName(int verb);
	int commandObjects(int verb);
	void refresh();
	void draw();
	void save();
	void restore();

	const Common::GameFiles &_files;
	Platform &_platform;
	GameText _text;
	GameState _state;
	Screen _screen;
	Game *_game;
	Legend::Surface _surface;
	Legend::RgnFile _regions;
	int _regionFile;
	ScreenState _view;
	uint16 _base;                      // the room's own picture
	std::vector<uint16> _layers;       // what is drawn over it
	std::string _message;
	std::set<int> _hiddenObjects, _hiddenRegions;
	Common::Bytes _undo;
	int _verb, _direct;        // a command waiting for its objects
	int _conversationPicture;
	bool _quit;

public:
	~Interface();
};

} // namespace Hoboken

#endif
