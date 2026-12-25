#include "engine/backend.h"
#include "engine/framebuffer.h"
#include "engine/game_id.h"
#include "engine/sfx.h"
#include "files/music.h"
#include "ultima6/ending.h"
#include "ultima6/dos_front_end.h"
#include "ultima6/front_end.h"
#include "ultima6/md_front_end.h"
#include "ultima6/md_create.h"
#include "ultima6/md_intro.h"
#include "ultima6/md_music.h"
#include "ultima6/se_front_end.h"
#include "ultima6/session.h"
#include "ultima6/world.h"

#include <functional>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>

// Starts and stops the AdLib music as the game asks (the track numbers are those of the list at ds:2955 of GAME.EXE); U6_NO_MUSIC in the environment keeps it silent.
class MusicSwitch {
public:
	MusicSwitch(Ultima6::Backend &backend, const std::string &dir) : _backend(backend), _dir(dir), _playing(0) {
	}
	void set(int track) {
		static const char *const NAMES[12] = {"ULTIMA", "BOOTUP", "INTRO", "CREATE", "FOREST", "HORNPIPE", "ENGAGE", "STONES", "DUNGEON", "BRIT", "GARGOYLE", "END"};
		if (track == _playing)
			return;
		_playing = track;
		_backend.stopMusic();
		if (track < 1 || track > 12 || std::getenv("U6_NO_MUSIC"))
			return;
		Ultima6::Bytes file;
		Ultima6::MusicTrack t;
		if (Ultima6::readFile(Ultima6::joinPath(_dir, std::string(NAMES[track - 1]) + ".M"), file) && t.load(file))
			_backend.playMusic(t.data);
	}

private:
	Ultima6::Backend &_backend;
	std::string _dir;
	int _playing;
};

// Runs a program of Ultima VI on the emulated PC until it ends: the time goes by with the window's clock; a script of keys (`--keys`) gives a key after the machine has run `U6_SETTLE` ms (1500)
// and, when the keys are used up, stops where the program waits. False when the window was closed.
static bool runDosProgram(Ultima6::Ultima6::DosProgram &prog, Ultima6::Backend &backend, Ultima6::Framebuffer &screen) {
	const bool scripted = dynamic_cast<Ultima6::HeadlessBackend *>(&backend) != nullptr;
	const unsigned settle = std::getenv("U6_SETTLE") ? (unsigned)std::atoi(std::getenv("U6_SETTLE")) : 1500;
	if (const char *env = std::getenv("U6_TRANSFER_DIR"))
		prog.setTransferDir(env);
	if (!scripted && !std::getenv("U6_NO_MUSIC"))
		backend.setMusicSource(prog.music());
	unsigned last = backend.ticks();
	bool open = true;
	while (!prog.finished() && open) {
		int key;
		if (scripted) {
			key = backend.pollKey();
			prog.tick(settle);
		} else {
			unsigned now = backend.ticks();
			prog.tick(std::min(now - last, 100u));
			last = now;
			key = backend.pollKey();
			if (key == Ultima6::KEY_NONE)
				backend.delay(8);
		}
		prog.render(screen);
		backend.present(screen);
		if (key == Ultima6::KEY_QUIT || (scripted && key == Ultima6::KEY_NONE))
			open = false;
		else if (key != Ultima6::KEY_NONE)
			prog.handleKey(key, backend.mouseX, backend.mouseY);
	}
	backend.setMusicSource(nullptr);
	if (!prog.error().empty())
		std::fprintf(stderr, "stopped: %s\n", prog.error().c_str());
	return open;
}

// Plays a scene of Savage Empire's front end until it is over: the time goes by in steps of 15 ms and a key reaches it when it waits for one (a script of keys, `--keys`, gives its keys then
// and, when they are used up, stops the scene where it waits: the screen is then the picture of the last key). False when that happened or the window was closed.
static bool playScene(Ultima6::Ultima6::SeFrontEnd &front, Ultima6::Backend &backend, Ultima6::Framebuffer &screen) {
	Ultima6::HeadlessBackend *headless = dynamic_cast<Ultima6::HeadlessBackend *>(&backend);
	unsigned last = backend.ticks();
	while (front.animating()) {
		front.render(screen);
		backend.present(screen);
		if (headless && !front.acceptsKey()) {
			unsigned now = backend.ticks();
			front.tick(now - last);
			last = now;
			backend.delay(15);
			continue;
		}
		if (headless && headless->exhausted())
			return false;
		int key = backend.pollKey();
		if (key == Ultima6::KEY_NONE) {
			unsigned now = backend.ticks();
			front.tick(now - last);
			last = now;
			backend.delay(15);
		} else {
			if (!front.handleKey(key))
				return false;
			last = backend.ticks();
		}
	}
	front.render(screen);
	backend.present(screen);
	return true;
}

static void usage(const char *prog) {
	std::fprintf(stderr, "usage: %s <game directory> [--play] [--ending] [--original] [--save dir] [--keys <script>] [--shot file.png] [--scale n]\n", prog);
	std::fprintf(stderr, "  --play   skip the main menu and start from the saved game\n");
}

int main(int argc, char **argv) {
	if (argc < 2) {
		usage(argv[0]);
		return 2;
	}

	Ultima6::GameId id = Ultima6::detectGame(argv[1]);
	if (id == Ultima6::GameId::Unknown) {
		std::fprintf(stderr, "%s: no Ultima VI / Martian Dreams / Savage Empire found\n", argv[1]);
		return 1;
	}
	std::printf("%s\n", Ultima6::gameInfo(id).title);

	const char *keys = nullptr, *shot = nullptr;
	int scale = 3;
	bool play = false, endingOnly = false, original = false;
	std::string elapsed = "5,3,1,A"; // Savage Empire's ending: SAVAGE.EXE's D, B, Y and L arguments
	std::string saveDir = id == Ultima6::GameId::MartianDreams ? "mdsave" : id == Ultima6::GameId::SavageEmpire ? "sesave" : "u6save"; // our own save directory; the game's files are never written
	for (int i = 2; i < argc; ++i) {
		if (!std::strcmp(argv[i], "--keys") && i + 1 < argc)
			keys = argv[++i];
		else if (!std::strcmp(argv[i], "--shot") && i + 1 < argc)
			shot = argv[++i];
		else if (!std::strcmp(argv[i], "--save") && i + 1 < argc)
			saveDir = argv[++i];
		else if (!std::strcmp(argv[i], "--play"))
			play = true;
		else if (!std::strcmp(argv[i], "--original"))
			original = true;
		else if (!std::strcmp(argv[i], "--ending"))
			endingOnly = true;
		else if (!std::strcmp(argv[i], "--elapsed") && i + 1 < argc)
			elapsed = argv[++i];
		else if (!std::strcmp(argv[i], "--scale") && i + 1 < argc)
			scale = std::atoi(argv[++i]);
		else {
			usage(argv[0]);
			return 2;
		}
	}

	std::unique_ptr<Ultima6::Backend> backend;
	if (keys || shot)
		backend.reset(new Ultima6::HeadlessBackend(keys ? keys : ""));
	else
		backend.reset(Ultima6::createWindowBackend("Ultima VI", scale));
	if (!backend) {
		std::fprintf(stderr, "no window available; use --keys/--shot\n");
		return 1;
	}
	Ultima6::Framebuffer screen;
	MusicSwitch music(*backend, argv[1]);
	Ultima6::Ultima6::MdMusic mdMusic;
	struct Detach { // the audio thread must not call the synthesiser once it is gone
		Ultima6::Backend &b;
		~Detach() {
			b.setMusicSource(nullptr);
		}
	} detach{*backend};

	// --original: the original programs only (U.EXE / MARTIAN.EXE / SAVAGE.EXE, GAME.EXE, the ending) on the emulated PC, the port's own engine not used; the saved game is the port's folder
	if (original) {
		Ultima6::Ultima6::DosOriginalGame game(argv[1], saveDir);
		if (!game.ok()) {
			std::fprintf(stderr, "cannot load the original programs\n");
			return 1;
		}
		runDosProgram(game, *backend, screen);
		game.writeSaves(saveDir);
		if (shot)
			screen.savePng(shot, scale);
		return 0;
	}

	// --ending: the ending alone, for a game of one year, two months and three days
	if (endingOnly && id != Ultima6::GameId::Ultima6 && !std::getenv("U6_OWN_MENU")) { // the endings of Martian Dreams and Savage Empire: MARTIAN.EXE / SAVAGE.EXE itself on the emulated PC
		int d = 0, b = 0, y = 0;
		char who = 0;
		std::sscanf(elapsed.c_str(), "%d,%d,%d,%c", &d, &b, &y, &who);
		const bool martian = id == Ultima6::GameId::MartianDreams;
		Ultima6::Ultima6::DosSpinoffEnding ending(argv[1], martian ? "MARTIAN.EXE" : "SAVAGE.EXE",
												  martian ? Ultima6::Ultima6::DosSpinoffEnding::martianTail() : Ultima6::Ultima6::DosSpinoffEnding::savageTail(d, b, y, who));
		if (!ending.ok()) {
			std::fprintf(stderr, "cannot load the ending\n");
			return 1;
		}
		runDosProgram(ending, *backend, screen);
		if (shot)
			screen.savePng(shot, scale);
		return 0;
	}
	if (endingOnly && id == Ultima6::GameId::MartianDreams) { // Martian Dreams' ending: the script of MARTIAN.EXE's routine sub_15C84
		Ultima6::Ultima6::MdIntro ending(argv[1], Ultima6::Ultima6::MdIntro::ENDING);
		if (!ending.ok()) {
			std::fprintf(stderr, "cannot load the ending files\n");
			return 1;
		}
		unsigned last = backend->ticks();
		while (!ending.finished()) {
			ending.render(screen);
			backend->present(screen);
			if (backend->pollKey() != Ultima6::KEY_NONE)
				break;
			unsigned now = backend->ticks();
			ending.tick(now - last);
			last = now;
			backend->delay(15);
		}
		if (shot)
			screen.savePng(shot, scale);
		return 0;
	}
	if (endingOnly && id == Ultima6::GameId::SavageEmpire) { // Savage Empire's ending: the script of SAVAGE.EXE's routine sub_15E82
		int d = 0, b = 0, y = 0;
		char who = 0;
		std::sscanf(elapsed.c_str(), "%d,%d,%d,%c", &d, &b, &y, &who);
		Ultima6::Ultima6::SeFrontEnd ending(argv[1]);
		if (!ending.ok()) {
			std::fprintf(stderr, "cannot load the ending files\n");
			return 1;
		}
		ending.startEnding(d, b, y, who);
		playScene(ending, *backend, screen);
		if (shot)
			screen.savePng(shot, scale);
		return 0;
	}
	if (endingOnly && !std::getenv("U6_OWN_MENU")) { // Ultima VI's ending: END.EXE itself on the emulated PC, for a game of one year, two months and three days
		Ultima6::Ultima6::DosEnding ending(argv[1], 1, 2, 3);
		if (!ending.ok()) {
			std::fprintf(stderr, "cannot load END.EXE\n");
			return 1;
		}
		runDosProgram(ending, *backend, screen);
		if (shot)
			screen.savePng(shot, scale);
		return 0;
	}
	if (endingOnly) {
		Ultima6::Ultima6::Ending ending(argv[1], 1, 2, 3);
		if (!ending.ok()) {
			std::fprintf(stderr, "cannot load the ending files\n");
			return 1;
		}
		bool running = true;
		music.set(12);
		while (running) {
			ending.render(screen);
			backend->present(screen);
			running = ending.handleKey(backend->waitKey());
		}
		if (shot)
			screen.savePng(shot, scale);
		return 0;
	}

	// The menu and character creation (U.EXE), then the game (GAME.EXE).
	Ultima6::Ultima6::World world;
	world.game = id;
	bool created = false;
	Ultima6::Ultima6::NewCharacter character;
	Ultima6::Ultima6::MdNewCharacter mdCharacter; // Martian Dreams: the character made in its menu
	bool mdCreated = false;
	Ultima6::Ultima6::SeNewCharacter seCharacter; // Savage Empire: the character made in its menu
	bool seCreated = false;
	bool spinoffCreated = false; // Martian Dreams, Savage Empire: the front end program made a new game
	if (!play && id != Ultima6::GameId::Ultima6 && !std::getenv("U6_OWN_MENU")) { // Martian Dreams, Savage Empire: MARTIAN.EXE / SAVAGE.EXE itself (title, menu, introduction, creation) on the emulated PC
		Ultima6::Bytes savedObjlist;
		Ultima6::readFile(Ultima6::joinPath(saveDir, "OBJLIST"), savedObjlist);
		Ultima6::Ultima6::DosSpinoffFrontEnd front(argv[1], id == Ultima6::GameId::MartianDreams ? "MARTIAN.EXE" : "SAVAGE.EXE", savedObjlist);
		if (!front.ok()) {
			std::fprintf(stderr, "cannot load the front end\n");
			return 1;
		}
		runDosProgram(front, *backend, screen);
		if (!front.wantsGame()) {
			if (shot)
				screen.savePng(shot, scale);
			return 0;
		}
		if (front.hasNewCharacter())
			world.objlistOverride = front.objlist(); // the creation of the original wrote the new game's objlist (a new game starts from the game directory's own SAVEGAME)
		spinoffCreated = front.hasNewCharacter();
	} else if (!play && id == Ultima6::GameId::MartianDreams) {
		Ultima6::Ultima6::MdFrontEnd front(argv[1]);
		if (mdMusic.load(argv[1]) && !std::getenv("U6_NO_MUSIC")) { // the AdLib songs of MDD_MUS.LZC through the driver of STRAX.DRV
			backend->setMusicSource(&mdMusic);
			front.setMusic(&mdMusic);
		}
		if (!front.ok()) {
			std::fprintf(stderr, "cannot load the menu files\n");
			return 1;
		}
		bool running = true;
		while (running) {
			front.render(screen);
			backend->present(screen);
			int key;
			if (front.animating()) { // the introduction goes on by itself, a key ends it
				unsigned last = backend->ticks();
				while ((key = backend->pollKey()) == Ultima6::KEY_NONE) {
					unsigned now = backend->ticks();
					front.tick(now - last);
					last = now;
					if (!front.animating())
						break;
					front.render(screen);
					backend->present(screen);
					backend->delay(15);
				}
				if (key == Ultima6::KEY_NONE)
					continue;
			} else {
				key = backend->waitKey();
			}
			running = front.handleKey(key);
		}
		if (!front.wantsGame()) {
			if (shot)
				screen.savePng(shot, scale);
			return 0;
		}
		mdCreated = front.hasNewCharacter();
			mdCharacter = front.character();
	} else if (!play && id == Ultima6::GameId::SavageEmpire) { // Savage Empire: SAVAGE.EXE's menu, introduction and creation of a character
		Ultima6::Ultima6::SeFrontEnd front(argv[1], (uint32_t)std::time(nullptr));
		if (!front.ok()) {
			std::fprintf(stderr, "cannot load the menu files\n");
			return 1;
		}
		// what the saved game holds: the byte at objlist 0x1D72 says that a character was made, bit 0 of 0x1912 that a game is in progress
		Ultima6::Bytes objlist;
		if (!Ultima6::readFile(Ultima6::joinPath(saveDir, "OBJLIST"), objlist))
			Ultima6::readFile(Ultima6::joinPath(argv[1], "SAVEGAME/OBJLIST"), objlist);
		front.setSaveState(objlist.size() > 0x1D72 && objlist[0x1D72] == 1, objlist.size() > 0x1912 && (objlist[0x1912] & 1));
		if (!dynamic_cast<Ultima6::HeadlessBackend *>(backend.get()) && mdMusic.load(argv[1], "MUSIC.LZC") && !std::getenv("U6_NO_MUSIC")) { // (a script of keys has no audio and so no cues for the title and the opening to wait for) the AdLib songs of MUSIC.LZC through STRAX.DRV (the sequencer of Martian Dreams, the same driver)
			backend->setMusicSource(&mdMusic);
			front.setMusic(&mdMusic);
		}
		front.startOpening();
		bool running = true;
		while (running) {
			if (front.animating()) {
				if (!playScene(front, *backend, screen))
					break;
				if (front.state() == Ultima6::Ultima6::SeFrontEnd::QUIT)
					break;
				continue;
			}
			front.render(screen);
			backend->present(screen);
			running = front.handleKey(backend->waitKey());
		}
		if (!front.wantsGame()) {
			if (shot)
				screen.savePng(shot, scale);
			return 0;
		}
		mdMusic.stop(0);
		backend->setMusicSource(nullptr);
		seCreated = front.hasNewCharacter();
		seCharacter = front.character();
	} else if (!play && !std::getenv("U6_OWN_MENU")) { // Ultima VI: U.EXE itself (the title sequence, the menu, the introduction, the creation of a character) on the emulated PC
		Ultima6::Bytes savedObjlist;
		Ultima6::readFile(Ultima6::joinPath(saveDir, "OBJLIST"), savedObjlist);
		Ultima6::Ultima6::DosFrontEnd front(argv[1], savedObjlist);
		if (!front.ok()) {
			std::fprintf(stderr, "cannot load U.EXE\n");
			return 1;
		}
		if (const char *env = std::getenv("U6_TRANSFER_DIR"))
			front.setTransferDir(env);
		const bool scripted = dynamic_cast<Ultima6::HeadlessBackend *>(backend.get()) != nullptr;
		if (!scripted && !std::getenv("U6_NO_MUSIC"))
			backend->setMusicSource(front.music());
		const unsigned settle = std::getenv("U6_SETTLE") ? (unsigned)std::atoi(std::getenv("U6_SETTLE")) : 1500; // a script of keys: the machine runs this long before each key
		unsigned last = backend->ticks();
		bool quit = false;
		while (!front.finished() && !quit) {
			int key = Ultima6::KEY_NONE;
			if (scripted) {
				key = backend->pollKey();
				front.tick(settle);
			} else {
				unsigned now = backend->ticks();
				front.tick(std::min(now - last, 100u));
				last = now;
				key = backend->pollKey();
				if (key == Ultima6::KEY_NONE)
					backend->delay(8);
			}
			front.render(screen);
			backend->present(screen);
			if (key == Ultima6::KEY_QUIT || (scripted && key == Ultima6::KEY_NONE))
				quit = true;
			else if (key != Ultima6::KEY_NONE)
				front.handleKey(key, backend->mouseX, backend->mouseY);
		}
		backend->setMusicSource(nullptr);
		if (!front.error().empty())
			std::fprintf(stderr, "U.EXE stopped: %s\n", front.error().c_str());
		if (!front.wantsGame()) {
			if (shot)
				screen.savePng(shot, scale);
			return 0;
		}
		created = front.hasNewCharacter();
		if (created)
			character = front.character();
		else if (!Ultima6::readFile(Ultima6::joinPath(saveDir, "OBJLIST"), savedObjlist)) {
			std::printf("You must first create or transfer a character.\n"); // GAME.EXE's own refusal
			return 0;
		}
	} else if (!play) {
		Ultima6::Ultima6::FrontEnd front(argv[1]);
		if (!front.ok()) {
			std::fprintf(stderr, "cannot load the menu files\n");
			return 1;
		}
		if (const char *env = std::getenv("U6_TRANSFER_DIR"))
			front.transferDir = env;
		bool running = true;
		while (running) {
			music.set(front.music());
			front.render(screen);
			backend->present(screen);
			int key = backend->waitKey();
			running = front.handleKey(key);
		}
		if (!front.wantsGame()) {
			if (shot)
				screen.savePng(shot, scale);
			return 0;
		}
		created = front.hasNewCharacter();
		if (created)
			character = front.character();
	}

	Ultima6::Bytes probe;
	bool haveSave = Ultima6::readFile(Ultima6::joinPath(saveDir, "OBJLIST"), probe);
	if (!world.load(argv[1], created ? &character : nullptr, !created && !seCreated && !spinoffCreated && haveSave ? saveDir : std::string())) {
		std::fprintf(stderr, "cannot load %s\n", world.error().c_str());
		return 1;
	}
	if (spinoffCreated && id == Ultima6::GameId::SavageEmpire) // the objlist is the creation's own; GAME.EXE's first start sets the clock
		Ultima6::Ultima6::SeNewCharacter::firstStart(world.actors);
	if (seCreated) // the character of Savage Empire's Create Character goes into the new game as sub_15A7C does
		seCharacter.applyTo(world.actors);
	if (mdCreated) // the character of Martian Dreams' questions is put into the saved game as the original's creation does
		mdCharacter.applyTo(world.actors);
	Ultima6::Ultima6::MdMusic mdGameMusic; // the game's own songs (MUSIC.LZC) with the AdLib driver, GAME.EXE's sub_2FD45 each turn
	bool mdPlaying = false;
	const bool seMusic = id == Ultima6::GameId::SavageEmpire; // Savage Empire: its songs on the same sequencer (the sound effects stay the PC speaker's)
	if ((id == Ultima6::GameId::MartianDreams || seMusic) && !std::getenv("U6_NO_MUSIC") && mdGameMusic.load(argv[1], "MUSIC.LZC")) {
		backend->setMusicSource(&mdGameMusic);
		if (!seMusic)
			mdGameMusic.useEffects(Ultima6::Ultima6::MdMusic::GAME);
		else
			mdGameMusic.useSongVolumes(false);
		mdPlaying = true;
	}
	struct DetachGame { // (declared after the synthesiser: the audio thread lets go of it first)
		Ultima6::Backend &b;
		~DetachGame() {
			b.setMusicSource(nullptr);
		}
	} detachGame{*backend};
	Ultima6::BorlandRandom sfxRandom(7);
	std::function<void(int, int)> sound = [&](int effect, int param) {
		if (mdPlaying && !seMusic) { // Martian Dreams: the effects are notes of the AdLib's timbres (GAME.EXE's sub_303A9), played by the same synthesiser as the music; param 1: the background sound
			if (effect < 0)
				mdGameMusic.stopEffects(param ? Ultima6::Ultima6::MdMusic::LOOP_ID : 0);
			else if (param)
				mdGameMusic.soundLoop(effect);
			else
				mdGameMusic.soundEffect(effect);
		}
		else if (!std::getenv("U6_NO_MUSIC") && !(world.game == Ultima6::GameId::MartianDreams && param))
			backend->playSound(Ultima6::Sfx::render(effect, param, sfxRandom));
	};
	std::unique_ptr<Ultima6::Ultima6::Game> session(new Ultima6::Ultima6::Game(world));
	session->setPaging(true);
	session->saveDir = saveDir;
	session->sound = sound;
	const bool idleAnimation = !(keys || shot); // a window: the map goes on moving (water, fire, the cycling palette) while a key is waited for
	// a frame of a missile in flight: the original's come as fast as it can draw them and make their little noise (APPROX 131)
	std::function<void()> flightFrame = [&]() {
		session->render(screen);
		backend->present(screen);
		backend->delay(12);
	};
	if (idleAnimation)
		session->animationFrame = flightFrame;
	if (id == Ultima6::GameId::MartianDreams && !created && haveSave)
		session->mdLoadState();
	if (id == Ultima6::GameId::MartianDreams)
		session->mdStart();

	bool running = true;
	unsigned lastTick = backend->ticks();
	const unsigned redrawMs = id == Ultima6::GameId::Ultima6 ? 55 : 40;
	// a click on the map walks on while the button is held: a step about every 440 ms in Ultima VI, every 200 ms in the spin-offs (counted in the running originals)
	const unsigned walkMs = id == Ultima6::GameId::Ultima6 ? 440 : 200;
	bool walking = false;
	unsigned lastStep = 0;
	while (running) {
		if (session->takeRestore()) { // "Restore game? Y": the saved game is loaded again (the data's own when nothing was saved), the message window stays
			const Ultima6::Ultima6::TextWindow window = session->scroll;
			const std::vector<std::string> lines = session->log;
			session.reset();
			const bool saved = Ultima6::readFile(Ultima6::joinPath(saveDir, "OBJLIST"), probe);
			world = Ultima6::Ultima6::World();
			world.game = id;
			if (!world.load(argv[1], nullptr, saved ? saveDir : std::string())) {
				std::fprintf(stderr, "cannot load %s\n", world.error().c_str());
				return 1;
			}
			session.reset(new Ultima6::Ultima6::Game(world));
			session->saveDir = saveDir;
			session->sound = sound;
			session->setPaging(true);
			if (idleAnimation)
				session->animationFrame = flightFrame;
			if (id == Ultima6::GameId::MartianDreams && saved)
				session->mdLoadState();
			session->continueFrom(window, lines);
		}
		Ultima6::Ultima6::Game &game = *session;
		music.set(game.music());
		if (mdPlaying)
			mdGameMusic.follow(game.mdMusicOn() ? (seMusic ? game.seSong() : game.mdSong()) : -1);
		game.render(screen);
		backend->present(screen);
		int key;
		bool walkStep = false;
		if (idleAnimation) {
			while ((key = backend->pollKey()) == Ultima6::KEY_NONE) {
				unsigned now = backend->ticks();
				if (walking && !backend->leftHeld())
					walking = false;
				if (walking && !game.textWaiting() && now - lastStep >= walkMs && backend->mouseX >= 8 && backend->mouseX <= 167 && backend->mouseY >= 8 && backend->mouseY <= 167) {
					const int step = game.mouseKey(backend->mouseX, backend->mouseY, false);
					if (game.mouseWalk(step)) {
						key = step;
						walkStep = true;
						lastStep = now;
						break;
					}
					walking = false;
				}
				if (now - lastTick >= redrawMs) { // the redraws of the idle original: Ultima VI's follow the timer tick (18.2 a second, counted in the running original), the spin-offs' come as fast as their redraw goes (25 a second on the emulated PC of 2 MIPS, counted too) (APPROX 75)
					lastTick = now;
					game.animate();
					music.set(game.music());
					if (mdPlaying)
						mdGameMusic.follow(game.mdMusicOn() ? (seMusic ? game.seSong() : game.mdSong()) : -1);
					game.render(screen);
					backend->present(screen);
				} else {
					backend->delay(10);
				}
			}
		} else {
			key = backend->waitKey();
		}
		if (game.textWaiting() && (key == Ultima6::KEY_MOUSE_LEFT || key == Ultima6::KEY_MOUSE_RIGHT)) {
			key = ' '; // a button goes on past the "more" mark
			walking = false;
		} else if (key == Ultima6::KEY_MOUSE_LEFT || key == Ultima6::KEY_MOUSE_RIGHT) {
			const bool left = key == Ultima6::KEY_MOUSE_LEFT;
			key = game.mouseKey(backend->mouseX, backend->mouseY, !left);
			walking = left && game.mouseWalk(key);
			lastStep = backend->ticks();
		} else if (!walkStep) {
			walking = false;
		}
		running = game.handleKey(key);
		if (mdPlaying && !seMusic && game.mdTakeMorning()) // after a dream or a sleep until dawn (GAME.EXE's sub_2FD5E(1))
			mdGameMusic.morning();
		if (mdPlaying && !seMusic) {
			int sting = game.mdTakeSting(); // GAME.EXE's sub_2FF7D: the jingle of a fight that begins
			if (sting >= 0)
				mdGameMusic.sting(sting, game.mdSong());
		}
	}

	Ultima6::Ultima6::Game &game = *session;
	if (game.endingStarted() && id != Ultima6::GameId::Ultima6 && !std::getenv("U6_OWN_MENU")) { // Martian Dreams, Savage Empire: the ending is MARTIAN.EXE / SAVAGE.EXE itself on the emulated PC
		const bool martian = id == Ultima6::GameId::MartianDreams;
		int d = 0, b = 0, y = 0;
		char who = 0;
		if (!martian)
			game.seElapsed(d, b, y, who);
		Ultima6::Ultima6::DosSpinoffEnding ending(argv[1], martian ? "MARTIAN.EXE" : "SAVAGE.EXE",
												  martian ? Ultima6::Ultima6::DosSpinoffEnding::martianTail() : Ultima6::Ultima6::DosSpinoffEnding::savageTail(d, b, y, who));
		if (ending.ok())
			runDosProgram(ending, *backend, screen);
	} else if (game.endingStarted() && id == Ultima6::GameId::MartianDreams) { // Martian Dreams' ending (the script of MARTIAN.EXE's sub_15C84)
		Ultima6::Ultima6::MdIntro ending(argv[1], Ultima6::Ultima6::MdIntro::ENDING);
		if (ending.ok()) {
			unsigned last = backend->ticks();
			while (!ending.finished()) {
				ending.render(screen);
				backend->present(screen);
				if (backend->pollKey() != Ultima6::KEY_NONE)
					break;
				unsigned now = backend->ticks();
				ending.tick(now - last);
				last = now;
				backend->delay(15);
			}
		}
	} else if (game.endingStarted() && id == Ultima6::GameId::SavageEmpire) { // Savage Empire's ending (SAVAGE.EXE's routine sub_15E82)
		int d, b, y;
		char who;
		game.seElapsed(d, b, y, who);
		Ultima6::Ultima6::SeFrontEnd ending(argv[1]);
		if (ending.ok()) {
			ending.startEnding(d, b, y, who);
			playScene(ending, *backend, screen);
		}
	} else if (game.endingStarted() && !std::getenv("U6_OWN_MENU")) {
		int years, months, days;
		game.timePlayed(years, months, days);
		Ultima6::Ultima6::DosEnding ending(argv[1], years, months, days);
		if (ending.ok())
			runDosProgram(ending, *backend, screen);
	} else if (game.endingStarted()) {
		int years, months, days;
		game.timePlayed(years, months, days);
		Ultima6::Ultima6::Ending ending(argv[1], years, months, days);
		if (ending.ok()) {
			bool showing = true;
			music.set(12);
			while (showing) {
				ending.render(screen);
				backend->present(screen);
				showing = ending.handleKey(backend->waitKey());
			}
		}
	}

	music.set(0);
	if (shot) {
		game.render(screen);
		if (!screen.savePng(shot, scale)) {
			std::fprintf(stderr, "cannot write %s\n", shot);
			return 1;
		}
		std::printf("wrote %s, party at %d,%d,%d, %02d:%02d day %d month %d year %d\n", shot, game.x, game.y, game.z, game.gameClock.hour,
					game.gameClock.minute, game.gameClock.day, game.gameClock.month, game.gameClock.year);
	}
	return 0;
}
