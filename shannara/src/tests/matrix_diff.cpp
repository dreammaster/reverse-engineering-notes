// Verb x object scan against the original's behaviour: the TSV is written by reversing/scripts/oracle_matrix.py (it holds the game's text, so it stays in game_out/).
//   SHANNARA_DATA=<game folder> SHANNARA_MATRIX=<matrix.tsv> [SHANNARA_MATRIX_VERB=<n>] [SHANNARA_MATRIX_SHOW=<count>]
// Compares, per row (verb, direct object, indirect object): the result, the printed text and the changes (object record prefixes, game flags).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>

#include "common/files.h"
#include "shannara/game.h"
#include "shannara/verbs.h"

using namespace Shannara;

static const size_t kPrefix[6] = {0, 33, 41, 48, 24, 49};

static std::string changes(const GameState &a, const GameState &b) {
	std::string out;
	for (size_t i = 0; i < a.objects.size(); i++) {
		size_t n = kPrefix[a.objects[i].type];
		std::string offs;
		int count = 0;
		for (size_t j = 0; j < n; j++)
			if (a.objects[i].raw[j] != b.objects[i].raw[j] && count++ < 6) {
				char buf[16];
				snprintf(buf, sizeof buf, "%s+%x", offs.empty() ? "" : ",", (unsigned)j);
				offs += buf;
			}
		if (count) {
			char buf[32];
			snprintf(buf, sizeof buf, "%sobj%d:", out.empty() ? "" : ";", (int)i + 1);
			out += buf + offs;
		}
	}
	std::string fl;
	for (int f = 1; f <= 800; f++)
		if (a.flag(f) != b.flag(f)) {
			char buf[16];
			snprintf(buf, sizeof buf, "%s%d", fl.empty() ? "" : ",", f);
			fl += buf;
		}
	if (!fl.empty())
		out += std::string(out.empty() ? "" : ";") + "flags:" + fl;
	return out;
}

static std::string fixText(const std::string &t) {
	std::string r;
	for (size_t i = 0; i < t.size(); i++)
		r += (t[i] == '\x0b' || t[i] == '\r') ? '\n' : t[i];
	return r;
}

#ifdef SHANNARA_GEN_HANDLERS
namespace Shannara { void registerObjectHandlers(Game &g); }
#endif

int main() {
	const char *data = getenv("SHANNARA_DATA"), *matrix = getenv("SHANNARA_MATRIX");
	if (!data || !matrix) {
		printf("matrix_diff: SHANNARA_DATA / SHANNARA_MATRIX not set, skipped\n");
		return 0;
	}
	Common::GameFiles files;
	Common::Bytes strDat, objDat, exeBytes;
	Legend::MessageFile messages;
	ObjectDat names;
	ExeImage exe;
	if (!files.setFolder(data) || !files.load("SHANSTR.DAT", strDat) || !messages.load(strDat, true) || !files.load("OBJECT.DAT", objDat) || !names.load(objDat) ||
	    !files.load("SHANNARA.EXE", exeBytes) || !exe.load(exeBytes)) {
		printf("matrix_diff: cannot load the game data\n");
		return 1;
	}
	GameState base, gs;
	if (getenv("SHANNARA_MATRIX_ROOM")) {       // the matrix was taken in another room (oracle_matrix_room.py)
		int room = atoi(getenv("SHANNARA_MATRIX_ROOM"));
		byte *p = base.at(0xADE96);
		p[0] = (byte)room;
		p[1] = (byte)(room >> 8);
	}
	World w(gs);
	Text text(names, w);
	Game game(gs, text, messages, exe);
	registerVerbs(game);
#ifdef SHANNARA_GEN_HANDLERS
	registerObjectHandlers(game);       // the translated handlers (tools/handlers_gen.py), when built in
#endif

	FILE *f = fopen(matrix, "rb");
	if (!f) {
		printf("matrix_diff: cannot open %s\n", matrix);
		return 1;
	}
	int onlyVerb = getenv("SHANNARA_MATRIX_VERB") ? atoi(getenv("SHANNARA_MATRIX_VERB")) : 0;
	int show = getenv("SHANNARA_MATRIX_SHOW") ? atoi(getenv("SHANNARA_MATRIX_SHOW")) : 3;
	std::map<int, int> rows, bad, shown;
	std::map<int, std::string> verbName;
	char line[8192];
	bool first = true;
	bool seq = getenv("SHANNARA_MATRIX_SEQ") != nullptr;      // oracle_walk.py: the state carries over from row to row
	if (seq)
		gs = base;
	int total = 0, totalBad = 0;
	while (fgets(line, sizeof line, f)) {
		if (first) {
			first = false;
			continue;
		}
		std::string l(line);
		while (!l.empty() && (l[l.size() - 1] == '\n' || l[l.size() - 1] == '\r'))
			l.erase(l.size() - 1);
		std::vector<std::string> col;
		size_t p = 0;
		for (int i = 0; i < 6; i++) {
			size_t q = l.find('\t', p);
			col.push_back(l.substr(p, q - p));
			p = q == std::string::npos ? l.size() : q + 1;
		}
		std::string wantText = p <= l.size() ? l.substr(p) : std::string();
		// oracle_matrix writes the text with its newlines escaped as \n
		std::string t;
		for (size_t i = 0; i < wantText.size(); i++)
			if (wantText[i] == '\\' && i + 1 < wantText.size() && wantText[i + 1] == 'n') { t += '\n'; i++; } else t += wantText[i];
		int verb = atoi(col[0].c_str()), dobj = atoi(col[2].c_str()), iobj = atoi(col[3].c_str()), wantResult = atoi(col[4].c_str());
		if (onlyVerb && verb != onlyVerb)
			continue;
		if (t.compare(0, 4, "ERR ") == 0)     // the oracle itself gave up (a loop that waits for input): nothing to compare
			continue;
		if (seq && verb == 0) {     // oracle_walk.py: a jump to another room
			game.wr16(0xADE96, (uint32_t)dobj);
			continue;
		}
		verbName[verb] = col[1];
		rows[verb]++;
		total++;
		GameState before = seq ? gs : base;
		if (!seq)
			gs = base;
		game.clearOutput();
		game.resetScratch();
		game.setSubject(3);
		if (seq && verb == 16) {        // the direction command: dobj column = direction
			game.wr8(0xCD930, (uint32_t)dobj);
			dobj = 0;
		}
		int r = game.command(verb, dobj, iobj);
		std::string got;
		for (size_t i = 0; i < game.output().size(); i++)
			got += fixText(game.output()[i]);
		std::string gotChanges = changes(before, gs);
		bool ok = r == wantResult && got == t && gotChanges == col[5];
		if (!ok) {
			bad[verb]++;
			totalBad++;
			if (seq && totalBad == 1)
				printf("first difference at row %d\n", total);
			if (shown[verb]++ < show) {
				printf("verb %d %s dobj %d iobj %d:\n  result %d want %d\n  text   [%s]\n  want   [%s]\n  chg    [%s]\n  want   [%s]\n", verb, col[1].c_str(), dobj, iobj, r, wantResult, got.c_str(), t.c_str(),
				       gotChanges.c_str(), col[5].c_str());
			}
		}
	}
	fclose(f);
	for (std::map<int, int>::const_iterator it = rows.begin(); it != rows.end(); ++it)
		printf("verb %2d %-12s %4d rows, %4d different\n", it->first, verbName[it->first].c_str(), it->second, bad[it->first]);
	for (std::map<std::string, int>::const_iterator it = game.stubCalls().begin(); it != game.stubCalls().end(); ++it)
		printf("  unwritten service %-28s %d calls\n", it->first.c_str(), it->second);
	if (getenv("SHANNARA_HITS"))
		for (std::map<int, int>::const_iterator it = game.handlerHits().begin(); it != game.handlerHits().end(); ++it)
			printf("hit %d %d\n", it->first, it->second);
	printf("matrix_diff: %d rows, %d different\n", total, totalBad);
	return 0;
}
