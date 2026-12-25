// The combat screen. The translated combat code draws it itself (pictures of SHAN005.PIC at positions it computes, HP bars as rectangles); CombatView puts those calls on a Screen.
#ifndef SHANNARA_COMBATVIEW_H
#define SHANNARA_COMBATVIEW_H

#include <map>
#include <memory>
#include <string>

#include "legend/flic.h"
#include "legend/font.h"
#include "legend/qvideo.h"
#include "shannara/game.h"
#include "shannara/interface.h"
#include "shannara/screen.h"

namespace Shannara {

class CombatView : public Game::CombatHost {
public:
	/** fightPalette false: only boxes over a screen that keeps its own colours. */
	CombatView(Screen &screen, PictureSource &pics, bool fightPalette = true);
	/** The folders of the animation files (';' between them), used when SHANNARA_ANIMDIRS is not set. */
	static void setAnimDirs(const std::string &dirs);
	/** An animation file (NNNN.FLC or a .Q video) from those folders. */
	static bool readFile(const std::string &file, std::vector<byte> &data);
	/** Its frame count: the word of the header (FLC at 6, Q at 10). */
	static uint32_t frameCount(const std::string &file);
	/** A box over the fight screen with the title and one button per item; choiceAt gives the item (from 1) under a point, 0 outside. */
	void drawChoices(const std::string &title, const std::vector<std::string> &items);
	void drawCaption(int x, int y, int width, const std::string &text);
	/** `text` broken into lines no wider than `width` pixels (at spaces and line breaks). */
	std::vector<std::string> wrap(const std::string &text, int width) const;
	/** A conversation's topic menu over the picture: one line a topic, the ones said before darker; choiceAt() answers clicks on them. */
	void drawTopics(const std::vector<std::string> &topics, const std::vector<bool> &said);
	int choiceAt(int x, int y) const;
	virtual void video(const std::string &file, int frame, int x1, int y1, int x2, int y2);
	virtual void picture(uint32_t id, int x, int y);
	virtual void rect(int x1, int y1, int x2, int y2, int color, bool fill);

private:
	Screen &_screen;
	PictureSource &_pics;
	struct Video {
		std::unique_ptr<Legend::FlicPlayer> flic;
		std::unique_ptr<Legend::QVideo> q;
		int frame = 0;
	};
	std::map<std::string, Video> _videos;
	Legend::Font _font;
	bool _haveFont = false;
	std::vector<Common::Rect> _choices;
};

} // namespace Shannara

#endif
