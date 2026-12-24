/*
 * movdump MOV [seconds...]: what a film holds, and the frames at the given times as PNG files (frame_<ms>.png) in the current folder.
 */
#include "../movie.h"
#include "pngout.h"
#include <stdlib.h>

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: movdump file.mov [seconds...]\n");
		return 2;
	}
	Movie m;
	std::string err;
	if (!m.open(argv[1], &err)) {
		fprintf(stderr, "%s\n", err.c_str());
		return 1;
	}
	printf("%dx%d, %zu frames, %.1f s", m.width(), m.height(), m.frames(), m.durationMs() / 1000.0);
	if (m.sound())
		printf(", sound %d Hz %d channel(s) %.1f s", m.sound()->rate, m.sound()->channels, m.sound()->durationMs() / 1000.0);
	printf("\n");
	for (int i = 2; i < argc; i++) {
		const uint32_t ms = (uint32_t)(atof(argv[i]) * 1000);
		const std::vector<uint8_t> *rgb = m.picture(m.frameAt(ms));
		if (!rgb)
			return 1;
		std::vector<uint8_t> rgba((size_t)m.width() * m.height() * 4, 255);
		for (size_t p = 0; p < (size_t)m.width() * m.height(); p++) {
			rgba[p * 4] = (*rgb)[p * 3];
			rgba[p * 4 + 1] = (*rgb)[p * 3 + 1];
			rgba[p * 4 + 2] = (*rgb)[p * 3 + 2];
		}
		char name[32];
		snprintf(name, sizeof name, "frame_%u.png", ms);
		writePng(name, m.width(), m.height(), rgba);
		printf("%s\n", name);
	}
	return 0;
}
