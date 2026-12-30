#include "dgate/picture.h"

#include <algorithm>

#include "dgate/datafiles.h"

namespace DGate {

/** Low bits of the flags: made for 320 x 200. */
static bool isSmall(byte flags) { return (flags & 15) == 3; }

static void enlarge(const Legend::PicImage &in, int y, Picture &out) {
	out.width = 2 * in.width;
	out.height = PictureStore::scaleY(y + in.height) - PictureStore::scaleY(y);
	out.pixels.resize((size_t)out.width * out.height);
	const byte *from = in.pixels.data();
	byte *to = out.pixels.data(), *const end = to + out.pixels.size();
	for (int row = 0; row < in.height; row++, from += in.width) {
		const int phase = (((y + row) % 5) + 5) % 5;
		for (int copies = phase == 2 || phase == 4 ? 3 : 2; copies > 0 && to < end; copies--) {
			for (int x = 0; x < in.width; x++) {
				*to++ = from[x];
				*to++ = from[x];
			}
		}
	}
}

void Picture::add(const Picture &other) {
	const int left = std::max(x, other.x), right = std::min(x + width, other.x + other.width);
	const int top = std::max(y, other.y), bottom = std::min(y + height, other.y + other.height);
	for (int row = top; row < bottom; row++) {
		byte *to = &pixels[(size_t)(row - y) * width - x];
		const byte *from = &other.pixels[(size_t)(row - other.y) * other.width - other.x];
		for (int column = left; column < right; column++)
			to[column] = other.invert ? to[column] ^ from[column] : from[column];
	}
}

const Legend::PicFile *PictureStore::file(int number) {
	for (auto it = _open.begin(); it != _open.end(); ++it) {
		if (it->first == number) {
			_open.splice(_open.begin(), _open, it);
			return &_open.front().second;
		}
	}
	Common::Bytes data;
	_open.push_front(std::make_pair(number, Legend::PicFile()));
	if (!_files.load(dataFileName(number, "PIC"), data) || !_open.front().second.load(data, false)) {
		_open.pop_front();
		return nullptr;
	}
	if (_open.size() > kFilesKept)
		_open.pop_back();
	return &_open.front().second;
}

bool PictureStore::load(int picture, int frame, Picture &out, bool large) {
	out.clear();
	const Legend::PicFile *f = picture >= 0 ? file(picture >> 8) : nullptr;
	Legend::PicImage in;
	if (!f || !f->decode((size_t)(picture & 255), in) || (in.pixels.empty() && !in.hasPalette))
		return false;
	int x = 0, y = 0;
	if (frame > 0 && !in.framePos.empty()) {
		const Common::Point &p = in.framePos[(size_t)std::min(frame, (int)in.framePos.size()) - 1];
		x = p.x;
		y = p.y;
	}
	if (large && isSmall(in.flags)) {
		out.x = scaleX(x);
		out.y = scaleY(y);
		enlarge(in, y, out);
	} else {
		out.x = x;
		out.y = y;
		out.width = in.width;
		out.height = in.height;
		out.pixels.swap(in.pixels);
	}
	out.invert = (in.flags & 0x40) != 0;
	out.delayBase = in.delayBase;
	out.delayRandom = in.delayRandom;
	out.hasPalette = in.hasPalette;
	if (in.hasPalette)
		memcpy(out.palette, in.palette, sizeof(out.palette));
	return true;
}

} // namespace DGate
