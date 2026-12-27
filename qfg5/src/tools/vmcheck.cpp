/*
 * vmcheck: run every room DLL on the port's engine (roomengine.h) and try what a player can do on a first visit - enter it, let it run, look at and
 * use every outlined noun, look at and talk to every character, pick every first menu choice and step into every script spot.
 *
 *   vmcheck <DATA directory> [-v] [-k] [room ...]
 *
 * Reports faults in the interpreted code, how much each room made, and which engine calls did nothing. With -k the story is kept from room to
 * room instead of starting each as a new game, and at the end it is saved, restored and compared.
 */
#include "../roomassets.h"
#include "../rooms.h"
#include "spktrees.h"
#include <string.h>

namespace {

struct Totals {
	int rooms, loaded, faulted, people, menus, choices, clicks, taken, lines, exits, triggers;
};

void settle(RoomEngine &engine, Totals &t, int ms) {
	for (int i = 0; i < ms; i += 100) {
		engine.update(100);
		RoomExitRequest e;
		if (engine.takeExit(&e))
			t.exits++;
	}
}

} // End of anonymous namespace

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: vmcheck <DATA directory> [-v] [-k] [-c class] [room ...]\n");
		return 1;
	}
	const std::string data = argv[1];
	SpkArchive cdn, hdn;
	char err[256];
	if (spkOpen(&cdn, (data + "/CDN.SPK").c_str(), err, sizeof(err)) < 0 || spkOpen(&hdn, (data + "/HDN.SPK").c_str(), err, sizeof(err)) < 0) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	bool verbose = false, keep = false;
	uint32_t heroClass = Hero::kFighter;
	std::vector<int> wanted;
	for (int i = 2; i < argc; i++) {
		if (!strcmp(argv[i], "-v"))
			verbose = true;
		else if (!strcmp(argv[i], "-k"))
			keep = true;
		else if (!strcmp(argv[i], "-c") && i + 1 < argc)
			heroClass = (uint32_t)atoi(argv[++i]);   // 1 fighter, 2 magic user, 4 thief, 8 paladin
		else
			wanted.push_back(atoi(argv[i]));
	}
	// the first view of each room
	std::map<int, uint32_t> rooms;
	for (size_t i = 0; i < cdn.numEntries; i++)
		if (cdn.entries[i].type == 3) {
			const uint32_t pano = cdn.entries[i].id;
			if (!rooms.count(pano / 10) || pano < rooms[pano / 10])
				rooms[pano / 10] = pano;
		}

	SpkTrees trees(&cdn, &hdn);
	RoomEngine engine(&trees);
	engine.traceCalls = verbose;
	engine.setHeroClass(heroClass);
	std::map<std::string, int> ignored;
	Totals t = Totals();
	for (const auto &r : rooms) {
		const int room = r.first;
		if (!wanted.empty()) {
			bool found = false;
			for (size_t i = 0; i < wanted.size(); i++)
				found = found || wanted[i] == room;
			if (!found)
				continue;
		} else if (room == 629) {
			continue;   // a panorama only: not a room of the game (docs/room_trace.md)
		}
		char name[32];
		snprintf(name, sizeof(name), "/../WData/Rooms/Room%03d.dll", qgRoomDllNumber(room));
		std::vector<uint8_t> dll;
		if (!readFile(data + name, &dll))
			continue;
		RoomAssets assets;
		std::string msg;
		if (!assets.load(cdn, r.second, &msg))
			continue;
		t.rooms++;
		if (!keep)
			engine.newGame();
		const SpkEntry *nod = spkFindId(&cdn, 4, r.second);
		uint8_t *nodData = nod ? spkRead(&cdn, nod) : NULL;
		if (nodData)
			engine.setView(nodData, nod->size);
		free(nodData);
		std::unique_ptr<Game> world(new Game());
		if (assets.hasRgd) {
			std::vector<uint8_t> rgd;
			const SpkEntry *e = spkFindId(&cdn, 6, room);
			uint8_t *p = e ? spkRead(&cdn, e) : NULL;
			if (p)
				world->setNav(p, e->size);
			free(p);
		}
		if (!engine.enterRoom(room, dll.data(), dll.size(), world.get(), false, &msg)) {
			printf("room %d: %s\n", room, msg.c_str());
			continue;
		}
		t.loaded++;
		engine.placeHero(0);
		settle(engine, t, 5000);
		std::vector<std::string> log = engine.log;
		const size_t people = engine.people().size();
		t.people += (int)people;

		int menus = 0, choices = 0, taken = 0, clicks = 0;
		for (size_t i = 0; i < people; i++) {
			for (int event = 9; event <= 13; event += 4) {
				engine.closeMenu();
				engine.clickPerson(i, event);
				clicks++;
				settle(engine, t, 20000);
				if (engine.menuOpen()) {
					menus++;
					const size_t count = engine.choices().size();
					choices += (int)count;
					for (size_t c = 0; c < count; c++) {
						if (!engine.menuOpen()) {
							engine.clickPerson(i, event);
							settle(engine, t, 20000);
						}
						if (c < engine.choices().size()) {
							engine.choose(c);
							settle(engine, t, 20000);
						}
						engine.closeMenu();
					}
				}
			}
		}
		std::map<int, bool> nouns;
		for (size_t i = 0; i < assets.ftr.polygons.size(); i++)
			nouns[assets.ftr.polygons[i].id] = true;
		for (const auto &noun : nouns)
			for (int act = 0; act < 2; act++) {
				engine.closeMenu();
				clicks++;
				if (engine.click(noun.first, act ? 4 : 1, act ? 13 : 9))
					taken++;
				settle(engine, t, 3000);
			}
		for (size_t i = 0; assets.hasRgd && i < assets.rgd.triggers.size(); i++) {
			engine.closeMenu();
			engine.trigger(assets.rgd.triggers[i].id);
			t.triggers++;
			settle(engine, t, 3000);
		}
		t.clicks += clicks;
		t.taken += taken;
		t.menus += menus;
		t.choices += choices;
		t.lines += (int)world->dialog().size();
		for (size_t i = 0; i < engine.log.size(); i++)
			if (i >= log.size())
				log.push_back(engine.log[i]);
		if (!log.empty())
			t.faulted++;
		if (verbose || !log.empty()) {
			printf("room %d: %zu people, %d menus, %d choices, %d of %d clicks taken, %zu lines, %zu faults\n", room, people, menus, choices, taken,
			       clicks, world->dialog().size(), log.size());
			for (size_t i = 0; i < log.size() && i < (verbose ? 20u : 3u); i++)
				printf("    %s\n", log[i].c_str());
		}
		for (const auto &c : engine.ignored())
			ignored[c.first] = c.second;
		engine.leaveRoom();
	}
	printf("%d rooms, %d loaded, %d with faults; %d characters, %d menus with %d choices; %d of %d clicks taken, %d script spots, %d room changes, %d lines\n",
	       t.rooms, t.loaded, t.faulted, t.people, t.menus, t.choices, t.taken, t.clicks, t.triggers, t.exits, t.lines);
	if (keep) {
		int set = 0;
		for (int i = 0; i < 32 * 24; i++)
			set += engine.flag(i) ? 1 : 0;
		const std::vector<uint8_t> saved = engine.saveState();
		engine.newGame();
		const bool restored = engine.restoreState(saved) && engine.saveState() == saved;
		printf("story: %d flags set, %zu bytes saved, %s\n", set, saved.size(), restored ? "restored intact" : "NOT restored");
	}
	if (verbose)
		for (const auto &c : ignored)
			printf("  ignored %7d  %s\n", c.second, c.first.c_str());
	return 0;
}
