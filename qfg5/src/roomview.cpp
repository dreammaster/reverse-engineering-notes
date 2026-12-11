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
