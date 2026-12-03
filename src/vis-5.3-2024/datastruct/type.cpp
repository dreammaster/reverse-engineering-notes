#include "datastruct/type.h"

#include "Diagnostics.h"

TTypeData::TTypeData(int description, eTypeData type, eVisionaireTable link, int versionIn, int versionOut)
	: _description(description), _link(static_cast<int>(link)), _type(type), _versionIn(versionIn),
	  _versionOut(versionOut) {
}

TTypeData::TTypeData(int description, eTypeData type, int versionIn, int versionOut)
	: _description(description), _link(-2), _type(type), _versionIn(versionIn), _versionOut(versionOut) {
}

// Engine 5.3 (_ZN9TTypeDataC2Ei9eTypeData9eSaveGameiiii16eVisionaireTable): the constructor has the link as its last argument
// (offset +4) and does not check the savegame range any more.
TTypeData::TTypeData(int description, eTypeData type, eSaveGame savegame, int versionIn, int versionOut,
                     int saveVersionIn, int saveVersionOut, eVisionaireTable link)
	: _description(description), _link(static_cast<int>(link)), _type(type), _versionIn(versionIn), _versionOut(versionOut),
	  _saveVersionIn(saveVersionIn), _saveVersionOut(saveVersionOut), _saveGameType(savegame) {
}
