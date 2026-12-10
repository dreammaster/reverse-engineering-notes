/* scene: software-render a posed, textured QfG5 model in front of a room panorama.
 *   scene <HDNW.SPK> <CDN.SPK> <modelId> <animId> <frame> <roomId> <out.png> [centerColumn [heroX groundY scale yawDeg]]
 * Output is 640x400: a window of the cylindrical panorama (no lens correction yet) plus the hero drawn orthographically at a fixed
 * place.  This is a composite for checking the decoders (texture mapping, poses), not the engine's camera. */
#include "../gfx.h"
#include "../model.h"
#include "../spk.h"
#include "pngout.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const int W = 640, H = 400;

static uint8_t *load(SpkArchive &ar, uint32_t type, uint32_t id, size_t &size) {
	const SpkEntry *e = spk_find_id(&ar, type, id);
	if (!e) { fprintf(stderr, "resource %u/%u not found\n", type, id); return NULL; }
	size = e->size;
	return spk_read(&ar, e);
}

struct Canvas {
	std::vector<uint8_t> rgba;
	std::vector<float> depth;
};

struct Vtx { float sx, sy, depth, u, v; };

static void tri(Canvas &c, const Vtx &a, const Vtx &b, const Vtx &d, const MdlTexture *tex, const uint8_t pal[256][3], float shade) {
	float minx = fminf(a.sx, fminf(b.sx, d.sx)), maxx = fmaxf(a.sx, fmaxf(b.sx, d.sx));
	float miny = fminf(a.sy, fminf(b.sy, d.sy)), maxy = fmaxf(a.sy, fmaxf(b.sy, d.sy));
	int x0 = (int)floorf(minx), x1 = (int)ceilf(maxx), y0 = (int)floorf(miny), y1 = (int)ceilf(maxy);
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 >= W) x1 = W - 1;
	if (y1 >= H) y1 = H - 1;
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
			float z = l0 * a.depth + l1 * b.depth + l2 * d.depth;
			if (z <= c.depth[y * W + x])
				continue;
			c.depth[y * W + x] = z;
			float u = l0 * a.u + l1 * b.u + l2 * d.u, v = l0 * a.v + l1 * b.v + l2 * d.v;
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
		fprintf(stderr, "usage: scene HDNW.SPK CDN.SPK modelId animId frame roomId out.png [centerColumn [heroX groundY scale yawDeg]]\n");
		return 2;
	}
	SpkArchive hd, cd;
	char err[128];
	if (spk_open(&hd, argv[1], err, sizeof(err)) || spk_open(&cd, argv[2], err, sizeof(err))) { fprintf(stderr, "%s\n", err); return 1; }
	uint32_t modelId = atoi(argv[3]), animId = atoi(argv[4]), frame = atoi(argv[5]), room = atoi(argv[6]);
	int centerCol = argc > 8 ? atoi(argv[8]) : -1;
	float heroX = argc > 9 ? (float)atof(argv[9]) : 320, groundY = argc > 10 ? (float)atof(argv[10]) : 340;
	float scale = argc > 11 ? (float)atof(argv[11]) : 2.2f, yaw = (argc > 12 ? (float)atof(argv[12]) : 0) * 3.14159265f / 180;

	size_t sz;
	MdlModel model;
	AnmAnim anim;
	uint8_t *d = load(hd, 13, modelId, sz);
	if (!d || !mdl_parse(d, sz, model)) { fprintf(stderr, "model parse failed\n"); return 1; }
	free(d);
	d = load(hd, 12, animId, sz);
	if (!d || !anm_parse(d, sz, anim)) { fprintf(stderr, "anim parse failed\n"); return 1; }
	free(d);
	if (anim.numParts != model.parts.size() || frame >= anim.numFrames) { fprintf(stderr, "anim has %u parts x %u frames, model %zu parts\n", anim.numParts, anim.numFrames, model.parts.size()); return 1; }

	Canvas c;
	c.rgba.assign((size_t)W * H * 4, 0);
	c.depth.assign((size_t)W * H, -1e30f);
	for (size_t i = 3; i < c.rgba.size(); i += 4) c.rgba[i] = 255;

	/* background: panorama window */
	uint8_t *nd = load(cd, 4, room, sz); size_t nsz = sz;
	uint8_t *im = load(cd, 3, room, sz);
	NodInfo ni; ImgPano pano;
	if (nd && im && nod_parse(nd, nsz, ni) && img_decode(im, sz, pano)) {
		if (centerCol < 0) centerCol = (int)pano.firstColumn + (int)pano.columns / 2;
		for (int x = 0; x < W; x++) {
			int col = ((centerCol - W / 2 + x) % (int)pano.circumference + (int)pano.circumference) % (int)pano.circumference - (int)pano.firstColumn;
			if (col < 0 || col >= (int)pano.columns) continue;
			for (int y = 0; y < H && y < (int)pano.height; y++) {
				uint8_t r, g, b;
				rgb555(ni.palette[pano.pix[(size_t)col * pano.height + y]], r, g, b);
				uint8_t *o = &c.rgba[((size_t)y * W + x) * 4];
				o[0] = r; o[1] = g; o[2] = b;
			}
		}
	} else fprintf(stderr, "panorama not available, plain background\n");
	free(nd); free(im);

	/* texture: first one found in any part */
	const MdlTexture *tex = NULL;
	for (size_t i = 0; i < model.parts.size() && !tex; i++)
		if (!model.parts[i].textures.empty()) tex = &model.parts[i].textures[0];

	/* pose all parts, find the lowest point to stand on the ground */
	std::vector<std::vector<float> > world(model.parts.size());
	float minZ = 1e30f;
	for (size_t p = 0; p < model.parts.size(); p++) {
		const MdlPart &pt = model.parts[p];
		world[p].resize(pt.verts.size());
		for (size_t i = 0; i + 2 < pt.verts.size(); i += 3) {
			anm_apply(anim.at(frame, (uint32_t)p), &pt.verts[i], &world[p][i]);
			float X = world[p][i] * cosf(yaw) - world[p][i + 1] * sinf(yaw), Y = world[p][i] * sinf(yaw) + world[p][i + 1] * cosf(yaw);
			world[p][i] = X; world[p][i + 1] = Y;
			if (world[p][i + 2] < minZ) minZ = world[p][i + 2];
		}
	}
	/* draw; skip later duplicates of a part name (alternate faces / torsos / pelvis variants) */
	std::vector<std::string> seen;
	size_t drawn = 0;
	for (size_t p = 0; p < model.parts.size(); p++) {
		const MdlPart &pt = model.parts[p];
		bool dup = false;
		for (size_t k = 0; k < seen.size(); k++) dup |= seen[k] == pt.name;
		if (dup) continue;
		seen.push_back(pt.name);
		const float *w = &world[p][0];
		for (size_t f = 0; f < pt.faces.size(); f++) {
			const MdlFace &fc = pt.faces[f];
			Vtx v[3];
			for (int k = 0; k < 3; k++) {
				const float *q = w + 3 * fc.v[k];   /* camera on +x looking toward -x: screen right = +y, depth = x */
				v[k].sx = heroX + scale * q[1];
				v[k].sy = groundY - scale * (q[2] - minZ);
				v[k].depth = q[0];
				v[k].u = pt.uvs.empty() ? 0 : pt.uvs[2 * fc.uv[k]];
				v[k].v = pt.uvs.empty() ? 0 : pt.uvs[2 * fc.uv[k] + 1];
			}
			/* normal -> world -> shade by angle to the camera axis (+x) */
			const AnmXform &x = anim.at(frame, (uint32_t)p);
			float nx = x.m[0] * fc.normal[0] + x.m[1] * fc.normal[1] + x.m[2] * fc.normal[2];
			float len = sqrtf(nx * nx + 1e-9f), ny = x.m[3] * fc.normal[0] + x.m[4] * fc.normal[1] + x.m[5] * fc.normal[2], nz = x.m[6] * fc.normal[0] + x.m[7] * fc.normal[1] + x.m[8] * fc.normal[2];
			len = sqrtf(nx * nx + ny * ny + nz * nz) + 1e-9f;
			float nxr = (nx * cosf(yaw) - ny * sinf(yaw)) / len;
			float shade = 0.55f + 0.6f * fmaxf(0.0f, nxr * 0.7f + (nz / len) * 0.5f);
			tri(c, v[0], v[1], v[2], tex, model.palette, shade);
			drawn++;
		}
	}
	printf("model %s: %zu parts, drawn %zu triangles, anim %s frame %u/%u, texture %s\n", model.name.c_str(), model.parts.size(), drawn, anim.name.c_str(), frame, anim.numFrames, tex ? "yes" : "none");
	bool ok = writePng(argv[7], W, H, c.rgba);
	spk_close(&hd); spk_close(&cd);
	return ok ? 0 : 1;
}
