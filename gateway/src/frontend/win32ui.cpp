/* The Windows front end of the Gateway port: a window showing the virtual EGA/VGA screen (hw.cpp), the keyboard and the mouse of the player.
 *
 * It is the HostUI of the host (host.h): the game runs on the main thread and calls pump() whenever it polls for a key or the mouse or waits, so the message
 * loop of the window is simply run from there (the same model as xanth's win32main.cpp, but without a second thread: the game's own waiting loops are the
 * only places where it has to be responsive, and the port polls all the time). The screen is converted to a 32 bit bitmap about 30 times per second and
 * stretched into the window with the 4:3 aspect ratio of the original's 640x480 mode.
 */
#ifdef _WIN32

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <vector>

#include "gateway/cpu86.h"
#include "gateway/host.h"

namespace GW {

namespace {

const int kScreenW = 640, kScreenH = 480;

class Win32UI : public HostUI {
public:
	explicit Win32UI(const char *title) : _hwnd(0), _mx(kScreenW / 2), _my(kScreenH / 2), _buttons(0), _lastPaint(0), _spins(0), _w(kScreenW), _h(kScreenH) {
		memset(_clicks, 0, sizeof _clicks);
		_dx = _dy = 0;
		_pixels.assign(kScreenW * kScreenH, 0);
		_frame.assign(kScreenW * kScreenH, 0);
		WNDCLASSA wc;
		memset(&wc, 0, sizeof wc);
		wc.lpfnWndProc = &Win32UI::wndProc;
		wc.hInstance = GetModuleHandle(0);
		wc.hCursor = LoadCursor(0, IDC_ARROW);
		wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
		wc.lpszClassName = "GatewayPort";
		RegisterClassA(&wc);
		int scale = GetSystemMetrics(SM_CYSCREEN) >= 1100 ? 2 : 1;
		RECT r = {0, 0, kScreenW * scale, kScreenH * scale};
		AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
		_hwnd = CreateWindowA("GatewayPort", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, 0, 0, wc.hInstance, this);
	}

	virtual void pump(bool wait) {
		if (wait)
			MsgWaitForMultipleObjects(0, 0, FALSE, 8, QS_ALLINPUT);
		else if ((++_spins & 31) == 0)
			Sleep(1);          // (the game polls in tight loops: do not burn the processor)
		MSG msg;
		while (PeekMessage(&msg, 0, 0, 0, PM_REMOVE)) {
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		DWORD now = GetTickCount();
		if (now - _lastPaint >= 30) {
			_lastPaint = now;
			grabFrame();
			paint();
		}
	}
	virtual bool key(uint16_t &k, bool remove) {
		if (_keys.empty())
			return false;
		k = _keys.front();
		if (remove)
			_keys.pop_front();
		return true;
	}
	virtual void mouse(int &x, int &y, int &buttons) {
		pump(false);
		x = _mx;
		y = _my;
		buttons = _buttons;
	}
	virtual int mouseClicks(int button, bool release, int &x, int &y) {
		pump(false);
		Click &c = _clicks[release ? 1 : 0][button & 1];
		int n = c.count;
		x = c.x;
		y = c.y;
		c.count = 0;
		return n;
	}
	virtual void mouseMotion(int &dx, int &dy) {
		dx = _dx;
		dy = _dy;
		_dx = _dy = 0;
	}
	virtual void setMouse(int x, int y) {
		_mx = x;
		_my = y;
	}

private:
	struct Click {
		int count, x, y;
	};
	HWND _hwnd;
	std::deque<uint16_t> _keys;
	int _mx, _my, _buttons, _dx, _dy;
	Click _clicks[2][2];
	DWORD _lastPaint;
	unsigned _spins;
	int _w, _h;                          // the size of the picture in _frame (the video mode can change)
	std::vector<uint8_t> _pixels;
	std::vector<uint32_t> _frame;

	void grabFrame() {
		int w, h;
		if (!hwDumpIndexed(&w, &h, &_pixels[0], (int)_pixels.size()))
			return;
		uint32_t pal[16];
		for (int i = 0; i < 16; i++) {
			uint8_t rgb[3];
			hwPaletteRGB(i, rgb);
			pal[i] = ((uint32_t)rgb[0] << 16) | ((uint32_t)rgb[1] << 8) | rgb[2];
		}
		_w = w;
		_h = h;
		for (int i = 0; i < w * h; i++)
			_frame[i] = pal[_pixels[i] & 15];
	}

	/** where the picture goes in the window (4:3, centred) */
	void destRect(int &x, int &y, int &w, int &h) {
		RECT c;
		GetClientRect(_hwnd, &c);
		int cw = c.right, ch = c.bottom;
		w = cw;
		h = cw * 3 / 4;
		if (h > ch) {
			h = ch;
			w = ch * 4 / 3;
		}
		x = (cw - w) / 2;
		y = (ch - h) / 2;
	}

	void paint() {
		HDC dc = GetDC(_hwnd);
		draw(dc);
		ReleaseDC(_hwnd, dc);
	}
	void draw(HDC dc) {
		int x, y, w, h;
		destRect(x, y, w, h);
		BITMAPINFO bi;
		memset(&bi, 0, sizeof bi);
		bi.bmiHeader.biSize = sizeof bi.bmiHeader;
		bi.bmiHeader.biWidth = _w;
		bi.bmiHeader.biHeight = -_h;
		bi.bmiHeader.biPlanes = 1;
		bi.bmiHeader.biBitCount = 32;
		bi.bmiHeader.biCompression = BI_RGB;
		SetStretchBltMode(dc, COLORONCOLOR);
		StretchDIBits(dc, x, y, w, h, 0, 0, _w, _h, &_frame[0], &bi, DIB_RGB_COLORS, SRCCOPY);
		RECT c;
		GetClientRect(_hwnd, &c);
		HBRUSH black = (HBRUSH)GetStockObject(BLACK_BRUSH);
		RECT bars[4] = {{0, 0, c.right, y}, {0, y + h, c.right, c.bottom}, {0, y, x, y + h}, {x + w, y, c.right, y + h}};
		for (int i = 0; i < 4; i++)
			if (bars[i].right > bars[i].left && bars[i].bottom > bars[i].top)
				FillRect(dc, &bars[i], black);
	}

	void setMouseFromWindow(LPARAM lp) {
		int x, y, w, h;
		destRect(x, y, w, h);
		int px = (short)LOWORD(lp), py = (short)HIWORD(lp);
		int vx = w ? (px - x) * kScreenW / w : 0, vy = h ? (py - y) * kScreenH / h : 0;
		vx = vx < 0 ? 0 : (vx >= kScreenW ? kScreenW - 1 : vx);
		vy = vy < 0 ? 0 : (vy >= kScreenH ? kScreenH - 1 : vy);
		_dx += vx - _mx;
		_dy += vy - _my;
		_mx = vx;
		_my = vy;
	}
	void button(int which, bool down, LPARAM lp) {
		setMouseFromWindow(lp);
		Click &c = _clicks[down ? 0 : 1][which];
		c.count++;
		c.x = _mx;
		c.y = _my;
		if (down)
			_buttons |= 1 << which;
		else
			_buttons &= ~(1 << which);
		if (down)
			SetCapture(_hwnd);
		else if (!_buttons)
			ReleaseCapture();
	}

	/** the keys without a character: scan code << 8 with ascii 0, like the BIOS reports them */
	static int extendedScan(WPARAM vk) {
		switch (vk) {
		case VK_UP: return 0x48;
		case VK_DOWN: return 0x50;
		case VK_LEFT: return 0x4B;
		case VK_RIGHT: return 0x4D;
		case VK_HOME: return 0x47;
		case VK_END: return 0x4F;
		case VK_PRIOR: return 0x49;
		case VK_NEXT: return 0x51;
		case VK_INSERT: return 0x52;
		case VK_DELETE: return 0x53;
		default: break;
		}
		if (vk >= VK_F1 && vk <= VK_F10)
			return 0x3B + (int)(vk - VK_F1);
		return 0;
	}

	LRESULT handle(UINT msg, WPARAM wp, LPARAM lp) {
		switch (msg) {
		case WM_CHAR:
			if (wp < 256) {
				if (_keys.size() < 64)
					_keys.push_back((uint16_t)((((lp >> 16) & 0xFF) << 8) | wp));
			}
			return 0;
		case WM_KEYDOWN:
		case WM_SYSKEYDOWN:
			if (int scan = extendedScan(wp)) {
				if (_keys.size() < 64)
					_keys.push_back((uint16_t)(scan << 8));
				return 0;
			}
			break;
		case WM_MOUSEMOVE: setMouseFromWindow(lp); return 0;
		case WM_LBUTTONDOWN: button(0, true, lp); return 0;
		case WM_LBUTTONUP: button(0, false, lp); return 0;
		case WM_RBUTTONDOWN: button(1, true, lp); return 0;
		case WM_RBUTTONUP: button(1, false, lp); return 0;
		case WM_PAINT: {
			PAINTSTRUCT ps;
			HDC dc = BeginPaint(_hwnd, &ps);
			draw(dc);
			EndPaint(_hwnd, &ps);
			return 0;
		}
		case WM_ERASEBKGND: return 1;
		case WM_CLOSE:
			flushOpenFiles();
			hostReport();
			exit(0);
		default: break;
		}
		return DefWindowProc(_hwnd, msg, wp, lp);
	}

	static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
		Win32UI *self = (Win32UI *)GetWindowLongPtr(hwnd, GWLP_USERDATA);
		if (msg == WM_NCCREATE) {
			self = (Win32UI *)((CREATESTRUCT *)lp)->lpCreateParams;
			SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)self);
			if (self)
				self->_hwnd = hwnd;
		}
		if (!self)
			return DefWindowProc(hwnd, msg, wp, lp);
		return self->handle(msg, wp, lp);
	}
};

} // namespace

HostUI *createWin32UI(const char *title) {
	return new Win32UI(title);
}

} // namespace GW

#endif
