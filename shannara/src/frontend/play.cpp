// A scripted player of the readable engine: shannara_play GAMEDIR PICDIR SCRIPT
// script lines: move X Y | click X Y | shot FILE.ppm | say (prints the message) | quit
#include <algorithm>
#include <iomanip>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <iostream>
#include <memory>
#include <sstream>

#include "shannara/combatview.h"
#include "frontend/session.h"

namespace Shannara { uint32_t party_add_member_(Game &g, uint32_t eax, uint32_t argp); }    // (gen_objh)

namespace Shannara { uint32_t object_get_display_name_(Game &g, uint32_t eax, uint32_t argp); }

GameSession *GameSession::_self = NULL;

// the sounds the game asks for are printed
struct PrintSound : Shannara::Game::SoundHost {
	bool talking = false;          // (op `talking 0|1`: as if a voice were playing)
	bool voicePlaying() override { return talking; }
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
	session.game().cutChoice = [&answers, &answered, &shots, &session](int mode) -> int {
		session.ui().cutHold();
		for (int i = 0; i < 100000 && !session.ui().cutHeld(); i++) {
			session.ui().advance(100);
			if (i % 20 == 19 && !session.ui().cutHeld())
				session.ui().pointerClicked(300, 200);  // a conversation or a long step: on
		}
		if (const char *prefix = getenv("SHANNARA_CHOICE_SHOT")) {
			Shannara::Screen s;
			if (session.ui().render(s)) {
				std::vector<unsigned char> rgb(640 * 480 * 3);
				s.surface().toRgb(&rgb[0]);
				if (FILE *f = fopen((std::string(prefix) + std::to_string(shots++) + ".ppm").c_str(), "wb")) {
					fprintf(f, "P6\n640 480\n255\n");
					fwrite(&rgb[0], 1, rgb.size(), f);
					fclose(f);
				}
			}
		}
		session.ui().cutRelease();
		const int pick = answered < answers.size() ? answers[answered++] : 1;
		const int r = (mode == 1 ? 0 : 2) + (pick == 2 ? 2 : 1);
		printf("cut choice %d -> %d\n", mode, r);
		return r;
	};
	session.game().converse = [&answers, &answered, &shots, &session](const std::vector<Shannara::Game::Dialog> &queued, const std::vector<Shannara::Game::Topic> &topics) -> int {
		const std::vector<Shannara::Interface::DialogLine> lines = session.ui().linesFor(queued);
		for (size_t i = 0; i < lines.size(); i++)
			printf("says: %s\n", lines[i].text.c_str());
		std::vector<std::string> items;
		std::vector<bool> said;
		printf("topics:");
		for (size_t i = 0; i < topics.size(); i++) {
			items.push_back(topics[i].text);
			said.push_back(topics[i].said);
			printf(" [%s%s]", topics[i].said ? "*" : "", topics[i].text.c_str());
		}
		if (const char *prefix = getenv("SHANNARA_CHOICE_SHOT")) {
			Shannara::Screen s;
			if (session.ui().render(s)) {
				Shannara::CombatView view(s, session.pictures(), false);
				view.drawTopics(items, said);
				std::vector<unsigned char> rgb(640 * 480 * 3);
				s.surface().toRgb(&rgb[0]);
				if (FILE *f = fopen((std::string(prefix) + std::to_string(shots++) + ".ppm").c_str(), "wb")) {
					fprintf(f, "P6\n640 480\n255\n");
					fwrite(&rgb[0], 1, rgb.size(), f);
					fclose(f);
				}
			}
		}
		const int k = answered < answers.size() ? answers[answered++] : (int)items.size();
		printf(" -> %d\n", k);
		return k - 1;
	};
	while (std::getline(sf, line)) {
		if (session.game().hostRequest != Shannara::Game::kNoRequest) {
			static const char *names[] = {"", "save", "restore", "restart", "quit", "undo", "tutorial"};
			printf("request: %s\n", names[session.game().hostRequest]);
			if (session.game().hostRequest == Shannara::Game::kTutorial) {      // play it through at once, telling what it does
				session.game().hostRequest = Shannara::Game::kNoRequest;
				const std::vector<Shannara::TutorialEvent> events = session.beginTutorial();
				for (size_t i = 0; i < events.size(); i++) {
					const Shannara::TutorialEvent &e = events[i];
					for (int t = 0; t < e.delay; t += 40)
						ui.advance(40);
					if (e.kind == Shannara::TutorialEvent::Caption)
						printf("caption: %s\n", e.text.c_str());
					else {
						ui.pointerMoved(e.x, e.y);
						if (e.kind == Shannara::TutorialEvent::Cancel) {
							printf("tutorial right click %d %d\n", e.x, e.y);
							ui.rightClicked();
						}
						if (e.kind == Shannara::TutorialEvent::Click) {
							printf("tutorial click %d %d\n", e.x, e.y);
							if (const char *prefix = getenv("SHANNARA_TUTORIAL_SHOT")) {
								Shannara::Screen s;
								if (ui.render(s)) {
									std::vector<unsigned char> rgb(640 * 480 * 3);
									s.surface().toRgb(&rgb[0]);
									if (FILE *f = fopen((std::string(prefix) + std::to_string(i) + ".ppm").c_str(), "wb")) {
										fprintf(f, "P6 640 480 255\n");
										fwrite(&rgb[0], 1, rgb.size(), f);
										fclose(f);
									}
								}
							}
							ui.pointerClicked(e.x, e.y);
							printf("  room %d: %s\n", ui.room(), ui.message().c_str());
						}
					}
				}
				session.endTutorial();
			} else if (!session.serveRequest("play.sav"))
				break;
		}
		std::istringstream is(line);
		std::string op;
		is >> op;
		if (op == "talking") {
			int on = 0;
			is >> on;
			printSound.talking = on != 0;
		} else if (op == "converse") {  // converse ID: starts the conversation at descriptor ID and says where it stands
			unsigned id = 0;
			is >> id;
			ui.startDialog(id, 0);
			printf("converse %u: %d lines, active %d\n", id, (int)ui.dialogLines().size(), (int)ui.dialogActive());
		} else if (op == "heard") {     // heard: the voice of the present line plays for half a second and ends
			printSound.talking = true;
			for (int t = 0; t < 500; t += 100)
				ui.advance(100);
			printSound.talking = false;
			ui.advance(100);
			printf("heard: active %d\n", (int)ui.dialogActive());
		} else if (op == "face") {     // face DIALOG N PREFIX: the line's portrait every 200 ms, N screens to PREFIXk.ppm
			unsigned id = 0, count = 0;
			std::string prefix;
			is >> id >> count >> prefix;
			Shannara::Game::Dialog d;
			d.id = id;
			d.flags = 0;
			d.single = true;
			const std::vector<Shannara::Interface::DialogLine> lines = ui.linesFor(std::vector<Shannara::Game::Dialog>(1, d));
			for (unsigned k = 0; !lines.empty() && k < count; k++) {
				const bool changed = ui.animatePortrait(lines[0], 200);
				Shannara::Screen s;
				if (!ui.renderDialogLine(s, lines[0]))
					break;
				std::vector<unsigned char> rgb(640 * 480 * 3);
				s.surface().toRgb(&rgb[0]);
				if (FILE *f = fopen((prefix + std::to_string(k) + ".ppm").c_str(), "wb")) {
					fprintf(f, "P6 640 480 255\n");
					fwrite(&rgb[0], 1, rgb.size(), f);
					fclose(f);
				}
				printf("face %u: record %X changed %d\n", k, lines[0].record, (int)changed);
			}
		} else if (op == "move") {
			int x, y;
			is >> x >> y;
			ui.pointerMoved(x, y);
		} else if (op == "click") {
			int x, y;
			is >> x >> y;
			ui.pointerMoved(x, y);
			ui.pointerClicked(x, y);
		} else if (op == "rclick") {
			ui.rightClicked();
		} else if (op == "answer") {     // answer K...: the next choice boxes' answers, in order (the last item when they run out)
			int k;
			while (is >> k)
				answers.push_back(k);
		} else if (op == "book") {         // book: opens the journal
			ui.openBook(Shannara::Game::kJournalBook);
		} else if (op == "type") {         // type TEXT: the keys of TEXT, then Enter
			std::string text;
			std::getline(is >> std::ws, text);
			for (size_t i = 0; i < text.size(); i++)
				ui.keyPressed((unsigned char)text[i]);
			ui.keyPressed(13);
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
			int verb = 0, dobj = 0, iobj = 0;      // (VERB is a row of the object's menu)
			is >> verb >> dobj >> iobj;
			const Shannara::Interface::ClickResult c = ui.buildCommand(verb, dobj, iobj);
			for (int k = 0; k < 40 && ui.dialogActive(); ++k)
				ui.pointerClicked(300, 200);
			if (c.kind == Shannara::Interface::ClickResult::kCommand) {
				const size_t before = ui.dialogLines().size();
				ui.perform(c);                      // (the redraw, a new room and conversations too)
				printf("did: %s\n", ui.message().c_str());
				for (size_t i = ui.dialogActive() ? std::min(before, ui.dialogLines().size() - 1) : ui.dialogLines().size(); i < ui.dialogLines().size(); ++i)
					printf("line: %s\n", ui.dialogLines()[i].text.c_str());
			}
			else
				printf("not a whole command: %s\n", ui.commandText(dobj, iobj, verb).c_str());
		} else if (op == "tick") {        // one turn passes (advance_time? alone)
			ui.runRoutine([&ui]() { Shannara::advance_time_(ui.game(), 0, 1, 0, 1, 0); });
			printf("tick: %s\n", ui.message().c_str());
		} else if (op == "fuzz") {         // fuzz STEPS SEED: random commands and moves as a player could give them; reports what the game needed and lacked
			int steps = 0;
			unsigned seed = 1;
			is >> steps >> seed;
			const bool trace = getenv("SHANNARA_TRACE_FUZZ") != NULL;
			uint32_t rnd = seed;
			auto roll = [&rnd](int n) { rnd = rnd * 1103515245u + 12345u; return n > 0 ? (int)((rnd >> 16) % (uint32_t)n) : 0; };
			int compass[8][2] = {};
			for (int y = 250; y < 366; y += 2)
				for (int x = 540; x < 636; x += 2) {
					const int d = Shannara::Interface::compassDirection(x, y);
					if (d >= 0) {
						compass[d][0] = x;
						compass[d][1] = y;
					}
				}
			session.game().chooser = [&roll](const std::string &, const std::vector<std::string> &items) -> int { return 1 + roll((int)items.size()); };
			session.game().converse = [&roll](const std::vector<Shannara::Game::Dialog> &, const std::vector<Shannara::Game::Topic> &topics) -> int { return roll((int)topics.size()); };
			session.game().autoKey = 'a';
			session.game().combatHost = NULL;
			std::set<int> rooms;
			std::set<std::string> texts;
			int silent = 0, commands = 0, moves = 0, resets = 0, stuck = 0, lastRoom = 0;
			const std::string start = "fuzz_start.sav";
			session.saveGame(start);
			for (int k = 0; k < steps; k++) {
				for (int n = 0; n < 200 && (ui.cutsceneActive() || ui.dialogActive() || ui.journalOpen()); n++) {
					if (ui.journalOpen())
						ui.closeJournal();
					else
						ui.pointerClicked(300, 200);
				}
				if (ui.game().hostRequest != Shannara::Game::kNoRequest) {       // game over, quit and the like: back to the start
					ui.game().hostRequest = Shannara::Game::kNoRequest;
					session.loadGame(start);
					resets++;
				}
				const int room = ui.room();
				stuck = room == lastRoom ? stuck + 1 : 0;
				lastRoom = room;
				rooms.insert(room);
				std::vector<int> things, held;
				for (int o = 1; o <= ui.world().objectCount(); o++) {
					if (ui.world().isWithin(o, ui.game().leader()))
						held.push_back(o);
					if (o != room && ui.world().isWithin(o, room) && !ui.verbMenu(o).empty())
						things.push_back(o);
				}
				std::set<int> seen(things.begin(), things.end());          // and what the picture's regions offer a click (scenery)
				for (int y = 4; y < 300; y += 9)
					for (int x = 14; x < 536; x += 9) {
						const int o = ui.game().picRegions().clickTarget(x, y);
						if (o > 0 && !seen.count(o) && !ui.verbMenu(o).empty()) {
							seen.insert(o);
							things.push_back(o);
						}
					}
				if (ui.game().onMap()) {          // the overland map: walk, or click somewhere and let the walk happen
					if (roll(3)) {
						const int d = roll(8);
						ui.pointerClicked(compass[d][0], compass[d][1]);
					} else
						ui.pointerClicked(14 + roll(520), 14 + roll(280));
					for (int t = 0; t < 20; t++)
						ui.advance(100);
					moves++;
					continue;
				}
				const unsigned exits = ui.exits();
				if (exits && (things.empty() || roll(100) < (stuck > 25 ? 35 : 20))) {
					int d = roll(8);
					while (!(exits & (1u << d)))
						d = (d + 1) % 8;
					if (trace)
						printf("step %d room %d move %d\n", k, room, d);
					ui.pointerClicked(compass[d][0], compass[d][1]);
					moves++;
				} else if (!things.empty()) {
					const int obj = things[roll((int)things.size())];
					ui.verbMenu(obj);
					if (ui.menuVerbs().empty())
						continue;
					const int verb = ui.menuVerbs()[roll((int)ui.menuVerbs().size())];
					Shannara::Interface::ClickResult c = ui.buildCommand(verb, obj, 0);
					if (!held.empty() && (roll(100) < 25 || c.kind != Shannara::Interface::ClickResult::kCommand)) {       // something carried used on it
						const int with = held[roll((int)held.size())];
						c = ui.buildCommand(roll(2) ? 0 : verb, with, obj);
					}
					if (c.kind != Shannara::Interface::ClickResult::kCommand)
						continue;
					if (trace)
						printf("step %d room %d do %d %d %d\n", k, room, c.verb, c.dobj, c.iobj);
					ui.perform(c);
					commands++;
					if (ui.message().empty() && !ui.dialogActive() && ui.room() == room)
						silent++;
					else
						texts.insert(ui.message());
				}
			}
			printf("fuzz seed %u: %d commands, %d moves, %d restarts, %d rooms, %d different messages, %d commands without a word; score %u, ended in room %d\n", seed, commands, moves, resets, (int)rooms.size(), (int)texts.size(), silent, (unsigned)ui.game().state().score(), ui.room());
			printf("rooms:");
			for (std::set<int>::const_iterator i = rooms.begin(); i != rooms.end(); ++i)
				printf(" %d", *i);
			printf("\n");
			for (std::map<std::string, int>::const_iterator i = ui.game().stubCalls().begin(); i != ui.game().stubCalls().end(); ++i)
				printf("unwritten %s %d\n", i->first.c_str(), i->second);
		} else if (op == "things") {       // things: what the picture offers a click, and a point of each
			std::map<int, std::pair<int, int> > at;
			for (int y = 4; y < 300; y += 7)
				for (int x = 14; x < 536; x += 7) {
					const int o = ui.game().picRegions().clickTarget(x, y);
					if (o > 0 && !at.count(o))
						at[o] = std::make_pair(x, y);
				}
			for (std::map<int, std::pair<int, int> >::const_iterator i = at.begin(); i != at.end(); ++i) {
				ui.verbMenu(i->first);
				printf("thing %d at %d %d: %s; verbs", i->first, i->second.first, i->second.second, ui.hoverLabel(i->second.first, i->second.second).c_str());
				for (size_t k = 0; k < ui.menuVerbs().size(); ++k)
					printf(" %d", ui.menuVerbs()[k]);
				printf("\n");
			}
		} else if (op == "carried") {      // carried MEMBER: what a member of the party carries, with the verbs of each
			int m = 3;
			is >> m;
			for (int o = 1; o <= ui.world().objectCount(); o++) {
				if (ui.world().location(o) != m)
					continue;
				ui.verbMenu((int)o);
				printf("carried %d: %s; verbs", (int)o, ui.game().str(Shannara::object_get_display_name_(ui.game(), o, 0)).c_str());
				for (size_t k = 0; k < ui.menuVerbs().size(); ++k)
					printf(" %d", ui.menuVerbs()[k]);
				printf("\n");
			}
		} else if (op == "places") {       // places: the regions of the overland map, in map coordinates
			Shannara::Game &g = ui.game();
			const int ox = (int16_t)g.rd16(0xC46F4), oy = (int16_t)g.rd16(0xC46F6);
			const int sx = (int16_t)g.rd16(0xD029C), sy = (int16_t)g.rd16(0xD029E);
			const std::vector<Shannara::Region> &list = g.picRegions().regions();
			for (size_t i = 0; i < list.size(); ++i) {
				const Shannara::Region &r = list[i];
				printf("region %d %s id %d type %d flags %X at %d %d size %d %d\n", (int)i, ui.game().str(Shannara::object_get_display_name_(ui.game(), (uint32_t)r.id, 0)).c_str(), r.id, r.type, r.flags, (r.x1 + r.x2) / 2 - ox + sx, (r.y1 + r.y2) / 2 - oy + sy, r.x2 - r.x1, r.y2 - r.y1);
			}
		} else if (op == "walk") {         // walk X Y: clicks on the overland map (map coordinates) until the party stands there or something happens
			Shannara::Game &g = ui.game();
			int tx = 0, ty = 0;
			is >> tx >> ty;
			std::string last = ui.message();
			int still = 0, px = -1, py = -1;
			for (int n = 0; n < 400 && g.onMap() && still < 30; ++n) {
				const int ox = (int16_t)g.rd16(0xC46F4), oy = (int16_t)g.rd16(0xC46F6);
				const int x = (int16_t)g.rd16(0xD0292), y = (int16_t)g.rd16(0xD0290);
				if (abs(x - tx) < 9 && abs(y - ty) < 9)
					break;
				for (int k = 0; k < 40 && ui.dialogActive(); ++k)      // whatever is being said first
					ui.pointerClicked(300, 200);
				still = x == px && y == py ? still + 1 : 0;
				px = x;
				py = y;
				const int sx = ox + tx - (int16_t)g.rd16(0xD029C), sy = oy + ty - (int16_t)g.rd16(0xD029E);
				ui.pointerClicked(std::max(ox + 4, std::min(ox + 520, sx)), std::max(oy + 4, std::min(oy + 286, sy)));
				for (int t = 0; t < 2000; t += 100)
					ui.advance(100);
				if (ui.message() != last) {
					last = ui.message();
					printf("walk at %d %d: %s\n", (int16_t)g.rd16(0xD0292), (int16_t)g.rd16(0xD0290), last.c_str());
				}
			}
			printf("walked to %d %d, onMap %d, room %d\n", (int16_t)g.rd16(0xD0292), (int16_t)g.rd16(0xD0290), (int)g.onMap(), ui.room());
		} else if (op == "go") {           // go N|NE|E|SE|S|SW|W|NW: clicks that point of the compass, then lists what is here
			static const char *const names[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
			std::string d;
			is >> d;
			for (int k = 0; k < 40 && ui.dialogActive(); ++k)
				ui.pointerClicked(300, 200);
			for (int i = 0; i < 8; ++i) {
				if (d != names[i])
					continue;
				bool done = false;
				for (int y = 250; y < 366 && !done; y += 2)
					for (int x = 540; x < 636 && !done; x += 2)
						if (Shannara::Interface::compassDirection(x, y) == i) {
							ui.pointerClicked(x + 2, y + 2);
							done = true;
						}
			}
			for (int t = 0; t < 1000; t += 100)
				ui.advance(100);
			printf("go %s: room %d exits %X: %s\n", d.c_str(), ui.room(), ui.exits(), ui.message().c_str());
		} else if (op == "join") {        // join OBJ: adds a member to the party (as party_add_member? does), to set up a state
			int o = 0;
			is >> o;
			Shannara::party_add_member_(ui.game(), (uint32_t)o, 0);
			ui.refreshRoom();
		} else if (op == "mapinfo") {      // mapinfo: the overland map's state and picture
			Shannara::Game &g = ui.game();
			const unsigned map = g.rd16(0xD0296);
			printf("map %X at %d %d, window %d %d\n", map, (int16_t)g.rd16(0xD0292), (int16_t)g.rd16(0xD0290), (int16_t)g.rd16(0xD026C), (int16_t)g.rd16(0xD0270));
			printf("scroll %d %d, onMap %d, %d sprites, C65F8 %d, D0260 %X\n", (int16_t)g.rd16(0xD029C), (int16_t)g.rd16(0xD029E), (int)g.onMap(), (int)g.mapSprites.size(), g.rd16(0xC65F8), g.rd32(0xD0260));
			if (const Legend::PicImage *p = session.pictures().get(map))
				printf("picture %dx%d at %d %d\n", p->width, p->height, p->x, p->y);
		} else if (op == "anim") {        // the picture animations the room asked for
			printf("sequences %d overlays %d running %d\n", (int)ui.game().sequences().size(), (int)ui.game().overlays().size(), (int)ui.game().animationRunning());
		} else if (op == "wait") {        // wait MS: time passes (animations, a walk over the map)
			int ms = 0;
			is >> ms;
			for (int t = 0; t < ms; t += 100)
				ui.advance(100);
		} else if (op == "say") {
			printf("message: %s\n", ui.message().c_str());
		} else if (op == "quit")
			break;
	}
	return 0;
}
