// A Windows window for the game: shows the 320x200 screen scaled up and reports clicks
// and keys.
//
//     hoboken [game folder]
#include <windows.h>
#include <windowsx.h>

#include <string>
#include <vector>

#include "hoboken/platform.h"

namespace {

const int kWidth = 320, kHeight = 200, kScale = 3;
// the screen's 200 lines fill a 4:3 monitor
const int kShownHeight = 240;

class Window : public Hoboken::Platform {
public:
	Window() : _window(nullptr), _rgb(kWidth * kHeight, 0), _closed(false) {}

	bool create(HINSTANCE instance) {
		WNDCLASSA cls = {};
		cls.lpfnWndProc = procedure;
		cls.hInstance = instance;
		cls.hCursor = LoadCursor(nullptr, IDC_ARROW);
		cls.lpszClassName = "hoboken";
		RegisterClassA(&cls);
		RECT r = {0, 0, kWidth * kScale, kShownHeight * kScale};
		AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
		_window = CreateWindowA("hoboken", "Superhero League of Hoboken", WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT,
		                        CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, instance, this);
		return _window != nullptr;
	}

	void present(const Legend::Surface &screen) override {
		std::vector<byte> rgb(kWidth * kHeight * 3);
		screen.toRgb(&rgb[0]);
		for (int i = 0; i < kWidth * kHeight; i++)
			_rgb[i] = (uint32)(rgb[i * 3] << 16 | rgb[i * 3 + 1] << 8 | rgb[i * 3 + 2]);
		InvalidateRect(_window, nullptr, FALSE);
		UpdateWindow(_window);
	}

	Hoboken::Event wait() override {
		MSG message;
		while (_events.empty() && !_closed) {
			if (GetMessageA(&message, nullptr, 0, 0) <= 0)
				_closed = true;
			else {
				TranslateMessage(&message);
				DispatchMessageA(&message);
			}
		}
		Hoboken::Event e;
		if (!_events.empty()) {
			e = _events.front();
			_events.erase(_events.begin());
		}
		return e;
	}

private:
	static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
		if (message == WM_NCCREATE)
			SetWindowLongPtrA(window, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTA *)lParam)->lpCreateParams);
		Window *self = (Window *)GetWindowLongPtrA(window, GWLP_USERDATA);
		if (self && self->handle(window, message, wParam, lParam))
			return 0;
		return DefWindowProcA(window, message, wParam, lParam);
	}

	bool handle(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
		Hoboken::Event e;
		switch (message) {
		case WM_LBUTTONDOWN: {
			RECT r;
			GetClientRect(window, &r);
			if (r.right > 0 && r.bottom > 0) {
				e.type = Hoboken::Event::kClick;
				e.x = GET_X_LPARAM(lParam) * kWidth / r.right;
				e.y = GET_Y_LPARAM(lParam) * kHeight / r.bottom;
				_events.push_back(e);
			}
			return true;
		}
		case WM_CHAR:
			e.type = Hoboken::Event::kKey;
			e.key = (int)wParam;
			_events.push_back(e);
			return true;
		case WM_SIZE:
			InvalidateRect(window, nullptr, FALSE);
			return false;
		case WM_PAINT: {
			PAINTSTRUCT paint;
			HDC dc = BeginPaint(window, &paint);
			RECT r;
			GetClientRect(window, &r);
			BITMAPINFO info = {};
			info.bmiHeader.biSize = sizeof(info.bmiHeader);
			info.bmiHeader.biWidth = kWidth;
			info.bmiHeader.biHeight = -kHeight;      // top down
			info.bmiHeader.biPlanes = 1;
			info.bmiHeader.biBitCount = 32;
			info.bmiHeader.biCompression = BI_RGB;
			SetStretchBltMode(dc, COLORONCOLOR);
			StretchDIBits(dc, 0, 0, r.right, r.bottom, 0, 0, kWidth, kHeight, &_rgb[0], &info, DIB_RGB_COLORS, SRCCOPY);
			EndPaint(window, &paint);
			return true;
		}
		case WM_DESTROY:
			_closed = true;
			PostQuitMessage(0);
			return true;
		}
		return false;
	}

	HWND _window;
	std::vector<uint32> _rgb;
	std::vector<Hoboken::Event> _events;
	bool _closed;
};

} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR commandLine, int) {
	std::string folder = commandLine && *commandLine ? commandLine : ".";
	if (folder.size() > 1 && folder[0] == '"')
		folder = folder.substr(1, folder.find('"', 1) - 1);
	Common::GameFiles files;
	Window window;
	if (!files.setFolder(folder) || !window.create(instance)) {
		MessageBoxA(nullptr, "The game folder could not be opened.", "Hoboken", MB_ICONERROR);
		return 1;
	}
	if (!Hoboken::play(files, window)) {
		MessageBoxA(nullptr, "Give the folder of the game's files: hoboken <folder>", "Hoboken", MB_ICONERROR);
		return 1;
	}
	return 0;
}
