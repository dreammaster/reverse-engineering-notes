// roomwin <DATA dir> [panoId] [--script "commands"] [--quit-after ms]
//
// A window on the room views: left click looks, right click acts (the caption shows the line the engine would speak), arrows or dragging turn,
// Page Up / Page Down change the view, Esc quits. Room scripts, characters and overlay graphics are not shown.
//
// --script runs without a window: commands separated by ';' are "look x y", "act x y", "turn degrees", "next", "shot file.png".
#include "../caption.h"
#include "../game.h"
#include "../render.h"
#include "../roomassets.h"
#include "../spk.h"
#include "pngout.h"
#include <algorithm>
#include <math.h>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
	#include <windows.h>
	#include <windowsx.h>
#endif

namespace {

enum {
	kWidth = 640,
	kHeight = 416
};

struct Viewer {
	SpkArchive cdn;
	std::unique_ptr<QgfFont> font;
	std::vector<uint32_t> panos;
	size_t index;
	std::unique_ptr<RoomAssets> assets;
	std::unique_ptr<Renderer> renderer;   // points into assets
	std::unique_ptr<Game> game;
	Caption caption;
	uint32_t captionEnd;                  // game clock at which the caption goes away
	double heading;

	Viewer() : index(0), captionEnd(0), heading(0) {
	}

	bool open(const std::string &dataDir) {
		char err[256];
		SpkArchive hdnw;
		if (spkOpen(&cdn, (dataDir + "/CDN.SPK").c_str(), err, sizeof err) < 0 || spkOpen(&hdnw, (dataDir + "/HDNW.SPK").c_str(), err, sizeof err) < 0) {
			fprintf(stderr, "%s\n", err);
			return false;
		}
		const SpkEntry *e = spkFindId(&hdnw, 14, kCaptionFont);
		uint8_t *data = e ? spkRead(&hdnw, e) : NULL;
		font.reset(new QgfFont());
		std::string msg;
		const bool ok = data && qgfParse(data, e->size, font.get(), &msg);
		free(data);
		spkClose(&hdnw);
		if (!ok) {
			fprintf(stderr, "caption font unavailable\n");
			return false;
		}
		for (size_t i = 0; i < cdn.numEntries; i++)
			if (cdn.entries[i].type == 3)
				panos.push_back(cdn.entries[i].id);
		std::sort(panos.begin(), panos.end());
		return !panos.empty();
	}

	bool enter(size_t i) {
		std::unique_ptr<RoomAssets> a(new RoomAssets());
		std::string msg;
		if (!a->load(cdn, panos[i], &msg)) {
			fprintf(stderr, "%u: %s\n", panos[i], msg.c_str());
			return false;
		}
		index = i;
		assets = std::move(a);
		renderer.reset(new Renderer(kWidth, kHeight));
		renderer->setRoom(&assets->nod, &assets->pano, assets->zzz.empty() ? NULL : &assets->zzz);
		game.reset(new Game());
		game->addTree(assets->contextTree, assets->context);
		captionEnd = 0;
		PanoCamera cam = assets->camera(0, kWidth, kHeight);
		heading = cam.columnAzimuth(assets->pano.firstColumn + assets->pano.columns / 2.0);
		turn(0);
		speak(game->enterRoom(assets->contextTree));   // the engine speaks this only when a game option is set
		return true;
	}

	/// Turn the view, keeping it inside a panorama that does not go all the way round.
	void turn(double radians) {
		heading += radians;
		PanoCamera cam = assets->camera(heading, kWidth, kHeight);
		const double circumference = 2 * M_PI * cam.ppr;
		if (assets->pano.columns < circumference) {
			const double middle = cam.columnAzimuth(assets->pano.firstColumn + assets->pano.columns / 2.0);
			double limit = assets->pano.columns / cam.ppr / 2 - atan(kWidth / 2.0 / cam.focalX());
			if (limit < 0)
				limit = 0;
			const double off = remainder(heading - middle, 2 * M_PI);
			heading = middle + (off > limit ? limit : off < -limit ? -limit : off);
		}
		renderer->setHeading(heading);
	}

	int nounAt(int x, int y) const {
		return assets->nounAt(assets->camera(heading, kWidth, kHeight), x, y);
	}

	/// After something was said (or not): show the newest line until it is over.
	void speak(bool spoke) {
		if (!spoke || game->dialog().empty()) {
			captionEnd = 0;
			return;
		}
		const DialogLine &d = game->dialog().back();
		caption = captionLayout(*font, d.text);
		captionEnd = d.endMs;
	}

	void click(int x, int y, int verb) {
		const int noun = nounAt(x, y);
		if (noun > 0)
			speak(game->clickNoun(assets->contextTree, noun, verb));
	}

	bool captionShown() const {
		return game->now() < captionEnd;
	}

	std::vector<uint8_t> compose() {
		renderer->beginFrame();
		std::vector<uint8_t> px = renderer->rgba();
		if (captionShown()) {
			const uint8_t white[3] = {255, 255, 255};
			captionDraw(*font, caption, px, kWidth, kHeight, white);
		}
		return px;
	}
};

bool runScript(Viewer &v, const std::string &script) {
	for (size_t pos = 0; pos < script.size();) {
		size_t end = script.find(';', pos);
		if (end == std::string::npos)
			end = script.size();
		const std::string cmd = script.substr(pos, end - pos);
		pos = end + 1;
		char word[16] = "", file[512] = "";
		int x = 0, y = 0;
		double deg = 0;
		if (sscanf(cmd.c_str(), "%15s", word) != 1)
			continue;
		if ((!strcmp(word, "look") || !strcmp(word, "act")) && sscanf(cmd.c_str(), "%*s %d %d", &x, &y) == 2) {
			const size_t said = v.game->dialog().size();
			const int noun = v.nounAt(x, y);
			v.click(x, y, word[0] == 'l' ? kVerbLook : kVerbAct);
			printf("%s %d %d: noun %d: %s\n", word, x, y, noun, v.game->dialog().size() > said ? v.game->dialog().back().text.c_str() : "(nothing)");
		} else if (!strcmp(word, "turn") && sscanf(cmd.c_str(), "%*s %lf", &deg) == 1) {
			v.turn(deg * M_PI / 180);
		} else if (!strcmp(word, "next")) {
			if (!v.enter((v.index + 1) % v.panos.size()))
				return false;
			printf("view %u\n", v.panos[v.index]);
		} else if (!strcmp(word, "shot") && sscanf(cmd.c_str(), "%*s %511s", file) == 1) {
			writePng(file, kWidth, kHeight, v.compose());
		} else {
			fprintf(stderr, "bad command: %s\n", cmd.c_str());
			return false;
		}
	}
	return true;
}

#ifdef _WIN32
struct Window {
	Viewer *viewer;
	std::vector<uint8_t> bgra;
	POINT press;
	int lastX;
	bool down, dragged;
	DWORD lastTick;
};

Window g_window;

void redraw(HWND hwnd) {
	Viewer &v = *g_window.viewer;
	g_window.bgra = v.compose();
	for (size_t i = 0; i + 3 < g_window.bgra.size(); i += 4)
		std::swap(g_window.bgra[i], g_window.bgra[i + 2]);
	char title[128];
	snprintf(title, sizeof title, "Quest for Glory V - room %d (view %u)", v.assets->room, v.panos[v.index]);
	SetWindowTextA(hwnd, title);
	InvalidateRect(hwnd, NULL, FALSE);
}

/// Move `step` views forwards or backwards, skipping the ones that do not load.
void changeView(HWND hwnd, int step) {
	Viewer &v = *g_window.viewer;
	const size_t n = v.panos.size();
	size_t i = v.index;
	for (size_t tries = 0; tries < n; tries++) {
		i = (i + n + step) % n;
		if (v.enter(i))
			break;
	}
	redraw(hwnd);
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
	Viewer &v = *g_window.viewer;
	const int x = GET_X_LPARAM(lparam), y = GET_Y_LPARAM(lparam);
	switch (msg) {
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC dc = BeginPaint(hwnd, &ps);
		BITMAPINFO bmi = {};
		bmi.bmiHeader.biSize = sizeof bmi.bmiHeader;
		bmi.bmiHeader.biWidth = kWidth;
		bmi.bmiHeader.biHeight = -kHeight;   // top-down
		bmi.bmiHeader.biPlanes = 1;
		bmi.bmiHeader.biBitCount = 32;
		SetDIBitsToDevice(dc, 0, 0, kWidth, kHeight, 0, 0, 0, kHeight, &g_window.bgra[0], &bmi, DIB_RGB_COLORS);
		EndPaint(hwnd, &ps);
		return 0;
	}
	case WM_LBUTTONDOWN:
		g_window.down = true;
		g_window.dragged = false;
		g_window.press.x = x;
		g_window.press.y = y;
		g_window.lastX = x;
		SetCapture(hwnd);
		return 0;
	case WM_MOUSEMOVE:
		if (g_window.down) {
			if (abs(x - g_window.press.x) > 4)
				g_window.dragged = true;
			if (g_window.dragged && x != g_window.lastX) {
				v.turn(-(x - g_window.lastX) / v.assets->camera(v.heading, kWidth, kHeight).focalX());
				g_window.lastX = x;
				redraw(hwnd);
			}
		}
		return 0;
	case WM_LBUTTONUP:
		if (g_window.down && !g_window.dragged) {
			v.click(x, y, kVerbLook);
			redraw(hwnd);
		}
		g_window.down = false;
		ReleaseCapture();
		return 0;
	case WM_RBUTTONUP:
		v.click(x, y, kVerbAct);
		redraw(hwnd);
		return 0;
	case WM_SETCURSOR:
		if (LOWORD(lparam) == HTCLIENT) {
			POINT p;
			GetCursorPos(&p);
			ScreenToClient(hwnd, &p);
			SetCursor(LoadCursor(NULL, v.nounAt(p.x, p.y) > 0 ? IDC_HAND : IDC_ARROW));
			return TRUE;
		}
		break;
	case WM_KEYDOWN:
		if (wparam == VK_LEFT || wparam == VK_RIGHT) {
			v.turn((wparam == VK_LEFT ? -5 : 5) * M_PI / 180);
			redraw(hwnd);
		} else if (wparam == VK_PRIOR || wparam == VK_NEXT) {
			changeView(hwnd, wparam == VK_PRIOR ? -1 : 1);
		} else if (wparam == VK_ESCAPE) {
			DestroyWindow(hwnd);
		}
		return 0;
	case WM_TIMER: {
		if (wparam == 2) {   // --quit-after
			DestroyWindow(hwnd);
			return 0;
		}
		const DWORD now = GetTickCount();
		const bool shown = v.captionShown();
		v.game->update(now - g_window.lastTick);
		g_window.lastTick = now;
		if (shown && !v.captionShown())
			redraw(hwnd);
		return 0;
	}
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcA(hwnd, msg, wparam, lparam);
}

int runWindow(Viewer &v, int quitAfter) {
	g_window.viewer = &v;
	g_window.down = g_window.dragged = false;
	g_window.lastTick = GetTickCount();
	WNDCLASSA wc = {};
	wc.lpfnWndProc = windowProc;
	wc.hInstance = GetModuleHandleA(NULL);
	wc.lpszClassName = "qfg5roomwin";
	RegisterClassA(&wc);
	const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	RECT r = {0, 0, kWidth, kHeight};
	AdjustWindowRect(&r, style, FALSE);
	HWND hwnd = CreateWindowA(wc.lpszClassName, "Quest for Glory V", style, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
	                          NULL, NULL, wc.hInstance, NULL);
	if (!hwnd) {
		fprintf(stderr, "cannot create a window\n");
		return 1;
	}
	redraw(hwnd);
	ShowWindow(hwnd, SW_SHOW);
	SetTimer(hwnd, 1, 50, NULL);
	if (quitAfter > 0)
		SetTimer(hwnd, 2, quitAfter, NULL);
	MSG msg;
	while (GetMessageA(&msg, NULL, 0, 0) > 0) {
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
	return 0;
}
#endif

} // End of anonymous namespace

int main(int argc, char **argv) {
	std::string dataDir, script;
	uint32_t pano = 2100;
	int quitAfter = 0;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--script") && i + 1 < argc)
			script = argv[++i];
		else if (!strcmp(argv[i], "--quit-after") && i + 1 < argc)
			quitAfter = atoi(argv[++i]);
		else if (dataDir.empty())
			dataDir = argv[i];
		else
			pano = atoi(argv[i]);
	}
	if (dataDir.empty()) {
		fprintf(stderr, "usage: roomwin <DATA dir> [panoId] [--script \"commands\"] [--quit-after ms]\n");
		return 2;
	}
	Viewer v;
	if (!v.open(dataDir))
		return 1;
	std::vector<uint32_t>::const_iterator it = std::find(v.panos.begin(), v.panos.end(), pano);
	if (it == v.panos.end()) {
		fprintf(stderr, "no view %u\n", pano);
		return 1;
	}
	if (!v.enter(it - v.panos.begin()))
		return 1;
	if (!script.empty())
		return runScript(v, script) ? 0 : 1;
	#ifdef _WIN32
	return runWindow(v, quitAfter);
	#else
	fprintf(stderr, "the window needs Windows; use --script\n");
	return 1;
	#endif
}
