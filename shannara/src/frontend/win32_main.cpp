// An interactive Windows front end for the readable engine: shannara_win GAMEDIR PICDIR
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "frontend/session.h"

GameSession *GameSession::_self = NULL;

static GameSession g_session;
static std::vector<unsigned char> g_rgb(640 * 480 * 3);
static BITMAPINFO g_bmi;
static HMIDIOUT g_midi = NULL;
static std::vector<unsigned char> g_bgr(640 * 480 * 4);

static void redraw(HWND hwnd) {
	Shannara::Screen s;
	if (!g_session.ui().render(s))
		return;
	s.surface().toRgb(&g_rgb[0]);
	for (int i = 0; i < 640 * 480; i++) {
		g_bgr[i * 4 + 0] = g_rgb[i * 3 + 2];
		g_bgr[i * 4 + 1] = g_rgb[i * 3 + 1];
		g_bgr[i * 4 + 2] = g_rgb[i * 3 + 0];
		g_bgr[i * 4 + 3] = 0;
	}
	InvalidateRect(hwnd, NULL, FALSE);
}

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {
	case WM_MOUSEMOVE:
		g_session.ui().pointerMoved(LOWORD(lp), HIWORD(lp));
		redraw(hwnd);
		return 0;
	case WM_TIMER:
		g_session.ui().advance(30);
		g_session.advanceMusic(0.03);
		redraw(hwnd);
		return 0;
	case WM_LBUTTONDOWN:
		g_session.ui().pointerClicked(LOWORD(lp), HIWORD(lp));
		redraw(hwnd);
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

int main(int argc, char **argv) {
	if (argc < 3) {
		fprintf(stderr, "usage: shannara_win GAMEDIR PICDIR\n");
		return 2;
	}
	if (!g_session.open(argv[1], argv[2])) {
		fprintf(stderr, "cannot start (data files or fonts)\n");
		return 1;
	}
	if (!getenv("SHANNARA_NOMUSIC") && midiOutOpen(&g_midi, MIDI_MAPPER, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR)       // the music: XMIDI through the system's General MIDI synthesizer
		g_session.music().setSink([](uint32 m) { midiOutShortMsg(g_midi, m); });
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
	redraw(hwnd);
	SetTimer(hwnd, 1, 30, NULL);
	MSG m;
	while (GetMessage(&m, NULL, 0, 0)) {
		TranslateMessage(&m);
		DispatchMessage(&m);
	}
	return 0;
}
