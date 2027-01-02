// roomwin <DATA dir> [panoId] [--class fighter|mage|thief|paladin] [--script "commands"] [--record file.wav] [--quit-after ms]
//
// A window on the room views: left click looks, right click acts (the caption shows the line the engine would speak), arrows or dragging turn,
// Page Up / Page Down change the view, V turns the voice off and on, Esc quits. Each room runs the code of its DLL (roomengine.h): what clicks
// do, who is there, what they say and offer in conversation menus, which graphics show and where the room sends the hero. Story flags and the
// inventory are kept from room to room. Of the graphics the views carry themselves, the looping patches (water, fires, torches, flags) are
// animated and water ripples.
// Click a character to look at or talk to them (C hides them). Talking can open a conversation menu: click a choice; a click elsewhere or
// Escape drops the menu. I opens the pack: picking an item takes it in hand, the next left click uses it on a character or thing
// (right click or Escape puts it away). F5 saves the game (roomwin.sav in the current directory) and F9 loads it. H prints the hero's
// statistics on the console. Shops list their wares as a menu too; G gives the hero 100 drachmas to try them with. While a room holds the input for a scene, clicks do nothing.
// Lines with a recording (CDA.SPK) are spoken. The game has next to none for looking and acting, so T plays the recorded lines of the room's
// message trees one after another (the characters' dialogue). The rooms' sound effects and the music are played; S turns all sound off and on.
//
// Exits and view switches (the polygons the hero walks into) are followed by right clicking them, or left clicking where there is no noun;
// script spots run the room's code the same way. X outlines the polygons (green = another room, yellow = another view, blue = a script spot
// known to change rooms, grey = any other script spot) and lists the ways out, including every room the room's code can change to; the number
// keys take them, which also reaches the ones the hero cannot yet get to. Backspace returns to where you came from.
//
// Exits to the world map (and the M key) show it: left click looks at a landmark, right click (or left where there is nothing to look at) goes
// to a location; X marks the locations.
//
// --script runs without a window: commands separated by ';' are "look x y", "act x y", "turn degrees", "next", "shot file.png",
// "who" (the characters), "person n [look]" (act on that one, or look, in sight or not), "choose n" (from a conversation menu), "wait ms" (printing what is said meanwhile), "sounds" (what is being played), "money n" (give the hero drachmas, for the shops), "give id" (an item, hexadecimal id), "wear id" (take that one up), "pack",
// "use id x y" (that item on what is at x y), "save file", "load file", "hero" (the statistics), "deeds" (that page), "arena" (the tote board),
// "attack [n] [second]" (that character, or a monster in view), "cast flame|bolt|lightning|protect [n]", "drink" (a pill or potion), "self" (walk,
// run, sneak or rest; the U key), "block", "dodge left|right", "foes" (the monsters and the hero),
// "flag n" (set a story flag), "goto room [entry]" (go there, keeping what has been set), "day n", "talk" (the next recorded line), "exits" (list the triggers), "face n" (turn towards trigger n), "take n" (way out n), "spot n" (step on script spot n), "back", "map", "outlines" (toggle). --record writes what would have been heard while the script waited to a WAVE file.
#include "../frontend.h"
#include "../audio.h"
#include "../caption.h"
#include "../game.h"
#include "../npcseq.h"
#include "../options.h"
#include "../render.h"
#include "../roomassets.h"
#include "../roomengine.h"
#include "../roomview.h"
#include "../roomexits.h"
#include "../rooms.h"
#include "../spk.h"
#include "../worldmap.h"
#include "pngout.h"
#include "spktrees.h"
#include "waveout.h"
#include <algorithm>
#include <math.h>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
	#include <windows.h>
	#include <windowsx.h>
	#include <mmsystem.h>
#endif

namespace {

enum {
	kWidth = 640,
	kHeight = 416,
	kScreenHeight = 480,
	kBorderX = 80,
	kBorderY = 80,
	kBorderWidth = 480,
	kBorderHeight = 320,
	kStartPano = 4200,
	kMapSlack = 16,       // map pixels around a location that still count
	kMaxStep = 200        // the most the clock advances in one go, ms
};

const char *const kSaveFile = "roomwin.sav";
const char *const kAutoSaveFile = "autosave.sav", *const kScoreFile = "highscore.txt";
const size_t kOnMap = (size_t) -1;  // a history entry for the world map
const uint32_t kVoiceChannel = 3;   // of the mixer; the engine uses 1 and 2 for music and its objects' addresses for sounds

/// Somewhere to go from a view.
struct Way {
	int room, view;      ///< destination panorama = room * 10 + view
	int entry;           ///< entry point to face on arrival, -1 none
	bool sameRoom;       ///< a view switch: keep looking the same way
	bool script;         ///< only through the room's script
};

/// A character standing in the view.
const size_t kHeroPerson = (size_t) -1;

struct Person {
	const MdlModel *model;
	uint32_t objId;      // model number
	int actor;           // handle in the room's Game, which runs its animation sequences
	size_t index;        // in RoomEngine::people()
	double pos[3], yaw;
	bool inSight;        // covered any pixel the last time it was drawn
	std::string name;    // empty if the room gives none
	double unitsPerFoot = 12;
	bool clickable = true;
	double opacity = 1;
	ModelTint tint;
	uint64_t hidden = 0;
	uint32_t posedAnim = 0, posedFrame = 0;   // the room has posed it, 0 it has not
};

/// A line with a recording.
struct Recorded {
	std::string text, voice;
};

struct Viewer {
	SpkArchive cdn;
	std::unique_ptr<QgfFont> font;
	std::vector<uint32_t> panos;
	size_t index;
	std::unique_ptr<RoomAssets> assets;
	std::unique_ptr<Renderer> renderer;   // points into assets
	std::unique_ptr<Game> game;           // the world of the room the engine is in
	SpkArchive hdn;                       // the shared message trees, open for as long as `trees`
	std::unique_ptr<SpkTrees> trees;
	std::unique_ptr<RoomEngine> engine;   // runs the room's code; keeps the story from room to room
	std::string dllDir;
	int liveRoom;                         // the room whose code is running, -1 none
	size_t heard;                         // lines of game->dialog() already shown
	size_t faults;                        // lines of engine->log already reported
	int said;                             // lines shown since the start
	DialogLine lastLine;                  // the newest of them
	bool echo;                            // print lines as they are said (script mode)
	Caption caption;
	uint32_t captionEnd;                  // game clock at which the caption goes away
	std::string message;                  // the last thing that happened in a fight
	uint32_t messageEnd;                  // `clock` at which it goes away
	double heading;
	int detail = 50;                                    ///< the Controls page's settings
	bool fullScreen = true, compass = false;
	std::unique_ptr<GraImage> compassArt[2];            ///< over a full view, and in a bordered one's frame
	std::vector<WaterRipple> noRipples;
	bool outlines;
	std::vector<std::pair<size_t, double> > history;   // views left through a way out, with the heading there
	std::unique_ptr<WorldMap> world;                   // NULL if the map data is missing
	std::vector<uint8_t> mapPicture;
	bool onMap;
	SpkArchive cda;                      // the voice archive, open for as long as `voices`
	std::unique_ptr<VoiceBank> voices;   // NULL if it is missing
	Mixer mixer;                         // everything that is heard
	bool audible;                        // play voices
	bool recordSound;                    // keep what the mixer renders while time passes
	PcmAudio heardSound;
	uint32_t heardMs;                    // how much of it there is
	std::vector<Recorded> recorded;      // the recorded lines of the room `recordedRoom`
	int recordedRoom;
	size_t nextRecorded;
	SpkArchive hdnw;                     // models and animations, open for as long as `actors`
	std::unique_ptr<ActorCache> actors;
	std::vector<Person> people;          // the characters of the view
	std::vector<uint8_t> mask;           // per pixel: 1 + index into `people` of the character drawn there, 0 none
	bool showPeople;
	std::map<uint32_t, std::unique_ptr<GraImage> > graphics;   // the graphics rooms have shown, by resource id
	size_t overlays;                     // overlay slots the renderer was last given
	std::vector<GraImage> patches;       // the looping graphics of the view
	std::vector<WaterRipple> ripples;    // its rippling water
	uint32_t clock;                      // for the animations: runs on across rooms
	std::vector<std::string> menuItems;  // the choices of the conversation menu on screen, empty none
	Caption menuBox;                     // their layout
	int menuMarked;                      // the one under the pointer, -1 none
	bool packOpen;                       // the menu shows the hero's pack
	std::vector<int> packItems;          // the items of its rows
	size_t packFirst;                    // the first item of the page shown
	int held;                            // the item taken in hand, 0 none
	int entry;                           // the entry point the hero came in by
	bool restoring;                      // the room about to start is that of a saved game
	int spellChosen;                      // what the K key casts
	std::unique_ptr<FrontEnd> front;      // the films, menus and the bar below the view
	bool frontActive;                     // one of its screens is up
	bool showFilms;                       // rooms' films are played (not by scripts looking at one view)

	Viewer() : index(0), liveRoom(-1), heard(0), faults(0), said(0), echo(false), captionEnd(0), messageEnd(0), heading(0), outlines(false), onMap(false), audible(false),
		recordSound(false), heardMs(0), recordedRoom(-1), nextRecorded(0), showPeople(true), overlays(0), clock(0), menuMarked(-1), packOpen(false), packFirst(0), held(0), entry(0), restoring(false), spellChosen(0), frontActive(false), showFilms(false) {
	}

	~Viewer() {
		silence();
		if (engine) {
			engine->leaveRoom();   // while the room's world is still there
			spkClose(&hdn);
		}
		if (voices)
			spkClose(&cda);
		if (actors)
			spkClose(&hdnw);
	}

	bool open(const std::string &dataDir) {
		char err[256];
		if (spkOpen(&cdn, (dataDir + "/CDN.SPK").c_str(), err, sizeof err) < 0 || spkOpen(&hdnw, (dataDir + "/HDNW.SPK").c_str(), err, sizeof err) < 0) {
			fprintf(stderr, "%s\n", err);
			return false;
		}
		const SpkEntry *e = spkFindId(&hdnw, 14, kCaptionFont);
		uint8_t *data = e ? spkRead(&hdnw, e) : NULL;
		font.reset(new QgfFont());
		std::string msg;
		const bool ok = data && qgfParse(data, e->size, font.get(), &msg);
		free(data);
		actors.reset(new ActorCache(&hdnw));
		if (spkOpen(&hdn, (dataDir + "/HDN.SPK").c_str(), err, sizeof err) < 0) {
			fprintf(stderr, "%s\n", err);
			return false;
		}
		world.reset(new WorldMap());
		if (world->load(cdn, hdn, &msg))
			mapPicture = world->render(kWidth, kHeight);
		else
			world.reset();
		front.reset(new FrontEnd(&mixer));
		if (!front->open(dataDir, &msg)) {
			fprintf(stderr, "front end: %s\n", msg.c_str());
			front.reset();
		}
		if (front)
			front->loadSettings("qfg5.ini");
		trees.reset(new SpkTrees(&cdn, &hdn));
		trees->output = &mixer;
		if (front)
			trees->measure = [this](const std::string & text) {
			return front->pageTextWidth(text);
		};
		engine.reset(new RoomEngine(trees.get()));
		applySettings();
		dllDir = dataDir + "/../WData/Rooms";
		if (spkOpen(&cda, (dataDir + "/CDA.SPK").c_str(), err, sizeof err) >= 0)
			voices.reset(new VoiceBank(&cda));
		if (!ok) {
			fprintf(stderr, "caption font unavailable\n");
			return false;
		}
		for (size_t i = 0; i < cdn.numEntries; i++)
			if (cdn.entries[i].type == 3)
				panos.push_back(cdn.entries[i].id);
		std::sort(panos.begin(), panos.end());
		return !panos.empty();
	}

	bool enter(size_t i) {
		std::unique_ptr<RoomAssets> a(new RoomAssets());
		std::string msg;
		if (!a->load(cdn, panos[i], &msg)) {
			fprintf(stderr, "%u: %s\n", panos[i], msg.c_str());
			return false;
		}
		const bool sameRoom = !onMap && liveRoom == a->room;   // another view of it: the room's code keeps running
		index = i;
		onMap = false;
		assets = std::move(a);
		renderer.reset(new Renderer(kWidth, kHeight));
		renderer->setRoom(&assets->nod, &assets->pano, assets->zzz.empty() ? NULL : &assets->zzz);
		overlays = 0;
		setView();
		if (sameRoom)
			game->addTree(assets->contextTree, assets->context);
		else
			startRoom();
		PanoCamera cam = assets->camera(0, kWidth, kHeight);
		heading = cam.columnAzimuth(assets->pano.firstColumn + assets->pano.columns / 2.0);
		turn(0);
		loadPatches();
		loadWater();
		syncPeople();
		hear();
		return true;
	}

	/* The front end, the bar and the panels. */

	/// What the bar and the hero's sheet show.
	HeroStatus status() {
		HeroStatus s;
		s.name = engine->heroName().empty() ? "Hero" : engine->heroName();
		s.spell = spellChosen ? engine->itemName(spellChosen) : "";
		s.heroClass = engine->heroStats().classFlags;
		for (int i = 0; i < 16; i++)
			s.stats[i] = engine->heroStat(i);
		s.health = engine->heroStat(16);
		s.maxHealth = engine->heroStatMax(16);
		s.stamina = engine->heroStat(17);
		s.maxStamina = engine->heroStatMax(17);
		s.mana = engine->heroStat(18);
		s.maxMana = engine->heroStatMax(18);
		s.money = engine->inventory().money();
		char money[32];
		snprintf(money, sizeof money, "%d drachmas", s.money);
		s.message = money;
		s.day = engine->day();
		s.minutes = (int)(engine->timeOfDay() / 60);
		s.difficulty = engine->difficulty();
		return s;
	}

	/// The whole screen, 640x480: a menu, or the view with the bar below it.
	/* The compass (QGTalkMgr_Draw). Over a full view it is HDN graphic 121008 at (556, 2), when Show Compass says so; the bordered view
	   always has the small one, 121005, which lies where its own picture says, in the frame. The needle is one of 36 sub-frames, the
	   view's heading in steps of 10 degrees. */
	void drawCompass(std::vector<uint8_t> &px) {
		if (!engine->inRoom() || onMap || (fullScreen && !compass))
			return;
		std::unique_ptr<GraImage> &art = compassArt[fullScreen ? 0 : 1];
		if (!art) {
			art.reset(new GraImage());
			const SpkEntry *e = spkFindId(&hdn, 2, fullScreen ? 121008 : 121005);
			uint8_t *data = e ? spkRead(&hdn, e) : NULL;
			if (data && !graDecode(data, e->size, *art, false))
				art->frames.clear();
			free(data);
		}
		if (art->frames.empty() || art->frames[0].subs.size() < 36)
			return;
		const GraFrame &f = art->frames[0];
		const int left = fullScreen ? 556 : f.x, top = fullScreen ? 2 : f.y;
		const std::vector<uint8_t> &needle = f.subs[((int)floor(heading * 18 / M_PI) % 36 + 36) % 36];
		for (int y = 0; y < f.h && top + y < kHeight; y++)
			for (int x = 0; x < f.w && left + x < kWidth; x++) {
				const uint8_t index = needle[(size_t)y * f.w + x];
				if (index == GRA_TRANSPARENT)
					continue;
				const uint16_t c = art->palette[index];
				uint8_t *p = &px[4 * ((size_t)(top + y) * kWidth + left + x)];
				p[0] = (uint8_t)(((c >> 10) & 31) * 255 / 31);
				p[1] = (uint8_t)(((c >> 5) & 31) * 255 / 31);
				p[2] = (uint8_t)((c & 31) * 255 / 31);
			}
	}

	/// The view as it is put on the screen: full or bordered, with the compass over it.
	std::vector<uint8_t> shownView() {
		std::vector<uint8_t> px = compose();
		if (!fullScreen)
			px = bordered(px);
		return px;
	}

	std::vector<uint8_t> screen() {
		if (frontActive && front)
			return front->compose();
		std::vector<uint8_t> px = front ? front->composeGame(shownView(), status(), !fullScreen) : shownView();
		px.resize((size_t)kWidth * kScreenHeight * 4, 0);
		drawCompass(px);   // over the frame, where a bordered view has it
		return px;
	}

	/* The Screen Size choice "Bordered Window": the view drawn at 480x320 from (80, 80) of the screen (sub_461D60), the angle across it
	   unchanged. */
	std::vector<uint8_t> bordered(const std::vector<uint8_t> &view) const {
		std::vector<uint8_t> out((size_t)kWidth * kHeight * 4, 0);
		for (int y = 0; y < kBorderHeight; y++)
			for (int x = 0; x < kBorderWidth; x++)
				memcpy(&out[4 * ((size_t)(kBorderY + y) * kWidth + kBorderX + x)],
				       &view[4 * ((size_t)(y * kHeight / kBorderHeight) * kWidth + x * kWidth / kBorderWidth)], 4);
		return out;
	}

	/// Turn a point of the window into one of the view; false outside a bordered view.
	bool viewPoint(int &x, int &y) const {
		if (fullScreen)
			return true;
		const bool inside = x >= kBorderX && x < kBorderX + kBorderWidth && y >= kBorderY && y < kBorderY + kBorderHeight;
		x = inside ? (x - kBorderX) * kWidth / kBorderWidth : -1;
		y = inside ? (y - kBorderY) * kHeight / kBorderHeight : -1;
		return inside;
	}

	/// Start a game as the character made in the menu: room 420, its first view, its first way in (QGApp's 0x5E8..0x5F0).
	bool newGame(const NewHero &h) {
		closeMenu();
		silence();
		history.clear();
		held = 0;
		spellChosen = 0;
		captionEnd = messageEnd = 0;
		engine->leaveRoom();
		liveRoom = -1;
		engine->newGame();
		engine->setHeroClass(h.heroClass);
		engine->setHeroFigures(h.stats);
		engine->setHeroName(h.name);
		for (int spell : h.spells)
			if (!engine->inventory().find(combat::kForceBolt + spell))
				engine->inventory().add(combat::kForceBolt + spell, 1);
		for (int item : h.items)
			engine->inventory().add(item, 1);
		const std::vector<uint32_t>::const_iterator it = std::find(panos.begin(), panos.end(), (uint32_t)kStartPano);
		onMap = false;
		if (it == panos.end() || !enter(it - panos.begin()))
			return false;
		if (assets->hasRgd && !assets->rgd.entries.empty())
			face(assets->rgd.entries[0].pos);
		return true;
	}

	/// Take up the settings of the Controls page.
	void applySettings() {
		if (!front)
			return;
		detail = front->detail();
		fullScreen = front->fullScreen();
		compass = front->compass();
		engine->setRunsByDefault(front->runs());
		if (game)
			game->nav().setCoarsePaths(detail < 50);
	}

	/// Do what the menu on screen has decided.
	void frontStep(uint32_t ms) {
		if (!front || !frontActive)
			return;
		front->update(ms);
		switch (front->result()) {
		case FrontEnd::kRunning:
			if (front->showingRoomPanel()) {   // the room goes on behind its page: what is said is heard
				engine->update(ms);
				sync();
				showRoomPanel();
			}
			return;
		case FrontEnd::kRoomButton:
		case FrontEnd::kRoomKey:
			if (front->result() == FrontEnd::kRoomButton && engine->deathScreen()) {
				deathButton(front->roomPress());
				return;
			}
			if (front->result() == FrontEnd::kRoomButton)
				engine->panelButton(front->roomPress());
			else
				engine->panelKey(front->roomPress());
			engine->update(0);
			sync();
			showRoomPanel();
			return;
		case FrontEnd::kNewGame:
			front->silence();
			frontActive = !newGame(front->hero());
			break;
		case FrontEnd::kLoadGame:
			front->silence();
			if (loadGame(front->loadPath().c_str()))
				frontActive = false;
			else
				fprintf(stderr, "cannot load %s\n", front->loadPath().c_str());
			break;
		case FrontEnd::kSaveGame:
			engine->setDifficulty(front->difficulty());
			if (!saveGame(front->savePath().c_str()))
				fprintf(stderr, "cannot save %s\n", front->savePath().c_str());
			frontActive = false;
			break;
		case FrontEnd::kResume:
			engine->setDifficulty(front->difficulty());
			front->silence();
			frontActive = false;
			break;
		case FrontEnd::kManual:
			front->silence();
			frontActive = false;
			engine->openHelp(0);
			break;
		case FrontEnd::kFilmOver:
			engine->filmEnded();
			frontActive = false;
			break;
		case FrontEnd::kQuit:
			return;          // left for the window to see
		}
		applySettings();
		front->resume();
	}

	/// Put up, bring up to date or take down the page the room has open.
	void showRoomPanel() {
		if (!front || (frontActive && !front->showingRoomPanel()))
			return;
		if (!engine->panel()) {
			if (frontActive) {
				front->resume();
				frontActive = false;
			}
			return;
		}
		front->showRoomPanel(shownView(), status(), *engine->panel());
		frontActive = true;
	}

	/// The panel of the game under way.
	void openPanel(bool sheet) {
		if (!front || frontActive)
			return;
		if (sheet)
			front->showSheet(compose(), status());
		else
			front->showPanel(compose(), status());
		frontActive = true;
	}

	/// A click on the bar below the view.
	void barClick(int x, int y) {
		switch (FrontEnd::barAt(x, y, !fullScreen)) {
		case FrontEnd::kBarHero:
			openPanel(true);
			break;
		case FrontEnd::kBarAction:
			nextSpell();
			break;
		case FrontEnd::kBarPack:
			if (packOpen)
				closeMenu();
			else
				openPack();
			break;
		default:
			break;
		}
	}

	/// A button of the death screen: the game saved of itself again, one the player picks, or out.
	void deathButton(int id) {
		if (id == RoomPanel::kDeathRestore) {
			silence();
			if (loadGame(kAutoSaveFile))
				frontActive = false;
			else
				fprintf(stderr, "there is no autosave to restore\n");
		} else if (id == RoomPanel::kDeathLoad) {
			silence();
			front->showLoad(".", true);
		} else if (id == RoomPanel::kDeathQuit) {
			front->quit();
		}
	}

	/// The room's code has ended the game: to the menu, by way of the credits if it says so.
	void leaveGame(bool credits) {
		if (!front) {
			printf("the game is over\n");
			return;
		}
		silence();
		if (credits)
			front->showCredits();
		else
			front->showMenu();
		front->resume();
		frontActive = true;
	}

	/// Tell the room's code which view is shown.
	void setView() {
		const SpkEntry *e = spkFindId(&cdn, 4, panos[index]);
		uint8_t *data = e ? spkRead(&cdn, e) : NULL;
		if (data)
			engine->setView(data, e->size);
		free(data);
	}

	/// Load the code of the room of the view and let it set the room up.
	void startRoom() {
		newGame();
		game->addTree(assets->contextTree, assets->context);
		const SpkEntry *e = spkFindId(&cdn, 6, assets->room);
		uint8_t *data = e ? spkRead(&cdn, e) : NULL;
		if (data)
			game->setNav(data, e->size);
		free(data);
		char name[32];
		snprintf(name, sizeof name, "/Room%03d.dll", qgRoomDllNumber(assets->room));
		std::vector<uint8_t> dll;
		std::string msg;
		if (!readFile(dllDir + name, &dll))
			fprintf(stderr, "cannot read %s%s\n", dllDir.c_str(), name);
		else if (!engine->enterRoom(assets->room, dll.data(), dll.size(), game.get(), restoring, &msg))
			fprintf(stderr, "room %d: %s\n", assets->room, msg.c_str());
		else
			liveRoom = assets->room;
		entry = 0;
		engine->placeHero(entry);   // follow() knows better when there is a way in
		engine->update(0);
		if (game->dialog().empty())
			game->enterRoom(assets->contextTree);   // the engine speaks this only when a game option is set
	}

	/// Pick up what the room's code has said and offered. True if the screen changed.
	bool hear() {
		bool changed = false;
		faults = std::min(faults, engine->log.size());   // cleared on entering a room
		for (; faults < engine->log.size(); faults++)
			if (faults < 5)
				fprintf(stderr, "room %d: %s\n", liveRoom, engine->log[faults].c_str());
		if (game->dialog().size() > heard) {
			if (echo)
				for (size_t i = heard; i + 1 < game->dialog().size(); i++)
					printf("  said: %s\n", game->dialog()[i].text.c_str());
			said += (int)(game->dialog().size() - heard);
			heard = game->dialog().size();
			lastLine = game->dialog().back();
			speak(true);
			changed = true;
		}
		std::vector<std::string> items;
		if (!engine->choices().empty())
			packOpen = false;   // the room has something to ask
		for (size_t i = 0; i < engine->choices().size(); i++)
			items.push_back(engine->choices()[i].label);
		if (packOpen)
			items = packRows();
		if (items != menuItems) {
			menuItems = items;
			menuMarked = -1;
			if (!items.empty())
				menuBox = menuLayout(*font, items, kHeight);
			changed = true;
		}
		return changed;
	}

	/// hear(), and go where the room's code sends the hero.
	bool sync() {
		bool changed = hear();
		RoomExitRequest exit;
		if (engine->takeExit(&exit)) {
			const Way w = {exit.room, exit.view, exit.entry, !onMap && exit.room == assets->room, true};
			if (exit.room < 0)
				leaveGame(exit.room == kExitCredits);
			else if (follow(w))
				changed = true;
			else
				fprintf(stderr, "cannot go to room %d view %d\n", exit.room, exit.view);
		}
		engine->takeHeroEntry();   // there is no hero to move
		for (const std::string &line : engine->takeCombatLog()) {
			if (echo)
				printf("  fight: %s\n", line.c_str());
			message = line;
			messageEnd = clock + 2500;
			changed = true;
		}
		if (changed)
			mask.clear();
		return changed;
	}

	/// Add what the mixer plays over the next `ms` to the recording.
	void record(uint32_t ms) {
		heardSound.rate = Mixer::kRate;
		heardSound.channels = 2;
		const size_t frames = (size_t)((uint64_t)(heardMs + ms) * Mixer::kRate / 1000) - heardSound.samples.size() / 2;
		heardMs += ms;
		if (!frames)
			return;
		const size_t at = heardSound.samples.size();
		heardSound.samples.resize(at + frames * 2);
		mixer.render(&heardSound.samples[at], frames);
	}

	/// Let `ms` pass. True if the screen changed for more than the animations.
	bool advance(uint32_t ms) {
		if (engine->film() && showFilms && front && !frontActive) {
			if (front->showFilm(engine->film())) {
				frontActive = true;
				return true;
			}
			engine->filmEnded();
		}
		if (recordSound)
			record(ms);
		clock += ms;
		if (assets)
			engine->setLook(assets->nod.camera, heading);
		if (engine->inRoom())
			engine->update(ms);
		else
			game->update(ms);
		if (engine->panel() && !frontActive) {
			sync();
			showRoomPanel();
			return true;
		}
		// in a game (not while looking at one view by script) rooms save it where the original does
		if (engine->takeAutosave() && showFilms && !onMap && !engine->heroDead())
			saveGame(kAutoSaveFile);
		const bool spun = engine->inRoom() && engine->heroSpin() != 0;
		if (spun)
			turn(engine->heroSpin() * ms / 1000.0);
		return sync() || spun;
	}

	/// Face a world point, as far as the panorama allows.
	void face(const double point[3]) {
		heading = assets->headingTo(point);
		turn(0);
	}

	/// Where we are, for the history.
	std::pair<size_t, double> place() const {
		return std::make_pair(onMap ? kOnMap : index, heading);
	}

	bool showMap() {
		if (!world)
			return false;
		onMap = true;
		newGame();
		people.clear();
		game->addTree(WorldMap::kTree, world->names);
		return true;
	}

	/// Open the map from anywhere, remembering where we were.
	bool openMap() {
		if (onMap)
			return false;
		const std::pair<size_t, double> from = place();
		if (!showMap())
			return false;
		history.push_back(from);
		return true;
	}

	const MapLocation *locationAt(int x, int y) const {
		double mx, my;
		world->toMap(kWidth, kHeight, x, y, mx, my);
		const MapLocation *l = world->locationAt(mx, my, kMapSlack);
		return l && engine->mapShows(l->room) ? l : NULL;
	}

	static Way mapWay(const MapLocation &l) {
		const Way w = {l.room, l.view, l.entry, false, false};
		return w;
	}

	/// Turn to a graphic of the room: where `x` columns into the panorama's graphics lies.
	void faceGraphic(const GraFrame &f) {
		const PanoCamera cam = assets->camera(heading, kWidth, kHeight);
		heading = cam.columnAzimuth(assets->pano.firstColumn + panoPatchColumn(assets->pano, f.x, f.w) + f.w / 2.0);
		turn(0);
	}

	void faceTrigger(size_t i) {
		const std::vector<double> &p = assets->rgd.triggers[i].poly;
		double centre[3] = {0, 0, 0};
		for (size_t k = 0; k < p.size(); k++)
			centre[k % 3] += p[k] / (p.size() / 3);
		face(centre);
	}

	int triggerAt(int x, int y) const {
		if (onMap)
			return -1;
		return assets->triggerAt(assets->camera(heading, kWidth, kHeight), x, y);
	}

	/// The way a trigger leads; false for a script spot with no known destination.
	bool triggerWay(const RgdTrigger &t, Way &w) const {
		if (t.type == RgdTrigger::kScript)
			return spotWay(kSpotTrigger, t.id, w);
		w.sameRoom = t.type == RgdTrigger::kView;
		w.room = w.sameRoom ? assets->room : t.room;
		w.view = t.view;
		w.entry = w.sameRoom ? -1 : t.entry;
		w.script = false;
		return true;
	}

	bool spotWay(RoomSpotKind kind, int id, Way &w) const {
		const RoomExit *e = qgRoomSpot(assets->room, kind, id);
		if (!e)
			return false;
		w = scriptWay(*e);
		return true;
	}

	static Way scriptWay(const RoomExit &e) {
		const Way w = {e.room, e.view, e.entry, false, true};
		return w;
	}

	static std::string describe(const Way &w) {
		char text[96];
		const char *how = w.script ? ", by the room's script" : "";
		if (w.sameRoom)
			snprintf(text, sizeof text, "to view %d", w.room * 10 + w.view);
		else if (w.room == WorldMap::kRoom)
			snprintf(text, sizeof text, "to the world map%s", how);
		else
			snprintf(text, sizeof text, "to room %d (view %d)%s", w.room, w.room * 10 + w.view, how);
		return text;
	}

	std::string describe(const RgdTrigger &t) const {
		Way w;
		if (triggerWay(t, w))
			return describe(w);
		return "room script spot " + std::to_string(t.id);
	}

	/// Go somewhere. False if the viewer cannot (no such view, or no map data).
	bool follow(const Way &way) {
		const Way w = way;   // a copy: entering replaces the room
		if (w.room == WorldMap::kRoom)
			return openMap();
		const std::vector<uint32_t>::const_iterator it = std::find(panos.begin(), panos.end(), (uint32_t)(w.room * 10 + w.view));
		if (it == panos.end())
			return false;
		const double before = heading;
		const std::pair<size_t, double> from = place();
		if (!enter(it - panos.begin()))
			return false;
		history.push_back(from);
		engine->walked();
		if (w.entry >= 0) {
			entry = w.entry;
			engine->placeHero(entry);
		}
		if (w.sameRoom) {
			heading = before;
			turn(0);
		} else if (assets->hasRgd && w.entry >= 0 && (size_t)w.entry < assets->rgd.entries.size()) {
			face(assets->rgd.entries[w.entry].pos);   // look at where the hero comes in
		}
		return true;
	}

	/* A saved game: "QG5V", the view, the entry point, the heading, then the story as the engine writes it. */
	bool saveGame(const char *path) {
		if (onMap)
			return false;
		const std::vector<uint8_t> state = engine->saveState();
		FILE *f = fopen(path, "wb");
		if (!f)
			return false;
		const uint32_t head[3] = {0x56354751, panos[index], (uint32_t)entry};
		const bool ok = fwrite(head, sizeof head, 1, f) == 1 && fwrite(&heading, sizeof heading, 1, f) == 1 &&
		                fwrite(state.data(), 1, state.size(), f) == state.size();
		return fclose(f) == 0 && ok;
	}

	bool loadGame(const char *path) {
		std::vector<uint8_t> data;
		uint32_t head[3];
		double saved;
		const size_t kHead = sizeof head + sizeof saved;
		if (!readFile(path, &data) || data.size() < kHead)
			return false;
		memcpy(head, data.data(), sizeof head);
		memcpy(&saved, data.data() + sizeof head, sizeof saved);
		const std::vector<uint32_t>::const_iterator it = std::find(panos.begin(), panos.end(), head[1]);
		if (head[0] != 0x56354751 || it == panos.end())
			return false;
		closeMenu();
		held = 0;
		silence();
		if (!engine->restoreState(std::vector<uint8_t>(data.begin() + kHead, data.end())))
			return false;
		liveRoom = -1;   // the room starts over, knowing it is a saved game
		onMap = false;
		restoring = true;
		const bool entered = enter(it - panos.begin());
		restoring = false;
		if (!entered)
			return false;
		history.clear();
		entry = (int)head[2];
		engine->placeHero(entry);
		heading = saved;
		turn(0);
		return true;
	}

	bool back() {
		if (history.empty())
			return false;
		const std::pair<size_t, double> from = history.back();
		if (from.first == kOnMap ? !showMap() : !enter(from.first))
			return false;
		history.pop_back();
		heading = from.second;
		turn(0);
		return true;
	}

	/// The ways out of this view, one per destination: the exit polygons, then what the room's code does. What the number keys take.
	std::vector<Way> ways() const {
		std::vector<Way> list;
		if (onMap)
			return list;
		for (size_t i = 0; i < assets->rgd.triggers.size(); i++) {
			Way w;
			if (assets->rgd.triggers[i].type != RgdTrigger::kScript && assets->triggerActive(i) && triggerWay(assets->rgd.triggers[i], w))
				addWay(list, w);
		}
		const std::vector<const RoomExit *> code = qgRoomExits(assets->room);
		for (size_t i = 0; i < code.size(); i++)
			if (code[i]->room != assets->room)
				addWay(list, scriptWay(*code[i]));
		return list;
	}

	static void addWay(std::vector<Way> &list, const Way &w) {
		for (size_t i = 0; i < list.size(); i++)
			if (list[i].room == w.room && list[i].view == w.view)
				return;
		list.push_back(w);
	}

	bool take(size_t number) {
		const std::vector<Way> list = ways();
		if (engine->aloft()) {
			sync();
			return false;
		}
		return number >= 1 && number <= list.size() && follow(list[number - 1]);
	}

	/// The graphics the engine draws over the view: as many as its header counts, and the water of the market, which the room's code adds.
	void loadPatches() {
		patches.clear();
		const uint32_t id = panos[index], first = id / 10 * 1000 + 100 * (id % 10);
		const uint32_t count = id == 2000 ? 3 : std::min<uint32_t>(assets->nod.overlays, 100);
		for (uint32_t k = 0; k < count; k++) {
			const SpkEntry *e = spkFindId(&cdn, 2, first + k);
			uint8_t *data = e ? spkRead(&cdn, e) : NULL;
			GraImage g;
			if (data && graDecode(data, e->size, g, true) && !g.frames.empty() && !g.frames[0].subs.empty())
				patches.push_back(g);
			free(data);
		}
	}

	/// The water the room's code sets rippling.
	void loadWater() {
		ripples.clear();
		const std::vector<const WaterEffect *> water = qgRoomWater(panos[index]);
		for (size_t i = 0; i < water.size(); i++) {
			const SpkEntry *e = spkFindId(&cdn, 2, water[i]->mask);
			uint8_t *data = e ? spkRead(&cdn, e) : NULL;
			GraImage g;
			if (data && graDecode(data, e->size, g, true) && !g.frames.empty() && !g.frames[0].subs.empty())
				ripples.push_back(WaterRipple(g, *water[i]));
			free(data);
		}
	}

	/// The sub-frame a patch is on.
	uint32_t subOf(const GraImage &g) const {
		const uint32_t delay = g.frames[0].delay ? g.frames[0].delay : 100;
		return (uint32_t)(clock / delay % g.frames[0].subs.size());
	}

	/// True if some column of a room graphic is on the screen.
	bool inSight(const GraFrame &f) const {
		const PanoCamera cam = assets->camera(heading, kWidth, kHeight);
		const int circ = (int)assets->pano.circumference;
		const int left = (int)assets->pano.firstColumn + panoPatchColumn(assets->pano, f.x, f.w);
		for (int x = 0; x <= kWidth; x += 4) {
			double col, row;
			cam.screenToPano(x, kHeight / 2.0, col, row);
			if ((((int)col - left) % circ + circ) % circ < f.w)
				return true;
		}
		return false;
	}

	/// The person an attack is meant for: a monster that can be fought, preferably one in sight and near the middle.
	int foeInView() {
		compose();
		int best = -1;
		double bestScore = 1e18;
		for (size_t i = 0; i < people.size(); i++) {
			const Foe *f = people[i].index == kHeroPerson ? NULL : engine->foe(people[i].index);
			if (!f || f->dead || (f->monster.side && !f->fighting))   // townsfolk are not picked by chance
				continue;
			// in sight before not, fighting before not, then by how far off the middle
			double sum = 0;
			size_t n = 0;
			for (size_t k = 0; k < mask.size(); k++)
				if (mask[k] == i + 1) {
					sum += fabs((double)(k % kWidth) - kWidth / 2);
					n++;
				}
			const double score = (n ? sum / n : 10000) + (f->fighting ? 0 : 100000);
			if ((n || f->fighting) && score < bestScore) {
				best = (int)i;
				bestScore = score;
			}
		}
		return best;
	}

	/// Attack that person, or whoever is in view (-1). Second: the weapon's other attack.
	bool attack(int person, bool second) {
		if (onMap || !engine->inRoom() || engine->locked() || menuOpen())
			return false;
		if (person < 0)
			person = foeInView();
		if (person < 0 || people[person].index == kHeroPerson)
			return false;
		const bool ok = engine->heroAttack(people[person].index, second);
		if (ok) {
			held = 0;
			captionEnd = 0;
		}
		sync();
		return ok;
	}

	/// Cast a spell (or use an ability) at that person or whoever is in view (-1).
	bool cast(int spell, int person) {
		if (onMap || !engine->inRoom() || engine->locked() || menuOpen())
			return false;
		const bool aimed = !combat::isSelfSpell(spell) && !combat::isAreaSpell(spell) && !combat::isBodySpell(spell);
		if (aimed && person < 0)
			person = foeInView();
		if (aimed && (person < 0 || people[person].index == kHeroPerson))
			return false;
		const bool ok = engine->heroCast(spell, aimed ? people[person].index : 0);
		if (ok) {
			held = 0;
			captionEnd = 0;
		}
		sync();
		return ok;
	}

	/// Cast a spell at what is at (x, y): a foe is fought with it, anything else is for the room.
	bool castAt(int spell, int x, int y) {
		if (onMap || !engine->inRoom() || engine->locked() || menuOpen())
			return false;
		const int person = personAt(x, y);
		if (combat::isSelfSpell(spell) || combat::isAreaSpell(spell))
			return cast(spell, -1);
		if (person >= 0 && people[person].index == kHeroPerson)
			return false;
		if (person >= 0 && engine->heroCast(spell, people[person].index)) {
			held = 0;
			captionEnd = 0;
			sync();
			return true;
		}
		if (combat::isBodySpell(spell) && person < 0 && nounAt(x, y) <= 0)
			return cast(spell, -1);      // at nothing: on the hero
		const bool ok = engine->heroCastAt(spell, person >= 0 ? 0 : nounAt(x, y), person >= 0 ? (int)people[person].index : -1);
		if (ok) {
			held = 0;
			captionEnd = 0;
		}
		sync();
		return ok;
	}

	/// The K key: the ready spell at the foe in view, or at what the pointer is on.
	bool castReady(int x, int y) {
		if (!spellChosen)
			return false;
		if (combat::isSelfSpell(spellChosen) || combat::isAreaSpell(spellChosen))
			return cast(spellChosen, -1);
		if (!combat::isUtilitySpell(spellChosen) && personAt(x, y) < 0 && cast(spellChosen, -1))
			return true;
		return castAt(spellChosen, x, y);
	}

	/// Throw a dagger or spear at that person or whoever is in view (-1).
	bool throwAt(int person) {
		if (onMap || !engine->inRoom() || engine->locked() || menuOpen())
			return false;
		if (person < 0)
			person = foeInView();
		if (person < 0 || people[person].index == kHeroPerson)
			return false;
		const bool ok = engine->heroThrow(people[person].index);
		if (ok) {
			held = 0;
			captionEnd = 0;
		}
		sync();
		return ok;
	}

	/// Choose the next of the spells and abilities the hero knows, and say which.
	void nextSpell() {
		const std::vector<int> known = engine->knownSpells();
		if (known.empty()) {
			message = "you know no spells";
		} else {
			const auto it = std::find(known.begin(), known.end(), spellChosen);
			spellChosen = it == known.end() || it + 1 == known.end() ? known.front() : *(it + 1);
			message = "ready: " + engine->itemName(spellChosen);
		}
		messageEnd = clock + 2500;
	}

	/// Take the first pill or potion that would help with what is lowest.
	bool drink() {
		static const int kOrder[] = {0x18B09, 0x18B0D, 0x18B0C, 0x18B0F, 0x18B0B, 0x18B0E};
		for (int item : kOrder)
			if (engine->useOnSelf(item, true)) {
				message = "you take: " + engine->itemName(item);
				messageEnd = clock + 2500;
				return true;
			}
		return false;
	}

	/// The lines over the bottom of the screen while there is fighting or the hero is hurt badly enough to watch.
	std::vector<std::string> fightLines() const {
		std::vector<std::string> lines;
		if (onMap || (!engine->fighting() && !engine->heroDead() && clock >= messageEnd))
			return lines;
		char text[200];
		snprintf(text, sizeof text, "Health %d/%d   Stamina %d/%d   Mana %d/%d", engine->heroStat(16), engine->heroStatMax(16), engine->heroStat(17),
		         engine->heroStatMax(17), engine->heroStat(18), engine->heroStatMax(18));
		lines.push_back(text);
		for (size_t i = 0; i < people.size(); i++) {
			const Foe *f = people[i].index == kHeroPerson ? NULL : engine->foe(people[i].index);
			if (!f || !f->fighting || lines.size() >= 4)
				continue;
			snprintf(text, sizeof text, "%s  %d/%d", people[i].name.empty() ? "Enemy" : people[i].name.c_str(), f->health, f->monster.health);
			lines.push_back(text);
		}
		if (engine->heroDead())
			lines.push_back("You have died.  F9 loads a saved game.");
		else if (clock < messageEnd)
			lines.push_back(message);
		return lines;
	}

	/// Take over who the room's code has put where.
	void syncPeople() {
		std::vector<Person> now;
		for (size_t i = 0; !onMap && assets->hasRgd && i < engine->people().size(); i++) {
			const RoomPerson &r = engine->people()[i];
			const GameActor &a = game->actors()[r.actor - 1];
			Person p;
			if (r.hidden || !a.present || !game->actorPlace(r.actor, p.pos, &p.yaw))
				continue;
			p.index = i;
			p.objId = (uint32_t)r.model;
			p.model = actors->model(p.objId);
			if (!p.model || !actors->anim(p.objId * 100))
				continue;
			// the dragon's model is made in feet, the other characters' in inches (where the original sets its scale was not found)
			p.unitsPerFoot = (r.scale ? 1 / r.scale : r.model == 100 ? 1 : 12) / (r.size > 0 ? r.size : 1);
			p.clickable = !r.scale || r.tree;   // a prop nothing is said about leaves the clicks to the scene
			p.opacity = engine->opacity(r);
			p.hidden = r.hiddenParts();
			p.tint = engine->tint(r);
			if (!engine->posed(r, p.posedAnim, p.posedFrame))
				p.posedAnim = 0;
			p.actor = r.actor;
			p.name = r.name;
			p.inSight = false;
			for (size_t k = 0; k < people.size(); k++)
				if (people[k].actor == p.actor)
					p.inSight = people[k].inSight;
			now.push_back(p);
		}
		if (!onMap && engine->heroActor()) {   // drawn while there is a fight
			Person p;
			p.index = kHeroPerson;
			p.objId = engine->heroModel();
			p.model = actors->model(p.objId);
			p.actor = engine->heroActor();
			p.inSight = false;
			for (size_t k = 0; k < people.size(); k++)
				if (people[k].actor == p.actor)
					p.inSight = people[k].inSight;
			if (p.model && game->actorPlace(p.actor, p.pos, &p.yaw))
				now.push_back(p);
		}
		people.swap(now);
	}

	/// A graphic the room's code has made, NULL if there is none of that number.
	const GraImage *graphic(uint32_t id) {
		std::map<uint32_t, std::unique_ptr<GraImage> >::iterator it = graphics.find(id);
		if (it != graphics.end())
			return it->second.get();
		std::unique_ptr<GraImage> g(new GraImage());
		const SpkEntry *e = spkFindId(&cdn, 2, id);
		uint8_t *data = e ? spkRead(&cdn, e) : NULL;
		// room graphics are stored by columns, the close-ups (130000 up) by rows like any picture
		const bool columns = id < 130000 || id >= 200000;
		if (!data || !graDecode(data, e->size, *g, columns) || g->frames.empty() || g->frames[0].subs.empty())
			g.reset();
		free(data);
		return (graphics[id] = std::move(g)).get();
	}

	/// The graphics the room has put into this view, besides the patches it carries: the changed states of the room.
	std::vector<std::pair<const GraImage *, uint32_t> > shownGraphics() {
		std::vector<std::pair<const GraImage *, uint32_t> > list;
		const uint32_t id = panos[index], first = id / 10 * 1000 + 100 * (id % 10);
		if (!onMap && engine->inRoom() && (uint32_t)engine->room() == id / 10) {
			const std::vector<RoomEngine::ShownPicture> pictures = engine->shownPictures(id % 10);
			for (size_t i = 0; i < pictures.size(); i++) {
				const GraImage *gra = graphic(pictures[i].graphic);
				if (!gra)
					continue;
				const uint32_t n = (uint32_t)gra->frames[0].subs.size();
				const uint32_t sub = pictures[i].sub < 0 ? n - 1 : std::min((uint32_t)pictures[i].sub, n - 1);
				list.push_back(std::make_pair(gra, sub));
			}
		}
		for (size_t i = 0; !onMap && i < game->graphics().size(); i++) {
			const GameGraphic &g = game->graphics()[i];
			if (!g.id || !g.attached || !g.shown || (g.id >= first && g.id < first + patches.size()))
				continue;
			if (g.id / 1000 == id / 10 && g.id % 1000 / 100 != id % 10)
				continue;   // made for another view
			const GraImage *gra = graphic(g.id);
			if (!gra)
				continue;
			const uint32_t n = (uint32_t)gra->frames[0].subs.size(), delay = gra->frames[0].delay ? gra->frames[0].delay : 100;
			uint32_t sub = std::min(g.sub, n - 1);
			if (g.animate) {
				const uint32_t step = (game->now() - g.startMs) / delay;
				sub = g.once ? std::min(step, n - 1) : step % n;
				if (g.reverse)
					sub = n - 1 - sub;
			}
			list.push_back(std::make_pair(gra, sub));
		}
		return list;
	}

	/// The walking animation of a model, if it has one (the one named WALK... before one that only contains the word).
	bool walkCycle(uint32_t model, uint32_t *id, double *speed) {
		const MdlModel *mdl = actors->model(model);
		const AnmAnim *found = NULL;
		for (uint32_t n = 0; mdl && n < 100; n++) {
			const AnmAnim *a = actors->anim(model * 100 + n);
			if (!a)
				continue;
			const size_t at = a->name.find("WALK");
			if (at == std::string::npos || (found && at != 0))
				continue;
			found = a;
			*id = model * 100 + n;
			if (at == 0)
				break;
		}
		if (!found)
			return false;
		*speed = anmGroundSpeed(*mdl, *found);
		if (*speed < 1 || *speed > 12)
			*speed = game->walkSpeed;
		return true;
	}

	/// The animation a character is in and the frame of it.
	const AnmAnim *poseOf(const Person &p, uint32_t &frame) const {
		const GameActor &a = game->actors()[p.actor - 1];
		const AnmAnim *anim = actors->anim(p.posedAnim ? p.posedAnim : a.walking ? a.walkAnim : a.anim);
		if (!anim || anim->numFrames == 0)
			return NULL;
		if (p.posedAnim) {
			frame = std::min<uint32_t>(p.posedFrame, anim->numFrames - 1);
			return anim;
		}
		if (a.walking)
			frame = (game->now() - a.walkStartMs) / (anim->frameMs ? anim->frameMs : 66) % anim->numFrames;
		else
			frame = a.seqOn ? std::min<uint32_t>(a.seq.frame, anim->numFrames - 1) : 0;
		return anim;
	}

	/// Changes whenever the picture of the characters or patches in sight does.
	uint32_t poses() {
		uint32_t sum = 0;
		syncPeople();
		const std::vector<std::pair<const GraImage *, uint32_t> > states = shownGraphics();
		for (size_t i = 0; i < states.size(); i++)
			if (inSight(states[i].first->frames[0]))
				sum = sum * 31 + states[i].second + (uint32_t)(i + 1) * 977;
		if (!onMap)
			for (size_t i = 0; i < patches.size(); i++)
				if (inSight(patches[i].frames[0]))
					sum = sum * 31 + subOf(patches[i]);
		if (!onMap)
			for (size_t i = 0; i < ripples.size(); i++)
				if (inSight(ripples[i].frame())) {
					sum = sum * 31 + clock;
					break;
				}
		if (!onMap && (!game->particles().empty() || !game->fragments().empty() || !game->flyers.empty()))
			sum = sum * 31 + game->now();
		if (!onMap && showPeople)
			for (size_t i = 0; i < people.size(); i++) {
				sum = sum * 31 + people[i].actor + game->actors()[people[i].actor - 1].entrySlot * 64;
				const GameActor &a = game->actors()[people[i].actor - 1];
				sum = sum * 31 + (uint32_t)(people[i].opacity * 255) + (uint32_t)(people[i].hidden ^ people[i].hidden >> 32) * 131;
				sum = sum * 31 + people[i].posedAnim + people[i].posedFrame * 7;
				for (int c = 0; c < 3; c++)
					sum = sum * 31 + (uint32_t)(people[i].tint.ambient[c] * 256) + (uint32_t)(people[i].tint.light[c] * 256) * 65536;
				if (a.walking || a.placed)   // it may walk into sight
					sum = sum * 31 + (uint32_t)(int32_t)(people[i].pos[0] * 16) + (uint32_t)(int32_t)(people[i].pos[1] * 16) * 4096;
				if (people[i].inSight) {
					uint32_t frame = 0;
					if (poseOf(people[i], frame))
						sum = sum * 31 + frame + game->actors()[people[i].actor - 1].anim * 4096;
				}
			}
		return sum;
	}

	/// Index of the character under a screen pixel, -1 none.
	int personAt(int x, int y) {
		if (onMap || !showPeople || x < 0 || y < 0 || x >= kWidth || y >= kHeight)
			return -1;
		if (mask.empty())
			compose();
		const int i = mask.empty() ? -1 : mask[(size_t)y * kWidth + x] - 1;
		return i >= 0 && (people[i].index == kHeroPerson || !engine->clickable(people[i].index)) ? -1 : i;
	}

	/// Turn the view, keeping it inside a panorama that does not go all the way round.
	void turn(double radians) {
		if (onMap)
			return;
		heading += radians;
		PanoCamera cam = assets->camera(heading, kWidth, kHeight);
		const double circumference = 2 * M_PI * cam.ppr;
		if (assets->pano.columns < circumference) {
			const double middle = cam.columnAzimuth(assets->pano.firstColumn + assets->pano.columns / 2.0);
			double limit = assets->pano.columns / cam.ppr / 2 - atan(kWidth / 2.0 / cam.focalX());
			if (limit < 0)
				limit = 0;
			const double off = remainder(heading - middle, 2 * M_PI);
			heading = middle + (off > limit ? limit : off < -limit ? -limit : off);
		}
		renderer->setHeading(heading);
		if (engine)
			engine->setLook(assets->nod.camera, heading);
		mask.clear();
	}

	int nounAt(int x, int y) const {
		if (onMap) {
			double mx, my;
			world->toMap(kWidth, kHeight, x, y, mx, my);
			return world->outlines.hit((int)mx, (int)my);
		}
		return assets->nounAt(assets->camera(heading, kWidth, kHeight), x, y);
	}

	/// A fresh engine state for the view entered; whatever was being said stops.
	void newGame() {
		silence();
		engine->leaveRoom();
		liveRoom = -1;
		closeMenu();
		heard = 0;
		faults = engine->log.size();
		game.reset(new Game());
		game->nav().setCoarsePaths(detail < 50);
		game->animFrames = [this](uint32_t id) -> uint32_t {
			const AnmAnim *a = actors->anim(id);
			return a ? a->numFrames : 1;
		};
		game->walkInfo = [this](uint32_t model, uint32_t *anim, double *speed) {
			return walkCycle(model, anim, speed);
		};
		game->animLengthMs = [this](uint32_t id) -> uint32_t {
			const AnmAnim *a = actors->anim(id);
			return a ? a->numFrames * (a->frameMs ? a->frameMs : 66) : 66;
		};
		game->partCount = [this](uint32_t id) -> int {
			const MdlModel *m = actors->model(id);
			return m ? (int)m->parts.size() : 0;
		};
		attachFlyerPoints(*game, *actors);
		game->actorPoint = [this](int actor, int part, const double offset[3], double out[3]) {
			for (const Person &p : people) {
				uint32_t frame = 0;
				const AnmAnim *a = p.actor == actor && p.model ? poseOf(p, frame) : 0;
				double pos[3], yaw;
				if (a && game->actorPlace(actor, pos, &yaw))
					return modelPoint(*p.model, *a, frame, pos, yaw, p.unitsPerFoot, p.objId != 100, part, offset, out);
			}
			return false;
		};
		if (voices)
			attachVoices(*game, *voices);
		captionEnd = 0;
	}

	void silence() {
		mixer.stop(kVoiceChannel);
	}

	/// Play a recording, if there is one of this name.
	void play(const std::string &name) {
		silence();
		std::shared_ptr<PcmAudio> pcm(new PcmAudio());
		if (audible && voices && voices->decode(name, pcm.get()))
			mixer.play(kVoiceChannel, pcm, 1.0, 0, 0, Mixer::kSpeech);
	}

	/// Collect the recorded lines of a room: its message trees are numbered from the room number up to the next ten.
	void loadRecorded(int room) {
		recorded.clear();
		recordedRoom = room;
		nextRecorded = 0;
		for (int tree = room - room % 10; voices && tree < room - room % 10 + 10; tree++) {
			const SpkEntry *e = spkFindId(&cdn, 5, tree);
			uint8_t *data = e ? spkRead(&cdn, e) : NULL;
			QgmTree t;
			std::string msg;
			if (data && qgmParse(data, e->size, &t, &msg)) {
				for (size_t i = 0; i < t.nodes.size(); i++) {
					const QgmNode &n = t.nodes[i];
					const Recorded line = {n.text, qgmVoiceName('a', tree, n.noun, n.verb, n.cond, n.seq)};
					if (voices->has(line.voice))
						recorded.push_back(line);
				}
			}
			free(data);
		}
	}

	/// Show and play the next recorded line of this room. False if there is none.
	bool talk() {
		const int room = onMap ? WorldMap::kRoom : assets->room;
		if (room != recordedRoom)
			loadRecorded(room);
		if (recorded.empty())
			return false;
		const Recorded &line = recorded[nextRecorded++ % recorded.size()];
		caption = captionLayout(*font, line.text);
		captionEnd = game->now() + voices->durationMs(line.voice) + 300;
		play(line.voice);
		return true;
	}

	/// After something was said (or not): show the newest line until it is over.
	void speak(bool spoke) {
		if (!spoke || game->dialog().empty()) {
			captionEnd = 0;
			return;
		}
		const DialogLine &d = game->dialog().back();
		caption = captionLayout(*font, d.text);
		captionEnd = d.endMs;
		play(d.voice);   // silent unless the line was recorded
	}

	/// For script output: the newest line's recording and its length.
	std::string recording() const {
		const DialogLine &d = lastLine;
		PcmAudio pcm;
		if (!d.hasVoice || !voices || !voices->decode(d.voice, &pcm))
			return " [no recording]";
		char text[64];
		snprintf(text, sizeof text, " [%s, %u ms]", d.voice.c_str(), pcm.durationMs());
		return text;
	}

	/// The hero's statistics, on the console.
	void printHero() const {
		static const char *const kNames[] = {"Strength", "Intelligence", "Agility", "Vitality", "Luck", "Honor", "Offense", "Defense", "Magic",
		                                     "Climbing", "Acrobatics", "Throwing", "Stealth", "Lock Picking", "Pickpocket", "Swimming", "Health", "Stamina", "Mana"
		                                    };
		for (int i = 0; i < 19; i++)
			if (engine->heroStat(i))
				printf("  %s %d\n", kNames[i], engine->heroStat(i));
		printf("  %d drachmas, %d in the bank\n", engine->inventory().money(), engine->bankMoney());
		printf("  carrying %d of %d%s\n", engine->carriedWeight(), engine->carryCapacity(),
		       engine->posture() == 2 ? ", running" : engine->posture() == 7 ? ", sneaking" : "");
	}

	/// For script output.
	void printMenu() const {
		for (size_t i = 0; i < menuItems.size(); i++)
			printf("  menu %zu: %s\n", i, menuItems[i].c_str());
	}

	bool menuOpen() const {
		return !menuItems.empty();
	}

	/// The rows of the pack's menu: a page of what the hero carries, "More" when there is more, "Close".
	std::vector<std::string> packRows() {
		const size_t kRows = 20;
		const std::vector<ItemStack> &carried = engine->inventory().items();
		std::vector<std::string> rows;
		packItems.clear();
		if (packFirst >= carried.size())
			packFirst = 0;
		for (size_t i = packFirst; i < carried.size() && rows.size() < kRows; i++) {
			char count[24] = "";
			if (carried[i].count > 1)
				snprintf(count, sizeof count, " (%d)", carried[i].count);
			rows.push_back(engine->itemName(carried[i].id) + count + (engine->isWorn(carried[i].id) ? "  - in use" : ""));
			packItems.push_back(carried[i].id);
		}
		if (carried.size() > kRows)
			rows.push_back("More...");
		rows.push_back(carried.empty() ? "Close (you carry nothing)" : "Close");
		return rows;
	}

	void openPack() {
		if (menuOpen() || onMap || (engine->inRoom() && engine->locked()))
			return;
		held = 0;
		packOpen = true;
		packFirst = 0;
		captionEnd = 0;
		hear();
	}

	void takeInHand(int item) {
		held = item;
		if (!item)
			return;
		caption = captionLayout(*font, "Using: " + engine->itemName(item) + " - click on something (right click puts it away)");
		captionEnd = game->now() + 3000;
	}

	/// A click with an item in hand.
	void use(int x, int y) {
		const int item = held;
		const int person = personAt(x, y);
		const int noun = nounAt(x, y);
		captionEnd = 0;
		if (combat::spellData(item) && engine->spellLevel(item)) {   // a spell taken from the pack is cast, not used
			if (!castAt(item, x, y)) {
				message = "nothing comes of " + engine->itemName(item) + " there";
				messageEnd = clock + 2500;
			}
			held = 0;
		} else if (person >= 0) {
			engine->useItemOn(people[person].index, item);
		} else if (noun > 0) {
			if (!engine->inRoom() || !engine->useItem(item, noun)) {
				const int tree = engine->contextTree();
				const QgmTree *t = tree ? trees->tree(tree) : NULL;
				if (t)
					game->addTree(tree, *t);
				const size_t before = game->dialog().size();
				game->clickNoun(t ? tree : assets->contextTree, noun, RoomEngine::itemVerb(item));
				if (game->dialog().size() == before)
					game->clickNoun(t ? tree : assets->contextTree, noun, 0xB5);   // the line for any other item
			}
		} else {
			const bool worn = engine->wear(item);
			if (worn || engine->useOnSelf(item)) {
				message = (worn ? "you ready: " : "you take: ") + engine->itemName(item);
				messageEnd = clock + 2500;
			}
			held = 0;
		}
		if (held && !engine->inventory().find(held))
			held = 0;   // used up
		engine->update(0);
		sync();
	}

	void closeMenu() {
		packOpen = false;
		if (engine)
			engine->closeMenu();
		menuItems.clear();
		menuMarked = -1;
	}

	/// The choice under a screen pixel, -1 none.
	int choiceAt(int x, int y) const {
		if (!menuOpen() || x < menuBox.x0 || x >= menuBox.x1 || y < menuBox.y0)
			return -1;
		const int i = (y - menuBox.y0) / font->lineHeight();
		return i < (int)menuItems.size() ? i : -1;
	}

	void choose(int i) {
		captionEnd = 0;
		menuItems.clear();
		if (packOpen) {
			if ((size_t)i < packItems.size()) {
				packOpen = false;
				takeInHand(packItems[i]);
			} else if ((size_t)i == packItems.size() && engine->inventory().items().size() > packItems.size()) {
				packFirst += packItems.size();   // "More"
			} else {
				packOpen = false;
			}
			hear();
			return;
		}
		engine->choose(i);
		engine->update(0);
		sync();
	}

	void click(int x, int y, int verb) {
		if (menuOpen()) {   // a menu takes every click: on a choice, or elsewhere to drop it
			const int choice = choiceAt(x, y);
			if (choice >= 0)
				choose(choice);
			else
				closeMenu();
			return;
		}
		if (!onMap && engine->inRoom() && engine->locked())
			return;   // a scene is playing
		if (held) {
			if (verb == kVerbAct) {
				held = 0;
				captionEnd = 0;
			} else if (!onMap) {
				use(x, y);
			}
			return;
		}
		const int event = verb == kVerbLook ? 9 : 13;
		const int person = personAt(x, y);
		if (!onMap && engine->heroDead())
			return;
		if (!onMap && verb == kVerbAct && engine->aloft()) {   // the floating hero can only look
			sync();
			return;
		}
		if (person >= 0 && verb == kVerbAct) {
			const Foe *f = engine->foe(people[person].index);
			if (f && !f->dead && (f->fighting || !f->monster.side)) {
				attack(person, false);
				return;
			}
		}
		if (person >= 0) {   // in front of everything
			const std::string name = people[person].name;
			const int before = said;
			captionEnd = 0;
			engine->clickPerson(people[person].index, event);
			engine->update(0);
			sync();
			if (said == before && !menuOpen() && !name.empty()) {   // nothing to say: just the name
				caption = captionLayout(*font, name);
				captionEnd = game->now() + 2000;
			}
			return;
		}
		const int noun = nounAt(x, y);
		if (onMap) {
			const MapLocation *l = locationAt(x, y);
			if (l && (verb == kVerbAct || noun <= 0))
				follow(mapWay(*l));
			else if (noun > 0 && verb == kVerbLook) {
				captionEnd = 0;
				game->clickNoun(WorldMap::kTree, noun, verb);
				hear();
			}
			return;
		}
		const int trigger = triggerAt(x, y);
		if (trigger >= 0 && (verb == kVerbAct || noun <= 0)) {
			if (engine->aloft()) {
				sync();
				return;
			}
			const RgdTrigger &t = assets->rgd.triggers[trigger];
			Way w;
			if (t.type != RgdTrigger::kScript) {
				if (triggerWay(t, w) && follow(w))
					return;
			} else if (engine->inRoom()) {
				const bool door = qgRoomSpot(assets->room, kSpotTrigger, t.id) != NULL;
				captionEnd = 0;
				engine->trigger(t.id);
				engine->update(0);
				if (sync() || door)
					return;
			}
		}
		if (noun <= 0)
			return;
		captionEnd = 0;
		if (!engine->inRoom() || !engine->click(noun, verb, event)) {
			// the room leaves it: the scenery line of its context tree
			const int tree = engine->contextTree();
			const QgmTree *t = tree ? trees->tree(tree) : NULL;
			if (t)
				game->addTree(tree, *t);
			game->clickNoun(t ? tree : assets->contextTree, noun, verb);
		}
		engine->update(0);
		sync();
	}

	bool captionShown() const {
		return game->now() < captionEnd;
	}

	std::vector<uint8_t> compose() {
		std::vector<uint8_t> px = mapPicture;
		if (!onMap) {
			for (size_t i = 0; i < patches.size(); i++)
				renderer->setOverlay((int)i, &patches[i], subOf(patches[i]));
			const std::vector<std::pair<const GraImage *, uint32_t> > states = shownGraphics();
			for (size_t i = 0; i < states.size(); i++)
				renderer->setOverlay((int)(patches.size() + i), states[i].first, states[i].second);
			for (size_t i = patches.size() + states.size(); i < overlays; i++)
				renderer->setOverlay((int)i, NULL, 0);
			overlays = patches.size() + states.size();
			renderer->setRipples(detail > 33 ? &ripples : &noRipples, clock);   // the original's threshold
			renderer->beginFrame();
			px = renderer->rgba();
			mask.clear();
			syncPeople();
			if (showPeople && !people.empty())
				drawPeople(px);
			if (engine->inRoom() && engine->heroHas(combat::kJugglingLights))
				drawLights(px);
			if (!game->particles().empty() || !game->fragments().empty() || !game->flyers.empty()) {   // blood, spell flashes and what comes apart
				drawFragments(*game, *actors, *renderer);
				drawParticles(*game, *renderer);
				px = renderer->rgba();
			}
		}
		if (outlines && onMap) {
			drawLocations(px);
		} else if (outlines) {
			drawOutlines(px);
			drawWays(px);
		}
		const bool dead = !onMap && engine->deathScreen();     // its page has the words
		if (captionShown() && !dead) {
			const uint8_t white[3] = {255, 255, 255};
			captionDraw(*font, caption, px, kWidth, kHeight, white);
		}
		const std::vector<std::string> status = menuOpen() || dead ? std::vector<std::string>() : fightLines();
		if (!status.empty()) {
			const uint8_t white[3] = {255, 255, 255};
			captionDraw(*font, menuLayout(*font, status, kHeight), px, kWidth, kHeight, white);
		}
		if (menuOpen()) {
			const uint8_t white[3] = {255, 255, 255}, yellow[3] = {255, 220, 80};
			captionDraw(*font, menuBox, px, kWidth, kHeight, white, menuMarked, yellow);
		}
		return px;
	}

	/// Draw the characters over `px`, noting which pixels each one covers.
	void drawPeople(std::vector<uint8_t> &px) {
		mask.assign((size_t)kWidth * kHeight, 0);
		for (size_t n = 0; n < 2 * people.size(); n++) {     // those that show through after the rest
			const size_t i = n % people.size();
			Person &p = people[i];
			if ((p.opacity < 1) != (n >= people.size()))
				continue;
			p.inSight = false;
			uint32_t frame = 0;
			const AnmAnim *anim = poseOf(p, frame);
			if (!anim)
				continue;
			// the dragon rises off the ground in its animations, so its lowest point is not held to the floor
			renderer->drawModel(*p.model, *anim, frame, p.pos, p.yaw, p.unitsPerFoot, -1, 0, p.objId != 100, p.opacity, p.hidden, p.tint);
			const std::vector<uint8_t> &now = renderer->rgba();
			for (size_t k = 0; k < mask.size(); k++)
				if (memcmp(&now[4 * k], &px[4 * k], 4)) {
					p.inSight = true;
					if (p.clickable)
						mask[k] = (uint8_t)(i + 1);
					memcpy(&px[4 * k], &now[4 * k], 4);
				}
		}
	}

	/// Juggling Lights: the hero is not drawn, so the lights circle before the eyes (the port's picture of it).
	void drawLights(std::vector<uint8_t> &px) const {
		static const uint8_t kColors[5][3] = {{255, 90, 90}, {255, 200, 80}, {120, 255, 120}, {100, 180, 255}, {220, 130, 255}};
		const int kRadius = 7;
		for (int i = 0; i < 5; i++) {
			const double a = clock / 350.0 + i * 2 * M_PI / 5;
			const int cx = kWidth / 2 + (int)(90 * cos(a)), cy = kHeight * 2 / 3 + (int)(28 * sin(a) + 12 * sin(3 * a));
			for (int y = std::max(0, cy - kRadius); y <= std::min(kHeight - 1, cy + kRadius); y++)
				for (int x = std::max(0, cx - kRadius); x <= std::min(kWidth - 1, cx + kRadius); x++) {
					const double away = sqrt((double)((x - cx) * (x - cx) + (y - cy) * (y - cy))) / kRadius;
					if (away >= 1)
						continue;
					uint8_t *p = &px[4 * ((size_t)y * kWidth + x)];
					for (int c = 0; c < 3; c++)
						p[c] = (uint8_t)std::min(255.0, p[c] + (1 - away) * (1 - away) * kColors[i][c] * 1.6);
				}
		}
	}

	void drawLocations(std::vector<uint8_t> &px) const {
		const uint8_t color[3] = {255, 64, 64}, text[3] = {255, 255, 160};
		for (size_t i = 0; i < WorldMap::locations().size(); i++) {
			const MapRegion *r = world->region(WorldMap::locations()[i].region);
			if (!r)
				continue;
			const size_t n = r->poly.size() / 2;
			double sx = 0, sy = 0;
			for (size_t a = 0; a < n; a++) {
				const size_t b = (a + 1) % n;
				double x0, y0, x1, y1;
				world->toScreen(kWidth, kHeight, r->poly[2 * a], r->poly[2 * a + 1], x0, y0);
				world->toScreen(kWidth, kHeight, r->poly[2 * b], r->poly[2 * b + 1], x1, y1);
				drawLine(px, x0, y0, x1, y1, color);
				sx += x0 / n;
				sy += y0 / n;
			}
			font->draw(px, kWidth, kHeight, (int)sx + 6, (int)sy + 4, std::to_string(WorldMap::locations()[i].room), text);
		}
	}

	void drawWays(std::vector<uint8_t> &px) const {
		const uint8_t color[3] = {255, 255, 160};
		const std::vector<Way> list = ways();
		for (size_t i = 0; i < list.size(); i++) {
			const std::string line = std::to_string(i + 1) + ": " + describe(list[i]);
			font->draw(px, kWidth, kHeight, 8, kHeight - 8 - (int)(list.size() - 1 - i) * font->lineHeight(), line, color);
		}
	}

	void drawOutlines(std::vector<uint8_t> &px) const {
		static const uint8_t colors[4][3] = {{64, 255, 64}, {255, 224, 0}, {160, 160, 160}, {96, 160, 255}};   // by trigger type, then doors
		const PanoCamera cam = assets->camera(heading, kWidth, kHeight);
		for (size_t i = 0; i < assets->rgd.triggers.size(); i++) {
			if (!assets->triggerActive(i))
				continue;
			const std::vector<double> q = assets->triggerOutline(cam, i);
			const size_t n = q.size() / 2;
			const RgdTrigger &t = assets->rgd.triggers[i];
			const bool door = t.type == RgdTrigger::kScript && qgRoomSpot(assets->room, kSpotTrigger, t.id);
			for (size_t a = 0; a < n; a++) {
				const size_t b = (a + 1) % n;
				drawLine(px, q[2 * a], q[2 * a + 1], q[2 * b], q[2 * b + 1], colors[door ? 3 : t.type]);
			}
		}
	}

	static void drawLine(std::vector<uint8_t> &px, double x0, double y0, double x1, double y1, const uint8_t *color) {
		// clip to the screen first: corners near the camera project far outside it
		const double dx = x1 - x0, dy = y1 - y0;
		const double p[4] = {-dx, dx, -dy, dy}, q[4] = {x0, kWidth - 1 - x0, y0, kHeight - 1 - y0};
		double from = 0, to = 1;
		for (int k = 0; k < 4; k++) {
			if (p[k] == 0) {
				if (q[k] < 0)
					return;
			} else if (p[k] < 0) {
				from = std::max(from, q[k] / p[k]);
			} else {
				to = std::min(to, q[k] / p[k]);
			}
		}
		if (from > to)
			return;
		const int steps = 1 + (int)((to - from) * std::max(fabs(dx), fabs(dy)));
		for (int s = 0; s <= steps; s++) {
			const double t = from + (to - from) * s / steps;
			uint8_t *d = &px[4 * ((size_t)(y0 + t * dy + 0.5) * kWidth + (size_t)(x0 + t * dx + 0.5))];
			for (int c = 0; c < 3; c++)
				d[c] = color[c];
		}
	}
};

bool runScript(Viewer &v, const std::string &script) {
	for (size_t pos = 0; pos < script.size();) {
		size_t end = script.find(';', pos);
		if (end == std::string::npos)
			end = script.size();
		const std::string cmd = script.substr(pos, end - pos);
		pos = end + 1;
		char word[16] = "", file[512] = "";
		int x = 0, y = 0, item = 0;
		double deg = 0;
		if (sscanf(cmd.c_str(), "%15s", word) != 1)
			continue;
		if (v.engine->panel() && !v.frontActive)
			v.showRoomPanel();
		// the menus: "press x y" clicks, "key escape|enter|up|down|left|right|back", "type text", "wait ms"
		if (!strcmp(word, "film") && sscanf(cmd.c_str(), "%*s %d", &x) == 1) {   // as a room would play one
			if (v.front && !v.frontActive && v.front->showFilm(x))
				v.frontActive = true;
			continue;
		}
		if (!strcmp(word, "panel") || !strcmp(word, "sheet")) {
			v.openPanel(word[0] == 's');
			continue;
		}
		if (!strcmp(word, "point") && v.frontActive && sscanf(cmd.c_str(), "%*s %d %d", &x, &y) == 2) {   // rest the mouse there
			v.front->mouseMove(x, y);
			v.frontStep(50);
			continue;
		}
		if (!strcmp(word, "press") && sscanf(cmd.c_str(), "%*s %d %d", &x, &y) == 2) {
			if (v.frontActive) {
				v.front->mouseMove(x, y);
				v.front->mouseDown(x, y);
				v.front->mouseUp(x, y);
				v.frontStep(0);
			} else {
				v.barClick(x, y);
				v.printMenu();
			}
			continue;
		}
		if (v.frontActive) {
			if (!strcmp(word, "key") && sscanf(cmd.c_str(), "%*s %511s", file) == 1) {
				const std::string k = file;
				v.front->key(k == "escape" ? (int)FrontEnd::kEscape : k == "enter" ? (int)FrontEnd::kEnter : k == "back" ? (int)FrontEnd::kErase :
				             k == "up" ? (int)FrontEnd::kUp : k == "down" ? (int)FrontEnd::kDown : k == "left" ? (int)FrontEnd::kLeft : (int)FrontEnd::kRight);
				v.frontStep(0);
				continue;
			}
			if (!strcmp(word, "type") && sscanf(cmd.c_str(), "%*s %511[^\n]", file) == 1) {
				for (const char *c = file; *c && v.frontActive; c++) {
					v.front->key((unsigned char) * c);
					v.frontStep(0);   // a page takes one key at a time
				}
				continue;
			}
			if (!strcmp(word, "wait") && sscanf(cmd.c_str(), "%*s %lf", &deg) == 1) {
				for (double ms = 0; ms < deg && v.frontActive; ms += 50) {
					v.front->compose();   // as the window would
					v.frontStep(50);
					if (v.recordSound)
						v.record(50);
				}
				continue;
			}
			if (strcmp(word, "shot")) {
				fprintf(stderr, "a menu is up: %s\n", cmd.c_str());
				return false;
			}
		}
		if (!strcmp(word, "goto") && sscanf(cmd.c_str(), "%*s %d", &x) == 1) {   // go to a room, keeping what has been set
			y = 0;
			sscanf(cmd.c_str(), "%*s %*d %d", &y);                            // at this entry point
			const Way w = {x, 0, y, false, true};
			printf("goto %d entry %d: %s\n", x, y, v.follow(w) ? "there" : "no such room");
			v.sync();
			continue;
		}
		if (!strcmp(word, "flag") && sscanf(cmd.c_str(), "%*s %d", &x) == 1) {   // set a story flag
			v.engine->setFlag(x, true);
			continue;
		}
		if (!strcmp(word, "day") && sscanf(cmd.c_str(), "%*s %d", &x) == 1) {   // go on to a later day
			v.engine->setDay(x);
			continue;
		}
		if (!strcmp(word, "noun") && sscanf(cmd.c_str(), "%*s %d", &x) == 1) {   // act on a noun that is not on the screen
			const bool taken = v.engine->click(x, kVerbAct, 13);
			v.engine->update(0);
			v.sync();
			printf("noun %d: %s%s\n", x, taken ? "taken" : "left", v.engine->panel() ? ", a page" : "");
			continue;
		}
		if ((!strcmp(word, "look") || !strcmp(word, "act")) && sscanf(cmd.c_str(), "%*s %d %d", &x, &y) == 2) {
			const int said = v.said;
			const int noun = v.nounAt(x, y);
			const int trigger = v.triggerAt(x, y);
			const std::string spot = trigger >= 0 ? v.describe(v.assets->rgd.triggers[trigger]) : "";
			const std::pair<size_t, double> from = v.place();
			const int person = v.personAt(x, y);
			const std::string who = person < 0 ? "" : v.people[person].name.empty() ? "someone" : v.people[person].name;
			const bool locked = !v.onMap && v.engine->locked();
			v.click(x, y, word[0] == 'l' ? kVerbLook : kVerbAct);
			const std::string line = v.said > said ? v.lastLine.text + v.recording() : std::string("(nothing)");
			if (person >= 0) {
				printf("%s %d %d: %s: %s\n", word, x, y, who.c_str(), line.c_str());
				v.printMenu();
			} else if (v.place().first != from.first && v.onMap)
				printf("%s %d %d: went to the world map\n", word, x, y);
			else if (v.place().first != from.first)
				printf("%s %d %d: went to view %u\n", word, x, y, v.panos[v.index]);
			else {
				printf("%s %d %d: noun %d%s%s: %s%s\n", word, x, y, noun, spot.empty() ? "" : ", spot ", spot.c_str(), line.c_str(),
				       locked ? " (input locked)" : "");
				v.printMenu();
			}
		} else if (!strcmp(word, "exits")) {
			const PanoCamera cam = v.assets->camera(v.heading, kWidth, kHeight);
			for (size_t i = 0; i < v.assets->rgd.triggers.size(); i++) {
				const std::vector<double> q = v.assets->triggerOutline(cam, i);
				double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
				for (size_t k = 0; k + 1 < q.size(); k += 2) {
					x0 = std::min(x0, q[k]);
					x1 = std::max(x1, q[k]);
					y0 = std::min(y0, q[k + 1]);
					y1 = std::max(y1, q[k + 1]);
				}
				printf("trigger %zu: %s", i, v.describe(v.assets->rgd.triggers[i]).c_str());
				if (q.empty())
					printf(" (behind)\n");
				else
					printf(" x %.0f..%.0f y %.0f..%.0f\n", x0, x1, y0, y1);
			}
		} else if (!strcmp(word, "face") && sscanf(cmd.c_str(), "%*s %d", &x) == 1 && x >= 0 && (size_t)x < v.assets->rgd.triggers.size()) {
			v.faceTrigger(x);
		} else if (!strcmp(word, "picture") && sscanf(cmd.c_str(), "%*s %d", &x) == 1) {
			const GraImage *gra = v.graphic((uint32_t)x);
			if (gra)
				v.faceGraphic(gra->frames[0]);
			printf("picture %d: %s\n", x, gra ? "faced" : "no such graphic");
		} else if (!strcmp(word, "take") && sscanf(cmd.c_str(), "%*s %d", &x) == 1) {
			const bool went = v.take(x);
			printf("take %d: %s %u\n", x, went ? "now in view" : "stayed in view", v.panos[v.index]);
		} else if (!strcmp(word, "spot") && sscanf(cmd.c_str(), "%*s %d", &x) == 1) {   // the hero steps on a room's script spot
			v.engine->trigger(x);
			v.engine->update(0);
			v.sync();
			printf("spot %d\n", x);
		} else if (!strcmp(word, "back")) {
			const bool went = v.back();
			if (went && v.onMap)
				printf("back: now on the world map\n");
			else
				printf("back: %s %u\n", went ? "now in view" : "stayed in view", v.panos[v.index]);
		} else if (!strcmp(word, "outlines")) {
			v.outlines = !v.outlines;
		} else if (!strcmp(word, "turn") && sscanf(cmd.c_str(), "%*s %lf", &deg) == 1) {
			v.turn(deg * M_PI / 180);
		} else if (!strcmp(word, "next")) {
			if (!v.enter((v.index + 1) % v.panos.size()))
				return false;
			printf("view %u\n", v.panos[v.index]);
		} else if (!strcmp(word, "wait") && sscanf(cmd.c_str(), "%*s %lf", &deg) == 1) {
			const std::pair<size_t, double> from = v.place();
			const int said = v.said;
			const bool menu = v.menuOpen();
			for (double ms = 0; ms < deg && !v.frontActive; ms += 50) {   // in the window's timer steps
				v.advance(50);
			}
			if (v.said > said)
				printf("wait: %s%s\n", v.lastLine.text.c_str(), v.recording().c_str());
			if (!menu)
				v.printMenu();
			if (v.place().first != from.first)
				printf("wait: now %s %u\n", v.onMap ? "on the world map, from view" : "in view", v.panos[v.index]);
		} else if (!strcmp(word, "person") && sscanf(cmd.c_str(), "%*s %d", &x) == 1 && x >= 0 && (size_t)x < v.people.size()) {
			// act on (or look at) one of `who`, in sight or not
			v.compose();
			const int said = v.said;
			v.engine->clickPerson(v.people[x].index, strstr(cmd.c_str(), "look") ? 9 : 13);
			v.engine->update(0);
			v.sync();
			printf("person %d: %s\n", x, v.said > said ? (v.lastLine.text + v.recording()).c_str() : "(nothing)");
			v.printMenu();
		} else if (!strcmp(word, "choose") && sscanf(cmd.c_str(), "%*s %d", &x) == 1 && x >= 0 && x < (int)v.menuItems.size()) {
			const std::string label = v.menuItems[x];
			const int said = v.said;
			v.choose(x);
			const std::string line = v.said > said ? v.lastLine.text + v.recording() : std::string("(nothing)");
			printf("choose %d (%s): %s\n", x, label.c_str(), line.c_str());
			v.printMenu();
		} else if (!strcmp(word, "who")) {
			v.compose();
			for (size_t i = 0; i < v.people.size(); i++) {
				int x0 = kWidth, y0 = kHeight, x1 = -1, y1 = -1;
				for (size_t k = 0; k < v.mask.size(); k++)
					if (v.mask[k] == i + 1) {
						x0 = std::min(x0, (int)(k % kWidth));
						x1 = std::max(x1, (int)(k % kWidth));
						y0 = std::min(y0, (int)(k / kWidth));
						y1 = std::max(y1, (int)(k / kWidth));
					}
				printf("who %zu: %s", i, v.people[i].name.empty() ? "(unnamed)" : v.people[i].name.c_str());
				uint32_t frame = 0;
				const AnmAnim *anim = v.poseOf(v.people[i], frame);
				printf(" [%u %s frame %u]", v.people[i].objId, anim ? anim->name.c_str() : "?", frame);
				if (v.game->actors()[v.people[i].actor - 1].walking)
					printf(" walking at %.1f %.1f", v.people[i].pos[0], v.people[i].pos[1]);
				if (x1 < 0)
					printf(" (not in sight)\n");
				else
					printf(" x %d..%d y %d..%d\n", x0, x1, y0, y1);
			}
		} else if (!strcmp(word, "face") && sscanf(cmd.c_str(), "%*s who %d", &x) == 1 && x >= 0 && (size_t)x < v.people.size()) {
			v.face(v.people[x].pos);
		} else if (!strcmp(word, "sounds")) {
			printf("sounds: music track %d;", v.engine->musicTrack());
			for (uint32_t id : v.engine->playingSounds())
				printf(" %u%s", id, v.trees->sound(id) ? "" : " (missing)");
			printf("; %zu mixer channels\n", v.mixer.playingCount());
		} else if (!strcmp(word, "money") && sscanf(cmd.c_str(), "%*s %d", &x) == 1) {
			v.engine->inventory().add(Inventory::kDrachmas, x);
			printf("money: %d drachmas\n", v.engine->inventory().money());
		} else if (!strcmp(word, "wear") && sscanf(cmd.c_str(), "%*s %x", (unsigned *)&x) == 1) {
			printf("wear: item %X %s\n", x, v.engine->wear(x) ? "readied" : "not carried");
		} else if (!strcmp(word, "give") && sscanf(cmd.c_str(), "%*s %x", (unsigned *)&x) == 1) {
			v.engine->inventory().add(x, 1);
			printf("give: item %X\n", x);
		} else if (!strcmp(word, "points") && sscanf(cmd.c_str(), "%*s %d", &x) == 1) {
			v.engine->awardPoints(x);
			v.sync();
			printf("points: %d\n", x);
		} else if (!strcmp(word, "poison") && sscanf(cmd.c_str(), "%*s %d %d", &x, &y) == 2) {
			v.engine->poison(x, y);
			v.sync();
			printf("poison: %d by %d\n", x, y);
		} else if (!strcmp(word, "flag") && sscanf(cmd.c_str(), "%*s %x", (unsigned *)&x) == 1) {
			v.engine->setFlag(x, true);
			printf("flag: %X set\n", x);
		} else if ((!strcmp(word, "save") || !strcmp(word, "load")) && sscanf(cmd.c_str(), "%*s %511s", file) == 1) {
			const bool ok = word[0] == 's' ? v.saveGame(file) : v.loadGame(file);
			printf("%s %s: %s\n", word, file, ok ? "done" : "failed");
		} else if (!strcmp(word, "hero")) {
			v.printHero();
		} else if (!strcmp(word, "attack")) {
			x = -1;
			sscanf(cmd.c_str(), "%*s %d", &x);
			const bool second = cmd.find("second") != std::string::npos;
			printf("attack: %s\n", v.attack(x >= 0 && x < (int)v.people.size() ? x : -1, second) ? "going in" : "not possible");
		} else if (!strcmp(word, "cast") && sscanf(cmd.c_str(), "%*s %511s", file) == 1) {
			static const struct {
				const char *name;
				int spell;
			} kNames[] = {
				{"bolt", combat::kForceBolt}, {"flame", combat::kFlameDart}, {"frost", combat::kFrostBite},
				{"lightning", combat::kLightningBall}, {"dazzle", combat::kDazzle}, {"calm", combat::kCalm}, {"hide", combat::kHide},
				{"reversal", combat::kReversal}, {"protect", combat::kProtection}, {"resist", combat::kResistance},
				{"aura", combat::kAura}, {"zap", combat::kZap}, {"whirlwind", combat::kWhirlwind}, {"augment", combat::kAugment},
				{"boom", combat::kBoom}, {"fascinate", combat::kFascination}, {"nuke", combat::kThermonuclear},
				{"dragonfire", combat::kDragonFire}, {"firstaid", combat::kFirstAid}, {"shrink", combat::kShrink},
				{"heal", combat::kHeal}, {"shield", combat::kHonorShield}, {"ward", combat::kMagicWard},
				{"undead", combat::kDestroyUndead}, {"peace", combat::kPeace}, {"strength", combat::kHolyStrength},
				{"awe", combat::kAwe}, {"open", combat::kOpen}, {"fetch", combat::kFetch}, {"trigger", combat::kTrigger},
				{"glide", combat::kGlide}, {"detect", combat::kDetectMagic}, {"levitate", combat::kLevitate},
				{"lights", combat::kJugglingLights}, {"staff", combat::kSummonStaff}
			};
			int spell = 0;
			for (const auto &n : kNames)
				if (!strcmp(file, n.name))
					spell = n.spell;
			x = -1;
			y = -1;
			if (sscanf(cmd.c_str(), "%*s %*s %d %d", &x, &y) == 2)   // at a point of the screen
				printf("cast %s: %s\n", file, spell && v.castAt(spell, x, y) ? "casting" : "not possible");
			else
				printf("cast %s: %s\n", file, spell && v.cast(spell, x >= 0 && x < (int)v.people.size() ? x : -1) ? "casting" : "not possible");
		} else if (!strcmp(word, "throw")) {
			x = -1;
			sscanf(cmd.c_str(), "%*s %d", &x);
			printf("throw: %s\n", v.throwAt(x >= 0 && x < (int)v.people.size() ? x : -1) ? "thrown" : "not possible");
		} else if (!strcmp(word, "nouns")) {   // a point of each thing in view
			std::map<int, std::pair<int, int> > seen;
			std::map<int, int> count;
			for (int py = 8; py < kHeight; py += 16)
				for (int px = 8; px < kWidth; px += 16) {
					const int noun = v.nounAt(px, py);
					if (noun > 0 && !count[noun]++)
						seen[noun] = std::make_pair(px, py);
				}
			printf("nouns:");
			for (const auto &n : seen)
				printf(" %d at %d %d,", n.first, n.second.first, n.second.second);
			printf("\n");
		} else if (!strcmp(word, "spells")) {
			printf("spells:");
			for (int spell : v.engine->knownSpells())
				printf(" %s,", v.engine->itemName(spell).c_str());
			printf("\n");
		} else if (!strcmp(word, "setting") && sscanf(cmd.c_str(), "%*s %511s %d", file, &x) == 2) {
			if (!strcmp(file, "compass"))
				v.compass = x != 0;
			else if (!strcmp(file, "bordered"))
				v.fullScreen = x == 0;
			else if (!strcmp(file, "detail"))
				v.detail = x;
			else if (!strcmp(file, "run"))
				v.engine->setRunsByDefault(x != 0);
		} else if (!strcmp(word, "self")) {
			v.engine->openSelfMenu();
			v.sync();
			v.printMenu();
		} else if (!strcmp(word, "drink")) {
			printf("drink: %s\n", v.drink() ? "taken" : "nothing to take");
		} else if (!strcmp(word, "block")) {
			printf("block: %s\n", v.engine->heroGuard() ? "guard up" : "not possible");
		} else if (!strcmp(word, "dodge")) {
			printf("dodge: %s\n", v.engine->heroDodge(cmd.find("right") == std::string::npos) ? "aside" : "not possible");
		} else if (!strcmp(word, "foes")) {
			v.compose();
			for (size_t i = 0; i < v.people.size(); i++) {
				const Foe *f = v.people[i].index == kHeroPerson ? NULL : v.engine->foe(v.people[i].index);
				if (v.people[i].index == kHeroPerson)
					printf("foes: %zu the hero at %.1f %.1f\n", i, v.people[i].pos[0], v.people[i].pos[1]);
				else if (f)
					printf("foes: %zu %s [%u] %d/%d%s%s at %.1f %.1f\n", i, v.people[i].name.empty() ? "(unnamed)" : v.people[i].name.c_str(),
					       v.people[i].objId, f->health, f->monster.health, f->fighting ? " fighting" : "", f->dead ? " dead" : "", v.people[i].pos[0],
					       v.people[i].pos[1]);
			}
		} else if (!strcmp(word, "arena")) {
			v.engine->openArena();
		} else if (!strcmp(word, "deeds")) {
			v.engine->openDeeds(0);
		} else if (!strcmp(word, "pack")) {
			v.openPack();
			v.printMenu();
		} else if (!strcmp(word, "use") && sscanf(cmd.c_str(), "%*s %x %d %d", (unsigned *)&item, &x, &y) == 3) {
			const int said = v.said;
			const int person = v.personAt(x, y), noun = v.nounAt(x, y);
			v.takeInHand(item);
			v.click(x, y, kVerbLook);
			printf("use %X %d %d: %s %d: %s\n", item, x, y, person >= 0 ? "person" : "noun", person >= 0 ? person : noun,
			       v.said > said ? (v.lastLine.text + v.recording()).c_str() : "(nothing)");
			v.held = 0;
			v.printMenu();
		} else if (!strcmp(word, "talk")) {
			if (v.talk()) {
				const Recorded &line = v.recorded[(v.nextRecorded - 1) % v.recorded.size()];
				PcmAudio pcm;
				v.voices->decode(line.voice, &pcm);
				printf("talk: %zu of %zu [%s, %u ms] %s\n", (v.nextRecorded - 1) % v.recorded.size() + 1, v.recorded.size(), line.voice.c_str(),
				       pcm.durationMs(), line.text.c_str());
			} else {
				printf("talk: no recorded lines here\n");
			}
		} else if (!strcmp(word, "map")) {
			printf("map: %s\n", v.openMap() ? "shown" : "not available");
		} else if (!strcmp(word, "shot") && sscanf(cmd.c_str(), "%*s %511s", file) == 1) {
			writePng(file, kWidth, kScreenHeight, v.screen());
		} else {
			fprintf(stderr, "bad command: %s\n", cmd.c_str());
			return false;
		}
	}
	return true;
}

#ifdef _WIN32
struct Window {
	Viewer *viewer;
	std::vector<uint8_t> bgra;
	POINT press;
	int lastX;
	bool down, dragged;
	DWORD lastTick;
	WaveOut output;
};

Window g_window;

/// The window title names the view and, over an exit, where it leads.
void retitle(HWND hwnd, int trigger) {
	Viewer &v = *g_window.viewer;
	char title[160];
	if (v.frontActive || !v.assets)
		snprintf(title, sizeof title, "Quest for Glory V");
	else if (v.onMap)
		snprintf(title, sizeof title, "Quest for Glory V - world map");
	else
		snprintf(title, sizeof title, "Quest for Glory V - room %d (view %u)%s%s", v.assets->room, v.panos[v.index], trigger >= 0 ? " - " : "",
		         trigger >= 0 ? v.describe(v.assets->rgd.triggers[trigger]).c_str() : "");
	SetWindowTextA(hwnd, title);
}

void repaint(HWND hwnd) {
	Viewer &v = *g_window.viewer;
	g_window.bgra = v.screen();
	for (size_t i = 0; i + 3 < g_window.bgra.size(); i += 4)
		std::swap(g_window.bgra[i], g_window.bgra[i + 2]);
	InvalidateRect(hwnd, NULL, FALSE);
}

/// After the view changed: repaint it and name it.
void redraw(HWND hwnd) {
	repaint(hwnd);
	retitle(hwnd, -1);
}

/// Move `step` views forwards or backwards, skipping the ones that do not load.
void changeView(HWND hwnd, int step) {
	Viewer &v = *g_window.viewer;
	const size_t n = v.panos.size();
	size_t i = v.index;
	for (size_t tries = 0; tries < n; tries++) {
		i = (i + n + step) % n;
		if (v.enter(i))
			break;
	}
	redraw(hwnd);
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
	Viewer &v = *g_window.viewer;
	int x = GET_X_LPARAM(lparam), y = GET_Y_LPARAM(lparam);
	// a menu, or the bar below the view
	if (v.frontActive) {
		if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP || msg == WM_MOUSEMOVE) {
			if (msg == WM_LBUTTONDOWN)
				v.front->mouseDown(x, y);
			else if (msg == WM_LBUTTONUP)
				v.front->mouseUp(x, y);
			else
				v.front->mouseMove(x, y);
			v.frontStep(0);
			redraw(hwnd);
			return 0;
		}
		if (msg == WM_KEYDOWN) {
			const int key = wparam == VK_ESCAPE ? (int)FrontEnd::kEscape : wparam == VK_RETURN ? (int)FrontEnd::kEnter :
			                wparam == VK_BACK ? (int)FrontEnd::kErase : wparam == VK_UP ? (int)FrontEnd::kUp : wparam == VK_DOWN ? (int)FrontEnd::kDown :
			                wparam == VK_LEFT ? (int)FrontEnd::kLeft : wparam == VK_RIGHT ? (int)FrontEnd::kRight : 0;
			if (key) {
				v.front->key(key);
				v.frontStep(0);
				redraw(hwnd);
			}
			return 0;
		}
		if (msg == WM_CHAR) {
			if (wparam >= ' ' && wparam < 256) {
				v.front->key((int)wparam);
				v.frontStep(0);
				redraw(hwnd);
			}
			return 0;
		}
		if (msg == WM_RBUTTONUP)
			return 0;
		if (msg == WM_SETCURSOR && LOWORD(lparam) == HTCLIENT) {
			SetCursor(LoadCursor(NULL, IDC_ARROW));
			return TRUE;
		}
	} else if ((v.fullScreen ? y >= kHeight : FrontEnd::barAt(x, y, true) != FrontEnd::kBarNothing) &&
	           (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP || msg == WM_RBUTTONUP) && !g_window.down) {
		if (msg == WM_LBUTTONUP) {
			v.barClick(x, y);
			redraw(hwnd);
		}
		return 0;
	}
	const int windowX = x;
	if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP || msg == WM_RBUTTONUP || msg == WM_MOUSEMOVE) {
		if (!v.viewPoint(x, y) && msg == WM_RBUTTONUP)
			return 0;
	}
	switch (msg) {
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC dc = BeginPaint(hwnd, &ps);
		BITMAPINFO bmi = {};
		bmi.bmiHeader.biSize = sizeof bmi.bmiHeader;
		bmi.bmiHeader.biWidth = kWidth;
		bmi.bmiHeader.biHeight = -kScreenHeight;   // top-down
		bmi.bmiHeader.biPlanes = 1;
		bmi.bmiHeader.biBitCount = 32;
		SetDIBitsToDevice(dc, 0, 0, kWidth, kScreenHeight, 0, 0, 0, kScreenHeight, &g_window.bgra[0], &bmi, DIB_RGB_COLORS);
		EndPaint(hwnd, &ps);
		return 0;
	}
	case WM_LBUTTONDOWN:
		g_window.down = true;
		g_window.dragged = false;
		g_window.press.x = windowX;
		g_window.press.y = y;
		g_window.lastX = windowX;
		SetCapture(hwnd);
		return 0;
	case WM_MOUSEMOVE:
		if (v.menuOpen()) {   // mark the choice under the pointer; the view stays put meanwhile
			const int choice = v.choiceAt(x, y);
			if (choice != v.menuMarked) {
				v.menuMarked = choice;
				redraw(hwnd);
			}
			return 0;
		}
		if (g_window.down) {
			if (abs(windowX - g_window.press.x) > 4)
				g_window.dragged = true;
			if (g_window.dragged && windowX != g_window.lastX && !v.onMap) {
				v.turn(-(windowX - g_window.lastX) / v.assets->camera(v.heading, kWidth, kHeight).focalX());
				g_window.lastX = windowX;
				redraw(hwnd);
			}
		}
		return 0;
	case WM_LBUTTONUP:
		if (g_window.down && !g_window.dragged && x >= 0) {
			v.click(x, y, kVerbLook);
			redraw(hwnd);
		}
		g_window.down = false;
		ReleaseCapture();
		return 0;
	case WM_RBUTTONUP:
		v.click(x, y, kVerbAct);
		redraw(hwnd);
		return 0;
	case WM_SETCURSOR:
		if (LOWORD(lparam) == HTCLIENT) {
			POINT p;
			GetCursorPos(&p);
			ScreenToClient(hwnd, &p);
			int px = p.x, py = p.y;
			v.viewPoint(px, py);
			p.x = px;
			p.y = py;
			if (v.menuOpen()) {
				SetCursor(LoadCursor(NULL, v.choiceAt(p.x, p.y) >= 0 ? IDC_HAND : IDC_ARROW));
				return TRUE;
			}
			if (v.onMap) {
				const MapLocation *l = v.locationAt(p.x, p.y);
				if (l) {
					char title[80];
					snprintf(title, sizeof title, "Quest for Glory V - world map - to room %d", l->room);
					SetWindowTextA(hwnd, title);
				} else {
					retitle(hwnd, -1);
				}
				SetCursor(LoadCursor(NULL, l ? IDC_UPARROW : v.nounAt(p.x, p.y) > 0 ? IDC_HAND : IDC_ARROW));
				return TRUE;
			}
			if (v.held) {
				SetCursor(LoadCursor(NULL, IDC_CROSS));
				return TRUE;
			}
			const int person = v.personAt(p.x, p.y);
			if (person >= 0) {
				const std::string title = "Quest for Glory V - " + (v.people[person].name.empty() ? std::string("someone") : v.people[person].name);
				SetWindowTextA(hwnd, title.c_str());
				SetCursor(LoadCursor(NULL, IDC_HAND));
				return TRUE;
			}
			const int trigger = v.triggerAt(p.x, p.y);
			Way w;
			const bool usable = trigger >= 0 && v.triggerWay(v.assets->rgd.triggers[trigger], w);
			retitle(hwnd, trigger);
			SetCursor(LoadCursor(NULL, usable ? IDC_UPARROW : v.nounAt(p.x, p.y) > 0 ? IDC_HAND : IDC_ARROW));
			return TRUE;
		}
		break;
	case WM_KEYDOWN:
		if (wparam == VK_LEFT || wparam == VK_RIGHT) {
			v.turn((wparam == VK_LEFT ? -5 : 5) * M_PI / 180);
			redraw(hwnd);
		} else if (wparam == VK_PRIOR || wparam == VK_NEXT) {
			changeView(hwnd, wparam == VK_PRIOR ? -1 : 1);
		} else if (wparam == 'C') {
			v.showPeople = !v.showPeople;
			redraw(hwnd);
		} else if (wparam == 'T') {
			if (v.talk())
				redraw(hwnd);
		} else if (wparam == 'V') {
			v.audible = !v.audible;
			if (!v.audible)
				v.silence();
		} else if (wparam == VK_F5) {
			printf("save: %s\n", v.saveGame(kSaveFile) ? "done" : "failed");
		} else if (wparam == VK_F9) {
			printf("load: %s\n", v.loadGame(kSaveFile) ? "done" : "failed");
			redraw(hwnd);
		} else if (wparam == 'H') {
			v.printHero();
		} else if (wparam == 'A' || wparam == 'Z') {
			if (v.attack(-1, wparam == 'Z'))
				redraw(hwnd);
		} else if (wparam == 'F' || wparam == 'L' || wparam == 'O') {
			if (v.cast(wparam == 'F' ? combat::kFlameDart : wparam == 'L' ? combat::kLightningBall : combat::kForceBolt, -1))
				redraw(hwnd);
		} else if (wparam == 'P') {
			if (v.cast(combat::kProtection, -1))
				redraw(hwnd);
		} else if (wparam == 'U') {
			v.engine->openSelfMenu();   // walk, run, sneak, rest
			v.sync();
			redraw(hwnd);
		} else if (wparam == 'R') {
			if (v.drink())
				redraw(hwnd);
		} else if (wparam == 'N') {
			v.nextSpell();
			redraw(hwnd);
		} else if (wparam == 'K') {
			POINT p;
			GetCursorPos(&p);
			ScreenToClient(hwnd, &p);
			int px = p.x, py = p.y;
			if (v.viewPoint(px, py) && v.castReady(px, py))
				redraw(hwnd);
		} else if (wparam == 'Y') {
			if (v.throwAt(-1))
				redraw(hwnd);
		} else if (wparam == 'B') {
			v.engine->heroGuard();
		} else if (wparam == 'Q' || wparam == 'E') {
			v.engine->heroDodge(wparam == 'Q');
		} else if (wparam == 'I') {
			if (v.packOpen)
				v.closeMenu();
			else
				v.openPack();
			redraw(hwnd);
		} else if (wparam == VK_ESCAPE && v.held) {
			v.held = 0;
			v.captionEnd = 0;
			redraw(hwnd);
		} else if (wparam == 'S') {
			g_window.output.muted = !g_window.output.muted;
		} else if (wparam == 'G') {
			v.engine->inventory().add(Inventory::kDrachmas, 100);   // to try the shops with
			printf("money: %d drachmas\n", v.engine->inventory().money());
		} else if (wparam == 'M') {
			if (v.openMap())
				redraw(hwnd);
		} else if (wparam == VK_BACK) {
			if (v.back())
				redraw(hwnd);
		} else if (wparam >= '1' && wparam <= '9') {
			if (v.take(wparam - '0'))
				redraw(hwnd);
		} else if (wparam == 'X') {
			v.outlines = !v.outlines;
			redraw(hwnd);
		} else if (wparam == VK_ESCAPE && v.menuOpen()) {
			v.closeMenu();
			redraw(hwnd);
		} else if (wparam == VK_ESCAPE && v.front) {
			v.openPanel(false);
			redraw(hwnd);
		} else if (wparam == VK_ESCAPE) {
			DestroyWindow(hwnd);
		}
		return 0;
	case WM_TIMER: {
		if (wparam == 2) {   // --quit-after
			DestroyWindow(hwnd);
			return 0;
		}
		if (wparam == 3) {   // keep the sound going
			g_window.output.pump(v.mixer);
			return 0;
		}
		const DWORD now = GetTickCount();
		if (v.frontActive) {
			const uint32_t step = std::min<uint32_t>(now - g_window.lastTick, kMaxStep);
			g_window.lastTick = now;
			v.frontStep(step);
			if (v.frontActive && v.front->result() == FrontEnd::kQuit)
				DestroyWindow(hwnd);
			else
				redraw(hwnd);
			return 0;
		}
		if (v.frontActive) {
			redraw(hwnd);
			return 0;
		}
		const bool shown = v.captionShown();
		const uint32_t posed = v.poses();
		const bool changed = v.advance(std::min<uint32_t>(now - g_window.lastTick, kMaxStep));
		g_window.lastTick = now;
		if (changed)
			redraw(hwnd);
		else if (v.poses() != posed || (shown && !v.captionShown()))
			repaint(hwnd);
		return 0;
	}
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcA(hwnd, msg, wparam, lparam);
}

int runWindow(Viewer &v, int quitAfter) {
	g_window.viewer = &v;
	g_window.down = g_window.dragged = false;
	g_window.lastTick = GetTickCount();
	WNDCLASSA wc = {};
	wc.lpfnWndProc = windowProc;
	wc.hInstance = GetModuleHandleA(NULL);
	wc.lpszClassName = "qfg5roomwin";
	RegisterClassA(&wc);
	const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	RECT r = {0, 0, kWidth, kScreenHeight};
	AdjustWindowRect(&r, style, FALSE);
	HWND hwnd = CreateWindowA(wc.lpszClassName, "Quest for Glory V", style, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
	                          NULL, NULL, wc.hInstance, NULL);
	if (!hwnd) {
		fprintf(stderr, "cannot create a window\n");
		return 1;
	}
	redraw(hwnd);
	ShowWindow(hwnd, SW_SHOW);
	SetTimer(hwnd, 1, 50, NULL);
	if (g_window.output.open())
		SetTimer(hwnd, 3, 20, NULL);
	else
		fprintf(stderr, "no sound output\n");
	if (quitAfter > 0)
		SetTimer(hwnd, 2, quitAfter, NULL);
	MSG msg;
	while (GetMessageA(&msg, NULL, 0, 0) > 0) {
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
	g_window.output.close();
	return 0;
}
#endif

} // End of anonymous namespace

int main(int argc, char **argv) {
	std::string dataDir, script, recordPath;
	bool havePano = false, game = false, films = true;
	uint32_t pano = 2100;
	int quitAfter = 0;
	uint32_t heroClass = Hero::kFighter;
	std::string optionsPath;
	std::vector<std::string> chosen;      // options given one by one, over those of the file
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--script") && i + 1 < argc)
			script = argv[++i];
		else if (!strcmp(argv[i], "--class") && i + 1 < argc) {
			const char *name = argv[++i];
			heroClass = !strcmp(name, "mage") ? Hero::kMage : !strcmp(name, "thief") ? Hero::kThief : !strcmp(name, "paladin") ? Hero::kPaladin : Hero::kFighter;
		} else if (!strcmp(argv[i], "--record") && i + 1 < argc)
			recordPath = argv[++i];
		else if (!strcmp(argv[i], "--quit-after") && i + 1 < argc)
			quitAfter = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--game"))
			game = true;
		else if (!strcmp(argv[i], "--no-films"))
			films = false;
		else if (!strcmp(argv[i], "--options") && i + 1 < argc)
			optionsPath = argv[++i];
		else if (!strcmp(argv[i], "--option") && i + 1 < argc)
			chosen.push_back(argv[++i]);
		else if (dataDir.empty())
			dataDir = argv[i];
		else {
			pano = atoi(argv[i]);
			havePano = true;
		}
	}
	if (dataDir.empty()) {
		fprintf(stderr, "usage: roomwin <DATA dir> [panoId] [--game] [--no-films] [--script \"commands\"] [--class fighter|mage|thief|paladin] "
		                "[--record file.wav] [--quit-after ms] [--options file] [--option name=value]\n"
		                "Without a panoId the game starts from the beginning.\n");
		return 2;
	}
	Options options;
	if (!options.load(optionsPath.empty() ? "qfg5-options.ini" : optionsPath) && !optionsPath.empty()) {
		fprintf(stderr, "cannot read %s\n", optionsPath.c_str());
		return 2;
	}
	for (const std::string &line : chosen) {
		std::string err;
		if (!options.set(line, &err)) {
			fprintf(stderr, "%s\n", err.c_str());
			return 2;
		}
	}
	Viewer v;
	v.audible = script.empty() || !recordPath.empty();
	v.recordSound = !recordPath.empty();
	v.echo = !script.empty();
	if (!v.open(dataDir))
		return 1;
	v.engine->setOptions(options);
	v.engine->setScoreFile(kScoreFile);
	if (v.front)
		v.front->setOptions(options);
	v.engine->setHeroClass(heroClass);
	v.showFilms = game || script.empty();
	if (v.front && (game || (!havePano && script.empty()))) {
		// the whole game: films and menu first
		v.frontActive = true;
		v.front->start(films && script.empty());
	} else {
		std::vector<uint32_t>::const_iterator it = std::find(v.panos.begin(), v.panos.end(), pano);
		if (it == v.panos.end()) {
			fprintf(stderr, "no view %u\n", pano);
			return 1;
		}
		if (!v.enter(it - v.panos.begin()))
			return 1;
	}
	if (!script.empty()) {
		bool ok = runScript(v, script);
		if (v.recordSound && !wavWrite(recordPath.c_str(), v.heardSound)) {
			fprintf(stderr, "cannot write %s\n", recordPath.c_str());
			ok = false;
		}
		return ok ? 0 : 1;
	}
	#ifdef _WIN32
	return runWindow(v, quitAfter);
	#else
	fprintf(stderr, "the window needs Windows; use --script\n");
	return 1;
	#endif
}
