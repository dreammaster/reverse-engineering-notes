/* The map of a realm with the places where the dragon ship can land. It is also shown when something new is found on it
 * (original: 0x5C35B - 0x5D13A). */
#ifndef DGATE_SCREENS_LANDING_H
#define DGATE_SCREENS_LANDING_H

#include "dgate/region.h"
#include "dgate/screens/special.h"

namespace DGate {

class LandingScreen : public SpecialScreen {
public:
	enum Realm { kArianus = 1, kPryan, kAbarrach, kChelestra };
	enum How { kChoose = 1, kPlaceFound = 2, kArrival = 3, kStory = 4 };

	explicit LandingScreen(MainScreen &main) : SpecialScreen(main, true) {}
	/** place: number of the place that is found, or what happens in the story. Returns the chosen landing; -1 = none. */
	int run(int realm, int how, int place);

private:
	/** Something on the map that can be chosen, once it is known. */
	struct Landing {
		int realm, region, known;    // known: which of mapPlacesShown
		int room;
		uint32 name, secondName;
		int x, y, smallX, smallY;     // of the name; small: in the VGA version
	};
	struct Flight {
		int from, to, picture, count;
	};
	static const Landing kLandings[];
	static const Flight kFlights[];

	void drawMap(int how, int place);
	int choose();
	/** The name of the landing under the pointer. */
	void point(int x, int y);
	void showName(const Landing *landing);
	void fly();
	void arrive();
	void showFound(int place);
	void tellStory(int place);

	/** On the map, with what is transparent in it. */
	void drawPart(int picture);
	void play(int picture, int count);
	void wait(int ms) { waitUntil(time() + (uint32)ms); }

	int _realm = 0;
	RegionMap _regions;
	const Landing *_pointed = nullptr;
	Picture _underName;
};

} // namespace DGate

#endif
