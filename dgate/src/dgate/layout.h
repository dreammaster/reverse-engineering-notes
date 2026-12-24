/* Where everything is on the main screen of the SVGA version. The VGA version will get a table of its own (milestone 9). */
#ifndef DGATE_LAYOUT_H
#define DGATE_LAYOUT_H

#include "dgate/screen.h"

namespace DGate {

struct Layout {
	// Windows, in the order of RegionMap
	enum Window { kWholeWindow, kPictureWindow, kTextWindow, kPartyWindow, kInventoryWindow, kArrowsWindow, kWindowCount };
	/** Buttons at the left, regions of the whole window. */
	enum Button { kCompass = 1, kWaitButton, kOptionsButton, kMapButton, kUndoButton, kGlobalVerbs, kObjectVerbs };

	Box windows[kWindowCount];
	/** The party's window grows with it: up to two people, or more. */
	struct Party {
		int partyRight, inventoryLeft, slots;
		int partyPicture, inventoryPicture;
	} party[2];

	Box pictureFrame, textFrame, textBox, partyFrame, inventoryFrame, arrowsFrame;      // right edge of partyFrame, left of inventoryFrame: see party
	Box arrows[2];                       // up, down
	int arrowPicture;                    // + 1 if there is nothing to scroll
	int arrowPressed[2];
	int compassX, compassY, compassPicture;      // the arrows follow
	Box buttons[4];                      // from kWaitButton on
	int mapButtonPicture;                // + 1 while the map is shown
	int verbsX, verbsY, verbsRight;
	int commandBottom, commandCenter2, commandWidth;     // text ends above; twice the center
	int iconWidth, iconHeight, iconStepX, iconStepY;
	int slotsX, slotsY, slotsRight, slotsBottom;         // slotsX: from the left edge of the window's frame
	int emptySlotPicture, magicPicture, magicPressedPicture;
	Box magicBox;
	int backdropPicture;
	int textFont, menuFont;
	int textBottom, textLimit;           // a text that is longer goes over the inventory, but not further than this
	Box dialog;                          // of the texts in a window of their own: x1, x2 of the text, y2 = height, y1 = twice the center
	int mapX, mapY;                      // middle of the room where the player is
	int mapPalettePicture;

	static const Layout &svga();
};

} // namespace DGate

#endif
