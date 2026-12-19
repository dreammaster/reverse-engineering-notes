#include "xanth/display.h"

#include <cstdio>
#include <cstdlib>

#include "legend/audiofiles.h"
#include "legend/draw.h"
#include <algorithm>

#include "xanth/logic/logic.h"

namespace Xanth {

using namespace Legend;

static const int kTextBottom = 151, kSavedTop = 149, kSavedBottom = 196;

Display::Display(const Common::GameFiles &files) : _now(0), _files(files), _game(NULL), _screen(320, 200), _volume(10), _picNum(-1), _compass(0), _frameDrawn(false), _mouseX(160), _mouseY(100), _paging(false), _expanded(false), _input(NULL), _convPicW(0), _convPicH(0), _convBubbleRight(0), _convMenuBottom(0), _selectedVerb(-1), _inventoryCount(0), _inventoryScroll(0), _selectedObj(0), _rgnFile(-1) {
	memset(_drawn, 0, sizeof(_drawn));
	memset(_flSaved, 0, sizeof(_flSaved));
	memset(_flPal, 0, sizeof(_flPal));
	memset(_flShown, 0, sizeof(_flShown));
	_flActive = false;
	_flFadeIn = 0;
	_flFadeOut = -1;
	_flNext = 0;
	_flEvent.type = InputEvent::Timeout;
	_flText.on = false;
}

bool Display::init() {
	return _ms.load(_files);
}

void Display::redrawAll() {
	_ms.drawFrame(_screen, mapMode());
	_extraVerbs.clear();
	_ms.drawVerbs(_screen, _verbs);
	_expanded = false;
	_turnText.clear();
	_selectedVerb = -1;
	_text.setup(51, 128, 314, kTextBottom, &_ms.font10(), 15, 23);
	_text.setMoreHandler([this]() { return waitMore(); });
	_paging = false;
	_compass = 0;
	_frameDrawn = true;
	_convBubbleRight = _convMenuBottom = 0;               // (what a conversation had drawn is gone: it is not cleared away from the game's screen later)
	updateCompass();
}

void Display::loadFramePalette() {
	byte pal[768];
	_ms.framePalette(pal);
	_screen.setPalette(pal);
}

void Display::setSelectedObject(int obj) {
	if (obj == _selectedObj)
		return;
	_selectedObj = obj;
	if (_frameDrawn && !_expanded && _game)
		drawInventory();
}

void Display::expandText(int edge) {
	if (_expanded)
		collapseText();
	_below.clear();
	for (int y = kSavedTop; y <= kSavedBottom; y++)
		for (int x = 50; x <= 316; x++)
			_below.push_back(_screen.get(x, y));
	_expanded = true;
	_text.setBottom(edge);
	_ms.restoreMarble(_screen, 50, edge, 316, kSavedBottom);              // the inventory below the grown window is gone until the next command
	fillArea(_screen, 51, 129, 314, edge - 1, 23);
	for (int x = 50; x <= 315; x++)                                       // the bottom edge of the grown window is lit like the one of a bevel
		lightenPixel(_screen, x, edge);
	// three pixels of the old frames that the original's window popup darkens / lights further (as seen in the oracle's screen)
	for (int i = 0; i < 3; i++) {
		darkenPixel(_screen, 50, 149);
		darkenPixel(_screen, 50, 150);
	}
	lightenPixel(_screen, 315, 150);
}

void Display::drawSlot(int picNum, int x, int y, bool selected) {
	PicImage img;
	if (!MainScreen::loadPicture(_files, picNum ? picNum : 0x100, img))
		return;
	if (selected)
		for (size_t i = 0; i < img.pixels.size(); i++)
			if (img.pixels[i] == 254)                         // (the background of the picture, the grey of the cell: yellow, the colour of the chosen verb)
				img.pixels[i] = 16;
	drawPicture(_screen, x + img.x, y + img.y, &img.pixels[0], img.width, img.height, (img.flags & 0x40) != 0);
}

void Display::drawInventory() {
	struct Entry {
		int pic, obj;
	};
	// the people with you (sub_1DD59): a portrait each
	std::vector<Entry> companions;
	switch (_game->state.v.companion_obj) {
	case 5:
		companions.push_back({0x181, 5});
		if (_game->state.v.flag_85318_cart)
			companions.push_back({0x186, 9});
		break;
	case 6:
		companions.push_back({0x182, 6});
		companions.push_back({0x183, 7});
		break;
	case 10:
		companions.push_back({0x184, 10});
		break;
	case 11:
		companions.push_back({0x185, 11});
		break;
	default:
		break;
	}
	// what you carry (sub_1DDDA): everything inside the player, with its picture number
	std::vector<Entry> items;
	_game->walkContents(_game->rt.player_obj, true, [&](int obj) {
		if (obj != _game->rt.player_obj && items.size() < 48) {
			int pic = _game->object_get_prop_a(obj);
			Entry e = {pic ? pic : 0x100, obj};
			items.push_back(e);
		}
		return false;
	});
	if (items.size() <= 14)
		_inventoryScroll = 0;
	_inventoryCount = (int)items.size();
	_cells.clear();
	// sub_25C55: cells 28 x 22 pixels in a window, left to right and top to bottom
	int x = 55, y = 152, n = 0;
	for (;;) {
		drawSlot(n < (int)companions.size() ? companions[n].pic : 0, x, y, n < (int)companions.size() && companions[n].obj == _selectedObj);
		if (n < (int)companions.size()) {
			Cell c = {x, y, companions[n].obj};
			_cells.push_back(c);
		}
		n++;
		x += 28;
		if (x > 82) {
			x = 55;
			y += 22;
			if (y > 195)
				break;
		}
	}
	x = 92, y = 152, n = _inventoryScroll;
	for (;;) {
		drawSlot(n < (int)items.size() ? items[n].pic : 0, x, y, n < (int)items.size() && items[n].obj == _selectedObj);
		if (n < (int)items.size()) {
			Cell c = {x, y, items[n].obj};
			_cells.push_back(c);
		}
		n++;
		x += 28;
		if (x > 287) {
			x = 92;
			y += 22;
			if (y > 195)
				break;
		}
	}
	PicImage arrows;
	if (MainScreen::loadPicture(_files, items.size() > 14 ? 0x103 : 0x104, arrows))
		drawPicture(_screen, 293 + arrows.x, 152 + arrows.y, &arrows.pixels[0], arrows.width, arrows.height, false);
}

bool Display::waitMore() {
	if (!_input)
		return true;
	for (;;) {
		InputEvent e = _input->wait();
		if (e.type == InputEvent::Quit)
			return false;
		if (e.type == InputEvent::Move || e.type == InputEvent::Click) {
			setMouse(e.x, e.y);
			setHoverName("");
		}
		if (e.type == InputEvent::Click || e.type == InputEvent::Key)
			return true;
	}
}

void Display::collapseText() {
	_paging = false;
	_text.clearPause();
	if (!_expanded)
		return;
	size_t k = 0;
	for (int y = kSavedTop; y <= kSavedBottom; y++)
		for (int x = 50; x <= 316; x++)
			_screen.put(x, y, _below[k++]);
	_expanded = false;
	_text.setBottom(kTextBottom);
}

bool Display::closeGrownText(int x, int y) {
	if (!_expanded || x < 50 || y < 129)
		return false;
	collapseText();
	fillArea(_screen, 51, 129, 314, 148, 23);
	_text.home();
	_turnText.clear();
	return true;
}

void Display::beginCommand() {
	if (!_frameDrawn)
		return;
	_textFlushed = false;
	collapseText();
	fillArea(_screen, 51, 129, 314, 148, 23);
	_text.home();
	_turnText.clear();
}

void Display::pressButton(int button) {
	static const int kLeft[4] = {4, 25, 4, 25}, kBottom[4] = {181, 181, 195, 195};
	_screen.put(kLeft[button], kBottom[button], 4);
}

void Display::setExtraVerbs(const std::vector<std::string> &verbs) {
	_extraVerbs = verbs;
	_ms.restoreMarble(_screen, 0, 80, 49, 127);
	_selectedVerb = -1;
	for (size_t i = 0; i < _extraVerbs.size(); i++)
		_ms.drawVerbLine(_screen, _extraVerbs[i], 84 + 10 * (int)i, false);
}

void Display::selectVerb(int index) {
	// the usual list (0..) and the extra one (100..): the chosen one is yellow, the rest white
	_selectedVerb = index;
	_ms.drawVerbs(_screen, _verbs, index);
	for (size_t i = 0; i < _extraVerbs.size(); i++)
		_ms.drawVerbLine(_screen, _extraVerbs[i], 84 + 10 * (int)i, index == 100 + (int)i);
}

int Display::verbAt(int x, int y) const {
	if (x < 2 || x > 49 || y < 4)
		return -1;
	int row = (y - 4) / 10;
	if (row < (int)_verbs.size())
		return row;
	if (row >= 8 && row - 8 < (int)_extraVerbs.size())
		return 100 + row - 8;
	return -1;
}

// the small arrow cursor of the original (SMALL_ARROW_CURSOR): the usual DOS mouse masks, 16 words that are ANDed with the screen and 16 that are then XORed
static const uint16 kSmallArrow[32] = {
	0x3FFF, 0x1FFF, 0x0FFF, 0x07FF, 0x03FF, 0x01FF, 0x00FF, 0x00FF, 0x01FF, 0xE1FF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
	0x0000, 0x4000, 0x6000, 0x7000, 0x7800, 0x7C00, 0x7E00, 0x5800, 0x0C00, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000};

// TICK_CURSOR and HOURGLASS_CURSOR: the same kind of masks (the tick is shown while the game waits for a click, the hourglass while it works or waits for time)
static const uint16 kTickCursor[32] = {
	0xFF3F, 0xFE1F, 0xFC3F, 0x987F, 0x00FF, 0x81FF, 0xC3FF, 0xE7FF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
	0x0000, 0x00C0, 0x0180, 0x0300, 0x6600, 0x3C00, 0x1800, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000};
static const uint16 kHourglassCursor[32] = {
	0x003F, 0x003F, 0x807F, 0xC0FF, 0xE1FF, 0xE1FF, 0xC0FF, 0x807F, 0x003F, 0x003F, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
	0x0000, 0x7F80, 0x3F00, 0x1E00, 0x0C00, 0x0C00, 0x1E00, 0x3F00, 0x7F80, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000};

void Display::setHoverName(const std::string &name) {
	_hover = name;
	// the line is 264 pixels wide at most (the width of the text in font 1 and two more): the last word goes, the space before it becomes "..." (the original's "put the firecracker in the wall of...")
	while (_hover != "..." && !_hover.empty() && _ms.font1().textWidthOutlined(_hover) + 2 >= 0x108) {
		size_t at = _hover.rfind(' ');
		_hover = (at == std::string::npos ? std::string() : _hover.substr(0, at)) + "...";
	}
}

void Display::render(Surface &out) const {
	out = _screen;
	if (!_hover.empty() && _frameDrawn && !_convPicH) {         // (no name under the pointer while a conversation is shown)
		// the name of the object under the pointer: outline font 1, centred in the picture window, just above its bottom edge
		int w = _ms.font1().textWidthOutlined(_hover);
		_ms.font1().drawTextOutlined(out, 181 - w / 2, 114, _hover, 15, 0);   // (centre found from the oracle: 151 for "computer")
	}
	if (_noPointer || _flActive)
		return;
	const uint16 *mask = _cursor == Tick ? kTickCursor : _cursor == Hourglass ? kHourglassCursor : kSmallArrow;
	for (int row = 0; row < 16; row++) {
		for (int col = 0; col < 16; col++) {
			unsigned bit = 0x8000u >> col;
			byte old = out.get(_mouseX + col, _mouseY + row);
			byte v = (byte)((old & ((mask[row] & bit) ? 0xFF : 0)) ^ ((mask[16 + row] & bit) ? 0xFF : 0));
			if (_mouseX + col >= 0 && _mouseY + row >= 0)
				out.put(_mouseX + col, _mouseY + row, v);
		}
	}
}

// ------------------------------------------------------------------------------------------------------------------------------ conversations
// The scene of Conversation_Show: the picture in a frame at the top left on the marble, the replies in a window below it, the speech to its right.
void Display::conversationBegin(int picNum) {
	setCursor(Arrow);
	PicImage img;
	_hover.clear();                                      // (the name under the pointer was part of the screen that the conversation covers: it is not there again when the game comes back)
	_ms.restoreMarble(_screen, 0, 0, 319, 199);
	_frameDrawn = true;
	if (!MainScreen::loadPicture(_files, picNum, img))
		return;
	// Conversation_Show: a picture that is in the table of bounds (the original's CompendiumBounds, six records at segment 0x32F5) is a room picture of which only a piece is the icon of the
	// conversation, the rectangle {left, top, right, bottom} of the picture
	static const struct {
		int pic, left, top, right, bottom;
	} kBounds[] = {{0x9AC, 129, 13, 214, 116}, {0x11B1, 75, 9, 164, 101}, {0x400, 72, 0, 152, 67}, {0x600, 92, 0, 164, 88}, {0x64E, 59, 0, 125, 83}, {0xE19, 103, 0, 189, 98}};
	for (size_t i = 0; i < sizeof(kBounds) / sizeof(kBounds[0]); i++) {
		if (kBounds[i].pic != picNum)
			continue;
		int w = kBounds[i].right - kBounds[i].left + 1, h = kBounds[i].bottom - kBounds[i].top + 1;
		std::vector<byte> piece((size_t)w * h, 0);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				int sx = kBounds[i].left + x, sy = kBounds[i].top + y;
				if (sx >= 0 && sy >= 0 && sx < img.width && sy < img.height)
					piece[(size_t)y * w + x] = img.pixels[(size_t)sy * img.width + sx];
			}
		img.pixels = piece;
		img.width = w;
		img.height = h;
		img.x = img.y = 0;
		break;
	}
	byte pal[768];
	memcpy(pal, img.hasPalette ? img.palette : _screen.palette, 768);
	_ms.restoreSubPalettes(pal);
	_screen.setPalette(pal);
	_convPicW = img.width;
	_convPicH = img.height;
	_convBubbleRight = 0;
	_convMenuBottom = 0;
	bevelFrame(_screen, 3, 3, img.width + 4, img.height + 4);
	drawPicture(_screen, 4 + img.x, 4 + img.y, &img.pixels[0], img.width, img.height, false);
	_picNum = -1;
}

void Display::clearConversationBubble() {
	// a new line of speech: the speech to the right of the picture and everything below it go back to the marble
	if (_convBubbleRight)
		_ms.restoreMarble(_screen, _convPicW + 6, 4, 319, _convPicH + 6);
	if (_convMenuBottom)
		_ms.restoreMarble(_screen, 0, _convPicH + 6, 319, 199);
	_convBubbleRight = _convMenuBottom = 0;
}

void Display::conversationLine(const std::string &text, bool wait, int voiceTrack) {
	note(text);
	clearConversationBubble();
	const bool voiced = voiceTrack != 0xFFFF && hasVoice(voiceTrack);
	const bool showText = !voiced || _game->state.v.show_text_with_voice != 0;     // (a voiced line shows its text unless the Text switch is off)
	const Font &font = _ms.font10();
	int x1 = _convPicW + 8, x2 = 315;
	int w = font.textWidth(text) + font.advance('M');
	if (w > 307 - _convPicW)
		w = 307 - _convPicW;
	Surface nothing(1, 1);
	TextWindow probe;
	probe.setup(x1, 0, x1 + w, 4000, &font, 15, 23);
	probe.print(nothing, text);
	int textHeight = probe.penY() + font.lineHeight();     // the pen's line and the room the window needs under it: a window scrolls at a line break when less than that is left (newLine)
	int y1 = (_convPicH - textHeight) / 2 + 4;
	if (y1 < 4)
		y1 = 4;
	int y2 = y1 + textHeight;
	if (showText) {
		bevelFrame(_screen, x1 - 1, y1 - 1, x1 + w + 1, y2 + 1);
		fillArea(_screen, x1, y1, x1 + w, y2, 23);
		TextWindow bubble;
		bubble.setup(x1, y1, x1 + w, y2, &font, 15, -1);
		bubble.print(_screen, text);
		_convBubbleRight = x1 + w + 2;
	}
	(void)x2;
	if (voiced && _game->state.v.voice_on)
		playVoiceAndWait(voiceTrack);
	if (wait && _input) {
		setCursor(Tick);                               // (a line that waits for the player: Conversation_Show sets the tick, then the arrow for what comes next)
		for (;;) {
			InputEvent e = _input->wait();
			if (e.type == InputEvent::Click || e.type == InputEvent::Key || e.type == InputEvent::Quit)
				break;
		}
	}
	setCursor(Arrow);
}

int Display::conversationMenu(const std::vector<std::string> &options, int initial) {
	if (_convMenuBottom) {                      // (the speech to the right stays while the player chooses)
		_ms.restoreMarble(_screen, 0, _convPicH + 6, 319, 199);
		_convMenuBottom = 0;
	}
	setCursor(Arrow);
	const Font &font = _ms.font10();
	int y1 = _convPicH + 7;
	int maxW = 0;
	for (size_t i = 0; i < options.size(); i++) {
		int w = font.textWidth(options[i]) + font.advance('M');
		if (w > maxW)
			maxW = w;
	}
	if (maxW > 311)
		maxW = 311;
	// the height of every option: the lines it wraps to
	std::vector<int> top(options.size() + 1, 0);
	int h = font.yCenter();
	for (size_t i = 0; i < options.size(); i++) {
		Surface nothing(1, 1);
		TextWindow probe;
		probe.setup(4, 0, 4 + maxW, 4000, &font, 15, -1);
		probe.print(nothing, options[i]);
		top[i] = h;
		h += ((probe.penOffsetY() - font.yCenter()) / font.lineHeight() + 1) * font.lineHeight();      // (every line of the option takes a line)
	}
	top[options.size()] = h;
	int y2 = y1 + h + font.yCenter();
	if (y2 > 199)
		y2 = 199;
	bevelFrame(_screen, 3, y1 - 1, 4 + maxW + 1, y2 + 1);
	fillArea(_screen, 4, y1, 4 + maxW, y2, 23);
	_convMenuBottom = y2 + 2;
	int sel = initial < 0 || initial >= (int)options.size() ? 0 : initial;
	auto draw = [&](int i, int color) {
		TextWindow line;
		line.setup(4, y1 + top[i] - font.yCenter(), 4 + maxW, y2, &font, color, -1);
		line.print(_screen, options[i]);
	};
	for (size_t i = 0; i < options.size(); i++)
		draw((int)i, (int)i == sel ? 16 : 15);
	if (_trace && _trace->menu) {
		int c = _trace->menu(options, sel);
		if (c >= 0 && c < (int)options.size()) {
			note("> " + options[c]);
			return c;
		}
	}
	if (!_input)
		return sel;
	for (;;) {
		InputEvent e = _input->wait();
		if (e.type == InputEvent::Quit)
			return sel;
		int hit = -1;
		if (e.type == InputEvent::Move || e.type == InputEvent::Click) {
			if (e.x >= 4 && e.x <= 4 + maxW) {
				for (size_t i = 0; i < options.size(); i++)
					if (e.y >= y1 + top[i] - font.yCenter() / 2 && e.y < y1 + top[i + 1] - font.yCenter() / 2 + (i + 1 == options.size() ? 99 : 0))
						hit = (int)i;
			}
		}
		if (e.type == InputEvent::Key) {
			int old = sel;
			if (e.key == 0x148 && sel > 0)
				sel--;
			else if (e.key == 0x150 && sel + 1 < (int)options.size())
				sel++;
			else if (e.key == 0x0D)
				return sel;
			if (sel != old) {
				fillArea(_screen, 4, y1, 4 + maxW, y2, 23);
				for (size_t i = 0; i < options.size(); i++)
					draw((int)i, (int)i == sel ? 16 : 15);
			}
		} else if (hit >= 0 && hit != sel) {
			sel = hit;
			fillArea(_screen, 4, y1, 4 + maxW, y2, 23);
			for (size_t i = 0; i < options.size(); i++)
				draw((int)i, (int)i == sel ? 16 : 15);
		}
		if (e.type == InputEvent::Click && hit >= 0)
			return hit;
	}
}

void Display::conversationEnd() {
	setCursor(Arrow);
	clearConversationBubble();
	_convPicW = _convPicH = 0;
}

int Display::waitTicksOrClick(int ticks) {
	// wait_ticks_or_click: a click or a key ends the wait; the ticks are milliseconds of the C library's clock() and end it too, 0 waits for the player alone
	setCursor(ticks ? Hourglass : Tick);               // (the clock runs: the hourglass; the player alone: the tick; the caller sets the arrow when it is done)
	if (!_input)
		return 0;
	const unsigned ms = (unsigned)ticks, start = _now;
	for (;;) {
		unsigned used = _now - start;                  // (a mouse move ends a wait of the input but not the time: what is left is waited for)
		if (ticks && used >= ms)
			return 0;
		InputEvent e = ticks ? _input->wait(ms - used) : _input->wait();
		if (e.type == InputEvent::Click || e.type == InputEvent::Key || e.type == InputEvent::Quit || e.type == InputEvent::Timeout)
			return e.type == InputEvent::Click ? 1 : 0;
	}
}

int Display::inventoryObjectAt(int x, int y) const {
	if (_expanded)
		return 0;
	for (size_t i = 0; i < _cells.size(); i++)
		if (x >= _cells[i].x && x <= _cells[i].x + 23 && y >= _cells[i].y && y <= _cells[i].y + 19)
			return _cells[i].obj;
	return 0;
}

bool Display::scrollInventory(int x, int y) {
	if (_expanded || _inventoryCount <= 14 || x < 293 || x > 314 || y < 152 || y > 195)
		return false;
	if (y <= 173) {
		_inventoryScroll -= 7;
		if (_inventoryScroll < 7)
			_inventoryScroll = 0;
	} else if (_inventoryScroll + 14 < _inventoryCount) {
		_inventoryScroll += 7;
	}
	drawInventory();
	return true;
}

bool Display::soundOptions(bool &voiceOn, bool &textWithVoice, bool voiceAvailable) {
	const Font &font = _ms.font1();
	Surface saved = _screen;
	const int x1 = 101, y1 = 31, x2 = 217, y2 = 164;
	BusyScope modal(*this);
	_ms.restoreMarble(_screen, x1, y1, x2, y2);
	raisedBevel(_screen, x1, y1, x2, y2);
	raisedBevel(_screen, x1 + 1, y1 + 1, x2 - 1, y2 - 1);
	struct Button {
		int x, y, w;
		const char *label;
	};
	static const Button kButtons[6] = {{109, 38, 48, "Music"}, {109, 76, 48, "Sound"}, {109, 101, 48, "Voice"}, {109, 121, 48, "Text"}, {109, 147, 48, "Ok"}, {162, 147, 48, "Cancel"}};
	for (int i = 0; i < 6; i++) {
		buttonFrame(_screen, kButtons[i].x, kButtons[i].y, kButtons[i].x + kButtons[i].w - 1, kButtons[i].y + 11, true);
		font.drawText(_screen, kButtons[i].x + (kButtons[i].w - font.textWidth(kButtons[i].label)) / 2, kButtons[i].y + 2, kButtons[i].label, 0);
	}
	// the volume bar: a sunken frame, a white outline, a black field with ticks, and the bar itself
	bevelFrame(_screen, 107, 51, 207, 63);
	bevelFrame(_screen, 108, 52, 206, 62);
	for (int x = 109; x <= 205; x++) {
		_screen.put(x, 53, 15);
		_screen.put(x, 61, 15);
	}
	for (int y = 53; y <= 61; y++) {
		_screen.put(109, y, 15);
		_screen.put(205, y, 15);
	}
	fillArea(_screen, 110, 54, 204, 60, 0);
	for (int x = 119; x <= 200; x += 9) {
		_screen.put(x, 54, 15);
		_screen.put(x, 60, 15);
	}
	bool musicOn = _musicDevice && _musicOn;
	bool soundOn = _musicDevice && _soundOn;
	int volume = _volume > 0 ? _volume : 10;
	const int savedVolume = _volume;
	bool voice = voiceOn, text = textWithVoice;
	auto drawVolume = [&]() {
		fillArea(_screen, 110, 55, 110 + volume * 9, 59, musicOn && volume > 1 ? 0x42 : 0x2D);
		fillArea(_screen, 111 + volume * 9, 55, 204, 59, 0);
	};
	auto drawLed = [&](int y, bool on) {
		// sub_40FCC: the LED picture, the marble behind the word, the word in white with a black outline
		PicImage led;
		if (MainScreen::loadPicture(_files, on ? 0x21 : 0x22, led))
			drawPicture(_screen, 165 + led.x, y + led.y, &led.pixels[0], led.width, led.height, (led.flags & 0x40) != 0);
		_ms.restoreMarble(_screen, 185, y + 1, 215, y + 1 + font.lineHeight());
		font.drawTextOutlined(_screen, 185, y + 1, on ? "On" : "Off", 15, 0);
	};
	drawVolume();
	drawLed(38, musicOn);
	drawLed(76, soundOn);
	drawLed(101, voice);
	drawLed(121, text);
	bool ok = false;
	if (_input) {
		for (;;) {
			InputEvent e = _input->wait();
			if (e.type == InputEvent::Quit)
				break;
			_mouseX = e.x;
			_mouseY = e.y;
			int button = 0;
			if (e.type == InputEvent::Click) {
				for (int i = 0; i < 6; i++)
					if (e.x >= kButtons[i].x && e.x < kButtons[i].x + kButtons[i].w && e.y >= kButtons[i].y && e.y <= kButtons[i].y + 11)
						button = i + 1;
				if (e.x >= 109 && e.x <= 205 && e.y >= 53 && e.y <= 61 && e.x >= 0x73) {
					int v = (e.x - 0x73) / 9 + 1;
					if (v >= 1 && v <= 10) {
						volume = v;
						_volume = v;
						_music.setMasterVolume(v / 10.0);
						drawVolume();
					}
				}
			} else if (e.type == InputEvent::Key) {
				int k = e.key >= 'a' && e.key <= 'z' ? e.key - 32 : e.key;
				button = k == 'O' || k == 13 ? 5 : k == 27 || k == 'C' ? 6 : k == 'M' ? 1 : k == 'S' ? 2 : k == 'V' ? 3 : k == 'T' ? 4 : 0;
			}
			if (button == 2 && _musicDevice) {
				soundOn = !soundOn;
				drawLed(76, soundOn);
			} else if (button == 1 && _musicDevice) {
				musicOn = !musicOn;
				drawLed(38, musicOn);
				drawVolume();
			} else if (button == 3 && voiceAvailable) {
				voice = !voice;
				drawLed(101, voice);
				if (!voice && !text) {
					text = true;
					drawLed(121, true);
				}
			} else if (button == 4 && voiceAvailable) {
				text = !text;
				drawLed(121, text);
				if (!text && !voice) {
					voice = true;
					drawLed(101, true);
				}
			} else if (button == 5 || button == 6) {
				ok = button == 5;
				break;
			}
		}
	}
	if (ok) {
		voiceOn = voice;
		textWithVoice = text;
		if (_musicDevice)
			_soundOn = soundOn;
		if (_musicDevice && musicOn != _musicOn) {
			_musicOn = musicOn;
			if (musicOn)
				roomMusic(_game->state.v.current_room);
			else
				stopMusic();
		}
	} else if (_volume != savedVolume) {
		_volume = savedVolume;                         // (Cancel: the volume goes back)
		_music.setMasterVolume((savedVolume > 0 ? savedVolume : 10) / 10.0);
	}
	_screen = saved;
	return ok;
}

void Display::gameOverDialog() {
	setCursor(Arrow);
	static const char *kButtons[] = {"Start over", "Restore", "Undo", "Quit"};
	for (int guard = 0; guard < 100; guard++) {
		int choice = buttonDialog(_game->messages.string(0xF0070003), std::vector<std::string>(kButtons, kButtons + 4));
		if (choice == 1 || choice == 4) {
			system(choice);
			if (choice == 1)
				_game->jumpToMainLoop();
			return;
		}
		if (system(choice)) {                            // (Restore with nothing kept and Undo with nothing to undo: the dialog comes again)
			_game->jumpToMainLoop();
			return;
		}
	}
}

void Display::statusBox(const std::string &text) {
	note(text);
	// show_status_dialog: the window (84, 49)-(281, 71) with the same marble edges as the menu panel, the text in the font of the text window
	const int x1 = 84, y1 = 49, x2 = 281, y2 = 71;
	BusyScope modal(*this);
	const Cursor before = cursor();
	setCursor(Tick);                                   // (a click goes on)
	Surface saved = _screen;
	_ms.restoreMarble(_screen, x1, y1, x2, y2);
	raisedBevel(_screen, x1, y1, x2, y2);
	raisedBevel(_screen, x1 + 1, y1 + 1, x2 - 1, y2 - 1);
	TextWindow w;
	w.setup(x1, y1, x2, y2, &_ms.font10(), 15, -1);
	w.print(_screen, text);
	if (_input) {
		for (;;) {
			InputEvent e = _input->wait();
			if (e.type == InputEvent::Click || e.type == InputEvent::Key || e.type == InputEvent::Quit)
				break;
			_mouseX = e.x;
			_mouseY = e.y;
		}
	}
	setCursor(before);
	_screen = saved;
}

InputEvent Display::pauseOn(InputSource *input, unsigned ms) {
	InputEvent none;
	none.type = InputEvent::Timeout;
	if (!input) {
		passTime(ms);
		return none;
	}
	const unsigned end = _now + ms;
	while (_now < end) {
		unsigned before = _now, left = end - _now;
		InputEvent e = input->wait(left);
		if (e.type == InputEvent::Key || e.type == InputEvent::Click || e.type == InputEvent::Quit)
			return e;
		if (e.type == InputEvent::Timeout && _now == before)
			passTime(left);                                  // (a clock without a frontend: the time passes here)
	}
	return none;
}

int Display::helpPage(const std::string &spec, InputSource *input) {
	if (!input)
		input = _input;
	size_t c1 = spec.find(','), c2 = c1 == std::string::npos ? c1 : spec.find(',', c1 + 1), c3 = c2 == std::string::npos ? c2 : spec.find(',', c2 + 1);
	if (c3 == std::string::npos)
		return 0;                                            // ("Error: Bad help text.")
	int x1 = atoi(spec.c_str()), y1 = atoi(spec.c_str() + c1 + 1), w = atoi(spec.c_str() + c2 + 1);
	std::string text = spec.size() > c3 + 2 ? spec.substr(c3 + 2) : std::string();
	const Font &font = _ms.font13();
	if (font.textWidth(text) < w)
		w = font.textWidth(text) + font.advance('M');        // (a short text gets a narrow box)
	int x2;
	if (x1 < 0) {
		x2 = x1 + 319;
		x1 = x2 - w;
	} else {
		if (x1 == 0)
			x1 = (319 - w) / 2;
		x2 = x1 + w;
	}
	Surface nothing(1, 1);
	TextWindow probe;
	probe.setup(x1, 0, x2, 4000, &font, 0, -1);
	probe.print(nothing, text);
	const int textY2 = probe.penY() + font.lineHeight() - font.yCenter() + 1;
	int y2;
	if (y1 < 0) {
		y2 = y1 + 199;
		y1 = y2 - textY2;
	} else {
		if (y1 == 0)
			y1 = (199 - textY2) / 2;
		y2 = y1 + textY2;
	}
	BusyScope modal(*this);
	Surface saved = _screen;
	buttonFrame(_screen, x1 - 2, y1 - 2, x2 + 2, y2 + 2, true);
	buttonFrame(_screen, x1 - 1, y1 - 1, x2 + 1, y2 + 1, true);
	TextWindow page;
	page.setup(x1, y1, x2, y2 + font.lineHeight(), &font, 0, -1);
	page.print(_screen, text);
	InputEvent e = pauseOn(input, (unsigned)(text.size() + 30) * 50);
	_screen = saved;
	return e.type == InputEvent::Key ? e.key : e.type == InputEvent::Quit ? 27 : 0;
}

void Display::clickLabel(int x, int y, InputSource *input) {
	const Font &font = _ms.font10();
	const int w = font.textWidth("Click");
	if (x + w + 10 < 319)
		x += 5;
	else
		x -= w + 2;
	if (y < 6)
		x += 2;
	else if (y + font.lineHeight() < 199)
		y -= 4;
	else
		y -= font.lineHeight();
	Surface saved = _screen;
	font.drawTextOutlined(_screen, x, y, "Click", 15, 0);
	pauseOn(input, 350);
	_screen = saved;
}

int Display::buttonDialog(const std::string &title, const std::vector<std::string> &labels) {
	const int n = (int)labels.size();
	if (!n)
		return 0;
	const Font &font = _ms.font1();
	const int titleW = title.empty() ? 0 : font.textWidthOutlined(title);    // (DialogBtn_show measures the title with the outline it is drawn with)
	int maxW = 60;
	for (int i = 0; i < n; i++)
		maxW = std::max(maxW, font.textWidth(labels[i]) + 8);
	const int width = std::max(maxW, titleW) + 10;
	const int x1 = (320 - width) / 2, height = (titleW > 0 ? 18 : 4) + 16 * n;
	const int y1 = (195 - height) / 2, x2 = x1 + width, y2 = y1 + height;
	BusyScope modal(*this);
	Surface saved = _screen;
	_ms.restoreMarble(_screen, x1, y1, x2, y2);
	raisedBevel(_screen, x1, y1, x2, y2);
	raisedBevel(_screen, x1 + 1, y1 + 1, x2 - 1, y2 - 1);
	if (titleW > 0)
		font.drawTextOutlined(_screen, x1 + (width - titleW) / 2, y1 + 4, title, 15, 0);   // (white with a dark edge, like the words on the sound dialog's LEDs)
	const int bx = x1 + (width - maxW) / 2, top = y1 + (titleW > 0 ? 18 : 4);
	auto draw = [&](int i, bool lit) {
		const std::string &l = labels[i];
		int by = top + 16 * i;
		buttonFrame(_screen, bx, by, bx + maxW - 1, by + 11, true);
		int tx = bx + 4;
		std::string t = l;
		if (!l.empty() && l[0] == '~') {
			t = l.substr(1);
			tx = bx + font.advance('M');
		} else {
			tx = bx + (maxW - font.textWidth(l)) / 2;
		}
		font.drawText(_screen, tx, by + 2, t, lit ? 16 : 0);
	};
	for (int i = 0; i < n; i++)
		draw(i, false);
	int result = n;
	if (_input) {
		int lit = -1;
		for (;;) {
			InputEvent e = _input->wait();
			if (e.type == InputEvent::Quit || (e.type == InputEvent::Key && e.key == 27))
				break;
			int hit = -1;
			if ((e.type == InputEvent::Move || e.type == InputEvent::Click) && e.x >= bx && e.x < bx + maxW)
				for (int i = 0; i < n; i++)
					if (e.y >= top + 16 * i && e.y <= top + 16 * i + 11)
						hit = i;
			if (e.type == InputEvent::Click && hit >= 0) {
				result = hit + 1;
				break;
			}
			if (e.type == InputEvent::Move && hit != lit) {
				if (lit >= 0)
					draw(lit, false);
				lit = hit;
				if (lit >= 0)
					draw(lit, true);
			}
			if (e.type == InputEvent::Move || e.type == InputEvent::Click) {
				_mouseX = e.x;
				_mouseY = e.y;
			}
		}
	}
	_screen = saved;
	return result;
}

int Display::popupMenu(const std::vector<std::string> &labels, const std::function<void(int)> &onChoose) {
	if (labels.empty())
		return -1;
	const Font &font = _ms.font1();
	int w = 0;
	for (size_t i = 0; i < labels.size(); i++)
		w = std::max(w, font.textWidth(labels[i]));
	int bw = w + 8, step = 16;                         // (the buttons are as wide as the widest label plus four pixels on each side)
	int ww = bw + 11, wh = (int)labels.size() * step + 5;
	int x1 = 160 - ww / 2, y1 = 97 - wh / 2;
	BusyScope modal(*this);
	Surface saved = _screen;
	_ms.restoreMarble(_screen, x1, y1, x1 + ww - 1, y1 + wh - 1);
	// the panel is a piece of the marble with its left and top edges lit and its right and bottom edges dark, two pixels wide
	for (int i = 0; i < 2; i++) {
		for (int y = y1; y < y1 + wh; y++) {
			lightenPixel(_screen, x1 + i, y);
			darkenPixel(_screen, x1 + ww - 1 - i, y);
		}
		for (int x = x1; x < x1 + ww; x++) {
			lightenPixel(_screen, x, y1 + i);
			darkenPixel(_screen, x, y1 + wh - 1 - i);
		}
	}
	std::vector<int> top(labels.size());
	auto draw = [&](size_t i, bool lit) {
		int bx = x1 + 5, by = y1 + 4 + (int)i * step;
		top[i] = by;
		buttonFrame(_screen, bx, by, bx + bw - 1, by + 11, true);
		font.drawText(_screen, bx + (bw - font.textWidth(labels[i])) / 2, by + 2, labels[i], lit ? 16 : 0);
	};
	for (size_t i = 0; i < labels.size(); i++)
		draw(i, false);
	int result = -1;
	if (_input) {
		size_t lit = labels.size();
		for (;;) {
			InputEvent e = _input->wait();
			if (e.type == InputEvent::Quit)
				break;
			int hit = -1;
			if ((e.type == InputEvent::Move || e.type == InputEvent::Click) && e.x >= x1 + 5 && e.x < x1 + 5 + bw)
				for (size_t i = 0; i < labels.size(); i++)
					if (e.y >= top[i] && e.y <= top[i] + 11)
						hit = (int)i;
			if (e.type == InputEvent::Key && e.key == 27)
				break;
			if (e.type == InputEvent::Click) {
				result = hit;
				if (hit >= 0 && onChoose)
					onChoose(hit);          // (with the menu still on the screen)
				break;
			}
			if (hit != (int)lit && e.type == InputEvent::Move) {
				if (lit < labels.size())
					draw(lit, false);
				lit = hit >= 0 ? (size_t)hit : labels.size();
				if (lit < labels.size())
					draw(lit, true);
			}
			_mouseX = e.x;
			_mouseY = e.y;
		}
	}
	_screen = saved;
	return result;
}

int Display::compassAt(int x, int y) const {
	// regionRefs of the original: the rectangles of the arrows, relative to the compass picture at (4, 129)
	static const signed char kRects[10][4] = {{15, 2, 27, 11}, {30, 3, 38, 11}, {30, 13, 39, 25}, {30, 27, 38, 35}, {15, 27, 27, 36},
	                                          {4, 27, 12, 35}, {3, 13, 12, 25}, {4, 3, 12, 11}, {16, 13, 26, 18}, {16, 20, 26, 25}};
	for (int i = 0; i < 10; i++) {
		if (x >= 4 + kRects[i][0] && x <= 4 + kRects[i][2] && y >= 129 + kRects[i][1] && y <= 129 + kRects[i][3])
			return (_compass & (1u << i)) ? i : -1;
	}
	return -1;
}

int Display::objectAt(int x, int y, bool orRoom) {
	if (x < 51 || x > 314 || y < 4 || y > 125)
		return 0;
	if (_picNum < 0)
		return orRoom ? _game->state.v.current_room : 0;
	if (_rgnFile != (_picNum >> 8)) {
		char name[16];
		snprintf(name, sizeof(name), "XANTH_%02d.RGN", _picNum >> 8);
		Common::Bytes d;
		_rgn = Legend::RgnFile();
		if (_files.load(name, d))
			_rgn.load(d);
		_rgnFile = _picNum >> 8;
	}
	size_t scene = _picNum & 255;
	if (scene >= _rgn.size())
		return orRoom ? _game->state.v.current_room : 0;
	// regions are tested from the last one added: what was added later lies on top (the computer on the desk)
	const std::vector<Legend::RgnFile::Region> &regions = _rgn.scene(scene).regions;
	for (size_t i = regions.size(); i-- > 0;) {
		if (!regions[i].contains(x - 51, y - 4))
			continue;
		if (std::find(_disabledRegions.begin(), _disabledRegions.end(), (int)i + 1) != _disabledRegions.end() ||
		    std::find(_disabledObjects.begin(), _disabledObjects.end(), (int)regions[i].id) != _disabledObjects.end())
			continue;
		return regions[i].id;
	}
	return orRoom ? _game->state.v.current_room : 0;
}

int Display::printText(const std::string &full) {
	note(full);
	if (!_frameDrawn)
		return 0;
	// the text window of the original collects what is printed and shows it when a 0x0B comes (the end of the turn's text, or in the middle of a turn before a pause or a picture
	// is played): the window is cleared and holds the text collected since the last 0x0B; what follows the 0x0B in a message is not part of it
	std::string text = full;
	const size_t mark = text.find('\x0B');
	if (mark != std::string::npos)
		text.erase(mark);
	if (_textFlushed && !text.empty()) {
		_textFlushed = false;
		beginCommand();
	}
	struct Flush {
		Display &d;
		bool on;
		~Flush() { if (on) d._textFlushed = true; }
	} flush = {*this, mark != std::string::npos};
	if (text.empty())
		return 0;
	if (_convMenuBottom && _convPicH) {          // (text from the game logic while a conversation's options are shown, e.g. an option's answer: the list goes first, as it does before a line of speech)
		_ms.restoreMarble(_screen, 0, _convPicH + 6, 319, 199);
		_convMenuBottom = 0;
		fillArea(_screen, 51, 129, 314, _text.bottom() - 1, 23);
		_text.home();
		_turnText.clear();
	}
	// how much room the text of this turn needs: the window grows by lines, from its edge at 133 + 8 * lines
	{
		Surface nothing(1, 1);
		TextWindow tall = _text;
		tall.setMoreHandler(std::function<bool()>());
		tall.clearPause();
		tall.home();
		tall.setBottom(4000);
		for (size_t i = 0; i < _turnText.size(); i++)
			tall.print(nothing, _turnText[i]);
		tall.print(nothing, text);
		const Font &font = _ms.font10();
		// the window ends below the last line (half a line below the pen when it just started a line); more than the two lines of the normal window makes it grow
		int edge = 128 + tall.penOffsetY() + (tall.atLineStart() ? font.yCenter() : font.lineHeight()) + 1;
		if (tall.atLineStart() && tall.penOffsetY() > font.yCenter() && edge < 128 + tall.penOffsetY() + font.lineHeight() + 1)
			edge = 128 + tall.penOffsetY() + font.lineHeight() + 1;   // (a text that ends with a line break: the window must hold the line before it, or the break scrolls its first line away)
		if (getenv("XANTH_TRACE_TEXT"))
			fprintf(stderr, "text edge %d (pen %d, start %d) for \"%s\"\n", edge, tall.penOffsetY(), tall.atLineStart() ? 1 : 0, text.c_str());
		if (edge <= kTextBottom)
			edge = kTextBottom;
		bool tooLong = edge > 193;
		if (tooLong)                         // (the window grows no further than this: longer text is shown a page at a time, "- MORE -")
			edge = 193;
		bool grow = edge > kTextBottom && (!_expanded || edge > _text.bottom());
		if (grow || (tooLong && !_paging)) {
			if (grow)
				expandText(edge);
			else
				fillArea(_screen, 51, 129, 314, _text.bottom() - 1, 23);
			_text.home();
			if (tooLong) {
				_paging = true;
				_text.setPause();
			}
			for (size_t i = 0; i < _turnText.size(); i++)      // the grown window starts again at the top with everything of this turn
				_text.print(_screen, _turnText[i]);
		}
	}
	_turnText.push_back(text);
	_text.print(_screen, text);
	return 0;
}

int Display::showTextBox(const std::string &text) {
	note(text);
	// show_text_box: a panel over the picture (x 57..307, as high as the text, centred in the picture window) with the text in font 10, the picture under it is kept; a click or a
	// key takes it away again and the picture is as it was. (The text window and the turn's text are not touched.)
	const Font &font = _ms.font10();
	const int x1 = 0x39, x2 = 0x133, tx1 = 0x3E, tx2 = 0x12E;
	int h;
	{
		Surface scratch(320, 600);                                 // (font_wordWrap: the height of the text at the width of the window)
		TextWindow m;
		m.setup(tx1, 0, tx2, 590, &font, 15, 0x17);
		m.print(scratch, text);
		h = m.penOffsetY() + font.lineHeight();               // (the pen starts a margin down: the last line ends at pen + line height)
	}
	if (h > 0x70)
		h = 0x70;
	const int top = (0x7D - h) / 2 + 2, y1 = top - 4, y2 = top + h + 4;
	BusyScope modal(*this);
	const std::string hover = _hover;
	_hover.clear();
	setCursor(Tick);
	Surface saved = _screen;
	_ms.restoreMarble(_screen, x1, y1, x2, y2);
	raisedBevel(_screen, x1, y1, x2, y2);
	bevelFrame(_screen, 0x3D, top - 1, 0x12F, top + h + 1);
	fillArea(_screen, tx1, top, tx2, top + h, 0x17);
	TextWindow w;
	w.setup(tx1, top, tx2, top + h, &font, 15, 0x17);
	w.print(_screen, text);
	if (_input) {
		for (;;) {
			InputEvent e = _input->wait();
			if (e.type == InputEvent::Click || e.type == InputEvent::Key || e.type == InputEvent::Quit)
				break;
			_mouseX = e.x;
			_mouseY = e.y;
		}
	}
	for (int y = y1; y <= y2; y++)                                 // (Image_Draw: the part of the picture that the panel covered)
		for (int x = x1; x <= x2; x++)
			_screen.put(x, y, saved.get(x, y));
	_hover = hover;
	setCursor(Hourglass);                                          // (the turn goes on)
	return 0;
}

int Display::putChar(int ch) {
	if (!_frameDrawn)
		return 0;
	if (ch == 0x0B)
		_textFlushed = true;
	else if (ch == '\n')
		_text.newLine(_screen);
	else if (ch >= 0x20 && ch < 0x7F)
		printText(std::string(1, (char)ch));          // wputchar: one character through the same word wrap
	return 0;
}

bool Display::loadRoom(int picNum) {
	PicImage img;
	if (!MainScreen::loadPicture(_files, picNum, img))
		return false;
	_room = img;
	_roomPixels = img.pixels;
	_roomBase = img.pixels;
	_picNum = picNum;
	memset(_drawn, 0, sizeof(_drawn));
	return true;
}

void Display::drawRoom() {
	if (_picNum >= 0)
		_ms.drawPictureWindow(_screen, _room, _roomPixels);
}

int Display::addAnimation(int picNum, int count, int step, unsigned start) {
	if (_anims.size() >= 5)
		return -1;
	Animation a;
	for (int i = 0; i < count; i++) {
		PicImage f;
		if (!MainScreen::loadPicture(_files, picNum + i, f))
			return -1;
		a.frames.push_back(f);
	}
	a.step = step;
	a.cur = 0;
	a.next = 0;
	a.start = start;
	_anims.push_back(a);
	return (int)_anims.size() - 1;
}

void Display::startAnimations() {
	for (size_t i = 0; i < _anims.size(); i++) {
		Animation &a = _anims[i];
		a.cur = a.step == -1 ? (int)a.frames.size() - 1 : 0;
		a.next = a.start + _now;
	}
}

void Display::drawFrame(const PicImage &f) {
	drawPicture(_screen, 51 + f.x, 4 + f.y, &f.pixels[0], f.width, f.height, (f.flags & 0x40) != 0);
}

void Display::advance(unsigned ms) {
	passTime(ms);
	if (!_animations || _flActive || mapMode() || _busy)
		return;                                // (the room's animations are not drawn over a scene or the map, while they are switched off, or while the game is not in its main loop: update_animation)
	for (size_t i = 0; i < _anims.size(); i++) {
		Animation &a = _anims[i];
		if (a.cur < 0 || _now < a.next)
			continue;
		const PicImage &img = a.frames[a.cur];
		bool xorKind = (img.flags & 0x40) != 0;
		int delayFrame = a.cur;
		if (a.cur > 0 && a.step < 0 && xorKind)
			delayFrame--;
		const PicImage &timing = a.frames[delayFrame];
		a.next = _now + 50u * timing.delayBase + (unsigned)(_game->_rand() % (50 * timing.delayRandom + 1));
		drawFrame(img);
		if (a.step != 0) {
			a.cur += a.step;
			if (a.cur < 0 || a.cur >= (int)a.frames.size()) {
				int back = xorKind ? 1 : 2;           // looping: turn round without drawing the end frame twice (a delta picture)
				a.step = -a.step;
				a.cur += back * a.step;
			}
		} else {
			a.cur++;
			if (a.cur >= (int)a.frames.size())
				a.cur = 0;                        // update_animation(1): loop
		}
	}
}

void Display::popupWindowEvent() {
	_disabledRegions.clear();                    // the hotspots of the room are loaded afresh
	_disabledObjects.clear();
	int pic = sub_1DB4E(*_game, _game->state.v.current_room);
	if (pic != 0xFFFF && pic != _picNum)
		loadRoom(pic);
	_game->call_object_handler(_game->state.v.current_room, 0x16);
	drawRoom();
	startAnimations();
}

bool Display::overlayVisible(const OverlayRecord &r) {
	// overlay_visible?: a callback (called with the object) has to say yes, and then the same tests as without one go on: the object must be inside its parent / have its attribute
	// (the icebox's callback says "open"; the sandwich it shows is taken out of the picture once it is not in the icebox any more)
	if (r.visible && r.visible(*_game, r.object) == 0)
		return false;
	if (!r.visible && r.object && !r.parent && !r.attr)
		return true;
	if (r.parent && !_game->object_parent_is(r.object, r.parent))
		return false;
	if (r.attr && !_game->object_has_attr(r.object, r.attr))
		return false;
	return true;
}

void Display::disablePicRegions(unsigned address, unsigned count) {
	// disable_pic_regions: what is not visible (see overlayVisible) cannot be clicked: its hotspot is switched off, by region number or, when the record has none, by object
	for (unsigned t = 0; t < kOverlayTableCount; t++) {
		if (kOverlayTables[t].address != address)
			continue;
		for (unsigned i = 0; i < count && i < kOverlayTables[t].count; i++) {
			const OverlayRecord &r = kOverlayTables[t].records[i];
			if (overlayVisible(r))
				continue;
			if (r.pic)
				_disabledRegions.push_back(r.pic);
			else
				_disabledObjects.push_back(r.object);
		}
	}
}

int Display::setupPicRegions(unsigned address, unsigned count) {
	const OverlayTable *table = NULL;
	for (unsigned i = 0; i < kOverlayTableCount; i++)
		if (kOverlayTables[i].address == address)
			table = &kOverlayTables[i];
	if (!table || _picNum < 0)
		return 0;
	if (count > table->count)
		count = table->count;
	if (count > ARRAYSIZE(_drawn))
		count = ARRAYSIZE(_drawn);
	if (getenv("XANTH_TRACE"))
		for (unsigned i = 0; i < count; i++)
			fprintf(stderr, "  overlay %X[%u] pic %X visible %d drawn %d\n", address, i, table->records[i].pic, overlayVisible(table->records[i]) ? 1 : 0, _drawn[i] ? 1 : 0);
	int changed = 0;
	// pictures that were drawn and are not visible any more: exclusive-or them out again
	for (unsigned i = 0; i < count; i++) {
		if (_drawn[i] && !overlayVisible(table->records[i])) {
			changed = 1;
			PicImage ov;
			if (MainScreen::loadPicture(_files, table->records[i].pic, ov)) {
				MainScreen::applyOverlay(_room, _roomPixels, _roomBase, ov, false);
				if (ov.hasPalette) {                 // opening a picture loads its palette too
					memcpy(_room.palette, ov.palette, 768);
					_room.hasPalette = true;
				}
			}
			_drawn[i] = false;
		}
	}
	// and the visible ones that are not drawn yet
	for (unsigned i = 0; i < count; i++) {
		if (!_drawn[i] && overlayVisible(table->records[i])) {
			PicImage ov;
			if (MainScreen::loadPicture(_files, table->records[i].pic, ov)) {
				MainScreen::applyOverlay(_room, _roomPixels, _roomBase, ov, true);
				if (ov.hasPalette) {
					memcpy(_room.palette, ov.palette, 768);
					_room.hasPalette = true;
				}
			}
			_drawn[i] = true;
			changed = 1;
		}
	}
	return changed;
}

void Display::updateCompass() {
	unsigned mask = (unsigned)sub_1DBDC(*_game) & 0x3FF;
	_ms.toggleCompassArrows(_screen, mask ^ _compass);
	_compass = mask;
}

void Display::sleepMs(unsigned ms) {
	if (getenv("XANTH_TRACE"))
		fprintf(stderr, "sleep %u\n", ms);
	passTime(ms);
	if (_input && ms)
		_input->wait(ms);
}

void Display::playSequence(int picNum, int count, bool reverse) {
	std::vector<PicImage> frames(count > 0 ? count : 0);
	for (int i = 0; i < count; i++)
		if (!MainScreen::loadPicture(_files, picNum + i, frames[i]))
			return;
	// Image_Draw adds the image offset of the moment: the corner of the picture window while the game is on the screen (the main loop sets it with Windows_SetImageOffsetPos(1)), nothing
	// over a full-screen picture (the companion selection, the Kim scenes)
	const int ox = _frameDrawn ? 51 : 0, oy = _frameDrawn ? 4 : 0;
	for (int k = 0; k < count; k++) {
		int i = reverse ? count - 1 - k : k;
		const PicImage &f = frames[i];
		unsigned delay = 50u * f.delayBase + (unsigned)(_game->_rand() % (50 * f.delayRandom + 1));
		if (reverse)
			sleepMs(delay);
		drawPicture(_screen, ox + f.x, oy + f.y, &f.pixels[0], f.width, f.height, (f.flags & 0x40) != 0);
		_framesPlayed++;
		if (!reverse)
			sleepMs(delay);
	}
}

int Display::cutsceneText(const std::string &text, int x, int y, int x2, int colour, int ms, int voiceTrack) {
	note(text);
	// conv_handle_text: the words in the cutscene font with a black outline over whatever the scene shows; afterwards what was behind them is drawn back
	if (getenv("XANTH_TRACE"))
		fprintf(stderr, "cutscene text (%d,%d)-%d colour %d ms %d: %s\n", x, y, x2, colour, ms, text.c_str());
	if (_flActive) {
		// the text over the flames: the layers go on playing behind it (showDemonConv calls sub_31243 while it waits for the time or a click)
		_flText.text = text;
		_flText.x = x;
		_flText.y = y;
		_flText.x2 = x2;
		_flText.colour = colour;
		_flText.on = true;
		flamePresent();
		int key = 0;
		unsigned end = _now + (unsigned)ms;
		if (playVoice(voiceTrack))
			end = _voiceEnd + 300;                     // (conv_handle_text: the recording plays, then 300 ms more)
		while (_now < end) {
			flameTick();
			if (_flEvent.type == InputEvent::Click) {
				_flEvent.type = InputEvent::Timeout;
				break;
			}
			if (_flEvent.type == InputEvent::Key) {
				key = _flEvent.key;
				_flEvent.type = InputEvent::Timeout;
				break;
			}
			if (_flEvent.type == InputEvent::Quit)
				break;
		}
		stopVoice();
		_flText.on = false;
		flamePresent();
		return key == 27 ? 1 : 0;
	}
	Surface saved = _screen;
	TextWindow w;
	w.setup(x, y, x2, 199, &_ms.font13(), colour, -1);
	w.setOutline(0);
	w.print(_screen, text);
	int key = 0;
	if (_input) {
		unsigned left = ms;
		if (playVoice(voiceTrack))
			left = _voiceEnd - _now + 300;
		const unsigned start = _now, total = left;
		while (left) {
			InputEvent e = _input->wait(left);
			if (e.type == InputEvent::Move || e.type == InputEvent::Release) {       // (not the end: what is left of the time is waited for)
				left = _now - start < total ? total - (_now - start) : 0;
				continue;
			}
			if (e.type == InputEvent::Timeout || e.type == InputEvent::Quit)
				break;
			if (e.type == InputEvent::Click) {
				break;
			}
			if (e.type == InputEvent::Key) {
				key = e.key;
				break;
			}
		}
	}
	stopVoice();
	_screen = saved;
	return key == 27 ? 1 : 0;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the flames
// The director of the original (overlay code sub_3F210 / sub_3F3E0 / sub_3F364) keeps a table of five layers in its work segment: a layer is a row of pictures
// (XANTH_99.PIC) drawn one per pass, 100 ms apart, with a delay before the first one, and it starts when the layer it depends on is over. The intro plays all of them,
// the demon scenes skip the second and third (their frame counters are set to "over" at the start). The first layer (the flame at the bottom) repeats for ever.
// The palette (picture 0x632A) is faded in over 63 passes and out again in steps of 4 at the end.
static const struct {
	int dep;
	unsigned delay;
	int pic, count;
} kFlameLayers[5] = {{-1, 0, 0x635E, 25}, {-1, 3000, 0x6300, 31}, {1, 1500, 0x631F, 11}, {2, 1000, 0x6345, 25}, {3, 1000, 0x632C, 25}};

bool Display::inputPending() {
	return _flEvent.type == InputEvent::Click || _flEvent.type == InputEvent::Key || _flEvent.type == InputEvent::Quit;
}

void Display::flameSleep(unsigned ms) {
	unsigned before = _now;
	if (!_input) {
		passTime(ms);
		return;
	}
	for (;;) {
		InputEvent e = _input->wait(ms);
		if (e.type == InputEvent::Move)
			continue;                       // (only the pointer: the wait goes on)
		if (e.type == InputEvent::Click || e.type == InputEvent::Key || e.type == InputEvent::Quit)
			_flEvent = e;
		break;
	}
	if (_now == before)
		passTime(ms);                       // (a frontend lets the clock go on by itself through advance(); a test does not)
}

void Display::flamePresent() {
	_screen = _flScene;
	if (_flText.on) {
		TextWindow w;
		w.setup(_flText.x, _flText.y, _flText.x2, 199, &_ms.font13(), _flText.colour, -1);
		w.setOutline(0);
		w.print(_screen, _flText.text);
	}
	_screen.setPalette(_flShown);
}

void Display::flameDrawFrame(const PicImage &f) {
	drawPicture(_flScene, f.x, f.y, &f.pixels[0], f.width, f.height, false);      // (Image_Draw: no exclusive-or for these pictures)
}

void Display::flameBegin(bool intro) {
	// (sub_3F210 starts with the music: the sword changes the tune. The original computes it as `cmp sword, 1; sbb cx, cx; and cl, 9; add cx, 302h`: the AND is on the low byte only,
	// so without the sword cx is 0xFF09 + 0x302 = 0x20B, the tune 0xB of the second file and not of the third)
	playMusic(_game->state.v.flag_8532E_sword ? 0x302 : 0x20B, true);
	Common::Bytes d;
	_flPics = PicFile();
	if (!_files.load("XANTH_99.PIC", d) || !_flPics.load(d)) {
		_flActive = false;
		return;
	}
	_flActive = true;
	_flEvent.type = InputEvent::Timeout;
	_flText.on = false;
	_picNum = -1;
	_frameDrawn = false;
	_flScene.clear(0);
	for (int r = 0; r < 5; r++) {
		FlameLayer &l = _fl[r];
		l.dep = kFlameLayers[r].dep;
		l.delay = kFlameLayers[r].delay;
		l.pic = kFlameLayers[r].pic;
		l.count = kFlameLayers[r].count;
		l.cur = 0;
		l.time = 0;
		l.running = false;
		l.frames.clear();
		if (r == 0 || (intro && r == 1)) {             // (the others are loaded when they start)
			l.frames.resize(l.count);
			for (int i = 0; i < l.count; i++)
				if (!_flPics.decode((l.pic + i) & 255, l.frames[i]))
					break;
		}
	}
	if (!intro) {
		_fl[1].cur = _fl[1].count;                     // the second and third layers are over before they begin
		_fl[2].cur = _fl[2].count;
	}
	// the palette of the scene (picture 0x632A) is kept; the screen is black while the dark picture (0x632B) is drawn, and the palette fades in
	PicImage pal, back;
	memset(_flSaved, 0, sizeof(_flSaved));
	if (_flPics.decode(0x2A, pal) && pal.hasPalette)
		memcpy(_flSaved, pal.palette, 768);
	memset(_flPal, 0, sizeof(_flPal));
	memset(_flShown, 0, sizeof(_flShown));
	if (_flPics.decode(0x2B, back))
		drawPicture(_flScene, back.x, back.y, &back.pixels[0], back.width, back.height, false);
	_flFadeIn = 0;
	_flFadeOut = -1;
	_fl[0].time = _now;                                // (the first layer runs from the start)
	_fl[0].running = true;
	_flNext = 0;
	flamePresent();
}

bool Display::flameDone() {
	return !_flActive || _fl[4].count <= _fl[4].cur;     // (sub_3F3C9)
}

void Display::flameTick() {
	if (!_flActive)
		return;
	if (_now < _flNext) {                              // not yet: the original spins here, a Ui lets the time pass
		flameSleep(std::min(_flNext - _now, 10u));
		return;
	}
	flamePass();
}

void Display::flamePass() {
	// sub_3F3E0: the screen shows what the last pass drew, with the palette the pass before computed (unless it is fully faded in and not fading out)
	if (!(_flFadeIn >= 0x3F && _flFadeOut < 0))
		memcpy(_flShown, _flPal, 768);
	flamePresent();
	_flNext = _now + 100;
	// the palette for the next one
	if (_flFadeOut >= 0) {
		for (int i = 0; i < 768; i++)
			_flPal[i] = (byte)(_flSaved[i] * _flFadeOut / 0x3F);
		_flFadeOut -= 4;
	} else if (_flFadeIn < 0x3F) {
		_flFadeIn++;
		for (int i = 0; i < 768; i++)
			_flPal[i] = (byte)(_flSaved[i] * _flFadeIn / 0x3F);
	}
	// the layers, the last one first (so that the first layer is drawn on top)
	for (int r = 4; r >= 0; r--) {
		FlameLayer &l = _fl[r];
		if (l.running) {
			if (_now < l.time)
				continue;
			if (l.cur < (int)l.frames.size() && l.frames[l.cur].width)
				flameDrawFrame(l.frames[l.cur]);
			l.cur++;
			if (l.count > l.cur)
				continue;
			if (r == 0)
				l.cur = 0;                             // the first layer goes round again
			else {
				l.running = false;                     // the others stay over (cur == count) and free their pictures
				l.frames.clear();
			}
			continue;
		}
		if (l.cur != 0)
			continue;                                  // over (or never played)
		if (l.dep >= 0 && _fl[l.dep].count > _fl[l.dep].cur)
			continue;                                  // the layer it waits for is still playing
		l.time = _now + l.delay;
		l.running = true;
		if (l.frames.empty()) {
			l.frames.resize(l.count);
			for (int i = 0; i < l.count; i++)
				if (!_flPics.decode((l.pic + i) & 255, l.frames[i]))
					break;
		}
	}
	flamePresent();
}

void Display::flameFadeOut() {
	if (!_flActive)
		return;
	_flFadeOut = 0x3F;
	while (_flFadeOut >= 0 && !inputPending())
		flameTick();
}

bool Display::flameEnd() {
	bool escape = _flEvent.type == InputEvent::Key && _flEvent.key == 27;
	_flEvent.type = InputEvent::Timeout;
	for (int r = 0; r < 5; r++)
		_fl[r].frames.clear();
	if (_flActive) {
		_flActive = false;
		_flText.on = false;
		_screen.clear(0);                              // (sub_3F364: Screen_FadeOut, then the text mode: the scene is gone)
		_flScene.clear(0);
		memset(_flShown, 0, sizeof(_flShown));
		_screen.setPalette(_flShown);
	}
	return escape;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the music
void Display::roomMusic(int room) {
	// set_room_music? (the table of 66 records {room, entry, volume, loop} at DS-independent 0x33880 of the original): the bedroom and two others play the flames' tune (0x302 with
	// the sword, 0x307 without); the other rooms of the table have a tune of their own; any other room leaves the tune that plays going
	static const struct {
		uint16 room, entry;
	} kRooms[] = {
		{0x5A, 0x107}, {0x5B, 0x304}, {0x63, 0x304}, {0x69, 0x105}, {0x79, 0x105}, {0x80, 0x106}, {0x8C, 0x306}, {0x94, 0x306}, {0x97, 0x306}, {0x98, 0x309}, {0x9A, 0x309},
		{0x9C, 0x309}, {0x9D, 0x207}, {0xA9, 0x201}, {0xAE, 0x201}, {0xB8, 0x201}, {0xBE, 0x408}, {0xC5, 0x101}, {0xC7, 0x308}, {0xC9, 0x101}, {0xCD, 0x402}, {0xF3, 0x402},
		{0xED, 0x403}, {0xF4, 0x205}, {0xF8, 0x204}, {0xFB, 0x204}, {0x102, 0x204}, {0x105, 0x406}, {0x107, 0x406}, {0x10C, 0x10C}, {0x112, 0x209}, {0x125, 0x206}, {0x132, 0x104},
		{0x139, 0x108}, {0x13E, 0x30B}, {0x14F, 0x30A}, {0x158, 0x308}, {0x160, 0x30A}, {0x162, 0x303}, {0x166, 0x303}, {0x169, 0x405}, {0x170, 0x405}, {0x174, 0x30A}, {0x178, 0x10B},
		{0x17A, 0x10B}, {0x17C, 0x10B}, {0x17F, 0x404}, {0x180, 0x202}, {0x184, 0x203}, {0x18A, 0x203}, {0x18D, 0x203}, {0x193, 0x407}, {0x197, 0x407}, {0x19A, 0x407}, {0x19C, 0x20C},
		{0x1A4, 0x20C}, {0x1A8, 0x401}, {0x1AA, 0x401}, {0x1AE, 0x208}, {0x1B1, 0x208}, {0x1B8, 0x208}, {0x1BD, 0x103}, {0x1CE, 0x102}, {0x1D5, 0x301}, {0x1DE, 0x109}, {0x1F0, 0x103}};
	if (room == 0x22 || room == 0x33 || room == 0x40) {
		playMusic(_game->state.v.flag_8532E_sword ? 0x302 : 0x307, true);
		return;
	}
	for (size_t i = 0; i < sizeof(kRooms) / sizeof(kRooms[0]); i++)
		if (kRooms[i].room == room) {
			playMusic(kRooms[i].entry, true);
			return;
		}
}

void Display::passTime(unsigned ms) {
	_now += ms;
	if (_capture && ms) {
		_captureFrac += ms * (Legend::Opl2::Rate / 1000.0);
		unsigned n = (unsigned)_captureFrac;
		_captureFrac -= n;
		size_t at = _capture->size();
		_capture->resize(at + n);
		if (n) {
			const bool device = _deviceMixing;
			mixAudio(&(*_capture)[at], n);
			_deviceMixing = device;           // (a capture is no device)
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the speech
static const double kVoiceRate = 22050;        // (measured on the recordings: the rate is set by the original's sound driver)

void Display::mixAudio(int16_t *out, unsigned n) {
	_deviceMixing = true;
	_music.render(out, n);
	for (unsigned i = 0; i < n && _fxActive; i++) {
		size_t p = (size_t)_fxPos;
		if (p >= _fx.size()) {
			_fxActive = false;
			break;
		}
		int v = out[i] + ((int)_fx[p] - 128) * 100;
		out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
		_fxPos += _fxStep;
	}
	const double step = kVoiceRate / Legend::Opl2::Rate;
	for (unsigned i = 0; i < n && _voiceActive; i++) {
		size_t p = (size_t)_voicePos;
		if (p + 1 >= _voice.size()) {
			_voiceActive = false;
			break;
		}
		double f = _voicePos - (double)p;
		int v = out[i] + (int)(((_voice[p] * (1 - f) + _voice[p + 1] * f) - 128.0) * 160.0);
		out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
		_voicePos += step;
	}
}

int Display::playSound(const std::string &file) {
	// realsound_play: the clip (a PC speaker recording, about 16.5 kHz) starts at once and plays while the game goes on
	if (!_musicDevice || !_soundOn)
		return 0;
	Common::Bytes d;
	Legend::RsFile rs;
	if (!_files.load(file, d) || !rs.load(d) || !rs.sampleRate())
		return 0;
	_fx = rs.toPcm8();
	_fxPos = 0;
	_fxStep = rs.sampleRate() / (double)Legend::Opl2::Rate;
	_fxActive = !_fx.empty();
	return 0;
}

bool Display::loadVoc() {
	if (_vocTried)
		return _vocOk;
	_vocTried = true;
	Common::Bytes head, dir;
	if (!_files.exists("XANTH_01.VOC") || !_files.loadPart("XANTH_01.VOC", 0, 2, head) || head.size() < 2)
		return false;
	unsigned count = head[0] | (head[1] << 8);
	_vocOk = _files.loadPart("XANTH_01.VOC", 0, 2 + 4 * (size_t)count, dir) && _voc.load(dir);
	return _vocOk;
}

bool Display::voiceAvailable() {
	return _musicDevice && loadVoc();
}

bool Display::hasVoice(int track) {
	return voiceAvailable() && track >= 0 && _voc.hasTrack((size_t)track);
}

bool Display::playVoice(int track) {
	if (!hasVoice(track))
		return false;
	Common::Bytes b;
	if (!_files.loadPart("XANTH_01.VOC", _voc.trackOffset((size_t)track), _voc.trackSize((size_t)track), b) || b.empty())
		return false;
	b.resize(Legend::VocFile::trimmedSize(&b[0], b.size()));
	if (b.size() < 2)
		return false;
	_voice.swap(b);
	_voicePos = 0;
	_voiceActive = true;
	_voiceEnd = _now + (unsigned)(_voice.size() * 1000.0 / kVoiceRate);
	return true;
}

void Display::stopVoice() {
	_voiceActive = false;
	_voiceEnd = 0;
}

void Display::playVoiceAndWait(int track) {
	if (!playVoice(track))
		return;
	// With a device the samples go to it a little ahead of what is heard, and when the frontend is busy (a mouse that is shaken) they go late: the clock cannot say when the
	// recording is over, the device having been given the last of it can (and what it holds is heard to the end).
	unsigned doneAt = 0;
	const unsigned start = _now, length = (unsigned)(_voice.size() * 1000.0 / kVoiceRate);     // (a device that takes nothing does not keep the game here for ever)
	for (;;) {
		if (!_input)
			break;
		if (_deviceMixing) {
			if (!_voiceActive && !doneAt)
				doneAt = _now ? _now : 1;
			if ((doneAt && _now - doneAt >= 350) || _now - start > length + 5000)
				break;
		} else if (!_voiceActive || _now >= _voiceEnd) {
			break;
		}
		unsigned before = _now;
		InputEvent e = _input->wait(20);
		if (e.type == InputEvent::Click || e.type == InputEvent::Key || e.type == InputEvent::Quit)
			break;                                 // (a click or a key ends the recording)
		if (_now == before && e.type == InputEvent::Timeout)
			passTime(20);                          // (a clock without a frontend; a mouse move that came back at once is no time passing: the recording would end early)
	}
	stopVoice();
}

void Display::playMusic(int entry, bool loop) {
	// play_music_entry?: the tune is the second arrangement (the AdLib one) of tune `entry & 255` of XANTH_<entry >> 8>.MUS
	if (!_musicDevice || !_musicOn || (_musicActive && _musicEntry == entry))
		return;
	char name[16];
	snprintf(name, sizeof(name), "XANTH_%02d.MUS", (entry >> 8) & 0xFF);
	Common::Bytes d, smf;
	Legend::MusFile mus;
	if (!_files.load(name, d) || !mus.load(d))
		return;
	const Legend::MusFile::Record *r = mus.tune((unsigned)entry & 0xFF, 1);
	if (!r || !mus.midi(*r, smf) || !_music.load(smf))
		return;
	_music.start(loop);
	_musicActive = true;
	_musicEntry = entry;
	_musicStart = _now;
}

void Display::fadeOutMusic() {
	if (!_musicActive)
		return;
	const double volume = (_volume > 0 ? _volume : 10) / 10.0;
	const int steps = 20;
	for (int i = 1; i <= steps; i++) {
		_music.setMasterVolume(volume * (steps - i) / steps);
		flameSleep(100);
		if (_flEvent.type == InputEvent::Click || _flEvent.type == InputEvent::Key)
			_flEvent.type = InputEvent::Timeout;        // (the fade is not cut short)
	}
	stopMusic();
	_music.setMasterVolume(volume);
}

void Display::fadeOutMusicAndScreen() {
	// the tune fades out in 20 steps of 50 ms (twice as fast as the original's); the screen fades to black (17 frames of 14 ms) so that it is black just as the tune ends
	if (!_musicActive) {
		fadeScreenOut();
		return;
	}
	const double volume = (_volume > 0 ? _volume : 10) / 10.0;
	const int musicSteps = 20, musicMs = 50, frames = 17, frameMs = 14;
	const int total = musicSteps * musicMs, screenStart = total - frames * frameMs;
	byte from[768], pal[768];
	memcpy(from, _screen.palette, 768);
	int t = 0, step = 0, frame = 0;
	auto screenFrame = [&]() {
		const int level = 0x40 - 4 * frame++;
		for (int i = 0; i < 768; i++)
			pal[i] = (byte)(from[i] * level / 0x40);
		_screen.setPalette(pal);
	};
	while (t < total) {
		flameSleep(frameMs);
		t += frameMs;
		if (_flEvent.type == InputEvent::Click || _flEvent.type == InputEvent::Key)
			_flEvent.type = InputEvent::Timeout;        // (the fade is not cut short)
		const int s = std::min(musicSteps, t / musicMs);
		if (s > step) {
			step = s;
			_music.setMasterVolume(volume * (musicSteps - step) / musicSteps);
		}
		if (t > screenStart && frame < frames)
			screenFrame();
	}
	while (frame < frames)
		screenFrame();
	memset(pal, 0, sizeof(pal));
	_screen.setPalette(pal);
	stopMusic();
	_music.setMasterVolume(volume);
}

void Display::stopMusic() {
	_music.stop();
	_musicActive = false;
	_musicEntry = -1;
}

bool Display::musicReached(int n) const {
	// sub_233D5: the time of the music (sub_23373, in hundredths of a second) is later than the entry of a table of the original (DS:0x836)
	static const unsigned kSync[3] = {200, 740, 1065};
	return !_musicActive || (_now - _musicStart) / 10 > kSync[n];
}

// ---------------------------------------------------------------------------------------------------------------------------------------------- the Legend logo and the credits
void Display::fadeScreenOut() {
	// Screen_FadeOut: the palette times level / 64 for level 64, 60 .. 0, a vertical retrace (about 14 ms) apart, then the palette is reset
	byte from[768], pal[768];
	memcpy(from, _screen.palette, 768);
	for (int level = 0x40; level >= 0; level -= 4) {
		for (int i = 0; i < 768; i++)
			pal[i] = (byte)(from[i] * level / 0x40);
		_screen.setPalette(pal);
		flameSleep(14);
	}
	memset(pal, 0, sizeof(pal));
	_screen.setPalette(pal);
}

void Display::playFrames(const PicFile &pics, int first, int count) {
	for (int i = 0; i < count && !inputPending(); i++) {
		PicImage f;
		if (!pics.decode(first + i, f))
			return;
		drawPicture(_screen, f.x, f.y, &f.pixels[0], f.width, f.height, (f.flags & 0x40) != 0);
		flameSleep(50u * f.delayBase + (unsigned)(_game->_rand() % (50 * f.delayRandom + 1)));
	}
}

void Display::showTitle() {
	NoPointer hidden(*this);
	// show_title (overlay code at 0x3ECB1): the Legend logo. Picture 0x6200 of XANTH_98.PIC holds the palette, 0x6201 the dark background, 0x6202.. the frames of the
	// animation (46, then 10 at 0x6230, then 20 at 0x623A). The palette fades in over 32 steps of 20 ms while the frames load, the frames play, the text colours (241..247)
	// fade out, the last frames play and the screen is black for three seconds. A key or click ends it at any point.
	Common::Bytes d;
	PicFile pics;
	if (!_files.load("XANTH_98.PIC", d) || !pics.load(d))
		return;
	_flEvent.type = InputEvent::Timeout;
	_picNum = -1;
	_frameDrawn = false;
	_screen.clear(0);
	byte pal[768], target[768];
	memset(pal, 0, sizeof(pal));
	memset(target, 0, sizeof(target));
	_screen.setPalette(pal);
	playMusic(0x20A, false);                                   // (the tune goes on after the logo, under the text screen that follows it)
	bool blank = false;                                        // the palette was reset (the final black): no fade out at the end
	PicImage back, palImg;
	if (pics.decode(1, back))
		drawPicture(_screen, back.x, back.y, &back.pixels[0], back.width, back.height, false);
	if (!inputPending()) {
		if (pics.decode(0, palImg) && palImg.hasPalette)
			memcpy(target, palImg.palette, 768);
		int loaded = 0, fade = 0;
		unsigned next = 0;
		std::vector<PicImage> frames(46);
		bool failed = false;
		while (!(loaded >= 46 && fade >= 32) && !inputPending()) {
			if (loaded < 46) {
				if (!pics.decode(0x02 + loaded, frames[loaded])) {
					failed = true;
					break;
				}
				loaded++;
			}
			if (fade < 32) {
				if (_now > next && musicReached(0)) {                  // (the fade-in starts two seconds into the music)
					fade++;
					for (int i = 0; i < 768; i++)
						pal[i] = (byte)(target[i] * fade / 32);
					_screen.setPalette(pal);
					next = _now + 20;
				} else
					flameSleep(5);
			}
		}
		if (inputPending() || failed) {
			_screen.setPalette(pal);
		} else {
			while (!musicReached(1) && !inputPending())
				flameSleep(5);
			for (int i = 0; i < 46 && !inputPending(); i++) {          // (sub_2A022 over the loaded frames)
				const PicImage &f = frames[i];
				drawPicture(_screen, f.x, f.y, &f.pixels[0], f.width, f.height, (f.flags & 0x40) != 0);
				flameSleep(50u * f.delayBase + (unsigned)(_game->_rand() % (50 * f.delayRandom + 1)));
			}
			while (!musicReached(2) && !inputPending())
				flameSleep(5);
			if (!inputPending())
				playFrames(pics, 0x30, 10);
			if (!inputPending()) {
				memcpy(pal, target, 768);
				for (int level = 0x3F; level >= 0; level--) {          // the text colours 241..247 go dark
					for (int i = 0x2D3; i <= 0x2E7; i++)
						pal[i] = (byte)(target[i] * level / 64);
					_screen.setPalette(pal);
					flameSleep(14);
				}
			}
			if (!inputPending())
				playFrames(pics, 0x3A, 20);
			if (!inputPending()) {
				memset(pal, 0, sizeof(pal));                            // Screen__resetPalette, then delay(3000)
				_screen.setPalette(pal);
				blank = true;
				flameSleep(3000);
			}
		}
	}
	if (!blank)
		fadeScreenOut();
	_screen.clear(0);
	_flEvent.type = InputEvent::Timeout;                       // (Events_GetKey takes the key that ended the logo: the copyright follows it)
	showCopyright();                                           // (a key that ends the copyright stays: it skips the rest of the intro, as the pending key of the flames does)
}

void Display::showCopyright() {
	// title_show_copyright: two centred lines in the cutscene font on a black screen (the text colour, palette entry 45, fades in and out in 64 steps of a retrace each with 750 ms
	// between). The lines are text of the original's overlay (XANTH.OVL, the strings that precede the credits), read here so that no game text is part of the sources.
	Common::Bytes ovl;
	std::string lines[2];
	if (!_files.load("XANTH.OVL", ovl))
		return;
	static const char kAnchor[] = "Copyright (c) 1994";
	const size_t n = sizeof(kAnchor) - 1;
	size_t at = std::string::npos;
	for (size_t i = 0; i + n < ovl.size(); i++)
		if (!memcmp(&ovl[i], kAnchor, n)) {
			at = i;
			break;
		}
	if (at == std::string::npos)
		return;
	for (int k = 0; k < 2; k++) {
		while (at < ovl.size() && ovl[at])
			lines[k] += (char)ovl[at++];
		while (at < ovl.size() && !ovl[at])
			at++;
	}
	_screen.clear(0);
	_picNum = -1;
	_frameDrawn = false;
	byte pal[768];
	memset(pal, 0, sizeof(pal));
	_screen.setPalette(pal);
	const Font &font = _ms.font13();
	static const int kY[2] = {0x50, 0x5F};
	for (int k = 0; k < 2; k++)
		font.drawText(_screen, (320 - font.textWidth(lines[k])) / 2, kY[k], lines[k], 45, -1);
	for (int level = 0; level <= 0x3F; level++) {
		pal[45 * 3] = pal[45 * 3 + 1] = pal[45 * 3 + 2] = (byte)level;
		_screen.setPalette(pal);
		flameSleep(14);
		if (inputPending())
			break;
	}
	if (!inputPending())
		flameSleep(750);
	for (int level = 0x3F; level >= 0 && !inputPending(); level--) {
		pal[45 * 3] = pal[45 * 3 + 1] = pal[45 * 3 + 2] = (byte)level;
		_screen.setPalette(pal);
		flameSleep(14);
	}
	_screen.clear(0);
}

namespace {
struct CreditLine {
	int type;                                                  // low byte: 0 title, 1 heading (underlined), 2 name; high byte: the gap before it (see creditsRoll)
	std::string text;
};

// The credits are data of the original's files, not of this source: a table of 6-byte records {type, offset, segment} in the data of the overlay (XANTH.OVL, from the
// string "Legend Entertainment Company's" on) pointing at strings of the overlay itself (segment 0x3182) or of the program's data segment (0x38AF, XANTH.EXE).
bool loadCredits(const Common::GameFiles &files, std::vector<CreditLine> &out) {
	Common::Bytes ovl, exe;
	if (!files.load("XANTH.OVL", ovl) || !files.load("XANTH.EXE", exe))
		return false;
	static const char kAnchor[] = "Legend Entertainment Company's";
	static const char kDsAnchor[] = "Actors";                    // the string at offset 0x15CB of the data segment
	const size_t anchorLen = sizeof(kAnchor) - 1, dsLen = sizeof(kDsAnchor) - 1;
	size_t base = std::string::npos, ds = std::string::npos;
	for (size_t i = 0; i + anchorLen < ovl.size(); i++)
		if (!memcmp(&ovl[i], kAnchor, anchorLen) && ovl[i + anchorLen] == 0) {
			base = i;
			break;
		}
	for (size_t i = 1; i + dsLen < exe.size(); i++)
		if (exe[i - 1] == 0 && !memcmp(&exe[i], kDsAnchor, dsLen) && exe[i + dsLen] == 0 && i >= 0x15CB) {
			ds = i - 0x15CB;
			break;
		}
	if (base == std::string::npos || ds == std::string::npos || base + 0x9B6 > ovl.size())
		return false;
	for (size_t rec = 0x69E; rec < 0x9B6; rec += 6) {
		const byte *r = &ovl[base + rec];
		int type = r[0] | (r[1] << 8), off = r[2] | (r[3] << 8), seg = r[4] | (r[5] << 8);
		const Common::Bytes &from = seg == 0x38AF ? exe : ovl;
		size_t at = (seg == 0x38AF ? ds : base) + off;
		if (at >= from.size())
			return false;
		CreditLine l;
		l.type = type;
		while (at < from.size() && from[at])
			l.text += (char)from[at++];
		out.push_back(l);
	}
	return true;
}
} // namespace

void Display::creditsRoll(unsigned stepMs, int voiceTrack) {
	NoPointer hidden(*this);
	// sub_3F6D0 + sub_3F731: the palette of the flame picture, a 320x200 page in the back buffer that the lines scroll up one pixel per step; each step the window
	// (rows 20..180) of the page is copied to the screen, the page moves up a pixel and the lines that are in the fading zones at the top and the bottom are drawn again.
	std::vector<CreditLine> lines;
	if (!loadCredits(_files, lines))
		return;
	Common::Bytes d;
	PicFile pics;
	byte pal[768];
	memset(pal, 0, sizeof(pal));
	if (_files.load("XANTH_99.PIC", d) && pics.load(d)) {
		PicImage pi;
		if (pics.decode(0x2A, pi) && pi.hasPalette)
			memcpy(pal, pi.palette, 768);
	}
	static const byte kHeadingColours[16] = {0, 63, 60, 58, 56, 55, 53, 52, 50, 49, 46, 45, 43, 42, 40, 39};     // (byte_86712: the colours of headings, bright in the middle)
	_flEvent.type = InputEvent::Timeout;
	_picNum = -1;
	_frameDrawn = false;
	_screen.clear(0);
	_screen.setPalette(pal);
	playMusic(_game->state.v.flag_8532E_sword ? 0x302 : 0x10A, true);
	Surface page(320, 200);
	const Font &font = _ms.font13();
	const int lh = font.lineHeight();
	int scroll = 0xA0;
	unsigned next = 0;
	const unsigned started = _now;
	bool voiceStarted = voiceTrack < 0;
	while (!inputPending() && scroll >= -1860) {
		if (!voiceStarted && _now >= started + 3000) {
			voiceStarted = true;
			if (_game->state.v.voice_on)
				playVoice(voiceTrack);
		}
		if (_now < next) {
			flameSleep(std::min(next - _now, 10u));
			continue;
		}
		scroll--;
		memcpy(_screen.pixels() + 20 * 320, page.pixels() + 20 * 320, 161 * 320);        // (sub_3F652: the window of the page to the screen)
		next = _now + stepMs;
		memmove(page.pixels() + 20 * 320, page.pixels() + 21 * 320, 171 * 320);
		int yp = scroll;
		const int limit = 0xA4 - lh;
		for (size_t i = 0; i < lines.size(); i++) {
			if (yp >= 0xB4)
				break;
			int type = lines[i].type;
			yp += type == 2 ? lh : type == 0x101 ? 0x28 : type == 0x201 ? 0x50 : 0x14;
			int style = type & 0xFF;
			int xp = 0, xEnd = 0;
			auto colourAt = [&](int st, int y) {               // sub_3F606: the colour fades in over the first and last 16 rows of the window
				int k = y - 0x14 < 16 ? y - 0x14 : (0xB4 - y < 16 ? 0xB4 - y : 15);
				if (k < 0)
					k = 0;
				return (byte)(st == 2 ? k : kHeadingColours[k]);
			};
			if (!(yp >= 0x24 && limit >= yp)) {
				const std::string &t = lines[i].text;
				int w = font.textWidth(t);
				size_t dash = t.find(" - ");
				if (dash != std::string::npos)
					xp = font.textWidth(t.substr(dash + 2)) - w + 0xA0;           // (what follows the dash starts at the middle)
				else
					xp = (0x13F - w) / 2;
				xEnd = xp + w;
				if (yp >= 0x14 && yp <= 0xB4)
					font.drawText(page, xp, yp, t, colourAt(style, yp), -1);
			}
			if (style == 1) {                                  // a heading is underlined
				yp += lh;
				if ((yp < 0x24 || yp > 0xA4) && yp >= 0x14 && yp <= 0xB1) {
					byte c = colourAt(2, yp);
					for (int x = xp - 2; x <= xEnd; x++)
						page.put(x, yp + 3, c);
				}
			}
		}
	}
	fadeScreenOut();                                           // sub_3F96D
	stopVoice();
	_screen.clear(0);
	_flEvent.type = InputEvent::Timeout;
}

int Display::chooseCompanion(const int *ids, int count) {
	if (_trace && _trace->companion) {
		int c = _trace->companion(ids, count);
		if (c >= 0 && c < count)
			return ids[c];
	}
	if (!_input)
		return ids[0];
	setCursor(Arrow);
	Common::Bytes d;
	Legend::RgnFile rgn;
	if (!_files.load("XANTH_03.RGN", d) || !rgn.load(d) || rgn.size() < 2)
		return ids[0];
	const std::vector<Legend::RgnFile::Region> &regions = rgn.scene(1).regions;      // (the selection screen is picture 0x301; its regions are in screen coordinates)
	for (;;) {
		InputEvent e = _input->wait();
		if (e.type == InputEvent::Quit)
			return ids[0];
		_mouseX = e.x;
		_mouseY = e.y;
		if (e.type != InputEvent::Click)
			continue;
		for (size_t i = regions.size(); i-- > 0;)
			if (regions[i].contains(e.x, e.y))
				for (int k = 0; k < count; k++)
					if (ids[k] == regions[i].id)
						return ids[k];
	}
}

int Display::other(const char *name, const intptr_t *args, int) {
	if (getenv("XANTH_TRACE"))
		fprintf(stderr, "other %s(%d, %d, %d)\n", name, (int)args[0], (int)args[1], (int)args[2]);
	if (!strcmp(name, "RoomItem_Draw")) {
		// 0x10: everything; 0x20: the compass and the lists; 0x40 (and each of the others, in the normal graphics mode): the room is loaded again and drawn
		if (args[0] == 0x10)
			redrawAll();
		else if (args[0] == 0x20)
			updateCompass();
		if (args[0] == 0x20 && _expanded && _textFlushed) {           // (a text that was shown for good, then the lists drawn again: they replace the grown text window)
			collapseText();
			fillArea(_screen, 51, 129, 314, 148, 23);
			_text.home();
			_turnText.clear();
		}
		if ((args[0] == 0x10 || args[0] == 0x20) && !_expanded)
			drawInventory();
		_picNum = -1;
		if (mapMode()) {                                // (the map instead of the room: no hotspots, no animations and no description)
			drawMap();
		} else {
			popupWindowEvent();
			_game->call_object_handler(_game->state.v.current_room, 0x17);
		}
	} else if (!strcmp(name, "set_room_music")) {
		roomMusic((int)args[0]);
	} else if (!strcmp(name, "game_over_screen")) {
		// a full-screen picture (the letter, the endings): no frame, the picture's own palette; the caller waits for a click and redraws the game
		PicImage img;
		if ((int)args[0] == 0xFFFF) {
			_screen.clear(0);                      // (no picture: a black screen)
			_frameDrawn = false;
			_picNum = -1;
		} else if (MainScreen::loadPicture(_files, (int)args[0], img)) {
			_screen.clear(0);
			if (img.hasPalette)
				_screen.setPalette(img.palette);
			drawPicture(_screen, img.x, img.y, &img.pixels[0], img.width, img.height, false);
			_frameDrawn = false;
			_picNum = -1;
		}
	} else if (!strcmp(name, "sub_3124D")) {
		creditsRoll(50, -1);                            // the credits after the intro (sub_3F97D)
	} else if (!strcmp(name, "sub_31257")) {
		creditsRoll(140, 0x52D);                        // the credits of the ending (sub_3F997: the voice track starts 3 s into the scroll)
	} else if (!strcmp(name, "sub_31301")) {
		return slidingBlocks();                         // the sliding-blocks puzzle (xanth/puzzle_sliding.cpp)
	} else if (!strcmp(name, "sub_29F77")) {
		playSequence((int)args[0], (int)args[1], args[2] != 0);
	} else if (!strcmp(name, "sub_29E46")) {
		// a picture faded in (when args[2] is not -1) and `count` frames from args[0] played after it
		if ((int16)args[2] >= 0) {
			PicImage img;
			if (MainScreen::loadPicture(_files, (int)args[2], img)) {
				_screen.clear(0);
				if (img.hasPalette)
					_screen.setPalette(img.palette);
				drawPicture(_screen, img.x, img.y, &img.pixels[0], img.width, img.height, false);
			}
		}
		playSequence((int)args[0], (int)args[1], false);
	} else if (!strcmp(name, "sub_1EED9")) {
		const intptr_t redraw[5] = {0x10, 0, 0, 0, 0};
		other("RoomItem_Draw", redraw, 5);
	} else if (!strcmp(name, "popup_window_event")) {
		popupWindowEvent();
	} else if (!strcmp(name, "disable_pic_regions")) {
		disablePicRegions((unsigned)args[0], (unsigned)args[1]);
	} else if (!strcmp(name, "setup_pic_regions")) {
		return setupPicRegions((unsigned)args[0], (unsigned)args[1]);
	} else if (!strcmp(name, "MouseCursor_SetSmallArrow")) {
		setCursor(Arrow);
	} else if (!strcmp(name, "MouseCursor_SetTick")) {
		setCursor(Tick);
	} else if (!strcmp(name, "MouseCursor_SetHourglass")) {
		setCursor(Hourglass);
	} else if (!strcmp(name, "sub_2B236")) {
		_ms.toggleCompassArrows(_screen, (unsigned)args[0] ^ _compass);
		_compass = (unsigned)args[0];
	} else if (!strcmp(name, "sub_2A5B4")) {
		_anims.clear();
	} else if (!strcmp(name, "sub_2A386")) {
		for (size_t i = 0; i < _anims.size(); i++) {
			_anims[i].start = 0;
			if (_anims[i].step != 0)
				_anims[i].step = 1;
		}
	} else if (!strcmp(name, "sub_2A333")) {
		startAnimations();
	} else if (!strcmp(name, "sub_2A207")) {
		return addAnimation((int)args[0], (int)args[1], (int8)args[2], (unsigned)args[3]);
	} else if (!strcmp(name, "Screen_FadeOut")) {
		fadeScreenOut();
	} else if (!strcmp(name, "DialogBtn_show")) {
		// the dialog of the Quit command: "Quit?" with the original's default buttons (the only caller)
		static const char *kYesNo[] = {"Yes", "No"};
		return buttonDialog("Quit?", std::vector<std::string>(kYesNo, kYesNo + 2));
	} else if (!strcmp(name, "sub_1EDBC")) {
		gameOverDialog();
	} else if (!strcmp(name, "sub_2F51F")) {
		system(1);                                      // start over
		_game->jumpToMainLoop();
		return 0xFFFF;
	} else if (!strcmp(name, "read_game_state")) {
		// 1 a new game, 2 the Restore dialog, 3 the game kept for Undo
		int did = args[0] == 1 ? system(1) : args[0] == 2 ? system(2) : args[0] == 3 ? system(3) : 0;
		if (did)
			_game->jumpToMainLoop();
		return did ? 0xFFFF : 0;
	} else if (!strcmp(name, "write_game_state")) {
		if (args[0] == 2)
			system(6);                                  // the Save dialog (3 keeps the game for Undo, which the interface does itself)
	} else if (!strcmp(name, "sub_2F14B")) {
		if (system(3))                                  // undo
			_game->jumpToMainLoop();
		return 0xFFFF;
	} else if (!strcmp(name, "sub_2F515")) {
		system(4);                                      // quit
	} else if (!strcmp(name, "sub_31261")) {
		system(5);                                      // the score box of the ending
	} else if (!strcmp(name, "play_scream")) {
		playSound(_game->random_percent(0x32) ? "scream1.rs" : "scream2.rs");
	} else if (!strcmp(name, "sub_58F87")) {
		// the end of the story with the wizard's help: a pause, then the conversation that follows
		putChar(0x0B);
		waitTicksOrClick(5000);
		_game->show_compendium(0x16C, 0x5A03);
	} else if (!strcmp(name, "sub_29608")) {
		// a picture of a scene drawn where the picture says (sub_29608: the last picture of the sword's story, the palette of the picture comes with it)
		PicImage img;
		if (MainScreen::loadPicture(_files, (int)args[0], img)) {
			if (img.hasPalette)
				_screen.setPalette(img.palette);
			drawPicture(_screen, (_frameDrawn ? 51 : 0) + img.x, (_frameDrawn ? 4 : 0) + img.y, &img.pixels[0], img.width, img.height, (img.flags & 0x40) != 0);       // (+ Image_OffsetPos: the picture window's corner)
		}
	} else if (!strcmp(name, "sub_3130B")) {
		return matchsticks(args[0] != 0);                // the matchsticks puzzle (the result: how many figures are solved)
	} else if (!strcmp(name, "sub_312F7")) {
		return pentominoPuzzle();
	} else if (!strcmp(name, "clear_text_area")) {
		_text.clear(_screen);
		_turnText.clear();
	}
	return 0;
}

} // namespace Xanth
