#include "hoboken/scene.h"

#include "hoboken/logic/logic.h"

namespace Hoboken {

namespace {

// a layer: {u16 object, parent, picture, attribute; far condition routine}
const int kLayerSize = 12;

bool visible(Logic &g, uint32 layer) {
	uint16 object = g.w(layer), parent = g.w(layer + 2), attribute = g.w(layer + 6);
	uint32 routine = g.d(layer + 8);
	if (routine) {
		if (!g.pictureCondition(routine, object))
			return false;
	} else if (object && !parent && !attribute && !sub_4FCAE(g, object)) {
		return false;          // an object alone: shown when it is to be seen here
	}
	if (parent && !g.object_parent_is(object, parent))
		return false;
	return !attribute || g.object_has_attr(object, attribute);
}

} // namespace

std::vector<uint16> roomPictures(Logic &logic, uint16 offset, uint16 segment, int count) {
	std::vector<uint16> pictures;
	for (int i = 0; i < count; i++) {
		uint32 layer = Logic::linear(segment, (uint16)(offset + i * kLayerSize));
		if (visible(logic, layer))
			pictures.push_back((uint16)logic.w(layer + 4));
	}
	return pictures;
}

void hiddenRegions(Logic &logic, uint16 offset, uint16 segment, int count, std::set<int> &objects, std::set<int> &numbers) {
	for (int i = 0; i < count; i++) {
		uint32 layer = Logic::linear(segment, (uint16)(offset + i * kLayerSize));
		if (visible(logic, layer))
			continue;
		// the third word is a region's number here; without one it is the object's
		int number = (uint16)logic.w(layer + 4);
		if (number)
			numbers.insert(number);
		else
			objects.insert((uint16)logic.w(layer));
	}
}

} // namespace Hoboken
