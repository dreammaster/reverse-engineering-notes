/*
 * QfG5 3-D model (MDL, HDNW.SPK type 13, 'TRIM') and animation (ANM, type 12) readers.  See docs/formats.md.
 * Bounds checked, no exceptions.  'VOX8' models and the 3 odd-header models (660-662) are rejected (not decoded yet).
 */
#ifndef QFG5_MODEL_H
#define QFG5_MODEL_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

/// How a room colours a model, each channel relative to how it is drawn by default: what it has unlit, and what the light adds.
struct ModelTint {
	float ambient[3] = {1, 1, 1};
	float light[3] = {1, 1, 1};
};

struct MdlFace {
	uint32_t v[3];       /* vertex indices */
	uint32_t uv[3];      /* uv indices (per face corner) */
	uint32_t material;
	float normal[3];
};

struct MdlTexture {
	int w, h;
	std::vector<uint8_t> pix;   /* palette indexes, row major */
};

struct MdlPart {
	std::string name;
	float bboxMin[3], bboxSize[3];
	std::vector<float> verts;     /* x,y,z triples */
	std::vector<float> uvs;       /* u,v pairs */
	std::vector<MdlFace> faces;
	std::vector<MdlTexture> textures;   /* normally only on the root part */
};

struct MdlModel {
	uint32_t id;
	std::string name;
	uint8_t palette[256][3];      /* RGB */
	std::vector<MdlPart> parts;
};

bool mdlParse(const uint8_t *data, size_t size, MdlModel &out);

struct AnmXform {
	float t[3];
	float m[9];                   /* row major 3x3 (includes the model scale) */
	uint32_t flags;
};

struct AnmAnim {
	std::string name;
	uint32_t numParts, numFrames;
	uint32_t frameMs;             /* header word 0x20: milliseconds per frame (33, 66, 50, 100, 333, 1000 in the shipped files) */
	std::vector<AnmXform> xf;     /* [frame * numParts + part] */
	const AnmXform &at(uint32_t frame, uint32_t part) const {
		return xf[(size_t)frame * numParts + part];
	}
};

bool anmParse(const uint8_t *data, size_t size, AnmAnim &out);

/* Ground speed (feet per second) of a walk/run cycle estimated from the feet: mean horizontal speed of the 'boot' parts while they touch the floor (the animations are in place;
   the engine moves the character itself). Returns 0 if the model has no boot parts. Model units are 12 per foot. ESTIMATE, see docs/classes.md. */
struct MdlModel;
double anmGroundSpeed(const MdlModel &model, const AnmAnim &anim);

/* world = m * v + t */
inline void anmApply(const AnmXform &x, const float *v, float *o) {
	o[0] = x.m[0] * v[0] + x.m[1] * v[1] + x.m[2] * v[2] + x.t[0];
	o[1] = x.m[3] * v[0] + x.m[4] * v[1] + x.m[5] * v[2] + x.t[1];
	o[2] = x.m[6] * v[0] + x.m[7] * v[1] + x.m[8] * v[2] + x.t[2];
}

#endif
