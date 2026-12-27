/*
 * A page of the engine's own that a room has opened (the bank, for one): what it shows. RoomEngine fills it (roompanels.cpp) and the host draws
 * it and reports what was pressed (FrontEnd).
 */
#pragma once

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
	std::string title, motto;
	std::vector<std::string> lines;     ///< an empty one leaves a gap
	std::string entryLabel;             ///< the field a number is typed into, if it has one
	std::string entry;
	std::vector<Button> buttons;
};
