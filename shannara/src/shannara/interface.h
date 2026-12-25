/* The interface: turns the game's state into the screen. Room pictures come from what the translated room entry asked for (Game::roomPicture / overlays),
 * the click regions from Game::picRegions(). Pictures are read from the unpacked PIC files of a folder (PictureSource). */
#ifndef SHANNARA_INTERFACE_H
#define SHANNARA_INTERFACE_H

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "common/files.h"
#include "legend/flic.h"
#include "legend/pic.h"
#include "legend/qvideo.h"
#include "shannara/game.h"
#include "shannara/portrait.h"
#include "shannara/screen.h"

namespace Shannara {

class PictureSource {
public:
	explicit PictureSource(Common::GameFiles &files, Common::GameFiles *other = NULL) : _files(files), _other(other) {}
	/** The picture `id` = file number << 8 | entry (SHANxxx.PIC); NULL if it cannot be read. */
	const Legend::PicImage *get(uint32_t id);
	/** A file from the picture folder, else from the game folder (fonts). */
	bool file(const char *name, Common::Bytes &out) { return _files.load(name, out) || (_other && _other->load(name, out)) || (_videos && _videos->load(name, out)) || (fallback && fallback(name, out)); }
	/** Where else to look for a video (the animation folders). */
	bool (*fallback)(const std::string &, std::vector<byte> &) = NULL;
	/** A folder with the videos (NNNN.Q, NNNN.FLC). */
	void setVideos(Common::GameFiles *v) { _videos = v; }

private:
	Common::GameFiles &_files;
	Common::GameFiles *_other;
	Common::GameFiles *_videos = NULL;
	std::map<int, std::unique_ptr<Legend::PicFile> > _pics;
	std::map<uint32_t, std::unique_ptr<Legend::PicImage> > _cache;
};

class Interface {
public:
	Interface(Game &game, PictureSource &pics) : _game(game), _menuObj(0), _selVerb(0), _heldFromStrip(0), _fontsLoaded(false), _px(0), _py(0), _journalPage(0), _journalPending(false), _journalArtLoaded(false), _tail(277), _fullRow(false), _dialogPos(0), _dialogWait(false), _clock(0), _animGen(0), _rand(1), _canvasDirty(true), _builtRoom(0), _pics(pics) { provideSizes(); }
	/** The room's picture and its overlays in the picture window. */
	void drawRoom(Screen &screen);
	/** The whole screen: marble frame, panels with the compass arrows of `exits`, the room, and the verb column while a menu is open. */
	bool drawScreen(Screen &screen, const Legend::Font &verbFont);
	/** Enters the current room as the original's interface does: the room entry (picture, regions, the room handler's modes 0x16 and 0x17). */
	void enterRoom();
	/** The redraw after a command that stayed in the room. */
	void refreshRoom();
	void drawMap(Screen &screen);
	void mapStep(const std::function<void()> &step);
	uint32_t _mapTime = 0;
	void provideSizes();
	/** After the game state was replaced (a restored savegame): forgets the screen's own state and enters the room again. */
	void stateReplaced();
	/** Puts the party in another room (a debugging / test aid) and enters it. */
	void gotoRoom(int room);
	Game &game() { return _game; }
	World &world() { return _game.world(); }
	int room() const { return _game.currentRoom(); }
	/** The exits of the current room as the compass shows them (bit n = direction n; sub_1D818). */
	unsigned exits();
	/** The icons of what `member` carries, newest first (sub_1D970); an icon is file << 8 | entry. */
	std::vector<uint32_t> inventory(int member);
	/** The member whose belongings the panel lists (word 0xA7E48, set by a click on a bag). */
	int stripOwner();
	/** The member or belonging under (x, y) of the panel (0 if none). */
	int panelObject(int x, int y);
	/** The verbs offered for an object (the popup menu, sub_105B0) as the words the menu shows (sub_101E8 trims the verb's name at its first blank-separated tail). */
	std::vector<std::string> verbMenu(int obj);

	/** What a click did: nothing, opened an object's verb menu, or ran a command (verb, direct object). */
	struct ClickResult {
		enum Kind { kNothing, kMenu, kCommand, kGo } kind;
		int verb, dobj, iobj;
		int actor;                   // who does it (word 0xCD920): the member who carries the first object, else Jak
		ClickResult() : kind(kNothing), verb(0), dobj(0), iobj(0), actor(3) {}
	};
	/** The compass direction (0 = north, clockwise; 8 directions) under (x, y), or -1. */
	static int compassDirection(int x, int y);
	/** A left click at (x, y) of the screen. A click on an object of the picture opens its verb menu (right column, rows of 22 from y = 70); a click on a row runs the verb. */
	ClickResult click(int x, int y);
	/** Runs the command a click settled; returns the text it printed (what the message window shows), pieces joined by a space. */
	std::string run(const ClickResult &r);
	/** A settled command with everything a click does around it (undo copy, message, the room's redraw, conversations). */
	void perform(const ClickResult &r);
	/** The command made of a verb (0: the game chooses) and one or two objects; kNone while it still lacks a part. menuVerbs() are the rows of the last verbMenu(). */
	ClickResult buildCommand(int verb, int dobj, int iobj);
	struct PartyMember {
		int picture, object;
	};
	/** The members shown in the inventory panel, the first one first. */
	std::vector<PartyMember> party();
	const std::vector<int> &menuVerbs() const { return _menuVerbs; }
	/** A routine of the original outside a command (a menu): its text becomes the message, its conversations and cutscene start. */
	void runRoutine(const std::function<void()> &routine);
	/** The UNDO button: back to the state before the last command. */
	void undoLast();
	/** The tutorial's starting place (sub_1F720), on a new game. */
	void tutorialSetup();
	/** The label the original shows over the picture's lower edge for the object under (x, y) (its default command, "Look at the branches"), or "" over nothing. */
	std::string hoverLabel(int x, int y);
	std::string commandText(int obj, int iobj = 0, int verb = 0);
	// ---- a playing session: the pointer, the message, the screen ----------------------------------------------------------------------------
	/** Starts a game session in the current room (loads the fonts, enters the room). */
	bool begin();
	void pointerMoved(int x, int y) { _px = x; _py = y; }
	/** A click: what it does is settled by click(); a settled command runs, its text becomes the message, a move to another room enters it. */
	void pointerClicked(int x, int y);
	/** The right button: drops the command being built (the verb, the object, who acts), wherever the pointer is (handle_click_event?). */
	void rightClicked();
	/** The whole screen for the current state (message window, hover name, menu). */
	bool render(Screen &screen);
	/** The conversation that is on the screen (queued by show_dialog_), one line at a time; a click moves on. */
	/** The journal (the object the game puts in the hand at the start): open after the click that follows picking it up, shown a page at a time from the game's journal table. */
	bool journalOpen() const { return _journalPage > 0; }
	int journalPage() const { return _journalPage; }
	void closeJournal();
	void openBook(uint32_t book);                    // the viewer on a book (Game::kJournalBook or another descriptor), page 1
	void journalKey(int ch);                         // '+' / '-' turn pages
	bool dialogActive() const { return _dialogPos < _dialog.size(); }
	struct DialogLine {
		unsigned speaker;        // the descriptor's layout/speaker word
		bool narration = false;  // printed text between spoken lines: shown in the message window
		std::string text;
		uint32_t portrait;       // the portrait picture (SHANxxx.PIC id)
		uint32_t record = 0;     // the speaker's record (0xC2876...), 0 for none
		int pause = 0;           // printed text that moves on by itself after this long (ms)
		unsigned voice;          // the recording of the line (NNNN.mp3: the descriptor's number; the front end plays it if the file exists)
		std::vector<Game::CutEvent> cut;   // an animation instead of words to click through: it plays, then the next line
	};
	/** A cutscene plays (what play_cutscene? recorded, see cutscene.cpp): videos (FLC), voices, pauses and conversations in order; a click skips the step. */
	int actor() const { return _actor; }           // the member picked to act (a click on their portrait), 0 for none
	bool cutsceneActive() const { return _cutActive; }
	/** An animation among the lines of a conversation plays now (startLineCut, or the conversation reaching it). */
	bool lineCutActive() const { return _lineCut; }
	/** The opening of the game (sub_238C8): the Legend logo, the title while its tune plays, the story; then the new game starts (startGame). */
	void startIntro();
	bool introActive() const { return _intro; }
	/** What the first room says to a new game (sub_1DA04: its handler's events 0x19 and 9). */
	void startGame();
	void startLineCut(const std::vector<Game::CutEvent> &events);
	/** A choice inside a cutscene (Game::cutChoice): plays the recorded steps and then stays on the last frame until cutRelease(). */
	void cutHold();
	bool cutHeld() const { return _cutHeld; }
	void cutRelease();
	/** The choice under a click on the held frame, 0 for none: mode 1 up (1) or down (2), mode 2 left (3) or right (4). */
	static int cutChoiceAt(int mode, int x, int y);
	void startCutscene();
	/** The line on show is spoken. */
	void speakLine();
	/** Starts a conversation at descriptor `id` (what show_dialog_ queues). */
	void startDialog(unsigned id, unsigned speaker);
	const std::vector<DialogLine> &dialogLines() const { return _dialog; }
	/** The lines of queued conversations, and one of them as the screen showing it; used by a front end for the lines spoken during a fight. */
	std::vector<DialogLine> linesFor(const std::vector<Game::Dialog> &dialogs);
	bool renderDialogLine(Screen &screen, const DialogLine &line);
	/** Time passes for the speaker of `line` (the mouth, the eyes); true when the picture changed. */
	bool animatePortrait(const DialogLine &line, uint32_t ms);
	/** True once the line's recording has played to its end: the line then gives way by itself. `heard` (false to begin with) is the caller's;
	 * a line whose recording never started (voice off, no file) waits for a click. */
	bool voiceOver(const DialogLine &line, bool &heard) const {
		if (!line.voice || !_game.voiceOn || !_game.sound)
			return false;
		if (!_game.sound->voicePlaying())
			return heard;
		heard = true;
		return false;
	}
	/** A key of the main screen (handle_key_event?'s menus): H / ? / F1 help, Q / Esc quit, S / F5 save, R / F6 restore; a character, or 0x13B.. for F1.. . */
	bool keyPressed(int key);
	/** Called before a command changes the game (the front end keeps the state for UNDO). */
	std::function<void()> beforeCommand;
	/** Time passes (milliseconds): the room's picture animations (load_pic_sequence?) run on the original's rules, each frame XORed onto the picture. */
	void advance(uint32_t ms);
	const std::string &message() const { return _message; }
	bool menuOpen() const { return _menuObj != 0; }
	const std::vector<std::string> &menuWords() const { return _menuWords; }

private:
	void nextLine();
	PortraitAnimator _portrait;
	bool _saidBeforeCut = false;     // the running command's text so far was shown before its video
	bool _heard = false;             // the line's recording has been playing
	int _pauseSpent = 0;             // of a line that moves on by itself
	std::string _afterDialog;        // what was printed after the conversation: the message when it ends
	void setMessage(const std::string &text);
	Game &_game;
	int _menuObj;
	int _selVerb;                           // a verb picked from the menu that waits for its second object (0: none)
	int _heldFromStrip;                     // the object in the hand that was chosen from the inventory strip (it stays in the strip)
	size_t _stripRow = 0;                  // the first row of the inventory strip shown (the arrows scroll by a row of five; an assumption, no oracle frames)
	std::vector<uint32_t> _stripObjects;   // the object behind each icon of the inventory strip as last drawn
	InterfaceArt _art;
	Legend::Font _font101, _font110;
	bool _fontsLoaded;
	int _px, _py;
	std::string _message;
	std::vector<DialogLine> _dialog;
	size_t _dialogPos;
	int _journalPage;                // 0: closed
	uint32_t _book = Game::kJournalBook;      // the book in the viewer
	bool _journalPending;            // the journal was just picked up: the next click opens it
	enum JournalEdit { kNoEdit, kFind, kNote, kNotFound };     // the box that is being typed into
	JournalEdit _edit = kNoEdit;
	std::string _editText, _sought;
	int _found = 0;                  // the record the last Find showed, 0 for none
	bool _inNotes = false;           // the Notes tab has been taken (Index goes back)
	void journalTab(int x, int y);
	bool journalType(int key);
	void findStep(int dir);
	Screen::JournalArt _journalArt;
	bool _journalArtLoaded;
	Legend::Font _font102;
	struct JournalLink {
		int y0, y1, page;
	};
	std::vector<JournalLink> _journalLinks;   // the entries of the page that lead to another page
	bool _dialogWait;                // the message that came with the conversation has to be dismissed first
	Legend::Font _font010;
	void collectDialogs();
	// the picture window's pixels as the original keeps them (the room, its overlays, the animation frames XORed on) and the animations' state (update_animation)
	struct Seq {
		int cur, dir;
		bool active;
		uint32_t next;
	};
	std::vector<byte> _canvas;
	std::vector<Seq> _seq;
	// cutscene playback
	void cutNext();
	void cutSkip();
	bool cutRunning() const { return _cutActive && (!dialogActive() || _lineCut); }
	bool _lineCut = false;
	bool _intro = false, _titleOn = false;
	void endIntro();
	int _cutY = -1, _cutFrameNo = 0;
	std::vector<std::pair<int, int> > _cues;
	void cutCues();
	std::vector<Game::CutEvent> _heldCut;   // the video waiting behind a line's animation
	size_t _heldPos = 0;
	bool _heldActive = false;
	Screen _before, _frames;         // the screen before the command, and as a handler's animation changes it
	bool _picShown = false, _picOn = false, _picBack = false;
	int _picFirst = 0, _picCount = 0, _picIndex = 0, _picWait = 0;
	void cutDraw(Screen &screen);
	void cutLoadVideo(const std::string &name);
	void cutTick(uint32_t ms);
	int _actor = 0;
	bool _cutActive = false;
	bool _cutHold = false, _cutHeld = false;
	std::vector<Game::CutEvent> _cut;
	size_t _cutPos = 0;
	int _cutWait = 0;                // ms the current step still takes (Delay, Voice)
	int _cutSound = 0;               // the sound the step waits for (0: none)
	bool _cutVideoFg = false;        // a video with a fixed number of loops runs in front: the step ends with it
	int _cutLoops = 0;
	int _cutAcc = 0;
	bool _cutFlicOk = false;
	Legend::FlicPlayer _cutFlic;
	Legend::QVideo _cutQ;
	bool _cutIsQ = false;
	bool cutFrame();                // the next frame of the video (false at its end)
	Common::Bytes _cutData;
	uint32_t _clock;
	unsigned _animGen;
	uint32_t _rand;
	bool _canvasDirty;
	std::vector<Screen::JournalText> journalEntries(int page);
	bool openJournalArt();
	uint32_t _builtRoom;
	std::vector<uint32_t> _builtOverlays;
	void syncAnimations();
	void updateAnimations();
	uint32_t picDelay(const Legend::PicImage &p);
	bool _fullRow;
	int _tail;                       // the strip left by the last full-height message (the game starts with the 3-line arrival message, whose last line ends at 276)
 public:
	void setTail(int t) { _tail = t; }
 private:
	std::vector<int> _menuVerbs;
	std::vector<std::string> _menuWords;
	PictureSource &_pics;
};

} // namespace Shannara

#endif
