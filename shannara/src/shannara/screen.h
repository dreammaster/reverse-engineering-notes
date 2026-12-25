/* The 640x480 screen of Shannara: the marble backdrop (SHAN000.PIC entry 36), the windows of the main screen, bevels, and the pictures of the rooms.
 *
 * Everything is palette indices on a Legend::Surface; the room's own picture palette replaces the whole palette when the picture is shown (the marble and the interface
 * use indices that every room palette keeps). The layout constants come from the window table the original builds in popup_window_event? (0x11054).
 */
#ifndef SHANNARA_SCREEN_H
#define SHANNARA_SCREEN_H

#include "common/types.h"
#include "legend/pic.h"
#include "legend/flic.h"
#include "legend/font.h"
#include "legend/surface.h"
#include "legend/textwindow.h"
#include <vector>

namespace Shannara {

/** The parameters of set_bevel_style (the game sets them once at start): the shading ramp is [min, max), `up` lightens and `down` darkens. */
struct BevelStyle {
	int color, up, down, min, max;
	BevelStyle() : color(7), up(4), down(3), min(0x11), max(0x19) {}
};

/** The pictures of SHAN000.PIC the main screen is built from. */
struct InterfaceArt {
	enum { kBackdrop = 36, kCompass = 0, kCompassArrows = 1 /* 1..8 */, kUndoIcon = 21, kUndoLabel = 22, kUndoButton = 24, kInventoryPanel = 45, kSidePanel = 49, kPortraitFirst = 52, kPortraits = 6, kBagIdle = 61, kBag = 62 };
	Legend::PicImage backdrop, compass, arrows[8], undoButton, undoIcon, undoLabel, inventory, side, portraits[kPortraits], bagIdle, bag;
	/** Loads them from the (unpacked) picture file; false if one is missing. */
	bool load(const Common::Bytes &shan000Pic);
};

class Screen {
public:
	/** The black strip a full-height message left over the inventory panel's top rows: its right end (exclusive), 0 for none. */
	int tail() const { return _tail; }
	void setTail(int t) { _tail = t; }
	/** A message printed after the panels were last drawn leaves the whole bottom row of the message window (y = 366) black. */
	void setFullRow(bool f) { _fullRow = f; }
	/** The number of text lines the last showMessage printed. */
	int messageLines() const { return _lines; }
	enum { kWidth = 640, kHeight = 480 };
	enum BevelFlags { kBevelRaised = 4, kBevelShade = 0x10 };

	/** Windows of the main screen (inclusive rectangles). */
	static Common::Rect pictureWindow() { return Common::Rect(10, 9, 539, 303); }   // 528 x 293, the room's picture
	static Common::Rect textWindow() { return Common::Rect(10, 306, 539, 367); }    // the black message area (inclusive 10,306 - 538,366)

	Screen();

	Legend::Surface &surface() { return _s; }
	const Legend::Surface &surface() const { return _s; }
	BevelStyle style;

	/** The marble backdrop with its palette, then the bevels and fills of the main screen's picture and text windows. */
	void drawMainFrame(const Legend::PicImage &backdrop);
	/** draw_bevel with flag 0x10: the edge pixels of the rectangle (inclusive) are lightened or darkened along the ramp (flag 4 swaps the two). */
	void bevel(int x1, int y1, int x2, int y2, int flags);
	/** The panels around the picture: undo button, compass (arrows 0..7 = N, NE, E, SE, S, SW, W, NW lit when set in `exits`), the inventory panel with the first party member's portrait and the
	 *  bag, and the panel at the bottom right. Draws over the text window's lower edge like the original. */
	/** `party`: the other members' portraits (SHAN000.PIC entries), three a row after the first one. */
	/** A picture that has the whole screen, with its own colours (the interface colours stay). */
	void showFullPicture(const Legend::PicImage &pic);
	void drawInterface(const InterfaceArt &art, unsigned exits, const std::vector<int> &party = std::vector<int>(), int lit = 0);
	/** The place of the portrait of the member in panel slot `i` (0 = the first). */
	static Common::Rect portraitSlot(int i) { int x = 18 + 55 * (i % 3), y = 368 + 52 * (i / 3); return Common::Rect(x, y, x + 48, y + 48); }
	/** The message window: clears it and prints the text in white (colour 13) with the given font (SHAN110.FNT in the game's own setup; text lines are 20 pixels apart there).
	 *  The window's pen starts 2 pixels in and 3 down; it is three lines high. */
	void showMessage(const Legend::Font &font, const std::string &text);
	/** The verb column at the right of the picture (SHAN101.FNT in the game's setup): each verb in colour 15 with a one-pixel shadow in colour 0, from (545,70), 22 pixels apart. */
	void showVerbs(const Legend::Font &font, const std::vector<std::string> &verbs);
	/** The command line ("Take the journal") under the picture: the same font with a black outline (colour 13 on 0), centred on x = 273, text top at y = 279. */
	/** The name of the object under the pointer, centred over the picture's lower edge. */
	void showHoverName(const Legend::Font &font, const std::string &text);
	void showCommandLine(const Legend::Font &font, const std::string &text);
	/** The items in the strip of the inventory panel: five icons a row, two rows (a page of ten; the original's loop runs to a sixth column that its clip hides), from (190,370), 63 across and 52 down (sub_10B70 / sub_80C2C): the slot tile (SHAN001.PIC entry 0) first, then the
	 *  icons in list order (the newest item first). An icon is a picture of the 48x48 kind: its number is 256 * picture file + entry (SHAN000.PIC entry 55 for Telsek, 0x100 + n for items). */
	void drawInventory(const Legend::PicImage &emptySlot, const std::vector<const Legend::PicImage *> &icons, int selected = -1);
	/** The object held in the hand: its 48x48 inventory icon (SHAN001.PIC) in the bottom right panel at (565,396). */
	void drawHeldItem(const Legend::PicImage &icon);
	/** The journal book (SHAN007.PIC): entry 0 is the whole page (640x480, its own palette with colour 254 set to red 48,9,0 for the writing), entries 24, 25, 26, 29, 30 the tabs
	 *  (previous page, Find, next page, Notes, Index) at their own positions. Text is in SHAN102.FNT: the title in colour 0 at (177,43), the heading (a place's name) in colour 254 at
	 *  (177,86), the page number in colour 254 at x = 314 (the journal window is at (177,43); the original prints it at window position (137,370)), y = 413. The left page is what the opening animation (1910.FLC, played over the page) leaves:
	 *  every frame is drawn over the screen with colour 162 meaning "leave what is there" and colour 163 "put back the page picture" (the original's sub_74FAC with the two marker bytes
	 *  of the animation's table entry); pass the file's bytes as `opening` (NULL = leave out). */
	struct JournalArt {
		Legend::PicImage book, tabs[5];
		bool bare = false;                 // a book other than the journal: no tabs
	};
	/** A page with entries: the heading in colour 254 at (184,43), then the paragraphs in colour 0, wrapped, 13 pixels a line, 4 more between paragraphs, from (177,73); lines after the
	 *  first of a paragraph are indented by 2 pixels. The page number is black here. The notes page ("Player Notes", the engine string of the exe) is the same with the first line at y = 60 (`firstLineY`). */
	void showJournalEntries(const JournalArt &art, const Legend::Font &font, const std::string &heading, const std::vector<std::string> &paragraphs, const std::string &pageNumber, const Common::Bytes *opening = NULL, int firstLineY = -1);
	/** A line of entry text on a journal page: y in the journal window (the window starts at y = 43, x = 177), red (colour 254) for a link to another page. */
	struct JournalText {
		int y;
		std::string text;
		bool red;
		const Legend::PicImage *pic = nullptr;       // drawn at (picX, picY)
		int picX = 0, picY = 0;
	};
	/** A page of the journal as the game's page layout (the table) gives it: every entry wrapped at the journal font (a line break in the text starts a line, a form feed prints as a space of its own),
	 *  13 pixels a line, lines after the first 2 pixels to the right; the page number at (314,413) in the colour of the last entry (red after a link). */
	void showJournalPage(const JournalArt &art, const Legend::Font &font, const std::vector<JournalText> &entries, int pageNumber, const Common::Bytes *opening = NULL);
	/** The Find box (click on the feather; SHAN007 entry 28, 302x154 at its own position 133,109) with the text caret: a 1 pixel wide, 13 pixel high bar of colour 251 at (150,124). */
	void drawJournalFind(const Legend::PicImage &box);
	/** A frame of a handler's animation onto the picture window: at its own place there, XORed onto what shows if its flags say so. */
	void drawAnimationFrame(const Legend::PicImage &frame);
	/** A box of the journal being typed into: the picture, the words from (x, y) wrapped at `width`, and the caret after them; `below` is a message in red under them. */
	void drawJournalEntry(const Legend::PicImage &box, const Legend::Font &font, int x, int y, int width, const std::string &text, const std::string &below);
	void showJournal(const JournalArt &art, const Legend::Font &font, const std::string &title, const std::string &heading, const std::string &pageNumber, const Common::Bytes *opening = NULL);
	/** A picture at (x, y): a plain copy (index 254 transparent when `transparentFlag`), or XORed onto what is there (flag 0x40 pictures). */
	void drawJournalBook(const JournalArt &art);
	/** Plays a page-turn animation (FLC) over what is on the screen: colour 162 leaves the screen, 163 puts back what the page showed before the animation (the page with its text). It runs after the page and its text are drawn. */
	void playJournalTurn(const Common::Bytes *animation);
	void drawPicture(const Legend::PicImage &pic, int x, int y);
	/** A line of conversation (show_dialog?): the marble backdrop with the speaker's portrait (250 x 250 at (8,8), bevelled) and the words in a black box to its right, white (colour 255),
	 *  centred on the portrait's middle: 20 pixels a line plus 4, 3 pixels in from the box's left edge at x = 266, wrapped at the screen's right edge. */
	void showDialogLine(const InterfaceArt &art, const Legend::PicImage &portrait, const Legend::Font &font, const std::string &text);
	/** The room's picture in the picture window; its palette becomes the screen's. */
	void showRoomPicture(const Legend::PicImage &room);
	/** The part of the overland map's picture from (sx, sy) that fills the picture window; its palette becomes the screen's. */
	void showMapPart(const Legend::PicImage &map, int sx, int sy);
	/** A picture cut off at a window's edges. */
	void drawSprite(const Legend::PicImage &pic, int x, int y, const Common::Rect &clip);

private:
	void bevelPass(int x1, int y1, int x2, int y2, int flags);
	Legend::Surface _s;
	Legend::TextWindow _message;
	int _tail;
	bool _fullRow = false;
	int _lines = 0;
};

} // namespace Shannara

#endif
