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
	virtual void say(const std::vector<Shannara::Game::Dialog> &queued) {
		for (size_t i = 0; i < queued.size(); i++)
			printf("said in the fight: dialog %u\n", queued[i].id);
	}
	int qSeen = 0, flcSeen = 0;
	virtual void video(const std::string &file, int frame, int x1, int y1, int x2, int y2) {
		CombatView::video(file, frame, x1, y1, x2, y2);
		if (getenv("SHANNARA_TRACE_VIDEO"))
			fprintf(stderr, "video %s frame %d at %d,%d..%d,%d\n", file.c_str(), frame, x1, y1, x2, y2);
		const char *prefix = getenv("SHANNARA_VIDEO_SHOT");          // save the screen at some frames of each kind: PREFIXq.ppm, PREFIXf.ppm
		if (!prefix)
			return;
		const bool flc = file.find(".FLC") != std::string::npos;
		int &seen = flc ? flcSeen : qSeen;
		if (++seen != 6)
			return;
		std::vector<unsigned char> rgb(640 * 480 * 3);
		screen.surface().toRgb(&rgb[0]);
		if (FILE *f = fopen((std::string(prefix) + (flc ? "f.ppm" : "q.ppm")).c_str(), "wb")) {
			fputs("P6\n640 480\n255\n", f);
			fwrite(&rgb[0], 1, rgb.size(), f);
			fclose(f);
		}
	}
				virtual void pump(uint32_t) {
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

namespace Shannara { uint32_t advance_time_(Game &g, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t argp); }

int main(int argc, char **argv) {
	setvbuf(stdout, NULL, _IONBF, 0);      // (a script that is stopped keeps what it printed)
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
	std::vector<int> answers;     // the choice boxes' answers, in order (the last item when they run out)
	size_t answered = 0;
	int shots = 0;
	session.game().chooser = [&answers, &answered, &shots, &session](const std::string &title, const std::vector<std::string> &items) -> int {
		if (const char *prefix = getenv("SHANNARA_CHOICE_SHOT")) {      // each box over the screen, to PREFIXn.ppm
			Shannara::Screen s;
			if (session.ui().render(s)) {
				Shannara::CombatView view(s, session.pictures(), false);
				view.drawChoices(title, items);
				std::vector<unsigned char> rgb(640 * 480 * 3);
				s.surface().toRgb(&rgb[0]);
				if (FILE *f = fopen((std::string(prefix) + std::to_string(shots++) + ".ppm").c_str(), "wb")) {
					fprintf(f, "P6\n640 480\n255\n");
					fwrite(&rgb[0], 1, rgb.size(), f);
					fclose(f);
				}
			}
		}
		printf("choice \"%s\":", title.substr(0, 60).c_str());
		for (size_t i = 0; i < items.size(); i++)
			printf(" [%s]", items[i].c_str());
		const int k = answered < answers.size() ? answers[answered++] : (int)items.size();
		printf(" -> %d\n", k);
		return k;
	};
	while (std::getline(sf, line)) {
		if (session.game().hostRequest != Shannara::Game::kNoRequest) {
			static const char *names[] = {"", "save", "restore", "restart", "quit", "undo"};
			printf("request: %s\n", names[session.game().hostRequest]);
			if (!session.serveRequest("play.sav"))
				break;
		}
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
		} else if (op == "answer") {     // answer K...: the next choice boxes' answers, in order (the last item when they run out)
			int k;
			while (is >> k)
				answers.push_back(k);
		} else if (op == "key") {          // key C|NUMBER: a key of the main screen (menus)
			std::string tok;
			is >> tok;
			const int k = tok.size() == 1 && !isdigit((unsigned char)tok[0]) ? tok[0] : (int)strtoul(tok.c_str(), NULL, 0);
			printf("key %d handled %d\n", k, (int)ui.keyPressed(k));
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
		} else if (op == "peek") {         // peek ADDR COUNT: words of the game's memory
			std::string a;
			int n = 1;
			is >> a >> n;
			const uint32_t addr = (uint32_t)strtoul(a.c_str(), NULL, 0);
			printf("%X:", addr);
			for (int i = 0; i < n; i++)
				printf(" %d", (int16_t)ui.game().rd16(addr + 2 * i));
			printf("\n");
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
		} else if (op == "fight") {          // fight N [KEY|X,Y ...]: runs encounter N headless (the keys and clicks are fed to get_event, then the hero keeps attacking), prints the result
			int n;
			is >> n;
			std::string tok;              // a key number, or X,Y for a click
			while (is >> tok) {
				const size_t comma = tok.find(',');
				if (tok[0] == 'c') {          // cK: answer the next choice box with item K
					answers.push_back(atoi(tok.c_str() + 1));
					continue;
				}
				if (comma == std::string::npos)
					ui.game().combatKeys.push_back(tok.size() == 1 && !isdigit((unsigned char)tok[0]) ? (uint32_t)tok[0] : (uint32_t)strtoul(tok.c_str(), NULL, 0));   // a letter or a key number
				else
					ui.game().combatClick(atoi(tok.c_str()), atoi(tok.c_str() + comma + 1));
			}
			if (getenv("SHANNARA_TRACE_FIGHT"))
				for (int t = 0; t < 19; t++) {
					uint32_t a = 0xA8FD4u + 0x3F8u * (uint32_t)t;
					fprintf(stderr, "template %d @%X: id %u period %u side %u hp %u/%u\n", t, a, ui.game().rd16(a), ui.game().rd16(a + 2), ui.game().rd16(a + 0x38), ui.game().rd16(a + 0x3A), ui.game().rd16(a + 0x3C));
				}
			if (const char *lim = getenv("SHANNARA_FIGHT_LIMIT"))
				ui.game().fightStepLimit = (uint32_t)atoi(lim);
			ui.game().autoKey = 'a';                 // (after the given ones are used up)
			Shannara::Screen fightScreen;
			ShotView view(fightScreen, session.pictures(), ui.game());
			ui.game().combatHost = &view;
			uint32_t r = ui.game().start_encounter_((uint32_t)n, 0);
			ui.game().combatHost = NULL;
			ui.game().autoKey = 0;
			printf("fight %d: result %d after %u waits%s\n", n, (int)r, ui.game()._fightSteps, ui.game().restoreWanted ? " (restore wanted)" : "");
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
		} else if (op == "story") {       // story HANDLER...: sends each message 0..63 to the objects with these handlers and reports the fights they start
			int h;
			while (is >> h)
				for (int o = 1; o <= ui.world().objectCount(); o++)
				for (int msg = 0; (int)ui.world().object(o).handlerIndex() == h && msg < 64; msg++) {
					const uint32_t before = ui.game().fightsStarted;
					ui.game().callObjectHandler((uint32_t)o, (uint32_t)msg);
					if (ui.game().fightsStarted != before)
						printf("object %d message 0x%X: fight %u\n", o, msg, ui.game().lastFight);
				}
		} else if (op == "poke") {         // poke ADDR VALUE: a word of the game's memory
			std::string a, v;
			is >> a >> v;
			ui.game().wr16((uint32_t)strtoul(a.c_str(), NULL, 0), (uint32_t)strtoul(v.c_str(), NULL, 0));
		} else if (op == "redraw") {      // the redraw that follows a command
			ui.refreshRoom();
		} else if (op == "do") {          // do VERB DOBJ [IOBJ]: a command as a click would run it (with what follows it)
			Shannara::Interface::ClickResult c;
			c.kind = Shannara::Interface::ClickResult::kCommand;
			is >> c.verb >> c.dobj >> c.iobj;
			printf("did: %s\n", ui.run(c).c_str());
		} else if (op == "tick") {        // one turn passes (advance_time? alone)
			ui.runRoutine([&ui]() { Shannara::advance_time_(ui.game(), 0, 1, 0, 1, 0); });
			printf("tick: %s\n", ui.message().c_str());
		} else if (op == "anim") {        // the picture animations the room asked for
			printf("sequences %d overlays %d running %d\n", (int)ui.game().sequences().size(), (int)ui.game().overlays().size(), (int)ui.game().animationRunning());
		} else if (op == "say") {
			printf("message: %s\n", ui.message().c_str());
		} else if (op == "quit")
			break;
	}
	return 0;
}
