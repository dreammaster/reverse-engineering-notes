// A scripted player of the readable engine: shannara_play GAMEDIR PICDIR SCRIPT
// script lines: move X Y | click X Y | shot FILE.ppm | say (prints the message) | quit
#include <iomanip>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>

#include "shannara/combatview.h"
#include "frontend/session.h"

GameSession *GameSession::_self = NULL;

// the sounds the game asks for are printed
struct PrintSound : Shannara::Game::SoundHost {
	void playSound(int id, int loops) override { printf("sound %d loops %d\n", id, loops); }
	void stopSound(int id) override { printf("stop sound %d\n", id); }
	bool soundPlaying(int) override { return false; }
	void setSoundVolume(int, int) override {}
	void playVoice(int id) override { printf("voice %d\n", id); }
};

namespace {
/** The fight's screen; SHANNARA_FIGHT_SHOT=file.ppm saves it the first time the fight waits for a key, SHANNARA_FIGHT_SHOT2 after 6 keys. */
struct ShotView : public Shannara::CombatView {
	ShotView(Shannara::Screen &s, Shannara::PictureSource &p, Shannara::Game &g) : CombatView(s, p), screen(s), game(g), done(false), done2(false) {}
	virtual void pump() {
		const char *file = getenv("SHANNARA_FIGHT_SHOT");
		if (!done && file && game._eventCalls)
			done = true;
		else if (!done2 && getenv("SHANNARA_FIGHT_SHOT2") && game._eventCalls > 6) {
			done2 = true;
			file = getenv("SHANNARA_FIGHT_SHOT2");
		} else
			return;
		std::vector<unsigned char> rgb(640 * 480 * 3);
		screen.surface().toRgb(&rgb[0]);
		if (FILE *f = fopen(file, "wb")) {
			fprintf(f, "P6\n640 480\n255\n");
			fwrite(&rgb[0], 1, rgb.size(), f);
			fclose(f);
		}
		if (FILE *f = fopen((std::string(file) + ".idx").c_str(), "wb")) {      // the palette indices, to compare with the original's frames
			fwrite(screen.surface().pixels(), 1, 640 * 480, f);
			fclose(f);
		}
	}
	Shannara::Screen &screen;
	Shannara::Game &game;
	bool done, done2;
};
}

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
	PrintSound printSound;
	session.game().sound = &printSound;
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
		} else if (op == "blocks") {      // blocks ID: the text of message index ID in every block (to find a dialog string's block)
			unsigned id;
			is >> std::hex >> id;
			for (int b = 0; b < 40; b++) {
				std::string t = session.messages().string((size_t)b, id);
				if (!t.empty())
					printf("block %d: %.60s\n", b, t.c_str());
			}
		} else if (op == "find") {        // find TEXT: every message containing TEXT (block, index)
			std::string needle;
			std::getline(is >> std::ws, needle);
			for (size_t b = 0; b < 40; b++)
				for (size_t i = 0; i < session.messages().stringCount(b); i++)
					if (session.messages().string(b, i).find(needle) != std::string::npos)
						printf("found: block %d index %X (%d)\n", (int)b, (unsigned)i, (int)i);
		} else if (op == "dtable") {
			unsigned id;
			is >> id;
			for (unsigned k = id; k < id + 4; k++)
				printf("dialog %u: %04X %04X %04X\n", k, ui.game().rd16(0xBBA0Eu + k * 6), ui.game().rd16(0xBBA0Eu + k * 6 + 2), ui.game().rd16(0xBBA0Eu + k * 6 + 4));
		} else if (op == "advance") {
			unsigned ms;
			is >> ms;
			ui.advance(ms);
		} else if (op == "obj") {
			int o;
			is >> o;
			printf("object %d: location %d slot %d next %d\n", o, ui.world().location(o), ui.world().slot(o), ui.world().nextSibling(o));
		} else if (op == "mem") {          // mem ADDR COUNT: dwords of the game's memory
			unsigned a, n;
			is >> std::hex >> a >> std::dec >> n;
			for (unsigned i = 0; i < n; i++)
				printf("%X: %08X\n", a + 4 * i, ui.game().rd32(a + 4 * i));
		} else if (op == "music") {        // music ROOM: the room's tune (the track index), 0 if the room has none
			int r;
			is >> r;
			ui.game().set_room_music_((uint32_t)r, 0);
			printf("room %d: track %d\n", r, session.music().lastTrack());
		} else if (op == "entry") {        // entry ID FORCE: starts a music entry and says which tune
			int id, f = 0;
			is >> id >> f;
			ui.game().play_music_entry_((uint32_t)id, (uint32_t)f, 0);
			printf("entry %d: track %d\n", id, session.music().lastTrack());
		} else if (op == "dialog") {       // dialog ID: starts a conversation (its first line is spoken)
			unsigned id;
			is >> id;
			ui.startDialog(id, 0xE00);
			printf("lines %d\n", (int)ui.dialogLines().size());
		} else if (op == "cutscene") {     // cutscene N: runs the script and lists what it would play
			int n;
			is >> n;
			ui.game().cutEvents.clear();
			ui.game().play_cutscene_((uint32_t)n, 0, 0);
			static const char *kinds[] = {"video", "voice", "sound", "delay", "dialog"};
			for (size_t i = 0; i < ui.game().cutEvents.size(); i++) {
				const Shannara::Game::CutEvent &e = ui.game().cutEvents[i];
				printf("%s %s %d %d\n", kinds[e.kind], e.file.c_str(), e.a, e.b);
			}
		} else if (op == "fight") {          // fight N [KEY...]: runs encounter N headless (the keys are fed to get_event), prints the result
			int n;
			is >> n;
			unsigned key;
			while (is >> std::setbase(0) >> key)
				ui.game().combatKeys.push_back(key);
			if (getenv("SHANNARA_TRACE_FIGHT"))
				for (int t = 0; t < 19; t++) {
					uint32_t a = 0xA8FD4u + 0x3F8u * (uint32_t)t;
					fprintf(stderr, "template %d @%X: id %u period %u side %u hp %u/%u\n", t, a, ui.game().rd16(a), ui.game().rd16(a + 2), ui.game().rd16(a + 0x38), ui.game().rd16(a + 0x3A), ui.game().rd16(a + 0x3C));
				}
			ui.game().flcFrames = [](uint32_t id) -> uint32_t {      // the frames word of the FLC header (offset 6)
				std::string dirs = getenv("SHANNARA_FLCDIRS") ? getenv("SHANNARA_FLCDIRS") : "game_out/flics/FLICS;game_out/pics";
				size_t at = 0;
				while (at <= dirs.size()) {
					size_t semi = dirs.find(';', at);
					std::string d = dirs.substr(at, semi == std::string::npos ? std::string::npos : semi - at);
					char name[512];
					snprintf(name, sizeof name, "%s/%u.FLC", d.c_str(), id);
					if (FILE *f = fopen(name, "rb")) {
						unsigned char h[8] = {0};
						size_t got = fread(h, 1, 8, f);
						fclose(f);
						if (got == 8)
							return (uint32_t)(h[6] | (h[7] << 8));
					}
					if (semi == std::string::npos)
						break;
					at = semi + 1;
				}
				return 0;
			};
			ui.game().autoKey = 'a';
			Shannara::Screen fightScreen;
			ShotView view(fightScreen, session.pictures(), ui.game());
			ui.game().combatHost = &view;
			uint32_t r = ui.game().start_encounter_((uint32_t)n, 0);
			ui.game().combatHost = NULL;
			ui.game().autoKey = 0;
			printf("fight %d: result %d after %u waits\n", n, (int)r, ui.game()._fightSteps);
		} else if (op == "cut") {          // cut N: starts cutscene N for playing (advance / click / shot)
			int n;
			is >> n;
			ui.game().play_cutscene_((uint32_t)n, 0, 0);
			ui.startCutscene();
			printf("cutscene active %d\n", (int)ui.cutsceneActive());
		} else if (op == "save" || op == "load") {   // save FILE / load FILE: the game state
			std::string file;
			is >> file;
			bool ok = op == "save" ? session.saveGame(file) : session.loadGame(file);
			printf("%s %s: %s, room %d\n", op.c_str(), file.c_str(), ok ? "ok" : "failed", ui.room());
		} else if (op == "say") {
			printf("message: %s\n", ui.message().c_str());
		} else if (op == "quit")
			break;
	}
	return 0;
}
