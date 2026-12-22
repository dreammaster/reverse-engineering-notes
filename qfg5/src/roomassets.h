/*
 * The static data of one room view, loaded from the room archive (CDN.SPK): panorama (IMG), its node header (NOD), depth map (ZZZ),
 * clickable noun outlines (FTR), walk regions (RGD, shared by the views of a room) and the room's context message tree (scenery look text).
 * Panorama ids are room * 10 + view index.
 */
#ifndef QFG5_ROOMASSETS_H
#define QFG5_ROOMASSETS_H

#include "ftr.h"
#include "gfx.h"
#include "pano.h"
#include "qgm.h"
#include "rgd.h"
#include "spk.h"
#include <string>
#include <vector>

/// Verb numbers of a panorama click (sub_4585F0): the look and act cursors; a selected inventory item uses its own noun number
/// (ItemInfo::name, inventory.h). Verb 8 lines in the trees are conversation topics.
enum ClickVerb {
	kVerbLook = 1,
	kVerbAct = 4
};

struct RoomAssets {
	uint32_t panoId;
	int room;                    ///< panoId / 10
	ImgPano pano;
	NodInfo nod;
	std::vector<uint8_t> zzz;    ///< empty if missing or malformed
	FtrList ftr;                 ///< empty if the view has no outlines
	RgdFile rgd;
	bool hasRgd;
	QgmTree context;             ///< the tree qgRoomContextTree(room) names; empty if missing
	int contextTree;

	/// Load the view. Only the panorama and its header are required (false with a message otherwise); everything else is optional.
	bool load(const SpkArchive &cdn, uint32_t id, std::string *err);
	/// A camera for this view looking along `heading` (radians) with a viewport of w x h.
	PanoCamera camera(double heading, int w = 640, int h = 416) const;
	/// Noun under a screen pixel of `cam` (0 = nothing).
	int nounAt(const PanoCamera &cam, double sx, double sy) const;
	/// Look description of a noun in the context tree (empty if none).
	std::string look(int noun) const;
	/// Text of (noun, verb, cond, seq 1) in the context tree (empty if none). Verb 1 = look; see docs/formats.md "Clicking nouns".
	std::string line(int noun, int verb, int cond = 0) const;
	/// The narration QGGame_SetRoomContext shows on entering the room: (noun 0, verb 209), empty if the room has none.
	std::string entryText() const;
};

#endif
