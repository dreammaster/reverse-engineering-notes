// picktest <CDN.SPK> <panoId> <headingDeg> [out.png | -click <x> <y> [<HDNW.SPK> <out.png>]]: prints a character map of the nouns picked on a 64x26 grid of the room view
#include "../caption.h"
#include "../ftr.h"
#include "../game.h"
#include "../gfx.h"
#include "../pano.h"
#include "../qgm.h"
#include "../roomassets.h"
#include "../rooms.h"
#include "../roomview.h"
#include "../render.h"
#include "../spk.h"
#include "pngout.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <memory>

static uint8_t *load(SpkArchive &ar, uint32_t type, uint32_t id, size_t &size) {
	const SpkEntry *e = spkFindId(&ar, type, id);
	if (!e)
		return NULL;
	size = e->size;
	return spkRead(&ar, e);
}

// the room view with the caption the engine would show for `text`
static bool writeCaption(const char *fontArchive, const char *out, const NodInfo &ni, const ImgPano &ip, double heading, const std::string &text) {
	SpkArchive ar;
	char err[256];
	size_t size = 0;
	uint8_t *data = spkOpen(&ar, fontArchive, err, sizeof err) < 0 ? NULL : load(ar, 14, kCaptionFont, size);
	std::unique_ptr<QgfFont> font(new QgfFont());
	std::string msg;
	if (!data || !qgfParse(data, size, font.get(), &msg)) {
		fprintf(stderr, "caption font unavailable\n");
		return false;
	}
	free(data);
	Renderer rd(640, 416);
	rd.setRoom(&ni, &ip, NULL);
	rd.setHeading(heading);
	rd.beginFrame();
	std::vector<uint8_t> px = rd.rgba();
	const uint8_t white[3] = {255, 255, 255};
	captionDraw(*font, captionLayout(*font, text), px, 640, 416, white);
	writePng(out, 640, 416, px);
	return true;
}

int main(int argc, char **argv) {
	if (argc < 4) {
		fprintf(stderr, "usage: picktest <CDN.SPK> <panoId> <headingDeg> [out.png | -click <x> <y> [<HDNW.SPK> <out.png>]]\n");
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
	if (argc > 6 && !strcmp(argv[4], "-click")) {
		int noun = pickNoun(ftr, cam, atof(argv[5]), atof(argv[6]));
		int treeId = qgRoomContextTree(id / 10);
		QgmTree context;
		size_t rsz = 0;
		uint8_t *rd = load(cd, 5, treeId, rsz);
		if (!rd || !qgmParse(rd, rsz, &context, &msg)) {
			fprintf(stderr, "message tree %d unavailable\n", treeId);
			return 1;
		}
		Game game;
		game.addTree(treeId, context);
		printf("noun %d (tree %d)\n", noun, treeId);
		if (game.enterRoom(treeId))
			printf("arrival: %s\n", game.dialog().back().text.c_str());
		const int verbs[2] = {kVerbLook, kVerbAct};
		std::string lookLine;
		for (int i = 0; i < 2; i++) {
			if (game.clickNoun(treeId, noun, verbs[i])) {
				const DialogLine &d = game.dialog().back();
				if (verbs[i] == kVerbLook)
					lookLine = d.text;
				printf("verb %d: %s [%s]\n", verbs[i], d.text.c_str(), d.voice.c_str());
			} else {
				printf("verb %d: no line\n", verbs[i]);
			}
		}
		if (argc > 8 && !lookLine.empty() && !writeCaption(argv[7], argv[8], ni, ip, cam.heading, lookLine))
			return 1;
		return 0;
	}
	if (argc > 4) {
		Renderer rd(640, 416);
		rd.setRoom(&ni, &ip, NULL);
		rd.setHeading(cam.heading);
		rd.beginFrame();
		std::vector<uint8_t> px = rd.rgba();
		for (size_t k = 0; k < ftr.polygons.size(); k++) {
			const FtrPolygon &p = ftr.polygons[k];
			uint8_t col[3] = {(uint8_t)(80 + (p.id * 97) % 176), (uint8_t)(80 + (p.id * 53) % 176), (uint8_t)(80 + (p.id * 29) % 176)};
			for (size_t i = 0; i < p.points.size(); i++) {
				const FtrPoint &a = p.points[i], &b = p.points[(i + 1) % p.points.size()];
				double ax, ay, bx, by;
				if (!cam.panoToScreen((ip.firstColumn + (int)ip.columns - a.x), a.y, ax, ay) || !cam.panoToScreen((ip.firstColumn + (int)ip.columns - b.x), b.y, bx, by))
					continue;
				if (fabs(ax - bx) > 200)
					continue;
				int steps = (int)(fmax(fabs(bx - ax), fabs(by - ay))) + 1;
				for (int s = 0; s <= steps; s++) {
					int x = (int)(ax + (bx - ax) * s / steps), y = (int)(ay + (by - ay) * s / steps);
					if (x >= 0 && x < 640 && y >= 0 && y < 416)
						for (int c = 0; c < 3; c++)
							px[(y * 640 + x) * 4 + c] = col[c];
				}
			}
		}
		writePng(argv[4], 640, 416, px);
	}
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
