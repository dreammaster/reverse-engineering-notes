/*
 * A page of the engine's own that a room has opened (the bank, for one): what it shows. RoomEngine fills it (roompanels.cpp) and the host draws
 * it and reports what was pressed (FrontEnd).
 */
#pragma once

#include <stdint.h>
#include <string>
#include <vector>

struct RoomPanel {
	enum Look { kSmall, kWide, kPlusSign, kMinusSign };
	struct Button {
		int id;
		std::string caption;
		int x, y;
		Look look;                      ///< the small button, the wide one of the menus, or a sign to step a number with
	};
	struct Picture {
		uint32_t art;
		int x, y;
	};
	uint32_t background = 120044;
	std::vector<Picture> pictures;      ///< drawn over the background
	int textX = 320, textWidth = 420;   ///< where the texts are centred, and how wide
	std::string title, motto;
	struct Text {
		int y;                          ///< the first line's base line
		bool heading;
		std::string text;               ///< wrapped by the host; "\n" breaks a line
	};
	std::vector<Text> texts;            ///< centred on the page
	std::string entryLabel;             ///< the field a number is typed into, if it has one
	std::string entry;
	std::vector<Button> buttons;
};
