/* scene: software-render a posed, textured QfG5 model into a room panorama through the recovered panorama camera (src/pano.h).
 *   scene <HDNW.SPK> <CDN.SPK> <modelId> <animId> <frame> <roomId> <out.png> [heroX heroY [yawDeg [headingDeg [zoom [unitsPerFoot]]]]]
 * heroX/heroY: world position in feet (NOD coordinates, camera shown in the output line); yawDeg: model facing (azimuth, 0 = +x; default: facing the camera);
 * headingDeg: view azimuth (default: toward the hero); output is the 640x416 game view. */
#include "../gfx.h"
#include "../model.h"
#include "../pano.h"
#include "../render.h"
#include "../spk.h"
#include "pngout.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const int W = 640, H = 416;

static uint8_t *load(SpkArchive &ar, uint32_t type, uint32_t id, size_t &size) {
	const SpkEntry *e = spkFindId(&ar, type, id);
	if (!e) {
		fprintf(stderr, "resource %u/%u not found\n", type, id);
		return NULL;
	}
	size = e->size;
	return spkRead(&ar, e);
}

int main(int argc, char **argv) {
	if (argc < 8) {
		fprintf(stderr, "usage: scene HDNW.SPK CDN.SPK modelId animId frame roomId out.png [heroX heroY [yawDeg [headingDeg [zoom [unitsPerFoot]]]]]\n");
		return 2;
	}
	SpkArchive hd, cd;
	char err[128];
	if (spkOpen(&hd, argv[1], err, sizeof(err)) || spkOpen(&cd, argv[2], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	uint32_t modelId = atoi(argv[3]), animId = atoi(argv[4]), frame = atoi(argv[5]), room = atoi(argv[6]);

	size_t sz;
	MdlModel model;
	AnmAnim anim;
	uint8_t *d = load(hd, 13, modelId, sz);
	if (!d || !mdlParse(d, sz, model)) {
		fprintf(stderr, "model parse failed\n");
		return 1;
	}
	free(d);
	d = load(hd, 12, animId, sz);
	if (!d || !anmParse(d, sz, anim)) {
		fprintf(stderr, "anim parse failed\n");
		return 1;
	}
	free(d);
	if (anim.numParts != model.parts.size() || frame >= anim.numFrames) {
		fprintf(stderr, "anim has %u parts x %u frames, model %zu parts\n", anim.numParts, anim.numFrames, model.parts.size());
		return 1;
	}

	uint8_t *nd = load(cd, 4, room, sz);
	size_t nsz = sz;
	uint8_t *im = load(cd, 3, room, sz);
	NodInfo ni;
	ImgPano pano;
	if (!nd || !im || !nodParse(nd, nsz, ni) || !imgDecode(im, sz, pano)) {
		fprintf(stderr, "room panorama not available\n");
		return 1;
	}
	free(nd);
	free(im);

	uint8_t *zd = load(cd, 8, room, sz);
	std::vector<uint8_t> zzz;
	bool haveZ = zd && !getenv("NOZ") && zzzDecode(zd, sz, pano.columns, pano.height, zzz);
	free(zd);

	Renderer rd(W, H);
	rd.setRoom(&ni, &pano, haveZ ? &zzz : NULL);
	PanoCamera &cam = rd.camera();
	const double D2R = M_PI / 180;
	/* default hero position: 25 feet along the middle of the arc */
	double midAz = cam.columnAzimuth(pano.firstColumn + pano.columns / 2.0);
	double hx = argc > 8 ? atof(argv[8]) : cam.cam[0] + 25 * cos(midAz), hy = argc > 9 ? atof(argv[9]) : cam.cam[1] + 25 * sin(midAz);
	double faceCam = atan2(cam.cam[1] - hy, cam.cam[0] - hx);
	double yaw = argc > 10 ? atof(argv[10]) * D2R : faceCam;
	cam.heading = argc > 11 ? atof(argv[11]) * D2R : atan2(hy - cam.cam[1], hx - cam.cam[0]);
	cam.zoom = argc > 12 ? atof(argv[12]) : 1.0;
	double upf = argc > 13 ? atof(argv[13]) : 12.0;   /* model units per foot (assumption: inches) */
	if (getenv("DEPTHSCALE"))
		rd.setDepthScale(atof(getenv("DEPTHSCALE")));

	std::vector<GraImage> ovs;   /* OVERLAYS=200098,200099: paint room overlay sprites (sub-frame 0) into the panorama */
	if (getenv("OVERLAYS")) {
		ovs.reserve(32);
		for (const char *q = getenv("OVERLAYS"); *q;) {
			uint32_t oid = (uint32_t)strtoul(q, (char **)&q, 10);
			size_t osz;
			uint8_t *od = load(cd, 2, oid, osz);
			GraImage g;
			if (od && graDecode(od, osz, g, true)) {
				ovs.push_back(g);
				rd.setOverlay((int)ovs.size() - 1, &ovs.back(), 0);
			}
			free(od);
			if (*q == ',')
				q++;
		}
	}
	rd.beginFrame();
	double hero[3] = {hx, hy, 0};
	size_t drawn = rd.drawModel(model, anim, frame, hero, yaw, upf);
	double sx0, sy0, dp;
	double feet[3] = {hx, hy, 0};
	bool vis = cam.project(feet, sx0, sy0, dp);
	printf("room %u camera (%.2f, %.2f, %.2f), hero at (%.2f, %.2f) yaw %.0f, heading %.0f, feet on screen %s (%.0f, %.0f) depth %.1f ft\nmodel %s: drawn %zu triangles, anim %s frame %u/%u\n",
	       room, cam.cam[0], cam.cam[1], cam.cam[2], hx, hy, yaw / D2R, cam.heading / D2R, vis ? "at" : "off", sx0, sy0, dp, model.name.c_str(), drawn, anim.name.c_str(), frame, anim.numFrames);
	bool ok = writePng(argv[7], W, H, rd.rgba());
	spkClose(&hd);
	spkClose(&cd);
	return ok ? 0 : 1;
}
