// An interactive Windows front end for the readable engine: shannara_win GAMEDIR PICDIR
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>

#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

#include "frontend/session.h"
#include "shannara/combatview.h"
#include <memory>

GameSession *GameSession::_self = NULL;

static GameSession g_session;
static std::vector<unsigned char> g_rgb(640 * 480 * 3);
static BITMAPINFO g_bmi;
static HMIDIOUT g_midi = NULL;

// Speech and effects: numbered MP3 files in a folder, played through MCI (one alias per id).
class WinSound : public Shannara::Game::SoundHost {
public:
	std::string dir;
	void playSound(int id, int loops) override { start(id, loops == 0); }
	void playVoice(int id) override {
		stopSound(-2);                      // a new line cuts the one that speaks
		start(100000 + id, false, id);
	}
	void stopSound(int id) override {
		for (std::set<int>::iterator it = _open.begin(); it != _open.end();) {
			bool voice = *it >= 100000;
			if (id == -1 || (id == -2 && voice) || *it == id || (voice && id == *it - 100000)) {
				close(*it);
				_open.erase(it++);
			} else
				++it;
		}
	}
	bool voicePlaying() override {
		for (std::set<int>::iterator it = _open.begin(); it != _open.end(); ++it)
			if (*it >= 100000)
				return soundPlaying(*it);
		return false;
	}
	bool soundPlaying(int id) override {
		if (!_open.count(id))
			return false;
		char buf[64];
		mciSendStringA(("status s" + std::to_string(id) + " mode").c_str(), buf, sizeof buf, NULL);
		return std::string(buf) == "playing";
	}
	void setSoundVolume(int id, int vol) override {
		if (_open.count(id))
			mciSendStringA(("setaudio s" + std::to_string(id) + " volume to " + std::to_string(vol * 1000 / 127)).c_str(), NULL, 0, NULL);
	}

private:
	void start(int key, bool loop, int file = -1) {
		if (dir.empty())
			return;
		if (_open.count(key))
			close(key);
		char name[32];
		snprintf(name, sizeof name, "%04d.mp3", file < 0 ? key : file);
		std::string alias = "s" + std::to_string(key);
		if (mciSendStringA(("open \"" + dir + "\\" + name + "\" type mpegvideo alias " + alias).c_str(), NULL, 0, NULL))
			return;
		_open.insert(key);
		mciSendStringA(("play " + alias + (loop ? " repeat" : "")).c_str(), NULL, 0, NULL);
	}
	void close(int key) {
		mciSendStringA(("close s" + std::to_string(key)).c_str(), NULL, 0, NULL);
	}
	std::set<int> _open;
};
static WinSound g_sound;
static std::vector<unsigned char> g_bgr(640 * 480 * 4);

static void show(HWND hwnd, const Shannara::Screen &s) {
	s.surface().toRgb(&g_rgb[0]);
	for (int i = 0; i < 640 * 480; i++) {
		g_bgr[i * 4 + 0] = g_rgb[i * 3 + 2];
		g_bgr[i * 4 + 1] = g_rgb[i * 3 + 1];
		g_bgr[i * 4 + 2] = g_rgb[i * 3 + 0];
		g_bgr[i * 4 + 3] = 0;
	}
	InvalidateRect(hwnd, NULL, FALSE);
}

static void redraw(HWND hwnd) {
	Shannara::Screen s;
	if (g_session.ui().render(s))
		show(hwnd, s);
}

static bool g_modal;           // a box is waiting for its answer: the window keeps painting but the game stands still

// Handles the window until `answered` gives a non-zero value for a click or a key.
template <class F> static int modal(F answered) {
	const bool was = g_modal;
	g_modal = true;
	MSG m;
	while (GetMessage(&m, NULL, 0, 0) > 0) {
		if (m.message == WM_LBUTTONDOWN || m.message == WM_KEYDOWN) {
			if (int a = answered(m)) {
				g_modal = was;
				return a;
			}
		} else
			DispatchMessage(&m);
	}
	exit(0);                              // the window was closed
}

// A choice box over `screen`: a click on a button, the first letter of an item or Esc (the last item).
static int chooseOn(HWND hwnd, Shannara::Screen &screen, Shannara::CombatView &view, const std::string &title, const std::vector<std::string> &items) {
	std::vector<unsigned char> saved(screen.surface().pixels(), screen.surface().pixels() + Shannara::Screen::kWidth * Shannara::Screen::kHeight);
	view.drawChoices(title, items);
	show(hwnd, screen);
	UpdateWindow(hwnd);
	const int answer = modal([&view, &items](const MSG &m) -> int {
		if (m.message == WM_LBUTTONDOWN)
			return view.choiceAt(LOWORD(m.lParam), HIWORD(m.lParam));
		if (m.wParam == VK_ESCAPE)
			return (int)items.size();
		for (size_t i = 0; i < items.size(); i++)
			if (toupper((unsigned char)items[i][0]) == (int)m.wParam)
				return (int)i + 1;
		return 0;
	});
	for (int y = 0; y < Shannara::Screen::kHeight; y++)
		for (int x = 0; x < Shannara::Screen::kWidth; x++)
			screen.surface().put(x, y, saved[(size_t)y * Shannara::Screen::kWidth + x]);
	return answer;
}

// The choice boxes outside a fight (help, the disk menu, quit): over the main screen.
static int chooseOverScreen(HWND hwnd, const std::string &title, const std::vector<std::string> &items) {
	Shannara::Screen s;
	if (!g_session.ui().render(s))
		return 0;
	Shannara::CombatView view(s, g_session.pictures(), false);
	const int k = chooseOn(hwnd, s, view, title, items);
	show(hwnd, s);
	return k;
}

// A choice inside a cutscene: the steps so far play (the game stands still around them), then a click on the frame or an arrow key picks.
static HCURSOR g_choiceCursor;      // the arrow over a video's choice, NULL for the usual pointer

// The original's four arrows (sub_281A4): 16x16 shapes of the DOS mouse (screen mask, then cursor mask) with their hot spots; up, down, left, right.
static HCURSOR choiceCursor(int choice) {
	static HCURSOR cursors[4];
	static const uint32_t kShape[4] = {0xC4674, 0xC46B4, 0xC66DC, 0xC671C};
	static const int kHot[4][2] = {{7, 1}, {7, 14}, {1, 4}, {12, 4}};
	if (choice < 1 || choice > 4)
		return NULL;
	HCURSOR &c = cursors[choice - 1];
	if (!c) {
		BYTE andMask[32 * 4], xorMask[32 * 4];
		memset(andMask, 0xFF, sizeof andMask);
		memset(xorMask, 0, sizeof xorMask);
		Shannara::Game &g = g_session.game();
		for (int y = 0; y < 16; y++) {
			const uint32_t screen = g.rd16(kShape[choice - 1] + 2 * y), cursor = g.rd16(kShape[choice - 1] + 32 + 2 * y);
			andMask[4 * y] = (BYTE)(screen >> 8);
			andMask[4 * y + 1] = (BYTE)screen;
			xorMask[4 * y] = (BYTE)(cursor >> 8);
			xorMask[4 * y + 1] = (BYTE)cursor;
		}
		c = CreateCursor(GetModuleHandle(NULL), kHot[choice - 1][0], kHot[choice - 1][1], 32, 32, andMask, xorMask);
	}
	return c;
}

// The pointer for the mouse where it is now.
static void pointChoice(HWND hwnd, int choice) {
	HCURSOR c = choiceCursor(choice);
	if (c == g_choiceCursor)
		return;
	g_choiceCursor = c;
	if (getenv("SHANNARA_TRACE_CURSOR"))
		fprintf(stderr, "choice pointer %d%s\n", choice, choice && !c ? " (not made)" : "");
	POINT p;
	RECT r;
	GetCursorPos(&p);
	if (WindowFromPoint(p) == hwnd && ScreenToClient(hwnd, &p) && GetClientRect(hwnd, &r) && PtInRect(&r, p))
		SetCursor(c ? c : LoadCursor(NULL, IDC_ARROW));
}

static int cutChoiceOnWindow(HWND hwnd, int mode) {
	const bool was = g_modal;
	g_modal = true;
	Shannara::Interface &ui = g_session.ui();
	ui.cutHold();
	DWORD last = GetTickCount();
	int pick = 0;
	while (!pick) {
		MSG m;
		while (!pick && PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
			if (m.message == WM_QUIT)
				exit(0);
			if (m.message == WM_LBUTTONDOWN) {
				if (ui.cutHeld())
					pick = Shannara::Interface::cutChoiceAt(mode, LOWORD(m.lParam), HIWORD(m.lParam));
				else
					ui.pointerClicked(LOWORD(m.lParam), HIWORD(m.lParam));  // skips the step or moves the conversation on
			} else if (m.message == WM_KEYDOWN) {
				if (ui.cutHeld() && mode == 1)
					pick = m.wParam == VK_UP ? 1 : m.wParam == VK_DOWN ? 2 : 0;
				else if (ui.cutHeld())
					pick = m.wParam == VK_LEFT ? 3 : m.wParam == VK_RIGHT ? 4 : 0;
			} else {
				if (m.message == WM_MOUSEMOVE)
					pointChoice(hwnd, ui.cutHeld() ? Shannara::Interface::cutChoiceAt(mode, LOWORD(m.lParam), HIWORD(m.lParam)) : 0);
				DispatchMessage(&m);
			}
		}
		const DWORD now = GetTickCount();
		if (!pick && now - last >= 30) {
			ui.advance(now - last);
			last = now;
			redraw(hwnd);
		}
		Sleep(5);
	}
	pointChoice(hwnd, 0);
	ui.cutRelease();
	g_modal = was;
	return pick;
}

// One line of a conversation until a click or a key, or the end of its recording (printed text with a pause: at most that long), the speaker's face alive meanwhile. False if it can't be shown.
static bool sayOnWindow(HWND hwnd, const Shannara::Interface::DialogLine &line) {
	Shannara::Screen s;
	if (!line.cut.empty()) {                      // a handler's animation among the lines
		Shannara::Interface &ui = g_session.ui();
		const bool modal = g_modal;
		g_modal = true;
		ui.startLineCut(line.cut);
		for (DWORD at = GetTickCount(); ui.lineCutActive();) {
			MSG m;
			while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
				if (m.message == WM_QUIT)
					exit(0);
				if (m.message == WM_LBUTTONDOWN)
					ui.pointerClicked(LOWORD(m.lParam), HIWORD(m.lParam));
				else
					DispatchMessage(&m);
			}
			const DWORD now = GetTickCount();
			if (now - at >= 30) {
				ui.advance(now - at);
				at = now;
				if (ui.render(s))
					show(hwnd, s);
			}
			Sleep(5);
		}
		g_modal = modal;
		return true;
	}
	if (!g_session.ui().renderDialogLine(s, line))
		return false;
	if (line.voice)
		g_session.game().voice((int)line.voice);
	bool heard = false;
	show(hwnd, s);
	UpdateWindow(hwnd);
	const bool was = g_modal;
	g_modal = true;
	const DWORD began = GetTickCount();
	DWORD last = began;
	for (bool done = false; !done && !(line.pause > 0 && GetTickCount() - began >= (DWORD)line.pause);) {
		MSG m;
		while (!done && PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
			if (m.message == WM_QUIT)
				exit(0);
			if (m.message == WM_LBUTTONDOWN || m.message == WM_KEYDOWN)
				done = true;
			else
				DispatchMessage(&m);
		}
		const DWORD now = GetTickCount();
		if (!done && now - last >= 30) {
			g_session.advanceMusic((now - last) / 1000.0);
			if (g_session.ui().animatePortrait(line, now - last) && g_session.ui().renderDialogLine(s, line))
				show(hwnd, s);
			done = g_session.ui().voiceOver(line, heard);
			last = now;
		}
		Sleep(5);
	}
	g_modal = was;
	if (g_session.game().sound)
		g_session.game().sound->stopSound(-2);
	return true;
}

// A conversation: the lines said so far one at a time (a click or a key goes on), then the topics to pick from.
static int converseOnWindow(HWND hwnd, const std::vector<Shannara::Game::Dialog> &queued, const std::vector<Shannara::Game::Topic> &topics) {
	const std::vector<Shannara::Interface::DialogLine> lines = g_session.ui().linesFor(queued);
	for (size_t i = 0; i < lines.size(); i++)
		sayOnWindow(hwnd, lines[i]);
	std::vector<std::string> items;
	std::vector<bool> said;
	for (size_t i = 0; i < topics.size(); i++) {
		items.push_back(topics[i].text);
		said.push_back(topics[i].said);
	}
	Shannara::Screen s;
	if (!g_session.ui().render(s))
		return (int)topics.size() - 1;
	Shannara::CombatView view(s, g_session.pictures(), false);
	view.drawTopics(items, said);
	show(hwnd, s);
	UpdateWindow(hwnd);
	const int answer = modal([&view, &items](const MSG &m) -> int {
		if (m.message == WM_LBUTTONDOWN)
			return view.choiceAt(LOWORD(m.lParam), HIWORD(m.lParam));
		return m.wParam == VK_ESCAPE ? (int)items.size() : 0;
	});
	return answer - 1;
}

// A fight runs inside the click that starts it: its waits and key reads come here, which shows the screen and lets the window's messages through.
class WinFight : public Shannara::Game::CombatHost {
public:
	HWND hwnd = NULL;
	bool active() const { return _view.get() != NULL; }
	void begin() override {
		_screen.reset(new Shannara::Screen());
		_view.reset(new Shannara::CombatView(*_screen, g_session.pictures()));
		g_session.game().chooser = [this](const std::string &title, const std::vector<std::string> &items) { return chooseOn(hwnd, *_screen, *_view, title, items); };
	}
	void end() override {
		g_session.game().chooser = [this](const std::string &title, const std::vector<std::string> &items) { return chooseOverScreen(hwnd, title, items); };
		_view.reset();
		_screen.reset();
	}
	// The lines of a conversation during the fight, one at a time; a click or a key goes on.
	void say(const std::vector<Shannara::Game::Dialog> &queued) override {
		const std::vector<Shannara::Interface::DialogLine> lines = g_session.ui().linesFor(queued);
		for (size_t i = 0; i < lines.size(); i++)
			sayOnWindow(hwnd, lines[i]);
		if (_screen)                          // (outside a fight the caller draws the screen again)
			show(hwnd, *_screen);
	}
	// The game also draws and waits for events outside a fight (a handler that goes on after a death, say): there is no fight screen then
	void picture(uint32_t id, int x, int y) override { if (_view) _view->picture(id, x, y); }
	void rect(int x1, int y1, int x2, int y2, int color, bool fill) override { if (_view) _view->rect(x1, y1, x2, y2, color, fill); }
	void video(const std::string &file, int frame, int x1, int y1, int x2, int y2) override { if (_view) _view->video(file, frame, x1, y1, x2, y2); }
	void pump(uint32_t ms) override {
		MSG m;
		while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
			if (m.message == WM_QUIT)
				exit(0);
			TranslateMessage(&m);
			DispatchMessage(&m);
		}
		const DWORD now = GetTickCount();
		if (_screen && now - _shown >= 30) {
			_shown = now;
			show(hwnd, *_screen);
			UpdateWindow(hwnd);
		}
		Sleep(ms ? (ms > 500 ? 500 : ms) : 1);
	}

private:
	std::unique_ptr<Shannara::Screen> _screen;
	std::unique_ptr<Shannara::CombatView> _view;
	DWORD _shown = 0;
};
static WinFight g_fight;

// after a click or a key: what the menus asked for
// The tutorial: the recording's pointer and clicks drive the game, with its captions. Space goes on at once, Esc ends it; other input is ignored.
static void playTutorial(HWND hwnd) {
	const std::vector<Shannara::TutorialEvent> events = g_session.beginTutorial();
	if (events.empty())
		return;
	g_modal = true;
	bool quit = false;
	// waits `ms` (or until Space when `skippable`) while the animations and the music go on; false = Esc
	auto pause = [&](DWORD ms, bool skippable, bool animate) -> bool {
		DWORD last = GetTickCount(), spent = 0;
		while (spent < ms) {
			MSG m;
			while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
				if (m.message == WM_QUIT)
					exit(0);
				if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE)
					return false;
				if (m.message == WM_KEYDOWN && m.wParam == VK_SPACE && skippable)
					return true;
				if (m.message != WM_KEYDOWN && m.message != WM_LBUTTONDOWN)
					DispatchMessage(&m);
			}
			Sleep(5);
			const DWORD now = GetTickCount();
			if (now - last >= 30) {
				spent += now - last;
				g_session.advanceMusic((now - last) / 1000.0);
				if (animate) {
					g_session.ui().advance(now - last);
					redraw(hwnd);
				}
				last = now;
			}
		}
		return true;
	};
	redraw(hwnd);
	for (size_t i = 0; !quit && i < events.size(); i++) {
		const Shannara::TutorialEvent &e = events[i];
		quit = !pause((DWORD)e.delay, false, true);
		if (quit)
			break;
		if (e.kind == Shannara::TutorialEvent::Caption) {
			Shannara::Screen s;
			if (g_session.ui().render(s)) {
				Shannara::CombatView view(s, g_session.pictures(), false);
				view.drawCaption(e.x, e.y, e.width, e.text);
				show(hwnd, s);
			}
			quit = !pause((DWORD)(e.text.size() * 50 + 1500), true, false);
			redraw(hwnd);
			continue;
		}
		g_session.ui().pointerMoved(e.x, e.y);
		if (e.kind == Shannara::TutorialEvent::Cancel)
			g_session.ui().rightClicked();
		redraw(hwnd);
		if (e.kind == Shannara::TutorialEvent::Click) {
			Shannara::Screen s;
			if (g_session.ui().render(s)) {
				Shannara::CombatView view(s, g_session.pictures(), false);
				view.drawCaption(e.x + 72 < Shannara::Screen::kWidth ? e.x + 10 : e.x - 70, e.y + 6, 62, "Click");
				show(hwnd, s);
			}
			quit = !pause(350, false, false);
			g_session.ui().pointerClicked(e.x, e.y);
			redraw(hwnd);
		}
	}
	g_session.endTutorial();
	g_modal = false;
}

static void serve(HWND hwnd) {
	if (g_session.game().hostRequest == Shannara::Game::kTutorial) {
		g_session.game().hostRequest = Shannara::Game::kNoRequest;
		playTutorial(hwnd);
		redraw(hwnd);
		return;
	}
	if (!g_session.serveRequest("shannara.sav"))
		DestroyWindow(hwnd);
	else
		redraw(hwnd);
}

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
	if (msg == WM_SETCURSOR && g_choiceCursor && LOWORD(lp) == HTCLIENT) {
		SetCursor(g_choiceCursor);
		return TRUE;
	}
	if (g_modal && (msg == WM_TIMER || msg == WM_MOUSEMOVE))
		return 0;
	if (g_fight.active()) {                        // during a fight the clicks and keys are the fight's
		if (msg == WM_LBUTTONDOWN) {
			g_session.game().combatClick(LOWORD(lp), HIWORD(lp));
			return 0;
		}
		if (msg == WM_CHAR) {
			g_session.game().combatKeys.push_back((uint32_t)wp);      // a attack, d defend, o orders, r run
			return 0;
		}
		if (msg == WM_MOUSEMOVE || msg == WM_TIMER || msg == WM_KEYDOWN)
			return DefWindowProc(hwnd, msg, wp, lp);
	}
	switch (msg) {
	case WM_MOUSEMOVE:
		g_session.ui().pointerMoved(LOWORD(lp), HIWORD(lp));
		redraw(hwnd);
		return 0;
	case WM_TIMER: {
		// by the clock: Windows ticks come less often than asked, and videos and music keep their own time
		static DWORD before = 0;
		const DWORD now = GetTickCount(), passed = before && now - before < 250 ? now - before : 30;
		before = now;
		g_session.ui().advance(passed);
		g_session.advanceMusic(passed / 1000.0);
		redraw(hwnd);
		return 0;
	}
	case WM_KEYDOWN:
		if (wp >= VK_PRIOR && wp <= VK_DOWN) {                 // Page Up/Down, End, Home and the arrows, with the original's key codes
			static const int code[8] = {0x149, 0x151, 0x14F, 0x147, 0x14B, 0x148, 0x14D, 0x150};
			if (g_session.ui().keyPressed(code[wp - VK_PRIOR]))
				serve(hwnd);
			return 0;
		}
		if (wp == VK_F1 || wp == VK_F5 || wp == VK_F6) {      // help, quick save, quick load (the original's keys)
			g_session.ui().keyPressed(wp == VK_F1 ? 0x13B : wp == VK_F5 ? 0x13F : 0x140);
			serve(hwnd);
		} else if (wp == VK_F9 && g_session.loadGame(g_session.lastSlot("shannara.sav")))
			redraw(hwnd);
		return 0;
	case WM_CHAR:                               // H / ? help, Q / Esc quit, S save, R restore
		if (g_session.ui().keyPressed((int)wp))
			serve(hwnd);
		return 0;
	case WM_RBUTTONDOWN:
		g_session.ui().rightClicked();
		redraw(hwnd);
		return 0;
	case WM_LBUTTONDOWN:
		g_session.ui().pointerClicked(LOWORD(lp), HIWORD(lp));
		serve(hwnd);
		return 0;
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC dc = BeginPaint(hwnd, &ps);
		StretchDIBits(dc, 0, 0, 640, 480, 0, 480, 640, -480, &g_bgr[0], &g_bmi, DIB_RGB_COLORS, SRCCOPY);
		EndPaint(hwnd, &ps);
		return 0;
	}
	case WM_DESTROY:
		if (g_midi) {
			midiOutReset(g_midi);
			midiOutClose(g_midi);
		}
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProc(hwnd, msg, wp, lp);
}

static bool isDir(const std::string &path) {
	const DWORD a = GetFileAttributesA(path.c_str());
	return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

/** The folder holding game/ and game_out/pics: the current one or one near it, or near the program. */
static std::string findHome() {
	char exe[MAX_PATH] = "";
	GetModuleFileNameA(NULL, exe, sizeof exe);
	std::string at = exe;
	std::vector<std::string> roots(1, ".");
	for (size_t i; (i = at.find_last_of("\\/")) != std::string::npos;) {
		at.erase(i);
		roots.push_back(at);
	}
	for (size_t i = 0; i < roots.size(); i++) {
		const std::string tries[2] = {roots[i], roots[i] + "/shannara"};
		for (int k = 0; k < 2; k++)
			if (isDir(tries[k] + "/game") && isDir(tries[k] + "/game_out/pics"))
				return tries[k];
	}
	return std::string();
}

int main(int argc, char **argv) {
	std::string game, pics, mp3;
	if (argc >= 3) {
		game = argv[1];
		pics = argv[2];
		mp3 = argc > 3 ? argv[3] : "";
	} else {                  // no folders named: the usual ones; saved games are kept beside them
		const std::string home = findHome();
		if (home.empty() || !SetCurrentDirectoryA(home.c_str())) {
			MessageBoxA(NULL, "Cannot find the folders game and game_out\\pics.\nUsage: shannara_win GAMEDIR PICDIR [MP3DIR]", "Shannara", MB_OK | MB_ICONERROR);
			return 2;
		}
		game = "game";
		pics = "game_out/pics";
		if (isDir("game_out/vocs"))
			mp3 = "game_out/vocs";
	}
	if (!g_session.open(game.c_str(), pics.c_str())) {
		MessageBoxA(NULL, "Cannot start: the data files or fonts could not be read.", "Shannara", MB_OK | MB_ICONERROR);
		return 1;
	}
	if (!getenv("SHANNARA_NOMUSIC") && midiOutOpen(&g_midi, MIDI_MAPPER, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR)       // the music: XMIDI through the system's General MIDI synthesizer
		g_session.music().setSink([](uint32 m) { midiOutShortMsg(g_midi, m); });
	if (!mp3.empty() && !getenv("SHANNARA_NOSOUND")) {            // the folder with the numbered MP3 files
		g_sound.dir = mp3;
		g_session.game().sound = &g_sound;
	}
	memset(&g_bmi, 0, sizeof g_bmi);
	g_bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	g_bmi.bmiHeader.biWidth = 640;
	g_bmi.bmiHeader.biHeight = 480;
	g_bmi.bmiHeader.biPlanes = 1;
	g_bmi.bmiHeader.biBitCount = 32;
	g_bmi.bmiHeader.biCompression = BI_RGB;
	WNDCLASSA wc;
	memset(&wc, 0, sizeof wc);
	wc.lpfnWndProc = proc;
	wc.hInstance = GetModuleHandle(NULL);
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.lpszClassName = "ShannaraWin";
	RegisterClassA(&wc);
	RECT r = {0, 0, 640, 480};
	AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE);
	HWND hwnd = CreateWindowA("ShannaraWin", "Shannara", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, wc.hInstance, NULL);
	g_fight.hwnd = hwnd;
	g_session.game().combatHost = &g_fight;
	g_session.game().fightStepLimit = 0xFFFFFFFFu;        // (a player is there to finish the fight)
	g_session.game().chooser = [hwnd](const std::string &title, const std::vector<std::string> &items) { return chooseOverScreen(hwnd, title, items); };
	g_session.game().converse = [hwnd](const std::vector<Shannara::Game::Dialog> &lines, const std::vector<Shannara::Game::Topic> &topics) {
		return converseOnWindow(hwnd, lines, topics);
	};
	g_session.game().cutChoice = [hwnd](int mode) { return cutChoiceOnWindow(hwnd, mode); };
	redraw(hwnd);
	if (const char *f = getenv("SHANNARA_FIGHT"))          // try a fight at once
		g_session.game().start_encounter_((uint32_t)atoi(f), 0);
	else if (!getenv("SHANNARA_NOINTRO")) {                // the opening, then the new game (Escape passes over it)
		g_session.ui().startIntro();
		redraw(hwnd);
	}
	SetTimer(hwnd, 1, 30, NULL);
	MSG m;
	while (GetMessage(&m, NULL, 0, 0)) {
		TranslateMessage(&m);
		DispatchMessage(&m);
	}
	return 0;
}
