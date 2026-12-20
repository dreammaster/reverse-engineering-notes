// build_command_line? (the command line text and the command registers) against vectors answered by the original (reversing/scripts/build_cmd_gen.py):
//   SHANNARA_DATA=<game folder> SHANNARA_BUILDCMD=<vectors.tsv>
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
uint32_t build_command_line_(Game &g, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t argp);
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
	const char *data = getenv("SHANNARA_DATA"), *vec = getenv("SHANNARA_BUILDCMD");
	if (!data || !vec) {
		printf("build_cmd_diff: SHANNARA_DATA / SHANNARA_BUILDCMD not set, skipped\n");
		return 0;
	}
	Common::GameFiles files;
	Common::Bytes strDat, objDat, exeBytes;
	Legend::MessageFile messages;
	ObjectDat names;
	ExeImage exe;
	if (!files.setFolder(data) || !files.load("SHANSTR.DAT", strDat) || !messages.load(strDat, true) || !files.load("OBJECT.DAT", objDat) || !names.load(objDat) ||
	    !files.load("SHANNARA.EXE", exeBytes) || !exe.load(exeBytes)) {
		printf("build_cmd_diff: cannot load the game data\n");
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
		std::istringstream is(line);
		std::string tok[7];
		for (int i = 0; i < 7; i++)
			std::getline(is, tok[i], '\t');
		if (tok[4] == "ERR" || tok[4].empty())
			continue;
		rows++;
		uint32_t a = atoi(tok[0].c_str()), d = atoi(tok[1].c_str()), b = atoi(tok[2].c_str()), c = atoi(tok[3].c_str());
		game.resetScratch();
		game.wr16(0xCD92C, 0);
		const uint32_t buf = 0x7E100000u;
		for (int i = 0; i < 256; i++)
			game.wr8(buf + i, 0);
		game.sp -= 256;
		uint32_t arg = game.sp + 128;
		game.wr32(arg, buf);
		uint32_t r = build_command_line_(game, a, d, b, c, arg);
		std::string s;
		for (int i = 0; i < 255 && game.rd8(buf + i); i++)
			s += (char)game.rd8(buf + i);
		const uint32_t addrs[6] = {0xCD914, 0xCD918, 0xCD920, 0xCD922, 0xCD924, 0xCD92C};
		std::ostringstream ws;
		for (int i = 0; i < 6; i++)
			ws << (i ? " " : "") << game.rd16(addrs[i]);
		std::ostringstream mine;
		mine << r << "\t" << ws.str() << "\t" << hex(s);
		std::string want = tok[4] + "\t" + tok[5] + "\t" + tok[6];
		while (!want.empty() && (want[want.size() - 1] == '\r'))
			want.erase(want.size() - 1);
		if (mine.str() != want) {
			if (++bad <= 8)
				printf("row %d (%u %u %u %u):\n  ours %s\n  want %s\n", rows, a, d, b, c, mine.str().c_str(), want.c_str());
		}
	}
	printf("build_cmd_diff: %d rows, %d different\n", rows, bad);
	return bad != 0;
}
