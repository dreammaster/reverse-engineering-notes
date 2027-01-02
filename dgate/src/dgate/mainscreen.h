/* The main screen: the picture of the room, the text below it, the people and things the player has with them, the compass, the verbs, and the command
 * that is being put together (original: 0x10260 - 0x135F0, 0x15390 - 0x15540, 0x61500 - 0x61D00, 0x62490 - 0x62AB0).
 *
 * It is the Stage of the rules, and it has the loop that waits for the player. Rules wait themselves, for a key or the end of an animation, by calling
 * back into it; everything that waits goes through pass(), and stops when leaving() is true, that is, when the game that is running isn't wanted any more.
 *
 *   mainscreen.cpp    loop, time, the whole screen
 *   roomview.cpp      the room: picture, overlays, animations
 *   command.cpp       what mouse and keys do
 *   talkscreen.cpp    conversations
 *   dialogs.cpp       options, help, undo and the like
 *   savescreen.cpp    saving and restoring
 *   screens/          magic, books, puzzles and maps: each has a screen of its own
 *   automap.cpp       the map that can be there instead of the room */
#ifndef DGATE_MAINSCREEN_H
#define DGATE_MAINSCREEN_H

#include <deque>

#include "dgate/host.h"
#include "dgate/layout.h"
#include "dgate/logic/logic.h"
#include "dgate/region.h"
#include "dgate/tables/screen.h"
#include "legend/textwindow.h"

namespace DGate {

/** Animations of the room, or of a person. */
struct Animation {
	std::vector<Picture> frames;
	int direction = 0;               // 0: from the first to the last and again; otherwise there and back, the direction it goes now
	int next = 0;                    // -1: over
	uint32 due = 0;
	bool active = false;
	uint32 callback = 0;
};

class MainScreen : public Stage {
	friend class SpecialScreen;
	friend class BookScreen;
	friend class LandingScreen;
	friend class CutsceneScreen;
	friend class VideoScreen;
public:
	enum Request { kNothing, kQuit, kRestart, kRestore, kUndo, kTutorial, kTutorialOver };

	MainScreen(Host &host, const Common::GameFiles &files, GameState &state, Random &random, const ProgramText &program, const Layout &layout);
	/** False if a file is missing. */
	bool load();
	void setLogic(Logic &logic, const Text &text) {
		_logic = &logic;
		_texts = &text;
	}

	/** Until something is requested. */
	void play();
	Request request() const { return _request; }
	/** Before a game starts, if there are savegames: "Restore?" True if one was chosen, it is wanted(). */
	bool restoreFirst();
	void playIntro();
	/** Until the line is over or the player goes on. */
	void speakUntilRead(int voice);
	void speakAll();
	/** The function that the rules have set. */
	void doRegular();
	/** The first request counts: the rules may go on for a while and ask for something else. */
	void ask(Request request) {
		if (!leaving())
			_request = request;
	}
	/** The state for kRestore or kUndo. */
	const GameState &wanted() const { return _wanted; }
	/** It isn't a conversation or another special screen. */
	/** What can be clicked. */
	const RegionMap &regions() const { return _regions; }
	bool isWhole() const { return _regions.hasWindow(Layout::kPictureWindow); }
	/** After an undo: the screen stays, but nothing is going on any more. */
	void resume();
	/** The empty text window, then a text. */
	void showOnly(const std::string &text);
	/** The new game that has just started is played by a list of what a player has done. */
	void startTutorial();
	bool leaving() const { return _request != kNothing; }
	/** To be called for another game, before anything is drawn. */
	void reset();

	const Screen &screen() const { return _screen; }
	Screen &screen() { return _screen; }
	/** What the player sees as a pointer; null while it is hidden. */
	const Pointer *pointer() const;
	const Pointer *_shownPointer;

	// Stage
	void turnStarts() override;
	void print(const std::string &text) override;
	void showWindow(const std::string &text) override;
	/** The same in the middle of the screen. */
	void showMapText(const std::string &text);
	void showCommand(int offered, int verb, int obj, int obj2, int verb2, int obj3) override;
	void speak(int voice) override;
	void redraw(int what) override;
	void drawRoom() override;
	void drawParty(int count, bool always) override;
	void selectPictureWindow(int) override {}
	void showPictures(int background, int picture, int count) override;
	void drawPicture(int picture, int frame) override;
	void fullScreenPicture(int picture) override;
	void hideOverlays(uint32 table, int count) override;
	int drawOverlays(uint32 table, int count) override;
	void highlight(uint32 table) override;
	void clearHighlights() override;
	void hidePointer() override { _pointerHidden++; }
	void showPointer() override { _pointerHidden--; }
	void busyPointer() override { _pointer = kBusyPointer; }
	void unloadPictures() override;
	void stopAnimations() override;
	int loadAnimation(int picture, int count, int direction, int startTime) override;
	void setAnimationCallback(int slot, uint32 function) override;
	void removeAnimation(int slot) override;
	void startAnimation(int slot) override;
	void startAnimations() override;
	void pauseAnimation(int slot) override;
	void showFrame(int picture, int count, int backwards) override;
	void animate(int time) override;
	void animateUntilInput(int times) override;
	void animateUntil(uint8 &flag) override;
	void nextFrame010() override;
	void animateDwarf() override;
	void drawWorker(int frame) override;
	void playSound(int id, int how, uint32 whenDone) override;
	void stopSound(int id) override { _host.stopSound(id); }
	void fadeInSound(int id) override;
	void fadeOutSound(int id) override;
	bool isSoundPlaying(int id) override { return _host.isSoundPlaying(id); }
	void setRegular(uint32 function) override { _regular = function; }
	void playMusic(int tune, uint32 chooser) override;
	void setSoundVolume(int id, int volume) override { _host.setSoundVolume(id, volume); }
	void speakNow(int voice, uint32) override { speakUntilRead(voice); }
	bool hasVoices() override { return _sound.voices; }
	int waitForInput(int time) override;
	void waitForRelease() override;
	void setTimeout(int time) override { _timeout = _host.time() + (uint32)time; }
	bool isTimeout() override { return (int32)(_host.time() - _timeout) >= 0; }
	void conversationStarts(int picture) override;
	void conversationEnds() override;
	bool hasVoice(int voice) override;
	void conversationText(int number, const std::string &text, int voice, Following following) override;
	int chooseLine(const std::vector<std::string> &lines, int selected) override;
	void speakLine(int voice) override;
	void changePortrait(int picture, int frame) override;
	void changePalette(int picture) override;
	int readBook(int book, int page) override;
	int chooseSpell() override;
	int choosePlace(int realm, uint32 how, int start) override;
	void playCutscene(uint32 name, int number, uint32 function) override;
	int pipePuzzle() override;
	int valvePuzzle() override;
	int clockPuzzle() override;
	int boardPuzzle() override;
	int focusPuzzle(int which) override;
	void shipLeaves(int how) override;
	void nexusVideo() override;
	int gatewayVideo() override;
	void ending() override;
	void gameOver() override;
	void quit() override { ask(kQuit); }

	/** A box with buttons; returns the number of the one that was chosen, from 1. Esc is the last one. */
	int choose(const std::string &title, const std::vector<std::string> &buttons);

private:
	enum PointerKind { kNormalPointer, kBusyPointer, kWaitPointer, kBackPointer, kForwardPointer /* the last two only on small screens */ };
	enum { kMaxAnimations = 5, kNeverDue = 0x7FFFFFFF, kMaxOverlays = 128 };
	/** The text covers the inventory if it is long; either of them can be seen. */
	struct TextOverlay {
		enum { kNoOverlay, kTextShown, kInventoryShown };
		int state = kNoOverlay;
		Picture text, under;
	};

	// ---- mainscreen.cpp
	SavedVars &vars() { return _state.vars; }
	SceneVars &scene() { return _logic->sceneVars(); }
	const Box &window(int number) const { return _layout.windows[number]; }
	/** Everything that waits calls this: takes in what the player does, lets sounds and, if wanted, animations go on, and shows the screen. */
	void pass(bool animations);
	/** Takes the next event that is a key or a click. */
	bool takeInput(Event &event);
	bool inputWaiting() const;
	bool animationsWanted();
	void forgetInput();
	void fadeOut();
	void fadeIn();
	/** Shows the palette, or fades in from black. */
	void showPalette();
	/** A picture of the interface. */
	void drawPart(int picture, int x, int y, int frame = 0);
	void drawInventory();
	void drawThings(const std::vector<PartyMember> &things, size_t first, int window, int x1, int x2);
	void highlightThing(int window, int object);
	void highlightRegion(int window, int region);
	void drawCompass(uint32 directions);
	int drawVerbs(const std::vector<int> &verbs, int y);
	std::string verbName(int verb) const { return _logic->verbName(verb); }
	void flushText();
	void clearText();
	int textHeight(const Legend::Font &font, const std::string &text, int width) const;
	void setOverlay(int mode);
	void drawMapButton();
	int verbLine() const { return _menuFont.lineHeight() - _layout.verbOverlap; }

	// ---- roomview.cpp
	bool updateAnimations(int loop);
	void animationDone(Animation &a);
	void animationCallback(uint32 function, int frame, int slot);
	uint32 frameTime(const Picture &frame);
	void showRoomFrame(const Picture &frame);
	bool loadFrames(int picture, int count, std::vector<Picture> &out);
	void moveRoomRegion(int region, const Tables::SmallBox *box);
	void figurineDone(int which, int frame);
	void replaceAnimation(int32 &slot, int picture, int count, int direction, int startTime, uint32 callback);

	// ---- command.cpp
	void handleEvent(const Event &event);
	void pointerMoved();
	void clicked(int button);
	void keyPressed(int key);
	/** One of the buttons at the left is seen going down. */
	void pressAction(int button);
	void doAction(int button);
	void processCommand();
	/** Forgets the command that is being put together. */
	void resetCommand();
	/** What the command line shows; run: carry it out if it is complete. Returns true if it will be. */
	bool command(bool run, int verb, int obj, int obj2, int verb2, int obj3);
	void restoreCommandLine();
	void highlightVerb(int verb, int y);
	int verbY(int verb, int obj);
	/** The verb under the pointer; y becomes the top of its line. */
	int verbAt(int region, int &y);
	void clearObjectVerbs();
	void scrollInventory(int direction);
	int clickCompass(int x, int y);
	void go(int direction);
	void showMap(bool on);
	void showInventoryAgain(bool forGood);
	void verbKey(int verb);
	void shorten(Logic::Offer &offer) const;

	// ---- talkscreen.cpp
	/** Until the last picture. */
	void showTextBox(const Box &box, const std::string &text);
	void loadRegions(int picture, int window, RegionMap &out) const;
	void playSequence(const Tables::Sequence &sequence);
	void startSequence(const Tables::Sequence &sequence);
	void drawPortrait();
	/** The person as it is on the screen now becomes the picture between the animations. */
	void keepPortrait();
	void closePortrait();
	void idle();
	void scheduleIdle();
	void finishIdle();
	void drawSpeech(const Box &box, const std::string &text);
	void drawTalkBox(const Box &box);
	void drawLine(const std::string &line, const Box &box, int y, bool selected);

	// ---- dialogs.cpp
	/** Boxes over the screen: the backdrop with a double bevel; returns what was there, to be drawn again afterwards. */
	Picture openBox(const Box &box);
	void drawButton(const Box &box, const std::string &label);
	/** The button is seen going down until the mouse button is released. */
	void pressButton(const Box &box);
	/** Yes or no. */
	bool confirm(const std::string &question);
	std::string programText(uint32 address) const { return _program.string(address); }
	void askToQuit();
	void options();
	void soundOptions();
	void drawVolume();
	void drawToggle(int which, bool on);
	void useSoundSettings();
	void showScore();
	void undo();
	void help();
	/** "x, y, width, text" at a place of its own. */
	void showHelpPage(const std::string &page);
	void tutorialGoesOn();

	// ---- savescreen.cpp
	struct SaveList;
	void save();
	void restore();
	/** The player chooses a savegame; it is asked for as a request. */
	bool pickSave();
	/** The number of a savegame; -1 for none. */
	int chooseSave(bool restoring, std::string &title);
	void readSaves(SaveList &list);
	void drawSaveWindow(const SaveList &list, bool restoring);
	void drawSaveInput(const SaveList &list);
	void drawSaveList(const SaveList &list);
	int sliderY(const SaveList &list) const;
	void dragSaveList(SaveList &list, int y);
	void clickSaveList(SaveList &list, int x, int y);

	// ---- automap.cpp
	void drawMap();
	void clearMap();
	void drawMapRooms();
	void drawConnection(int x, int y, int dx, int dy, int lengthX, int lengthY);
	void mapLine(int x1, int y1, int x2, int y2, int color);
	int clickMap(int x, int y);
	struct MapPlace {
		int room;
		int row, column;             // in the catacombs
		bool operator==(const MapPlace &o) const { return room == o.room && row == o.row && column == o.column; }
	};
	/** Where an exit leads: false if nowhere. visited: in the catacombs. */
	bool mapExit(const MapPlace &from, const Logic::MapExit &exit, MapPlace &to, bool &visited);
	int mapIcon(const MapPlace &place);

	Host &_host;
	const Common::GameFiles &_files;
	GameState &_state;
	Random &_random;
	const ProgramText &_program;
	const Layout &_layout;
	Logic *_logic;
	const Text *_texts;
	PictureStore _pictures;
	Screen _screen;
	Screen *_front;                      // what is seen: _screen, or that of a special screen
	RegionMap _regions;
	Legend::Font _textFont, _menuFont, _listFont, _helpFont;
	Pointer _pointers[8];                // of PointerKind; from 3 on for small screens
	int _pointer, _pointerHidden;
	Request _request;

	// Other states of the game
	GameState _wanted, _beforeTurn;
	bool _canUndo;

	// Sound
	struct SoundSettings {
		bool music, sounds, voices, haplo;           // haplo: he speaks, too
		int volume;                      // of the music, 0 .. 127
	} _sound;
	int _tune;

	// The tutorial
	struct Tutorial {
		bool active = false;
		std::string script;
		size_t next = 0;                 // position in the script
		uint32 last = 0, now = 0, due = 0;           // its time stands still if the game does
	} _tutorial;

	// Input
	std::deque<Event> _events;
	int _mouseX, _mouseY, _buttons;
	bool _unseenMove;                    // the pointer has moved while something was waited for

	// The room
	Picture _room;
	int _shownPicture;
	bool _newRoomPicture, _paletteOnly;
	bool _overlayDrawn[kMaxOverlays];
	std::vector<Animation> _animations;
	bool _animating;
	int _dwarfEnd, _dwarfSet;
	int32 _galleySteamSlot;

	// Text
	std::string _buffer;
	Legend::TextWindow _textWindow;
	TextOverlay _overlay;

	// The command
	int _verb, _obj, _obj2;
	Command _input;                      // what would be carried out
	bool _useMagic;
	int _rightVerb;                      // what the right button does
	int _hoverVerb, _hoverObject;        // under the pointer
	int _litVerb, _litY;
	Picture _underCommand;
	std::vector<int> _globalVerbs, _objectVerbs;
	bool _globalVerbsChanged;
	int _verbsEnd, _objectVerbsEnd;
	bool _commandPosted;

	// Party and inventory
	int _shownParty;                     // for how many people the windows are
	const Layout::Party *_party;
	int _scroll;
	std::vector<PartyMember> _things;    // icon and object, as in the party
	int _magicRegion;
	int _magicPicture;
	uint32 _compass;                     // arrows that are lit

	// Conversations
	struct {
		bool shown = false, moving = false, closed = false;
		Picture portrait;                // where it belongs on the screen
		Box box;
		const Tables::Portrait *moves = nullptr;
		const Tables::Sequence *next = nullptr;      // idle, from `due` on
		uint32 due = 0;
		int listTop = 0;
	} _talk;

	// The map
	MapPlace _mapPlace;
	bool _exitUp, _exitDown;

	uint32 _timeout;
	uint32 _regular;
	std::deque<int> _voices;         // to be spoken after the command
};

} // namespace DGate

#endif
