// fodtool: inspect Fountain of Dreams data files with the fod library.
//   fodtool <gamedir> maps                      list maps with sizes
//   fodtool <gamedir> render <mapNo> <out.png>  render a map (1-based map number)
//   fodtool <gamedir> script <mapNo> <index>    disassemble one script of a map's bank
//   fodtool <gamedir> items | weapons | professions | enemies
#include "fod/archive.h"
#include "fod/data.h"
#include "fod/gfx.h"
#include "fod/map.h"
#include "fod/script.h"
#include "fod/vm.h"
#include "fod/world.h"
#include "fod/screen.h"
#include "fod/game.h"
#include "fod/combat.h"
#include "fod/progress.h"
#include "fod/creator.h"
#include "fod/lzss.h"
#include "fod/savegame.h"
#include "texthost.h"
#include <memory>
#include <cstdio>
#include <fstream>
#include <set>
#include <iostream>

using namespace fod;

static std::string path(const std::string &dir, const std::string &name) { return dir + "/" + name; }

static Archive openSet(const std::string &dir, int mapNo, const char *kind) {
	const std::string name = std::string(mapFilePrefix(mapNo)) + kind;
	return Archive(path(dir, name), std::string(kind) == "ani" ? 53 : 28);
}



int main(int argc, char **argv) {
	// --video cga|tandy|ega|vga overrides the mode byte of the save for sim, savesim, fightsim and creator
	bool forceVideo = false;
	VideoMode video = VideoMode::Vga;
	for (int i = 1; i + 1 < argc; ++i)
		if (std::string(argv[i]) == "--video") {
			forceVideo = parseVideoMode(argv[i + 1], video);
			for (int k = i; k + 2 < argc; ++k) argv[k] = argv[k + 2];
			argc -= 2;
			break;
		}
	if (argc < 3) {
		std::fprintf(stderr, "usage: fodtool <gamedir> <maps|render|script|items|weapons|professions|enemies> ...\n");
		return 2;
	}
	const std::string dir = argv[1], cmd = argv[2];
	try {
		if (cmd == "maps") {
			for (int n = 1; n <= 28; ++n) {
				Archive a = openSet(dir, n, "map");
				if (!a.has(n - 1)) continue;
				Map m(a.chunk(n - 1));
				std::printf("map %2d (%s) %3dx%-3d monsters=%zu groups=%zu items=%zu encounter=%d%% step=%dmin\n", n,
				            mapFilePrefix(n), m.width(), m.height(), m.monsters().size(), m.groups().size(),
				            m.groundItems().size(), m.encounterPct(), m.minutesPerStep());
			}
		} else if (cmd == "monsters") {   // every single monster: map, index, position, attitude, range, script, name
			for (int n = 1; n <= 31; ++n) {
				std::unique_ptr<Map> m;
				try { m = std::make_unique<Map>(openSet(dir, n, "map").chunk(n - 1)); } catch (const std::exception &) { continue; }
				for (size_t i = 0; i < m->monsters().size(); ++i) {
					const Monster &o = m->monsters()[i];
					std::printf("%d %zu %d %d %u %u %u %s\n", n, i, o.x(), o.y(), o.raw[0x5D], o.raw[0x5F], unsigned(o.script()), o.name().c_str());
				}
			}
		} else if (cmd == "render" && argc >= 5) {
			const int n = std::atoi(argv[3]);
			Archive a = openSet(dir, n, "map");
			Map m(a.chunk(n - 1));
			Tiles tiles(readFile(path(dir, "TILES")));
			renderMap(m, tiles).writePng(argv[4]);
			std::printf("wrote %s\n", argv[4]);
		} else if (cmd == "script" && argc >= 5) {
			const int n = std::atoi(argv[3]);
			Archive a = openSet(dir, n, "scr");
			ScriptBank bank(a.chunkLzss(n - 1));
			std::cout << bank.disassemble(unsigned(std::atoi(argv[4])));
		} else if (cmd == "run" && argc >= 6) {   // run <mapNo> <x> <y> [event]: run the script of a cell
			GameData gd(dir);
			Disk1 d = Disk1::newGame();
			d.partyCount = 1;
			d.partyIds[0] = 0;
			d.roster[0].setHp(20); d.roster[0].setHpMax(20);
			World w(gd, d);
			w.loadMap(std::atoi(argv[3]));
			const int x = std::atoi(argv[4]), y = std::atoi(argv[5]);
			const int ev = argc >= 7 ? std::atoi(argv[6]) : 0;
			TextHost host;
			ScriptVM vm(w, host);
			ScriptCall c;
			c.cellScript = w.map->cell(x, y).script;
			c.event = ev;
			std::printf("cell (%d,%d) tile=%d script=%d\n", x, y, w.map->cell(x, y).tileIndex(), c.cellScript);
			const ScriptResult r = vm.run(c);
			std::printf("-> ran=%d changedMap=%d request=%d\n", r.ran, r.changedMap, r.request);
		} else if (cmd == "screen" && argc >= 7) {   // screen <mapNo> <x> <y> <out.png>
			GameData gd(dir);
			Disk1 d = Disk1::newGame();
			d.partyCount = 2;
			d.partyIds[0] = 0; d.partyIds[1] = 1;
			const char *names[2] = {"Lena", "Ross"};
			for (int i = 0; i < 2; ++i) { std::memcpy(d.roster[i].b.data(), names[i], std::strlen(names[i])); d.roster[i].setHp(20); d.roster[i].setHpMax(20); }
			World w(gd, d);
			w.loadMap(std::atoi(argv[3]));
			w.setPartyPosition(std::atoi(argv[4]), std::atoi(argv[5]));
			Assets assets(dir);
			Screen scr;
			renderMainScreen(scr, assets, w, {"Welcome to the beautiful", "island of Florida!"});
			scr.toImage().writePng(argv[6]);
			std::printf("wrote %s\n", argv[6]);
		} else if (cmd == "fontsheet" && argc >= 4) {
			Assets assets(dir);
			Screen scr;
			for (int i = 0; i < 209; ++i) drawGlyph(scr, assets, (i % 26) * 12, (i / 26) * 12, i);
			scr.toImage().writePng(argv[3]);
		} else if ((cmd == "sim" && argc >= 5) || (cmd == "savesim" && argc >= 4) || (cmd == "fightsim" && argc >= 6)) {
			// fightsim <out.png> <keys> <dump>: savesim, then fight the enemies found in a fodemu memory dump of the original   // savesim: start from the newest save in <gamedir>   // sim <out.png> <keys>: U D L R = arrows, other chars = key
			GameData gd(dir);
			Assets assets(dir);
			struct SimPlatform : Platform {
				std::string keys; size_t pos = 0; Screen last, snap; bool snapped = false;
				int waitKey() override {
					if (pos >= keys.size()) { if (!snapped) { snap = last; snapped = true; } return -1; }
					const char c = keys[pos++];
					if (c == '^' && pos < keys.size()) return keys[pos++];   // ^X: the letter itself
					switch (c) { case 'U': return 0xFD; case 'D': return 0xFC; case 'L': return 0xFB; case 'R': return 0xFA; case '_': return 0xFE; case '!': return 0xFF; case 'a': case 'b': case 'c': case 'd': case 'e': return 0x3B + (c - 'a'); default: return c; }
				}
				void present(const Screen &s) override { last = s; }
			} plat;
			plat.keys = argc >= 5 ? argv[4] : "";
			Disk1 d = Game::defaultParty(gd);
			std::vector<std::pair<int, Bytes>> maps;
			if (cmd != "sim" && !loadGame(dir, newestSave(dir), d, maps)) throw std::runtime_error("no save in the game directory");
			if (forceVideo) d.gfxMode = uint8_t(video);
			Game game(gd, assets, plat, d, maps);
			if (cmd == "fightsim") {
				const Bytes mem = readFile(argv[5]);
				auto farPtr = [&](size_t at) {   // IDA linear addresses are the emulator's
					return size_t(mem.at(at) | (mem.at(at + 1) << 8)) + 16 * size_t(mem.at(at + 2) | (mem.at(at + 3) << 8));
				};
				auto &groups = game.world().map->groups();
				for (size_t i = 0; i < groups.size(); ++i)
					for (size_t k = 0; k < groups[i].raw.size(); ++k) groups[i].raw[k] = mem.at(farPtr(0x2E41E) + i * 0x66 + k);
				auto &monsters = game.world().map->monsters();
				for (size_t i = 0; i < monsters.size(); ++i)
					for (size_t k = 0; k < monsters[i].raw.size(); ++k) monsters[i].raw[k] = mem.at(farPtr(0x2E446) + i * 0x68 + k);
				game.fightNearby();
			} else game.run();
			(plat.snapped ? plat.snap : plat.last).toImage().writePng(argv[3]);
			std::printf("pos=(%d,%d) map=%d wrote %s\n", game.world().disk.mapX, game.world().disk.mapY, game.world().mapNo, argv[3]);
		} else if (cmd == "duel" && argc >= 5) {   // duel <mapNo> <groupIdx> [rounds]: party member 0 attacks a group slot
			GameData gd(dir);
			World w(gd, Game::defaultParty(gd));
			w.loadMap(std::atoi(argv[3]));
			TextHost host;
			w.party(0).passiveSkill(4) = 30;
			Combat cb(w, host);
			Combatant c;
			c.type = 0; c.index = 0; c.tType = 2; c.tIndex = uint8_t(std::atoi(argv[4])); c.tSub = 0;
			const int rounds = argc >= 6 ? std::atoi(argv[5]) : 5;
			{
				cb.calcOnly = true;
				int d = 0, wd = 0;
				Combatant e = c;
				e.type = 2; e.index = c.tIndex; e.sub = 0; e.tType = 0; e.tIndex = 0;
				std::printf("hit%% party->group %d, group->party %d\n", cb.rollAttack(c, d, wd), cb.rollAttack(e, d, wd));
				cb.calcOnly = false;
			}
			for (int i = 0; i < rounds; ++i) {
				cb.selectTarget(c);
				cb.resolveAttack(c);
				Combatant e = c;   // enemy strikes back
				e.type = 2; e.index = c.tIndex; e.sub = 0; e.tType = 0; e.tIndex = 0;
				cb.selectTarget(e);
				cb.resolveAttack(e);
			}
		} else if (cmd == "fight" && argc >= 4) {   // fight <mapNo> [seed]: force a random encounter, auto-fight it
			GameData gd(dir);
			World w(gd, Game::defaultParty(gd), argc >= 5 ? uint32_t(std::atoi(argv[4])) : 1u);
			w.loadMap(std::atoi(argv[3]));
			for (int i = 0; i < w.partyCount(); ++i) { w.party(i).setHp(300); w.party(i).setHpMax(300); w.party(i).passiveSkill(4) = 30; }
			int tries = 0;
			while (!w.tryRandomEncounter() && ++tries < 1000) {}
			std::printf("encounter after %d tries\n", tries);
			TextHost host;
			Combat cb(w, host);
			const int n = cb.buildCombatants(true);
			std::printf("%d enemy combatants\n", n);
			const Combat::Outcome o = cb.run(true);
			std::printf("fled=%d wiped=%d groundItems=%zu\n", o.fled, o.wiped, w.map->groundItems().size());
			for (int i = 0; i < w.partyCount(); ++i) std::printf("%s hp=%d exp=%u\n", w.party(i).name().c_str(), w.party(i).hp(), w.party(i).exp());
		} else if (cmd == "shop" && argc >= 6) {   // shop <map> <shopIdx> <keys>: browse a shop with scripted key presses
			GameData gd(dir);
			World w(gd, Game::defaultParty(gd));
			w.loadMap(std::atoi(argv[3]));
			w.disk.cash = 500;
			TextHost host;
			for (const char *k = argv[5]; *k; ++k) host.keys.push_back(*k);
			runShop(w, host, std::atoi(argv[4]));
			std::printf("cash=%u\n", w.disk.cash);
		} else if (cmd == "chunk" && argc >= 6) {   // chunk <file> <entries> <idx> <out.bin>: decompressed archive chunk
			Archive ar(path(dir, argv[3]), size_t(std::atoi(argv[4])));
			const Bytes b = ar.chunkLzss(size_t(std::atoi(argv[5])));
			if (argc >= 7) { FILE *f = std::fopen(argv[6], "wb"); std::fwrite(b.data(), 1, b.size(), f); std::fclose(f); }
			std::printf("%zu bytes\n", b.size());
		} else if (cmd == "pset" && argc >= 7) {   // pset <file> <entries> <idx> <out.png>: draw all frames of a picture set
			const size_t entries = size_t(std::atoi(argv[4]));
			PictureSet ps(entries ? Archive(path(dir, argv[3]), entries).chunkLzss(size_t(std::atoi(argv[5]))) : lzssDecode(readFile(path(dir, argv[3]))));
			Screen scr;
			std::printf("%zu frames\n", ps.count());
			for (size_t i = 0; i < ps.count(); ++i) {
				std::printf("  %zu: %dx%d\n", i, ps.frameWidth(int(i)), ps.frameHeight(int(i)));
				ps.blit(scr, int(i), 0, 0);
			}
			scr.toImage().writePng(argv[6]);
		} else if (cmd == "portrait" && argc >= 7) {   // portrait <out.png> <mapNo> <pictureId> <ticks>: a KANI picture beside a dialog
			GameData gd(dir);
			Assets assets(dir);
			struct TickPlatform : Platform {
				int ticks = 0; Screen last, snap;
				int waitKey() override { return -1; }
				int waitKeyTimeout(int) override { if (ticks-- > 0) return -2; snap = last; return 0xFE; }
				void present(const Screen &s) override { last = s; }
			} plat;
			plat.ticks = std::atoi(argv[6]);
			Game game(gd, assets, plat, Game::defaultParty(gd));
			game.world().loadMap(std::atoi(argv[4]));
			game.showPortrait(std::atoi(argv[5]));
			game.message("Hello, stranger. Care to look at my wares?");
			plat.snap.toImage().writePng(argv[3]);
		} else if (cmd == "gamefight" && argc >= 6) {   // gamefight <out.png> <mapNo> <nth key>: screenshot of an encounter on the game screen
			GameData gd(dir);
			Assets assets(dir);
			struct FightPlatform : Platform {
				int n = 0, target = 0; Screen last, snap;
				int waitKey() override { if (++n >= target) { snap = last; return -1; } return 0xFE; }
				void present(const Screen &s) override { last = s; }
			} plat;
			plat.target = std::atoi(argv[5]);
			Game game(gd, assets, plat, Game::defaultParty(gd));
			game.world().loadMap(std::atoi(argv[4]));
			game.world().setPartyPosition(game.world().disk.mapX, game.world().disk.mapY);
			Combat cb(game.world(), game);
			for (int i = 0; i < 200 && cb.buildCombatants(false) <= 0; ++i) game.world().tryRandomEncounter();
			std::printf("combatants=%zu\n", cb.list.size());
			game.runFight(cb, false);
			plat.snap.toImage().writePng(argv[3]);
		} else if (cmd == "borders" && argc >= 5) {   // borders <variant> <out.png>
			Assets assets(dir);
			Screen scr;
			drawBorders(scr, assets, std::atoi(argv[3]));
			scr.toImage().writePng(argv[4]);
		} else if (cmd == "savetest" && argc >= 5) {   // savetest <map> <dir>: serialise/parse round trip of a map and a save
			GameData gd(dir);
			World w(gd, Game::defaultParty(gd));
			w.loadMap(std::atoi(argv[3]));
			const Bytes once = w.map->serialize();
			Map again(once);
			std::printf("map %d: chunk %zu bytes, round trip %s\n", w.mapNo, once.size(), again.serialize() == once ? "identical" : "DIFFERENT");
			std::printf("save %s\n", saveGame(w, argv[4], 1) ? "ok" : "failed");
			Disk1 d;
			std::vector<std::pair<int, Bytes>> maps;
			std::printf("load %s, %zu maps, newest slot %d\n", loadGame(argv[4], 1, d, maps) ? "ok" : "failed", maps.size(), newestSave(argv[4]));
		} else if (cmd == "pict" && argc >= 5) {   // pict <file> <out.png>: a full-screen 4bpp picture (LZSS, 320x200)
			const Bytes px = lzssDecode(readFile(path(dir, argv[3])));
			Screen scr;
			for (int y = 0; y < 200; ++y)
				for (int x = 0; x < 160 && size_t(y) * 160 + size_t(x) < px.size(); ++x) {
					scr.put(x * 2, y, px[size_t(y) * 160 + size_t(x)] >> 4);
					scr.put(x * 2 + 1, y, px[size_t(y) * 160 + size_t(x)] & 15);
				}
			scr.toImage().writePng(argv[4]);
			std::printf("%zu bytes\n", px.size());
		} else if (cmd == "creator" && argc >= 5) {   // creator <out.png> <keys>: drive the FOD party creation screens
			GameData gd(dir);
			Assets assets(dir);
			struct SimPlatform : Platform {
				std::string keys; size_t pos = 0; Screen last, snap; bool snapped = false;
				int waitKey() override {
					if (pos >= keys.size()) { if (!snapped) { snap = last; snapped = true; } return -1; }
					const char c = keys[pos++];
					if (c == '^' && pos < keys.size()) return keys[pos++];   // ^X: the letter itself
					switch (c) { case 'U': return 0xFD; case 'D': return 0xFC; case 'L': return 0xFB; case 'R': return 0xFA; case '_': return 0xFE; case '!': return 0xFF; case '<': return 8;
					             case 'a': case 'b': case 'c': return 0x3B + (c - 'a'); default: return c; }
				}
				void present(const Screen &s) override { last = s; }
			} plat;
			plat.keys = argv[4];
			Disk1 d = emptyRoster();
			if (forceVideo) d.gfxMode = uint8_t(video);
			const bool played = runPartyCreator(gd, assets, plat, d);
			(plat.snapped ? plat.snap : plat.last).toImage().writePng(argv[3]);
			std::printf("played=%d party=%d\n", played, d.partyCount);
			if (played) { const Bytes rec = d.serialize(); std::ofstream(std::string(argv[3]) + ".disk1", std::ios::binary).write(reinterpret_cast<const char *>(rec.data()), std::streamsize(rec.size())); }
			for (int i = 0; i < d.partyCount; ++i) std::printf("  %s prof=%d hp=%d ST=%d\n", d.roster[size_t(i)].name().c_str(), d.roster[size_t(i)].profession(), d.roster[size_t(i)].hp(), d.roster[size_t(i)].attr(0));
		} else if (cmd == "round" && argc >= 5) {
			// round <before> <after> [<next> [<before> <after> [<next>] ...]]: play combat rounds from fodemu memory dumps of the
			// original and compare. Each <before> is taken on entry to sortCombatants, <after> when the round is over (linear
			// 16707h) and <next> once the next round's table is built (167C7h). Each round starts from its own dump; only the
			// experience earned carries over.
			GameData gd(dir);
			Disk1 d; std::vector<std::pair<int, Bytes>> maps;
			if (!loadGame(dir, newestSave(dir), d, maps)) throw std::runtime_error("no save in the game directory");
			uint32_t earned[5] = {};
			for (int at = 3, round = 1; at + 1 < argc; at += 3, ++round) {
			const Bytes before = readFile(argv[at]), after = readFile(argv[at + 1]);
			constexpr size_t kDs = 0x21240;
			auto word = [](const Bytes &m, size_t at) { return unsigned(m.at(at) | (m.at(at + 1) << 8)); };
			auto farPtr = [&](size_t at) { return size_t(word(before, at)) + 16 * size_t(word(before, at + 2)); };
			World w(gd, d);
			w.importMaps(maps);
			w.loadMap(w.disk.maps[w.disk.mapIndex]);
			size_t groupsAt = farPtr(0x2E41E);   // moves down when a monster record is removed
			const size_t monstersAt = farPtr(0x2E446);
			auto &groups = w.map->groups();
			auto &monsters = w.map->monsters();
			monsters.resize(std::min<size_t>(monsters.size(), before.at(farPtr(kDs + 0x1A2E) + 9)));   // dead ones are gone
			auto memberAt = [&](int i) { return kDs + word(before, kDs + 0xDAE8 + 2 * size_t(i)); };
			for (size_t i = 0; i < groups.size(); ++i)
				for (size_t k = 0; k < groups[i].raw.size(); ++k) groups[i].raw[k] = before.at(groupsAt + i * 0x66 + k);
			for (size_t i = 0; i < monsters.size(); ++i)
				for (size_t k = 0; k < monsters[i].raw.size(); ++k) monsters[i].raw[k] = before.at(monstersAt + i * 0x68 + k);
			constexpr size_t kDisk = kDs + 0xBEEA;           // KEH _disk1, the live save block
			w.disk = Disk1::parse(Bytes(before.begin() + kDisk, before.begin() + kDisk + Disk1::kSize));
			w.timeTicks = uint16_t(word(before, kDs + 0xCFC4));
			const size_t cellsAt = farPtr(kDs + 0x1A2E) + 0x414;
			auto &cells = w.map->cells();
			auto packCell = [](const MapCell &c, uint8_t *o) {
				o[0] = uint8_t(c.tile); o[1] = uint8_t(c.tile >> 8); o[2] = c.flags; o[3] = c.b3;
				o[4] = uint8_t(c.w4); o[5] = uint8_t(c.w4 >> 8); o[6] = uint8_t(c.script); o[7] = uint8_t(c.script >> 8);
			};
			for (size_t i = 0; i < cells.size(); ++i) {
				const size_t at = cellsAt + 8 * i;
				cells[i] = MapCell{uint16_t(word(before, at)), before.at(at + 2), before.at(at + 3),
				                   uint16_t(word(before, at + 4)), uint16_t(word(before, at + 6))};
			}
			std::memcpy(w.rng.state(), &before.at(0x22A64), 16);
			TextHost host;
			host.skillNames = &gd.hdspct;
			Combat cb(w, host);
			const unsigned count = word(before, kDs + word(before, 0x15390 + 17));
			for (unsigned i = 0; i < count; ++i) {
				const uint8_t *r = &before.at(kDs + 0xD494 + 12 * size_t(i));
				cb.list.push_back(Combatant{r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], r[9], r[10], r[11]});
			}
			for (int i = 0; i < 5; ++i) cb.defence[i] = int(word(before, kDs + 0xD48A + 2 * size_t(i)));
			for (int i = 0; i < 5; ++i) cb.attackCounts[i] = int(word(before, kDs + 0xCFCA + 2 * size_t(i)));
			cb.maxSpeed = word(before, 0x2EC0A);
			cb.fireMode = before.at(0x2E442);   // left over from the last attack of the previous round
			bool fled = false;
			std::copy(earned, earned + 5, cb.xpAccum);
			if (!cb.playRound(fled))   // KEH checkPartyWipeAndQuit puts everyone at -65 before quitting
				for (int i = 0; i < w.partyCount(); ++i) w.party(i).setHp(-65);
			int diffs = 0;
			// KEH bug, not reproduced: after a bare-handed attack it "uses up" item slot FFh, 65Eh past the member record
			auto stray = [&](const char *what, size_t k) {
				for (int i = 0; i < w.partyCount(); ++i)
					if (std::strcmp(what, "disk1") == 0 && w.party(i).b[0x4A] == 0xFF && k == 0x3A + size_t(w.disk.partyIds[i]) * Member::kSize + 0x65E)
						return true;
				return false;
			};
			auto check = [&](const char *what, size_t n, const uint8_t *ours, size_t at, size_t len) {
				for (size_t k = 0; k < len; ++k)
					if (ours[k] != after.at(at + k) && !stray(what, k)) {
						std::printf("DIFF %s %zu +%02zX: ours %02X, original %02X (was %02X)\n", what, n, k, ours[k], after.at(at + k), before.at(at + k));
						++diffs;
					}
			};
			for (int i = 0; i < w.partyCount(); ++i) check("member", size_t(i), w.party(i).b.data(), memberAt(i), Member::kSize);
			for (size_t i = 0; i < groups.size(); ++i) check("group", i, groups[i].raw.data(), groupsAt + i * 0x66, groups[i].raw.size());
			for (size_t i = 0; i < monsters.size(); ++i) check("monster", i, monsters[i].raw.data(), monstersAt + i * 0x68, monsters[i].raw.size());
			{
				const Bytes save = w.disk.serialize();
				check("disk1", 0, save.data(), kDisk, save.size());
			}
			check("rng", 0, w.rng.state(), 0x22A64, 16);
			std::copy(cb.xpAccum, cb.xpAccum + 5, earned);
			std::printf("round %d: combatants %u, differences %d\n", round, count, diffs);
			if (at + 2 < argc) {
				const Bytes next = readFile(argv[at + 2]);
				// KEH runCombat's second argument, on its stack: lockstep.py passes it along, one character per round
				const char *wide = std::getenv("FOD_MAXRANGE");
				const int n = cb.endRound(wide && std::strlen(wide) >= size_t(round) && wide[round - 1] == '1');
				const unsigned theirs = word(next, kDs + word(before, 0x15390 + 17));
				diffs = 0;
				groupsAt = size_t(word(next, 0x2E41E)) + 16 * size_t(word(next, 0x2E41E + 2));
				auto same = [&](const char *what, size_t id, const uint8_t *ours, size_t at, size_t len) {
					for (size_t k = 0; k < len; ++k)
						if (ours[k] != next.at(at + k) && !stray(what, k)) {
							std::printf("NEXT %s %zu +%02zX: ours %02X, original %02X (was %02X)\n", what, id, k, ours[k], next.at(at + k), after.at(at + k));
							++diffs;
						}
				};
				if (n >= 0) {
					const Bytes save = w.disk.serialize();
					same("disk1", 0, save.data(), kDisk, save.size());
					for (size_t i = 0; i < groups.size(); ++i) same("group", i, groups[i].raw.data(), groupsAt + i * 0x66, groups[i].raw.size());
					for (size_t i = 0; i < monsters.size(); ++i) same("monster", i, monsters[i].raw.data(), monstersAt + i * 0x68, monsters[i].raw.size());
					for (size_t i = 0; i < cells.size(); ++i) {
						uint8_t o[8];
						packCell(cells[i], o);
						same("cell", i, o, cellsAt + 8 * i, 8);
					}
					same("rng", 0, w.rng.state(), 0x22A64, 16);
					for (unsigned i = 0; i < unsigned(n); ++i) {
						const Combatant &c = cb.list[i];
						// KEH leaves tSub as it was for an attack (nothing reads it)
						const uint8_t tSub = c.command == 4 ? next.at(kDs + 0xD494 + 12 * size_t(i) + 5) : c.tSub;
						const uint8_t o[9] = {c.type, c.index, c.sub, c.tType, c.tIndex, tSub, c.command, c.speed, c.distance};
						same("table", i, o, kDs + 0xD494 + 12 * size_t(i), 9);
					}
				}
				std::printf("round %d: next %d/%u, differences %d\n", round, n, theirs, diffs);
				// the fight is over: FOD_END is a dump taken after the experience and level-ups, FOD_DIGIT the key the
				// original was given (over and over) to spend attribute points
				const char *end = std::getenv("FOD_END"), *digit = std::getenv("FOD_DIGIT");
				if (end && digit && at + 3 >= argc && (n == 0 || fled)) {
					const Bytes last = readFile(end);
					host.keys.assign(2000, digit[0]);
					std::copy(earned, earned + 5, cb.xpAccum);
					cb.finishFight();
					diffs = 0;
					auto done = [&](const char *what, size_t id, const uint8_t *ours, size_t at, size_t len) {
						for (size_t k = 0; k < len; ++k)
							if (ours[k] != last.at(at + k) && !stray(what, k)) {
								std::printf("END %s %zu +%02zX: ours %02X, original %02X (was %02X)\n", what, id, k, ours[k], last.at(at + k), next.at(at + k));
								++diffs;
							}
					};
					for (int i = 0; i < w.partyCount(); ++i) done("member", size_t(i), w.party(i).b.data(), memberAt(i), Member::kSize);
					const Bytes save = w.disk.serialize();
					done("disk1", 0, save.data(), kDisk, save.size());
					for (size_t i = 0; i < groups.size(); ++i) done("group", i, groups[i].raw.data(), groupsAt + i * 0x66, groups[i].raw.size());
					for (size_t i = 0; i < monsters.size(); ++i) done("monster", i, monsters[i].raw.data(), monstersAt + i * 0x68, monsters[i].raw.size());
					done("rng", 0, w.rng.state(), 0x22A64, 16);
					std::printf("round %d: end, differences %d\n", round, diffs);
				}
			}
			}
		} else if (cmd == "scriptall") {   // run every cell/monster script of every map once, looking for crashes
			GameData gd(dir);
			int runs = 0, failures = 0;
			for (int n = 1; n <= 28; ++n) {
				for (int ev = 0; ev < 8; ++ev) {
					World w(gd, Game::defaultParty(gd), unsigned(n * 31 + ev));
					for (int i = 0; i < 4; ++i) { w.party(i).setHp(100); w.party(i).setHpMax(100); }
					try {
						w.loadMap(n);
						struct QuietHost : TextHost {
							void print(const std::string &) override {}
							void message(const std::string &) override {}
							void showMenu(const std::string &, bool) override {}
							void log(const std::string &) override {}
							int readKey() override { return 0xFF; }
						} host;
						ScriptVM vm(w, host);
						std::set<int> seen;
						for (int y = 0; y < w.map->height(); ++y)
							for (int x = 0; x < w.map->width(); ++x) {
								const int sc = w.map->cell(x, y).script;
								if (sc == 0xFFFF || !seen.insert(sc).second) continue;
								ScriptCall c; c.cellScript = sc; c.event = ev; c.member = 0; c.arg8 = 0;
								vm.run(c);
								++runs;
							}
					} catch (const std::exception &e) {
						std::printf("map %d event %d: %s\n", n, ev, e.what());
						++failures;
					}
				}
			}
			std::printf("%d script runs, %d failures\n", runs, failures);
		} else if (cmd == "items") {
			Globals g(readFile(path(dir, "GLOBALS")));
			std::printf("range bands %d, unit '%s'\n", g.rangeBands(), g.unit().c_str());
			for (size_t i = 0; i < g.items().size(); ++i)
				std::printf("%3zu %-24s flags=%02X weaponDef=%u uniq=%u\n", i, g.items()[i].name.c_str(), g.items()[i].flags,
				            g.items()[i].weaponDef, g.items()[i].uniqueBit);
		} else if (cmd == "weapons") {
			Weapons w(readFile(path(dir, "WEAPONS")));
			for (size_t i = 0; i < w.weapons().size(); ++i) {
				std::printf("weapon %zu flags=%02X jam=%u modes=%zu\n", i, w.weapons()[i].flags(), w.weapons()[i].reliability(),
				            w.weapons()[i].modes.size());
				for (const auto &m : w.weapons()[i].modes)
					std::printf("   dmg %u-%u ammoType=%u clip=%u burst=%u hit%%=%u..%u\n", m.dmgMin, m.dmgMax, m.ammoType,
					            m.clip, m.burst, m.hitPct[0], m.hitPct[9]);
			}
		} else if (cmd == "professions" || cmd == "enemies") {
			Archetypes a(readFile(path(dir, "ARCHTYPE")));
			if (cmd == "professions")
				for (const auto &p : a.professions())
					std::printf("%-16s attrPts=%u hp %u-%u cap %u AC=%u\n", p.name.c_str(), p.attrPoints, p.hpMin, p.hpMax, p.hpCap,
					            p.baseAC);
			else
				for (const auto &e : a.enemies())
					std::printf("%-30s dmg %u-%u armor=%u hit=%u xp=%u\n", e.name.c_str(), e.dmgMin, e.dmgMax, e.armor, e.hitPct, e.xpPerLevel);
		} else {
			std::fprintf(stderr, "bad command\n");
			return 2;
		}
	} catch (const std::exception &e) {
		std::fprintf(stderr, "error: %s\n", e.what());
		return 1;
	}
	return 0;
}
