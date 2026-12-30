/* The board at the door of the cave: nine arrows; clicking one turns it and those next to it (original: 0x5AA21 - 0x5B81F). */
#ifndef DGATE_SCREENS_BOARD_H
#define DGATE_SCREENS_BOARD_H

#include "dgate/region.h"
#include "dgate/screens/special.h"

namespace DGate {

class BoardScreen : public SpecialScreen {
public:
	explicit BoardScreen(MainScreen &main) : SpecialScreen(main) {}
	/** 1 = solved */
	int run();

private:
	enum { kSize = 3, kArrows = kSize * kSize, kSteps = 10, kUndoMax = 256 };
	enum Action { kNoAction, kUndo, kReset, kHelp, kExit, kHint, kFirstArrow };

	void addHint();
	void reset();
	/** Turns arrow n and its neighbours; true if all point the right way now. */
	bool turn(int n, bool back = false);
	/** Draws it a step further than where it points. */
	void drawArrow(int n, int step);
	bool isSolved() const;
	void hint();

	int _arrows[kArrows];                // 0 .. 3
	std::vector<int> _places, _start;
	Picture _pictures[4 * kSteps], _under[kArrows];
	std::vector<int> _turned;
	bool _hintThere = false;
	bool _touched = false;               // turned or reset since the last hint
	bool _hinting = false;
	bool _solved = false;
	Region _regions[kArrows];
};

} // namespace DGate

#endif
