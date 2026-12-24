/* What the game starts with. The values are generated from the original program by tools/gen_tables.py. */
#ifndef DGATE_TABLES_TABLES_H
#define DGATE_TABLES_TABLES_H

#include "common/types.h"
#include "dgate/tables/savedvars.h"

namespace DGate {
namespace Tables {

enum {
	kObjectCount = 487,
	kObjectBytes = 18096,        // all records together
	kAttributeCount = 22,
	kSavedFieldCount = 221,
	kSavedBytes = 5080           // all saved variables together
};

struct AttributeDef {
	byte bit;                    // counted from offset 8 of the record
	uint32 types;                // bit (type - 1): objects of this type can have the attribute
};

/** A saved variable: where the original keeps it, and where we do. */
struct SavedField {
	uint32 address;              // in the SVGA version
	uint16 offset;               // in SavedVars
	uint16 count;                // elements, more than one for arrays
	uint8 size;                  // bytes per element: 1, 2 or 4, little endian in a savegame
	const char *name;
};

extern const byte kObjectTypes[kObjectCount];
extern const byte kObjectRecords[kObjectBytes];      // one after the other
extern const byte kSlotCounts[5];                    // lists of contents that an object of type 1..5 has
extern const AttributeDef kAttributes[kAttributeCount];
extern const SavedField kSavedFields[kSavedFieldCount];
extern const byte kSavedValues[kSavedBytes];

} // namespace Tables
} // namespace DGate

#endif
