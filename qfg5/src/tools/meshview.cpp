/* meshview: draw the RGD walk mesh of a room over its panorama strip.
 *   meshview <CDN.SPK> <panoId> <out.png> [onlyRegionsWithinFeet]
 * Regions are projected at their floor height through the panorama cylinder (src/pano.h): fill colour = flags (green enabled, orange starts disabled, blue linked), outline white,
 * edges without a neighbour (the walkable boundary) red. Entry points are drawn as yellow crosses. */
#include "../gfx.h"
#include "../pano.h"
#include "../rgd.h"
#include "../spk.h"
#include "pngout.h"
#include <math.h>
#include <stdlib.h>

static uint8_t *load(SpkArchive &ar, uint32_t type, uint32_t id, size_t &size) {
	const SpkEntry *e = spkFindId(&ar, type, id);
	if (!e) {
		fprintf(stderr, "resource %u/%u not found\n", type, id);
		return NULL;
	}
	size = e->size;
	return spkRead(&ar, e);
}

struct Img {
	int w, h;
	std::vector<uint8_t> rgba;
};

static void put(Img &im, int x, int y, const uint8_t c[3], float a = 1.0f) {
	if (x < 0 || y < 0 || x >= im.w || y >= im.h)
		return;
	uint8_t *p = &im.rgba[((size_t)y * im.w + x) * 4];
	for (int k = 0; k < 3; k++)
		p[k] = (uint8_t)(p[k] * (1 - a) + c[k] * a);
}

static void line(Img &im, double x0, double y0, double x1, double y1, const uint8_t c[3]) {
	int n = (int)fmax(fabs(x1 - x0), fabs(y1 - y0)) + 1;
	for (int i = 0; i <= n; i++)
		put(im, (int)(x0 + (x1 - x0) * i / n), (int)(y0 + (y1 - y0) * i / n), c);
}

static bool proj(const PanoCamera &cam, double x, double y, double z, int firstCol, double &sx, double &sy) {
	double dx = x - cam.cam[0], dy = y - cam.cam[1], dz = z - cam.cam[2], rho = sqrt(dx * dx + dy * dy);
	if (rho < 1.0)
		return false;
	sx = cam.azimuthColumn(atan2(dy, dx)) - firstCol;
	sy = 200.0 - cam.ppr * dz / rho;
	return true;
}

static void matColor(uint32_t flags, uint8_t c[3]) {
	if (!(flags & 1)) {
		c[0] = 255;    /* starts disabled: a script enables it later */
		c[1] = 140;
		c[2] = 40;
	} else if (flags & 2) {
		c[0] = 80;    /* linked region */
		c[1] = 160;
		c[2] = 255;
	} else {
		c[0] = 60;
		c[1] = 200;
		c[2] = 80;
	}
}

int main(int argc, char **argv) {
	if (argc < 4) {
		fprintf(stderr, "usage: meshview CDN.SPK panoId out.png [maxFeet]\n");
		return 2;
	}
	SpkArchive cd;
	char err[128];
	if (spkOpen(&cd, argv[1], err, sizeof(err))) {
		fprintf(stderr, "%s\n", err);
		return 1;
	}
	uint32_t pid = atoi(argv[2]);
	double maxFeet = argc > 4 ? atof(argv[4]) : 1e9;
	size_t sz, nsz, rsz;
	uint8_t *im = load(cd, 3, pid, sz), *nd = load(cd, 4, pid, nsz), *rg = load(cd, 6, pid / 10, rsz);
	NodInfo ni;
	ImgPano pano;
	RgdFile rgd;
	if (!im || !nd || !rg || !nodParse(nd, nsz, ni) || !imgDecode(im, sz, pano) || !rgdParse(rg, rsz, rgd)) {
		fprintf(stderr, "room data not available\n");
		return 1;
	}
	PanoCamera cam;
	for (int i = 0; i < 3; i++)
		cam.cam[i] = ni.camera[i];
	Img out;
	out.w = pano.columns;
	out.h = pano.height;
	out.rgba.assign((size_t)out.w * out.h * 4, 255);
	for (uint32_t x = 0; x < pano.columns; x++)
		for (uint32_t y = 0; y < pano.height; y++) {
			uint8_t r, g, b;
			rgb555(ni.palette[pano.pix[(size_t)x * pano.height + y]], r, g, b);
			uint8_t *p = &out.rgba[((size_t)y * out.w + x) * 4];
			p[0] = r;
			p[1] = g;
			p[2] = b;
		}
	static const uint8_t white[3] = {255, 255, 255}, red[3] = {255, 40, 40}, yellow[3] = {255, 255, 0};
	int drawn = 0;
	for (size_t i = 0; i < rgd.regions.size(); i++) {
		const RgdRegion &r = rgd.regions[i];
		size_t n = r.poly.size() / 2;
		if (n < 3)
			continue;
		double cx = 0, cy = 0;
		for (size_t k = 0; k < n; k++) {
			cx += r.poly[2 * k];
			cy += r.poly[2 * k + 1];
		}
		cx /= n;
		cy /= n;
		if (hypot(cx - cam.cam[0], cy - cam.cam[1]) > maxFeet)
			continue;
		/* fill: sample the polygon in screen space via its triangle fan (skip if it wraps around the strip) */
		double sx[64], sy[64];
		bool ok = true;
		for (size_t k = 0; k < n && ok; k++)
			ok = proj(cam, r.poly[2 * k], r.poly[2 * k + 1], r.floorAt(r.poly[2 * k], r.poly[2 * k + 1]), pano.firstColumn, sx[k], sy[k]);
		if (!ok)
			continue;
		double mn = sx[0], mx = sx[0];
		for (size_t k = 1; k < n; k++) {
			mn = fmin(mn, sx[k]);
			mx = fmax(mx, sx[k]);
		}
		if (mx - mn > 1000)
			continue;
		uint8_t col[3];
		matColor(r.flags, col);
		for (size_t t = 1; t + 1 < n; t++) {
			double ax = sx[0], ay = sy[0], bx = sx[t], by = sy[t], dx = sx[t + 1], dy = sy[t + 1];
			double den = (by - dy) * (ax - dx) + (dx - bx) * (ay - dy);
			if (fabs(den) < 1e-6)
				continue;
			int x0 = (int)floor(fmin(ax, fmin(bx, dx))), x1 = (int)ceil(fmax(ax, fmax(bx, dx))), y0 = (int)floor(fmin(ay, fmin(by, dy))), y1 = (int)ceil(fmax(ay, fmax(by, dy)));
			for (int y = y0; y <= y1; y++)
				for (int x = x0; x <= x1; x++) {
					double l0 = ((by - dy) * (x - dx) + (dx - bx) * (y - dy)) / den, l1 = ((dy - ay) * (x - dx) + (ax - dx) * (y - dy)) / den, l2 = 1 - l0 - l1;
					if (l0 >= 0 && l1 >= 0 && l2 >= 0)
						put(out, x, y, col, 0.35f);
				}
		}
		/* outline sampled in 3D so straight world edges bend correctly */
		for (size_t k = 0; k < n; k++) {
			size_t k2 = (k + 1) % n;
			double px = 0, py = 0;
			for (int s = 0; s <= 16; s++) {
				double wx = r.poly[2 * k] + (r.poly[2 * k2] - r.poly[2 * k]) * s / 16, wy = r.poly[2 * k + 1] + (r.poly[2 * k2 + 1] - r.poly[2 * k + 1]) * s / 16, ex, ey;
				if (!proj(cam, wx, wy, r.floorAt(wx, wy), pano.firstColumn, ex, ey)) {
					s = 99;
					break;
				}
				if (s && fabs(ex - px) < 200)
					line(out, px, py, ex, ey, r.neighbour[k] < 0 ? red : white);
				px = ex;
				py = ey;
			}
		}
		drawn++;
	}
	for (size_t i = 0; i < rgd.entries.size(); i++) {
		double ex, ey;
		if (!proj(cam, rgd.entries[i].pos[0], rgd.entries[i].pos[1], rgd.entries[i].pos[2], pano.firstColumn, ex, ey))
			continue;
		for (int d = -6; d <= 6; d++) {
			put(out, (int)ex + d, (int)ey, yellow);
			put(out, (int)ex, (int)ey + d, yellow);
		}
	}
	printf("panorama %u: %zu regions (%d drawn), %zu entry points, camera (%.1f, %.1f, %.1f)\n", pid, rgd.regions.size(), drawn, rgd.entries.size(), cam.cam[0], cam.cam[1], cam.cam[2]);
	bool ok = writePng(argv[3], out.w, out.h, out.rgba);
	spkClose(&cd);
	return ok ? 0 : 1;
}
