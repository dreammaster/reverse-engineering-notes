/* The initial values of the game's static state, generated from the original executable by tools/gen_tables.py. */
#ifndef SHANNARA_TABLES_H
#define SHANNARA_TABLES_H

#include "common/types.h"

namespace Shannara {
namespace Tables {

enum { kRegionCount = 92, kRoomCount = 68 };

struct RegionInfo {
	uint32 addr;         // address in the original's data segment (regions are identified by it)
	uint32 size;
};
struct AttrDesc {
	byte bit;            // bit number counted from the start of the record's attribute bytes (record offset 8)
	uint32 typeMask;     // bit (type - 1) set = the attribute exists for objects of that type
};
struct RoomEntry {
	uint16 room;         // object id of the room
	uint32 picId;        // (picture file << 8) | entry; 0x32 = blank; the base picture (flags can override it)
	uint16 musicRoom;    // the music table lists the same rooms in the same order
	int32 music;         // track reference, negative = none
};

extern const int kObjectCount;
extern const byte kObjectTypes[];
extern const byte kObjectRecords[];       // the records one after the other, sizes by type (36, 44, 48, 24, 52)
extern const uint32 kObjectRecordsSize;
extern const RegionInfo kRegions[kRegionCount];
extern const byte kRegionData[];          // the regions one after the other
extern const byte kTailA[4];
extern const byte kTailB[0x30];
extern const byte kSlotCounts[5];         // child-list slots of an object of type 1..5
extern const AttrDesc kAttrs[];
extern const int kAttrCount;
extern const RoomEntry kRooms[kRoomCount];
extern const int kPlayerA, kPlayerB, kSpecialObject;

} // namespace Tables
} // namespace Shannara

#endif
