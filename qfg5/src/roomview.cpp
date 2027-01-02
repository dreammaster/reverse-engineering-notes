#include "roomview.h"
#include <stdlib.h>
#include <string.h>

const GraImage *GraphicCache::get(uint32_t id) {
	std::map<uint32_t, std::unique_ptr<GraImage> >::iterator it = _cache.find(id);
	if (it != _cache.end())
		return it->second.get();
	std::unique_ptr<GraImage> img;
	const SpkEntry *e = spkFindId(_cdn, 2, id);
	if (e) {
		uint8_t *d = spkRead(_cdn, e);
		GraImage g;
		if (d && graDecode(d, e->size, g, id >= 200000))
			img.reset(new GraImage(g));
		free(d);
	}
	const GraImage *p = img.get();
	_cache[id] = std::move(img);
	return p;
}

void syncOverlays(const Game &game, GraphicCache &cache, Renderer &renderer) {
	const std::vector<GameGraphic> &gs = game.graphics();
	for (size_t i = 0; i < gs.size(); i++) {
		const GameGraphic &g = gs[i];
		const GraImage *img = (g.id && g.attached && g.shown) ? cache.get(g.id) : 0;
		uint32_t sub = g.sub;
		if (img && g.animate && !img->frames.empty()) {
			uint32_t delay = img->frames[0].delay ? img->frames[0].delay : 100;
			sub = (game.now() - g.startMs) / delay;
		}
		renderer.setOverlay((int)i, img, sub);
	}
}

const MdlModel *ActorCache::model(uint32_t id) {
	std::map<uint32_t, std::unique_ptr<MdlModel> >::iterator it = _models.find(id);
	if (it != _models.end())
		return it->second.get();
	std::unique_ptr<MdlModel> m;
	const SpkEntry *e = spkFindId(_hd, 13, id);
	if (e) {
		uint8_t *d = spkRead(_hd, e);
		MdlModel tmp;
		if (d && mdlParse(d, e->size, tmp))
			m.reset(new MdlModel(tmp));
		free(d);
	}
	const MdlModel *p = m.get();
	_models[id] = std::move(m);
	return p;
}

const AnmAnim *ActorCache::anim(uint32_t id) {
	std::map<uint32_t, std::unique_ptr<AnmAnim> >::iterator it = _anims.find(id);
	if (it != _anims.end())
		return it->second.get();
	std::unique_ptr<AnmAnim> a;
	const SpkEntry *e = spkFindId(_hd, 12, id);
	if (e) {
		uint8_t *d = spkRead(_hd, e);
		AnmAnim tmp;
		if (d && anmParse(d, e->size, tmp))
			a.reset(new AnmAnim(tmp));
		free(d);
	}
	const AnmAnim *p = a.get();
	_anims[id] = std::move(a);
	return p;
}

void drawActors(const Game &game, ActorCache &cache, Renderer &renderer) {
	const std::vector<GameActor> &as = game.actors();
	for (size_t i = 0; i < as.size(); i++) {
		const GameActor &a = as[i];
		if (!a.objId || !a.present)
			continue;
		const MdlModel *m = cache.model(a.objId);
		const AnmAnim *an = cache.anim(a.anim);
		double pos[3], orient = 0;
		if (!m || !an || an->numFrames == 0 || !game.actorPlace((int)i + 1, pos, &orient))
			continue;
		uint32_t frameMs = an->frameMs ? an->frameMs : 66;
		uint32_t step = (game.now() - a.animStartMs) / frameMs;
		uint32_t frame = a.seqOn ? (uint32_t)a.seq.frame : a.mode == GameActor::kLoop ? step % an->numFrames : a.mode == GameActor::kHold ? (a.restFrame < an->numFrames ? a.restFrame : an->numFrames - 1) : (step < an->numFrames ? step : an->numFrames - 1);
		renderer.drawModel(*m, *an, frame, pos, orient);
	}
}

/* The same placing as Renderer::drawModel: the part's frame of the animation, the model mirrored, its feet on the floor. */
bool modelPoint(const MdlModel &model, const AnmAnim &anim, uint32_t frame, const double pos[3], double yaw, double upf, bool standing,
                int part, const double offset[3], double out[3]) {
	if (anim.numParts != model.parts.size() || part < 0 || part >= (int)model.parts.size() || frame >= anim.numFrames)
		return false;
	float minZ = standing ? 1e30f : 0;
	for (size_t p = 0; standing && p < model.parts.size(); p++)
		for (size_t i = 0; i + 2 < model.parts[p].verts.size(); i += 3) {
			float q[3];
			anmApply(anim.at(frame, (uint32_t)p), &model.parts[p].verts[i], q);
			minZ = std::min(minZ, q[2]);
		}
	const float at[3] = {(float)offset[0], (float)offset[1], (float)offset[2]};
	float q[3];
	anmApply(anim.at(frame, (uint32_t)part), at, q);
	const double lx = q[0] / upf, ly = -q[1] / upf;
	out[0] = pos[0] + lx * cos(yaw) - ly * sin(yaw);
	out[1] = pos[1] + lx * sin(yaw) + ly * cos(yaw);
	out[2] = pos[2] + (q[2] - minZ) / upf;
	return true;
}

void drawFragments(const Game &game, ActorCache &cache, Renderer &renderer) {
	const std::vector<GameFragment> &fs = game.fragments();   // and what is in the air
	for (size_t i = 0; i < fs.size(); i++) {
		const GameFragment &f = fs[i];
		const MdlModel *m = cache.model(f.objId);
		const AnmAnim *an = cache.anim(f.anim);
		if (!m || !an || an->numFrames == 0)
			continue;
		uint32_t frameMs = an->frameMs ? an->frameMs : 66;
		uint32_t frame = ((f.poseMs - f.animStartMs) / frameMs) % an->numFrames;
		renderer.drawModel(*m, *an, frame, f.pos, f.yaw, f.objId == 100 ? 1.0 : 12.0, f.part, f.tumble);   // the dragon's model is in feet
	}
	for (const GameFlyer &f : game.flyers) {
		const MdlModel *m = cache.model(f.objId);
		const AnmAnim *an = cache.anim(f.objId * 100);
		if (m && an && an->numFrames)
			renderer.drawModel(*m, *an, f.frame < an->numFrames ? f.frame : an->numFrames - 1, f.pos, f.yaw, f.unitsPerFoot,
			                   m->parts.size() == 1 && f.tumble ? 0 : -1, f.tumble, !f.atOrigin, 1.0 - f.clear);   // one part turns about its middle
	}
}

void drawParticles(const Game &game, Renderer &renderer) {
	for (const Particle &p : game.particles())
		renderer.drawParticle(p);
	for (const Particle &p : game.heldParticles())
		renderer.drawParticle(p);
}

void attachFlyerPoints(Game &game, ActorCache &cache) {
	game.flyerPoint = [&cache](const GameFlyer & f, int part, const double offset[3], double out[3]) {
		const MdlModel *m = cache.model(f.objId);
		const AnmAnim *an = cache.anim(f.objId * 100);
		return m && an && an->numFrames && modelPoint(*m, *an, std::min(f.frame, an->numFrames - 1), f.pos, f.yaw, f.unitsPerFoot, !f.atOrigin,
		        part, offset, out);
	};
}

void attachActorModels(Game &game, ActorCache &cache) {
	game.animFrames = [&cache](uint32_t id) {
		const AnmAnim *a = cache.anim(id);
		return a ? (uint32_t)a->numFrames : 0u;
	};
	game.animLengthMs = [&cache](uint32_t id) {
		const AnmAnim *a = cache.anim(id);
		return a ? a->numFrames * (a->frameMs ? a->frameMs : 66) : 0;
	};
	game.actorPoint = [&game, &cache](int actor, int part, const double offset[3], double out[3]) {
		if (actor < 1 || (size_t)actor > game.actors().size())
			return false;
		const GameActor &a = game.actors()[actor - 1];
		const MdlModel *m = cache.model(a.objId);
		const AnmAnim *an = cache.anim(a.walking ? a.walkAnim : a.anim);
		double pos[3], yaw;
		if (!m || !an || !an->numFrames || !game.actorPlace(actor, pos, &yaw))
			return false;
		uint32_t frame = 0;
		if (a.walking)
			frame = (game.now() - a.walkStartMs) / (an->frameMs ? an->frameMs : 66) % an->numFrames;
		else if (a.seqOn)
			frame = std::min<uint32_t>(a.seq.frame, an->numFrames - 1);
		return modelPoint(*m, *an, frame, pos, yaw, a.objId == 100 ? 1.0 : 12.0, true, part, offset, out);
	};
	attachFlyerPoints(game, cache);
	game.partCount = [&cache](uint32_t id) {
		const MdlModel *m = cache.model(id);
		return m ? (int)m->parts.size() : 0;
	};
}

static uint32_t rd16(const uint8_t *p) {
	return p[0] | (p[1] << 8);
}

static uint32_t rd32(const uint8_t *p) {
	return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

uint32_t wavDurationMs(const uint8_t *d, size_t size) {
	if (size < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4))
		return 0;
	uint32_t rate = 0, avgBytes = 0, samples = 0, dataBytes = 0;
	size_t pos = 12;
	while (pos + 8 <= size) {
		uint32_t len = rd32(d + pos + 4);
		const uint8_t *c = d + pos + 8;
		if (!memcmp(d + pos, "fmt ", 4) && len >= 12 && pos + 8 + 12 <= size) {
			rate = rd32(c + 4);
			avgBytes = rd32(c + 8);
		} else if (!memcmp(d + pos, "fact", 4) && len >= 4 && pos + 12 <= size) {
			samples = rd32(c);
		} else if (!memcmp(d + pos, "data", 4)) {
			dataBytes = len;
			break;
		}
		pos += 8 + len + (len & 1);
	}
	if (samples && rate)
		return (uint32_t)((uint64_t)samples * 1000 / rate);
	if (dataBytes && avgBytes)
		return (uint32_t)((uint64_t)dataBytes * 1000 / avgBytes);
	return 0;
}

bool VoiceBank::has(const std::string &name) const {
	const SpkEntry *e = spkFindName(_cda, name.c_str());
	return e && e->type == 10;
}

uint8_t *VoiceBank::read(const std::string &name, size_t *size) {
	const SpkEntry *e = spkFindName(_cda, name.c_str());
	if (!e || e->type != 10)
		return 0;
	if (size)
		*size = e->size;
	return spkRead(_cda, e);
}

bool VoiceBank::decode(const std::string &name, PcmAudio *out) {
	size_t sz = 0;
	uint8_t *d = read(name, &sz);
	bool ok = d && wavDecode(d, sz, out);
	free(d);
	return ok;
}

uint32_t VoiceBank::durationMs(const std::string &name) {
	std::map<std::string, uint32_t>::iterator it = _durations.find(name);
	if (it != _durations.end())
		return it->second;
	size_t sz = 0;
	uint8_t *d = read(name, &sz);
	uint32_t ms = d ? wavDurationMs(d, sz) : 0;
	free(d);
	_durations[name] = ms;
	return ms;
}

void attachVoices(Game &game, VoiceBank &bank) {
	game.voiceDurationMs = [&bank](const std::string & name) {
		return bank.durationMs(name);
	};
}

int pickNoun(const FtrList &ftr, const PanoCamera &cam, double sx, double sy) {
	if (!cam.img)
		return 0;
	double col, row;
	cam.screenToPano(sx, sy, col, row);
	double local = col - cam.img->firstColumn;
	if (local < 0)
		local += cam.img->circumference;
	// the outlines are stored mirrored inside the image: x = columns - (column - firstColumn)
	return ftr.hit((int)ceil(cam.img->columns - local), (int)floor(row));
}

std::string nounLookText(const QgmTree &context, int noun) {
	const QgmNode *n = qgmFind(context, noun, 1, 0, 1);
	return n ? n->text : std::string();
}
