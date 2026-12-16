// A Windows frontend for trying the standalone game: one window (3x the 320x200 screen), the mouse and keyboard as the original uses them.
// Usage: xanth_win32 <game folder>. (An SDL2 frontend is the portable one; this needs nothing but the Windows API.)
#include <windows.h>
#include <mmsystem.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "common/files.h"
#include "xanth/display.h"
#include "xanth/interface.h"

namespace {

const int kScale = 3;

// The music goes to the default wave device in a ring of small buffers that are refilled from the display's music whenever the device has played one (the game is
// one thread: refill() is called from the 50 ms timer that also advances the animations).
class Audio {
public:
	Audio() : _dev(NULL) { memset(_hdr, 0, sizeof(_hdr)); }
	~Audio() { close(); }

	bool open() {
		WAVEFORMATEX f;
		memset(&f, 0, sizeof(f));
		f.wFormatTag = WAVE_FORMAT_PCM;
		f.nChannels = 1;
		f.nSamplesPerSec = 44100;
		f.wBitsPerSample = 16;
		f.nBlockAlign = 2;
		f.nAvgBytesPerSec = 88200;
		if (waveOutOpen(&_dev, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
			_dev = NULL;
			return false;
		}
		for (int i = 0; i < kBuffers; i++) {
			_data[i].assign(kSamples, 0);
			_hdr[i].lpData = (LPSTR)&_data[i][0];
			_hdr[i].dwBufferLength = kSamples * 2;
			waveOutPrepareHeader(_dev, &_hdr[i], sizeof(WAVEHDR));
			_hdr[i].dwFlags |= WHDR_DONE;            // (free to be filled)
		}
		return true;
	}

	void close() {
		if (!_dev)
			return;
		waveOutReset(_dev);
		for (int i = 0; i < kBuffers; i++)
			waveOutUnprepareHeader(_dev, &_hdr[i], sizeof(WAVEHDR));
		waveOutClose(_dev);
		_dev = NULL;
	}

	/** Fills every buffer the device has finished with. */
	void refill(Xanth::Display &display) {
		if (!_dev)
			return;
		for (int i = 0; i < kBuffers; i++)
			if (_hdr[i].dwFlags & WHDR_DONE) {
				display.mixAudio(&_data[i][0], kSamples);
				waveOutWrite(_dev, &_hdr[i], sizeof(WAVEHDR));
			}
	}

private:
	static const int kBuffers = 6, kSamples = 2205;      // 6 buffers of 50 ms
	HWAVEOUT _dev;
	WAVEHDR _hdr[kBuffers];
	std::vector<int16_t> _data[kBuffers];
};

struct App : Xanth::InputSource {
	Audio audio;
	HWND window;
	Xanth::Display *display;
	Xanth::Interface *ui;
	DWORD lastTick;
	bool quit;
	std::vector<unsigned char> rgb;
	std::vector<unsigned> bgra;

	App() : window(NULL), display(NULL), ui(NULL), lastTick(0), quit(false), rgb(320 * 200 * 3), bgra(320 * 200) {}

	void paint(HDC dc) {
		Legend::Surface shown;
		display->render(shown);
		shown.toRgb(&rgb[0]);
		for (int i = 0; i < 320 * 200; i++)
			bgra[i] = ((unsigned)rgb[i * 3] << 16) | ((unsigned)rgb[i * 3 + 1] << 8) | rgb[i * 3 + 2];
		BITMAPINFO bi;
		memset(&bi, 0, sizeof(bi));
		bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bi.bmiHeader.biWidth = 320;
		bi.bmiHeader.biHeight = -200;
		bi.bmiHeader.biPlanes = 1;
		bi.bmiHeader.biBitCount = 32;
		bi.bmiHeader.biCompression = BI_RGB;
		StretchDIBits(dc, 0, 0, 320 * kScale, 200 * kScale, 0, 0, 320, 200, &bgra[0], &bi, DIB_RGB_COLORS, SRCCOPY);
	}

	void repaint() {
		HDC dc = GetDC(window);
		paint(dc);
		ReleaseDC(window, dc);
		lastPaint = GetTickCount();
	}
	DWORD lastPaint = 0;

	/** WM_TIMER is only sent when nothing else waits in the queue, and a moving mouse always has something: the animations, the music and the speech would stop while it moves.
	    Whoever handles the mouse lets the time go on from here, as often as the timer would. */
	void keepGoing() {
		if (GetTickCount() - lastTick >= 20)
			tick();
	}

	void tick() {
		DWORD now = GetTickCount();
		if (lastTick)
			display->advance((unsigned)(now - lastTick));
		lastTick = now;
		audio.refill(*display);
		repaint();
	}

	// the next thing the player does, while the game waits (a conversation, "click to go on")
	virtual bool setReleaseEvents(bool on) {
		release = on;
		return true;
	}
	bool release = false;                                // (the puzzles that drag ask for the button being let go)
	virtual bool setTextEvents(bool on) {
		text = on;
		return true;
	}
	bool text = false;                                   // (a line of text is being typed: the characters come as they are typed, not as the keys that make them)
	static bool isEditingKey(WPARAM vk) {
		return vk == VK_BACK || vk == VK_ESCAPE || vk == VK_RETURN || vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT || vk == VK_RIGHT || vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT ||
			vk == VK_DELETE || vk == VK_TAB || (vk >= VK_F1 && vk <= VK_F12);
	}
	virtual Xanth::InputEvent wait() { return wait(0xFFFFFFFFu); }
	virtual Xanth::InputEvent wait(unsigned ms) {
		Xanth::InputEvent e;
		MSG m;
		DWORD deadline = ms == 0xFFFFFFFFu ? 0 : GetTickCount() + ms;
		if (GetTickCount() - lastPaint >= 16)
			repaint();
		while (!quit && GetMessage(&m, NULL, 0, 0)) {
			if (m.message == WM_MOUSEMOVE || m.message == WM_LBUTTONDOWN || m.message == WM_RBUTTONDOWN) {
				const bool down = m.message != WM_MOUSEMOVE;
				e.type = down ? Xanth::InputEvent::Click : Xanth::InputEvent::Move;
				e.key = down ? (int)(m.wParam & (MK_LBUTTON | MK_RBUTTON)) : 0;      // (the buttons held: 1 left, 2 right, 3 both)
				e.x = (short)LOWORD(m.lParam) / kScale;
				e.y = (short)HIWORD(m.lParam) / kScale;
				display->setMouse(e.x, e.y);
				keepGoing();
				return e;
			}
			if (m.message == WM_LBUTTONUP && release) {
				e.type = Xanth::InputEvent::Release;
				e.x = (short)LOWORD(m.lParam) / kScale;
				e.y = (short)HIWORD(m.lParam) / kScale;
				return e;
			}
			if (text && m.message == WM_KEYDOWN && !isEditingKey(m.wParam)) {
				TranslateMessage(&m);                    // (a letter, digit or sign: it comes back as WM_CHAR)
				continue;
			}
			if (text && m.message == WM_CHAR) {
				if ((m.wParam < 0x20 && m.wParam != 3) || m.wParam >= 0x7F)         // (Ctrl+C is the other way to take back a line)
					continue;
				e.type = Xanth::InputEvent::Key;
				e.key = (int)m.wParam;
				return e;
			}
			if (m.message == WM_SYSKEYDOWN && m.wParam == 'D') {      // (Alt+D: the Delete button of the file dialog)
				e.type = Xanth::InputEvent::Key;
				e.key = 0x120;
				return e;
			}
			if (m.message == WM_KEYDOWN) {
				e.type = Xanth::InputEvent::Key;
				e.key = m.wParam == VK_UP ? 0x148 : m.wParam == VK_DOWN ? 0x150 : m.wParam == VK_RETURN ? 0x0D :
					m.wParam == VK_HOME ? 0x147 : m.wParam == VK_END ? 0x14F : m.wParam == VK_PRIOR ? 0x149 : m.wParam == VK_NEXT ? 0x151 : (int)m.wParam;
				if (release) {                           // (the keys of the puzzles: arrows, Shift-Tab, F1 .. F5)
					e.key = m.wParam == VK_LEFT ? 0x14B : m.wParam == VK_RIGHT ? 0x14D : m.wParam == VK_TAB && GetKeyState(VK_SHIFT) < 0 ? 0x10F : e.key;
					if (m.wParam >= VK_F1 && m.wParam <= VK_F5)
						e.key = 0x13B + (int)(m.wParam - VK_F1);
				}
				return e;
			}
			if (m.message == WM_TIMER) {
				tick();
				if (deadline && (int)(GetTickCount() - deadline) >= 0) {
					e.type = Xanth::InputEvent::Timeout;
					return e;
				}
			}
			else {
				TranslateMessage(&m);
				DispatchMessage(&m);
			}
		}
		e.type = Xanth::InputEvent::Quit;
		return e;
	}
};

App g_app;

LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {
	case WM_DESTROY:
		g_app.quit = true;
		PostQuitMessage(0);
		return 0;
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC dc = BeginPaint(w, &ps);
		g_app.paint(dc);
		EndPaint(w, &ps);
		return 0;
	}
	case WM_MOUSEMOVE:
		g_app.ui->move((short)LOWORD(lp) / kScale, (short)HIWORD(lp) / kScale);
		g_app.keepGoing();
		return 0;
	case WM_LBUTTONDOWN:
		g_app.ui->click((short)LOWORD(lp) / kScale, (short)HIWORD(lp) / kScale);
		g_app.repaint();
		if (g_app.ui->quitRequested())
			DestroyWindow(w);
		return 0;
	case WM_KEYDOWN:
		g_app.ui->key(wp == VK_F1 ? 0x13B : wp == VK_F2 ? 0x13C : wp == VK_F3 ? 0x13D : wp == VK_F4 ? 0x13E : wp == VK_F5 ? 0x13F : wp == VK_F6 ? 0x140 : (int)wp);
		g_app.repaint();
		if (g_app.ui->quitRequested())
			DestroyWindow(w);
		return 0;
	case WM_LBUTTONDBLCLK:
		g_app.ui->doubleClick((short)LOWORD(lp) / kScale, (short)HIWORD(lp) / kScale);
		g_app.repaint();
		return 0;
	case WM_TIMER:
		g_app.tick();
		return 0;
	}
	return DefWindowProc(w, msg, wp, lp);
}

} // namespace

int main(int argc, char **argv) {
	if (argc < 2) {
		printf("usage: xanth_win32 <game folder>\n");
		return 2;
	}
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!gf.setFolder(argv[1]) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("cannot read the game files in %s\n", argv[1]);
		return 1;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("cannot load the interface pictures and fonts\n");
		return 1;
	}
	Xanth::Game game(display, messages, names);
	display.attach(&game);
	game.newGame();
	Xanth::Interface ui(game, display);
	ui.setSaveFiles(&gf);
	g_app.display = &display;
	g_app.ui = &ui;
	display.setInput(&g_app);
	if (!getenv("XANTH_NOMUSIC") && g_app.audio.open())
		display.enableMusic(true);                       // (the AdLib arrangements of the logo, the flames and the credits)
	if (display.voiceAvailable())
		game.state.v.voice_on = 1;                       // (the speech of the CD, when XANTH_01.VOC is there)

	WNDCLASSA wc;
	memset(&wc, 0, sizeof(wc));
	wc.style = CS_DBLCLKS;
	wc.lpfnWndProc = proc;
	wc.hInstance = GetModuleHandle(NULL);
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.lpszClassName = "XanthWin";
	RegisterClassA(&wc);
	RECT r = {0, 0, 320 * kScale, 200 * kScale};
	AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX), FALSE);
	g_app.window = CreateWindowA("XanthWin", "Companions of Xanth", (WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX)) | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
	                             r.right - r.left, r.bottom - r.top, NULL, NULL, wc.hInstance, NULL);
	SetTimer(g_app.window, 1, 50, NULL);
	ShowCursor(FALSE);
	if (!getenv("XANTH_NOINTRO"))
		game.showCutscene(0);                            // show_intro: the Legend logo, the copyright, the flames with the demons' story and the credits (a key or click skips what is on)
	ui.startUp();
	MSG m;
	while (GetMessage(&m, NULL, 0, 0)) {
		TranslateMessage(&m);
		DispatchMessage(&m);
	}
	return 0;
}
