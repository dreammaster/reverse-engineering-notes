#include "render.h"
#include <math.h>
#include <string.h>

Renderer::Renderer(int w, int h) : _w(w), _h(h), _nod(0), _pano(0), _zzz(0), _depthScale(1.0), _bgDirty(true), _overlaysDirty(false), _ripples(0), _rippleTime(0),
	_waterStale(true), _waterDirty(true) {
	_cam.vw = w;
	_cam.vh = h;
	_rgba.assign((size_t)w * h * 4, 0);
	_invDepth.assign((size_t)w * h, 0.0f);
}

void Renderer::setRoom(const NodInfo *nod, const ImgPano *pano, const std::vector<uint8_t> *zzz) {
	_nod = nod;
	_pano = pano;
	_zzz = zzz;
	_cam.img = pano;
	for (int i = 0; i < 3; i++)
		_cam.cam[i] = nod->camera[i];
	_depthScale = nod->unknown38 / 255.0;
	_bgDirty = true;
	_ripples = 0;
	for (int z = 0; z < 256; z++)
		_near[z] = (int)fmax(0.0, floor((1.0 - z * nod->unknown38 / 128000.0) * 256.0));
}

void Renderer::setRipples(const std::vector<WaterRipple> *ripples, uint32_t ms) {
	if (ripples != _ripples || ms != _rippleTime)
		_waterDirty = true;
	_ripples = ripples;
	_rippleTime = ms;
}

void Renderer::drawRipples() {
	if (_waterStale)
		_water = _bg;
	const int height = (int)_pano->height;
	for (size_t k = 0; k < _ripples->size(); k++) {
		const WaterRipple &r = (*_ripples)[k];
		const GraFrame &f = r.frame();
		const int left = panoPatchColumn(*_pano, f.x, f.w);
		for (int y = 0; y < f.h; y++)
			for (int x = 0; x < f.w; x++) {
				const uint8_t strength = r.strength(x, y);
				int col = left + x, row = f.y + y;
				if (!strength || !cell(col, row))
					continue;
				const int z = _depth.empty() ? 0 : _depth[(size_t)row * _pano->columns + col];
				int dx, dy;
				r.offset(_rippleTime, x, y, (_near[z] * strength) >> 8, dx, dy);
				int from = col + dx, fromRow = row + dy;
				if (!cell(from, fromRow)) {
					from = col;
					fromRow = row;
				}
				memcpy(&_water[((size_t)col * height + row) * 3], &_bg[((size_t)from * height + fromRow) * 3], 3);
			}
	}
	_waterStale = _waterDirty = false;
}

void Renderer::clearOverlays() {
	_overlays.clear();
	_overlaysDirty = true;
}

void Renderer::setOverlay(int slot, const GraImage *gra, uint32_t sub) {
	if (slot < 0 || slot > 4096)
		return;
	if ((size_t)slot >= _overlays.size()) {
		Overlay none = {0, 0};
		_overlays.resize(slot + 1, none);
	}
	if (_overlays[slot].gra != gra || _overlays[slot].sub != sub) {
		_overlays[slot].gra = gra;
		_overlays[slot].sub = sub;
		_overlaysDirty = true;
	}
}

void Renderer::backgroundPixel(int col, int row) {
	const size_t i = (size_t)col * _pano->height + row;
	rgb555(_nod->palette[_pano->pix[i]], _bg[3 * i], _bg[3 * i + 1], _bg[3 * i + 2]);
}

bool Renderer::cell(int &col, int row) const {
	const int columns = (int)_pano->columns;
	if (_pano->columns == _pano->circumference)
		col = ((col % columns) + columns) % columns;
	return col >= 0 && col < columns && row >= 0 && row < (int)_pano->height;
}

void Renderer::rebuildBackground() {
	const size_t n = (size_t)_pano->columns * _pano->height;
	if (_bgDirty) {
		_bg.resize(n * 3);
		for (int col = 0; col < (int)_pano->columns; col++)
			for (int row = 0; row < (int)_pano->height; row++)
				backgroundPixel(col, row);
		if (_zzz)
			_depth = *_zzz;
		else
			_depth.clear();
	} else {
		// only the places the overlays covered need to be put back
		for (size_t k = 0; k < _painted.size(); k++) {
			const Rect &r = _painted[k];
			for (int y = 0; y < r.h; y++)
				for (int x = 0; x < r.w; x++) {
					int col = r.x + x;
					if (cell(col, r.y + y)) {
						backgroundPixel(col, r.y + y);
						if (_zzz) {
							const size_t i = (size_t)(r.y + y) * _pano->columns + col;
							_depth[i] = (*_zzz)[i];
						}
					}
				}
		}
	}
	_painted.clear();
	for (size_t k = 0; k < _overlays.size(); k++) {
		const GraImage *g = _overlays[k].gra;
		if (!g || g->frames.empty() || g->frames[0].subs.empty())
			continue;
		const GraFrame &f = g->frames[0];
		const std::vector<uint8_t> &px = f.subs[_overlays[k].sub % f.subs.size()];
		const uint8_t *depth = f.depths.empty() || _depth.empty() ? 0 : &f.depths[_overlays[k].sub % f.depths.size()][0];
		const Rect r = {panoPatchColumn(*_pano, f.x, f.w), f.y, f.w, f.h};
		_painted.push_back(r);
		for (int y = 0; y < f.h; y++)
			for (int x = 0; x < f.w; x++) {
				const uint8_t idx = px[(size_t)y * f.w + x];
				if (g->mode >= 3 && idx == GRA_TRANSPARENT)
					continue;
				int col = r.x + x;
				if (!cell(col, r.y + y))
					continue;
				uint8_t *o = &_bg[((size_t)col * _pano->height + r.y + y) * 3];
				rgb555(g->palette[idx], o[0], o[1], o[2]);
				if (depth)
					_depth[(size_t)(r.y + y) * _pano->columns + col] = depth[(size_t)y * f.w + x];
			}
	}
	_bgDirty = _overlaysDirty = false;
	_waterStale = _waterDirty = true;
}

void Renderer::beginFrame() {
	if (_bgDirty || _overlaysDirty)
		rebuildBackground();
	const bool water = _ripples && !_ripples->empty();
	if (water && _waterDirty)
		drawRipples();
	const std::vector<uint8_t> &background = water ? _water : _bg;
	for (int y = 0; y < _h; y++)
		for (int x = 0; x < _w; x++) {
			uint8_t *o = &_rgba[((size_t)y * _w + x) * 4];
			o[3] = 255;
			float inv = 0.0f;
			double col, row;
			_cam.screenToPano(x + 0.5, y + 0.5, col, row);
			int circ = (int)_pano->circumference, ci = ((int)floor(col + 0.5) - (int)_pano->firstColumn + circ) % circ, ri = (int)floor(row);
			if (ci < 0 || ci >= (int)_pano->columns || ri < 0 || ri >= (int)_pano->height) {
				o[0] = o[1] = o[2] = 16;
			} else {
				memcpy(o, &background[((size_t)ci * _pano->height + ri) * 3], 3);
				if (!_depth.empty()) {
					double rho = _depth[(size_t)ri * _pano->columns + ci] * _depthScale;
					double theta = _cam.columnAzimuth(col) - _cam.heading;
					double axis = rho * cos(theta);
					if (axis > 0.1)
						inv = (float)(1.0 / axis);
				}
			}
			_invDepth[(size_t)y * _w + x] = inv;
		}
}

void Renderer::triangle(const Vtx &a, const Vtx &b, const Vtx &d, const MdlTexture *tex, const uint8_t pal[256][3], const float shade[3]) {
	int x0 = (int)floorf(fminf(a.sx, fminf(b.sx, d.sx))), x1 = (int)ceilf(fmaxf(a.sx, fmaxf(b.sx, d.sx)));
	int y0 = (int)floorf(fminf(a.sy, fminf(b.sy, d.sy))), y1 = (int)ceilf(fmaxf(a.sy, fmaxf(b.sy, d.sy)));
	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 >= _w)
		x1 = _w - 1;
	if (y1 >= _h)
		y1 = _h - 1;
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
			float &zb = _invDepth[(size_t)y * _w + x];
			/* nearer than what is there; the model may sink 0.75 ft into scenery so feet on the floor are not clipped */
			if (_pass == 2 ? ow != zb : ow <= zb / (1.0f + 0.75f * zb))
				continue;
			zb = ow;
			if (_pass == 1)
				continue;
			if (_pass == 2)
				zb = nextafterf(ow, HUGE_VALF);     // blended: not again
			float u = (l0 * a.uow + l1 * b.uow + l2 * d.uow) / ow, v = (l0 * a.vow + l1 * b.vow + l2 * d.vow) / ow;
			uint8_t col[3] = {200, 200, 200};
			if (tex) {
				int tx = (int)floorf(u * tex->w), ty = (int)floorf(v * tex->h);
				tx = ((tx % tex->w) + tex->w) % tex->w;
				ty = ((ty % tex->h) + tex->h) % tex->h;
				memcpy(col, pal[tex->pix[(size_t)ty * tex->w + tx]], 3);
			}
			uint8_t *o = &_rgba[((size_t)y * _w + x) * 4];
			for (int k = 0; k < 3; k++) {
				const float lit = fminf(255.0f, col[k] * shade[k]);
				o[k] = (uint8_t)(_pass == 2 ? o[k] + (lit - o[k]) * _opacity : lit);
			}
		}
}

void Renderer::glow(int x, int y, float ow, const double colour[3], double weight) {
	if (x < 0 || y < 0 || x >= _w || y >= _h || ow <= _invDepth[(size_t)y * _w + x])
		return;
	uint8_t *o = &_rgba[((size_t)y * _w + x) * 4];
	for (int k = 0; k < 3; k++)
		o[k] = (uint8_t)fmin(255.0, o[k] + colour[k] * 255.0 * weight);
}

void Renderer::drawParticle(const Particle &p) {
	const double kNearest = 5.0;
	double sx, sy, depth;
	if (!_cam.project(p.pos, sx, sy, depth) || depth < kNearest)
		return;
	const float ow = (float)(1.0 / depth);
	// its colour at its strength, which a flash takes far past it: what is added then goes to white
	const double colour[3] = {p.colour[0] *p.alpha, p.colour[1] *p.alpha, p.colour[2] *p.alpha};
	if (p.delayMs >= 0)
		return;
	if (p.shape == Particle::kDot) {
		const int x = (int)sx, y = (int)sy;
		if (x < 0 || y < 0 || x >= _w || y >= _h || ow <= _invDepth[(size_t)y * _w + x])
			return;
		uint8_t *o = &_rgba[((size_t)y * _w + x) * 4];
		for (int k = 0; k < 3; k++)
			o[k] = (uint8_t)(fmax(0.0, fmin(1.0, colour[k])) * 255.0);
	} else if (p.shape == Particle::kGlow) {
		// brightest where the eye's ray goes through its middle, gone a radius from there
		const double r = p.size * _cam.focalX() / depth;
		if (r <= 0)
			return;
		for (int y = (int)floor(sy - r); y <= (int)ceil(sy + r); y++)
			for (int x = (int)floor(sx - r); x <= (int)ceil(sx + r); x++) {
				const double dx = x + 0.5 - sx, dy = y + 0.5 - sy, far = (dx * dx + dy * dy) / (r * r);
				if (far < 1)
					glow(x, y, ow, colour, 1 - far);
			}
	} else if (p.shape == Particle::kRing || p.shape == Particle::kTallRing) {
		// a hollow shell, by how near its middle the line of sight passes
		const double r = p.size * _cam.focalX() / depth, reach = r * particles::ringReach(p.phase);
		const double wide = p.shape == Particle::kTallRing ? 2.0 : 1.0;
		if (r <= 0)
			return;
		for (int y = (int)floor(sy - reach); y <= (int)ceil(sy + reach); y++)
			for (int x = (int)floor(sx - reach / wide); x <= (int)ceil(sx + reach / wide); x++) {
				const double dx = (x + 0.5 - sx) * wide, dy = y + 0.5 - sy;
				const double weight = particles::ringWeight((dx * dx + dy * dy) / (r * r), p.phase);
				if (weight > 0)
					glow(x, y, ow, colour, weight);
			}
	} else {
		double lx, ly, before;
		if (!p.moved || !_cam.project(p.last, lx, ly, before) || before < kNearest)
			return;
		// a pixel wide at full strength and a quarter more, fading out a pixel to either side
		const bool across = fabs(sx - lx) >= fabs(sy - ly);
		const double from = across ? lx : ly, to = across ? sx : sy, side = across ? ly : lx, sideTo = across ? sy : sx;
		const double run = to - from, slope = run != 0 ? (sideTo - side) / run : 0, steep = sqrt(1 + slope * slope);
		const int first = (int)floor(std::min(from, to)), last = (int)floor(std::max(from, to));
		for (int u = std::max(first, -2); u <= std::min(last, std::max(_w, _h)); u++) {
			const double mid = side + slope * (u + 0.5 - from);
			for (int v = (int)floor(mid) - 2; v <= (int)floor(mid) + 3; v++) {
				const double weight = 1.25 - fabs(v + 0.5 - mid) / steep;
				if (weight > 0)
					glow(across ? u : v, across ? v : u, ow, colour, weight);
			}
		}
	}
}

size_t Renderer::drawModel(const MdlModel &model, const AnmAnim &anim, uint32_t frame, const double pos[3], double yaw, double upf, int onlyPart, double tumble, bool standing,
                           double opacity, uint64_t hidden, const ModelTint &tint) {
	if (anim.numParts != model.parts.size() || frame >= anim.numFrames || opacity <= 0)
		return 0;
	// one part holds the model's textures, of which each face names one
	const std::vector<MdlTexture> *textures = 0;
	for (size_t i = 0; i < model.parts.size() && !textures; i++)
		if (!model.parts[i].textures.empty())
			textures = &model.parts[i].textures;

	/* pose every part, find the lowest point so the feet stand on pos[2] */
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
	if (!standing)
		minZ = 0;
	double cy = cos(yaw), sy = sin(yaw);
	/* a single part (a flying body fragment) tumbles about its own centre */
	double pcx = 0, pcy = 0, pcz = 0, ct = cos(tumble), st = sin(tumble);
	if (onlyPart >= 0 && onlyPart < (int)model.parts.size()) {
		const std::vector<float> &q = posed[onlyPart];
		size_t n = q.size() / 3;
		for (size_t i = 0; i < n; i++) {
			pcx += q[3 * i] / upf;
			pcy += -q[3 * i + 1] / upf;
			pcz += (q[3 * i + 2] - minZ) / upf;
		}
		if (n) {
			pcx /= n;
			pcy /= n;
			pcz /= n;
		}
	}
	size_t drawn = 0;
	// one that shows through: first only what of it is nearest, then that blended once over what is behind
	for (int pass = opacity < 1 ? 0 : 1; pass < 2; pass++) {
		_pass = opacity < 1 ? pass + 1 : 0;
		_opacity = (float)opacity;
		std::vector<std::string> seen;
		for (size_t p = 0; p < model.parts.size(); p++) {
			const MdlPart &pt = model.parts[p];
			if (p < 64 && (hidden >> p & 1))
				continue;
			if (onlyPart >= 0 && (int)p != onlyPart)
				continue;
			bool dup = false;
			for (size_t k = 0; k < seen.size() && onlyPart < 0; k++)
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
					double lx = q[0] / upf, ly = -q[1] / upf, lz = (q[2] - minZ) / upf;   /* the panorama world is mirrored relative to the model space */
					if (onlyPart >= 0) {
						double dx = lx - pcx, dz = lz - pcz;
						lx = pcx + dx * ct + dz * st;
						lz = pcz - dx * st + dz * ct;
					}
					double w[3] = {pos[0] + lx *cy - ly * sy, pos[1] + lx *sy + ly * cy, pos[2] + lz};
					double sx, sy2, depth;
					if (!_cam.project(w, sx, sy2, depth)) {
						ok = false;
						break;
					}
					float ow = (float)(1.0 / depth);
					v[k].sx = (float)sx;
					v[k].sy = (float)sy2;
					v[k].ow = ow;
					v[k].uow = (pt.uvs.empty() ? 0 : pt.uvs[2 * fc.uv[k]]) * ow;
					v[k].vow = (pt.uvs.empty() ? 0 : pt.uvs[2 * fc.uv[k] + 1]) * ow;
				}
				if (!ok)
					continue;
				float nx = xf.m[0] * fc.normal[0] + xf.m[1] * fc.normal[1] + xf.m[2] * fc.normal[2];
				float ny = -(xf.m[3] * fc.normal[0] + xf.m[4] * fc.normal[1] + xf.m[5] * fc.normal[2]);
				float nz = xf.m[6] * fc.normal[0] + xf.m[7] * fc.normal[1] + xf.m[8] * fc.normal[2];
				float len = sqrtf(nx * nx + ny * ny + nz * nz) + 1e-9f;
				float wx = (float)(nx * cy - ny * sy), wy = (float)(nx * sy + ny * cy);
				float tcx = (float)(_cam.cam[0] - pos[0]), tcy = (float)(_cam.cam[1] - pos[1]), tl = sqrtf(tcx * tcx + tcy * tcy) + 1e-9f;
				const float lit = 0.5f * fmaxf(0.0f, (wx * tcx + wy * tcy) / (len * tl)) * 0.7f + 0.3f * fmaxf(0.0f, nz / len);
				float shade[3];
				for (int k = 0; k < 3; k++)
					shade[k] = 0.55f * tint.ambient[k] + lit * tint.light[k];
				const MdlTexture *tex = !textures ? 0 : &(*textures)[fc.material < textures->size() ? fc.material : 0];
				triangle(v[0], v[1], v[2], tex, model.palette, shade);
				drawn++;
			}
		}
	}
	_pass = 0;
	return drawn;
}
