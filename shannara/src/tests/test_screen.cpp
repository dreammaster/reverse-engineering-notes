// The main screen against the original's: SHANNARA_DATA (game folder), SHANNARA_PICS (unpacked PIC files) and SHANNARA_ORACLE_FRAME, a dump of the original's screen
// written by the oracle front end (640 x 480 palette indices followed by the 768 DAC bytes; port/build/shannara_win.exe with WIN_SCRIPT "snap FILE.png" writes FILE.png.idx)
// taken in the first room of the game after the arrival text. Compared: the picture window with the room's picture and the visible overlays, the two bevels, and the text window.
#include <cstdio>
#include <cstdlib>

#include "common/files.h"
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
	Legend::PicImage backdrop, room, book, pole;
	if (!load(f, "SHAN000.PIC", 36, backdrop) || !load(f, "SHAN020.PIC", 3, room) || !load(f, "SHAN020.PIC", 6, pole) || !load(f, "SHAN020.PIC", 8, book)) {
		printf("test_screen: cannot load the pictures\n");
		return 1;
	}
	Shannara::Screen s;
	s.drawMainFrame(backdrop);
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
	// The main frame: the picture window with its bevel (x 0..540, y 0..304) and the text window (x 0..538, y 305..365). Not compared: the panels of the interface at the right and
	// the bottom (milestone 3) and the boxes where the room's animation sequences (willow branches, water; load_pic_sequence?) show the frame the oracle happened to be at.
	int x0 = 0, y0 = 0, x1 = 541, y1 = 366;
	const char *dump = getenv("SHANNARA_DIFF_PPM");
	for (int y = y0; y < y1; y++)
		for (int x = x0; x < x1; x++) {
			if (x >= 310 && x < 345 && y >= 230 && y < 270)
				continue;                              // the mouse pointer the oracle front end draws
			if (y >= 204 && x >= 539)
				continue;                              // the right panel (compass)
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
	printf("main frame: %d pixels equal, %d different; palette bytes different: %d\n", same, bad, palBad);
	(void)dump;
	return bad || palBad ? 1 : 0;
}
