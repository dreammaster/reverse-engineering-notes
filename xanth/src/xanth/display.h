/* The screen of the standalone game: a Ui that draws what the original's logic asks for on a 320x200 Surface.
 *
 * It keeps the state the original keeps in its screen routines: the room picture with the overlays (items) that are drawn into it, the compass state, the text
 * window's pen. The routines of the original it implements are named in `other()`; every other one is ignored for now (the headless behaviour of RecordingUi).
 */
#ifndef XANTH_DISPLAY_H
#define XANTH_DISPLAY_H

#include "common/files.h"
#include "legend/adlibmusic.h"
#include "legend/audiofiles.h"
#include "legend/rgn.h"
#include "legend/surface.h"
#include "legend/textwindow.h"
#include "xanth/game.h"
#include "xanth/mainscreen.h"

namespace Xanth {

struct OverlayRecord;
class SlidingBlocks;

/** What the player does: the frontend (or a test) implements this; the game waits for events through it where the original waits for the mouse or keyboard. */
struct InputEvent {
	enum Type { Move, Click, Key, Quit, Timeout, Release } type;   // (Release: the button is let go; only after setReleaseEvents(true))
	/** `key`: the key of a Key event; for a Click the buttons held (1 left, 2 right, 3 both; 0 is taken as the left one, which is all a frontend without a right button sends). */
	int x, y, key;
	InputEvent() : type(Quit), x(0), y(0), key(0) {}
};
class InputSource {
public:
	virtual ~InputSource() {}
	/** Blocks until the next event; the screen may be shown first (a frontend presents it here). */
	virtual InputEvent wait() = 0;
	/** Like wait(), but gives up after `ms` milliseconds with a Timeout event (a frontend overrides this; the default waits without a limit). */
	virtual InputEvent wait(unsigned ms) { (void)ms; return wait(); }
	/** Asks the source to report the mouse button being let go (InputEvent::Release) from now on (`on`) or not any more; returns true if it can. A source that cannot leaves a Click as a press and a release in one
	 *  (the puzzles that drag with the button held then work click by click). */
	virtual bool setReleaseEvents(bool on) { (void)on; return false; }
	/** Asks the source to report typed characters as they are typed (a Key event with the character's ASCII code, in the case typed, for the keys that print) from now on (`on`) or
	 *  not any more, for a text that is entered; without it a letter key is reported as the capital. Returns true if it can. */
	virtual bool setTextEvents(bool on) { (void)on; return false; }
};

class Display : public Ui {
	friend class SlidingBlocks;
public:
	Display(const Common::GameFiles &files);
	/** Loads the interface pictures and fonts; false if a file is missing. */
	bool init();
	void attach(Game *game) { _game = game; }

	const Legend::Surface &screen() const { return _screen; }
	/** Where the clicks and keys come from while the game waits for them (conversations, "click to go on"); without one the game does not wait. */
	void setInput(InputSource *input) { _input = input; }
	/** The verbs of the list at the top left. */
	void setVerbs(const std::vector<std::string> &verbs) { _verbs = verbs; }
	/** Lets `ms` milliseconds pass for the animations of the room (update_animation: frame deltas are exclusive-ored onto the picture window when their time has come). */
	void advance(unsigned ms);
	/** The animations of the room can be switched off (the F7 key: "Animation disabled"); they are on by default. */
	bool animations() const { return _animations; }
	void setAnimations(bool on) { _animations = on; }
	/** Held while the game is busy with anything but its main loop: a command, a menu, a dialog, a picture shown until a click. The original calls update_animation only from the main loop
	 *  (between the player's actions), so everything that waits inside an action, the rain too, stands still: a frame drawn there would also be taken away again with the dialog. */
	struct BusyScope {
		Display &d;
		explicit BusyScope(Display &display) : d(display) { d._busy++; }
		~BusyScope() { d._busy--; }
	};
	/** The mouse pointer position and the name shown at the bottom of the picture window for the object under it ("" = none). */
	void setMouse(int x, int y) { _mouseX = x; _mouseY = y; }
	/** The shape of the mouse pointer (MouseCursor_SetSmallArrow / SetTick / SetHourglass of the original); the arrow is the usual one. */
	enum Cursor { Arrow = 0, Tick, Hourglass };
	void setCursor(Cursor c) { _cursor = c; }
	/** The text window has grown over the inventory (a long text, a note that is read). */
	bool textGrown() const { return _expanded; }
	/** A click on the grown text window or below it takes it away: the inventory is shown again and the text pane is empty. Returns true if the click was that (and is used up). */
	bool closeGrownText(int x, int y);
	Cursor cursor() const { return (Cursor)_cursor; }
	/** The name or sentence under the pointer; one that is too wide for the picture window is cut short with "..." (sub_19004: at the last space, until it fits). */
	void setHoverName(const std::string &name);
	const std::string &hoverName() const { return _hover; }
	/** What the text window shows of this turn (the pieces printed since it was cleared). */
	const std::vector<std::string> &turnText() const { return _turnText; }
	int mouseX() const { return _mouseX; }
	int mouseY() const { return _mouseY; }
	/** The screen as the player sees it: the game screen plus the hover name and the mouse pointer (neither is part of what the game draws). */
	void render(Legend::Surface &out) const;
	/** The object under a point of the screen (a hotspot of the room picture), 0 if none; with `orRoom` the room itself for a point of the picture that has no hotspot (a click there is a command on the room). */
	int objectAt(int x, int y, bool orRoom = false);
	/** The verb list entry under a point (index into the verbs set with setVerbs), -1 if none. */
	int verbAt(int x, int y) const;
	/** The thing carried (or the person with you) whose icon is under a point of the inventory, 0 if none. */
	int inventoryObjectAt(int x, int y) const;
	/** A click on the scroll arrows of the inventory (up: top half, down: bottom half); true if the list scrolled. */
	bool scrollInventory(int x, int y);
	/** A popup menu of buttons on the marble, centred on the screen (the disk button's menu, a list of saved games): returns the index chosen, -1 for a click outside or Escape. */
	int popupMenu(const std::vector<std::string> &labels, const std::function<void(int)> &onChoose = nullptr);
	/** A saved game of the Save and Restore dialog: the number of its file and the description the player gave it. */
	struct SaveEntry {
		int number;
		std::string name;
	};
	/** save_restore_dialog?: the Save Game / Restore Game panel with its entry field, the list of the saved games (`entries`, newest first), the scroll bar and the Ok, Delete and Cancel
	 *  buttons. Returns the number of the file to write (Save: the one of the game picked by name, a new one for a new name) or to read (Restore), -1 if the player cancelled; `name` is the
	 *  description to save under. `removeFile` deletes the file of a number (Delete, and an overwritten game moves up to the newest number). A Restore without any entries returns -1 at once. */
	/** After a Restore that chose a game the dialog is still on the screen: this takes it away again (the game could not be read) or lets it go (the screen has faded out). */
	void endRestoreDialog(bool putBack) {
		if (_dialogKept && putBack)
			_screen = _behindDialog;
		_dialogKept = false;
	}
	void fadeOutAfterRestoreDialog() {
		fadeOutMusicAndScreen();
		_dialogKept = false;
	}
	int fileDialog(bool restore, std::vector<SaveEntry> entries, std::string &name, const std::function<bool(int)> &removeFile);
	/** What the game asks of the system around it (the interface): 1 start over, 2 bring back the game kept with F5, 3 undo, 4 quit, 5 show the score, 6 keep the game (F5).
	 *  Returns 1 if it was done, 0 if not (nothing kept, nothing to undo). */
	void setSystemHook(const std::function<int(int)> &hook) { _systemHook = hook; }
	/** For tests and drivers that play the game without a player (the walkthrough): what the game prints is noted in `text`, one entry per piece (a message, a text box,
	 *  a line of a conversation or cutscene), and the menus are answered by the driver where it says so, instead of through the input. */
	struct Trace {
		std::vector<std::string> text;
		/** A conversation menu: the option chosen (counted from 0), or -1 to leave it to the input. */
		std::function<int(const std::vector<std::string> &options, int initial)> menu;
		/** The companion selection: the index among `ids`, or -1 to leave it to the input. */
		std::function<int(const int *ids, int count)> companion;
	};
	void setTrace(Trace *trace) { _trace = trace; }
	/** How many frames of animations (playSequence) have been drawn so far. */
	unsigned framesPlayed() const { return _framesPlayed; }
	/** The Status/Score box: a piece of marble over what is on the screen (the open menu) with the text in it, until a click or a key. */
	void statusBox(const std::string &text);
	/** DialogBtn_show: a titled column of buttons on the marble, centred (the Help menu): returns the number (1..n) of the button clicked, n for Escape. A label that starts with `~` is
	 *  written at the left of its button, the others are centred. */
	int buttonDialog(const std::string &title, const std::vector<std::string> &labels);
	/** dialog_show: a page of help text in a box over the screen. `spec` is "x, y, width, text" (0 = centred, negative = from the right or bottom edge). It stays for 50 ms a
	 *  character (and 1.5 s) or until a click or a key; returns the key (27 = Escape), 0 for a click or the time. The keys come from `input` (the game's by default). */
	int helpPage(const std::string &spec, InputSource *input = nullptr);
	/** sub_1F1D0: "Click" beside the pointer for 350 ms (a click of a tutorial). */
	void clickLabel(int x, int y, InputSource *input);
	/** The clock goes on by `ms` while `input` is asked (a frontend, a headless clock or a replay): returns the key, click or quit that came, a timeout when the time has passed. */
	InputEvent pauseOn(InputSource *input, unsigned ms);
	InputSource *input() const { return _input; }
	/** The Music/Voice dialog (show_sound_options): toggles with a LED and On/Off each, the music volume bar, Ok and Cancel. Returns true if Ok was chosen. Without a sound device (the
	 *  default) Music and Sound stay Off and Voice and Text only change when `voiceAvailable` is set. */
	bool soundOptions(bool &voiceOn, bool &textWithVoice, bool voiceAvailable);
	/** The compass arrow (0..9, bit i of the exit mask) under a point if it is lit, -1 otherwise. */
	int compassAt(int x, int y) const;
	/** True while the picture window shows the map of the rooms instead of the room (word_85016 = 1). */
	bool mapMode() const;
	/** sub_192A1: the picture window shows the map (`true`) or the room (`false`); the button at the bottom left changes with it. */
	void setMapMode(bool map);
	/** A click on the map (sub_42F00): the compass arrow (0..9) it stands for, -1 if the point is not on the map. The room's own icon is up (8) or down (9). */
	int mapArrowAt(int x, int y) const;
	/** A click on one of the four buttons (0 WAIT, 1 menu, 2 MAP, 3 UNDO): the original draws the button pressed and raised again, which leaves one pixel of its frame different. */
	void pressButton(int button);
	/** Marks a verb of the list (yellow) or none (-1). */
	void selectVerb(int index);
	/** The verbs of the thing that was clicked, shown below the usual list (one line of space between); indices from verbAt are 100 + position for these. */
	void setExtraVerbs(const std::vector<std::string> &verbs);
	/** The start of a command (execute_command): the text window is emptied (and shrunk again if it had grown). */
	void beginCommand();
	/** RoomItem_Draw(0x10): the whole interface, the room and the text window. */
	void redrawAll();
	/** The palette of the game's interface, with the screen as it is (the "Restore?" dialog of the start of play goes over the black screen the intro leaves). */
	void loadFramePalette();
	/** The first thing of the sentence being built (word_85012, 0 for none): if it is a companion or a carried thing, its cell is drawn with a yellow background (sub_18F3E). */
	void setSelectedObject(int obj);

	virtual int printText(const std::string &text);
	virtual int putChar(int ch);
	virtual int showTextBox(const std::string &text);
	virtual int playSound(const std::string &file);
	virtual int waitTicksOrClick(int ticks);
	virtual void conversationBegin(int picNum);
	virtual void conversationLine(const std::string &text, bool wait, int voiceTrack);
	virtual bool hasVoice(int track);
	virtual int conversationMenu(const std::vector<std::string> &options, int initial);
	virtual void conversationEnd();
	virtual bool askYesNo(const std::string &) { return false; }
	virtual int chooseCompanion(const int *ids, int count);
	virtual int cutsceneText(const std::string &text, int x, int y, int x2, int colour, int ms, int voiceTrack);
	virtual bool inputPending();
	virtual void flameBegin(bool intro);
	virtual bool flameDone();
	virtual void flameTick();
	virtual void flameFadeOut();
	virtual bool flameEnd();
	virtual void showTitle();
	virtual void playMusic(int entry, bool loop);
	virtual void stopMusic();
	/** sub_230C2: the tune that plays fades out over two seconds and stops (a restored game, a new start). */
	void fadeOutMusic();
	/** fadeOutMusic and fadeScreenOut together: the screen starts to fade so that it is black when the tune has faded out. */
	void fadeOutMusicAndScreen();
	/** The tune that plays (the entry of play_music_entry?), -1 for none. */
	int musicEntry() const { return _musicEntry; }
	/** set_room_music?: the tune of the room the player is in. */
	void roomMusic(int room);
	virtual int other(const char *name, const intptr_t *args, int count);

	/** There is no music until a frontend that can play it says so (the scenes then wait for the music at the points the original synchronises with it); the player can switch
	 *  it off and on again in the Music/Voice dialog. */
	void enableMusic(bool on) { _musicDevice = on; if (!on) stopMusic(); }
	bool musicEnabled() const { return _musicDevice; }
	/** `n` mono samples (44100 Hz) of the music that plays, silence if none: a frontend calls this to fill its audio buffers. */
	void mixAudio(int16_t *out, unsigned n);
	/** True if the CD's speech can be played (a frontend plays audio and XANTH_01.VOC is there): the Voice and Text switches of the dialog work then. */
	bool voiceAvailable();
	/** For a headless run: the samples of the music of the time that passes (in the game's own clock) are appended to `out` (nullptr: not any more). */
	void captureAudio(std::vector<int16_t> *out) { _capture = out; _captureFrac = 0; }

	/** Milliseconds the scenes have run (the clock() of the original); a test reads it to know how far a cutscene is. */
	unsigned now() const { return _now; }

private:
	/** The sliding-blocks puzzle (xanth/puzzle_sliding.cpp, sub_31301): returns 1 if it was solved. */
	int slidingBlocks();
	friend class PentominoPuzzle;
	/** sub_312F7 (xanth/puzzle_pentomino.cpp): the pentominoes puzzle; returns 1 if it was solved. */
	int pentominoPuzzle();
	// ---- the map (xanth/mapview.cpp)
	/** sub_42F8E: the marble background and the map of the rooms around the current one, centred at (183, 65), in the picture window. */
	void drawMap();
	/** sub_43597: the room `room` at (x, y) and, depth first, the rooms the player has been to that its exits lead to. */
	void drawMapRooms(int room, int x, int y);
	void mapLine(int x1, int y1, int x2, int y2, int colour);
	void mapConnector(int x, int y, int dx, int dy, int lenX, int lenY);
	// ---- the flames (see Ui::flameBegin): the director's table of five layers (at offset 0x300 of the work segment of the original: dependency, delay, picture, frame count ...)
	struct FlameLayer {
		int dep;                       // the layer that has to be over before this one starts (-1: none)
		unsigned delay;                // ms from its start to its first frame
		int pic, count;                // the first picture (XANTH_99.PIC entry) and the number of frames
		int cur;                       // the next frame; a layer that has played to its end (or is not played) has cur == count
		unsigned time;                 // when its next frame is due while it runs
		bool running;                  // (the original keeps 0 in `time` for a layer that does not run)
		std::vector<Legend::PicImage> frames;
	};
	// ---- the speech of the CD (voc_play_track): one track at a time, 8-bit PCM from XANTH_01.VOC
	bool loadVoc();
	bool playVoice(int track);
	void stopVoice();
	/** Plays a track and waits until it has ended or the player clicks or presses a key (voc_play_track without a callback). */
	void playVoiceAndWait(int track);
	Legend::VocFile _voc;
	// the sound effects (realsound_play): one RealSound clip at a time, played over the music
	Common::Bytes _fx;
	double _fxPos = 0, _fxStep = 0;
	bool _fxActive = false;
	bool _soundOn = true;                // the Sound switch of the Music/Voice dialog
	bool _vocTried = false, _vocOk = false;
	Common::Bytes _voice;
	double _voicePos = 0;
	bool _voiceActive = false;
	bool _deviceMixing = false;          // a frontend pulls the audio (mixAudio): then the recording is over when the device has been given all of it, whatever the clock says
	unsigned _voiceEnd = 0;              // the clock when the track has played (the audio is rendered when a frontend asks for it, the scenes go by the clock)
	/** The clock goes on by `ms`; the music of a capture is rendered for that time. */
	void passTime(unsigned ms);
	/** The music has passed the synchronisation point `n` of the original's table (200, 740 and 1065 hundredths of a second; true at once without music): the animations wait for it. */
	bool musicReached(int n) const;
	Legend::AdlibMusic _music;
	bool _musicDevice = false;           // a frontend plays the audio
	bool _musicOn = true;                // the Music switch of the Music/Voice dialog
	bool _musicActive = false;           // a tune was started and not stopped since
	unsigned _musicStart = 0;            // the clock when it started
	int _musicEntry = -1;                // the tune that plays (play_music_entry? does nothing for the one that plays already)
	std::vector<int16_t> *_capture = nullptr;
	double _captureFrac = 0;
	/** The credits (sub_3F97D / sub_3F997): the lines scroll up a page in the back buffer (`stepMs` per pixel), the text of the credits is read from the original's files. */
	void creditsRoll(unsigned stepMs, int voiceTrack);
	/** Screen_FadeOut: the palette of the screen fades to black in 17 steps, then the palette is reset. */
	void fadeScreenOut();
	/** title_show_copyright: the copyright lines that follow the logo. */
	void showCopyright();
	/** Plays `count` frames from `first` of a picture file one after the other (sub_2A022: drawn, then the frame's own delay). */
	void playFrames(const Legend::PicFile &pics, int first, int count);
	void flameSleep(unsigned ms);
	void flamePresent();
	void flameDrawFrame(const Legend::PicImage &f);
	void flamePass();
	Legend::PicFile _flPics;             // XANTH_99.PIC, the pictures of the scene
	FlameLayer _fl[5];
	Legend::Surface _flScene;            // the flames without the text
	byte _flSaved[768], _flPal[768], _flShown[768];   // the palette of the scene, the faded one the last pass computed (game_palette), and the one on the screen (the one the pass before computed)
	bool _flActive;
	int _cursor = 0;                       // the mouse pointer drawn by render(): a Cursor
	int _busy = 0;                         // BusyScopes held: the room's animations stand still while one is
	int _noPointer = 0;                    // the logo, the flames and the credits are shown without the pointer
	struct NoPointer {
		Display &d;
		explicit NoPointer(Display &display) : d(display) { d._noPointer++; }
		~NoPointer() { d._noPointer--; }
	};
	bool _animations = true;               // the animation switch of the F7 key (word_85002 of the original, inverted)
	int _flFadeIn, _flFadeOut;           // unk_8AD40 (0..0x3F) and unk_8BCE6 (-1 = no fade out): the palette is the saved one times level / 0x3F
	unsigned _flNext;                    // the director works once per 100 ms
	InputEvent _flEvent;                 // a click or key that came while the scene waited and nobody has taken yet (Quit or Timeout: none)
	struct FlameText {
		std::string text;
		int x, y, x2, colour;
		bool on;
	} _flText;

	/** sub_29F77: `count` pictures from `picNum` drawn one after the other (frame deltas exclusive-ored onto the screen), each followed by its delay; backwards when `reverse`. */
	void playSequence(int picNum, int count, bool reverse);
	void sleepMs(unsigned ms);
	void drawRoom();
	void clearConversationBubble();
	void expandText(int edge);
	void drawInventory();
	void drawSlot(int picNum, int x, int y, bool selected = false);
	void collapseText();
	/** "- MORE -" is on the screen: waits for a click or a key. */
	bool waitMore();
	void popupWindowEvent();
	int setupPicRegions(unsigned address, unsigned count);
	void disablePicRegions(unsigned address, unsigned count);
	void updateCompass();
	bool overlayVisible(const OverlayRecord &r);
	bool loadRoom(int picNum);

	/** An animation of the room (sub_2A207): a row of exclusive-or pictures played one after the other. */
	struct Animation {
		std::vector<Legend::PicImage> frames;
		int step;                    // 0 = forward once per round, otherwise the direction (-1: backwards)
		int cur;                     // the next frame, -1 = finished
		unsigned next;               // when it is due (ms)
		unsigned start;              // delay before the first frame (the `delay` argument)
	};
	int addAnimation(int picNum, int count, int step, unsigned start);
	void startAnimations();
	void drawFrame(const Legend::PicImage &f);

	std::vector<Animation> _anims;
	unsigned _now;
	int _volume;                         // the music volume 1..10 of the Music/Voice dialog
	const Common::GameFiles &_files;
	Game *_game;
	MainScreen _ms;
	std::function<int(int)> _systemHook;
	Trace *_trace = nullptr;
	void note(const std::string &text) {
		if (_trace && (_trace->text.empty() || _trace->text.back() != text))          // (a text box shows its words through the text window as well)
			_trace->text.push_back(text);
	}
	int system(int what) { return _systemHook ? _systemHook(what) : 0; }
	/** game_over_dialog (the loop of sub_1EDBC): "Start over / Restore / Undo / Quit" until one of them has been done. */
	void gameOverDialog();
	/** The matchsticks puzzle (xanth/puzzle_matchsticks.cpp, sub_69FF7 of the original): returns how many of the eleven figures are solved. `first`: the player has not been through them all yet. */
	friend class MatchsticksPuzzle;
	int matchsticks(bool first);
	Legend::Surface _screen;
	Legend::TextWindow _text;
	std::vector<std::string> _verbs, _extraVerbs;

	int _picNum;                         // the room picture loaded (-1 = none)
	Legend::PicImage _room;              // its picture and palette
	std::vector<byte> _roomPixels;       // the pixels with the overlays that are drawn
	std::vector<byte> _roomBase;         // the pixels of the room picture alone
	bool _drawn[128];                    // per record of the current overlay table (the longest, the Barrow maze, has 76): is its picture XORed into the pixels
	unsigned _compass;                   // the arrows that are drawn
	bool _frameDrawn;
	int _mouseX, _mouseY;
	std::string _hover;
	bool _paging;                        // the text of this turn is longer than the grown window: "- MORE -" pages (set_window_pause?)
	bool _expanded;                      // the text window has grown over the inventory
	unsigned _framesPlayed = 0;
	Legend::Surface _behindDialog;               // the screen under a Restore dialog that is still shown
	bool _dialogKept = false;
	bool _textFlushed = false;           // the text so far was shown for good (wputchar(0x0B)): the next text replaces it instead of following it
	std::vector<std::string> _turnText;  // what was printed since the command began (printed again when the window grows)
	std::vector<byte> _below;            // what it covers
	InputSource *_input;
	int _convPicW, _convPicH, _convBubbleRight, _convMenuBottom;
	int _selectedVerb;
	struct Cell {
		int x, y, obj;
	};
	std::vector<Cell> _cells;            // the icons drawn in the inventory (24 x 20 each)
	int _inventoryCount;
	int _inventoryScroll;                // first of the carried things shown (word_85024)
	int _selectedObj;                    // the first thing of the sentence (word_85012): its cell has a yellow background
	std::vector<int> _disabledRegions;   // hotspots switched off for this picture: region numbers (1-based) and object ids
	std::vector<int> _disabledObjects;
	Legend::RgnFile _rgn;
	int _rgnFile;
};

} // namespace Xanth

#endif
