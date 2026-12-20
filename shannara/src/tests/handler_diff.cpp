// Compares two implementations of the object handlers (the mechanical translation, and the same with the readable handlers registered on top) by running
// every verb against every object (and every room as the current room) in both and comparing the printed text, the result and the whole saved state.
//   SHANNARA_DATA=<game folder> handler_diff        (built with -DSHANNARA_GEN_HANDLERS and the readable handlers)
#include <cstdio>
#include <cstdlib>
#include <map>

#include "common/files.h"
#include "shannara/game.h"
#include "shannara/verbs.h"

using namespace Shannara;

namespace Shannara {
void registerObjectHandlers(Game &g);
void registerReadableHandlers(Game &g);
}

struct Side {
	GameState gs;
	World w;
	Text text;
	Game game;
	Side(const ObjectDat &names, const Legend::MessageFile &m, const ExeImage &e, bool readable) : w(gs), text(names, w), game(gs, text, m, e) {
		registerVerbs(game);
		registerObjectHandlers(game);
		if (readable)
			registerReadableHandlers(game);
	}
};

static std::string stateDiff;
static bool sameState(const GameState &a, const GameState &b) {
	stateDiff.clear();
	for (size_t r = 0; r < a.regions.size(); r++)
		for (size_t i = 0; i < a.regions[r].size() && stateDiff.size() < 200; i++)
			if (a.regions[r][i] != b.regions[r][i]) { char t[64]; snprintf(t, sizeof t, " region %d+%d: %02X/%02X", (int)r, (int)i, a.regions[r][i], b.regions[r][i]); stateDiff += t; }
	for (size_t i = 0; i < a.objects.size(); i++)
		for (size_t j = 0; j < a.objects[i].raw.size() && stateDiff.size() < 200; j++)
			if (a.objects[i].raw[j] != b.objects[i].raw[j]) { char t[64]; snprintf(t, sizeof t, " obj%d+%d: %02X/%02X", (int)i + 1, (int)j, a.objects[i].raw[j], b.objects[i].raw[j]); stateDiff += t; }
	if (memcmp(a.header, b.header, sizeof a.header))
		return false;
	for (size_t i = 0; i < a.objects.size(); i++)
		if (a.objects[i].raw != b.objects[i].raw)
			return false;
	return a.regions == b.regions;
}

int main() {
	const char *data = getenv("SHANNARA_DATA");
	if (!data) {
		printf("handler_diff: SHANNARA_DATA not set, skipped\n");
		return 0;
	}
	Common::GameFiles files;
	Common::Bytes strDat, objDat, exeBytes;
	Legend::MessageFile messages;
	ObjectDat names;
	ExeImage exe;
	if (!files.setFolder(data) || !files.load("SHANSTR.DAT", strDat) || !messages.load(strDat, true) || !files.load("OBJECT.DAT", objDat) || !names.load(objDat) ||
	    !files.load("SHANNARA.EXE", exeBytes) || !exe.load(exeBytes)) {
		printf("handler_diff: cannot load the game data\n");
		return 1;
	}
	Side a(names, messages, exe, false), b(names, messages, exe, true);
	GameState base = a.gs;
	int objects = (int)base.objects.size(), total = 0, bad = 0, shown = 0;
	int showMax = getenv("SHANNARA_DIFF_SHOW") ? atoi(getenv("SHANNARA_DIFF_SHOW")) : 5;
	setvbuf(stdout, NULL, _IONBF, 0);
	const int iobjs[3] = {0, 3, 35};
	std::map<int, int> badByHandler;
	for (int room = 0; room <= objects; room++) {
		if (room && base.objects[room - 1].type != 1)
			continue;
		for (int dobj = 0; dobj <= objects; dobj++) {
			if (getenv("SHANNARA_DIFF_PROGRESS") && dobj % 100 == 0) printf("room %d dobj %d (%d commands, %d different)\n", room, dobj, total, bad);
			if (room && dobj > 12)      // in the room scan only a few direct objects
				break;
			for (int verb = 1; verb <= 80; verb++) {
				if (getenv("SHANNARA_DIFF_ONLY") && (verb != atoi(getenv("SHANNARA_DIFF_ONLY")) || dobj != atoi(getenv("SHANNARA_DIFF_DOBJ")))) continue;
				for (int k = 0; k < 3; k++) {
					if (verb < 60 && k && verb != 2 && verb != 10 && verb != 24)
						continue;
					if (getenv("SHANNARA_DIFF_TRACE")) printf("verb %d dobj %d k %d\n", verb, dobj, k);
					Side *s[2] = {&a, &b};
					std::string text[2];
					int res[2];
					for (int i = 0; i < 2; i++) {
						if (getenv("SHANNARA_DIFF_TRACE")) printf("  side %d\n", i);
						s[i]->gs = base;
						if (room) {
							byte *p = s[i]->gs.at(0xADE96);
							p[0] = (byte)room;
							p[1] = (byte)(room >> 8);
						}
						s[i]->game.clearOutput();
						s[i]->game.resetScratch();
						s[i]->game.setSubject(3);
						res[i] = s[i]->game.command(verb, dobj, iobjs[k]);
						for (size_t j = 0; j < s[i]->game.output().size(); j++)
							text[i] += s[i]->game.output()[j] + "\n";
					}
					total++;
					if (res[0] != res[1] || text[0] != text[1] || !sameState(a.gs, b.gs)) {
						bad++;
						if (shown++ < showMax)
							printf("DIFF room %d verb %d dobj %d iobj %d: result %d/%d state:%s\n  gen  [%s]\n  read [%s]\n", room, verb, dobj, iobjs[k], res[0], res[1], stateDiff.c_str(), text[0].c_str(), text[1].c_str());
					}
				}
			}
		}
	}
	for (int i = 0; i < 2; i++) { Side *s = i ? &b : &a; for (std::map<std::string, int>::const_iterator it = s->game.stubCalls().begin(); getenv("SHANNARA_DIFF_ONLY") && it != s->game.stubCalls().end(); ++it) printf("  side %d stub %s %d\n", i, it->first.c_str(), it->second); }
	for (int i = 0; i < 2; i++) { Side *s = i ? &b : &a; for (std::map<int, int>::const_iterator it = s->game.handlerHits().begin(); getenv("SHANNARA_DIFF_ONLY") && it != s->game.handlerHits().end(); ++it) printf("  side %d handler %d hits %d\n", i, it->first, it->second); }
	printf("handler_diff: %d commands, %d different\n", total, bad);
	return bad ? 1 : 0;
}
