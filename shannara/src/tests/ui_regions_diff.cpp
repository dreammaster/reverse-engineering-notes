// The room picture's regions after entering a room, against a dump of the original (port/src/ui_tool.cpp "regions", window 1):
//   SHANNARA_DATA=<game folder> SHANNARA_REGIONS=<dump file> [SHANNARA_MATRIX_ROOM=n]
// Runs the translated refresh_room? (the original's room entry: picture id, region load, the room handler's enable / disable calls) on the C++ port's services.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "common/files.h"
#include "shannara/game.h"
#include "shannara/interface.h"
#include "shannara/verbs.h"

using namespace Shannara;

namespace Shannara {
uint32_t sub_1D970(Game &g, uint32_t eax, uint32_t argp);
uint32_t object_get_prop_a_(Game &g, uint32_t eax, uint32_t argp);
uint32_t sub_1D818(Game &g, uint32_t argp);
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
	{
		unsigned n = objDat[0] | (objDat[1] << 8);
		std::vector<byte> pool;
		for (unsigned i = 0; i < n && 2 + i < objDat.size(); i++)
			pool.push_back(objDat[2 + i]);
		game.setNamePool(pool);
	}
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
	// the picture window as drawn from that state against a dump of the original's screen (SHANNARA_PICS = unpacked PIC files, SHANNARA_ORACLE_FRAME = 640x480 indices + DAC)
	if (const char *pics = getenv("SHANNARA_PICS")) if (const char *frame = getenv("SHANNARA_ORACLE_FRAME")) {
		Common::GameFiles pf;
		pf.setFolder(pics);
		PictureSource src(pf);
		Interface ui(game, src);
		Screen s;
		ui.drawRoom(s);
		FILE *fp = fopen(frame, "rb");
		Common::Bytes o(640 * 480 + 768);
		size_t n = fp ? fread(&o[0], 1, o.size(), fp) : 0;
		if (fp) fclose(fp);
		int diff = 0, same = 0;
		if (n == o.size())
			for (int y = 9; y < 301; y++)
				for (int x = 10; x < 538; x++) {
					if ((x >= 256 && x < 352 && y < 192) || (x >= 160 && x < 256 && y >= 256 && y < 320) || (x >= 320 && x < 352 && y >= 224 && y < 256) || (x >= 310 && x < 345 && y >= 230 && y < 270))
						continue;
					if (s.surface().get(x, y) == o[(size_t)y * 640 + x]) same++; else { diff++; if (getenv("SHANNARA_DIFF_LIST") && diff < 15) printf("diff (%d,%d) ours %d oracle %d\n", x, y, s.surface().get(x, y), o[(size_t)y * 640 + x]); if (getenv("SHANNARA_DIFF_BOX")) { static int bx0 = 999, by0 = 999, bx1 = 0, by1 = 0; bx0 = x < bx0 ? x : bx0; by0 = y < by0 ? y : by0; bx1 = x > bx1 ? x : bx1; by1 = y > by1 ? y : by1; if (x == 538 && y == 302) printf("diff box %d,%d-%d,%d\n", bx0, by0, bx1, by1); } }
				}
		printf("picture window: %d pixels equal, %d different%s\n", same, diff, n == o.size() ? "" : " (frame not read)");
		bad += diff != 0 || n != o.size();
	}
	if (getenv("SHANNARA_VERBS_FOR")) {
		Common::GameFiles pf;
		PictureSource src(pf);
		Interface ui(game, src);
		std::vector<std::string> v = ui.verbMenu(atoi(getenv("SHANNARA_VERBS_FOR")));
		std::string all;
		for (size_t i = 0; i < v.size(); i++)
			all += (i ? "," : "") + v[i];
		printf("verbs: %s\n", all.c_str());
	}
	if (const char *cl = getenv("SHANNARA_CLICKS")) {      // "x,y x,y ...": prints what each click did
		Common::GameFiles pf;
		PictureSource src(pf);
		Interface ui(game, src);
		std::string lastSaid;
		std::istringstream is(cl);
		std::string t;
		while (is >> t) {
			int x = 0, y = 0;
			sscanf(t.c_str(), "%d,%d", &x, &y);
			Interface::ClickResult r = ui.click(x, y);
			printf("click %d,%d: %s verb %d dobj %d\n", x, y, r.kind == Interface::ClickResult::kMenu ? "menu" : r.kind == Interface::ClickResult::kCommand ? "command" : "nothing", r.verb, r.dobj);
			std::string said = ui.run(r);
			if (!said.empty()) {
				printf("  text: %s\n", said.c_str());
				lastSaid = said;
			}
		}
		if (const char *mf = getenv("SHANNARA_MENU_FRAME")) {       // the verb column while the menu is open
			Screen s;
			Common::Bytes fd;
			Legend::Font font;
			g_files.load("SHAN101.FNT", fd);
			font.load(fd);
			Common::GameFiles pfm;
			pfm.setFolder(getenv("SHANNARA_PICS"));
			PictureSource srcm(pfm);
			Interface uim(game, srcm);
			{ int mx = 286, my = 93; if (const char *mc = getenv("SHANNARA_MENU_CLICK")) sscanf(mc, "%d,%d", &mx, &my); uim.click(mx, my); }
			uim.drawScreen(s, font);
			FILE *fp = fopen(mf, "rb");
			Common::Bytes o(640 * 480 + 768);
			size_t n = fp ? fread(&o[0], 1, o.size(), fp) : 0;
			if (fp) fclose(fp);
			int d = 0;
			if (n == o.size())
				for (int y = 60; y < 145; y++)
					for (int x = 541; x < 640; x++)
						d += s.surface().get(x, y) != o[(size_t)y * 640 + x];
			if (n == o.size()) {     // the rest of the screen except the parts not yet driven from the game state (inventory strip, held item), the animation boxes and the pointer
				int rest = 0;
				for (int y = 0; y < 480; y++)
					for (int x = 0; x < 640; x++) {
						if ((x >= 256 && x < 352 && y < 192) || (x >= 160 && x < 256 && y >= 256 && y < 320) || (x >= 320 && x < 352 && y >= 224 && y < 256) || (x >= 290 && x < 330 && y >= 245 && y < 270) || (x >= 284 && x < 310 && y >= 90 && y < 125))
							continue;
						if (s.surface().get(x, y) != o[(size_t)y * 640 + x]) { rest++; if (getenv("SHANNARA_DIFF_LIST") && rest < 6) printf("screen diff (%d,%d) ours %d oracle %d\n", x, y, s.surface().get(x, y), o[(size_t)y * 640 + x]); }
					}
				printf("whole screen: %d pixels different\n", rest);
				bad += rest;
			}
			printf("verb column: %d pixels different%s\n", d, n == o.size() ? "" : " (frame not read)");
			bad += d + (n != o.size());
		}
		if (const char *fr = getenv("SHANNARA_CLICK_FRAME")) if (const char *pics2 = getenv("SHANNARA_PICS")) {      // the screen after those clicks against the original's (message window and picture window)
			Common::GameFiles pf2;
			pf2.setFolder(pics2);
			PictureSource src2(pf2);
			Interface ui2(game, src2);
			Screen s;
			ui2.drawRoom(s);
			Common::Bytes fd;
			Legend::Font font;
			if (!g_files.load("SHAN110.FNT", fd) || !font.load(fd)) { printf("no font\n"); bad++; }
			else s.showMessage(font, lastSaid);
			FILE *fp = fopen(fr, "rb");
			Common::Bytes o(640 * 480 + 768);
			size_t n = fp ? fread(&o[0], 1, o.size(), fp) : 0;
			if (fp) fclose(fp);
			int dm = 0, dp = 0;
			if (n == o.size()) {
				for (int y = 306; y < 366; y++)
					for (int x = 10; x < 538; x++)
						dm += s.surface().get(x, y) != o[(size_t)y * 640 + x];
				for (int y = 9; y < 301; y++)
					for (int x = 10; x < 538; x++) {
						if ((x >= 256 && x < 352 && y < 192) || (x >= 160 && x < 256 && y >= 256 && y < 320) || (x >= 320 && x < 352 && y >= 224 && y < 256) || (x >= 10 && x < 60 && y >= 190 && y < 230) || (getenv("SHANNARA_PTR_BOX") && x >= 600 && x < 640 && y >= 290 && y < 320) || (x >= 290 && x < 330 && y >= 245 && y < 270) || (getenv("SHANNARA_DIALOG_CLICKS") && x >= 8 && x < 8 && y < 0) || (getenv("SHANNARA_GOTO_CLICK") && y >= 279 && y < 302 && x >= 150 && x < 400))
							continue;
						if (s.surface().get(x, y) != o[(size_t)y * 640 + x]) { dp++; if (getenv("SHANNARA_DIFF_LIST") && dp < 8) printf("pic diff (%d,%d) ours %d oracle %d\n", x, y, s.surface().get(x, y), o[(size_t)y * 640 + x]); }
					}
			}
			printf("after the clicks: message window %d different, picture window %d different%s\n", dm, dp, n == o.size() ? "" : " (frame not read)");
			bad += dm + dp + (n != o.size());
		}
	}
	if (const char *hf = getenv("SHANNARA_HOVER_FRAME")) if (const char *pics3 = getenv("SHANNARA_PICS")) if (const char *at = getenv("SHANNARA_HOVER_AT")) {   // "x,y": the label drawn for the pointer there against the original's frame
		int hx = 0, hy = 0;
		sscanf(at, "%d,%d", &hx, &hy);
		Common::GameFiles pf3;
		pf3.setFolder(pics3);
		PictureSource src3(pf3);
		Interface ui3(game, src3);
		Screen s;
		ui3.drawRoom(s);
		Common::Bytes fd;
		Legend::Font font;
		std::string label = ui3.hoverLabel(hx, hy);
		{ Common::Bytes fd0; Legend::Font f0; if (g_files.load("SHAN101.FNT", fd0) && f0.load(fd0)) printf("width %d\n", f0.textWidthOutlined(label)); }
		if (!g_files.load("SHAN101.FNT", fd) || !font.load(fd)) { printf("no font\n"); bad++; }
		else s.showHoverName(font, label);
		FILE *fp = fopen(hf, "rb");
		Common::Bytes o(640 * 480 + 768);
		size_t n = fp ? fread(&o[0], 1, o.size(), fp) : 0;
		if (fp) fclose(fp);
		int d = 0;
		if (n == o.size())
			for (int y = 270; y < 301; y++)
				for (int x = 256; x < 450; x++)
					if (!(x >= 290 && x < 330 && y >= 245 && y < 270) || (getenv("SHANNARA_DIALOG_CLICKS") && x >= 8 && x < 8 && y < 0) || (getenv("SHANNARA_GOTO_CLICK") && y >= 279 && y < 302 && x >= 150 && x < 400))
						if (s.surface().get(x, y) != o[(size_t)y * 640 + x]) { d++; if (getenv("SHANNARA_DIFF_LIST") && d % 100 == 1) printf("hover diff (%d,%d) ours %d oracle %d\n", x, y, s.surface().get(x, y), o[(size_t)y * 640 + x]); }
		{   // where the original put the name: the box of the pixels that differ from the bare picture
			Screen bare;
			ui3.drawRoom(bare);
			int ox0 = 999, oy0 = 999, ox1 = 0, oy1 = 0;
			for (int y = 270; y < 301; y++) for (int x = 150; x < 450; x++)
				if (n == o.size() && o[(size_t)y * 640 + x] != bare.surface().get(x, y) && !(x >= 290 && x < 330 && y >= 245 && y < 270) || (getenv("SHANNARA_DIALOG_CLICKS") && x >= 8 && x < 8 && y < 0) || (getenv("SHANNARA_GOTO_CLICK") && y >= 279 && y < 302 && x >= 150 && x < 400)) { ox0 = x < ox0 ? x : ox0; ox1 = x > ox1 ? x : ox1; oy0 = y < oy0 ? y : oy0; oy1 = y > oy1 ? y : oy1; }
			printf("label box in the original %d,%d-%d,%d\n", ox0, oy0, ox1, oy1);
		}
		printf("hover label '%s': %d pixels different%s\n", label.c_str(), d, n == o.size() ? "" : " (frame not read)");
		bad += d + (n != o.size());
	}
	{ uint32_t sp0 = game.sp; game.sp -= 256; uint32_t m = sub_1D818(game, game.sp + 128); game.sp = sp0; printf("exits mask %X\n", m); }
	{ uint32_t sp0 = game.sp; game.sp -= 256; uint32_t l = sub_1D970(game, 3, game.sp + 128); game.sp = sp0; printf("inventory list at %X count %u:", l, game.rd32(0xCD910)); for (uint32_t i = 0; i < game.rd32(0xCD910); i++) { uint32_t o = game.rd32(l + 4 * i); printf(" [%X prop_a %X]", o, object_get_prop_a_(game, o & 0xFFFF, 0)); } printf("\n"); }
	if (const char *rp = getenv("SHANNARA_ROOMPICS")) {      // every room: the picture the room entry loads against get_room_pic_id of the original, and a draw
		std::ifstream rf(rp);
		int room, pid, rooms = 0, badp = 0, drawn = 0;
		std::string pid_s;
		Common::GameFiles pfr;
		pfr.setFolder(getenv("SHANNARA_PICS") ? getenv("SHANNARA_PICS") : ".");
		PictureSource srcr(pfr);
		Interface uir(game, srcr);
		while (rf >> room >> pid_s) {
			if (pid_s == "ERR") continue;
			pid = atoi(pid_s.c_str());
			game.resetScratch();
			game.setFlag(0x16, 0);
			game.wr16(0xADE96, (uint32_t)room);
			if (getenv("SHANNARA_ROOMS_VERBOSE")) { fprintf(stderr, "room %d\n", room); fflush(stderr); }
			uir.enterRoom();
			rooms++;
			uint32_t got = game.roomPicture();
			if (pid != 0x32 && got != (uint32_t)pid) {
				if (++badp < 6) printf("room %d: picture %X want %X\n", room, got, pid);
			}
			if (pid != 0x32 && srcr.get(got)) drawn++;
		}
		printf("rooms: %d, picture differences %d, pictures readable %d\n", rooms, badp, drawn);
		bad += badp;
	}
	if (const char *gf = getenv("SHANNARA_GOTO_FRAME")) if (const char *gr = getenv("SHANNARA_GOTO")) {      // a whole screen after entering room N against the original's (the pointer at 30,200 excluded)
		Common::GameFiles pfg;
		pfg.setFolder(getenv("SHANNARA_PICS"));
		PictureSource srcg(pfg, &g_files);
		Interface uig(game, srcg);
		game.setFlag(0x16, 0);
		uig.begin();
		uig.setTail(0);
		uig.gotoRoom(atoi(gr));
		if (const char *gc = getenv("SHANNARA_GOTO_CLICK")) {
			int cx = 0, cy = 0;
			sscanf(gc, "%d,%d", &cx, &cy);
			uig.pointerClicked(cx, cy);
			printf("after the click: room %d, message: %s\n", uig.room(), uig.message().c_str());
		}
		if (const char *gi = getenv("SHANNARA_DIALOG_ID"))
			uig.startDialog((unsigned)atoi(gi), 0xE00);
		if (const char *gd = getenv("SHANNARA_DIALOG_CLICKS")) {
			int n = atoi(gd);
			for (int k = 0; k < n; k++)
				uig.pointerClicked(31, 200);
			printf("dialog lines %d, at %d active %d\n", (int)uig.dialogLines().size(), n, (int)uig.dialogActive()); for (size_t q = 0; q < uig.dialogLines().size(); q++) printf("  line %d speaker %X portrait %X: %s\n", (int)q, uig.dialogLines()[q].speaker, uig.dialogLines()[q].portrait, uig.dialogLines()[q].text.c_str());
		}
		uig.pointerMoved(30, 200);
		Screen s;
		bool ok = uig.render(s);
		FILE *fp = fopen(gf, "rb");
		Common::Bytes o(640 * 480 + 768);
		size_t n = fp ? fread(&o[0], 1, o.size(), fp) : 0;
		if (fp) fclose(fp);
		int d = 0;
		if (ok && n == o.size())
			for (int y = 0; y < 480; y++)
				for (int x = 0; x < 640; x++) {
					if ((x >= 25 && x < 50 && y >= 198 && y < 225) || (y >= 366 && y < 369 && x >= 12 && x < 277) || (x >= 290 && x < 330 && y >= 245 && y < 270) || (getenv("SHANNARA_DIALOG_CLICKS") && x >= 8 && x < 8 && y < 0) || (getenv("SHANNARA_GOTO_CLICK") && y >= 279 && y < 302 && x >= 150 && x < 400))
						continue;
					if (s.surface().get(x, y) != o[(size_t)y * 640 + x]) { d++; if (getenv("SHANNARA_DIFF_LIST") && (d % 60 == 1 || d < 4)) printf("goto diff (%d,%d) ours %d oracle %d\n", x, y, s.surface().get(x, y), o[(size_t)y * 640 + x]); }
				}
		if (const char *dp = getenv("SHANNARA_DUMP_SCREEN")) { FILE *df = fopen(dp, "wb"); if (df) { fwrite(s.surface().pixels(), 1, 640 * 480, df); fclose(df); } }
		printf("room %s whole screen: %d pixels different%s\n", gr, d, ok && n == o.size() ? "" : " (not rendered / frame not read)");
		bad += d + !(ok && n == o.size());
	}
	if (const char *af = getenv("SHANNARA_ANIM_FRAME")) {       // the start room with its animation: does some moment of ours show the oracle frame's animated box?
		Common::GameFiles pfa;
		pfa.setFolder(getenv("SHANNARA_PICS"));
		PictureSource srca(pfa, &g_files);
		Interface uia(game, srca);
		game.setFlag(0x16, 1);
		uia.begin();
		uia.setTail(0);
		uia.gotoRoom(88);
		printf("anim test: room %d picture %X overlays %d sequences %d\n", uia.room(), (unsigned)game.roomPicture(), (int)game.overlays().size(), (int)game.sequences().size());
		FILE *fp = fopen(af, "rb");
		Common::Bytes o(640 * 480 + 768);
		size_t n = fp ? fread(&o[0], 1, o.size(), fp) : 0;
		if (fp) fclose(fp);
		int x0 = 300, x1 = 330, y0 = 252, y1 = 264;
		if (const char *bx = getenv("SHANNARA_ANIM_BOX")) sscanf(bx, "%d,%d,%d,%d", &x0, &y0, &x1, &y1);
		int best = 1 << 30, bestT = -1, bestWin = 1 << 30, bestWinT = -1;
		std::string matches;
		for (int t = 0; t < 30000 && n == o.size(); t += 50) {
			Screen s;
			uia.render(s);
			int d = 0;
			for (int y = y0; y < y1; y++)
				for (int x = x0; x < x1; x++)
					d += s.surface().get(x, y) != o[(size_t)y * 640 + x];
			if (t == 0) { int bx0 = 999, bx1 = -1, by0 = 999, by1 = -1, cnt = 0; for (int y = 9; y < 301; y++) for (int x = 10; x < 538; x++) if (s.surface().get(x, y) != o[(size_t)y * 640 + x]) { cnt++; bx0 = std::min(bx0, x); bx1 = std::max(bx1, x); by0 = std::min(by0, y); by1 = std::max(by1, y); } printf("picture window differences %d in %d,%d - %d,%d\n", cnt, bx0, by0, bx1, by1); }
			if (0) { for (int x = x0 + 2; x < x0 + 26; x++) printf("%d/%d ", s.surface().get(x, 258), o[258 * 640 + x]); printf("\n"); }
			{ int pd = 0; for (int y = 9; y < 301; y++) for (int x = 10; x < 538; x++) pd += s.surface().get(x, y) != o[(size_t)y * 640 + x]; if (pd < bestWin) { bestWin = pd; bestWinT = t; } }
			if (d < best) { best = d; bestT = t; }
			if (d == 0 && matches.size() < 80) matches += std::to_string(t) + " ";
			if (t == 350 && getenv("SHANNARA_ANIM_MAP")) { for (int by = 9; by < 301; by += 16) { for (int bx = 10; bx < 538; bx += 16) { int cnt = 0; for (int y = by; y < by + 16 && y < 301; y++) for (int x = bx; x < bx + 16 && x < 538; x++) cnt += s.surface().get(x, y) != o[(size_t)y * 640 + x]; printf("%c", cnt == 0 ? '.' : cnt < 10 ? '+' : '#'); } printf("\n"); } }
			uia.advance(50);
		}
		printf("whole picture window: best %d different at t=%d ms\n", bestWin, bestWinT);
		printf("animation box: best %d different at t=%d ms; exact at: %s\n", best, bestT, matches.c_str());
		bad += best != 0;
	}
	if (const char *sf = getenv("SHANNARA_START_FRAME")) {       // the start room after some clicks (a sequence "x,y x,y ...") against a whole frame of the original
		Common::GameFiles pfs;
		pfs.setFolder(getenv("SHANNARA_PICS"));
		PictureSource srcs(pfs, &g_files);
		Interface uis(game, srcs);
		game.setFlag(0x16, 1);
		uis.begin();
		uis.gotoRoom(88);
		uis.setTail(277);
		std::istringstream is(getenv("SHANNARA_START_CLICKS") ? getenv("SHANNARA_START_CLICKS") : "");
		std::string t;
		while (is >> t) {
			int x = 0, y = 0;
			sscanf(t.c_str(), "%d,%d", &x, &y);
			uis.pointerClicked(x, y);
		}
		if (const char *keys = getenv("SHANNARA_START_KEYS"))        // keys for the journal ('+' and '-' turn pages)
			for (; *keys; keys++)
				uis.journalKey(*keys);
		{
			int px = 30, py = 200;
			if (const char *pp = getenv("SHANNARA_START_PTR"))
				sscanf(pp, "%d,%d", &px, &py);
			uis.pointerMoved(px, py);
		}
		Screen s;
		bool ok = uis.render(s);
		FILE *fp = fopen(sf, "rb");
		Common::Bytes o(640 * 480 + 768);
		size_t n = fp ? fread(&o[0], 1, o.size(), fp) : 0;
		if (fp) fclose(fp);
		int d = 0;
		if (ok && n == o.size())
			for (int y = 0; y < 480; y++)
				for (int x = 0; x < 640; x++) {
					if ((x >= 25 && x < 50 && y >= 198 && y < 225) || (x >= 256 && x < 352 && y < 192) || (x >= 160 && x < 256 && y >= 256 && y < 320) || (x >= 320 && x < 352 && y >= 224 && y < 256) || (x >= 290 && x < 330 && y >= 245 && y < 270) || (x >= 284 && x < 310 && y >= 90 && y < 125) || (x >= 560 && x < 570 && y >= 300 && y < 303) || (y == 0 && x >= 460) || (getenv("SHANNARA_START_KEYS") && x >= 380 && x < 420 && y >= 150 && y < 185))
						continue;
					if (s.surface().get(x, y) != o[(size_t)y * 640 + x]) { d++; if (getenv("SHANNARA_DIFF_LIST") && d < 8) printf("start diff (%d,%d) ours %d oracle %d\n", x, y, s.surface().get(x, y), o[(size_t)y * 640 + x]); }
				}
		if (const char *dp = getenv("SHANNARA_DUMP_SCREEN")) { FILE *df = fopen(dp, "wb"); if (df) { fwrite(s.surface().pixels(), 1, 640 * 480, df); fclose(df); } }
		printf("start room after clicks: %d pixels different%s; message: %s\n", d, ok && n == o.size() ? "" : " (not rendered / frame not read)", uis.message().c_str());
		bad += d + !(ok && n == o.size());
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
