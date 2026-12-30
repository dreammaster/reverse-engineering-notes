/*
 * RoomView: glue between the game state (Game graphics, game.h) and the Renderer (render.h).  It owns a cache of decoded overlay sprites (GRA, column-major) read from the
 * room archive and, each frame, tells the Renderer which graphics are attached and shown and which sub-frame each is on.
 */
#ifndef QFG5_ROOMVIEW_H
#define QFG5_ROOMVIEW_H

#include "game.h"
#include "audio.h"
#include "ftr.h"
#include "gfx.h"
#include "model.h"
#include "pano.h"
#include "qgm.h"
#include "render.h"
#include "spk.h"
#include <string>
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

/* Decoded character models and animations read from the HDNW archive, cached by id (null entries remember failures). */
class ActorCache {
public:
	explicit ActorCache(SpkArchive *hdnw) : _hd(hdnw) {}
	const MdlModel *model(uint32_t id);
	const AnmAnim *anim(uint32_t id);

private:
	SpkArchive *_hd;
	std::map<uint32_t, std::unique_ptr<MdlModel> > _models;
	std::map<uint32_t, std::unique_ptr<AnmAnim> > _anims;
};

/* Noun under a screen pixel: maps it to a panorama column/row with the camera, makes the column relative to the image's first column and mirrors it (the FTR
   outlines are image local, x = columns - column) and asks the room's FTR polygon list. Returns the noun number, or 0 if nothing is there. */
int pickNoun(const FtrList &ftr, const PanoCamera &cam, double sx, double sy);

/* Look description of a picked (scenery) noun: (noun, verb 1, cond 0, seq 1) of the room's context tree (qgRoomContextTree(room), rooms.h; room =
   panorama id / 10). Empty if the tree has none. (The display names of tree 199 are for character ids, a different noun space.) */
std::string nounLookText(const QgmTree &context, int noun);

/* Draws every present actor of `game` into the renderer's current frame (call after Renderer::beginFrame): model = object id, position and yaw from the nav entry point,
   animation frame from the game clock (looping). */
void drawActors(const Game &game, ActorCache &cache, Renderer &renderer);

/* Also draws the flying body parts of killed characters (Game::fragments): one model part each, frozen in the death pose and tumbling. */
void drawFragments(const Game &game, ActorCache &cache, Renderer &renderer);

/* Draws the effects particles (blood bursts and trails). */
void drawParticles(const Game &game, Renderer &renderer);
/// Where the point `offset` (in the part's own units) of part `part` is on a model drawn so; false if it has no such part.
bool modelPoint(const MdlModel &model, const AnmAnim &anim, uint32_t frame, const double pos[3], double yaw, double unitsPerFoot,
                bool standing, int part, const double offset[3], double out[3]);
/// Game::flyerPoint over these models.
void attachFlyerPoints(Game &game, ActorCache &cache);

/* Lets Game::killActor ask how many parts a character model has. */
void attachActorModels(Game &game, ActorCache &cache);

/* Voice recordings: CDA.SPK type 10 resources named like the QGM voice file names (e.g. a05k0108.041). They are RIFF WAVE files with MS-ADPCM (format 2, mono, 22050 Hz). */
class VoiceBank {
public:
	explicit VoiceBank(SpkArchive *cda) : _cda(cda) {}
	bool has(const std::string &name) const;
	/* duration in milliseconds from the WAVE `fact` sample count (else data size / average byte rate); 0 if there is no such recording or the header is bad */
	uint32_t durationMs(const std::string &name);
	/* the raw WAVE file bytes (caller frees with free()), or 0 */
	uint8_t *read(const std::string &name, size_t *size);
	/* the decoded 16-bit PCM of a recording (audio.h); false if there is none */
	bool decode(const std::string &name, PcmAudio *out);

private:
	SpkArchive *_cda;
	std::map<std::string, uint32_t> _durations;
};

/* Duration in ms of an in-memory RIFF WAVE file (0 if malformed). */
uint32_t wavDurationMs(const uint8_t *data, size_t size);

/* Makes game.say() use the recorded durations. */
void attachVoices(Game &game, VoiceBank &bank);

#endif
