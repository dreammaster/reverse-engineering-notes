// The stand-alone player: its only argument is the folder of a game. Everything else is in the namespace Visionnaire; inside
// ScummVM this file is not used.
#include <cstdio>

#include "SdlStub.h" // (SDL has its own main() on Windows)
#include "player.h"

int main(int argc, char **argv) {
	if (argc != 2) {
		std::fprintf(stderr, "Usage: %s <game folder>\n", argv[0]);
		return 1;
	}

	return Visionnaire::runGame(argv[0], argv[1]);
}
