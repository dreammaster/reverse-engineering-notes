#include "roomview.h"
#include <stdlib.h>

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
		NavPoint p;
		double orient = 0;
		if (!m || !an || an->numFrames == 0 || !game.nav().getEntryPoint(a.entrySlot, &p, &orient, 0))
			continue;
		uint32_t frameMs = an->frameMs ? an->frameMs : 66;
		uint32_t frame = ((game.now() - a.animStartMs) / frameMs) % an->numFrames;
		double pos[3] = {p.x, p.y, p.z};
		renderer.drawModel(*m, *an, frame, pos, orient);
	}
}
