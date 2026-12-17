// picktest <CDN.SPK> <panoId> <headingDeg>: prints a character map of the nouns picked on a 64x26 grid of the room view
#include "../ftr.h"
#include "../gfx.h"
#include "../pano.h"
#include "../roomview.h"
#include "../spk.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <map>

static uint8_t *load(SpkArchive &ar, uint32_t type, uint32_t id, size_t &size) {
	const SpkEntry *e = spkFindId(&ar, type, id);
	if (!e)
		return NULL;
	size = e->size;
	return spkRead(&ar, e);
}

int main(int argc, char **argv) {
	if (argc < 4) {
		fprintf(stderr, "usage: picktest <CDN.SPK> <panoId> <headingDeg>\n");
		return 2;
	}
	SpkArchive cd;
	char err[256];
	if (spkOpen(&cd, argv[1], err, sizeof err) < 0) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	uint32_t id = atoi(argv[2]);
	size_t sz, isz, nsz;
	uint8_t *im = load(cd, 3, id, isz), *nd = load(cd, 4, id, nsz), *fd = load(cd, 1, id, sz);
	ImgPano ip;
	NodInfo ni;
	FtrList ftr;
	std::string msg;
	if (!im || !nd || !fd || !imgDecode(im, isz, ip) || !nodParse(nd, nsz, ni) || !ftrParse(fd, sz, &ftr, &msg)) {
		fprintf(stderr, "resources unavailable\n");
		return 1;
	}
	PanoCamera cam;
	cam.img = &ip;
	for (int i = 0; i < 3; i++)
		cam.cam[i] = ni.camera[i];
	cam.heading = atof(argv[3]) * M_PI / 180;
	std::map<int, char> sym;
	const char *chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
	for (int gy = 0; gy < 26; gy++) {
		for (int gx = 0; gx < 64; gx++) {
			int n = pickNoun(ftr, cam, gx * 10 + 5, gy * 16 + 8);
			if (!n) {
				putchar('.');
				continue;
			}
			if (!sym.count(n))
				sym[n] = chars[sym.size() % 62];
			putchar(sym[n]);
		}
		putchar('\n');
	}
	for (std::map<int, char>::iterator it = sym.begin(); it != sym.end(); ++it)
		printf("%c=noun %d  ", it->second, it->first);
	putchar('\n');
	return 0;
}
