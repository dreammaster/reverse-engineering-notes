#include <cstring>
#include "shannara/screen.h"

namespace Shannara {

Screen::Screen() : _s(kWidth, kHeight), _tail(0) {
}

void Screen::bevel(int x1, int y1, int x2, int y2, int flags) {
	// draw_bevel: in the 640x480 mode (grafx_mode 5) the edge is two pixels thick - a second pass one pixel outside the rectangle, or one pixel inside it for a raised bevel (flag 4)
	bevelPass(x1, y1, x2, y2, flags);
	int grow = (flags & kBevelRaised) ? -1 : 1;
	bevelPass(x1 - grow, y1 - grow, x2 + grow, y2 + grow, flags);
}

void Screen::bevelPass(int x1, int y1, int x2, int y2, int flags) {
	// the two remap tables of _draw_bevel: lighten[i] = min(i + up, max) for i in [min, max), darken[i] = max(i - down, min); every other index is unchanged
	byte lighten[256], darken[256];
	for (int i = 0; i < 256; i++)
		lighten[i] = darken[i] = (byte)i;
	for (int i = style.min; i < style.max; i++) {
		int up = i + style.up, down = i - style.down;
		lighten[i] = (byte)(up > style.max ? style.max : up);
		darken[i] = (byte)(down < style.min ? style.min : down);
	}
	const byte *topLeft = (flags & kBevelRaised) ? lighten : darken;
	const byte *bottomRight = (flags & kBevelRaised) ? darken : lighten;
	// the top row and the left edge use one table, the right edge and the bottom row the other
	for (int x = x1; x <= x2; x++)
		_s.put(x, y1, topLeft[_s.get(x, y1)]);
	for (int y = y1 + 1; y < y2; y++) {
		_s.put(x1, y, topLeft[_s.get(x1, y)]);
		_s.put(x2, y, bottomRight[_s.get(x2, y)]);
	}
	for (int x = x1; x <= x2; x++)
		_s.put(x, y2, bottomRight[_s.get(x, y2)]);
}

// The interface keeps colour 254 (the pictures' transparent index, also used for highlights) at this dark blue whatever palette a picture brings (seen in the original's
// DAC after the first room is shown).
static void keepInterfaceColors(byte *palette) {
	palette[254 * 3 + 0] = 7;
	palette[254 * 3 + 1] = 7;
	palette[254 * 3 + 2] = 22;
}

void Screen::drawMainFrame(const Legend::PicImage &backdrop) {
	_s.blit(0, 0, &backdrop.pixels[0], backdrop.width, backdrop.height);
	_s.setPalette(backdrop.palette);
	keepInterfaceColors(_s.palette);
	Common::Rect t = textWindow(), p = pictureWindow();
	bevel(t.left - 1, t.top - 1, t.right, t.bottom, kBevelShade);
	_s.fillRect(Common::Rect(t.left, t.top, (int16)(t.right), (int16)(t.bottom)), 0);
	bevel(p.left - 1, p.top - 1, p.right, p.bottom, kBevelShade);
}

bool InterfaceArt::load(const Common::Bytes &data) {
	Legend::PicFile pf;
	if (!pf.load(data, false))
		return false;
	struct Slot { size_t entry; Legend::PicImage *image; } slots[] = {
		{kBackdrop, &backdrop}, {kCompass, &compass}, {kUndoButton, &undoButton}, {kUndoIcon, &undoIcon}, {kUndoLabel, &undoLabel}, {kInventoryPanel, &inventory},
		{kSidePanel, &side}, {kBagIdle, &bagIdle}, {kBag, &bag}};
	for (size_t i = 0; i < sizeof(slots) / sizeof(slots[0]); i++)
		if (!pf.decode(slots[i].entry, *slots[i].image))
			return false;
	for (int i = 0; i < kPortraits; i++)
		if (!pf.decode(kPortraitFirst + i, portraits[i]))
			return false;
	for (int a = 0; a < 8; a++)
		if (!pf.decode(kCompassArrows + a, arrows[a]))
			return false;
	return true;
}

void Screen::drawInterface(const InterfaceArt &art, unsigned exits, const std::vector<int> &party, int lit) {
	// positions found in the original's build of the screen (popup_window_event?, sub_10D4C, sub_10DAC): each picture's own frame offset is its place inside its panel
	drawPicture(art.inventory, 10, 366);
	drawPicture(art.side, 540, 366);
	drawPicture(art.compass, 539, 250);
	drawPicture(art.undoButton, 550, 8);
	drawPicture(art.undoIcon, 555, 13);
	drawPicture(art.undoLabel, 588, 8);
	drawPicture(art.portraits[0], 18, 368);
	// the message window's tail: its black reaches over the top rows of the inventory panel at the left (the portrait's first row is hidden by it)
	if (_fullRow)
		_s.fillRect(Common::Rect(10, 366, 539, 367), 0);
	if (_tail > 0) {
		_s.fillRect(Common::Rect(12, 366, _tail, 367), 0);     // (the first row ends one pixel before the other two)
		_s.fillRect(Common::Rect(12, 367, _tail, 369), 0);
	}
	for (int a = 0; a < 8; a++)
		if (exits & (1u << a))
			drawPicture(art.arrows[a], 539 + art.arrows[a].x, 250 + art.arrows[a].y);
	drawPicture(lit == 0 ? art.bag : art.bagIdle, 52, 403);       // (the lit bag: the member whose belongings are listed)
	for (size_t i = 0; i < party.size() && i + 1 < (size_t)InterfaceArt::kPortraits; i++) {
		const int n = party[i] - InterfaceArt::kPortraitFirst;
		if (n < 0 || n >= InterfaceArt::kPortraits)
			continue;
		const Common::Rect r = portraitSlot((int)i + 1);
		drawPicture(art.portraits[n], r.left, r.top);
		drawPicture(lit == (int)i + 1 ? art.bag : art.bagIdle, r.left + 34, r.top + 35);
	}
}

void Screen::showMessage(const Legend::Font &font, const std::string &text) {
	_s.fillRect(Common::Rect(10, 306, 539, 366), 0);          // (row 366 belongs to the inventory panel)
	// the window table of the original gives the rectangle (10,306)-(538,369), set_window_margins the pen's start; the text is transparent (colour 13 on the black the window was cleared to)
	_message.setup(10, 306, 538, 369, &font, 13, -1);
	_message.setMargins(2, 3);
	std::string t = text;
	while (!t.empty() && (t[t.size() - 1] == 0 || t[t.size() - 1] == 11))
		t.erase(t.size() - 1);                    // a message ends with \v or NUL
	_message.print(_s, t);
	_lines = (_message.penY() - 306) / 20 + (_message.atLineStart() ? 0 : 1);
	// the last line of a message that fills the window leaves its black cell over the inventory panel's top rows (as far as the text went); a shorter message leaves it as it was
	if (_message.penY() >= 346)
		_tail = _message.penX();
}

void Screen::showVerbs(const Legend::Font &font, const std::vector<std::string> &verbs) {
	for (size_t i = 0; i < verbs.size(); i++) {
		int y = 70 + 22 * (int)i;
		font.drawText(_s, 546, y + 1, verbs[i], 0);
		font.drawText(_s, 545, y, verbs[i], 15);
	}
}

void Screen::showHoverName(const Legend::Font &font, const std::string &text) {
	font.drawTextOutlined(_s, (546 - font.textWidthOutlined(text)) / 2, 279, text, 13, 0);
}

void Screen::showCommandLine(const Legend::Font &font, const std::string &text) {
	font.drawTextOutlined(_s, 273 - font.textWidthOutlined(text) / 2, 279, text, 13, 0);
}

void Screen::showDialogLine(const InterfaceArt &art, const Legend::PicImage &portrait, const Legend::Font &font, const std::string &text) {
	_s.blit(0, 0, &art.backdrop.pixels[0], art.backdrop.width, art.backdrop.height);
	_s.setPalette(art.backdrop.palette);
	keepInterfaceColors(_s.palette);
	memcpy(_s.palette + 86 * 3, portrait.palette + 86 * 3, (254 - 86 + 1) * 3);       // the portrait brings its colours (as in the original's palette)
	drawPicture(portrait, 8 + portrait.x, 8 + portrait.y);
	bevel(7, 7, 258, 258, kBevelShade);
	const int left = 266, right = 631;
	Legend::TextWindow w;
	w.setup(left, 0, right, 479, &font, 255, -1);
	w.setMargins(2, 3);
	// the number of lines and the widest line decide the box: lay the text out on a scratch surface first
	Legend::Surface scratch(640, 480);
	scratch.clear(0);
	w.print(scratch, text);
	int lines = (w.penY() - 0) / font.lineHeight() + (w.atLineStart() ? 0 : 1);
	if (lines < 1)
		lines = 1;
	int widest = 0;
	for (int y = 0; y < 480; y++)
		for (int x = 639; x >= left; x--)
			if (scratch.get(x, y)) {
				widest = std::max(widest, x - left + 1);
				break;
			}
	if (getenv("SHANNARA_TRACE_DIALOG")) fprintf(stderr, "dialog box: lines %d widest %d textWidth %d\n", lines, widest, font.textWidth(text));
	int h = lines * 20 + 4, top = 134 - h / 2;
	int boxRight = std::min(right, left + font.textWidth(text) + 13);          // a line that does not fit makes the box as wide as the screen allows
	_s.fillRect(Common::Rect(left, top, boxRight + 1, top + h), 0);
	bevel(left - 1, top - 1, boxRight + 1, top + h, kBevelShade);
	Legend::TextWindow t;
	t.setup(left, top, right, top + h, &font, 255, -1);
	t.setMargins(2, 3);
	t.print(_s, text);
}

void Screen::drawHeldItem(const Legend::PicImage &icon) {
	drawPicture(icon, 565, 396);
}

void Screen::drawInventory(const Legend::PicImage &emptySlot, const std::vector<const Legend::PicImage *> &icons, int selected) {
	for (size_t i = 0; i < 10; i++) {
		int x = 190 + 63 * (int)(i % 5), y = 370 + 52 * (int)(i / 5);
		drawPicture(i < icons.size() && icons[i] ? *icons[i] : emptySlot, x, y);
		if ((int)i == selected)          // the selected icon's background colour (254) turns to 19
			for (int yy = y; yy < y + 48; yy++)
				for (int xx = x; xx < x + 48; xx++)
					if (_s.get(xx, yy) == 254)
						_s.put(xx, yy, 19);
	}
}

void Screen::drawJournalBook(const JournalArt &art) {
	_s.setPalette(art.book.palette);
	_s.palette[254 * 3 + 0] = 48;
	_s.palette[254 * 3 + 1] = 9;
	_s.palette[254 * 3 + 2] = 0;
	_s.blit(0, 0, &art.book.pixels[0], art.book.width, art.book.height, -1);
	for (int i = 0; i < 5 && !art.bare; i++)
		drawPicture(art.tabs[i], art.tabs[i].x, art.tabs[i].y);
}

void Screen::playJournalTurn(const Common::Bytes *animation) {
	Legend::FlicPlayer flic;
	if (animation && flic.load(*animation) && flic.width() == 640 && flic.height() == 480) {
		const std::vector<byte> page(_s.pixels(), _s.pixels() + 640 * 480);
		while (flic.nextFrame())
			for (int i = 0; i < 640 * 480; i++) {
				byte v = flic.pixels()[i];
				if (v != 162)
					_s.pixels()[i] = v == 163 ? page[(size_t)i] : v;
			}
	}
}

void Screen::showJournal(const JournalArt &art, const Legend::Font &font, const std::string &title, const std::string &heading, const std::string &pageNumber, const Common::Bytes *opening) {
	drawJournalBook(art);
	font.drawText(_s, 177, 43, title, 0);
	font.drawText(_s, 177, 86, heading, 254);
	font.drawText(_s, 314, 413, pageNumber, 254);
	playJournalTurn(opening);
}

void Screen::showJournalEntries(const JournalArt &art, const Legend::Font &font, const std::string &heading, const std::vector<std::string> &paragraphs, const std::string &pageNumber, const Common::Bytes *opening, int firstLineY) {
	drawJournalBook(art);
	int y = 43;
	if (!heading.empty()) {
		font.drawText(_s, 184, 43, heading, 254);
		y = 73;
	}
	if (firstLineY >= 0)
		y = firstLineY;
	for (size_t p = 0; p < paragraphs.size(); p++) {
		const std::string &t = paragraphs[p];
		size_t pos = 0;
		bool first = true;
		while (pos < t.size()) {
			int x = first ? 177 : 179;
			// Greedy word wrap: as many words as fit before x = 453 (a word's trailing space does not count).
			size_t end = pos, lastFit = pos;
			while (end < t.size()) {
				size_t sp = t.find(' ', end);
				size_t wordEnd = sp == std::string::npos ? t.size() : sp;
				if (x + font.textWidth(t.substr(pos, wordEnd - pos)) > 451 && lastFit > pos)
					break;
				lastFit = wordEnd;
				end = sp == std::string::npos ? t.size() : sp + 1;
			}
			font.drawText(_s, x, y, t.substr(pos, lastFit - pos), 0);
			pos = end;
			y += 13;
			first = false;
		}
		y += 4;
	}
	font.drawText(_s, 314, 413, pageNumber, 0);
	playJournalTurn(opening);
}

void Screen::showJournalPage(const JournalArt &art, const Legend::Font &font, const std::vector<JournalText> &entries, int pageNumber, const Common::Bytes *opening) {
	drawJournalBook(art);
	bool lastRed = false;
	for (size_t e = 0; e < entries.size(); e++) {
		const std::string &t = entries[e].text;
		const byte color = entries[e].red ? 254 : 0;
		lastRed = entries[e].red;
		int y = 43 + entries[e].y;
		if (entries[e].pic)
			drawPicture(*entries[e].pic, entries[e].picX, entries[e].picY);
		size_t pos = 0;
		bool first = true;
		while (pos < t.size()) {
			size_t nl = t.find('\n', pos);
			const std::string para = t.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
			size_t at = 0;
			int x = 177;
			if (!para.empty() && para[0] == 0x0C)
				at = 1, x += 7;
			while (at < para.size()) {
				const int lineX = first ? x : 179;
				size_t end = at, lastFit = at;
				while (end < para.size()) {
					size_t sp = para.find(' ', end);
					size_t wordEnd = sp == std::string::npos ? para.size() : sp;
					if (lineX + font.textWidth(para.substr(at, wordEnd - at)) > 451 && lastFit > at)
						break;
					lastFit = wordEnd;
					end = sp == std::string::npos ? para.size() : sp + 1;
				}
				font.drawText(_s, lineX, y, para.substr(at, lastFit - at), color);
				at = end;
				y += 13;
				first = false;
			}
			if (nl == std::string::npos)
				break;
			if (para.empty())
				y += 13;
			pos = nl + 1;
		}
	}
	char num[16];
	snprintf(num, sizeof num, "%d", pageNumber);
	font.drawText(_s, 314, 413, num, lastRed ? 254 : 0);
	playJournalTurn(opening);
}

void Screen::drawJournalFind(const Legend::PicImage &box) {
	drawPicture(box, box.x, box.y);
	for (int y = 124; y < 137; y++)
		_s.put(150, y, 251);
}

void Screen::drawJournalEntry(const Legend::PicImage &box, const Legend::Font &font, int x, int y, int width, const std::string &text, const std::string &below) {
	drawPicture(box, box.x, box.y);
	size_t at = 0;
	int line = y;
	std::string part;
	while (true) {
		size_t end = at, last = at;
		while (end < text.size() && font.textWidth(text.substr(at, end + 1 - at)) <= width) {
			if (text[end] == ' ')
				last = end + 1;
			end++;
		}
		if (end < text.size() && last > at)
			end = last;
		part = text.substr(at, end - at);
		font.drawText(_s, x, line, part, 0);
		at = end;
		if (at >= text.size())
			break;
		line += 13;
	}
	const int caret = x + font.textWidth(part);
	for (int yy = line; yy < line + 13; yy++)
		_s.put(caret, yy, 251);
	if (!below.empty())
		font.drawText(_s, x + 1, y + 48, below, 254);
}

void Screen::drawAnimationFrame(const Legend::PicImage &frame) {
	if (frame.hasPalette) {
		_s.setPalette(frame.palette);
		keepInterfaceColors(_s.palette);
	}
	const Common::Rect pw = pictureWindow();
	for (int y = 0; y < frame.height; y++)
		for (int x = 0; x < frame.width; x++) {
			const int sx = pw.left + frame.x + x, sy = pw.top + frame.y + y;
			if (sx < pw.left || sy < pw.top || sx >= pw.right || sy >= pw.bottom)
				continue;
			const byte c = frame.pixels[(size_t)y * frame.width + x];
			_s.put(sx, sy, (frame.flags & 0x40) ? (byte)(_s.get(sx, sy) ^ c) : c);
		}
}

void Screen::showFullPicture(const Legend::PicImage &pic) {
	if (pic.hasPalette) {
		_s.setPalette(pic.palette);
		keepInterfaceColors(_s.palette);
	}
	drawPicture(pic, 0, 0);
}

void Screen::drawPicture(const Legend::PicImage &pic, int x, int y) {
	if (pic.pixels.empty())              // an entry with no picture
		return;
	if (pic.flags & 0x40) {
		for (int row = 0; row < pic.height; row++)
			for (int col = 0; col < pic.width; col++)
				_s.put(x + col, y + row, (byte)(_s.get(x + col, y + row) ^ pic.pixels[(size_t)row * pic.width + col]));
	} else {
		_s.blit(x, y, &pic.pixels[0], pic.width, pic.height, (pic.flags & 0x20) ? 254 : -1);
	}
}

void Screen::showMapPart(const Legend::PicImage &map, int sx, int sy) {
	if (map.hasPalette) {
		_s.setPalette(map.palette);
		keepInterfaceColors(_s.palette);
	}
	const Common::Rect p = pictureWindow();
	for (int y = p.top; y < p.bottom; y++)
		for (int x = p.left; x < p.right; x++) {
			const int mx = x - p.left + sx, my = y - p.top + sy;
			if (mx >= 0 && my >= 0 && mx < map.width && my < map.height)
				_s.put(x, y, map.pixels[(size_t)my * map.width + mx]);
		}
}

void Screen::drawSprite(const Legend::PicImage &pic, int x, int y, const Common::Rect &clip) {
	if (pic.pixels.empty())
		return;
	const int clear = (pic.flags & 0x20) ? 254 : -1;
	for (int row = 0; row < pic.height; row++)
		for (int col = 0; col < pic.width; col++) {
			const int px = x + col, py = y + row;
			const byte c = pic.pixels[(size_t)row * pic.width + col];
			if (c != clear && px >= clip.left && px < clip.right && py >= clip.top && py < clip.bottom)
				_s.put(px, py, c);
		}
}

void Screen::showRoomPicture(const Legend::PicImage &room) {
	if (room.hasPalette) {
		_s.setPalette(room.palette);
		keepInterfaceColors(_s.palette);
	}
	Common::Rect p = pictureWindow();                 // (a panorama is wider than the window: its left part shows)
	const int w = std::min((int)room.width, p.right - p.left), h = std::min((int)room.height, p.bottom - p.top);
	for (int y = 0; y < h; y++)
		_s.blit(p.left, p.top + y, &room.pixels[(size_t)y * room.width], w, 1);
}

} // namespace Shannara
