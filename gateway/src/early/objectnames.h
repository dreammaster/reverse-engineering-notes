/* OBJECT.DAT of the Early engine games: u16 byteLength followed by byteLength bytes of NUL terminated names. Entities refer to a name by a
 * 1-based byte offset into the blob (stored in the entity's compiled data), see gateway/docs/file-formats.md.
 */
#ifndef EARLY_OBJECTNAMES_H
#define EARLY_OBJECTNAMES_H

#include "common/types.h"

namespace Early {

class ObjectNames {
public:
	/** False if the file does not have exactly header + length bytes. */
	bool load(const Common::Bytes &data) {
		_pool.clear();
		if (data.size() < 2)
			return false;
		size_t n = (size_t)(data[0] | (data[1] << 8));
		if (data.size() != n + 2)
			return false;
		_pool.assign(data.begin() + 2, data.end());
		return true;
	}
	/** The name at a 1-based byte offset (0 = none); empty if out of range. */
	std::string at(unsigned offset1) const {
		if (offset1 == 0 || offset1 > _pool.size())
			return std::string();
		size_t i = offset1 - 1, e = i;
		while (e < _pool.size() && _pool[e])
			e++;
		return std::string((const char *)&_pool[i], e - i);
	}
	size_t poolSize() const { return _pool.size(); }

private:
	Common::Bytes _pool;
};

} // namespace Early

#endif
