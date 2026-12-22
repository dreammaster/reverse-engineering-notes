/* sdl_yendor1 <gameDir> <fontDir> [saveDir] [scale]
 *
 * Plays Yendorian Tales Book I: SW.EXE's shell and every program it runs (hand ports where they exist, otherwise the mechanical
 * translations in gen/), on the SDL2 backend. <gameDir> is the original game (FILEnn.16, the exes, WORLD.DAT ...), <fontDir> the
 * font files (tools/fon2raw.py), <saveDir> where the party files live (default ./yendor1_save, created from <gameDir>'s CURRGAME and
 * SAVEGAME.A the first time). Keys: arrow keys, Enter, Esc, letters; the mouse works as in the original. */

#include "platform/SdlHost.h"
#include "tools/Png.h"
#include "shared/Runtime.h"
#include "sw/Shell.h"
#include "vid/Fonts.h"
#include "vid/Video.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir(p, 0755)
#endif

using namespace Yendor1;

namespace {

/** YENDOR1_SCRIPT=<file>: input played on the clock of the host (the steps of the yemu scripts that matter: wait <s>, key <hex ascii>, ext <hex scan>,
 *  moveto <x> <y>, click <l|r>, shot <name> = <name>.png of the displayed page, quit). Used to put the playable game beside DOSBox running the same keys. */
class ScriptPlayer {
public:
	ScriptPlayer(Platform::SdlHost &host, Vid::Video &video, const char *file) : _host(host), _video(video), _next(0), _at(0), _mx(320), _my(175) {
		FILE *f = fopen(file, "r");
		char line[256];
		while (f && fgets(line, sizeof(line), f))
			_lines.push_back(line);
		if (f)
			fclose(f);
	}
	/** Returns false when the script wants the run to end. */
	bool step() {
		if (_quit)
			return false;
		const unsigned now = SDL_GetTicks();
		if (_release && now >= _releaseAt) {            // the button of a click goes up after its own 150 ms, whatever the script waits for
			_host.injectMouse(_mx, _my, 0, 0, 0);
			_release = false;
		}
		while (_next < _lines.size() && now >= _at) {
			char cmd[32] = "", a[512] = "", b[512] = "";
			sscanf(_lines[_next].c_str(), "%31s %511s %511s", cmd, a, b);
			_next++;
			if (!strcmp(cmd, "wait")) {
				_at = now + (unsigned)(atof(a) * 1000);
				return true;
			} else if (!strcmp(cmd, "key")) {
				_host.injectKey((int)strtol(a, 0, 16), 0);
			} else if (!strcmp(cmd, "ext")) {
				_host.injectKey(0, (int)strtol(a, 0, 16));
			} else if (!strcmp(cmd, "moveto")) {
				_mx = atoi(a);
				_my = atoi(b);
				_host.injectMouse(_mx, _my, 0, 0, 0);
			} else if (!strcmp(cmd, "click")) {
				const bool right = a[0] == 'r';
				_host.injectMouse(_mx, _my, right ? 0 : 1, right ? 1 : 0, right ? 2 : 1);
				_at = now + 150;
				_releaseAt = now + 150;
				_release = true;
				_releaseRight = right;
				return true;
			} else if (!strcmp(cmd, "shot")) {
				std::vector<Shared::byte> rgb(640 * 350 * 3);
				_video.renderRgb(_video.displayedPage(), &rgb[0]);
				Tools::writePng((std::string(a) + ".png").c_str(), 640, 350, &rgb[0]);
			} else if (!strcmp(cmd, "quit")) {
				_quit = true;
				return false;
			}
		}
		return true;
	}

private:
	Platform::SdlHost &_host;
	Vid::Video &_video;
	std::vector<std::string> _lines;
	size_t _next;
	unsigned _at, _releaseAt = 0;
	int _mx, _my;
	bool _release = false, _releaseRight = false, _quit = false;
};

class SdlSystem : public Shared::System {
public:
	SdlSystem(Platform::SdlHost &host, Vid::Video &video)
		: _host(host), _video(video), _textScreen(false), _textCol(0), _textRow(0), _script(0), _audio(0), _hz(0), _phase(0) {
		// the PC speaker: a square wave of the frequency the program set (silence when none)
		if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
			SDL_AudioSpec want, have;
			SDL_zero(want);
			want.freq = 22050;
			want.format = AUDIO_S8;
			want.channels = 1;
			want.samples = 512;
			want.callback = &SdlSystem::fill;
			want.userdata = this;
			_audio = SDL_OpenAudioDevice(0, 0, &want, &have, 0);
			if (_audio)
				SDL_PauseAudioDevice(_audio, 0);
		}
	}
	~SdlSystem() {
		if (_audio)
			SDL_CloseAudioDevice(_audio);
	}
	void setScript(ScriptPlayer *p) { _script = p; }
	bool pump() {
		if ((_script && !_script->step()) || !_host.pump())
			throw Shared::QuitRequested();
		return true;
	}
	// the DOS text screen SW.EXE's PROG0 writes on before the video driver is started (the saved-game chooser)
	void textOut(int col, int row, const char *s) {
		if (!_textScreen) {
			_video.init(false);
			_textScreen = true;
		}
		_textCol = col;
		_textRow = row;
		for (; *s; s++)
			putChar(*s);
		_host.pageShown(0);
	}
	std::string readLine() {
		std::string line;
		for (;;) {
			pump();
			const int k = _host.pollKey();
			if (k == 0x0D)
				return line;
			if (k == 0) {
				_host.pollKey();                          // an extended key: drop its scan code
			} else if (k == 0x08 && !line.empty()) {
				line.erase(line.size() - 1);
				_textCol--;
				putChar(' ');
				_textCol--;
				_host.pageShown(0);
			} else if (k >= 0x20 && line.size() < 20) {
				line += (char)k;
				putChar((char)k);
				_host.pageShown(0);
			} else {
				idle();
			}
		}
	}
	int pollKey() { return _host.pollKey(); }
	void flushKeys() { _host.flushKeys(); }
	Shared::uint32 ticks() { return (Shared::uint32)((unsigned long long)SDL_GetTicks() * 182 / 10000); }   // 18.2 per second
	void idle() { SDL_Delay(1); }
	void speaker(Shared::uint16 hz) {
		if (_audio)
			SDL_LockAudioDevice(_audio);
		_hz = hz;
		if (_audio)
			SDL_UnlockAudioDevice(_audio);
	}
	Shared::uint16 cpuClass() { return 0x386; }
	int mouseButtons() { return _host.buttons(); }

private:
	void putChar(char ch) {
		Vid::Context &c = _video.ctx;
		c.textCol = (Shared::byte)_textCol++;
		c.textRow = (Shared::byte)_textRow;
		c.textChar = (Shared::byte)ch;
		c.textFg = 7;
		c.textBg = 0;
		_video.call(0x08);
	}

	static void fill(void *self, Uint8 *out, int len) {
		SdlSystem *t = (SdlSystem *)self;
		for (int i = 0; i < len; i++) {
			if (!t->_hz) {
				out[i] = 0;
				t->_phase = 0;
				continue;
			}
			t->_phase += t->_hz;
			if (t->_phase >= 22050)
				t->_phase -= 22050;
			out[i] = (Uint8)(t->_phase < 11025 ? 24 : -24);
		}
	}

	Platform::SdlHost &_host;
	Vid::Video &_video;
	bool _textScreen;
	int _textCol, _textRow;
	ScriptPlayer *_script;
	SDL_AudioDeviceID _audio;
	volatile unsigned _hz;
	unsigned _phase;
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
	SdlSystem system(host, video);
	ScriptPlayer *script = 0;
	if (const char *file = getenv("YENDOR1_SCRIPT")) {
		script = new ScriptPlayer(host, video, file);
		system.setScript(script);
	}
	Shared::Runtime rt(video, system);
	Sw::DefaultLauncher launcher;
	Sw::Config config;
	config.dataDir = game;
	config.workDir = save;
	Sw::Shell shell(rt, launcher, config);
	int code = 0;
	try {
		code = shell.run();
		if (!shell.exitMessage().empty())             // what the original leaves on the DOS screen
			fprintf(stderr, "%s\n", shell.exitMessage().c_str());
	} catch (const Shared::QuitRequested &) {         // the window was closed
	}
	host.close();
	return code;
}
