/* sdl_yendor1 <gameDir> <fontDir> [saveDir] [scale]
 *
 * Plays Yendorian Tales Book I: SW.EXE's shell and every program it runs (hand ports where they exist, otherwise the mechanical
 * translations in gen/), on the SDL2 backend. <gameDir> is the original game (FILEnn.16, the exes, WORLD.DAT ...), <fontDir> the
 * font files (tools/fon2raw.py), <saveDir> where the party files live (default ./yendor1_save, created from <gameDir>'s CURRGAME and
 * SAVEGAME.A the first time). Keys: arrow keys, Enter, Esc, letters; the mouse works as in the original. */

#include "platform/SdlHost.h"
#include "shared/Runtime.h"
#include "sw/Shell.h"
#include "vid/Fonts.h"
#include "vid/Video.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir(p, 0755)
#endif

using namespace Yendor1;

namespace {

class SdlSystem : public Shared::System {
public:
	explicit SdlSystem(Platform::SdlHost &host) : _host(host) {}
	bool pump() { return _host.pump(); }
	int pollKey() { return _host.pollKey(); }
	void flushKeys() { _host.flushKeys(); }
	Shared::uint32 ticks() { return (Shared::uint32)((unsigned long long)SDL_GetTicks() * 182 / 10000); }   // 18.2 per second
	void idle() { SDL_Delay(1); }
	void speaker(Shared::uint16) {}
	Shared::uint16 cpuClass() { return 0x386; }
	int mouseButtons() { return _host.buttons(); }

private:
	Platform::SdlHost &_host;
};

bool copyFile(const std::string &from, const std::string &to) {
	FILE *a = fopen(from.c_str(), "rb");
	if (!a)
		return false;
	FILE *b = fopen(to.c_str(), "wb");
	if (!b) {
		fclose(a);
		return false;
	}
	char buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), a)) > 0)
		fwrite(buf, 1, n, b);
	fclose(a);
	fclose(b);
	return true;
}

bool exists(const std::string &path) {
	FILE *f = fopen(path.c_str(), "rb");
	if (f)
		fclose(f);
	return f != 0;
}

// the party files of a new game: CURRGAME\ and SAVEGAME.A\ copied from the original game directory
bool prepareSaveDir(const std::string &game, const std::string &save) {
	MKDIR(save.c_str());
	MKDIR((save + "/CURRGAME").c_str());
	MKDIR((save + "/SAVEGAME.A").c_str());
	static const char *files[] = {"PARTY.DAT", "NPC.DAT", "AREA.DAT", "BATPIC.DAT"};
	for (int i = 0; i < 4; i++)
		if (!exists(save + "/CURRGAME/" + files[i]) && !copyFile(game + "/CURRGAME/" + files[i], save + "/CURRGAME/" + files[i]))
			return false;
	for (int i = 0; i < 3; i++)
		if (!exists(save + "/SAVEGAME.A/" + files[i]) && !copyFile(game + "/SAVEGAME.A/" + files[i], save + "/SAVEGAME.A/" + files[i]))
			return false;
	return true;
}

} // namespace

int main(int argc, char **argv) {
	if (argc < 3) {
		fprintf(stderr, "usage: %s <gameDir> <fontDir> [saveDir] [scale]\n", argv[0]);
		return 2;
	}
	const std::string game = argv[1];
	const std::string save = argc > 3 ? argv[3] : "yendor1_save";
	const int scale = argc > 4 ? atoi(argv[4]) : 2;
	if (!prepareSaveDir(game, save)) {
		fprintf(stderr, "cannot set up the save directory %s from %s\n", save.c_str(), game.c_str());
		return 1;
	}

	Vid::Fonts fonts;
	if (!fonts.load(argv[2]))
		fprintf(stderr, "warning: fonts not found in %s\n", argv[2]);
	Vid::Video video;
	fonts.attach(video);

	Platform::SdlHost host;
	if (!host.open(video, scale, "Yendorian Tales - Book I")) {
		fprintf(stderr, "cannot open the window\n");
		return 1;
	}
	SdlSystem system(host);
	Shared::Runtime rt(video, system);
	Sw::DefaultLauncher launcher;
	Sw::Config config;
	config.dataDir = game;
	config.workDir = save;
	Sw::Shell shell(rt, launcher, config);
	const int code = shell.run();
	host.close();
	return code;
}
