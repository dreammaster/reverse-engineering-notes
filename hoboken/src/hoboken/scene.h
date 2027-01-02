// The picture of a room: a list of layers, each with the conditions for showing it
// (the original's setup_pic_regions).

#ifndef HOBOKEN_SCENE_H
#define HOBOKEN_SCENE_H

#include <set>
#include <vector>

#include "common/types.h"

namespace Hoboken {

class Logic;

/**
 * The pictures that make up the room's, bottom first, from a table of `count` layers at
 * offset:segment. A picture number is the file (HOBO_nn.PIC) times 256 plus the entry.
 */
std::vector<uint16> roomPictures(Logic &logic, uint16 offset, uint16 segment, int count);

/** The objects and region numbers of a table of clickable areas whose conditions do not hold: they cannot be pointed at. */
void hiddenRegions(Logic &logic, uint16 offset, uint16 segment, int count, std::set<int> &objects, std::set<int> &numbers);

} // namespace Hoboken

#endif
