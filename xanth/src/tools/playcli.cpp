// xanth_play <game folder> <out.ppm> "<script>": plays a new game headless with scripted clicks and writes the final screen (with the mouse pointer) as a PPM.
// Script: actions separated by ';' - "c X Y" (click at X, Y on the 320x200 screen), "m X Y" (move the pointer), "a N" (let N animation frames of 100 ms pass),
// "q X Y" (queue a click for the next time the game waits, e.g. a choice in a menu), "t CONV PIC STEPS" (play conversation CONV over picture PIC pressing Enter, and write the screen when STEPS waits have been answered).
// The same click script, as a HOST_MOUSE timeline, drives the oracle (see tools/compare_play.py).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "common/files.h"
#include "xanth/display.h"
#include "xanth/interface.h"

// XANTH_WAV=<file.wav>: the music is on and the audio of the time the scenes take (virtual time) is written as a 16-bit mono WAV when the program ends.
static std::vector<int16_t> g_audio;
static const char *g_wav = NULL;
static void writeWav() {
	FILE *f = fopen(g_wav, "wb");
	if (!f)
		return;
	unsigned bytes = (unsigned)g_audio.size() * 2, rate = 44100, brate = rate * 2, riff = 36 + bytes;
	unsigned char h[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 16, 0, 'd', 'a', 't', 'a', 0, 0, 0, 0};
	memcpy(h + 4, &riff, 4);
	memcpy(h + 24, &rate, 4);
	memcpy(h + 28, &brate, 4);
	memcpy(h + 40, &bytes, 4);
	fwrite(h, 1, 44, f);
	if (!g_audio.empty())
		fwrite(&g_audio[0], 2, g_audio.size(), f);
	fclose(f);
}

struct Stepper : Xanth::InputSource {
	int budget;
	std::vector<Xanth::InputEvent> queue;      // clicks queued by "q X Y": what the next waits of the game get
	std::string out;
	Xanth::Display *display;
	std::vector<std::string> *actions;         // the script: what the game waits for (a "- MORE -", say) takes the next clicks and moves from here
	size_t next;
	bool timed;                                // "kt": the waits with a time limit just let that time pass (no key answers them) until `captureAt` ms have gone
	unsigned virt, captureAt;
	Stepper() : budget(-1), display(NULL), actions(NULL), next(0), timed(false), virt(0), captureAt(0) {}
	virtual Xanth::InputEvent wait(unsigned ms) {
		if (!timed)
			return wait();
		virt += ms;
		if (virt >= captureAt) {
			Legend::Surface shown;
			display->render(shown);
			shown.savePpm(out);
			exit(0);
		}
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Timeout;
		return e;
	}
	virtual Xanth::InputEvent wait() {
		if (!queue.empty()) {
			Xanth::InputEvent e = queue.front();
			queue.erase(queue.begin());
			return e;
		}
		while (actions && next < actions->size()) {
			std::stringstream a((*actions)[next]);
			std::string op;
			int x = 0, y = 0;
			a >> op >> x >> y;
			if (op != "c" && op != "m")
				break;
			next++;
			Xanth::InputEvent e;
			e.type = op == "c" ? Xanth::InputEvent::Click : Xanth::InputEvent::Move;
			e.x = x;
			e.y = y;
			return e;
		}
		if (budget < 0 && getenv("XANTH_PLAY_FREEZE")) {          // the script is over and the game waits for something (a conversation, "- MORE -"): this is the screen to compare
			Legend::Surface shown;
			display->render(shown);
			shown.savePpm(out);
			exit(0);
		}
		if (budget < 0) {
			Xanth::InputEvent e;
			e.type = Xanth::InputEvent::Quit;
			return e;
		}
		if (budget == 0) {
			Legend::Surface shown;
			display->render(shown);
			shown.savePpm(out);
			exit(0);
		}
		budget--;
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Key;
		e.key = 0x0D;
		return e;
	}
};

int main(int argc, char **argv) {
	if (argc < 4) {
		printf("usage: xanth_play <game folder> <out.ppm> \"c X Y;m X Y;a N\"\n");
		return 2;
	}
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!gf.setFolder(argv[1]) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("cannot read the game files in %s\n", argv[1]);
		return 1;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("cannot load the interface pictures and fonts\n");
		return 1;
	}
	Xanth::Game game(display, messages, names);
	display.attach(&game);
	game.newGame();
	if (getenv("XANTH_WAV")) {
		g_wav = getenv("XANTH_WAV");
		display.enableMusic(true);
		display.captureAudio(&g_audio);
		atexit(writeWav);
	}
	if (getenv("XANTH_SEED"))
		game.setSeed((unsigned)atol(getenv("XANTH_SEED")));
	Xanth::Interface ui(game, display);
	Stepper stepper;
	stepper.display = &display;
	stepper.out = argv[2];
	display.setInput(&stepper);
	ui.setSaveFiles(&gf);
	ui.start();
	std::stringstream script(argv[3]);
	std::string action;
	std::vector<std::string> actions;
	while (std::getline(script, action, ';'))
		actions.push_back(action);
	stepper.actions = &actions;
	while (stepper.next < actions.size()) {
		std::stringstream a(actions[stepper.next++]);
		std::string op;
		int x = 0, y = 0;
		a >> op >> x >> y;
		if (op == "f") {                       // "f N SEED": N random clicks (a robustness test: the game must neither crash nor hang)
			unsigned seed = (unsigned)y ? (unsigned)y : 1u;
			for (int k = 0; k < x; k++) {
				seed = seed * 1103515245u + 12345u;
				int cx = (int)((seed >> 8) % 320u);
				seed = seed * 1103515245u + 12345u;
				int cy = (int)((seed >> 8) % 200u);
				if (k % 3 == 0) {                           // a verb, then a point of the room picture or the inventory
					ui.click(20, 4 + 10 * (int)((seed >> 12) % 7u));
					cx = 51 + (int)((seed >> 4) % 264u);
					cy = (seed >> 3) % 5u == 0 ? 152 + (int)((seed >> 9) % 44u) : 4 + (int)((seed >> 9) % 122u);
				} else if (k % 7 == 3) {                    // the compass
					cx = 8 + (int)((seed >> 5) % 36u);
					cy = 132 + (int)((seed >> 9) % 34u);
				}
				ui.click(cx, cy);
				if (ui.quitRequested())
					break;
			}
		} else if (op == "q") {
			Xanth::InputEvent e;
			e.type = Xanth::InputEvent::Click;
			e.x = x;
			e.y = y;
			stepper.queue.push_back(e);
		} else if (op == "k") {                // "k SCENE STEPS": cutscene SCENE; the screen after STEPS waits (frames and texts) is written
			stepper.budget = y;
			game.showCutscene(x);
		} else if (op == "kt") {               // "kt SCENE MS": cutscene SCENE with its time passing by itself; the screen after MS milliseconds is written
			stepper.timed = true;
			stepper.captureAt = (unsigned)y;
			game.showCutscene(x);
		} else if (op == "kc") {               // "kc STEP MS": the credits after the intro (STEP 50) or of the ending (STEP 140), the screen after MS milliseconds
			stepper.timed = true;
			stepper.captureAt = (unsigned)y;
			const intptr_t none[5] = {0, 0, 0, 0, 0};
			display.other(x >= 100 ? "sub_31257" : "sub_3124D", none, 5);
		} else if (op == "hp") {               // "hp N": help page N (message N of the second block) with its time passing; the screen after y ms is written
			stepper.timed = true;
			stepper.captureAt = (unsigned)y;
			display.helpPage(game.messages.string(0xF0010000u | (unsigned)x));
		} else if (op == "key") {              // "key N": the key code N (decimal, F-keys are 315..320) goes to the interface
			ui.key(x);
		} else if (op == "go") {               // "go": the game-over dialog, the screen when it waits for the first time
			stepper.budget = 0;
			game.sub_1EDBC();
		} else if (op == "hm") {               // "hm": the Help menu, the screen when it waits for the first time
			stepper.budget = 0;
			ui.help();
		} else if (op == "tut") {              // "tut N MS": tutorial N (XANTH_0N.HLP) with its time passing; the screen after MS ms is written
			stepper.timed = true;
			stepper.captureAt = (unsigned)y;
			char name[16];
			snprintf(name, sizeof(name), "XANTH_%02d.HLP", x);
			ui.tutorial(name);
		} else if (op == "t") {
			int steps = 0;
			a >> steps;
			stepper.budget = steps;
			game.show_compendium(x, y);
		} else if (op == "c")
			ui.click(x, y);
		else if (op == "m")
			ui.move(x, y);
		else if (op == "a")
			for (int i = 0; i < x; i++)
				display.advance(100);
	}
	Legend::Surface shown;
	display.render(shown);
	return shown.savePpm(argv[2]) ? 0 : 1;
}
