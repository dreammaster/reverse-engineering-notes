/*
 * The pictures of the world (QG2DObject): doors, shutters, fallen things and the like, each a sprite of one view of a room that stands on one of
 * its sub-frames until a room moves it. The world builder of a new game (0x4D8830) makes them all; tools/worlddata.py records what it makes.
 * A room finds one with WorldLookup and either sets its frame (slot +0x3C) or has it play up or down to a frame, with a sound (slot +0x38), which may start a little later.
 */
#include "qgm.h"
#include "roomengine.h"
#include <algorithm>
#include <stdlib.h>

namespace {

struct WorldPicture {
	int room, id, graphic, views, frame, heading;
};
struct WorldPerson {
	int room, id, model, entry, tree, noun, verb, cond, seq;
};
struct WorldStock {
	int owner, item, count;
};
#include "world_data.inc"

enum {
	kHidden = 0x7FFF, kLastFrame = -1, kMaxViews = 10, kObjId = 0x24
};

const WorldPicture *worldPicture(int id) {
	for (const WorldPicture &p : kWorldPictures)
		if (p.id == id)
			return &p;
	return 0;
}

uint32_t graphicOf(const WorldPicture &p, int view) {
	return (uint32_t)(p.room * 1000 + view * 100 + p.graphic);
}

} // End of anonymous namespace

/* The characters the world builder put in the room: they stand at their entry points when it is entered, before its code looks them up. */
void RoomEngine::addWorldPeople() {
	for (const WorldPerson &w : kWorldPeople) {
		if (w.room != _number || _fallen.count(w.id))
			continue;
		const uint32_t o = newPerson((uint32_t)w.id, w.model, 0, w.entry, 0);
		const QgmTree *t = w.tree > 0 ? _client->tree(w.tree) : 0;
		const QgmNode *node = t ? qgmFind(*t, w.noun, w.verb, w.cond, w.seq) : 0;
		if (!node)
			continue;
		if (RoomPerson *person = personAt(o)) {
			person->name = node->text;
			writeString(o + 0xC0, person->name.substr(0, 31));
		}
	}
}

/* One of them that has been killed does not come back. */
void RoomEngine::rememberDeath(uint32_t object) {
	const RoomPerson *p = personAt(object);
	if (!p)
		return;
	for (const WorldPerson &w : kWorldPeople)
		if (w.room == _number && (uint32_t)w.id == p->id)
			_fallen.insert(w.id);
}

void RoomEngine::addWorldStock() {
	for (const WorldStock &s : kWorldStock)
		_inventory.add(s.item, s.count, s.owner);
}

/* Returns true when a step has to wait for the picture to get there. */
bool RoomEngine::movePicture(uint32_t object, int frame, uint32_t sound, int soundDelayMs, uint32_t script, uint32_t atom) {
	const WorldPicture *p = worldPicture((int)read32(object + kObjId));
	if (!p)
		return false;
	// the number of frames and their pace, from the graphic of the first view it stands in
	int subs = 1, delay = 100;
	for (int view = 0; view < kMaxViews; view++)
		if (p->views >> view & 1) {
			_client->graphicInfo(graphicOf(*p, view), &subs, &delay);
			break;
		}
	const std::map<int, int>::const_iterator it = _pictureFrames.find(p->id);
	int from = it != _pictureFrames.end() ? it->second : p->frame;
	for (size_t i = 0; i < _pictureMoves.size();) {
		if (_pictureMoves[i].id != p->id) {
			i++;
			continue;
		}
		// turned around on its way
		const PictureMove m = _pictureMoves[i];
		const int done = std::min((int)((_clock - m.startMs) / m.stepMs), abs(m.to - m.from));
		from = m.from + (m.to < m.from ? -done : done);
		_pictureMoves.erase(_pictureMoves.begin() + i);
		if (m.atom)
			finishAtom(m.script, m.atom);
	}
	const int to = frame == kLastFrame ? subs - 1 : frame;
	_pictureFrames[p->id] = to;
	if (!sound)
		return false;
	const uint32_t s = p->room == _number ? newSound(sound) : 0;
	if (s)
		startSound(s, (uint32_t)std::max(soundDelayMs, 0));
	if (to == from || to == kHidden || from == kHidden)
		return false;
	PictureMove m = {p->id, from, to, _clock, (uint32_t)std::max(delay, 1), script, atom};
	_pictureMoves.push_back(m);
	return true;
}

void RoomEngine::updatePictures() {
	for (size_t i = 0; i < _pictureMoves.size();) {
		const PictureMove m = _pictureMoves[i];
		if (_clock - m.startMs < m.stepMs * (uint32_t)abs(m.to - m.from)) {
			i++;
			continue;
		}
		_pictureMoves.erase(_pictureMoves.begin() + i);
		if (m.atom)
			finishAtom(m.script, m.atom);
	}
}

std::vector<RoomEngine::ShownPicture> RoomEngine::shownPictures(int view) const {
	std::vector<ShownPicture> list;
	for (const WorldPicture &p : kWorldPictures) {
		if (p.room != _number || !(p.views >> view & 1))
			continue;
		const std::map<int, int>::const_iterator it = _pictureFrames.find(p.id);
		int sub = it != _pictureFrames.end() ? it->second : p.frame;
		for (const PictureMove &m : _pictureMoves)
			if (m.id == p.id) {
				const int done = std::min((int)((_clock - m.startMs) / m.stepMs), abs(m.to - m.from));
				sub = m.from + (m.to < m.from ? -done : done);
			}
		if (sub == kHidden)
			continue;
		const ShownPicture shown = {graphicOf(p, view), sub};
		list.push_back(shown);
	}
	return list;
}
