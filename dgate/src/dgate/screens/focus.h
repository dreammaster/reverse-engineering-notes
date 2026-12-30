/* The focus in Abri: a lens is moved over a map of runes; the one it is over starts the spell (original: 0x5B870 - 0x5C317). */
#ifndef DGATE_SCREENS_FOCUS_H
#define DGATE_SCREENS_FOCUS_H

#include "dgate/region.h"
#include "dgate/screens/special.h"

namespace DGate {

class FocusScreen : public SpecialScreen {
public:
	explicit FocusScreen(MainScreen &main) : SpecialScreen(main) {}
	/** The place it is aimed at, before and after. */
	int run(int place);

private:
	enum { kPlaces = 69, kUndoMax = 256 };
	enum Action { kNoAction, kExit, kHelp, kUndo, kReset };

	/** The one that is nearest to a point. */
	int placeAt(int x, int y) const;
	/** Moves the lens with its corner there. */
	void drawLens(int x, int y);
	void pickUp(int x, int y);
	/** Puts it on the place nearest to its center. */
	void putDown(bool remember);
	void moveTo(int x, int y, bool remember);
	void moveToLast() { moveTo(_places[(size_t)(2 * _aimed.back())], _places[(size_t)(2 * _aimed.back() + 1)], false); }

	std::vector<int> _places, _corners;
	std::vector<int> _aimed;             // where it has been, the last one is now
	Picture _lens, _under, _map;         // _map is twice as large as the one on the screen
	Region _region;                      // of the lens when it was put down
	int _x = 0, _y = 0;
	int _grabX = 0, _grabY = 0;
	bool _moving = false;
};

} // namespace DGate

#endif
