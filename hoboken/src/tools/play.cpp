// Plays the game from a script, writing what the screen shows:
//
//     hoboken_play <game folder> <output folder>       (the script on stdin)
//         click X Y
//         key CODE
//         shot NAME          writes the screen to <output folder>/NAME.ppm
// The game ends at the end of the script.
#include <cstdio>
#include <cstring>

#include "hoboken/platform.h"

class Script : public Hoboken::Platform {
public:
	std::string folder;
	Legend::Surface shown;
	void present(const Legend::Surface &screen) override { shown = screen; }
	Hoboken::Event wait() override {
		Hoboken::Event e;
		char line[256];
		while (fgets(line, sizeof(line), stdin)) {
			char command[16] = "", name[128] = "";
			int a = 0, b = 0;
			sscanf(line, "%15s", command);
			if (!strcmp(command, "shot")) {
				sscanf(line, "%*s %127s", name);
				shown.savePpm(folder + "/" + name + ".ppm");
			} else if (!strcmp(command, "click") && sscanf(line, "%*s %d %d", &a, &b) == 2) {
				e.type = Hoboken::Event::kClick;
				e.x = a;
				e.y = b;
				return e;
			} else if (!strcmp(command, "key") && sscanf(line, "%*s %d", &a) == 1) {
				e.type = Hoboken::Event::kKey;
				e.key = a;
				return e;
			}
		}
		return e;
	}
};

int main(int argc, char **argv) {
	Common::GameFiles files;
	if (argc != 3 || !files.setFolder(argv[1]))
		return 1;
	Script script;
	script.folder = argv[2];
	files.setSaveFolder(argv[2]);
	if (!Hoboken::play(files, script)) {
		fprintf(stderr, "the game's files could not be read\n");
		return 1;
	}
	return 0;
}
