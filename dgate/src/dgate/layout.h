/* Where everything is on the screens of the two versions (the numbers are those of the two programs). */
#ifndef DGATE_LAYOUT_H
#define DGATE_LAYOUT_H

#include "dgate/screen.h"

namespace DGate {

struct Layout {
	// Windows, in the order of RegionMap
	enum Window { kWholeWindow, kPictureWindow, kTextWindow, kPartyWindow, kInventoryWindow, kArrowsWindow, kWindowCount };
	/** Buttons at the left, regions of the whole window. */
	enum Button { kCompass = 1, kWaitButton, kOptionsButton, kMapButton, kUndoButton, kGlobalVerbs, kObjectVerbs };

	int width, height;                   // of the screen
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
	int pressedPictures[4];              // + 1 for the map button while the map isn't shown
	int pressedWidth, pressedHeight;     // what is put back afterwards
	int verbsX, verbsY, verbsRight;
	int verbOverlap;                     // verbs are this much closer than their font is high
	int commandBottom, commandCenter2, commandWidth;     // text ends above; twice the center
	int boxMarginX, boxMarginY, boxShift;                // the frame around a text in a window of its own, and how far below the middle it is
	int iconWidth, iconHeight, iconStepX, iconStepY;
	int slotsX, slotsY, slotsRight, slotsBottom;         // slotsX: from the left edge of the window's frame
	int emptySlotPicture, magicPicture, magicPressedPicture;
	Box magicBox;
	int backdropPicture;
	int textFont, menuFont;
	int longTextTop;                     // of the box of a text that is longer than the window, below the window's top
	int textBottom, textLimit;           // a text that is longer goes over the inventory, but not further than this
	Box dialog;                          // of the texts in a window of their own: x1, x2 of the text, y2 = height, y1 = twice the center
	int portraitX, portraitY;            // of the person in a conversation; the windows next to it and below keep the same distances from it and the edges
	int portraitGapX, portraitGapY, answerGapY;
	int buttonHeight, buttonStep;        // of all boxes with buttons
	int buttonTextDrop;                  // of a button's label below the middle
	struct ChoiceBox {
		int minWidth, labelPad, boxPad;  // of the buttons, around a label, around the buttons
		int centerHeight;                // the box is in the middle of this many rows
		int height, titleHeight;         // without the buttons; with a title
		int top, titleTop;               // of the first button
	} choice;
	int listFont, helpFont;
	struct SaveWindow {
		Box window, input, list;
		int titleY;                      // twice, from the top of the screen
		Box buttons[3];                  // ok, cancel, delete
		int rowsY, rows;
		int arrowsX, arrowHeight;        // at the right end of the list, from its top and to its bottom
		int arrowOverlap;                // rows that the buttons there share
	} saves;
	struct OptionsWindow {
		Box window;
		Box buttons[6];                  // music, sound, voice, Haplo's voice, ok, cancel
		Box volume;
		int volumeStep;
		int toggleX, toggleTextX, toggleRight;
		int togglePicture;               // + 1: off
	} options;
	Box scoreWindow;
	int mapX, mapY;                      // middle of the room where the player is
	int mapPalettePicture;
	struct MapSizes {
		int cellX, cellY;                // from the middle of a room to the next
		int halfX, halfY;                // of a room
		int upX, upY, downX, downY, tipX, tipY;      // the triangles for ways up and down: where they are, and their size
		int diagonalX, diagonalY, diagonalLength;    // a connection: where it starts, and how long it is between rooms next to each other
		int startX, endX, startY, endY, lastX, lastY;        // straight ones; last: of the lines next to each other, from -3
		int middleX, middleY;            // a click this near the middle is up or down
		int clickScale;                  // heights of clicks, in tenths: 320 x 200 has pixels that aren't square
	} map;

	static const Layout &svga();
	static const Layout &vga();
};

} // namespace DGate

#endif
