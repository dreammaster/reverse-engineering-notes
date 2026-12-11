/* roomdemo <HDNW.SPK> <CDN.SPK> <panoId> <out-prefix> <heading-deg> <graphicId>...
 * Drives the room-host graphics API like Room200 does (newGraphic, viewAddGraphic, graphicDraw(1)) and renders the view twice with the hero standing in it:
 * <prefix>_before.png (nothing shown) and <prefix>_after.png (the given graphics shown); the game clock then advances 500 ms and <prefix>_later.png shows the animation phase. */
#include "../game.h"
#include "../model.h"
#include "../render.h"
#include "../roomview.h"
#include "pngout.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static uint8_t *load(SpkArchive &ar, uint32_t type, uint32_t id, size_t &size) {
	const SpkEntry *e = spkFindId(&ar, type, id);
	if (!e)
		return NULL;
	size = e->size;
	return spkRead(&ar, e);
}

int main(int argc, char **argv) {
	if (argc < 7) {
		fprintf(stderr, "usage: roomdemo HDNW.SPK CDN.SPK panoId outPrefix headingDeg graphicId...\n");
		return 2;
	}
	SpkArchive hd, cd;
	char err[128];
	if (spkOpen(&hd, argv[1], err, sizeof(err)) || spkOpen(&cd, argv[2], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	uint32_t pano = atoi(argv[3]);
	size_t sz;
	NodInfo ni;
	ImgPano ip;
	std::vector<uint8_t> zzz;
	uint8_t *nd = load(cd, 4, pano, sz);
	size_t nsz = sz;
	uint8_t *im = load(cd, 3, pano, sz);
	size_t isz = sz;
	uint8_t *zd = load(cd, 8, pano, sz);
	if (!nd || !im || !zd || !nodParse(nd, nsz, ni) || !imgDecode(im, isz, ip) || !zzzDecode(zd, sz, ip.columns, ip.height, zzz)) {
		fprintf(stderr, "panorama unavailable\n");
		return 1;
	}
	MdlModel model;
	AnmAnim anim;
	uint8_t *md = load(hd, 13, 10, sz);
	if (!md || !mdlParse(md, sz, model)) {
		return 1;
	}
	md = load(hd, 12, 1023, sz);
	if (!md || !anmParse(md, sz, anim)) {
		return 1;
	}

	Renderer rd(640, 416);
	rd.setRoom(&ni, &ip, &zzz);
	double heading = atof(argv[5]) * M_PI / 180;
	rd.setHeading(heading);
	double dist = 22;
	double hero[3] = {ni.camera[0] + dist * cos(heading), ni.camera[1] + dist * sin(heading), 0};

	Game game;
	GraphicCache cache(&cd);
	int handles[32], n = 0;
	for (int i = 6; i < argc && n < 32; i++)
		handles[n++] = game.newGraphic(atoi(argv[i]));
	for (int i = 0; i < n; i++)
		game.viewAddGraphic(handles[i]);   /* attached but not shown yet */

	const char *names[3] = {"before", "after", "later"};
	for (int step = 0; step < 3; step++) {
		if (step == 1)
			for (int i = 0; i < n; i++)
				game.graphicDraw(handles[i], true);
		if (step == 2)
			game.update(500);
		syncOverlays(game, cache, rd);
		rd.beginFrame();
		rd.drawModel(model, anim, 0, hero, heading + M_PI);
		char name[512];
		snprintf(name, sizeof(name), "%s_%s.png", argv[4], names[step]);
		writePng(name, rd.width(), rd.height(), rd.rgba());
		printf("%s: %d graphics attached, shown %d\n", names[step], n, step ? n : 0);
	}
	return 0;
}
