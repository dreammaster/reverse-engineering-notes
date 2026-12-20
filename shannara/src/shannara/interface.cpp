#include "shannara/interface.h"

#include <cstdio>
#include <cstdlib>

namespace Shannara {

const Legend::PicImage *PictureSource::get(uint32_t id) {
	std::map<uint32_t, std::unique_ptr<Legend::PicImage> >::iterator c = _cache.find(id);
	if (c != _cache.end())
		return c->second.get();
	int file = (int)(id >> 8) & 0xFF;
	if (!_pics.count(file)) {
		char name[32];
		snprintf(name, sizeof name, "SHAN%03d.PIC", file);
		Common::Bytes d;
		std::unique_ptr<Legend::PicFile> pf(new Legend::PicFile());
		if (!_files.load(name, d) || !pf->load(d, false))
			pf.reset();
		_pics[file] = std::move(pf);
	}
	std::unique_ptr<Legend::PicImage> im;
	if (Legend::PicFile *pf = _pics[file].get()) {
		im.reset(new Legend::PicImage());
		if (!pf->decode(id & 0xFF, *im))
			im.reset();
	}
	const Legend::PicImage *r = im.get();
	_cache[id] = std::move(im);
	return r;
}

void Interface::drawRoom(Screen &screen) {
	if (const Legend::PicImage *room = _pics.get(_game.roomPicture()))
		screen.showRoomPicture(*room);
	Common::Rect pw = Screen::pictureWindow();
	const std::vector<uint32_t> &ov = _game.overlays();
	for (size_t i = 0; i < ov.size(); i++) {
		if (const Legend::PicImage *p = _pics.get(ov[i]))
			screen.drawPicture(*p, pw.left + p->x, pw.top + p->y);
	}
}

} // namespace Shannara
