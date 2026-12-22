#include "roomassets.h"
#include "rooms.h"
#include "roomview.h"
#include <stdlib.h>

static bool loadResource(const SpkArchive &ar, uint32_t type, uint32_t id, std::vector<uint8_t> &out) {
	const SpkEntry *e = spkFindId(&ar, type, id);
	if (!e)
		return false;
	uint8_t *p = spkRead(&ar, e);
	if (!p)
		return false;
	out.assign(p, p + e->size);
	free(p);
	return !out.empty();
}

bool RoomAssets::load(const SpkArchive &cdn, uint32_t id, std::string *err) {
	panoId = id;
	room = (int)(id / 10);
	contextTree = qgRoomContextTree(room);
	zzz.clear();
	ftr.polygons.clear();
	context.nodes.clear();
	hasRgd = false;

	std::vector<uint8_t> buf;
	if (!loadResource(cdn, 3, id, buf) || !imgDecode(&buf[0], buf.size(), pano)) {
		if (err)
			*err = "no panorama";
		return false;
	}
	if (!loadResource(cdn, 4, id, buf) || !nodParse(&buf[0], buf.size(), nod)) {
		if (err)
			*err = "no node header";
		return false;
	}
	if (!loadResource(cdn, 8, id, buf) || !zzzDecode(&buf[0], buf.size(), pano.columns, pano.height, zzz))
		zzz.clear();
	std::string msg;
	if (loadResource(cdn, 1, id, buf) && !ftrParse(&buf[0], buf.size(), &ftr, &msg))
		ftr.polygons.clear();
	if (loadResource(cdn, 6, (uint32_t)room, buf))
		hasRgd = rgdParse(&buf[0], buf.size(), rgd);
	if (loadResource(cdn, 5, (uint32_t)contextTree, buf) && !qgmParse(&buf[0], buf.size(), &context, &msg))
		context.nodes.clear();
	return true;
}

PanoCamera RoomAssets::camera(double heading, int w, int h) const {
	PanoCamera cam;
	cam.img = &pano;
	for (int i = 0; i < 3; i++)
		cam.cam[i] = nod.camera[i];
	cam.vw = w;
	cam.vh = h;
	cam.heading = heading;
	return cam;
}

int RoomAssets::nounAt(const PanoCamera &cam, double sx, double sy) const {
	return pickNoun(ftr, cam, sx, sy);
}

std::string RoomAssets::look(int noun) const {
	return nounLookText(context, noun);
}

std::string RoomAssets::line(int noun, int verb, int cond) const {
	const QgmNode *n = qgmFind(context, noun, verb, cond, 1);
	return n ? n->text : std::string();
}

std::string RoomAssets::entryText() const {
	return line(0, 209);
}
