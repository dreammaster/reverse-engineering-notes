// The journal table (journal.cpp) against the original's: SHANNARA_JOURNAL_DUMP = a file with the oracle's `peek 0x4C6768 N` lines (the table at the start, then after journal_add_entry? 3, then after 4 and 5).
// The table's pointers differ from ours by the image base (0x400000) in the dword at 4 only.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "common/files.h"
#include "shannara/game.h"
#include "shannara/verbs.h"

using namespace Shannara;

namespace Shannara {
void registerObjectHandlers(Game &g);
}

static std::vector<std::vector<int> > readPeeks(const char *file) {
	std::vector<std::vector<int> > out;
	std::ifstream f(file);
	std::string line;
	while (std::getline(f, line)) {
		if (line.compare(0, 4, "peek") != 0)
			continue;
		std::istringstream is(line.substr(line.find(':') + 1));
		std::vector<int> v;
		unsigned b;
		while (is >> std::hex >> b)
			v.push_back((int)b);
		out.push_back(v);
	}
	return out;
}

int main() {
	const char *data = getenv("SHANNARA_DATA"), *dump = getenv("SHANNARA_JOURNAL_DUMP");
	if (!data || !dump) {
		printf("journal_diff: SHANNARA_DATA / SHANNARA_JOURNAL_DUMP not set, skipped\n");
		return 0;
	}
	Common::GameFiles files;
	Common::Bytes strDat, objDat, exeBytes, fontBytes;
	Legend::MessageFile messages;
	ObjectDat names;
	ExeImage exe;
	Legend::Font font;
	if (!files.setFolder(data) || !files.load("SHANSTR.DAT", strDat) || !messages.load(strDat, true) || !files.load("OBJECT.DAT", objDat) || !names.load(objDat) || !files.load("SHANNARA.EXE", exeBytes) ||
	    !exe.load(exeBytes)) {
		printf("journal_diff: cannot load the game data\n");
		return 1;
	}
	if (!files.load("SHAN102.FNT", fontBytes) || !font.load(fontBytes)) {
		printf("journal_diff: cannot load SHAN102.FNT\n");
		return 1;
	}
	std::vector<std::vector<int> > peeks = readPeeks(dump);
	GameState gs;
	World w(gs);
	Text text(names, w);
	Game game(gs, text, messages, exe);
	registerVerbs(game);
	registerObjectHandlers(game);
	game.resetScratch();
	game.journalFont = &font;
	for (int id = 1; id <= 15; id++)           // what the start of a new game has told the journal: the title, the place and the first page of entries
		if (id == 1 || id == 2 || id >= 11)
			game.journalMark(id);
	game.wr32(game.sp - 64, 15);
	game.wr32(game.sp - 60, 0);
	game.journal_add_entries_(0, game.sp - 64);
	if (getenv("SHANNARA_JOURNAL_TEXT"))
		for (int r = 1; r < 22; r++) {
			std::string s = game.str(game.rd32(game.journalRec(r) + 4));
			printf("record %d:", r);
			for (size_t i = 0; i < s.size() && i < 24; i++)
				printf(s[i] >= 32 ? "%c" : "<%02X>", (unsigned char)s[i]);
			printf("\n");
		}
	int bad = 0;
	const int steps[4] = {0, 3, 4, 5};
	for (size_t step = 0; step < peeks.size() && step < 4; step++) {
		if (step == 1)
			game.journal_add_entry_(3, 0, 0);
		else if (step >= 2) {
			if (step == 2) {
				game.journal_add_entry_(4, 0, 0);
				game.journal_add_entry_(5, 0, 0);
			}
		}
		(void)steps;
		const std::vector<int> &o = peeks[step];
		int diffs = 0;
		const uint32_t table = game.rd32(0xC6688);
		for (size_t r = 0; r * 22 + 22 <= o.size(); r++) {
			for (size_t b = 0; b < 22; b++) {
				if (b >= 4 && b < 8)
					continue;
				if ((int)game.rd8(table + (uint32_t)(r * 22 + b)) != o[r * 22 + b]) {
					if (diffs < 12)
						printf("step %zu record %zu byte %zu: ours %02X oracle %02X\n", step, r, b, game.rd8(table + (uint32_t)(r * 22 + b)), o[r * 22 + b]);
					diffs++;
				}
			}
			if (o[r * 22 + 2] == 0xFF && o[r * 22 + 3] == 0xFF)
				break;
		}
		printf("journal table, step %zu: %d bytes different\n", step, diffs);
		bad += diffs;
	}
	return bad ? 1 : 0;
}
