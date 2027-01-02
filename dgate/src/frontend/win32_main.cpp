// The game in a window: dgate_win [GAMEFOLDER [SAVEGAME]]
// Without a folder it looks for the game next to the program, in game/DGATE and in the current folder.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>

#include <cstring>
#include <deque>
#include <fstream>
#include <iterator>
#include <vector>

#include "dgate/game.h"
#include "frontend/audio.h"
#include "frontend/savefolder.h"

using namespace DGate;

namespace {

/** The keys that aren't characters. */
int keyCode(WPARAM key) {
	switch (key) {
	case VK_LEFT: return kKeyLeft;
	case VK_RIGHT: return kKeyRight;
	case VK_UP: return kKeyUp;
	case VK_DOWN: return kKeyDown;
	case VK_HOME: return kKeyHome;
	case VK_END: return kKeyEnd;
	case VK_PRIOR: return kKeyPageUp;
	case VK_NEXT: return kKeyPageDown;
	case VK_INSERT: return kKeyInsert;
	case VK_DELETE: return kKeyDelete;
	default: return key >= VK_F1 && key <= VK_F10 ? kKeyF1 + (int)(key - VK_F1) : 0;
	}
}

/** Plays an Audio with the first sound card and MIDI synthesizer of the system, from a thread of its own. */
class SoundDevice {
public:
	SoundDevice() : _wave(nullptr), _midi(nullptr), _thread(nullptr), _stop(false) { InitializeCriticalSection(&_lock); }
	~SoundDevice() {
		if (_thread) {
			_stop = true;
			WaitForSingleObject(_thread, INFINITE);
			CloseHandle(_thread);
		}
		if (_wave) {
			waveOutReset(_wave);
			for (WAVEHDR &h : _heads)
				waveOutUnprepareHeader(_wave, &h, sizeof(h));
			waveOutClose(_wave);
		}
		if (_midi) {
			midiOutReset(_midi);
			midiOutClose(_midi);
		}
		DeleteCriticalSection(&_lock);
	}
	void open(const std::string &folder) {
		if (!audio.open(folder))
			return;
		WAVEFORMATEX f = {WAVE_FORMAT_PCM, 1, Audio::kRate, Audio::kRate * 2, 2, 16, 0};
		if (waveOutOpen(&_wave, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
			_wave = nullptr;
		for (int i = 0; _wave && i < kBuffers; i++) {
			memset(&_heads[i], 0, sizeof(_heads[i]));
			_heads[i].lpData = (LPSTR)_samples[i];
			_heads[i].dwBufferLength = sizeof(_samples[i]);
			waveOutPrepareHeader(_wave, &_heads[i], sizeof(_heads[i]));
			_heads[i].dwFlags |= WHDR_DONE;
		}
		if (midiOutOpen(&_midi, MIDI_MAPPER, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
			_midi = nullptr;
		audio.setSink([this](uint32 m) {
			if (_midi)
				midiOutShortMsg(_midi, m);
		});
		_thread = CreateThread(nullptr, 0, run, this, 0, nullptr);
	}
	bool canPlay(Host::Output what) const { return what == Host::kMusic ? _midi != nullptr : _wave != nullptr; }

	/** Audio, as long as the lock is held. */
	class Use {
	public:
		explicit Use(SoundDevice &d) : _d(d) { EnterCriticalSection(&_d._lock); }
		~Use() { LeaveCriticalSection(&_d._lock); }
		Audio *operator->() { return &_d.audio; }
	private:
		SoundDevice &_d;
	};

private:
	enum { kBuffers = 4, kSamples = Audio::kRate / 50 };
	static DWORD WINAPI run(void *p) {
		SoundDevice &d = *(SoundDevice *)p;
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
		int next = 0;
		for (DWORD last = timeGetTime(); !d._stop; Sleep(4)) {
			Use audio(d);
			const DWORD now = timeGetTime();
			audio->advanceMusic((now - last) / 1000.0);
			last = now;
			for (; d._wave && (d._heads[next].dwFlags & WHDR_DONE); next = (next + 1) % kBuffers) {
				audio->mix(d._samples[next], kSamples);
				waveOutWrite(d._wave, &d._heads[next], sizeof(WAVEHDR));
			}
		}
		return 0;
	}

	Audio audio;
	HWAVEOUT _wave;
	HMIDIOUT _midi;
	WAVEHDR _heads[kBuffers];
	int16 _samples[kBuffers][kSamples];
	HANDLE _thread;
	CRITICAL_SECTION _lock;
	volatile bool _stop;
};

class WindowHost : public Host {
public:
	typedef SoundDevice::Use Sound;
	SoundDevice sound;
	bool canPlay(Output what) override { return sound.canPlay(what); }
	void playSound(int id, bool loop) override { Sound(sound)->playSound(id, loop); }
	void stopSound(int id) override { Sound(sound)->stopSound(id); }
	bool isSoundPlaying(int id) override { return Sound(sound)->isSoundPlaying(id); }
	void setSoundVolume(int id, int volume) override { Sound(sound)->setSoundVolume(id, volume); }
	bool hasVoice(int id) override { return Sound(sound)->hasVoice(id); }
	bool playVoice(int id) override { return Sound(sound)->playVoice(id); }
	void stopVoice() override { Sound(sound)->stopVoice(); }
	bool isVoicePlaying() override { return Sound(sound)->isVoicePlaying(); }
	bool isVoiceSilent() override { return Sound(sound)->isVoiceSilent(); }
	void playMusic(int tune) override { Sound(sound)->playMusic(tune); }
	void setMusicVolume(int volume) override { Sound(sound)->setMusicVolume(volume); }
	bool isMusicPlaying() override { return Sound(sound)->isMusicPlaying(); }

	WindowHost() : _window(nullptr), _pixels(Screen::kWidth * Screen::kHeight), _pointer(nullptr), _x(320), _y(240), _screenWidth(Screen::kWidth), _screenHeight(Screen::kHeight) {
		memset(&_info, 0, sizeof(_info));
		_info.head.biSize = sizeof(_info.head);
		_info.head.biWidth = Screen::kWidth;
		_info.head.biHeight = -Screen::kHeight;
		_info.head.biPlanes = 1;
		_info.head.biBitCount = 8;
		_self = this;
	}

	std::vector<int> saves() override { return folder.list(); }
	bool readSave(int number, Common::Bytes &data) override { return folder.read(number, data); }
	bool writeSave(int number, const Common::Bytes &data) override { return folder.write(number, data); }
	void deleteSave(int number) override { folder.remove(number); }
	SaveFolder folder;
	void movePointer(int x, int y) override {
		_x = x;
		_y = y;
		InvalidateRect(_window, nullptr, FALSE);
	}

	/** Where the pointer is before the mouse is moved. */
	void start(int x, int y) { _x = x, _y = y; }

	bool open() {
		WNDCLASSA c;
		memset(&c, 0, sizeof(c));
		c.lpfnWndProc = procedure;
		c.hInstance = GetModuleHandle(nullptr);
		c.lpszClassName = "DeathGate";
		c.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
		c.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
		RegisterClassA(&c);
		RECT r = {0, 0, Screen::kWidth, Screen::kHeight};
		// twice as large if there is room for it
		if (GetSystemMetrics(SM_CXSCREEN) > 2 * Screen::kWidth && GetSystemMetrics(SM_CYSCREEN) > 2 * Screen::kHeight + 100)
			r.right *= 2, r.bottom *= 2;
		AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
		_window = CreateWindowA("DeathGate", "Death Gate", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, c.hInstance, nullptr);
		if (!_window)
			return false;
		ShowWindow(_window, SW_SHOW);
		return true;
	}

	uint32 time() override { return (uint32)timeGetTime(); }

	void sleep(uint32 ms) override {
		// a message ends it at once
		if (_events.empty())
			MsgWaitForMultipleObjects(0, nullptr, FALSE, ms, QS_ALLINPUT);
	}

	Event nextEvent() override {
		MSG m;
		while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) {
			TranslateMessage(&m);
			DispatchMessageA(&m);
		}
		if (_events.empty())
			return Event();
		const Event e = _events.front();
		// closing the window is said again each time, until the game has ended
		if (e.type != Event::kQuit)
			_events.pop_front();
		return e;
	}

	void show(const Screen &screen, const Pointer *pointer) override {
		const Legend::Surface &s = screen.surface();
		memcpy(&_pixels[0], s.pixels(), (size_t)s.width() * s.height());
		_info.head.biWidth = s.width();
		_info.head.biHeight = -s.height();
		for (int i = 0; i < 256; i++) {
			const byte *p = screen.shownPalette() + i * 3;
			_info.colors[i].rgbRed = (byte)(p[0] << 2 | p[0] >> 4);
			_info.colors[i].rgbGreen = (byte)(p[1] << 2 | p[1] >> 4);
			_info.colors[i].rgbBlue = (byte)(p[2] << 2 | p[2] >> 4);
		}
		_pointer = pointer;
		InvalidateRect(_window, nullptr, FALSE);
		UpdateWindow(_window);
	}

private:
	/** Where the picture is in the window: as large as possible, 4 : 3. */
	RECT place() const {
		RECT r;
		GetClientRect(_window, &r);
		int w = r.right, h = r.bottom;
		if (w * 3 > h * 4)
			w = h * 4 / 3;
		else
			h = w * 3 / 4;
		const RECT out = {(r.right - w) / 2, (r.bottom - h) / 2, (r.right - w) / 2 + std::max(w, 1), (r.bottom - h) / 2 + std::max(h, 1)};
		return out;
	}

	void paint() {
		PAINTSTRUCT p;
		HDC dc = BeginPaint(_window, &p);
		std::vector<byte> image = _pixels;
		const int width = _info.head.biWidth, height = -_info.head.biHeight, left = _x * width / _screenWidth - (_pointer ? _pointer->x : 0), top = _y * height / _screenHeight - (_pointer ? _pointer->y : 0);
		for (int y = 0; _pointer && y < 16 && top + y < height; y++) {
			for (int x = 0; x < 16 && left + x < width; x++) {
				if (left + x >= 0 && top + y >= 0 && !(_pointer->mask[y] >> (15 - x) & 1))
					image[(size_t)((top + y) * width + left + x)] = (byte)(_pointer->image[y] >> (15 - x) & 1 ? Screen::kPointer : 0);
			}
		}
		const RECT r = place();
		SetStretchBltMode(dc, COLORONCOLOR);
		StretchDIBits(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, 0, 0, width, height, &image[0], (const BITMAPINFO *)&_info, DIB_RGB_COLORS,
			SRCCOPY);
		ExcludeClipRect(dc, r.left, r.top, r.right, r.bottom);
		FillRect(dc, &p.rcPaint, (HBRUSH)GetStockObject(BLACK_BRUSH));
		EndPaint(_window, &p);
	}

	void mouse(Event::Type type, LPARAM where, int button) {
		const RECT r = place();
		_x = std::max(0, std::min<int>(_screenWidth - 1, (GET_X_LPARAM(where) - r.left) * _screenWidth / (r.right - r.left)));
		_y = std::max(0, std::min<int>(_screenHeight - 1, (GET_Y_LPARAM(where) - r.top) * _screenHeight / (r.bottom - r.top)));
		_events.push_back(Event(type, _x, _y, button));
		if (type == Event::kPress)
			SetCapture(_window);
		else if (type == Event::kRelease)
			ReleaseCapture();
		InvalidateRect(_window, nullptr, FALSE);
	}

	static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM w, LPARAM l) {
		WindowHost &h = *_self;
		if (!h._window)
			h._window = window;
		switch (message) {
		case WM_PAINT:
			h.paint();
			return 0;
		case WM_ERASEBKGND:
			return 1;
		case WM_CLOSE:
			h._events.push_back(Event(Event::kQuit));
			return 0;
		case WM_MOUSEMOVE:
			h.mouse(Event::kMove, l, 0);
			return 0;
		case WM_LBUTTONDOWN:
		case WM_RBUTTONDOWN:
			h.mouse(Event::kPress, l, message == WM_LBUTTONDOWN ? Event::kLeft : Event::kRight);
			return 0;
		case WM_LBUTTONUP:
		case WM_RBUTTONUP:
			h.mouse(Event::kRelease, l, message == WM_LBUTTONUP ? Event::kLeft : Event::kRight);
			return 0;
		case WM_SETCURSOR:
			// the game draws its own
			if (LOWORD(l) == HTCLIENT) {
				SetCursor(nullptr);
				return 1;
			}
			break;
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
			if (const int key = keyCode(w)) {
				h._events.push_back(Event(Event::kKey, key));
				return 0;
			}
			break;
		case WM_CHAR:
			h._events.push_back(Event(Event::kKey, (int)(w & 255)));
			return 0;
		default:
			break;
		}
		return DefWindowProcA(window, message, w, l);
	}

	static WindowHost *_self;
	HWND _window;
	struct {
		BITMAPINFOHEADER head;
		RGBQUAD colors[256];
	} _info;
	std::vector<byte> _pixels;
	const Pointer *_pointer;
	int _x, _y;
public:
	int _screenWidth, _screenHeight;      // of the game's screen, which places of events are on
private:
	std::deque<Event> _events;
};

WindowHost *WindowHost::_self = nullptr;

bool hasGame(const std::string &folder) {
	return GetFileAttributesA((folder + "\\DGATE.EXE").c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::string findGame() {
	char name[MAX_PATH];
	GetModuleFileNameA(nullptr, name, sizeof(name));
	std::string here = name;
	here = here.substr(0, here.find_last_of("\\/"));
	const std::string places[] = {here, here + "\\DGATE", ".", "DGATE", "game\\DGATE", "dgate\\game\\DGATE", here + "\\..\\..\\..\\dgate\\game\\DGATE"};
	for (size_t i = 0; i < sizeof(places) / sizeof(places[0]); i++) {
		if (hasGame(places[i]))
			return places[i];
	}
	return ".";
}

} // namespace

int main(int argc, char **argv) {
	WindowHost host;
	const std::string folder = argc > 1 ? argv[1] : findGame();
	host.folder.set(folder);
	host.sound.open(folder);
	Game game(host, folder);
	if (!game.load()) {
		MessageBoxA(nullptr, game.error().c_str(), "Death Gate", MB_ICONERROR);
		return 1;
	}
	host._screenWidth = game.screen().screen().width();
	host._screenHeight = game.screen().screen().height();
	host.start(host._screenWidth / 2, host._screenHeight / 2);
	timeBeginPeriod(1);
	game.random().setSeed(GetTickCount());
	if (!host.open())
		return 1;
	Common::Bytes save;
	if (argc > 2) {
		std::ifstream in(argv[2], std::ios::binary);
		save.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
	}
	game.run(save.empty() ? nullptr : &save, true, save.empty());
	timeEndPeriod(1);
	return 0;
}
