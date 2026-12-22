// roomwin <DATA dir> [panoId] [--script "commands"] [--quit-after ms]
//
// A window on the room views: left click looks, right click acts (the caption shows the line the engine would speak), arrows or dragging turn,
// Page Up / Page Down change the view, V turns the voice off and on, Esc quits. Room scripts are not run. Of the graphics laid over the
// views, the looping patches (water, fires, torches, flags) are animated and water ripples; those that show a changed state of the room are not
// drawn.
// The characters a room places on a first visit stand where it puts them, posed and animated by their class sequences (C hides them); clicking
// one speaks its look line (left) or what talking to it says first (right), or else names it. Talking can open a conversation menu: click a
// choice; a click elsewhere or Escape drops the menu.
// Lines with a recording (CDA.SPK) are spoken. The game has next to none for looking and acting, so T plays the recorded lines of the room's
// message trees one after another (the characters' dialogue).
//
// Exits and view switches (the polygons the hero walks into) are followed by right clicking them, or left clicking where there is no noun; so
// are the doors the room's script opens, where it is known which spot or noun does it. X outlines the polygons (green = another room, yellow =
// another view, blue = a script spot that changes rooms, grey = any other script spot) and lists the ways out, including every room the
// room's code can change to; the number keys take them, which also reaches the ones that cannot be clicked. Backspace returns to where you
// came from.
//
// Exits to the world map (and the M key) show it: left click looks at a landmark, right click (or left where there is nothing to look at) goes
// to a location; X marks the locations.
//
// --script runs without a window: commands separated by ';' are "look x y", "act x y", "turn degrees", "next", "shot file.png",
// "who" (the characters), "choose n" (from a conversation menu), "wait ms", "talk" (the next recorded line), "exits" (list the triggers), "face n" (turn towards trigger n), "take n" (way out n), "back", "map", "outlines" (toggle).
#include "../audio.h"
#include "../caption.h"
#include "../game.h"
#include "../npcseq.h"
#include "../render.h"
#include "../roomassets.h"
#include "../roomcast.h"
#include "../roomview.h"
#include "../roomexits.h"
#include "../rooms.h"
#include "../spk.h"
#include "../worldmap.h"
#include "pngout.h"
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
	kMapSlack = 16        // map pixels around a location that still count
};

const size_t kOnMap = (size_t) -1;  // a history entry for the world map

/// Somewhere to go from a view.
struct Way {
	int room, view;      ///< destination panorama = room * 10 + view
	int entry;           ///< entry point to face on arrival, -1 none
	bool sameRoom;       ///< a view switch: keep looking the same way
	bool script;         ///< only through the room's script
};

/// A character standing in the view.
struct Person {
	const MdlModel *model;
	uint32_t objId;      // character id = model number
	int actor;           // handle in the view's Game, which runs its animation sequences
	const RoomCharacter *cast;   // what the room's tables say about it
	double pos[3], yaw;
	bool inSight;        // covered any pixel the last time it was drawn
	std::string name;    // empty if the room gives none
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
	std::unique_ptr<Game> game;
	Caption caption;
	uint32_t captionEnd;                  // game clock at which the caption goes away
	double heading;
	bool outlines;
	std::vector<std::pair<size_t, double> > history;   // views left through a way out, with the heading there
	std::unique_ptr<WorldMap> world;                   // NULL if the map data is missing
	std::vector<uint8_t> mapPicture;
	bool onMap;
	SpkArchive cda;                      // the voice archive, open for as long as `voices`
	std::unique_ptr<VoiceBank> voices;   // NULL if it is missing
	std::vector<uint8_t> sound;          // the WAVE image being played
	bool audible;                        // play voices (not in script mode)
	std::vector<Recorded> recorded;      // the recorded lines of the room `recordedRoom`
	int recordedRoom;
	size_t nextRecorded;
	SpkArchive hdnw;                     // models and animations, open for as long as `actors`
	std::unique_ptr<ActorCache> actors;
	QgmTree characterNames;              // tree 199; empty if missing
	std::vector<Person> people;          // the characters of the view
	std::vector<uint8_t> mask;           // per pixel: 1 + index into `people` of the character drawn there, 0 none
	bool showPeople;
	std::vector<GraImage> patches;       // the looping graphics of the view
	std::vector<WaterRipple> ripples;    // its rippling water
	uint32_t clock;                      // for the animations: runs on across rooms
	const RoomMenu *menu;                // the conversation menu on screen, NULL none
	Caption menuBox;                     // its choices
	int menuMarked;                      // the one under the pointer, -1 none

	Viewer() : index(0), captionEnd(0), heading(0), outlines(false), onMap(false), audible(false), recordedRoom(-1), nextRecorded(0), showPeople(true), clock(0), menu(NULL), menuMarked(-1) {
	}

	~Viewer() {
		silence();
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
		SpkArchive hdn;
		if (spkOpen(&hdn, (dataDir + "/HDN.SPK").c_str(), err, sizeof err) >= 0) {
			world.reset(new WorldMap());
			if (world->load(cdn, hdn, &msg))
				mapPicture = world->render(kWidth, kHeight);
			else
				world.reset();
			const SpkEntry *names = spkFindId(&hdn, 5, 199);
			uint8_t *tree = names ? spkRead(&hdn, names) : NULL;
			if (tree && !qgmParse(tree, names->size, &characterNames, &msg))
				characterNames.nodes.clear();
			free(tree);
			spkClose(&hdn);
		}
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
		index = i;
		onMap = false;
		assets = std::move(a);
		renderer.reset(new Renderer(kWidth, kHeight));
		renderer->setRoom(&assets->nod, &assets->pano, assets->zzz.empty() ? NULL : &assets->zzz);
		newGame();
		game->addTree(assets->contextTree, assets->context);
		PanoCamera cam = assets->camera(0, kWidth, kHeight);
		heading = cam.columnAzimuth(assets->pano.firstColumn + assets->pano.columns / 2.0);
		turn(0);
		loadPatches();
		loadWater();
		placePeople();
		speak(game->enterRoom(assets->contextTree));   // the engine speaks this only when a game option is set
		return true;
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
		return world->locationAt(mx, my, kMapSlack);
	}

	static Way mapWay(const MapLocation &l) {
		const Way w = {l.room, l.view, l.entry, false, false};
		return w;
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
		if (w.sameRoom) {
			heading = before;
			turn(0);
		} else if (assets->hasRgd && w.entry >= 0 && (size_t)w.entry < assets->rgd.entries.size()) {
			face(assets->rgd.entries[w.entry].pos);   // look at where the hero comes in
		}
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

	/// Stand the room's characters on their entry points.
	void placePeople() {
		people.clear();
		mask.clear();
		const std::vector<const RoomCharacter *> cast = qgRoomCast(assets->room);
		for (size_t i = 0; i < cast.size(); i++) {
			const int entry = cast[i]->entry;
			if (!assets->hasRgd || entry < 0 || (size_t)entry >= assets->rgd.entries.size())
				continue;
			Person p;
			p.cast = cast[i];
			p.objId = cast[i]->model;
			p.model = actors->model(p.objId);
			if (!p.model || !actors->anim(p.objId * 100))
				continue;
			p.actor = game->spawnActor(p.objId, entry);
			pose(p.actor, *cast[i]);
			for (int k = 0; k < 3; k++)
				p.pos[k] = assets->rgd.entries[entry].pos[k];
			p.yaw = assets->rgd.entries[entry].orientation;
			const QgmNode *n = cast[i]->noun ? qgmFind(characterNames, cast[i]->noun, 4, 1, 1) : NULL;
			p.name = n ? n->text : "";
			p.inSight = false;
			people.push_back(p);
		}
	}

	/// Set a character going as the room does: the sequence it starts, or else the resting one, and the fidget timer.
	void pose(int actor, const RoomCharacter &c) {
		game->setActorPresent(actor, true);
		game->setActorClass(actor, npcSeqClass(c.model));
		if (!(c.state >= 0 && game->seqStart(actor, c.state, c.block)) && !game->seqStart(actor, 0, c.posture))
			game->setActorRest(actor, c.model * 100, 0);
		if (c.wait)
			game->setActorIdleCycle(actor, c.wait, c.active, 0, 0);
	}

	/// The animation a character is in and the frame of it.
	const AnmAnim *poseOf(const Person &p, uint32_t &frame) const {
		const GameActor &a = game->actors()[p.actor - 1];
		const AnmAnim *anim = actors->anim(a.anim);
		if (!anim || anim->numFrames == 0)
			return NULL;
		frame = a.seqOn ? std::min<uint32_t>(a.seq.frame, anim->numFrames - 1) : 0;
		return anim;
	}

	/// Changes whenever the picture of the characters or patches in sight does.
	uint32_t poses() const {
		uint32_t sum = 0;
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
		if (!onMap && showPeople)
			for (size_t i = 0; i < people.size(); i++)
				if (people[i].inSight) {
					uint32_t frame = 0;
					if (poseOf(people[i], frame))
						sum = sum * 31 + frame + game->actors()[people[i].actor - 1].anim * 4096;
				}
		return sum;
	}

	/// Index of the character under a screen pixel, -1 none.
	int personAt(int x, int y) {
		if (onMap || !showPeople || x < 0 || y < 0 || x >= kWidth || y >= kHeight)
			return -1;
		if (mask.empty())
			compose();
		return mask.empty() ? -1 : mask[(size_t)y * kWidth + x] - 1;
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
		closeMenu();
		game.reset(new Game());
		game->animFrames = [this](uint32_t id) -> uint32_t {
			const AnmAnim *a = actors->anim(id);
			return a ? a->numFrames : 1;
		};
		game->animLengthMs = [this](uint32_t id) -> uint32_t {
			const AnmAnim *a = actors->anim(id);
			return a ? a->numFrames * (a->frameMs ? a->frameMs : 66) : 66;
		};
		if (voices)
			attachVoices(*game, *voices);
		captionEnd = 0;
	}

	void silence() {
		#ifdef _WIN32
		if (!sound.empty())
			PlaySoundA(NULL, NULL, 0);
		#endif
		sound.clear();
	}

	/// Play a recording, if there is one of this name.
	void play(const std::string &name) {
		silence();
		PcmAudio pcm;
		if (!audible || !voices || !voices->decode(name, &pcm))
			return;
		sound = wavImage(pcm);
		#ifdef _WIN32
		if (!PlaySoundA((LPCSTR)&sound[0], NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT))
			fprintf(stderr, "cannot play %s\n", name.c_str());
		#endif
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
		const DialogLine &d = game->dialog().back();
		PcmAudio pcm;
		if (!d.hasVoice || !voices || !voices->decode(d.voice, &pcm))
			return " [no recording]";
		char text[64];
		snprintf(text, sizeof text, " [%s, %u ms]", d.voice.c_str(), pcm.durationMs());
		return text;
	}

	/// For script output.
	void printMenu() const {
		for (size_t i = 0; menu && i < menuBox.lines.size(); i++)
			printf("  menu %zu: %s\n", i, menuBox.lines[i].c_str());
	}

	void closeMenu() {
		menu = NULL;
		menuMarked = -1;
	}

	bool loadTree(int id, QgmTree &tree) {
		const SpkEntry *e = spkFindId(&cdn, 5, id);
		uint8_t *data = e ? spkRead(&cdn, e) : NULL;
		std::string msg;
		const bool ok = data && qgmParse(data, e->size, &tree, &msg);
		free(data);
		return ok;
	}

	/// Put a conversation menu on screen, or take it off (index -1).
	void openMenu(int index) {
		closeMenu();
		const RoomMenu *m = qgRoomMenu(index);
		QgmTree tree;
		if (!m || !loadTree(m->tree, tree))
			return;
		std::vector<std::string> items;
		for (int i = 0; i < m->count; i++) {
			const RoomChoice &c = qgRoomChoice(m->first + i);
			const QgmNode *n = qgmFind(tree, c.noun, c.verb, c.cond, 1);
			items.push_back(n ? n->text : "...");
		}
		menu = m;
		menuBox = menuLayout(*font, items, kHeight);
	}

	/// The choice under a screen pixel, -1 none.
	int choiceAt(int x, int y) const {
		if (!menu || x < menuBox.x0 || x >= menuBox.x1 || y < menuBox.y0)
			return -1;
		const int i = (y - menuBox.y0) / font->lineHeight();
		return i < menu->count ? i : -1;
	}

	void choose(int i) {
		const RoomChoice &c = qgRoomChoice(menu->first + i);
		if (say(c.say))
			speak(true);
		else
			captionEnd = 0;
		openMenu(c.next);
	}

	/// Speak a line about a character. False if it has none.
	bool say(const RoomLine &line) {
		QgmTree tree;
		if (!line.tree || !loadTree(line.tree, tree))
			return false;
		game->addTree(line.tree, tree);
		return game->say(line.tree, line.noun, line.verb, line.cond);
	}

	void click(int x, int y, int verb) {
		if (menu) {   // a menu takes every click: on a choice, or elsewhere to drop it
			const int choice = choiceAt(x, y);
			if (choice >= 0)
				choose(choice);
			else
				closeMenu();
			return;
		}
		const int person = personAt(x, y);
		if (person >= 0) {   // in front of everything
			const Person &p = people[person];
			const bool spoke = say(verb == kVerbLook ? p.cast->look : p.cast->talk);
			if (spoke)
				speak(true);
			else
				captionEnd = 0;
			if (verb == kVerbAct)
				openMenu(p.cast->menu);
			if (!spoke && !menu && !p.name.empty()) {   // nothing to say: just the name
				caption = captionLayout(*font, p.name);
				captionEnd = game->now() + 2000;
			}
			return;
		}
		const int noun = nounAt(x, y);
		if (onMap) {
			const MapLocation *l = locationAt(x, y);
			if (l && (verb == kVerbAct || noun <= 0))
				follow(mapWay(*l));
			else if (noun > 0 && verb == kVerbLook)
				speak(game->clickNoun(WorldMap::kTree, noun, verb));
			return;
		}
		const int trigger = triggerAt(x, y);
		Way w;
		if (trigger >= 0 && (verb == kVerbAct || noun <= 0) && triggerWay(assets->rgd.triggers[trigger], w) && follow(w))
			return;
		if (noun > 0 && verb == kVerbAct && spotWay(kSpotNoun, noun, w) && follow(w))
			return;
		if (noun > 0)
			speak(game->clickNoun(assets->contextTree, noun, verb));
	}

	bool captionShown() const {
		return game->now() < captionEnd;
	}

	std::vector<uint8_t> compose() {
		std::vector<uint8_t> px = mapPicture;
		if (!onMap) {
			for (size_t i = 0; i < patches.size(); i++)
				renderer->setOverlay((int)i, &patches[i], subOf(patches[i]));
			renderer->setRipples(&ripples, clock);
			renderer->beginFrame();
			px = renderer->rgba();
			mask.clear();
			if (showPeople && !people.empty())
				drawPeople(px);
		}
		if (outlines && onMap) {
			drawLocations(px);
		} else if (outlines) {
			drawOutlines(px);
			drawWays(px);
		}
		if (captionShown()) {
			const uint8_t white[3] = {255, 255, 255};
			captionDraw(*font, caption, px, kWidth, kHeight, white);
		}
		if (menu) {
			const uint8_t white[3] = {255, 255, 255}, yellow[3] = {255, 220, 80};
			captionDraw(*font, menuBox, px, kWidth, kHeight, white, menuMarked, yellow);
		}
		return px;
	}

	/// Draw the characters over `px`, noting which pixels each one covers.
	void drawPeople(std::vector<uint8_t> &px) {
		mask.assign((size_t)kWidth * kHeight, 0);
		for (size_t i = 0; i < people.size(); i++) {
			Person &p = people[i];
			p.inSight = false;
			uint32_t frame = 0;
			const AnmAnim *anim = poseOf(p, frame);
			if (!anim)
				continue;
			renderer->drawModel(*p.model, *anim, frame, p.pos, p.yaw);
			const std::vector<uint8_t> &now = renderer->rgba();
			for (size_t k = 0; k < mask.size(); k++)
				if (memcmp(&now[4 * k], &px[4 * k], 4)) {
					p.inSight = true;
					mask[k] = (uint8_t)(i + 1);
					memcpy(&px[4 * k], &now[4 * k], 4);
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
		int x = 0, y = 0;
		double deg = 0;
		if (sscanf(cmd.c_str(), "%15s", word) != 1)
			continue;
		if ((!strcmp(word, "look") || !strcmp(word, "act")) && sscanf(cmd.c_str(), "%*s %d %d", &x, &y) == 2) {
			const size_t said = v.game->dialog().size();
			const int noun = v.nounAt(x, y);
			const int trigger = v.triggerAt(x, y);
			const std::string spot = trigger >= 0 ? v.describe(v.assets->rgd.triggers[trigger]) : "";
			const std::pair<size_t, double> from = v.place();
			const int person = v.personAt(x, y);
			const std::string who = person < 0 ? "" : v.people[person].name.empty() ? "someone" : v.people[person].name;
			v.click(x, y, word[0] == 'l' ? kVerbLook : kVerbAct);
			if (person >= 0) {
				printf("%s %d %d: %s: %s%s\n", word, x, y, who.c_str(), v.game->dialog().size() > said ? v.game->dialog().back().text.c_str() : "(nothing)",
				       v.game->dialog().size() > said ? v.recording().c_str() : "");
				v.printMenu();
			} else if (v.place().first != from.first && v.onMap)
				printf("%s %d %d: went to the world map\n", word, x, y);
			else if (v.place().first != from.first)
				printf("%s %d %d: went to view %u\n", word, x, y, v.panos[v.index]);
			else
				printf("%s %d %d: noun %d%s%s: %s%s\n", word, x, y, noun, spot.empty() ? "" : ", spot ", spot.c_str(),
				       v.game->dialog().size() > said ? v.game->dialog().back().text.c_str() : "(nothing)",
				       v.game->dialog().size() > said ? v.recording().c_str() : "");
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
		} else if (!strcmp(word, "take") && sscanf(cmd.c_str(), "%*s %d", &x) == 1) {
			const bool went = v.take(x);
			printf("take %d: %s %u\n", x, went ? "now in view" : "stayed in view", v.panos[v.index]);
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
			for (double ms = 0; ms < deg; ms += 50) {   // in the window's timer steps
				v.game->update(50);
				v.clock += 50;
			}
		} else if (!strcmp(word, "choose") && sscanf(cmd.c_str(), "%*s %d", &x) == 1 && v.menu && x >= 0 && x < v.menu->count) {
			const std::string label = v.menuBox.lines[x];
			const size_t said = v.game->dialog().size();
			v.choose(x);
			printf("choose %d (%s): %s%s\n", x, label.c_str(), v.game->dialog().size() > said ? v.game->dialog().back().text.c_str() : "(nothing)",
			       v.game->dialog().size() > said ? v.recording().c_str() : "");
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
				if (x1 < 0)
					printf(" (not in sight)\n");
				else
					printf(" x %d..%d y %d..%d\n", x0, x1, y0, y1);
			}
		} else if (!strcmp(word, "face") && sscanf(cmd.c_str(), "%*s who %d", &x) == 1 && x >= 0 && (size_t)x < v.people.size()) {
			v.face(v.people[x].pos);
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
			writePng(file, kWidth, kHeight, v.compose());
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
};

Window g_window;

/// The window title names the view and, over an exit, where it leads.
void retitle(HWND hwnd, int trigger) {
	Viewer &v = *g_window.viewer;
	char title[160];
	if (v.onMap)
		snprintf(title, sizeof title, "Quest for Glory V - world map");
	else
		snprintf(title, sizeof title, "Quest for Glory V - room %d (view %u)%s%s", v.assets->room, v.panos[v.index], trigger >= 0 ? " - " : "",
		         trigger >= 0 ? v.describe(v.assets->rgd.triggers[trigger]).c_str() : "");
	SetWindowTextA(hwnd, title);
}

void repaint(HWND hwnd) {
	Viewer &v = *g_window.viewer;
	g_window.bgra = v.compose();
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
	const int x = GET_X_LPARAM(lparam), y = GET_Y_LPARAM(lparam);
	switch (msg) {
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC dc = BeginPaint(hwnd, &ps);
		BITMAPINFO bmi = {};
		bmi.bmiHeader.biSize = sizeof bmi.bmiHeader;
		bmi.bmiHeader.biWidth = kWidth;
		bmi.bmiHeader.biHeight = -kHeight;   // top-down
		bmi.bmiHeader.biPlanes = 1;
		bmi.bmiHeader.biBitCount = 32;
		SetDIBitsToDevice(dc, 0, 0, kWidth, kHeight, 0, 0, 0, kHeight, &g_window.bgra[0], &bmi, DIB_RGB_COLORS);
		EndPaint(hwnd, &ps);
		return 0;
	}
	case WM_LBUTTONDOWN:
		g_window.down = true;
		g_window.dragged = false;
		g_window.press.x = x;
		g_window.press.y = y;
		g_window.lastX = x;
		SetCapture(hwnd);
		return 0;
	case WM_MOUSEMOVE:
		if (v.menu) {   // mark the choice under the pointer; the view stays put meanwhile
			const int choice = v.choiceAt(x, y);
			if (choice != v.menuMarked) {
				v.menuMarked = choice;
				redraw(hwnd);
			}
			return 0;
		}
		if (g_window.down) {
			if (abs(x - g_window.press.x) > 4)
				g_window.dragged = true;
			if (g_window.dragged && x != g_window.lastX && !v.onMap) {
				v.turn(-(x - g_window.lastX) / v.assets->camera(v.heading, kWidth, kHeight).focalX());
				g_window.lastX = x;
				redraw(hwnd);
			}
		}
		return 0;
	case WM_LBUTTONUP:
		if (g_window.down && !g_window.dragged) {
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
			if (v.menu) {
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
		} else if (wparam == VK_ESCAPE && v.menu) {
			v.closeMenu();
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
		const DWORD now = GetTickCount();
		const bool shown = v.captionShown();
		const uint32_t posed = v.poses();
		v.game->update(now - g_window.lastTick);
		v.clock += now - g_window.lastTick;
		g_window.lastTick = now;
		if (v.poses() != posed || (shown && !v.captionShown()))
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
	RECT r = {0, 0, kWidth, kHeight};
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
	if (quitAfter > 0)
		SetTimer(hwnd, 2, quitAfter, NULL);
	MSG msg;
	while (GetMessageA(&msg, NULL, 0, 0) > 0) {
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
	return 0;
}
#endif

} // End of anonymous namespace

int main(int argc, char **argv) {
	std::string dataDir, script;
	uint32_t pano = 2100;
	int quitAfter = 0;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--script") && i + 1 < argc)
			script = argv[++i];
		else if (!strcmp(argv[i], "--quit-after") && i + 1 < argc)
			quitAfter = atoi(argv[++i]);
		else if (dataDir.empty())
			dataDir = argv[i];
		else
			pano = atoi(argv[i]);
	}
	if (dataDir.empty()) {
		fprintf(stderr, "usage: roomwin <DATA dir> [panoId] [--script \"commands\"] [--quit-after ms]\n");
		return 2;
	}
	Viewer v;
	v.audible = script.empty();
	if (!v.open(dataDir))
		return 1;
	std::vector<uint32_t>::const_iterator it = std::find(v.panos.begin(), v.panos.end(), pano);
	if (it == v.panos.end()) {
		fprintf(stderr, "no view %u\n", pano);
		return 1;
	}
	if (!v.enter(it - v.panos.begin()))
		return 1;
	if (!script.empty())
		return runScript(v, script) ? 0 : 1;
	#ifdef _WIN32
	return runWindow(v, quitAfter);
	#else
	fprintf(stderr, "the window needs Windows; use --script\n");
	return 1;
	#endif
}
