#include "shannara/combatview.h"
#include <cstring>

namespace Shannara {

CombatView::CombatView(Screen &screen, PictureSource &pics) : _screen(screen), _pics(pics) {
	// the fight uses the main screen's palette (SHAN000.PIC entry 36) with the interface's colour 254; what that palette leaves magenta (unused) is black
	if (const Legend::PicImage *back = _pics.get(36)) {
		byte pal[768];
		memcpy(pal, back->palette, 768);
		for (int i = 0; i < 256; i++)
			if (pal[i * 3] == 63 && pal[i * 3 + 1] == 0 && pal[i * 3 + 2] == 63)
				pal[i * 3] = pal[i * 3 + 2] = 0;
		pal[254 * 3] = pal[254 * 3 + 1] = 7;
		pal[254 * 3 + 2] = 22;
		_screen.surface().setPalette(pal);
	}
}

void CombatView::picture(uint32_t id, int x, int y) {
	const Legend::PicImage *p = _pics.get(id);
	if (!p)
		return;
	_screen.drawPicture(*p, x + p->x, y + p->y);
}

void CombatView::rect(int x1, int y1, int x2, int y2, int color, bool fill) {
	for (int y = y1; y <= y2; y++)
		for (int x = x1; x <= x2; x++)
			if (x >= 0 && y >= 0 && x < Screen::kWidth && y < Screen::kHeight && (fill || x == x1 || x == x2 || y == y1 || y == y2))
				_screen.surface().put(x, y, (byte)color);
}

} // namespace Shannara
