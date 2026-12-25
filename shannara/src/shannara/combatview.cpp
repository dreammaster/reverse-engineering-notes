#include "shannara/combatview.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Shannara {

CombatView::CombatView(Screen &screen, PictureSource &pics, bool fightPalette) : _screen(screen), _pics(pics) {
	Common::Bytes font;
	_haveFont = _pics.file("SHAN110.FNT", font) && _font.load(font);
	// the fight uses the main screen's palette (SHAN000.PIC entry 36) with the interface's colour 254; what that palette leaves magenta (unused) is black
	if (const Legend::PicImage *back = fightPalette ? _pics.get(36) : NULL) {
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

static std::string s_animDirs = "game_out/flics/FLICS;game_out/pics;game_out/q;game_out/vid";

void CombatView::setAnimDirs(const std::string &dirs) {
	s_animDirs = dirs;
}

bool CombatView::readFile(const std::string &file, std::vector<byte> &data) {
	const std::string dirs = getenv("SHANNARA_ANIMDIRS") ? getenv("SHANNARA_ANIMDIRS") : s_animDirs;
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

std::vector<std::string> CombatView::wrap(const std::string &text, int width) const {
	std::vector<std::string> lines;
	std::string cur;
	for (size_t i = 0; i <= text.size(); i++) {
		const char ch = i < text.size() ? text[i] : '\n';
		if (ch != ' ' && ch != '\n' && ch != '\r' && ch != '\f') {
			cur += ch;
			continue;
		}
		const size_t space = cur.rfind(' ');
		if (space != std::string::npos && _font.textWidth(cur) > width) {
			lines.push_back(cur.substr(0, space));
			cur.erase(0, space + 1);
		}
		if (ch == ' ')
			cur += ch;
		else {
			if (!cur.empty())
				lines.push_back(cur);
			cur.clear();
		}
	}
	return lines;
}

// (show_help_page?: the box of a tutorial caption, at the place the recording gives; x 0 = centred)
void CombatView::drawCaption(int x, int y, int width, const std::string &text) {
	if (!_haveFont)
		return;
	const std::vector<std::string> lines = wrap(text, width - 24);
	const int line = _font.lineHeight(), height = 24 + (int)lines.size() * line;
	width = std::min(width, (int)Screen::kWidth);
	const int left = x > 0 ? std::min(x, Screen::kWidth - width) : (Screen::kWidth - width) / 2;
	y = std::max(0, std::min(y, Screen::kHeight - height - 1));
	rect(left, y, left + width - 1, y + height, _screen.style.min + 2, true);
	_screen.bevel(left, y, left + width - 1, y + height, Screen::kBevelRaised);
	for (size_t i = 0; i < lines.size(); i++)
		_font.drawText(_screen.surface(), left + 12, y + 12 + (int)i * line, lines[i], 255);
}

void CombatView::drawChoices(const std::string &title, const std::vector<std::string> &items) {
	_choices.clear();
	if (!_haveFont)
		return;
	const int width = 420, left = (Screen::kWidth - width) / 2, line = _font.lineHeight();
	const std::vector<std::string> lines = wrap(title, width - 24);
	const int height = 24 + (int)lines.size() * line + (int)items.size() * (line + 10);
	int y = (Screen::kHeight - height) / 2;
	rect(left, y, left + width, y + height, _screen.style.min + 2, true);       // a colour of the bevel ramp, so that the edges show
	_screen.bevel(left, y, left + width, y + height, Screen::kBevelRaised);
	y += 12;
	for (size_t i = 0; i < lines.size(); i++, y += line)
		_font.drawText(_screen.surface(), left + 12, y, lines[i], 255);
	for (size_t i = 0; i < items.size(); i++, y += line + 10) {
		Common::Rect r(left + 20, y + 4, left + width - 20, y + line + 10);
		_screen.bevel(r.left, r.top, r.right - 1, r.bottom - 1, Screen::kBevelRaised);
		_font.drawText(_screen.surface(), left + (width - _font.textWidth(items[i])) / 2, y + 7, items[i], 255);
		_choices.push_back(r);
	}
}

// (show_dialog?: a bevelled box at the left of the picture, white for what is new, colour 7 for what has been said)
void CombatView::drawTopics(const std::vector<std::string> &topics, const std::vector<bool> &said) {
	_choices.clear();
	if (!_haveFont)
		return;
	const int line = _font.lineHeight() + 2;
	int width = 100;
	for (size_t i = 0; i < topics.size(); i++)
		width = std::max(width, _font.textWidth(topics[i]) + 16);
	width = std::min(width, Screen::kWidth - 24);
	const int height = (int)topics.size() * line + 8, left = 10, top = std::max(8, 156 - height / 2);
	rect(left, top, left + width, top + height, _screen.style.min + 2, true);
	_screen.bevel(left, top, left + width, top + height, Screen::kBevelRaised);
	for (size_t i = 0; i < topics.size(); i++) {
		const int y = top + 4 + (int)i * line;
		_font.drawText(_screen.surface(), left + 8, y, topics[i], said[i] ? 7 : 255);
		_choices.push_back(Common::Rect(left + 2, y, left + width - 2, y + line));
	}
}

int CombatView::choiceAt(int x, int y) const {
	for (size_t i = 0; i < _choices.size(); i++)
		if (x >= _choices[i].left && x < _choices[i].right && y >= _choices[i].top && y < _choices[i].bottom)
			return (int)i + 1;
	return 0;
}

} // namespace Shannara
