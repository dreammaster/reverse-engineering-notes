/* walkdemo <HDNW.SPK> <CDN.SPK> <panoId> <entryA> <entryB> <outPrefix> [frames [walkAnimName]]
 * Walks the hero (model 10) from RGD entry point A to B of the room set of the panorama (Nav::findPath, constant speed, walk cycle) and renders frames <outPrefix>NNN.png
 * with the Renderer (panorama background, ZZZ occlusion, textured model); the camera pans to keep the hero centred. */
#include "../gfx.h"
#include "../model.h"
#include "../nav.h"
#include "../render.h"
#include "../spk.h"
#include "pngout.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *load(SpkArchive &ar, uint32_t type, uint32_t id, size_t &size) {
	const SpkEntry *e = spkFindId(&ar, type, id);
	if (!e)
		return NULL;
	size = e->size;
	return spkRead(&ar, e);
}

int main(int argc, char **argv) {
	if (argc < 7) {
		fprintf(stderr, "usage: walkdemo HDNW.SPK CDN.SPK panoId entryA entryB outPrefix [frames [animName]]\n");
		return 2;
	}
	SpkArchive hd, cd;
	char err[128];
	if (spkOpen(&hd, argv[1], err, sizeof(err)) || spkOpen(&cd, argv[2], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	uint32_t pano = atoi(argv[3]), set = pano / 10 / 10 * 10 + (pano / 1000) * 0;
	set = pano / 10;   /* panoramas 2000-2009 belong to RGD set 200 */
	int ea = atoi(argv[4]), eb = atoi(argv[5]);
	int frames = argc > 7 ? atoi(argv[7]) : 24;
	const char *animName = argc > 8 ? argv[8] : "WALK";

	size_t sz;
	uint8_t *d = load(cd, 6, set, sz);
	Nav nav;
	if (!d || !nav.load(d, sz)) {
		fprintf(stderr, "no RGD for set %u\n", set);
		return 1;
	}
	NavPoint pa, pb;
	if (!nav.getEntryPoint(ea, &pa, 0, 0) || !nav.getEntryPoint(eb, &pb, 0, 0)) {
		fprintf(stderr, "bad entry\n");
		return 1;
	}
	std::vector<NavPoint> wp;
	if (!nav.findPath(pa, pb, wp)) {
		fprintf(stderr, "no path\n");
		return 1;
	}

	MdlModel model;
	d = load(hd, 13, 10, sz);
	if (!d || !mdlParse(d, sz, model)) {
		fprintf(stderr, "model\n");
		return 1;
	}
	AnmAnim walk;
	bool found = false;
	for (size_t i = 0; i < hd.numEntries && !found; i++) {
		if (hd.entries[i].type != 12)
			continue;
		size_t asz;
		uint8_t *ad = spkRead(&hd, &hd.entries[i]);
		asz = hd.entries[i].size;
		AnmAnim a;
		if (anmParse(ad, asz, a) && a.numParts == model.parts.size() && strncmp(a.name.c_str(), animName, strlen(animName)) == 0) {
			walk = a;
			found = true;
			fprintf(stderr, "using anim %u '%s' %u frames @ %u ms, ground speed %.2f ft/s\n", hd.entries[i].id, a.name.c_str(), a.numFrames, a.frameMs, anmGroundSpeed(model, a));
		}
		free(ad);
	}
	if (!found) {
		fprintf(stderr, "no animation named %s*\n", animName);
		return 1;
	}
	double speed = anmGroundSpeed(model, walk);
	if (speed < 1)
		speed = 7;

	NodInfo ni;
	ImgPano ip;
	std::vector<uint8_t> zzz;
	uint8_t *nd = load(cd, 4, pano, sz);
	size_t nsz = sz;
	uint8_t *im = load(cd, 3, pano, sz);
	size_t isz = sz;
	uint8_t *zd = load(cd, 8, pano, sz);
	if (!nd || !im || !nodParse(nd, nsz, ni) || !imgDecode(im, isz, ip) || !zd || !zzzDecode(zd, sz, ip.columns, ip.height, zzz)) {
		fprintf(stderr, "panorama %u unavailable\n", pano);
		return 1;
	}
	Renderer rd(640, 416);
	rd.setRoom(&ni, &ip, &zzz);

	/* animated room overlays: ids set*1000 + 100*(pano % 10) + k */
	std::vector<GraImage> overlays;
	overlays.reserve(16);
	for (uint32_t k = 0; k < 16; k++) {
		size_t osz;
		uint8_t *od = load(cd, 2, set * 1000 + 100 * (pano % 10) + k, osz);
		GraImage g;
		if (od && graDecode(od, osz, g, true) && g.frames.size() && g.frames[0].subs.size() > 1)
			overlays.push_back(g);
		free(od);
	}
	fprintf(stderr, "%zu animated overlays\n", overlays.size());
	double total = 0;
	for (size_t i = 1; i < wp.size(); i++)
		total += hypot(wp[i].x - wp[i - 1].x, wp[i].y - wp[i - 1].y);
	double frameMs = walk.frameMs ? walk.frameMs : 66, step = 1000.0 / 15.0;   /* render at 15 fps of game time */
	printf("path %zu waypoints, %.1f ft, %.1f s at %.1f ft/s\n", wp.size(), total, total / speed, speed);
	for (int f = 0; f < frames; f++) {
		double t = f * step / 1000.0, dist = t * speed;
		if (dist > total)
			dist = total;
		size_t i = 1;
		double acc = 0;
		for (; i + 1 < wp.size(); i++) {
			double seg = hypot(wp[i].x - wp[i - 1].x, wp[i].y - wp[i - 1].y);
			if (acc + seg >= dist)
				break;
			acc += seg;
		}
		double seg = hypot(wp[i].x - wp[i - 1].x, wp[i].y - wp[i - 1].y), u = seg > 1e-9 ? (dist - acc) / seg : 0;
		if (u > 1)
			u = 1;
		double pos[3] = {wp[i - 1].x + (wp[i].x - wp[i - 1].x) *u, wp[i - 1].y + (wp[i].y - wp[i - 1].y) *u, wp[i - 1].z + (wp[i].z - wp[i - 1].z) *u};
		double yaw = atan2(wp[i].y - wp[i - 1].y, wp[i].x - wp[i - 1].x);
		rd.setHeading(atan2(pos[1] - ni.camera[1], pos[0] - ni.camera[0]));
		for (size_t k = 0; k < overlays.size(); k++) {
			uint32_t delay = overlays[k].frames[0].delay ? overlays[k].frames[0].delay : 100;
			rd.setOverlay((int)k, &overlays[k], (uint32_t)(t * 1000.0 / delay));
		}
		rd.beginFrame();
		uint32_t af = (uint32_t)(t * 1000.0 / frameMs) % walk.numFrames;
		rd.drawModel(model, walk, af, pos, yaw);
		char name[512];
		snprintf(name, sizeof(name), "%s%03d.png", argv[6], f);
		writePng(name, rd.width(), rd.height(), rd.rgba());
	}
	return 0;
}
