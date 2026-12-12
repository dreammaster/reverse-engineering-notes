/* The opening of Gateway, native (included by gw_run.cpp after the generated declarations).
 *
 * The original shows it before the game proper: GATE.EXE, a small launcher program, plays the title and the story pages of the introduction and then starts
 * GATEMAIN.EXE with the settings it found.  Both programs hold the same library (pictures, fonts, palettes, the screen), so the introduction here runs on the library
 * routines of the game image and only what is GATE.EXE's own is written out: the script of the introduction (show_intro), the word wrap of the story boxes
 * (show_text_dialog) and the small helpers around them.  The story text is not part of this program: it is read from the player's GATE.EXE.
 *
 * Intro::run() leaves the machine in the state of a program that has been running; the caller loads the image again (the DOS EXEC of the original) and starts the game.
 * The names in the comments are those of the routines in GATE.EXE.
 */
#ifndef GW_GAME2

#include <string>
#include <vector>

namespace Intro {

enum {
	kScratch = 0x12000,          // linear address of a free area between the message cache and the first code segment: the picture record, a text buffer, a palette
	kScratchSeg = 0x1200,
	kPictureAt = 0x000, kTextAt = 0x100, kPaletteAt = 0x200,
	kPaletteBytes = 0x300,
	kPaletteInData = 0xFDC,      // the palette of the picture that was loaded last (what the fades work on) in the data segment
	kStoryPages = 18
};

/** the texts of the introduction: the hint line shown at the first key and the story pages, in the order they appear */
struct Script {
	std::string hint;
	std::vector<std::string> pages;
};

/** reads the texts out of the data segment of GATE.EXE: the hint line ("Press <Esc> ...") is followed by the pages, each a string of its own */
static bool loadScript(const std::string &gameFolder, Script &script) {
	Common::Bytes exe;
	if (!readAll((gameFolder + "/GATE.EXE").c_str(), exe))
		return false;
	static const char kHintStart[] = "Press <Esc>";
	size_t at = 0;
	const size_t keyLength = sizeof kHintStart - 1;
	for (; at + keyLength <= exe.size(); at++)
		if (!::memcmp(&exe[at], kHintStart, keyLength))
			break;
	if (at + keyLength > exe.size())
		return false;
	std::vector<std::string> strings;
	while (at < exe.size() && strings.size() < kStoryPages + 1) {
		size_t end = at;
		while (end < exe.size() && exe[end])
			end++;
		if (end > at)
			strings.push_back(std::string((const char *)&exe[at], end - at));
		at = end + 1;
	}
	if (strings.size() < kStoryPages + 1)
		return false;
	script.hint = strings[0];
	script.pages.assign(strings.begin() + 1, strings.end());
	return true;
}

class Show {
public:
	explicit Show(const Script &s) : _script(s), _hintShown(false) {}

	/** plays the introduction; it ends when the story is over or the player leaves it with Esc or the right button */
	void run();

private:
	const Script &_script;
	bool _hintShown;          // word_2D4DE of GATE.EXE: a key other than Esc has been pressed, the hint about Esc is on the screen

	static uint8_t *dataPalette() { return GW::at(GW::kDataSeg * 16u + kPaletteInData); }
	static uint8_t *scratch(int at) { return GW::at(kScratch + at); }
	static int section() { return (int16_t)(uint16_t)word_C8EEE; }
	static int screenWidth() { return (uint16_t)word_4DA7A; }
	static int screenHeight() { return (uint16_t)word_4DA7E; }
	/** testing: GW_INTRO_SHOTS=<folder> saves the screen at the main steps of the introduction (a picture that has been drawn, a page, before its pause) */
	static void snapshot() {
		static const char *dir = getenv("GW_INTRO_SHOTS");
		static int count = 0;
		if (dir) {
			char path[512];
			snprintf(path, sizeof path, "%s/intro%03d.ppm", dir, count++);
			hwSavePPM(path);
		}
	}
	static uint32_t clockMs() { return (uint32_t)(uintptr_t)_clock(); }
	static bool keyPending() { return (Events_isKeyPending() & 0xFFFF) != 0; }
	static int mouseButtons() { return (int)(get_mouse_buttons() & 0xFFFF); }
	static int getKey() {
		const intptr_t none[1] = {0};
		return (int)(GW::hostCall("get_keypress", none, 0) & 0xFFFF);
	}
	static void setSection(int mode) {
		const intptr_t args[1] = {mode};
		GW::hostCall("init_graphics", args, 1);
	}
	static void putString(const std::string &s) {
		::memcpy(scratch(kTextAt), s.c_str(), s.size() + 1);
	}
	/** Screen_setEGAPalette with a palette of 0x300 bytes: from the scratch area, or the data segment's one */
	static void showPalette(const uint8_t *palette) {
		::memcpy(scratch(kPaletteAt), palette, kPaletteBytes);
		const intptr_t args[2] = {kPaletteAt, kScratchSeg};
		GW::hostCall("Screen_setEGAPalette", args, 2);
	}
	static void showDataPalette() {
		const intptr_t args[2] = {kPaletteInData, (intptr_t)GW::kDataSeg};
		GW::hostCall("Screen_setEGAPalette", args, 2);
	}
	static void setColour(int index, int value) {          // a colour of the palette in the data segment (the three components)
		uint8_t *p = dataPalette() + 3 * index;
		p[0] = p[1] = p[2] = (uint8_t)value;
	}

	/** `delay`: waits that many milliseconds, or until a key is pending or a mouse button is down */
	static void delay(unsigned ms) {
		const uint32_t end = clockMs() + ms;
		while ((int32_t)(clockMs() - end) < 0) {
			if (keyPending() || mouseButtons())
				break;
			if (GW::hostUI())          // (the window gets its time: the original spins here, which is all that DOS has to do)
				GW::hostUI()->pump(true);
		}
	}
	/** `sub_102B8`: looks at the keyboard and the mouse; true when the player wants to leave (Esc, or the right button).  A first key of any other kind brings up the hint. */
	bool leaveRequested();
	/** `sub_103E2`: a picture that fades in from black */
	static void fadeInPicture(int id);
	/** `show_text_dialog`: a grey box with a text that is wrapped to the box, then a pause as long as the text takes to read */
	void textBox(int left, int top, int right, const std::string &text);
	/** the wrap of the text: walks over the words the way the box does; with draw set the words are written, the result is the bottom of the text */
	static int wrap(int left, int top, int right, const std::string &text, bool draw);
	/** `show_legend_title`: the logo of the company in the first video mode; false when a key cut it short */
	void legendTitle();
	/** `sub_11092`: a colour of the title picture (15 + n) fades in, one line of the title at a time */
	void fadeInColour(int n);
	/** `sub_110ED`: the last colour of the title picture (23) fades in */
	static void fadeInLastColour();
	void title(bool &leave);
	void story(bool &leave);
};

bool Show::leaveRequested() {
	if (keyPending()) {
		const int key = getKey();
		if (key == 3 || key == 0x1B)          // (Ctrl-C ends the original at once; Esc goes on to the game)
			return true;
		if (_hintShown)
			return false;
		_hintShown = true;
		Font_LoadFont(1);
		Font_setColor((uint16_t)word_4DA90, 0xFFFF);
		putString(_script.hint);
		const int width = (int16_t)Font_stringWidth(kTextAt, kScratchSeg);
		const int lineHeight = (int16_t)font_get_line_spacing();
		const int spare = screenWidth() - width;
		Font_setPosition((spare - (spare < 0 ? -1 : 0)) >> 1, screenHeight() - lineHeight - 1);
		Font_writeString(kTextAt, kScratchSeg);
		if (section() != 3) {
			delay(0xDAC);
			Events_checkKeypress();
		}
		return false;
	}
	return (mouseButtons() & 2) != 0;
}

void Show::fadeInPicture(int id) {
	Screen_fadeOut();
	Image_Init(kPictureAt, kScratchSeg);
	Image_load(kPictureAt, kScratchSeg, id, 0);
	uint8_t black[kPaletteBytes] = {0};
	showPalette(black);
	Image_draw(kPictureAt, kScratchSeg);
	Image_Free(kPictureAt, kScratchSeg);
	for (int step = 0; step < 0x40; step += 4) {
		uint8_t shade[kPaletteBytes];
		for (int i = 0; i < kPaletteBytes; i++) {
			const int v = (int8_t)dataPalette()[i] * step;
			shade[i] = (uint8_t)(v < 0 ? -((-v) >> 6) : v >> 6);
		}
		showPalette(shade);
	}
	showDataPalette();
	snapshot();
}

int Show::wrap(int left, int top, int right, const std::string &text, bool draw) {
	int x = left, y = top;
	const char *p = text.c_str();
	while (*p) {
		std::string word;
		while (*p && *p != ' ' && *p != '\n')
			word += *p++;
		putString(word);
		const int width = (int16_t)Font_stringWidth(kTextAt, kScratchSeg);
		if (x + width > right) {
			x = left;
			y += (int16_t)font_get_line_spacing();
		}
		if (draw) {
			Font_setPosition(x, y);
			Font_writeString(kTextAt, kScratchSeg);
		}
		x += width;
		if (*p == '\n') {
			x = left;
			y += (int16_t)font_get_line_spacing();
			p++;
		} else if (*p == ' ') {
			x += (int16_t)Font_charWidth(' ');
			while (*p == ' ')
				p++;
		}
	}
	return y + (int16_t)font_get_line_spacing() - 2;
}

void Show::textBox(int left, int top, int right, const std::string &text) {
	Font_LoadFont(5);
	Font_setColor((uint16_t)word_4DA88, 0xFFFF);
	left += 5;
	top += 5;
	right -= 5;
	int bottom = wrap(left, top, right, text, false);
	if (bottom > 0xB9) {          // (a text that is too long for the picture moves the box up)
		top -= bottom - 0xB9;
		bottom = 0xB9;
	}
	frameRect(left - 5, top - 5, right + 5, bottom + 5, 4);
	wrap(left, top, right, text, true);
	snapshot();
	delay((unsigned)((text.size() * 0x2D + 0x7D0) & 0xFFFF));
}

void Show::fadeInColour(int n) {
	if (keyPending())
		return;
	for (int v = 0; v <= 0x3F; v++) {
		dataPalette()[3 * n + 0x2D] = (uint8_t)v;
		showDataPalette();
	}
	delay(0x1F4);
}

void Show::fadeInLastColour() {
	for (int v = 0; v < 0x40; v++) {
		setColour(23, v);
		showDataPalette();
	}
}

void Show::legendTitle() {
	for (int i = 0; i < 0x2D; i++)
		dataPalette()[i] = 0x3F;
	Screen_fadeIn();
	delay(0xFA);
	Image_display(0x8101, 1);
	snapshot();
	for (int v = 0x3F; v >= 0; v--) {
		setColour(1, v);
		showDataPalette();
	}
	snapshot();
	delay(0x7D0);
	if (keyPending())
		return;
	for (int v = 0; v <= 0x3F; v++) {
		setColour(1, v);
		showDataPalette();
	}
	delay(0x1F4);
	if (keyPending())
		return;
	Image_display(0x8100, 1);
	for (int v = 0x3F; v >= 0; v--) {
		setColour(2, v);
		showDataPalette();
	}
	delay(0x7D0);
	if (keyPending())
		return;
	for (int v = 0x3F; v >= 0; v--) {
		setColour(3, v);
		showDataPalette();
	}
	delay(0x7D0);
}

/** the title picture of the story: its lines appear one by one */
void Show::title(bool &leave) {
	Screen_fadeOut();
	setSection(3);
	Screen_Clear();
	Image_display(0x3000, 1);
	snapshot();
	if (!_hintShown && leaveRequested()) { leave = true; return; }
	delay(0x3E8);
	if (!_hintShown && leaveRequested()) { leave = true; return; }
	static const int kLines[7] = {1, 6, 4, 7, 2, 5, 3};
	for (int i = 0; i < 7; i++) {
		fadeInColour(kLines[i]);
		if (!_hintShown && leaveRequested()) { leave = true; return; }
	}
	if (!keyPending())
		sub_26BA2(0x3001, 0x1A);
	if (!keyPending()) {
		Image_display(0x301B, 1);
		delay(0x3E8);
	}
	snapshot();
	if (!keyPending()) {
		fadeInLastColour();
		snapshot();
		delay(0xBB8);
	}
	_hintShown = true;          // (from here on the first key does not bring up the hint)
	if (leaveRequested())
		leave = true;
}

void Show::story(bool &leave) {
	size_t next = 0;
#define STEP_CHECK() do { if (leaveRequested()) { leave = true; return; } } while (0)
#define PAGE(l, t, r) do { textBox(l, t, r, _script.pages[next++]); STEP_CHECK(); } while (0)
	fadeInPicture(0x3105);
	delay(0x3E8);
	STEP_CHECK();
	PAGE(0x0A, 0x78, 0x136);
	Image_display(0x3105, 0);
	sub_26BA2(0x3106, 0x1A);
	delay(0x3E8);
	STEP_CHECK();
	PAGE(0x0A, 0x64, 0xB4);
	fadeInPicture(0x3100);
	delay(0x3E8);
	PAGE(0x0A, 0x0A, 0xA0);
	Image_display(0x3100, 0);
	PAGE(0x0A, 0x0A, 0x136);
	fadeInPicture(0x3101);
	delay(0x7D0);
	PAGE(0xA0, 0x0A, 0x136);
	fadeInPicture(0x3102);
	delay(0x7D0);
	PAGE(0xB4, 0x0A, 0x136);
	Image_display(0x3102, 0);
	PAGE(0xB4, 0x0A, 0x136);
	sub_26A62(0x332A, 0x332B, 0x25);
	STEP_CHECK();
	sub_26A62(0x3221, 0x323D, 0x2A);
	delay(0x3E8);
	PAGE(0x82, 0x0A, 0x136);
	Image_display(0x3221, 0);
	PAGE(0x8C, 0x0A, 0x136);
	Image_display(0x3221, 0);
	PAGE(0x8C, 0x0A, 0x136);
	Image_display(0x3221, 0);
	PAGE(0x8C, 0x0A, 0x136);
	fadeInPicture(0x3103);
	delay(0x3E8);
	STEP_CHECK();
	PAGE(0x0A, 0x0A, 0x8C);
	fadeInPicture(0x3104);
	PAGE(0x3C, 0x78, 0x136);
	Image_display(0x3104, 0);
	PAGE(0x8C, 0x78, 0x136);
	fadeInPicture(0x3200);
	delay(0x3E8);
	STEP_CHECK();
	PAGE(0x78, 0x0A, 0x136);
	sub_26A62(0x3200, 0x3201, 0x20);
	sub_26A62(0x3221, 0x3222, 0x1B);
	sub_26A62(0x3300, 0x3301, 0x29);
	delay(0x7D0);
	STEP_CHECK();
	fadeInPicture(0x3A04);
	delay(0x7D0);
	STEP_CHECK();
	PAGE(0x0A, 0x64, 0xA0);
	fadeInPicture(0x332A);
	delay(0x3E8);
	STEP_CHECK();
	PAGE(0x0A, 0x0A, 0x136);
	Image_display(0x332A, 0);
	PAGE(0x0A, 0x0A, 0x136);
#undef PAGE
#undef STEP_CHECK
}

void Show::run() {
	bool leave = false;
	legendTitle();          // (the first video mode: the logo of the company)
	if (leaveRequested())
		leave = true;
	if (!leave)
		title(leave);
	if (!leave)
		story(leave);
	Screen_fadeOut();
	sub_238B2();          // (takes the keys that are still waiting)
	// (GATE.EXE then puts the first video mode back and shows a white screen with a picture for the moments GATEMAIN.EXE needs to load; here the game starts at once)
}

/** the start of the program that shows the introduction: the library as the game's own start sets it up (the video mode, the fonts) */
static void startUp() {
	const intptr_t none[1] = {0};
	GW::hostCall("init_memory", none, 0);
	set_filename_prefix(0x38F6, GW::kDataSeg);
	graphics_init(258);
	Windows_Reset();
	Font_init();
	// the sound device, from the settings that the game is started with (gw.bat: "9 2 816"); GATE.EXE finds them itself
	_soundMode = 9;
	word_C85A6 = 2;
	word_C85A8 = 816;
	Sound_selectDevice(9, 2, 816);
}

/** the music of the introduction: track 1 of music file 4, at full volume (show_intro sets the variables of the sound driver and calls sub_18E06) */
static void startMusic() {
	const intptr_t sixteen[1] = {0x10};
	word_C8580 = 0x401;
	word_C857C = 0x7F;
	word_C857E = 1;
	word_C856E = 0;
	word_C8578 = (uint16_t)GW::hostCall("get_largest_free_block_2", sixteen, 1);
	Sound_loadAndStartTrack();
}

/** the whole introduction on a machine that has just been loaded; false when GATE.EXE is not there to take the text from */
static bool run(const std::string &gameFolder) {
	Script script;
	if (!loadScript(gameFolder, script)) {
		fprintf(stderr, "the introduction needs GATE.EXE in the game folder (%s)\n", gameFolder.c_str());
		return false;
	}
	startUp();
	startMusic();
	Show(script).run();
	Sound_stopTrack();
	return true;
}

}  // namespace Intro

#endif
