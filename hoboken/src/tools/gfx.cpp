// Draws with the engine's graphics code, for host/test_graphics.py to compare with the original.
//
//     hoboken_gfx pictures <file.PIC> <out>
//         every picture as {u16 index, width, height; u8 flags, has palette; i16 x, y; 768 byte palette; width * height pixels}
//     hoboken_gfx text <file.FNT> <out> <x1> <y1> <x2> <y2>    (text on stdin)
//         a 320x200 screen of palette indices: the text in a window with those corners, colour 1 on 0
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "legend/font.h"
#include "legend/pic.h"
#include "legend/surface.h"
#include "legend/textwindow.h"

static bool readFile(const char *path, Common::Bytes &out) {
	FILE *f = fopen(path, "rb");
	if (!f)
		return false;
	byte buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) != 0)
		out.insert(out.end(), buf, buf + n);
	fclose(f);
	return true;
}

static void put16(FILE *f, unsigned v) {
	fputc(v & 0xFF, f);
	fputc((v >> 8) & 0xFF, f);
}

int main(int argc, char **argv) {
	Common::Bytes data;
	if (argc < 4 || !readFile(argv[2], data))
		return 1;
	FILE *out = fopen(argv[3], "wb");
	if (!out)
		return 1;
	if (!strcmp(argv[1], "pictures")) {
		Legend::PicFile file;
		if (!file.load(data))
			return 1;
		for (size_t i = 0; i < file.size(); i++) {
			Legend::PicImage im;
			if (!file.entry(i).offset || !file.decode(i, im))
				continue;
			put16(out, (unsigned)i);
			put16(out, im.width);
			put16(out, im.height);
			fputc(im.flags, out);
			fputc(im.hasPalette ? 1 : 0, out);
			put16(out, (unsigned short)im.x);
			put16(out, (unsigned short)im.y);
			fwrite(im.palette, 1, sizeof(im.palette), out);
			if (!im.pixels.empty())
				fwrite(&im.pixels[0], 1, im.pixels.size(), out);
		}
	} else if (!strcmp(argv[1], "text") && argc == 8) {
		Legend::Font font;
		if (!font.load(data))
			return 1;
		std::string text;
		for (int c; (c = getchar()) != EOF;)
			text += (char)c;
		Legend::Surface screen;
		Legend::TextWindow window;
		window.setup(atoi(argv[4]), atoi(argv[5]), atoi(argv[6]), atoi(argv[7]), &font, 1, 0);
		window.print(screen, text);
		fwrite(screen.pixels(), 1, 320 * 200, out);
	} else {
		return 1;
	}
	return fclose(out) ? 1 : 0;
}
