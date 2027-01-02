#include "dgate/screens/flight.h"

#include <cstring>

namespace DGate {

enum { kFirstPicture = 0x4500, kRealms = 5, kFrameTime = 57, kSoundFrame = 18, kSound = 2578 };
enum : uint32 { kFilmNames = 0x4FC69, kData = 0x80000 };

void FlightScreen::run(int realm) {
	const std::vector<int> names = programNumbers(kFilmNames, kRealms);
	Picture picture;
	if (realm < 1 || realm > (int)names.size())
		return;
	open(false);
	showPointer(false);
	if (load(kFirstPicture + realm - 1, picture)) {
		memcpy(_screen.palette(), picture.palette, 768);
		_screen.draw(picture, 0, 0);
		fadeIn();
	}
	waitUntil(time() + 1000);
	const bool interrupted = !playFilm(programText(kData + (uint32)names[(size_t)realm - 1]), kFrameTime, kSoundFrame, kSound);
	forgetInput();
	waitUntil(time() + (interrupted ? 600 : 1200));
	showPointer(true);
	close();
}

} // namespace DGate
