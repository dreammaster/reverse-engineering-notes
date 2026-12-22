#include "shannara/combatview.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Shannara {

CombatView::CombatView(Screen &screen, PictureSource &pics) : _screen(screen), _pics(pics) {
	// the fight uses the main screen's palette (SHAN000.PIC entry 36) with the interface's colour 254; what that palette leaves magenta (unused) is black
	if (const Legend::PicImage *back = _pics.get(36)) {
		byte pal[768];
		memcpy(pal, back->palette, 768);
		for (int i = 0; i < 256; i++)
			if (pal[i * 3] == 63 && pal[i * 3 + 1] == 0 && pal[i * 3 + 2] == 63)
				pal[i * 3] = pal[i * 3 + 2] = 0;
		pal[254 * 3] = pal[254 * 3 + 1] = 7;
		pal[254 * 3 + 2] = 22;
		_screen.surface().setPalette(pal);
	}
}

void CombatView::picture(uint32_t id, int x, int y) {
	const Legend::PicImage *p = _pics.get(id);
	if (!p)
		return;
	_screen.drawPicture(*p, x + p->x, y + p->y);
}

void CombatView::rect(int x1, int y1, int x2, int y2, int color, bool fill) {
	for (int y = y1; y <= y2; y++)
		for (int x = x1; x <= x2; x++)
			if (x >= 0 && y >= 0 && x < Screen::kWidth && y < Screen::kHeight && (fill || x == x1 || x == x2 || y == y1 || y == y2))
				_screen.surface().put(x, y, (byte)color);
}

bool CombatView::readFile(const std::string &file, std::vector<byte> &data) {
	const std::string dirs = getenv("SHANNARA_ANIMDIRS") ? getenv("SHANNARA_ANIMDIRS") : "game_out/flics/FLICS;game_out/pics;game_out/q;game_out/vid";
	size_t at = 0;
	while (at <= dirs.size()) {
		const size_t semi = dirs.find(';', at);
		const std::string dir = dirs.substr(at, semi == std::string::npos ? std::string::npos : semi - at);
		if (FILE *f = fopen((dir + "/" + file).c_str(), "rb")) {
			data.clear();
			byte buf[65536];
			size_t got;
			while ((got = fread(buf, 1, sizeof buf, f)) > 0)
				data.insert(data.end(), buf, buf + got);
			fclose(f);
			return true;
		}
		if (semi == std::string::npos)
			break;
		at = semi + 1;
	}
	return false;
}

// the videos are named NNNN.FLC or NNNNaK.Q, in either case
static bool isFlicName(const std::string &file) {
	if (file.size() < 4)
		return false;
	std::string e = file.substr(file.size() - 4);
	for (size_t i = 0; i < e.size(); i++)
		e[i] = (char)toupper((unsigned char)e[i]);
	return e == ".FLC";
}

uint32_t CombatView::frameCount(const std::string &file) {
	std::vector<byte> data;
	const size_t offset = isFlicName(file) ? 6 : 10;
	if (!readFile(file, data) || data.size() < offset + 2)
		return 0;
	return (uint32_t)(data[offset] | (data[offset + 1] << 8));
}

void CombatView::video(const std::string &file, int frame, int x1, int y1, int x2, int y2) {
	Video &v = _videos[file];
	const bool isFlic = isFlicName(file);
	if ((!v.flic && !v.q) || frame < v.frame) {         // open (or start again: the decoders only step forwards)
		std::vector<byte> data;
		v = Video();
		if (!readFile(file, data))
			return;
		if (isFlic) {
			v.flic.reset(new Legend::FlicPlayer());
			if (!v.flic->load(data))
				v.flic.reset();
		} else {
			v.q.reset(new Legend::QVideo());
			if (!v.q->load(data))
				v.q.reset();
		}
	}
	for (; v.frame < frame; v.frame++) {
		if (v.flic && !v.flic->nextFrame())
			break;
		Legend::QFrame info;
		if (v.q && !v.q->nextFrame(info))
			break;
	}
	if ((!v.flic && !v.q) || !v.frame)
		return;
	const byte *pixels = v.flic ? v.flic->pixels() : &v.q->video()[0];
	const byte *palette = v.flic ? v.flic->palette() : v.q->palette();
	const int pitch = v.flic ? v.flic->width() : Legend::QBlockDecoder::kPitch;
	const int width = v.flic ? v.flic->width() : v.q->width(), height = v.flic ? v.flic->height() : v.q->height();
	byte pal[768];                                      // the videos bring their own colours 86..253
	memcpy(pal, _screen.surface().palette, 768);
	memcpy(pal + 86 * 3, palette + 86 * 3, 168 * 3);
	_screen.surface().setPalette(pal);
	for (int y = 0; y < y2 - y1 && y < height; y++)
		for (int x = 0; x < x2 - x1 && x < width; x++)
			if (x1 + x >= 0 && y1 + y >= 0 && x1 + x < Screen::kWidth && y1 + y < Screen::kHeight)
				_screen.surface().put(x1 + x, y1 + y, pixels[y * pitch + x]);
}

} // namespace Shannara
