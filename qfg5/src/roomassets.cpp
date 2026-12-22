#include <math.h>
#include "roomassets.h"
#include "roomexits.h"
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

std::vector<double> RoomAssets::triggerOutline(const PanoCamera &cam, size_t i) const {
	const std::vector<double> &p = rgd.triggers[i].poly;
	const size_t n = p.size() / 3;
	const double kNear = 0.1;   // feet in front of the camera
	const double dirX = cos(cam.heading), dirY = sin(cam.heading);
	std::vector<double> out;
	// clip the polygon against the near plane, then project it
	for (size_t a = 0; a < n; a++) {
		const double *u = &p[3 * a], *v = &p[3 * ((a + 1) % n)];
		const double du = (u[0] - cam.cam[0]) * dirX + (u[1] - cam.cam[1]) * dirY;
		const double dv = (v[0] - cam.cam[0]) * dirX + (v[1] - cam.cam[1]) * dirY;
		double w[2][3];
		int count = 0;
		if (du >= kNear) {
			for (int k = 0; k < 3; k++)
				w[count][k] = u[k];
			count++;
		}
		if ((du >= kNear) != (dv >= kNear)) {
			const double t = (kNear - du) / (dv - du);
			for (int k = 0; k < 3; k++)
				w[count][k] = u[k] + t * (v[k] - u[k]);
			count++;
		}
		for (int c = 0; c < count; c++) {
			double sx, sy, depth;
			if (cam.project(w[c], sx, sy, depth)) {
				out.push_back(sx);
				out.push_back(sy);
			}
		}
	}
	return out;
}

bool RoomAssets::triggerActive(size_t i) const {
	const RgdTrigger &t = rgd.triggers[i];
	return t.type != RgdTrigger::kView || t.view != (int)(panoId % 10);
}

int RoomAssets::triggerAt(const PanoCamera &cam, double sx, double sy) const {
	int script = -1;
	for (size_t i = 0; i < rgd.triggers.size(); i++) {
		if (!triggerActive(i))
			continue;
		const std::vector<double> q = triggerOutline(cam, i);
		const size_t n = q.size() / 2;
		bool in = false;
		for (size_t a = 0, b = n - 1; a < n; b = a++)
			if ((q[2 * a + 1] > sy) != (q[2 * b + 1] > sy) &&
			        sx < (q[2 * b] - q[2 * a]) * (sy - q[2 * a + 1]) / (q[2 * b + 1] - q[2 * a + 1]) + q[2 * a])
				in = !in;
		if (!in)
			continue;
		if (rgd.triggers[i].type != RgdTrigger::kScript)
			return (int)i;
		if (script < 0 || qgRoomSpot(room, kSpotTrigger, rgd.triggers[i].id))
			script = (int)i;
	}
	return script;
}

double RoomAssets::headingTo(const double point[3]) const {
	return atan2(point[1] - nod.camera[1], point[0] - nod.camera[0]);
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
