// Draws the game's screen, for host/test_screen.py to compare with the original.
//
//     hoboken_screen <game folder> <out>       (the screen's state on stdin)
//         pictures N ...      the room's layers
//         exits MASK
//         command NAME        one line of the command list
//         text TEXT           the text window
//     writes 64,000 bytes of palette indices and the 768 byte palette
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "hoboken/screen.h"

int main(int argc, char **argv) {
	Common::GameFiles files;
	if (argc != 3 || !files.setFolder(argv[1]))
		return 1;
	Hoboken::Screen screen(files);
	if (!screen.load())
		return 1;
	Hoboken::ScreenState state;
	char line[4096];
	while (fgets(line, sizeof(line), stdin)) {
		line[strcspn(line, "\r\n")] = 0;
		char *rest = strchr(line, ' ');
		if (!rest)
			continue;
		*rest++ = 0;
		if (!strcmp(line, "pictures")) {
			for (char *n = strtok(rest, " "); n; n = strtok(nullptr, " "))
				state.pictures.push_back((uint16)atoi(n));
		} else if (!strcmp(line, "exits")) {
			state.exits = (uint16)atoi(rest);
		} else if (!strcmp(line, "command")) {
			state.commands.push_back(rest);
		} else if (!strcmp(line, "text")) {
			state.text += rest;
		}
	}
	Legend::Surface surface;
	screen.draw(surface, state);
	FILE *out = fopen(argv[2], "wb");
	if (!out)
		return 1;
	fwrite(surface.pixels(), 1, 320 * 200, out);
	fwrite(surface.palette, 1, 768, out);
	return fclose(out) ? 1 : 0;
}
