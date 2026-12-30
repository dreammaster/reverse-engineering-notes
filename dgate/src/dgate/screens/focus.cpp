#include "dgate/screens/focus.h"

#include <algorithm>

namespace DGate {

enum { kLensPicture = 0x4200, kMapPicture = 0x4201, kLargeMapPicture = 0x4202 };
/** What is seen through the lens. */
enum { kGlassX = 14, kGlassY = 14, kGlassWidth = 38, kGlassHeight = 36, kMapX = 72, kMapY = 44 };
enum { kCornerCount = 8 };
enum : uint32 { kPlaceTable = 0x98C84, kLensCorners = 0x5B830, kHelpText = 0x98EAC };
enum : uint32 { kExitLabel = 0x81BC0, kHelpLabel = 0x81BC5, kUndoLabel = 0x81BCA, kResetLabel = 0x81BCF };

int FocusScreen::run(int place) {
	open();
	Picture picture;
	_places = programNumbers(kPlaceTable, 2 * kPlaces);
	_corners = programNumbers(kLensCorners, 2 * kCornerCount);
	if (!load(kMapPicture, picture) || !load(kLensPicture, _lens) || !load(kLargeMapPicture, _map) || _places.empty() || place < 0 || place >= kPlaces) {
		close();
		return place;
	}
	_screen.applyPersonPalette(picture.palette);
	_screen.draw(picture, 0, 0);
	addButton(34, 184, 52, programText(kExitLabel));
	addButton(263, 184, 52, programText(kHelpLabel));
	addButton(263, 152, 52, programText(kUndoLabel));
	addButton(263, 168, 52, programText(kResetLabel));
	_aimed.push_back(place);
	drawLens(_places[(size_t)(2 * place)] - 35, _places[(size_t)(2 * place + 1)] - 29);
	for (size_t i = 0; i + 1 < _corners.size(); i += 2)
		_region.addCorner(_x + _corners[i], _y + _corners[i + 1]);
	fadeIn();

	int action = kNoAction;
	while (!leaving() && action != kExit) {
		Event e;
		if (!next(e))
			continue;
		action = kNoAction;
		if (e.type == Event::kMove && _moving)
			drawLens(e.x - _grabX, e.y - _grabY);
		else if (e.type == Event::kKey && e.key != kKeyEnter) {
			switch (e.key < 256 ? toupper(e.key) : e.key) {
			case 'E':
			case kKeyEscape:
				action = _moving ? kNoAction : kExit;
				break;
			case 'H':
			case '?':
				action = _moving ? kNoAction : kHelp;
				break;
			case 'U':
				action = kUndo;
				break;
			case 'R':
				action = kReset;
				break;
			default:
				break;
			}
		} else if (e.type == Event::kPress || e.type == Event::kKey) {
			const bool key = e.type == Event::kKey;
			const int x = key ? mouseX() : e.x, y = key ? mouseY() : e.y;
			if (_moving) {
				if (!key || _region.contains(x, y)) {
					drawLens(x - _grabX, y - _grabY);
					putDown(true);
					moveMouse(_x + _grabX, _y + _grabY);
					showPointer(true);
				}
			} else if ((action = buttonAt(x, y)) == kNoAction) {
				if (_region.contains(x, y))
					pickUp(x, y);
				else if (!key)
					moveTo(x, y, true);
			}
		}
		if (action == kNoAction)
			continue;
		if (action != kUndo || _aimed.size() > 1)
			pressButton(action);
		if (action == kHelp)
			showText({18, 39, 281, 161}, {26, 46, 273, 154}, programText(kHelpText), 1, -1, 15);
		else if (action == kReset && _aimed.size() > 1) {
			_aimed.resize(1);
			moveToLast();
		} else if (action == kUndo && _aimed.size() > 1) {
			_aimed.pop_back();
			moveToLast();
		}
		forgetInput();
	}
	close();
	return _aimed.back();
}

int FocusScreen::placeAt(int x, int y) const {
	int best = 0, distance = -1;
	for (int i = 0; i < kPlaces; i++) {
		// a pixel is higher than it is wide
		const int dx = _places[(size_t)(2 * i)] - x, dy = (_places[(size_t)(2 * i + 1)] - y) * 6 / 5, d = dx * dx + dy * dy;
		if (distance < 0 || d < distance) {
			distance = d;
			best = i;
		}
	}
	return best;
}

void FocusScreen::drawLens(int x, int y) {
	if (!_under.empty())
		_screen.draw(_under, 0, 0);
	_x = std::max(0, std::min(x, kMaxX - 66));
	_y = std::max(0, std::min(y, kMaxY - 63));
	// beyond the edge of the map the original shows this part of the screen
	Picture glass = _screen.grab({0, 0, kGlassWidth - 1, kGlassHeight - 1});
	for (int row = 0; row < kGlassHeight; row++) {
		for (int column = 0; column < kGlassWidth; column++) {
			const int mapX = 2 * _x + kMapX + column - _map.x, mapY = 2 * _y + kMapY + row - _map.y;
			if (mapX >= 0 && mapX < _map.width && mapY >= 0 && mapY < _map.height)
				glass.pixels[(size_t)(row * kGlassWidth + column)] = _map.pixels[(size_t)(mapY * _map.width + mapX)];
		}
	}
	_under = _screen.grab({_x, _y, std::min(_x + _lens.width, (int)kWidth) - 1, std::min(_y + _lens.height, (int)kHeight) - 1});
	_screen.draw(glass, _x + kGlassX, _y + kGlassY);
	_screen.drawOver(_lens, _x, _y);
}

void FocusScreen::pickUp(int x, int y) {
	_grabX = x - _x;
	_grabY = y - _y;
	_moving = true;
	showPointer(false);
}

void FocusScreen::putDown(bool remember) {
	const int place = placeAt(_x + _lens.width / 2, _y + _lens.height / 2);
	if (remember && place != _aimed.back()) {
		if (_aimed.size() == 1)
			enableButton(kUndo, true);
		if (_aimed.size() < kUndoMax)
			_aimed.push_back(place);
		else
			_aimed.back() = place;
	}
	drawLens(_places[(size_t)(2 * place)] - _lens.width / 2 - 2, _places[(size_t)(2 * place + 1)] - _lens.height / 2 + 2);
	_region = Region();
	for (size_t i = 0; i + 1 < _corners.size(); i += 2)
		_region.addCorner(_x + _corners[i], _y + _corners[i + 1]);
	_moving = false;
}

void FocusScreen::moveTo(int x, int y, bool remember) {
	if (_moving)
		showPointer(true);
	_x = x - _lens.width / 2;
	_y = y - _lens.height / 2;
	putDown(remember);
}

} // namespace DGate
