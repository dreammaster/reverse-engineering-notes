/* The dragon ship flies to another realm: a picture and a film (original: 0x5034E). */
#ifndef DGATE_SCREENS_FLIGHT_H
#define DGATE_SCREENS_FLIGHT_H

#include "dgate/screens/special.h"

namespace DGate {

class FlightScreen : public SpecialScreen {
public:
	explicit FlightScreen(MainScreen &main) : SpecialScreen(main) {}
	/** 1 Arianus, 2 Pryan, 3 Abarrach, 4 Chelestra, 5 the Nexus */
	void run(int realm);
};

} // namespace DGate

#endif
