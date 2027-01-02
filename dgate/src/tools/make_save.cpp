// Writes a savegame with the player somewhere in the world, for comparisons of the engine with the original:
//
//     make_save OUT.SAV [BASE.SAV] room N | var NAME INDEX VALUE | move OBJECT PLACE SLOT | attr OBJECT N | noattr OBJECT N | visited | carry N | party OBJECT | event N TURNS ...
//     make_save rooms            lists the numbers of all rooms
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "dgate/game.h"

using namespace DGate;

int main(int argc, char **argv) {
	GameState state;
	World world(state);
	if (argc == 2 && !strcmp(argv[1], "rooms")) {
		for (int i = 1; i <= Tables::kObjectCount; i++) {
			if (world.type(i) == kRoom)
				printf("%d\n", i);
		}
		return 0;
	}
	if (argc < 3) {
		fprintf(stderr, "make_save OUT.SAV [BASE.SAV] room N | var NAME INDEX VALUE | move OBJECT PLACE SLOT | attr OBJECT N | noattr OBJECT N | visited | carry N | party OBJECT | event N TURNS ...\n");
		return 2;
	}
	prepareNewGame(world, state);
	int i = 2;
	const std::string base = argv[2];
	if (base.size() > 4 && base[base.size() - 4] == '.') {
		Common::Bytes data;
		FILE *f = fopen(argv[2], "rb");
		int c;
		while (f && (c = fgetc(f)) != EOF)
			data.push_back((byte)c);
		if (f)
			fclose(f);
		if (!state.load(data)) {
			fprintf(stderr, "%s isn't a savegame\n", argv[2]);
			return 1;
		}
		i++;
	}
	while (i < argc) {
		const std::string op = argv[i++];
		const int left = argc - i;
		if (op == "room" && left >= 1) {
			const int room = atoi(argv[i++]);
			state.vars.currentRoom = (uint16)room;
			world.move(kPlayer, room, 0);
		} else if (op == "var" && left >= 3) {
			if (!setSavedVar(state.vars, argv[i], atoi(argv[i + 1]), atoi(argv[i + 2]))) {
				fprintf(stderr, "no variable %s\n", argv[i]);
				return 1;
			}
			i += 3;
		} else if (op == "move" && left >= 3) {
			world.move(atoi(argv[i]), atoi(argv[i + 1]), atoi(argv[i + 2]));
			i += 3;
		} else if (op == "carry" && left >= 1) {
			// the first N things that can be carried
			int n = atoi(argv[i++]);
			for (int k = 1; k <= Tables::kObjectCount && n > 0; k++) {
				if (world.type(k) != kRoom && k != kPlayer && world.hasAttr(k, kAttrPortable)) {
					world.move(k, kPlayer, 0);
					n--;
				}
			}
		} else if (op == "party" && left >= 1) {
			// characters go with the player
			const int who = atoi(argv[i++]), n = ++state.vars.partyCount;
			world.move(who, state.vars.currentRoom, 0);
			state.vars.partyList[n - 1].picture = world.icon(who);
			state.vars.partyList[n - 1].object = who;
		} else if (op == "event" && left >= 2) {
			state.events[state.eventCount].id = (uint8)atoi(argv[i]);
			state.events[state.eventCount++].turns = (int16)atoi(argv[i + 1]);
			i += 2;
		} else if (op == "visited") {
			for (int k = 1; k <= Tables::kObjectCount; k++) {
				if (world.type(k) == kRoom)
					world.setAttr(k, kAttrDone);
			}
			for (int k = 0; k < 10; k++)
				state.vars.mazeVisited[k] = -1;
		} else if ((op == "attr" || op == "noattr") && left >= 2) {
			if (op == "attr")
				world.setAttr(atoi(argv[i]), atoi(argv[i + 1]));
			else
				world.clearAttr(atoi(argv[i]), atoi(argv[i + 1]));
			i += 2;
		} else {
			fprintf(stderr, "what is %s?\n", op.c_str());
			return 2;
		}
	}
	state.setTitle("made by make_save");
	const Common::Bytes data = state.save();
	FILE *f = fopen(argv[1], "wb");
	if (!f || fwrite(&data[0], 1, data.size(), f) != data.size()) {
		fprintf(stderr, "can't write %s\n", argv[1]);
		return 1;
	}
	fclose(f);
	return 0;
}
