// The combat screen. The translated combat code draws it itself (pictures of SHAN005.PIC at positions it computes, HP bars as rectangles); CombatView puts those calls on a Screen.
#ifndef SHANNARA_COMBATVIEW_H
#define SHANNARA_COMBATVIEW_H

#include "shannara/game.h"
#include "shannara/interface.h"
#include "shannara/screen.h"

namespace Shannara {

class CombatView : public Game::CombatHost {
public:
	CombatView(Screen &screen, PictureSource &pics);
	virtual void picture(uint32_t id, int x, int y);
	virtual void rect(int x1, int y1, int x2, int y2, int color, bool fill);

private:
	Screen &_screen;
	PictureSource &_pics;
};

} // namespace Shannara

#endif
