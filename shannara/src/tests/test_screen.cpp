// The main screen against the original's: SHANNARA_DATA (game folder), SHANNARA_PICS (unpacked PIC files) and SHANNARA_ORACLE_FRAME, a dump of the original's screen
// written by the oracle front end (640 x 480 palette indices followed by the 768 DAC bytes; port/build/shannara_win.exe with WIN_SCRIPT "snap FILE.png" writes FILE.png.idx)
// taken in the first room of the game after the arrival text. Compared: the picture window with the room's picture and the visible overlays, the two bevels, and the text window.
#include <cstdio>
#include <cstdlib>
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
	s.drawMainFrame(art.backdrop);
	s.drawInterface(art, (1u << 2) | (1u << 6));           // the first room has exits east and west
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
	return bad || palBad || textBad ? 1 : 0;
}
