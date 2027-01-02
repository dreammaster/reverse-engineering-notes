/* The pictures of DGATE000.PIC and up, as they appear on the screen (original: load_pic?, display_pic?, 0x60AE0 - 0x61490).
 *
 * A picture is named by one number, file << 8 | entry, see pic(). Most pictures were made for 320 x 200 and are enlarged to 640 x 480 when they are loaded:
 * twice as wide, and 5 rows become 12. Which rows are repeated a third time depends on where the picture is on the screen, so parts of an animation fit. */
#ifndef DGATE_PICTURE_H
#define DGATE_PICTURE_H

#include <list>
#include <map>

#include "common/files.h"
#include "legend/pic.h"

namespace DGate {

struct Picture {
	int x = 0, y = 0;                    // where it belongs, relative to the window it is drawn in
	int width = 0, height = 0;
	bool invert = false;                 // drawn by exclusive or: drawing it again removes it
	bool hasPalette = false;
	byte palette[768];
	int delayBase = 0, delayRandom = 0;  // of a frame, in 1/20 s
	Common::Bytes pixels;

	bool empty() const { return pixels.empty(); }
	void clear() { *this = Picture(); }
	/** Draws another picture into this one, where both belong. */
	void add(const Picture &other);
};

class PictureStore {
public:
	/** small: for the VGA version, whose screen has 320 x 200: nothing is enlarged. */
	PictureStore(const Common::GameFiles &files, bool small = false) : _files(files), _small(small) {}
	/** A place in 320 x 200 on the screen of this version. */
	int toScreenX(int x) const { return _small ? x : scaleX(x); }
	int toScreenY(int y) const { return _small ? y : scaleY(y); }
	/** frame: which of its positions the picture gets, from 1; 0 = none, it is drawn at the window's corner. False if there is no such picture. */
	bool load(int picture, int frame, Picture &out) { return load(picture, frame, out, !_small); }
	/** For a screen of 320 x 200: as it is in the file. */
	bool loadSmall(int picture, int frame, Picture &out) { return load(picture, frame, out, false); }

	/** 320 x 200 to 640 x 480 */
	static int scaleX(int x) { return 2 * x; }
	static int scaleY(int y) { return y * 12 / 5; }

private:
	enum { kFilesKept = 8 };
	bool load(int picture, int frame, Picture &out, bool large);
	const Legend::PicFile *file(int number);

	const Common::GameFiles &_files;
	const bool _small;
	std::list<std::pair<int, Legend::PicFile>> _open;      // the last one used is first
};

} // namespace DGate

#endif
