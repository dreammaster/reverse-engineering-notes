/* The Shannara data files that have no counterpart in Xanth's formats.
 *
 *   MusFile     SHAN001.MUS   archive of XMIDI tunes: u16 count, then {u32 offset; u16 size} per entry (the last is a terminator, size 0); every tune is a complete
 *                             XMIDI file ("FORM" "XDIR" ... "CAT " "XMID")
 *   ObjectDat   OBJECT.DAT    u16 poolSize, then poolSize bytes of NUL-separated names and descriptions; object records refer to a string by its 1-based byte offset
 */
#ifndef SHANNARA_DATAFILES_H
#define SHANNARA_DATAFILES_H

#include "common/types.h"

namespace Shannara {

class MusFile {
public:
	struct Track {
		uint32 offset;
		uint16 size;
		bool validXmidi;     // starts with FORM/XDIR and its size matches the CAT chunk
	};

	bool load(const Common::Bytes &data);
	size_t trackCount() const { return _tracks.size(); }
	const Track &track(size_t i) const { return _tracks[i]; }
	/** The XMIDI bytes of a track. */
	bool xmidi(size_t i, Common::Bytes &out) const;

private:
	Common::Bytes _d;
	std::vector<Track> _tracks;
};

class ObjectDat {
public:
	bool load(const Common::Bytes &data);
	size_t poolSize() const { return _pool.size(); }
	/** The string at a 1-based offset (0 = none = empty); false if the offset is outside the pool. */
	bool text(uint32 offset1, std::string &out) const;
	size_t stringCount() const;

private:
	Common::Bytes _pool;
};

} // namespace Shannara

#endif
