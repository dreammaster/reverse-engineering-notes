// sub_105B0 (the verbs offered for an object) against vectors answered by the original (reversing/scripts/verb_list_gen.py):
//   SHANNARA_DATA=<game folder> SHANNARA_VERBLIST=<vectors.tsv>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include "common/files.h"
#include "shannara/game.h"
#include "shannara/verbs.h"

using namespace Shannara;

namespace Shannara {
uint32_t object_get_display_name_(Game &g, uint32_t eax, uint32_t argp);
uint32_t object_get_name_(Game &g, uint32_t eax, uint32_t argp);
void registerObjectHandlers(Game &g);
uint32_t sub_105B0(Game &g, uint32_t eax, uint32_t edx, uint32_t argp);
}

static std::string hex(const std::string &s) {
	static const char *d = "0123456789abcdef";
	std::string r;
	for (size_t i = 0; i < s.size(); i++) {
		r += d[(unsigned char)s[i] >> 4];
		r += d[s[i] & 15];
	}
	return r;
}

int main() {
	const char *data = getenv("SHANNARA_DATA"), *vec = getenv("SHANNARA_VERBLIST");
	if (!data || !vec) {
		printf("verb_list_diff: SHANNARA_DATA / SHANNARA_VERBLIST not set, skipped\n");
		return 0;
	}
	Common::GameFiles files;
	Common::Bytes strDat, objDat, exeBytes;
	Legend::MessageFile messages;
	ObjectDat names;
	ExeImage exe;
	if (!files.setFolder(data) || !files.load("SHANSTR.DAT", strDat) || !messages.load(strDat, true) || !files.load("OBJECT.DAT", objDat) || !names.load(objDat) ||
	    !files.load("SHANNARA.EXE", exeBytes) || !exe.load(exeBytes)) {
		printf("verb_list_diff: cannot load the game data\n");
		return 1;
	}
	GameState gs;
	World w(gs);
	Text text(names, w);
	Game game(gs, text, messages, exe);
	registerVerbs(game);
	registerObjectHandlers(game);
	if (getenv("SHANNARA_DBG")) { printf("rd32 1DAA9=%X 1DAA4=%X 1DAA0=%X 1DAB6=%X\n", game.rd32(0x1DAA9), game.rd32(0x1DAA4), game.rd32(0x1DAA0), game.rd32(0x1DAB6)); }
	{   // what load_object_dat? does at startup: the name / description pool
		unsigned n = objDat[0] | (objDat[1] << 8);
		std::vector<byte> pool;
		for (unsigned i = 0; i < n && 2 + i < objDat.size(); i++)
			pool.push_back(objDat[2 + i]);
		game.setNamePool(pool);
	}
	if (getenv("SHANNARA_DBG")) { uint32_t p = object_get_display_name_(game, getenv("SHANNARA_DBG")[0] == 0x31 ? 35 : 94, 0); printf("name(94)=%X '%s' pool %02X%02X\n", p, game.str(p).c_str(), game.rd8(0xCD9D0), game.rd8(0xCD9D1)); p = object_get_name_(game, 94, 0); printf("name=%X '%s' text '%s'\n", p, game.str(p).c_str(), ""); }
	std::ifstream f(vec);
	std::string line;
	int rows = 0, bad = 0;
	while (std::getline(f, line)) {
		while (!line.empty() && (line[line.size() - 1] == '\r'))
			line.erase(line.size() - 1);
		size_t tab = line.find('\t');
		if (tab == std::string::npos || line.compare(tab + 1, 3, "ERR") == 0)
			continue;
		rows++;
		uint32_t obj = atoi(line.substr(0, tab).c_str());
		std::string want = line.substr(tab + 1);
		game.resetScratch();
		game.sp -= 256;
		const uint32_t buf = 0x7E100000u;
		for (int i = 0; i < 128; i++)
			game.wr8(buf + i, 0);
		sub_105B0(game, obj, buf, game.sp + 128);
		std::string mine;
		for (int i = 0; i < 30 && game.rd32(buf + 4 * i); i++)
			mine += (i ? " " : "") + std::to_string((unsigned long)game.rd32(buf + 4 * i));
		if (mine != want && ++bad <= 8)
			printf("object %u: ours [%s] want [%s]\n", obj, mine.c_str(), want.c_str());
	}
	printf("verb_list_diff: %d objects, %d different\n", rows, bad);
	return bad != 0;
}
