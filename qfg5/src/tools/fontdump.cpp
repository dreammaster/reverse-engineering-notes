// fontdump <HDNW.SPK> [out.png [text]]: parses the five QGF fonts and draws a sample line with each of them
#include "../font.h"
#include "../spk.h"
#include "pngout.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: fontdump <HDNW.SPK> [out.png [text]]\n");
		return 2;
	}
	SpkArchive ar;
	char err[256];
	if (spkOpen(&ar, argv[1], err, sizeof err) < 0) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	const std::string text = argc > 3 ? argv[3] : "Quest for Glory V: Dragon Fire 0123456789";
	const int w = 640, h = 200;
	std::vector<uint8_t> px(w * h * 4, 255);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			px[(y * w + x) * 4] = (uint8_t)(60 + x / 8);
			px[(y * w + x) * 4 + 1] = 90;
			px[(y * w + x) * 4 + 2] = (uint8_t)(60 + y / 2);
		}
	int bad = 0, pen = 10;
	for (uint32_t id = 0; id < 5; id++) {
		const SpkEntry *e = spkFindId(&ar, 14, id);
		uint8_t *data = e ? spkRead(&ar, e) : NULL;
		QgfFont *font = new QgfFont();
		std::string msg;
		if (!data || !qgfParse(data, e->size, font, &msg)) {
			printf("font %u: %s\n", id, data ? msg.c_str() : "missing");
			bad++;
		} else {
			pen += font->height + 8;
			const uint8_t color[3] = {255, 224, 128};
			printf("font %u: height %d, baseline %d, spacing %d, shaded %d, sample width %d\n", id, font->height, font->baseline,
			       font->spacing, font->shaded, font->textWidth(text));
			font->draw(px, w, h, 10, pen, text, color);
		}
		delete font;
		free(data);
	}
	if (argc > 2)
		writePng(argv[2], w, h, px);
	return bad ? 1 : 0;
}
