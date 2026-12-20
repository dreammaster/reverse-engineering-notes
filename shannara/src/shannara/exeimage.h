/* Read access to the static data of SHANNARA.EXE (a DOS/4GW "LE" executable): the engine's own text, such as the default replies of the verbs, lives
 * there as C strings. The repository holds no game text, so handlers name a string by its address in the image (tables/engine_names.h) and the text is read
 * from the user's copy of the exe at run time. The page layout and the 32-bit address fixups are interpreted (tables of code and string pointers in the data hold link-time offsets). */
#ifndef SHANNARA_EXEIMAGE_H
#define SHANNARA_EXEIMAGE_H

#include <map>
#include <string>
#include <vector>

#include "common/types.h"

namespace Shannara {

class ExeImage {
public:
	ExeImage() : _pageSize(0), _dataOffset(0) {}
	bool load(const Common::Bytes &exe);
	/** The NUL-terminated string at a linear address ("" if the address is not in the image). */
	std::string cstring(uint32 address) const;
	bool loaded() const { return _pageSize != 0; }
	/** One byte of the image (false outside it). */
	bool byteAt(uint32 address, byte &out) const;
	/** The relocated value of the 32-bit address field at `address`, if the loader fixes one up there. */
	bool fixupAt(uint32 address, uint32 &value) const {
		std::map<uint32, uint32>::const_iterator it = _fixups.find(address);
		if (it == _fixups.end())
			return false;
		value = it->second;
		return true;
	}

private:
	struct Object { uint32 base, size, firstPage, pageCount; };

	Common::Bytes _d;
	uint32 _pageSize, _dataOffset;
	std::vector<Object> _objects;
	std::vector<uint32> _pageMap;
	std::map<uint32, uint32> _fixups;       // linear address of a 32-bit field -> value after relocation
};

} // namespace Shannara

#endif
