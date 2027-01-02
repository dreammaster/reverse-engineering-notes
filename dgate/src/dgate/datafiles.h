/* Death Gate's data files that have no reader in legend/. The first two are Shannara's (copied from shannara/src/shannara/datafiles, commit 770cda73). */
#ifndef DGATE_DATAFILES_H
#define DGATE_DATAFILES_H

#include "common/files.h"
#include "common/types.h"

namespace DGate {

/** The name of a numbered data file: DGATE012.PIC. */
std::string dataFileName(int number, const char *extension);

/** DGATE001.MUS: u16 count, per tune {u32 offset; u16 size} (size 0 ends the list), then the tunes as XMIDI files. */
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
	/** The XMIDI bytes of a tune. */
	bool xmidi(size_t i, Common::Bytes &out) const;

private:
	Common::Bytes _d;
	std::vector<Track> _tracks;
};

/** OBJECT.DAT: u16 size, then the names of the objects, NUL-terminated. */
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

/** DGATE001.VOC: all voices and sound effects. u16 count, u32 offsets[count], then unsigned 8 bit mono samples. A sound ends where the next one
 *  starts and the last offset is the end of the file, so there is one sound less than offsets. The file has 409 MB: only the directory is kept. */
class VocFile {
public:
	static const int kSampleRate = 22050;    // make_voice? 0x5FABC and make_sound set it, the file doesn't say

	/** Reads the directory; false if the file is missing (VGA version) or the directory makes no sense. */
	bool open(const Common::GameFiles &files, const std::string &name);
	size_t count() const { return _offsets.empty() ? 0 : _offsets.size() - 1; }
	uint32 size(size_t i) const { return i < count() ? _offsets[i + 1] - _offsets[i] : 0; }
	bool samples(size_t i, Common::Bytes &out);

private:
	Common::File _file;
	std::vector<uint32> _offsets;
};

/** The container of the SVGA version's videos (.Q, version 3): a 22 byte header, then chunks {u16 type; u32 size; data}: 1 = palette (768 bytes, 6 bit),
 *  2 = a frame, 0xFFFF = the end. Shannara's version 4 (Legend::QVideo) counts its size in blocks and has a longer header with an audio rate.
 *  The frames are made of blocks of 4 x 4 pixels, row by row; most codes say where to copy a block from. */
class Q3File {
public:
	Q3File() : _w(0), _h(0), _headerFrames(0), _fps(0) {}
	bool load(const Common::Bytes &data);
	int width() const { return _w; }
	int height() const { return _h; }
	int headerFrameCount() const { return _headerFrames; }
	int framesPerSecond() const { return _fps; }
	size_t frameCount() const { return _frames.size(); }
	const byte *palette() const { return &_d[_palette]; }
	const byte *frame(size_t i, uint32 &size) const {
		size = _frames[i].size;
		return &_d[_frames[i].offset];
	}
	/** Draws the changes of a frame into the picture of width() x height(), which has the one before. False if the data is wrong. */
	bool decode(size_t frame, Common::Bytes &picture) const;

private:
	struct Chunk {
		size_t offset;
		uint32 size;
	};
	Common::Bytes _d;
	std::vector<Chunk> _frames;
	size_t _palette;
	int _w, _h, _headerFrames, _fps;
};

} // namespace DGate

#endif
