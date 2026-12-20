// A scripted player of the readable engine: shannara_play GAMEDIR PICDIR SCRIPT
// script lines: move X Y | click X Y | shot FILE.ppm | say (prints the message) | quit
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>

#include "common/files.h"
#include "shannara/game.h"
#include "shannara/interface.h"
#include "shannara/verbs.h"

using namespace Shannara;

namespace Shannara {
void registerObjectHandlers(Game &g);
}

static Common::GameFiles g_files;
static std::map<int, std::unique_ptr<Legend::RgnFile> > g_rgn;
static const Legend::RgnFile *rgnFile(int n) {
	if (!g_rgn.count(n)) {
		char name[32];
		snprintf(name, sizeof name, "SHAN%03d.RGN", n);
		Common::Bytes b;
		std::unique_ptr<Legend::RgnFile> f(new Legend::RgnFile());
		if (!g_files.load(name, b) || !f->load(b))
			f.reset();
		g_rgn[n] = std::move(f);
	}
	return g_rgn[n].get();
}

int main(int argc, char **argv) {
	if (argc < 4) {
		printf("usage: shannara_play GAMEDIR PICDIR SCRIPT\n");
		return 2;
	}
	Common::Bytes strDat, objDat, exeBytes;
	Legend::MessageFile messages;
	ObjectDat names;
	ExeImage exe;
	if (!g_files.setFolder(argv[1]) || !g_files.load("SHANSTR.DAT", strDat) || !messages.load(strDat, true) || !g_files.load("OBJECT.DAT", objDat) || !names.load(objDat) ||
	    !g_files.load("SHANNARA.EXE", exeBytes) || !exe.load(exeBytes)) {
		printf("cannot load the game data\n");
		return 1;
	}
	GameState gs;
	World w(gs);
	Text text(names, w);
	Game game(gs, text, messages, exe);
	registerVerbs(game);
	registerObjectHandlers(game);
	{
		unsigned n = objDat[0] | (objDat[1] << 8);
		std::vector<byte> pool(objDat.begin() + 2, objDat.begin() + 2 + std::min<size_t>(n, objDat.size() - 2));
		game.setNamePool(pool);
	}
	game.rgnProvider = rgnFile;
	game.resetScratch();
	game.setFlag(0x16, 1);
	Common::GameFiles picFiles;
	picFiles.setFolder(argv[2]);
	PictureSource pics(picFiles, &g_files);
	Interface ui(game, pics);
	if (!ui.begin()) {
		printf("cannot start (fonts)\n");
		return 1;
	}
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
			Screen s;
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
		} else if (op == "say") {
			printf("message: %s\n", ui.message().c_str());
		} else if (op == "quit")
			break;
	}
	return 0;
}
