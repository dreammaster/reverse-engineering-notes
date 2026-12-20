// The room picture's regions after entering a room, against a dump of the original (port/src/ui_tool.cpp "regions", window 1):
//   SHANNARA_DATA=<game folder> SHANNARA_REGIONS=<dump file> [SHANNARA_MATRIX_ROOM=n]
// Runs the translated refresh_room? (the original's room entry: picture id, region load, the room handler's enable / disable calls) on the C++ port's services.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "common/files.h"
#include "shannara/game.h"
#include "shannara/verbs.h"

using namespace Shannara;

namespace Shannara {
void registerObjectHandlers(Game &g);
uint32_t refresh_room_(Game &g, uint32_t ecx, uint32_t argp);
}

static Common::GameFiles g_files;
static std::map<int, std::unique_ptr<Legend::RgnFile> > g_rgn;

static const Legend::RgnFile *rgnFile(int n) {
	if (!g_rgn.count(n)) {
		char name[32];
		snprintf(name, sizeof name, "SHAN%03d.RGN", n);
		Common::Bytes b;
		std::unique_ptr<Legend::RgnFile> f(new Legend::RgnFile());
		if (!g_files.load(name, b) || !f->load(b))
			f.reset();
		g_rgn[n] = std::move(f);
	}
	return g_rgn[n].get();
}

int main() {
	const char *data = getenv("SHANNARA_DATA"), *dump = getenv("SHANNARA_REGIONS");
	if (!data || !dump) {
		printf("ui_regions_diff: SHANNARA_DATA / SHANNARA_REGIONS not set, skipped\n");
		return 0;
	}
	Common::Bytes strDat, objDat, exeBytes;
	Legend::MessageFile messages;
	ObjectDat names;
	ExeImage exe;
	if (!g_files.setFolder(data) || !g_files.load("SHANSTR.DAT", strDat) || !messages.load(strDat, true) || !g_files.load("OBJECT.DAT", objDat) || !names.load(objDat) ||
	    !g_files.load("SHANNARA.EXE", exeBytes) || !exe.load(exeBytes)) {
		printf("ui_regions_diff: cannot load the game data\n");
		return 1;
	}
	GameState gs;
	if (getenv("SHANNARA_MATRIX_ROOM")) {
		int room = atoi(getenv("SHANNARA_MATRIX_ROOM"));
		byte *p = gs.at(0xADE96);
		p[0] = (byte)room;
		p[1] = (byte)(room >> 8);
	}
	World w(gs);
	Text text(names, w);
	Game game(gs, text, messages, exe);
	registerVerbs(game);
	registerObjectHandlers(game);
	game.rgnProvider = rgnFile;
	game.resetScratch();
	game.liveRoomRefresh = true;
	game.setFlag(0x16, 1);      // the start of a new game: the fishing spot's picture variant (get_room_pic_id)
	refresh_room_(game, 0, 0);
	game.callObjectHandler(game.currentRoom(), 0x17);       // popup_window_event? (interface event 0x10) does this right after the refresh

	// the original's dump: the lines of window 1
	std::vector<std::string> want, got;
	std::ifstream f(dump);
	std::string line;
	bool inWin = false;
	while (std::getline(f, line)) {
		while (!line.empty() && (line[line.size() - 1] == '\r' || line[line.size() - 1] == ' '))
			line.erase(line.size() - 1);
		if (line.compare(0, 2, "W ") == 0)
			inWin = line.compare(0, 4, "W 1 ") == 0;
		else if (inWin && line.compare(0, 4, "  R ") == 0) {
			size_t p = line.find(" poly ");
			size_t c = line.find(':', p);
			want.push_back(line.substr(0, c));      // the bytes after the colon are record internals
		}
	}
	const std::vector<Region> &rs = game.picRegions().regions();
	for (size_t i = 0; i < rs.size(); i++) {
		char buf[200];
		snprintf(buf, sizeof buf, "  R %u type %d flags %02X rect %d,%d - %d,%d poly %u", (unsigned)i, rs[i].type, rs[i].flags, rs[i].x1, rs[i].y1, rs[i].x2, rs[i].y2, (unsigned)rs[i].poly.size());
		got.push_back(buf);
	}
	int bad = 0;
	for (size_t i = 0; i < want.size() || i < got.size(); i++) {
		std::string a = i < got.size() ? got[i] : "(none)", b = i < want.size() ? want[i] : "(none)";
		if (a != b) {
			bad++;
			printf("region %u:\n  ours %s\n  want %s\n", (unsigned)i, a.c_str(), b.c_str());
		}
	}
	for (std::map<std::string, int>::const_iterator it = game.stubCalls().begin(); it != game.stubCalls().end(); ++it)
		printf("  unwritten service %-28s %d calls\n", it->first.c_str(), it->second);
	{   // the picture and its overlays: SHANNARA_EXPECT_PICS="1403,1406,1408" (base picture, then the overlays in order)
		std::string have = std::to_string((unsigned long)0);
		char b[32];
		snprintf(b, sizeof b, "%X", game.roomPicture());
		have = b;
		for (size_t i = 0; i < game.overlays().size(); i++) {
			snprintf(b, sizeof b, ",%X", game.overlays()[i]);
			have += b;
		}
		printf("pictures: %s\n", have.c_str());
		if (const char *ex = getenv("SHANNARA_EXPECT_PICS"))
			if (have != ex) {
				printf("pictures differ, want %s\n", ex);
				bad++;
			}
	}
	// hover: lines "x y object" recorded from the original's hover target (dword 0xA7E70) after moving the mouse there
	int hoverBad = 0, hoverN = 0;
	if (const char *hv = getenv("SHANNARA_HOVER")) {
		std::ifstream hf(hv);
		int x, y, o;
		while (hf >> x >> y >> o) {
			hoverN++;
			int mine = game.picRegions().objectAt(x, y);
			if (mine != o) {
				hoverBad++;
				printf("hover (%d,%d): ours %d want %d\n", x, y, mine, o);
			}
		}
		printf("hover: %d points, %d different\n", hoverN, hoverBad);
	}
	bad += hoverBad;
	printf("ui_regions_diff: %u regions, %d different\n", (unsigned)want.size(), bad);
	return bad != 0;
}
