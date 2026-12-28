/*
 * A page of the engine's own that a room has opened (the bank, for one): what it shows. RoomEngine fills it (roompanels.cpp) and the host draws
 * it and reports what was pressed (FrontEnd).
 */
#pragma once

#include <stdint.h>
#include <string>
#include <vector>

struct RoomPanel {
	enum Look { kSmall, kWide, kPlusSign, kMinusSign, kRaise, kLower, kFighter, kRound, kDeath };
	/// The buttons of the death screen.
	enum { kDeathRestore = 1, kDeathLoad, kDeathQuit };
	struct Button {
		int id;
		std::string caption;
		int x, y;
		Look look;                      ///< the small button, the wide one of the menus, a sign to step a number with, an arrow...
		std::string hint;               ///< shown when the mouse rests on it
	};
	/// A part of the page that can be clicked on but has nothing drawn for it.
	struct Area {
		int id;
		int x, y, w, h;
	};
	struct Picture {
		uint32_t art;
		int x, y;
		int sub;                        ///< the sub-picture, for one that moves
		std::string hint;               ///< shown when the mouse rests on it
	};
	uint32_t background = 120044;
	bool ink = false;                   ///< dark lettering, for a page of paper
	std::vector<Picture> pictures;      ///< drawn over the background
	int textX = 320, textWidth = 420;   ///< where the texts are centred, and how wide
	std::string title, motto;
	struct Text {
		int y;                          ///< the first line's base line
		bool heading;
		std::string text;               ///< wrapped by the host; "\n" breaks a line
		int x;                          ///< if not 0, where it goes instead of textX
		bool left;                      ///< x is where it begins, not its middle
		bool right;                     ///< x is where it ends
		bool dim;                       ///< greyed: something past
	};
	std::vector<Text> texts;            ///< centred on the page
	std::string entryLabel;             ///< the field a number is typed into, if it has one
	std::string entry;
	std::vector<Button> buttons;
	std::vector<Area> areas;
	std::string box;                    ///< a message box over the page; while it is up only its buttons can be pressed
	std::vector<Button> boxButtons;
};
