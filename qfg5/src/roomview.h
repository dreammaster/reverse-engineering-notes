/*
 * RoomView: glue between the game state (Game graphics, game.h) and the Renderer (render.h).  It owns a cache of decoded overlay sprites (GRA, column-major) read from the
 * room archive and, each frame, tells the Renderer which graphics are attached and shown and which sub-frame each is on.
 */
#ifndef QFG5_ROOMVIEW_H
#define QFG5_ROOMVIEW_H

#include "game.h"
#include "gfx.h"
#include "render.h"
#include "spk.h"
#include <map>
#include <memory>

class GraphicCache {
public:
	explicit GraphicCache(SpkArchive *cdn) : _cdn(cdn) {}
	/* decoded overlay for a GRA id, or 0 if the resource is missing or malformed (cached either way) */
	const GraImage *get(uint32_t id);

private:
	SpkArchive *_cdn;
	std::map<uint32_t, std::unique_ptr<GraImage> > _cache;
};

/* Replaces the renderer's overlays by the graphics of `game` that are attached and shown, at the sub-frame given by the game clock. */
void syncOverlays(const Game &game, GraphicCache &cache, Renderer &renderer);

#endif
