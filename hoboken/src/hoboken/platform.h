// What the game needs of the machine it runs on: a way to show the screen and to hear
// from the player. Platform code includes only this.

#ifndef HOBOKEN_PLATFORM_H
#define HOBOKEN_PLATFORM_H

#include "common/files.h"
#include "legend/surface.h"

namespace Hoboken {

struct Event {
	enum Type { kQuit, kClick, kKey };
	Type type;
	int x, y;      // of a click, on the 320x200 screen
	int key;       // 27 escape, or a character
	Event() : type(kQuit), x(0), y(0), key(0) {}
};

class Platform {
public:
	virtual ~Platform() {}
	virtual void present(const Legend::Surface &screen) = 0;
	/** Waits for the player. */
	virtual Event wait() = 0;
};

/** Plays a new game until the player quits; false if the game's files cannot be read. */
bool play(const Common::GameFiles &files, Platform &platform);

} // namespace Hoboken

#endif
