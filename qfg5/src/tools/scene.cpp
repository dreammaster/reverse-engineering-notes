/* scene: software-render a posed, textured QfG5 model into a room panorama through the recovered panorama camera (src/pano.h).
 *   scene <HDNW.SPK> <CDN.SPK> <modelId> <animId> <frame> <roomId> <out.png> [heroX heroY [yawDeg [headingDeg [zoom [unitsPerFoot]]]]]
 * heroX/heroY: world position in feet (NOD coordinates, camera shown in the output line); yawDeg: model facing (azimuth, 0 = +x; default: facing the camera);
 * headingDeg: view azimuth (default: toward the hero); output is the 640x416 game view. */
#include "../gfx.h"
#include "../model.h"
#include "../pano.h"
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

struct Canvas {
	std::vector<uint8_t> rgba;
	std::vector<float> invDepth;
};

/* screen vertex with perspective-correct attributes: ow = 1/depth, uow = u/depth, vow = v/depth */
struct Vtx {
	float sx, sy, ow, uow, vow;
};

static void tri(Canvas &c, const Vtx &a, const Vtx &b, const Vtx &d, const MdlTexture *tex, const uint8_t pal[256][3], float shade) {
	float minx = fminf(a.sx, fminf(b.sx, d.sx)), maxx = fmaxf(a.sx, fmaxf(b.sx, d.sx));
	float miny = fminf(a.sy, fminf(b.sy, d.sy)), maxy = fmaxf(a.sy, fmaxf(b.sy, d.sy));
	int x0 = (int)floorf(minx), x1 = (int)ceilf(maxx), y0 = (int)floorf(miny), y1 = (int)ceilf(maxy);
	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 >= W)
		x1 = W - 1;
	if (y1 >= H)
		y1 = H - 1;
	float den = (b.sy - d.sy) * (a.sx - d.sx) + (d.sx - b.sx) * (a.sy - d.sy);
	if (fabsf(den) < 1e-9f)
		return;
	for (int y = y0; y <= y1; y++)
		for (int x = x0; x <= x1; x++) {
			float px = x + 0.5f, py = y + 0.5f;
			float l0 = ((b.sy - d.sy) * (px - d.sx) + (d.sx - b.sx) * (py - d.sy)) / den;
			float l1 = ((d.sy - a.sy) * (px - d.sx) + (a.sx - d.sx) * (py - d.sy)) / den;
			float l2 = 1 - l0 - l1;
			if (l0 < -0.001f || l1 < -0.001f || l2 < -0.001f)
				continue;
			float ow = l0 * a.ow + l1 * b.ow + l2 * d.ow;
			if (ow <= c.invDepth[y * W + x])
				continue;
			c.invDepth[y * W + x] = ow;
			float u = (l0 * a.uow + l1 * b.uow + l2 * d.uow) / ow, v = (l0 * a.vow + l1 * b.vow + l2 * d.vow) / ow;
			uint8_t col[3] = {200, 200, 200};
			if (tex) {
				int tx = (int)floorf(u * tex->w), ty = (int)floorf(v * tex->h);
				tx = ((tx % tex->w) + tex->w) % tex->w;
				ty = ((ty % tex->h) + tex->h) % tex->h;
				memcpy(col, pal[tex->pix[(size_t)ty * tex->w + tx]], 3);
			}
			uint8_t *o = &c.rgba[((size_t)y * W + x) * 4];
			for (int k = 0; k < 3; k++)
				o[k] = (uint8_t)fminf(255.0f, col[k] * shade);
		}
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

	PanoCamera cam;
	cam.img = &pano;
	for (int i = 0; i < 3; i++)
		cam.cam[i] = ni.camera[i];
	const double D2R = M_PI / 180;
	/* default hero position: 25 feet along the middle of the arc */
	double midAz = cam.columnAzimuth(pano.firstColumn + pano.columns / 2.0);
	double hx = argc > 8 ? atof(argv[8]) : cam.cam[0] + 25 * cos(midAz), hy = argc > 9 ? atof(argv[9]) : cam.cam[1] + 25 * sin(midAz);
	double faceCam = atan2(cam.cam[1] - hy, cam.cam[0] - hx);
	double yaw = argc > 10 ? atof(argv[10]) * D2R : faceCam;
	cam.heading = argc > 11 ? atof(argv[11]) * D2R : atan2(hy - cam.cam[1], hx - cam.cam[0]);
	cam.zoom = argc > 12 ? atof(argv[12]) : 1.0;
	double upf = argc > 13 ? atof(argv[13]) : 12.0;   /* model units per foot (assumption: inches) */
	cam.vw = W;
	cam.vh = H;

	Canvas c;
	c.rgba.assign((size_t)W * H * 4, 0);
	c.invDepth.assign((size_t)W * H, 0.0f);
	for (size_t i = 3; i < c.rgba.size(); i += 4)
		c.rgba[i] = 255;

	/* background through the camera */
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++) {
			double col, row;
			cam.screenToPano(x + 0.5, y + 0.5, col, row);
			int ci = (int)floor(col + 0.5) - (int)pano.firstColumn, ri = (int)floor(row);
			if (ci < 0 || ci >= (int)pano.columns || ri < 0 || ri >= (int)pano.height) {   /* outside the arc / above or below the strip */
				uint8_t *o = &c.rgba[((size_t)y * W + x) * 4];
				o[0] = o[1] = o[2] = 16;
				continue;
			}
			uint8_t r, g, b;
			rgb555(ni.palette[pano.pix[(size_t)ci * pano.height + ri]], r, g, b);
			uint8_t *o = &c.rgba[((size_t)y * W + x) * 4];
			o[0] = r;
			o[1] = g;
			o[2] = b;
		}

	const MdlTexture *tex = NULL;
	for (size_t i = 0; i < model.parts.size() && !tex; i++)
		if (!model.parts[i].textures.empty())
			tex = &model.parts[i].textures[0];

	/* pose all parts into model space, find the lowest point (feet on the ground z = 0), then yaw + move to the world position */
	std::vector<std::vector<float> > posed(model.parts.size());
	float minZ = 1e30f;
	for (size_t p = 0; p < model.parts.size(); p++) {
		const MdlPart &pt = model.parts[p];
		posed[p].resize(pt.verts.size());
		for (size_t i = 0; i + 2 < pt.verts.size(); i += 3) {
			anmApply(anim.at(frame, (uint32_t)p), &pt.verts[i], &posed[p][i]);
			if (posed[p][i + 2] < minZ)
				minZ = posed[p][i + 2];
		}
	}
	std::vector<std::string> seen;
	size_t drawn = 0;
	for (size_t p = 0; p < model.parts.size(); p++) {
		const MdlPart &pt = model.parts[p];
		bool dup = false;
		for (size_t k = 0; k < seen.size(); k++)
			dup |= seen[k] == pt.name;
		if (dup)
			continue;
		seen.push_back(pt.name);
		const AnmXform &xf = anim.at(frame, (uint32_t)p);
		for (size_t f = 0; f < pt.faces.size(); f++) {
			const MdlFace &fc = pt.faces[f];
			Vtx v[3];
			bool ok = true;
			for (int k = 0; k < 3 && ok; k++) {
				const float *q = &posed[p][3 * fc.v[k]];
				double lx = q[0] / upf, ly = q[1] / upf, lz = (q[2] - minZ) / upf;
				ly = -ly;   /* the panorama world is mirrored relative to the model space */
				double w[3] = {hx + lx * cos(yaw) - ly * sin(yaw), hy + lx * sin(yaw) + ly * cos(yaw), lz};
				double sx, sy, depth;
				if (!cam.project(w, sx, sy, depth)) {
					ok = false;
					break;
				}
				float ow = (float)(1.0 / depth);
				v[k].sx = (float)sx;
				v[k].sy = (float)sy;
				v[k].ow = ow;
				v[k].uow = (pt.uvs.empty() ? 0 : pt.uvs[2 * fc.uv[k]]) * ow;
				v[k].vow = (pt.uvs.empty() ? 0 : pt.uvs[2 * fc.uv[k] + 1]) * ow;
			}
			if (!ok)
				continue;
			/* normal -> world; shade by its direction to the camera and a fixed light from above */
			float nx = xf.m[0] * fc.normal[0] + xf.m[1] * fc.normal[1] + xf.m[2] * fc.normal[2];
			float ny = xf.m[3] * fc.normal[0] + xf.m[4] * fc.normal[1] + xf.m[5] * fc.normal[2];
			float nz = xf.m[6] * fc.normal[0] + xf.m[7] * fc.normal[1] + xf.m[8] * fc.normal[2];
			float len = sqrtf(nx * nx + ny * ny + nz * nz) + 1e-9f;
			ny = -ny;
			float wx = (float)(nx * cos(yaw) - ny * sin(yaw)), wy = (float)(nx * sin(yaw) + ny * cos(yaw));
			float tcx = (float)(cam.cam[0] - hx), tcy = (float)(cam.cam[1] - hy), tl = sqrtf(tcx * tcx + tcy * tcy) + 1e-9f;
			float shade = 0.55f + 0.5f * fmaxf(0.0f, (wx * tcx + wy * tcy) / (len * tl)) * 0.7f + 0.3f * fmaxf(0.0f, nz / len);
			tri(c, v[0], v[1], v[2], tex, model.palette, shade);
			drawn++;
		}
	}
	double sx0, sy0, dp;
	double feet[3] = {hx, hy, 0};
	bool vis = cam.project(feet, sx0, sy0, dp);
	printf("room %u camera (%.2f, %.2f, %.2f), hero at (%.2f, %.2f) yaw %.0f, heading %.0f, feet on screen %s (%.0f, %.0f) depth %.1f ft\nmodel %s: drawn %zu triangles, anim %s frame %u/%u\n",
	       room, cam.cam[0], cam.cam[1], cam.cam[2], hx, hy, yaw / D2R, cam.heading / D2R, vis ? "at" : "off", sx0, sy0, dp, model.name.c_str(), drawn, anim.name.c_str(), frame, anim.numFrames);
	bool ok = writePng(argv[7], W, H, c.rgba);
	spkClose(&hd);
	spkClose(&cd);
	return ok ? 0 : 1;
}
