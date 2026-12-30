/* The clock in the merchant's house: its hands are turned to a sequence of signs (original: 0x55A73 - 0x56762). */
#ifndef DGATE_SCREENS_CLOCK_H
#define DGATE_SCREENS_CLOCK_H

#include "dgate/region.h"
#include "dgate/screens/special.h"

namespace DGate {

class ClockScreen : public SpecialScreen {
public:
	explicit ClockScreen(MainScreen &main) : SpecialScreen(main, true) {}
	/** 1 = solved */
	int run();

private:
	enum { kSigns = 5, kSteps = 10, kPositions = kSigns * kSteps, kTurns = 4 };
	enum Way { kAtOnce, kClockwise, kCounterclockwise };
	enum Action { kNoAction, kExit, kHelp, kUndo, kReset, kFirstSign };

	int keyAction(int key) const;
	/** False if they are there already. */
	bool turnTo(int sign, Way way);
	void drawHands(int position);
	void reset();
	void otherWay() { _way = _way == kClockwise ? kCounterclockwise : kClockwise; }

	std::vector<Region> _signs;
	std::vector<int> _solution, _turns;  // signs
	int _sign = -1;
	Way _way = kClockwise;
	bool _right = true;
	Picture _hands[2][kPositions], _under;
};

} // namespace DGate

#endif
