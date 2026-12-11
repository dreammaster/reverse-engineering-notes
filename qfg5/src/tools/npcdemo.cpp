/* npcdemo <HDNW.SPK> <CDN.SPK> <panoId> <outPrefix>: places Room200's market NPCs (objects 0x24-0x27 at entry points 4, 3, 0x16, 1; HYPOTHESIS: model = object id,
 * animations = id*100..) and renders one frame looking at each. */
#include "../gfx.h"
#include "../pano.h"
#include "../model.h"
#include "../spk.h"
#include "../nav.h"
#include "../render.h"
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
	if (argc < 5) {
		fprintf(stderr, "usage: npcdemo HDNW.SPK CDN.SPK panoId outPrefix\n");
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
	Nav nav;
	uint8_t *rg = load(cd, 6, pano / 10, sz);
	if (!rg || !nav.load(rg, sz)) {
		fprintf(stderr, "no RGD\n");
		return 1;
	}
	Renderer rd(640, 416);
	rd.setRoom(&ni, &ip, &zzz);
	static const int objs[4][2] = {{0x24, 4}, {0x25, 3}, {0x26, 0x16}, {0x27, 1}};
	for (int i = 0; i < 4; i++) {
		MdlModel model;
		AnmAnim anim;
		uint8_t *md = load(hd, 13, objs[i][0], sz);
		if (!md || !mdlParse(md, sz, model)) {
			fprintf(stderr, "model %d missing\n", objs[i][0]);
			continue;
		}
		md = load(hd, 12, objs[i][0] * 100, sz);
		if (!md || !anmParse(md, sz, anim)) {
			fprintf(stderr, "anim %d missing\n", objs[i][0] * 100);
			continue;
		}
		NavPoint p;
		double orient = 0;
		if (!nav.getEntryPoint(objs[i][1], &p, &orient, 0)) {
			fprintf(stderr, "entry %d missing\n", objs[i][1]);
			continue;
		}
		double pos[3] = {p.x, p.y, p.z};
		rd.setHeading(atan2(p.y - ni.camera[1], p.x - ni.camera[0]));
		rd.beginFrame();
		rd.drawModel(model, anim, 0, pos, orient);
		char name[512];
		snprintf(name, sizeof(name), "%s%02X.png", argv[4], objs[i][0]);
		writePng(name, rd.width(), rd.height(), rd.rgba());
		printf("object 0x%X model %d parts %zu anim %s at (%.1f, %.1f, %.1f) orient %.2f dist %.1f\n", objs[i][0], objs[i][0], model.parts.size(), anim.name.c_str(), p.x, p.y, p.z, orient, hypot(p.x - ni.camera[0], p.y - ni.camera[1]));
	}
	return 0;
}
