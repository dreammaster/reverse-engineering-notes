// A scripted player of the readable engine: shannara_play GAMEDIR PICDIR SCRIPT
// script lines: move X Y | click X Y | shot FILE.ppm | say (prints the message) | quit
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>

#include "frontend/session.h"

GameSession *GameSession::_self = NULL;

int main(int argc, char **argv) {
	if (argc < 4) {
		printf("usage: shannara_play GAMEDIR PICDIR SCRIPT\n");
		return 2;
	}
	GameSession session;
	if (!session.open(argv[1], argv[2])) {
		printf("cannot start (data files or fonts)\n");
		return 1;
	}
	Shannara::Interface &ui = session.ui();
	std::ifstream sf(argv[3]);
	std::string line;
	while (std::getline(sf, line)) {
		std::istringstream is(line);
		std::string op;
		is >> op;
		if (op == "move") {
			int x, y;
			is >> x >> y;
			ui.pointerMoved(x, y);
		} else if (op == "click") {
			int x, y;
			is >> x >> y;
			ui.pointerMoved(x, y);
			ui.pointerClicked(x, y);
		} else if (op == "shot") {
			std::string file;
			is >> file;
			Shannara::Screen s;
			if (!ui.render(s)) {
				printf("render failed\n");
				return 1;
			}
			std::vector<unsigned char> rgb(640 * 480 * 3);
			s.surface().toRgb(&rgb[0]);
			FILE *f = fopen(file.c_str(), "wb");
			fprintf(f, "P6\n640 480\n255\n");
			fwrite(&rgb[0], 1, rgb.size(), f);
			fclose(f);
		} else if (op == "room") {
			int r;
			is >> r;
			ui.gotoRoom(r);
		} else if (op == "info") {
			printf("room %d exits %X picture %X\n", ui.room(), ui.exits(), 0);
		} else if (op == "say") {
			printf("message: %s\n", ui.message().c_str());
		} else if (op == "quit")
			break;
	}
	return 0;
}
