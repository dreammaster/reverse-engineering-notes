#include "dgate/screens/landing.h"

#include <algorithm>

namespace DGate {

enum { kMapPictures = 0x4B00 };
enum : uint32 { kCastleName = 0xF02F0006, kSmugglersText = 0xF02F0007, kEmpty = 0x87128, kArrivalTexts = 0x99154 };

const LandingScreen::Landing LandingScreen::kLandings[] = {
	{kArianus, 1, 0, Obj::DrevlinLanding, 0x81BD9, 0, 404, 324, 202, 135},
	{kArianus, 2, 1, Obj::CastleLanding, kCastleName, 0, 122, 117, 61, 49},
	{kPryan, 1, 3, Obj::ElfLanding, 0x81BE1, 0, 370, 12, 185, 5},
	{kPryan, 2, 4, Obj::CitadelLanding, 0x81BEB, 0, 132, 244, 66, 102},
	{kAbarrach, 1, 5, Obj::CityLanding, 0x81BF3, 0, 46, 187, 23, 78},
	{kAbarrach, 2, 6, Obj::PalaceLanding, 0x81C03, 0x81BFC, 544, 182, 268, 76},
	{kAbarrach, 3, 7, Obj::CaveLanding, 0x81C0C, 0, 330, 213, 165, 89}
};

const LandingScreen::Flight LandingScreen::kFlights[] = {
	{Obj::CastleLanding, Obj::DrevlinLanding, 0x4C23, 70},
	{Obj::DrevlinLanding, Obj::CastleLanding, 0x4C00, 35},
	{Obj::CitadelLanding, Obj::ElfLanding, 0x4C69, 49},
	{Obj::ElfLanding, Obj::CitadelLanding, 0x4C9A, 72},
	{Obj::CaveLanding, Obj::CityLanding, 0x4D00, 59},
	{Obj::CaveLanding, Obj::PalaceLanding, 0x4CE2, 21},
	{Obj::CityLanding, Obj::CaveLanding, 0x4E00, 40},
	{Obj::CityLanding, Obj::PalaceLanding, 0x4E28, 53},
	{Obj::PalaceLanding, Obj::CaveLanding, 0x4D7B, 44},
	{Obj::PalaceLanding, Obj::CityLanding, 0x4D3B, 64}
};

int LandingScreen::run(int realm, int how, int place) {
	open();
	_realm = realm;
	uint8 *known = vars().mapPlacesShown;
	if (how == kArrival) {
		if (realm == kArianus)
			known[0] = 1;
		else if (realm == kPryan)
			known[3] = known[4] = 1;
		else if (realm == kAbarrach)
			known[5] = 1;
	}
	if (how != kChoose)
		showPointer(false);
	drawMap(how, place);
	if (how == kPlaceFound)
		known[place] = 1;
	fadeIn();
	int chosen = -1;
	switch (how) {
	case kChoose:
		chosen = choose();
		break;
	case kPlaceFound:
		showFound(place);
		break;
	case kArrival:
		arrive();
		break;
	case kStory:
		tellStory(place);
		break;
	default:
		break;
	}
	if (how != kChoose)
		showPointer(true);
	if (how != kChoose && !(how == kStory && place == 2))
		waitForInput();
	close();
	return chosen;
}

void LandingScreen::drawMap(int how, int place) {
	Picture picture;
	if (!load(kMapPictures + _realm - 1, picture))
		return;
	_screen.applyPersonPalette(picture.palette);
	_screen.draw(picture, 0, 0);
	const uint8 *known = vars().mapPlacesShown;
	if (how == kChoose) {
		const Box whole = {0, 0, _screen.width() - 1, _screen.height() - 1};
		_regions.addWindow(0, whole);
		_regions.setSmall(_main._layout.width == kWidth);
		_main.loadRegions(kMapPictures + _realm - 1, 0, _regions);
		for (const Landing &l : kLandings) {
			if (l.realm == _realm && !known[l.known])
				_regions.disableRegion(0, l.region);
		}
	}
	if (how == kArrival) {
		static const int kFirstOfArrival[] = {0, 0x4B33, 0x4B55, 0x4B7D};
		if (_realm <= kAbarrach)
			drawPart(kFirstOfArrival[_realm]);
		return;
	}
	if (_realm == kArianus) {
		if (known[1])
			drawPart(0x4B04);
		if (known[2])
			drawPart(0x4B05);
	} else if (_realm == kAbarrach) {
		if (known[7])
			drawPart(0x4B06);
		if (known[6])
			drawPart(0x4B07);
	}
	switch (vars().shipPlace) {
	case Obj::DrevlinLanding:
		drawPart(0x4B08);
		break;
	case Obj::CastleLanding:
		drawPart(0x4B09);
		break;
	case Obj::CitadelLanding:
		drawPart(0x4B0B);
		break;
	case Obj::ElfLanding:
		drawPart(0x4B0C);
		break;
	case Obj::CityLanding:
		drawPart(0x4B0D);
		break;
	case Obj::CaveLanding:
		drawPart(0x4B0E);
		break;
	case Obj::PalaceLanding:
		drawPart(0x4B0F);
		break;
	default:
		break;
	}
	if (how == kStory && _realm == kArianus && (place == 0 || place == 2))
		drawPart(place ? 0x4B10 : 0x4B0A);
}

int LandingScreen::choose() {
	while (!leaving()) {
		Event e;
		if (!next(e))
			continue;
		if (e.type == Event::kKey && e.key == kKeyEscape)
			return -1;
		const bool done = e.type == Event::kPress || (e.type == Event::kKey && e.key == kKeyEnter);
		if (!done && e.type != Event::kMove)
			continue;
		point(mouseX(), mouseY());
		if (!done)
			continue;
		if (!_pointed)
			return -1;
		showPointer(false);
		fly();
		showPointer(true);
		waitForInput();
		return _pointed->room;
	}
	return -1;
}

void LandingScreen::point(int x, int y) {
	const RegionMap::Hit hit = _regions.find(x, y);
	const Landing *now = nullptr;
	for (const Landing &l : kLandings) {
		if (hit.window == 0 && l.realm == _realm && l.region == hit.region)
			now = &l;
	}
	if (now != _pointed)
		showName(now);
	_pointed = now;
}

void LandingScreen::showName(const Landing *landing) {
	if (!_underName.empty())
		_screen.draw(_underName, 0, 0);
	_underName.clear();
	if (!landing)
		return;
	const bool small = _main._layout.width == kWidth;
	const int x = small ? landing->smallX : landing->x, y = small ? landing->smallY : landing->y;
	const Legend::Font &f = font(1);
	const std::string first = landing->name >= 0xF0000000 ? texts().message(landing->name) : programText(landing->name);
	const std::string second = landing->secondName ? programText(landing->secondName) : "";
	const int width = std::max(Screen::textWidth(f, first, true), Screen::textWidth(f, second, true)) + 2, height = f.lineHeight();
	_underName = _screen.grab({x, y, x + width, y + height * (landing->secondName ? 3 : 2)});
	_screen.drawText(f, x, y, first, Screen::kLight, 0);
	if (!second.empty())
		_screen.drawText(f, x, y + height, second, Screen::kLight, 0);
}

void LandingScreen::fly() {
	for (const Flight &f : kFlights) {
		if (f.from == vars().shipPlace && f.to == _pointed->room)
			play(f.picture, f.count);
	}
}

void LandingScreen::arrive() {
	static const Flight kArrivals[] = {{0, 0, 0, 0}, {0, 0, 0x4B34, 33}, {0, 0, 0x4B56, 39}, {0, 0, 0x4B7E, 27}};
	const std::vector<int> numbers = programNumbers(kArrivalTexts + 8 * (uint32)(_realm - 1), 2);
	for (int n : numbers) {
		const uint32 number = (uint32)n;
		if (number >= 0xF0000000)
			_main.showMapText(texts().message(number));
	}
	if (_realm <= kAbarrach)
		play(kArrivals[_realm].picture, kArrivals[_realm].count);
}

void LandingScreen::showFound(int place) {
	wait(1000);
	if (place == 1) {
		play(0x4B11, 10);
		drawPart(0x4B04);
	} else if (place == 6) {
		play(0x4B2C, 7);
		drawPart(0x4B07);
	}
}

void LandingScreen::tellStory(int place) {
	uint8 *known = vars().mapPlacesShown;
	wait(1000);
	if (place == 0)
		play(0x4DD1, 37);
	else if (place == 2) {
		known[2] = 1;
		play(0x4B1B, 10);
		drawPart(0x4B05);
		wait(1000);
		_main.showMapText(texts().message(kSmugglersText));
		_main.showMapText(texts().message(kSmugglersText + 1));
		play(0x4DA7, 42);
		_main.speak(1240);
		_main.showMapText(texts().message(kSmugglersText + 2));
		_main.speak(1241);
		_main.showMapText(texts().message(kSmugglersText + 3));
	} else if (place == 7) {
		known[7] = 1;
		play(0x4B25, 7);
		drawPart(0x4B06);
		wait(1000);
		play(0x4D7B, 44);
	}
}

void LandingScreen::drawPart(int number) {
	Picture picture;
	if (load(number, picture, 1))
		_screen.draw(picture, 0, 0);
}

void LandingScreen::play(int first, int count) {
	std::vector<Picture> frames((size_t)count);
	for (int i = 0; i < count; i++)
		load(first + i, frames[(size_t)i], 1);
	for (int i = 0; i < count && !leaving(); i++) {
		_screen.draw(frames[(size_t)i], 0, 0);
		wait(delay(frames[(size_t)i]));
	}
}

} // namespace DGate
