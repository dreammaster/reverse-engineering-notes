/* The rules of the game: what a command does, moving between rooms, and what happens as time passes.
 *
 * command() is one turn. It carries out a verb with run(), which asks in this order until one of them answers with something other than 0: the room, the
 * player, the general rules for some verbs (beforeObjects), what holds the second object, the second object itself, the same for the first object, and
 * last what the verb does by default. Each object can have a function, object001 ..., which gets a phase that says what it is asked for.
 *
 * The functions of objects, verbs, events and exits are in one file per part of the game (drevlin.cpp ...). They were made from the original by
 * tools/gen_logic.py; those with loops, and logic.cpp, rooms.cpp, contents.cpp and conversation.cpp, are written by hand. What is said in conversations is
 * data (dialogs.cpp), what it does is in menus.cpp. tests/compare_rules.py checks all of them. */
#ifndef DGATE_LOGIC_LOGIC_H
#define DGATE_LOGIC_LOGIC_H

#include <deque>

#include "dgate/logic/data.h"
#include "dgate/logic/scenevars.h"
#include "dgate/logic/stage.h"
#include "dgate/random.h"
#include "dgate/tables/names.h"
#include "dgate/text.h"

namespace DGate {

struct Command {
	int verb, dobj, iobj;
};

class Logic {
public:
	/** For comparisons: every conversation becomes this one. */
	void setOnlyConversation(int id, int picture) { _onlyTalk = id; _onlyPicture = picture; }
	typedef int (Logic::*ObjectFunction)(int phase);
	typedef int (Logic::*ExitFunction)(bool going);
	typedef int (Logic::*EventFunction)();
	typedef int (Logic::*VerbFunction)();
	typedef int (Logic::*MusicFunction)();
	typedef void (Logic::*MenuFunction)(int line);

	/** Directions of exits. */
	enum Direction { kNorth = 1, kNortheast, kEast, kSoutheast, kSouth, kSouthwest, kWest, kNorthwest, kUp, kDown };
	enum { kNeverHappens = 0x7FFF };
	/** Commands within commands. */
	enum { kDeepest = 50 };
	/** For name(). */
	enum { kName = Text::kName, kThe = Text::kThe, kA = Text::kA, kSubject = Text::kSubject, kPossessive = Text::kPossessive, kObject = Text::kObject,
		kReflexive = Text::kReflexive, kCapital = Text::kCapital, kPeriod = Text::kPeriod, kVerb = Text::kVerb };

	Logic(World &world, Text &text, const ProgramText &program, Random &random, Stage &stage);

	/** One turn: what the player told to do, and what happens then. For Verb::Go, dobj is the direction. */
	/** What Stage::setRegular has been given. */
	void goOn(uint32 function);
	void command(int verb, int dobj, int iobj);
	/** Commands that rules have asked for, to be done as if the player had given them. */
	std::deque<Command> &posted() { return _posted; }
	/** The state is that of another game; nothing goes on of what was running. */
	void startAgain() {
		_posted.clear();
		_depth = _repeats = 0;
	}

	/** Carries out a verb, as part of a command. Returns 0 if nothing answered. */
	int run(int verb, int dobj, int iobj);
	/** Asks the function of an object. */
	int callObject(int obj, int phase);

	// Time
	/** untilSomething: stop as soon as something has happened. */
	void advanceTime(bool untilSomething, int turns);
	void setEvent(int id, int turns);
	void removeEvent(int id);
	int turnsLeft(int id) const;
	int fireEvent(int id);

	void joinParty(int obj);

	// Rooms
	int goToRoom(int room);
	int goDirection(int direction);
	/** A bit for each direction that can be gone, north = 1. */
	uint32 exitDirections();
	/** Where a function of kExitFunctions leads; !going: only asked for the compass, it must not say or do anything. */
	int exitTo(int function, bool going, int direction);
	void describeRoom(int phase);
	/** The picture of a room as things are now; -1 if it has none. */
	int roomPicture(int room) const;
	/** To be called by the stage with the picture it has drawn. */
	void setShownPicture(int picture) { _shownPicture = picture; }
	void startRoomMusic(int room);
	/** Finds what gives light; returns the object, or 0 in the dark. */
	int updateLight(bool tell);

	SceneVars &sceneVars() { return _x; }

	// For the stage
	/** Something that lies over the picture of a room, or a place in it where an object can be. */
	struct Overlay {
		uint16 object, place, picture;
		uint8 attribute;
		uint16 condition;
	};
	/** The table at an address of the original; there are at least as many entries as the rules ask for. */
	static const Overlay *overlays(uint32 table);
	bool overlayVisible(const Overlay &o) const;
	/** Is the object in this room and not in something closed? */
	bool canSee(int obj) const;

	/** A command that the player is putting together. */
	struct Offer {
		enum { kNo = 0, kYes = 1, kUnusual = 2 };
		int state = kNo;                 // kNo: not complete yet; kUnusual: allowed, but looks different
		Command command = {0, 0, 0};     // as it will be carried out
		std::string text;
		size_t name = 0, nameEnd = 0, name2 = 0, name2End = 0;      // where the names of the objects are in it
		bool useMagic = false;           // the player has chosen to use magic, but not on what
	};
	/** What the command would be; without a verb the most sensible one. */
	Offer offer(int verb, int obj, int obj2);
	std::string verbName(int verb) const;

	/** For the map: every way out of a room, also those that lead nowhere at the moment (target 0). */
	struct MapExit {
		int direction, target;
	};
	std::vector<MapExit> mapExits(int room);

private:
	friend struct LogicTest;     // tools/rules_ops.cpp
	friend class MagicScreen;
	friend class BoardScreen;
	friend class BookScreen;
	friend class PipeScreen;
	struct Exit {
		uint16 room;
		uint8 direction, kind;
		uint16 target;
	};
	enum ExitKind { kRoomExit = 1, kMessageExit = 3, kFunctionExit = 4 };
	struct VerbDefault {
		int verb;
		VerbFunction function;
	};
	struct RoomPicture {
		uint16 room, picture;
	};
	struct RoomMusic {
		uint16 room;
		int16 tune;
		MusicFunction function;
	};
	struct DialogText {
		uint32 text;                     // message, address in the program, or a TextChooser
		uint16 following;                // text; from 0x8000 on: menu
		uint16 voice;
	};
	struct DialogMenu {
		uint8 count;
		uint16 first;
		MenuFunction chosen;
	};
	enum { kDialogEnd = 0xFFFF };
	struct OverlayTable {
		uint32 address;
		uint16 first, count;
	};
	/** Texts that depend on something, see chooseText. */
	enum TextChooser { kNoChooser, kElbowPipeText, kWorkerFollowsText, kWorkerSnakeText, kWorkerSnakeText2, kTeaSetText, kTeaSetText2, kEdmundCuredText, kLandingText,
		kRandomText, kDogNoMoreText, kMusicText, kRoomMusicText, kChooserCount };
	struct Spell {
		int verb, runeCount;
		uint8 runes[5];
	};

	// dispatch.cpp
	static const ObjectFunction kObjectFunctions[];
	static const EventFunction kEventFunctions[];
	static const ExitFunction kExitFunctions[];
	static const VerbDefault kVerbDefaults[];
	static const Exit kExits[];
	static const RoomPicture kRoomPictures[];
	static const RoomMusic kRoomMusic[];
	static const Spell kSpells[];
	static const int kObjectFunctionCount, kEventFunctionCount, kExitFunctionCount, kVerbDefaultCount, kExitCount, kRoomPictureCount, kRoomMusicCount,
			kSpellCount;
	// overlays.cpp
	static const Overlay kOverlays[];
	static const OverlayTable kOverlayTables[];
	static const int kOverlayTableCount;
	bool overlayCondition(int condition) const;
	// offer.cpp
	bool makesSense(int verb, int obj, int obj2, bool otherwise);
	// dialogs.cpp
	static const DialogText kDialogTexts[], kDialogLines[];
	static const DialogMenu kDialogMenus[];
	static const int kDialogTextCount, kDialogMenuCount;

	// ---- what the rules use

	// Text
	std::string text(uint32 address) const { return address >> 28 == 15 ? _text.message(address) : _program.string(address); }
	std::string name(int form, int obj) { return _text.object(form, obj); }
	std::string name(int form, int obj, const std::string &verb) { return _text.object(form, obj, verb.c_str()); }
	template<class... Args> void print(uint32 message, const Args &... args) { printArgs(_text.message(message), {TextArg(args)...}); }
	template<class... Args> void print(const std::string &format, const Args &... args) { printArgs(format, {TextArg(args)...}); }
	template<class... Args> void print(const char *format, const Args &... args) { printArgs(format, {TextArg(args)...}); }
	void printArgs(const std::string &format, const std::vector<TextArg> &args) { _stage.print(_text.fill(format, args)); }
	void printChar(int c) { _stage.print(std::string(1, (char)c)); }
	void showWindow(uint32 message) { _stage.showWindow(_text.fill(_text.message(message), std::vector<TextArg>())); }
	void showWindow(const std::string &s) { _stage.showWindow(s); }
	void speak(int voice) { _stage.speak(voice); }
	std::string numberInWords(int n) const;
	void addScore(int points, bool spaceBefore, bool newParagraph) { _stage.print(_text.addScore(points, spaceBefore, newParagraph)); }

	// Actions
	int beforeObjects();
	int useMagic();
	void postCommand(int verb, int dobj, int iobj) { _posted.push_back(Command{verb, dobj, iobj}); }
	/** Into the player's hands. */
	int take(int obj);
	void gameOver() { _stage.gameOver(); }

	// Conversations (conversation.cpp). What can be said is switched on and off, in SavedVars; what has been said, given or learnt shows only in that
	/** From a text, or from a menu, with the picture of a person. Comes back when the conversation is over. */
	void converse(int id, int picture);
	/** These return what follows. */
	int conversationText(int number);
	int conversationMenu(int menu);
	uint32 chooseText(uint32 chooser, int &voice);
	/** Of line 0 .. of a menu, or of a text or a whole menu (item -1). */
	bool dialogFlag(int id, int item) const;
	void setDialogFlag(int id, int item, bool on);
	void lineOn(int menu, int line) { setDialogFlag(menu, line, true); }
	void lineOff(int menu, int line) { setDialogFlag(menu, line, false); }
	bool allOff(int menu, int from, int to) const;
	void princeStillWants();

	// The people who come along, and the player as a dog
	void leaveParty(int obj);
	bool inParty(int obj) const;
	void nannyReads();
	void clockStrikes();
	void showParty(int count, bool always);
	void playAsDog(bool on);
	void stashThings();
	void returnThings(bool wearThem);

	// Contents of things (contents.cpp)
	int describeContents(int obj, bool nested, bool);
	int listContents(int obj, int slot);
	int countContents(int obj, int slot) const;

	// Parts of the game
	int learnSpell(int verb);
	/** Number of the page if it teaches something; negative while it hasn't been read, 0 for other pages. */
	int spellPage(int book, int page) const;
	int opposite(int direction) const;
	void pressHand(int hand);
	bool shipLampLit() const { return _v.shipLampPlaced || _w.isIn(Obj::Glowlamp477, kPlayer); }
	bool figurinesLit() const { return !_v.figurinesDarkened; }
	bool wineLeft() const { return !_v.wizardDrankWine; }
	bool workerNotInParty() const { return !inParty(Obj::DeadWorker); }
	bool snakeFree() const { return !_v.workerHoldsSnake; }
	bool bottleFull() const { return _s.eventPending(30); }
	/** The verb is the move. Returns true if the lock is open now. */
	bool movePick(int lock, int32 &step, const int *moves);
	void printBottleOwner(int obj);
	bool haveAnyBottle() const;
	/** The dog takes a bottle into its mouth, if it has none yet. */
	int takeBottle();
	static bool isBottle(int obj);
	static bool isPipe(int obj);

	// Catacombs: from a cell with a scent the way to go is known
	/** Of this cell; 0: no scent. */
	int scentDirection() const;
	/** Also in the rooms at both ends, where there is no direction. */
	bool scentHere(int &direction) const;
	void printWay(int direction);
	int32 mazeCell() const { return _v.mazeMap[_v.mazeRow][_v.mazeColumn]; }

#include "dgate/logic/handlers.inc"
#include "dgate/logic/menus.inc"

	World &_w;
	GameState &_s;
	SavedVars &_v;
	SceneVars _x;
	Text &_text;
	const ProgramText &_program;
	Random &_random;
	Stage &_stage;

	int _verb, _dobj, _iobj;             // the command that is being carried out
	int _direction;                      // for functions of exits
	int _typedVerb;                      // of the command being carried out, before run() changes _verb
	int _depth, _repeats;                // run() inside of run()
	std::deque<Command> _posted;

	int _turnLength;                     // 0 = the command takes no time
	bool _skipTime;
	int _currentEvent;                   // index in GameState::events while they are looked at
	int _shownPicture;
	int _onlyTalk = -1, _onlyPicture = 0;
	int _lastMenu, _nextLine;            // of this conversation: so that the line after the last one is offered first
	struct Rhyme {
		int voice = 0, page = 0;
	} _rhyme;
	bool _clockTicked = false;
};

} // namespace DGate

#endif
