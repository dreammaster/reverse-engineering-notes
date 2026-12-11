#include "model.h"
#include <math.h>
#include <string.h>

/* file magics are the dwords 'TRIM' / 'VOX8' stored little endian, i.e. the bytes spell "MIRT" / "8XOV" */

static uint32_t rd32(const uint8_t *p) {
	return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}
static float rdf(const uint8_t *p) {
	uint32_t v = rd32(p);
	float f;
	memcpy(&f, &v, 4);
	return f;
}
static std::string rdName(const uint8_t *p, size_t n) {
	size_t l = 0;
	while (l < n && p[l])
		l++;
	return std::string((const char *)p, l);
}

bool mdlParse(const uint8_t *d, size_t size, MdlModel &out) {
	if (size < 0x430 || memcmp(d, "MIRT", 4) != 0)
		return false;
	uint32_t hs = rd32(d + 4);
	out.id = rd32(d + 8);
	out.name = rdName(d + 12, 16);
	uint32_t n = rd32(d + 0x1C);
	if (n == 0 || n > 256 || hs > size || hs < 4u * n + 0x2C || hs - 4 * n < 0x2C + 1024)
		return false;
	for (int i = 0; i < 256; i++)
		memcpy(out.palette[i], d + 0x2C + i * 4 + 1, 3);
	std::vector<uint32_t> offs(n + 1);
	for (uint32_t i = 0; i < n; i++)
		offs[i] = rd32(d + hs - 4 * n + 4 * i);
	offs[n] = (uint32_t)size;
	out.parts.assign(n, MdlPart());
	for (uint32_t k = 0; k < n; k++) {
		size_t o = offs[k], end = offs[k + 1];
		if (o + 0x7C > end || end > size)
			return false;
		MdlPart &p = out.parts[k];
		p.name = rdName(d + o, 24);
		for (int i = 0; i < 3; i++) {
			p.bboxMin[i] = rdf(d + o + 0x18 + 4 * i);
			p.bboxSize[i] = rdf(d + o + 0x24 + 4 * i);
		}
		uint32_t nv = rd32(d + o + 0x60), nuv = rd32(d + o + 0x64), nf = rd32(d + o + 0x68);
		uint32_t ov = rd32(d + o + 0x6C), ouv = rd32(d + o + 0x70), of = rd32(d + o + 0x74);
		uint64_t on = ov == 0x78 ? (uint64_t)of + 40ull * nf : rd32(d + o + 0x78);
		if ((ov != 0x7C && ov != 0x78) || nv > 100000 || nuv > 1000000 || nf > 100000)
			return false;
		if (o + ov + 12ull * nv > end || o + ouv + 8ull * nuv > end || o + of + 40ull * nf > end)
			return false;
		p.verts.resize(3 * (size_t)nv);
		for (size_t i = 0; i < p.verts.size(); i++)
			p.verts[i] = rdf(d + o + ov + 4 * i);
		p.uvs.resize(2 * (size_t)nuv);
		for (size_t i = 0; i < p.uvs.size(); i++)
			p.uvs[i] = rdf(d + o + ouv + 4 * i);
		p.faces.resize(nf);
		for (uint32_t i = 0; i < nf; i++) {
			const uint8_t *f = d + o + of + 40 * i;
			MdlFace &fc = p.faces[i];
			for (int j = 0; j < 3; j++) {
				fc.v[j] = rd32(f + 4 * j);
				fc.uv[j] = rd32(f + 12 + 4 * j);
				fc.normal[j] = rdf(f + 28 + 4 * j);
				if (fc.v[j] >= nv || (nuv && fc.uv[j] >= nuv))   /* untextured models (nuv == 0) keep uv index 0 */
					return false;
			}
			fc.material = rd32(f + 24);
		}
		/* texture block after the (optional) per-vertex normals */
		size_t te = o + on + (ov == 0x78 ? 0 : 16ull * nv);
		if (te + 4 <= end) {
			uint32_t K = rd32(d + te);
			if (K >= 4 && K <= 24 && (K & 3) == 0 && te + K <= end) {
				std::vector<size_t> pos;
				pos.push_back(te + K);
				for (uint32_t i = 1; i < K / 4; i++)
					pos.push_back(te + rd32(d + te + 4 * i));
				bool ok = true;
				for (size_t q = 0; q < pos.size() && ok; q++) {
					if (pos[q] + 24 > end) {
						ok = false;
						break;
					}
					float fw = rdf(d + pos[q]), fh = rdf(d + pos[q] + 4);
					int w = (int)fw, h = (int)fh;
					if (w < 1 || h < 1 || w > 1024 || h > 1024 || pos[q] + 24 + (size_t)w * h > end) {
						ok = false;
						break;
					}
					MdlTexture t;
					t.w = w;
					t.h = h;
					t.pix.assign(d + pos[q] + 24, d + pos[q] + 24 + (size_t)w * h);
					p.textures.push_back(t);
				}
				if (!ok)
					p.textures.clear();
			}
		}
	}
	return true;
}

bool anmParse(const uint8_t *d, size_t size, AnmAnim &out) {
	if (size < 0x24 || (memcmp(d, "MIRT", 4) != 0 && memcmp(d, "8XOV", 4) != 0))
		return false;
	if (rd32(d + 4) != 0x24)
		return false;
	out.name = rdName(d + 8, 16);
	out.numParts = rd32(d + 0x18);
	out.numFrames = rd32(d + 0x1C);
	out.frameMs = rd32(d + 0x20);
	if (out.numParts == 0 || out.numParts > 1000 || out.numFrames > 100000 || size != 0x24 + (size_t)out.numParts * out.numFrames * 56)
		return false;
	out.xf.resize((size_t)out.numParts * out.numFrames);
	for (size_t i = 0; i < out.xf.size(); i++) {
		const uint8_t *r = d + 0x24 + i * 56;
		out.xf[i].flags = rd32(r);
		for (int j = 0; j < 3; j++)
			out.xf[i].t[j] = rdf(r + 8 + 4 * j);
		for (int j = 0; j < 9; j++)
			out.xf[i].m[j] = rdf(r + 20 + 4 * j);
	}
	return true;
}

double anmGroundSpeed(const MdlModel &model, const AnmAnim &anim) {
	double travel = 0;
	size_t pairs = 0;
	if (anim.numFrames < 2 || anim.frameMs == 0 || model.parts.size() != anim.numParts)
		return 0;
	for (uint32_t p = 0; p < anim.numParts; p++) {
		const std::string &n = model.parts[p].name;
		if (n.find("boot") == std::string::npos)
			continue;
		float zmin = 1e30f;
		for (uint32_t f = 0; f < anim.numFrames; f++)
			zmin = fminf(zmin, anim.at(f, p).t[2]);
		for (uint32_t f = 0; f + 1 < anim.numFrames; f++) {
			const AnmXform &a = anim.at(f, p), &b = anim.at(f + 1, p);
			if (a.t[2] < zmin + 0.6f && b.t[2] < zmin + 0.6f) {
				travel += hypot(b.t[0] - a.t[0], b.t[1] - a.t[1]);
				pairs++;
			}
		}
	}
	return pairs ? travel / pairs / anim.frameMs * 1000.0 / 12.0 : 0;
}
