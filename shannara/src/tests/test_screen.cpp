// The main screen against the original's: SHANNARA_DATA (game folder), SHANNARA_PICS (unpacked PIC files) and SHANNARA_ORACLE_FRAME, a dump of the original's screen
// written by the oracle front end (640 x 480 palette indices followed by the 768 DAC bytes; port/build/shannara_win.exe with WIN_SCRIPT "snap FILE.png" writes FILE.png.idx)
// taken in the first room of the game after the arrival text. Compared: the picture window with the room's picture and the visible overlays, the two bevels, and the text window.
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cstring>

#include "common/files.h"
#include "legend/messages.h"
#include "shannara/screen.h"

static int load(Common::GameFiles &f, const char *name, size_t entry, Legend::PicImage &im) {
	Common::Bytes d;
	Legend::PicFile pf;
	return f.load(name, d) && pf.load(d, false) && pf.decode(entry, im);
}

int main() {
	const char *pics = getenv("SHANNARA_PICS"), *frame = getenv("SHANNARA_ORACLE_FRAME");
	if (!pics || !frame) {
		printf("test_screen: SHANNARA_PICS / SHANNARA_ORACLE_FRAME not set, skipped\n");
		return 0;
	}
	Common::GameFiles f;
	f.setFolder(pics);
	Legend::PicImage room, book, pole;
	Shannara::InterfaceArt art;
	Common::Bytes pic0;
	if (!f.load("SHAN000.PIC", pic0) || !art.load(pic0)) {
		printf("test_screen: cannot load SHAN000.PIC\n");
		return 1;
	}
	if ( !load(f, "SHAN020.PIC", 3, room) || !load(f, "SHAN020.PIC", 6, pole) || !load(f, "SHAN020.PIC", 8, book)) {
		printf("test_screen: cannot load the pictures\n");
		return 1;
	}
	Shannara::Screen s;
	s.setTail(277);                                        // (the arrival message leaves its black strip over the inventory panel)
	s.drawMainFrame(art.backdrop);
	s.drawInterface(art, (1u << 2) | (1u << 6));           // the first room has exits east and west
	{
		Legend::PicImage slot, knife;                         // Jak starts with his knife (icon 0x102)
		if (!load(f, "SHAN001.PIC", 0, slot) || !load(f, "SHAN001.PIC", 2, knife)) {
			printf("test_screen: cannot load the inventory pictures\n");
			return 1;
		}
		std::vector<const Legend::PicImage *> start(1, &knife);
		s.drawInventory(slot, start);
	}
	s.showRoomPicture(room);
	Common::Rect pw = Shannara::Screen::pictureWindow();
	s.drawPicture(pole, pw.left + pole.x, pw.top + pole.y);
	s.drawPicture(book, pw.left + book.x, pw.top + book.y);

	FILE *fp = fopen(frame, "rb");
	if (!fp) {
		printf("test_screen: cannot open %s\n", frame);
		return 1;
	}
	Common::Bytes o(640 * 480 + 768);
	size_t n = fread(&o[0], 1, o.size(), fp);
	fclose(fp);
	if (n != o.size()) {
		printf("test_screen: short frame file\n");
		return 1;
	}
	int bad = 0, same = 0;
	// The whole screen except the boxes where the room's animation sequences (willow branches, water; load_pic_sequence?) show the frame the oracle happened to be at
	// and the mouse pointer.
	int x0 = 0, y0 = 0, x1 = 640, y1 = 480;
	const char *dump = getenv("SHANNARA_DIFF_PPM");
	for (int y = y0; y < y1; y++)
		for (int x = x0; x < x1; x++) {
			if (x >= 310 && x < 345 && y >= 230 && y < 270)
				continue;                              // the mouse pointer the oracle front end draws
			if ((x >= 256 && x < 352 && y < 192) || (x >= 160 && x < 256 && y >= 256 && y < 320) || (x >= 320 && x < 352 && y >= 224 && y < 256))
				continue;                              // animation boxes
			if (s.surface().get(x, y) == o[(size_t)y * 640 + x])
				same++;
			else if (bad++ < 12)
				printf("diff at (%d,%d): ours %d oracle %d\n", x, y, s.surface().get(x, y), o[(size_t)y * 640 + x]);
		}
	if (getenv("SHANNARA_DIFF_MAP")) {
		for (int cy = 0; cy < 12; cy++) {
			for (int cx = 0; cx < 17; cx++) {
				int n = 0;
				for (int y = cy * 32; y < cy * 32 + 32 && y < y1; y++)
					for (int x = cx * 32; x < cx * 32 + 32 && x < x1; x++)
						n += s.surface().get(x, y) != o[(size_t)y * 640 + x];
				printf("%5d", n);
			}
			printf("\n");
		}
	}
	int palBad = 0;
	for (int i = 0; i < 768; i++)
		if (s.surface().palette[i] != o[640 * 480 + i]) {
			palBad++;
			printf("palette byte %d (colour %d): ours %d oracle %d\n", i, i / 3, s.surface().palette[i], o[640 * 480 + i]);
		}
	printf("whole screen: %d pixels equal, %d different; palette bytes different: %d\n", same, bad, palBad);
	(void)dump;

	// the message window with text: SHANNARA_ORACLE_TEXT_FRAME = a dump of the original's screen with the opening message showing (the second click of the arrival), SHANNARA_TEXT_PREFIX = the
	// beginning of that message (the test finds the string in SHANSTR.DAT; the text itself is not kept in the sources), SHANNARA_DATA = game folder
	const char *tframe = getenv("SHANNARA_ORACLE_TEXT_FRAME"), *prefix = getenv("SHANNARA_TEXT_PREFIX"), *data = getenv("SHANNARA_DATA");
	int textBad = 0;
	if (tframe && prefix && data) {
		Common::GameFiles g;
		Common::Bytes sd, fd;
		Legend::MessageFile mf;
		Legend::Font font;
		if (!g.setFolder(data) || !g.load("SHANSTR.DAT", sd) || !mf.load(sd, true) || !g.load("SHAN110.FNT", fd) || !font.load(fd)) {
			printf("test_screen: cannot load the text data\n");
			return 1;
		}
		std::string msg;
		for (size_t b = 0; b < mf.blockCount() && msg.empty(); b++)
			for (size_t i = 0; i < mf.stringCount(b); i++) {
				std::string t = mf.string(b, i);
				if (t.compare(0, strlen(prefix), prefix) == 0) {
					msg = t;
					break;
				}
			}
		FILE *tf = fopen(tframe, "rb");
		Common::Bytes to(640 * 480 + 768);
		if (msg.empty() || !tf || fread(&to[0], 1, to.size(), tf) != to.size()) {
			printf("test_screen: message or text frame not found\n");
			return 1;
		}
		fclose(tf);
		s.showMessage(font, msg);
		for (int y = 306; y < 366; y++)
			for (int x = 10; x < 539; x++)
				textBad += s.surface().get(x, y) != to[(size_t)y * 640 + x];
		printf("message window: %d pixels different\n", textBad);
	} else {
		printf("message window skipped\n");
	}
	// verb column, command line and held item: SHANNARA_ORACLE_VERB_FRAME shows "verbs" = SHANNARA_VERBS (comma separated) and the command line SHANNARA_COMMAND; SHANNARA_ORACLE_HELD_FRAME the
	// journal (SHAN001.PIC entry 8) in the hand. Only the parts the room's animation boxes do not touch are compared.
	const char *vframe = getenv("SHANNARA_ORACLE_VERB_FRAME"), *verbs = getenv("SHANNARA_VERBS"), *command = getenv("SHANNARA_COMMAND"), *hframe = getenv("SHANNARA_ORACLE_HELD_FRAME");
	int extraBad = 0;
	if (vframe && verbs && command && data) {
		Common::GameFiles g;
		Common::Bytes fd;
		Legend::Font font;
		FILE *vf = fopen(vframe, "rb");
		Common::Bytes vo(640 * 480 + 768);
		if (!g.setFolder(data) || !g.load("SHAN101.FNT", fd) || !font.load(fd) || !vf || fread(&vo[0], 1, vo.size(), vf) != vo.size()) {
			printf("test_screen: cannot load the verb frame or font\n");
			return 1;
		}
		fclose(vf);
		std::vector<std::string> list;
		for (std::string v(verbs); !v.empty();) {
			size_t c = v.find(',');
			list.push_back(v.substr(0, c));
			v = c == std::string::npos ? std::string() : v.substr(c + 1);
		}
		s.showVerbs(font, list);
		s.showCommandLine(font, command);
		for (int y = 60; y < 145; y++)
			for (int x = 541; x < 640; x++)
				extraBad += s.surface().get(x, y) != vo[(size_t)y * 640 + x];
		for (int y = 270; y < 305; y++)
			for (int x = 256; x < 450; x++)
				extraBad += s.surface().get(x, y) != vo[(size_t)y * 640 + x];
		printf("verb column and command line: %d pixels different\n", extraBad);
	}
	if (hframe && data) {
		Legend::PicImage held;
		Common::GameFiles g;
		FILE *hf = fopen(hframe, "rb");
		Common::Bytes ho(640 * 480 + 768);
		if (!g.setFolder(data) || !hf || fread(&ho[0], 1, ho.size(), hf) != ho.size() || !load(f, "SHAN001.PIC", 8, held)) {
			printf("test_screen: cannot load the held item frame\n");
			return 1;
		}
		fclose(hf);
		s.drawHeldItem(held);
		int heldBad = 0;
		for (int y = 366; y < 480; y++)
			for (int x = 540; x < 640; x++)
				heldBad += s.surface().get(x, y) != ho[(size_t)y * 640 + x];
		printf("held item panel: %d pixels different\n", heldBad);
		extraBad += heldBad;
	}
	// the inventory strip with items: SHANNARA_ORACLE_INV_FRAME shows five items whose icons are SHAN000.PIC entry 55 and SHAN001.PIC entries 28, 86, 1, 2 (list order)
	const char *iframe = getenv("SHANNARA_ORACLE_INV_FRAME");
	if (iframe) {
		Legend::PicImage slot, icon[5];
		FILE *inf = fopen(iframe, "rb");
		Common::Bytes io(640 * 480 + 768);
		if (!inf || fread(&io[0], 1, io.size(), inf) != io.size() || !load(f, "SHAN001.PIC", 0, slot) || !load(f, "SHAN000.PIC", 55, icon[0]) || !load(f, "SHAN001.PIC", 28, icon[1]) ||
		    !load(f, "SHAN001.PIC", 86, icon[2]) || !load(f, "SHAN001.PIC", 1, icon[3]) || !load(f, "SHAN001.PIC", 2, icon[4])) {
			printf("test_screen: cannot load the inventory frame or icons\n");
			return 1;
		}
		fclose(inf);
		std::vector<const Legend::PicImage *> list;
		for (int i = 0; i < 5; i++)
			list.push_back(&icon[i]);
		s.drawInventory(slot, list);
		int invBad = 0;
		for (int y = 366; y < 480; y++)
			for (int x = 180; x < 504; x++)                  // (not the scroll arrows at the right: their shade changes with the item count, see milestones)
				if (s.surface().get(x, y) != io[(size_t)y * 640 + x]) { invBad++; if (getenv("SHANNARA_DIFF_LIST") && invBad < 12) printf("inv diff (%d,%d) ours %d oracle %d\n", x, y, s.surface().get(x, y), io[(size_t)y * 640 + x]); }
		printf("inventory strip: %d pixels different\n", invBad);
		extraBad += invBad;
	}
	// the journal: SHANNARA_ORACLE_JOURNAL_FRAME (first page, mouse pointer at 400,160), the heading text in SHANNARA_JOURNAL_HEADING; the title is string 0 of block 19 of SHANSTR.DAT.
	// SHANNARA_FLICS = folder with the unpacked 1910.FLC (opening animation; without it the left page x < 160 is not compared). The mouse pointer is not compared.
	const char *jframe = getenv("SHANNARA_ORACLE_JOURNAL_FRAME"), *heading = getenv("SHANNARA_JOURNAL_HEADING");
	if (jframe && heading && data) {
		Shannara::Screen::JournalArt art;
		Common::GameFiles g;
		Common::Bytes sd, fd;
		Legend::MessageFile mf;
		Legend::Font font;
		FILE *jf = fopen(jframe, "rb");
		Common::Bytes jo(640 * 480 + 768);
		static const size_t tabEntries[5] = {24, 25, 26, 29, 30};
		bool ok = g.setFolder(data) && g.load("SHANSTR.DAT", sd) && mf.load(sd, true) && g.load("SHAN102.FNT", fd) && font.load(fd) && jf && fread(&jo[0], 1, jo.size(), jf) == jo.size() &&
		          load(f, "SHAN007.PIC", 0, art.book);
		for (int i = 0; ok && i < 5; i++)
			ok = load(f, "SHAN007.PIC", tabEntries[i], art.tabs[i]);
		if (!ok) {
			printf("test_screen: cannot load the journal data\n");
			return 1;
		}
		fclose(jf);
		Shannara::Screen js;
		Common::Bytes opening;
		Common::GameFiles ff;
		const char *flics = getenv("SHANNARA_FLICS");
		const char *h2 = getenv("SHANNARA_JOURNAL_HEADING2");
		std::string heading2 = h2 ? h2 : "";
		bool haveFlic = flics && ff.setFolder(flics) && ff.load("1910.FLC", opening);
		js.showJournal(art, font, mf.string(19, 0), heading, "1", haveFlic ? &opening : NULL);
		int jBad = 0, jPal = 0;
		for (int y = 0; y < 480; y++)
			for (int x = haveFlic ? 0 : 160; x < 640; x++) {
				if (x >= 380 && x < 420 && y >= 150 && y < 185)
					continue;
				if (js.surface().get(x, y) != jo[(size_t)y * 640 + x]) { jBad++; if (getenv("SHANNARA_DIFF_LIST") && jBad < 30) printf("journal diff (%d,%d) ours %d oracle %d\n", x, y, js.surface().get(x, y), jo[(size_t)y * 640 + x]); }
			}
		for (int i = 0; i < 768; i++)
			jPal += js.surface().palette[i] != jo[640 * 480 + i];
		printf("journal page%s: %d pixels different, %d palette bytes different\n", haveFlic ? " (whole screen)" : " (x >= 160)", jBad, jPal);
		extraBad += jBad + jPal;
		// Going back a page plays the backward turn (1920.FLC) over the page: SHANNARA_ORACLE_BACK_FRAME is page 2 reached by '+', '+', '-'.
		if (const char *fn = getenv("SHANNARA_ORACLE_BACK_FRAME")) {
			FILE *bf = fopen(fn, "rb");
			std::vector<byte> bo(640 * 480 + 768);
			Common::Bytes back;
			if (bf && fread(&bo[0], 1, bo.size(), bf) == bo.size() && haveFlic && ff.load("1920.FLC", back)) {
				std::vector<std::string> paras;
				for (int i = 1; i <= 3; i++) {
					std::string s = mf.string(19, i);
					while (!s.empty() && (s[s.size() - 1] == 0 || s[s.size() - 1] == 11))
						s.erase(s.size() - 1);
					paras.push_back(s);
				}
				js.showJournalEntries(art, font, heading2, paras, "2", &back);
				int bBad = 0;
				for (int y = 10; y < 480; y++)
					for (int x = 0; x < 640; x++)
						if (!(x >= 55 && x < 85 && y >= 400 && y < 435) && js.surface().get(x, y) != bo[(size_t)y * 640 + x])
							bBad++;
				if (getenv("SHANNARA_DIFF_LIST")) for (int y = 0; y < 480; y++) for (int x = 0; x < 640; x++) if (!(x >= 55 && x < 85 && y >= 400 && y < 435) && js.surface().get(x, y) != bo[(size_t)y * 640 + x] && bBad < 5000) { bBad += 0; printf("b (%d,%d) %d %d\n", x, y, js.surface().get(x, y), bo[(size_t)y * 640 + x]); }
				printf("journal backward turn: %d pixels different\n", bBad);
				extraBad += bBad;
			}
			if (bf)
				fclose(bf);
		}
		// The player notes page (a note "Hi" typed in the original): SHANNARA_ORACLE_NOTES_FRAME, heading text (an engine string of the exe) in SHANNARA_NOTES_HEADING, page number 4.
		if (const char *fn = getenv("SHANNARA_ORACLE_NOTES_FRAME")) {
			FILE *nf = fopen(fn, "rb");
			std::vector<byte> no(640 * 480 + 768);
			const char *nh = getenv("SHANNARA_NOTES_HEADING");
			if (nf && nh && fread(&no[0], 1, no.size(), nf) == no.size()) {
				std::vector<std::string> one;
				one.push_back("Hi");
				js.showJournalEntries(art, font, nh, one, "4", haveFlic ? &opening : NULL, 60);
				int nBad = 0;
				for (int y = 10; y < 480; y++)
					for (int x = 0; x < 640; x++)
						if (!(x >= 295 && x < 325 && y >= 295 && y < 330) && js.surface().get(x, y) != no[(size_t)y * 640 + x]) {
							nBad++;
							if (getenv("SHANNARA_DIFF_LIST") && nBad < 12) printf("notes diff (%d,%d) ours %d oracle %d\n", x, y, js.surface().get(x, y), no[(size_t)y * 640 + x]);
						}
				if (getenv("SHANNARA_DIFF_LIST")) for (int y = 412; y < 424; y++) { for (int x = 310; x < 326; x++) putchar(js.surface().get(x, y) == 0 ? '#' : '.'); putchar('\n'); }
				printf("journal notes page: %d pixels different\n", nBad);
				extraBad += nBad;
			}
			if (nf)
				fclose(nf);
		}
		// The Find box: SHANNARA_ORACLE_FIND_FRAME (the title page with the box open).
		if (const char *fn = getenv("SHANNARA_ORACLE_FIND_FRAME")) {
			FILE *ff2 = fopen(fn, "rb");
			std::vector<byte> fo(640 * 480 + 768);
			Legend::PicImage box;
			if (ff2 && fread(&fo[0], 1, fo.size(), ff2) == fo.size() && load(f, "SHAN007.PIC", 28, box)) {
				js.showJournal(art, font, mf.string(19, 0), heading, "1", haveFlic ? &opening : NULL);
				js.drawJournalFind(box);
				int fBad = 0;
				for (int y = 0; y < 480; y++)
					for (int x = 0; x < 640; x++)
						if (!(x >= 295 && x < 325 && y >= 435) && js.surface().get(x, y) != fo[(size_t)y * 640 + x])
							fBad++;
				printf("journal find box: %d pixels different\n", fBad);
				extraBad += fBad;
			}
			if (ff2)
				fclose(ff2);
		}
		// Pages with entries: SHANNARA_ORACLE_PAGE2_FRAME / _PAGE3_FRAME; the text is block 19 of SHANSTR.DAT, entries 1-3 on page 2 and 4 on page 3.
		for (int pg = 2; pg <= 3; pg++) {
			const char *name = getenv(pg == 2 ? "SHANNARA_ORACLE_PAGE2_FRAME" : "SHANNARA_ORACLE_PAGE3_FRAME");
			FILE *pf = name ? fopen(name, "rb") : NULL;
			if (!pf)
				continue;
			std::vector<byte> po(640 * 480 + 768);
			bool read = fread(&po[0], 1, po.size(), pf) == po.size();
			fclose(pf);
			if (!read)
				continue;
			std::vector<std::string> paras;
			for (int i = pg == 2 ? 1 : 4; i <= (pg == 2 ? 3 : 4); i++) {
				std::string s = mf.string(19, i);
				while (!s.empty() && (s[s.size() - 1] == 0 || s[s.size() - 1] == 11))
					s.erase(s.size() - 1);
				paras.push_back(s);
			}
			js.showJournalEntries(art, font, pg == 2 ? heading2 : "", paras, pg == 2 ? "2" : "3", haveFlic ? &opening : NULL);
			if (getenv("SHANNARA_DUMP_PAGE")) { FILE *df = fopen(getenv("SHANNARA_DUMP_PAGE"), "wb"); fwrite(js.surface().pixels(), 1, 640 * 480, df); fclose(df); }
			int pBad = 0;
			for (int y = 10; y < 480; y++)
				for (int x = haveFlic ? 0 : 160; x < 640; x++)
					if (js.surface().get(x, y) != po[(size_t)y * 640 + x]) { pBad++; if (getenv("SHANNARA_DIFF_LIST") && pBad < 30) printf("page %d diff (%d,%d) ours %d oracle %d\n", pg, x, y, js.surface().get(x, y), po[(size_t)y * 640 + x]); }
			printf("journal page %d: %d pixels different\n", pg, pBad);
			extraBad += pBad;
		}
	}
	return bad || palBad || textBad || extraBad ? 1 : 0;
}
