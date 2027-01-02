/*
 * The engine the room DLLs run on: it answers the calls they make (roomvm.h) with objects in their own layout and drives the port's Game (game.h)
 * with what they ask for - characters, their sequences, speech, walk regions, scripts, conversation menus and room changes.
 *
 * One RoomEngine lives as long as the story: the QGGame object, the hero and the other singletons stay in guest memory from room to room, so the
 * story flags the rooms keep in QGGame are simply there the next time a room looks. enterRoom() loads a room DLL and gives it a fresh Game (the
 * room's world); what it creates is released by leaveRoom().
 *
 * Fights are in roomcombat.cpp. What is not modelled: the hero's walking outside them (the hero is simply there) and most of what worn
 * equipment does. Sounds are not placed in the room: each is heard at the volume the room sets, wherever it comes from.
 */
#ifndef QFG5_ROOMENGINE_H
#define QFG5_ROOMENGINE_H

#include "effects.h"
#include "combat.h"
#include "game.h"
#include "hero.h"
#include "inventory.h"
#include "mixer.h"
#include "model.h"
#include "music.h"
#include "options.h"
#include "roompanel.h"
#include "roomvm.h"
#include <deque>
#include <map>
#include <set>
#include <memory>
#include <set>
#include <string>
#include <vector>

/// What the engine needs from whoever hosts it.
class RoomClient {
public:
	virtual ~RoomClient() {
	}
	/// Message tree `number`, or NULL. It must stay valid until the next call of enterRoom().
	virtual const QgmTree *tree(int number) = 0;
	/// The sound effect or piece of music of resource `id` (HDN.SPK, type 11), NULL if there is none. Without it every sound lasts a second.
	virtual SoundPtr sound(uint32_t id) {
		return SoundPtr();
	}
	/// Where the sounds are heard, or NULL.
	virtual Mixer *mixer() {
		return 0;
	}
	/// The number of sub-frames of an animated graphic (CDN.SPK, type 2) and the time each is shown; false if there is none.
	virtual bool graphicInfo(uint32_t id, int *subs, int *delayMs) {
		return false;
	}
	/// The width of a line in the font of the engine's pages, for cutting text to fit them.
	virtual int textWidth(const std::string &text) {
		return 6 * (int)text.size();
	}
};

struct RoomPerson {
	uint32_t obj;          ///< QGCharacter (the address the factory returned)
	uint32_t id;           ///< what FindObject knows it by
	int model;             ///< model number: its animations are model * 100 + n
	int actor;             ///< handle in the world
	int entry;             ///< entry point it stands at
	uint32_t callback;     ///< gets clicks first, 0 none
	int tree, noun;        ///< its lines (SetMessageTree), tree 0 none
	std::string name;      ///< what the room calls it, empty if nothing
	bool hidden;           ///< its model is out of the scene
	int item;              ///< an item lying there, 0 for a character
	int count;             ///< and how many of it
	std::vector<std::pair<int, uint32_t> > route;   ///< its patrol: entry points to walk to, with the wait in ms before each
	bool posted;           ///< the room has given it a post to keep
	double post[3], postYaw;   ///< where that is, and the way it faces there
	size_t leg;            ///< the next of them
	uint32_t legDueMs;     ///< when it sets out, 0 while it is not waiting to
	double scale;          ///< feet per unit of a prop's model, 0 for a character (a twelfth)
	double size;           ///< how much larger or smaller the room draws it, 0 as it is
	/* QGModel +0x30 to +0x3C: each part of a model has a count that starts at 1, and is drawn while it is above 0 */
	int partsCount;                  ///< what has been added to every part's
	std::map<int, int> partCounts;   ///< and to one's
	/* QGModel +0x40 and +0x44: how far it can be seen through, 0 solid to 1 not at all, going from one to the other over fadeMs */
	double clearFrom, clearTo;
	uint32_t fadeStartMs, fadeMs;
	uint64_t hiddenParts() const;    ///< a bit for each part that is not drawn
	/* QGModel +0x0C and +0x10: the room picks one of the model's animations and poses it at a frame of it */
	int poseAnim;                    ///< 1 + its number (model * 100 + n), 0 the one the character is in
	int poseFrame;
	uint32_t posedUnder;             ///< the animation the character was in then, 0 not posed: a new one takes over
};

/// A character that is a monster.
struct Foe {
	uint32_t obj;
	int actor, model;
	combat::Monster monster;
	int health;
	bool fighting, dead, calm, canAttack;
	bool passive;          ///< the room has given it a kind below 4: it starts no fight on its own
	bool apart;            ///< it died by coming apart: there is no body left
	bool searched;         ///< its body has been gone through
	uint32_t burn;         ///< what particles have burnt and is not yet taken off, in 65536ths of a point
	uint32_t burnBy;       ///< and the casting they were of (SpellStream::id)
	/** The dragon (model 100): on the ground, taking off, in the air or coming down. */
	enum Flight { kGrounded, kTakingOff, kFlying, kLanding };
	Flight flight;
	uint32_t perchUntilMs; ///< on the ground: when it takes to the air, 0 not yet counting
	int swoops;            ///< in the air: the strikes it has left before it comes down
	uint32_t breathAtMs;   ///< its next breath, 0 not yet set
	double sweep;          ///< how far to a side of where it faces the breath it is drawing goes
	double roomRadius;     ///< the radius the room has written over its class's, 0 none (room 530 changes the Hydra's with where the hero stands)
	int action;            ///< the sequence state it is busy with, 0 standing
	uint32_t actionUntilMs, nextAttackMs, lastAttackMs;
	uint32_t nextWatchMs;  ///< when it next looks out for what is flying at it
	/**
	 * What it has settled on between attacks: nothing (it chooses again), a guard, circling the hero, holding its ground or a short pause.
	 * Those that keep their distance have instead: closing to it, a run in to strike, a pass by, a wide turn round the hero, a retreat.
	 */
	enum Command { kNone, kGuard, kCircle, kHold, kPause, kClose, kDive, kPass, kOrbit, kRetreat };
	Command command;
	uint32_t commandEndMs, movedMs;
	int circling;          ///< +1 round to its right, -1 to its left
	double keep;           ///< how far off the hero it likes to be, for those that keep their distance
	double goal[3];        ///< where a retreat is heading
	int strikeBlock;       ///< which of its attacks it is making
	int verse;             ///< the line the death screen reads if its blow is the end of the hero
	double sightArc;       ///< how far to either side of where it faces it sees
	bool aware;            ///< a guard, or one with a post, has seen the hero
	uint32_t against;      ///< the creature it fights, 0 the hero
	bool turned;           ///< the hero has hurt it: of the townsfolk's side or not, it is no companion now
	int spell;             ///< what it is casting, 0 nothing
	std::map<int, uint32_t> effects;    ///< spells on it, by when they wear off
	double radius() const;
	double reach() const;
};

/// A spell's bolt on its way: it takes effect when it gets there.
struct SpellBolt {
	int spell;
	combat::SpellStrength strength;
	uint32_t caster;       ///< the creature that sent it, 0 the hero
	uint32_t target;       ///< the creature it is sent at, 0 the hero
	double from[3], to[3];
	uint32_t startMs, hitMs, trailMs;
	uint32_t id;           ///< the port's, for what plays about it
};

/// A spell made of particles: it pours from its caster and burns whoever it flies close to (Particles_Update, 0x49FED0).
struct SpellStream {
	uint32_t caster;               ///< the creature that casts it, 0 the hero
	int spell;
	int value;                     ///< what one particle burns, in 65536ths of a point a millisecond
	uint32_t id;                   ///< what its particles are marked with
	uint32_t stepMs, fromMs, endMs;
	double aim[3];                 ///< a cone's direction, as its caster would see it: ahead, to the left, up
	double way[2], from[3];        ///< the summoned dragon: which way it faces, and where it hangs
	double turn;                   ///< how far to a side of where its caster faces a spray goes
	int burnsAs;                   ///< the spell its particles burn as
	std::map<uint32_t, int> burnt; ///< what it has taken off whom so far (0 the hero)
};

struct RoomExitRequest {
	int room, view, entry;
};
/// A room number below 0 ends the game: -1 goes to the main menu, this to the credits and then the menu.
const int kExitCredits = -2;

/// A thrown or shot thing on its way.
struct ThrownThing {
	int item;
	uint32_t thrower;      ///< the creature that sent it, 0 the hero
	uint32_t target;       ///< the creature it is sent at, 0 the hero
	int strength;          ///< what the animation gave the blow
	double from[3], to[3];
	uint32_t startMs, hitMs;
	uint32_t trailMs;      ///< when it last left a wake
};

/// The open conversation menu.
struct RoomDialogChoice {
	int noun, verb, cond;
	std::string label;
};

/** The noun, verb and condition a line's voice file name stands for, as nodes list their child lines. */
bool parseVoiceName(const std::string &s, int *noun, int *verb, int *cond);

class RoomEngine : public RoomVm {
public:
	explicit RoomEngine(RoomClient *client);

	/* the story */
	/// Forget everything: flags, time, inventory, message cursors.
	void newGame();
	/// Open one of the help screens: 0 the manual, 1 to 3 the games of chance, 4 the Thieves' Guild's contest.
	void openHelp(int which);
	/// The page of deeds and scores; `done` is a room's function for when it is put away, or 0.
	void openDeeds(uint32_t done);
	/// The arena's tote board.
	void openArena();
	/// Where the highest score is kept; without it none is.
	void setScoreFile(const std::string &path) {
		_scoreFile = path;
	}

	/// What the player has chosen to change (options.h). Set it before the hero is made.
	void setOptions(const Options &options) {
		_options = options;
	}
	/// The hero's class (Hero::kFighter and so on) with a new hero's statistics. A fighter until told otherwise; newGame() keeps the class.
	void setHeroClass(uint32_t heroClass);
	const Hero &heroStats() const {
		return _stats;
	}
	/// A stat's level; 16 health, 17 stamina and 18 mana are what the hero has of them now.
	int heroStat(int stat) const;
	/// The limit of Health (16), Stamina (17) or Mana (18).
	int heroStatMax(int stat) const {
		return maxStat(stat);
	}
	/// What the hero carries; rooms look in it, add to it and take payment from it.
	Inventory &inventory() {
		return _inventory;
	}
	bool flag(int n) const;
	void setFlag(int n, bool on);
	/// Whether the world map has the place that is room `number`: a few wait for the story, save for where the hero now is.
	bool mapShows(int number) const;
	double timeOfDay() const;
	void setTimeOfDay(double seconds);
	/// The day of the story, from 1.
	int day() const;
	void setDay(int n);                 ///< for trying out what happens over days
	/// The money in the bank (QGGame+0x560; the rooms of the bank work on it directly).
	int bankMoney() const;
	void setBankMoney(int amount);
	/// The hero covered some ground: it counts as walking for the next seconds, which is what a heavy load, sneaking and running go by.
	void walked();
	/// What the hero carries weighs, and how much it may before it tires (QGHeroChar slot +0x9C).
	int carriedWeight() const;
	int carryCapacity() const;
	/// How the hero moves: 0 walking, 2 running, 4 swimming, 7 sneaking.
	int posture() const {
		return _posture;
	}
	/// The Default Movement of the preferences: whether a hero neither sneaking nor swimming runs.
	void setRunsByDefault(bool run);
	/// The menu of what the hero can do: walk, run, sneak, rest.
	void openSelfMenu();
	/// Whether the hero may sleep: not with a hostile monster about, and, asked of the place (`anywhere` false), only in the wild.
	bool canSleep(bool anywhere) const;
	void sleep(int hours, bool announce);
	const std::string &heroName() const {
		return _heroName;
	}
	void setHeroName(const std::string &name) {
		_heroName = name;
	}
	/// The story state as bytes, and back. Restore before entering a room.
	std::vector<uint8_t> saveState() const;
	bool restoreState(const std::vector<uint8_t> &data);

	/* a room */
	/// Leave the current room, load `dll` as room `room` and run its Init() on `world`. False with `error` if the DLL cannot be loaded; a fault in
	/// the room's code is not an error (see log).
	bool enterRoom(int room, const uint8_t *dll, size_t size, Game *world, bool restoring, std::string *error);
	/// Run the room's Cleanup() and release what it made.
	void leaveRoom();
	bool inRoom() const {
		return _room != 0;
	}
	int room() const {
		return _number;
	}
	/// The panorama view shown, as the bytes of its NOD resource (rooms read the view number there). The room is told when it changes.
	void setView(const uint8_t *nod, size_t size);
	/// Where the hero looks from and which way (an azimuth of the room's world): what is seen in first person, such as what is cast at
	/// nothing in particular, starts there.
	void setLook(const double eye[3], double heading) {
		for (int i = 0; i < 3; i++)
			_eye[i] = eye[i];
		_heading = heading;
		_looking = true;
	}
	/// Advance scripts, speech and everything waiting on them. The world's update() is run too.
	void update(uint32_t ms);

	/* input */
	/// A click on panorama noun `noun` (event 9 look, 13 act, 14 item). True if the room took it.
	bool click(int noun, int verb, int event);
	/// A click on people()[index] (event 9 look, 13 talk). Speaks the character's line if its callback leaves the click alone.
	bool clickPerson(size_t index, int event);
	/// Whether a click can land on people()[index]; rooms switch some off, and the click reaches what is behind.
	bool clickable(size_t index);
	/// An item of the pack used on scenery noun `noun` or on people()[index]: event 14 (15 for key items) with the item's verb. True if the room
	/// took it; otherwise useItem() says nothing (the caller has the scenery's lines) and useItemOn() speaks the character's.
	bool useItem(int item, int noun);
	bool useItemOn(size_t index, int item);
	/// The verb a click with this item carries, and its name.
	static int itemVerb(int item);
	std::string itemName(int item);
	/// The hero stepped into script spot `id`.
	void trigger(int id);

	/* fights */
	/// The monster people()[index] is, or NULL.
	const Foe *foe(size_t index) const;
	bool fighting() const;
	/// Strike people()[index] with one of the two attacks of the weapon; the hero walks up first. False if that cannot be done now.
	bool heroAttack(size_t index, bool second);
	/// Raise the guard, or step aside.
	bool heroGuard();
	bool heroDodge(bool left);
	/// The level the hero knows a spell at (a mage, or one the pack holds), 1 for a paladin's ability, 0 not at all.
	int spellLevel(int spell) const;
	std::vector<int> knownSpells() const;
	/// Cast a spell or use an ability. `index` matters only for those aimed at one of the people(). False without the knowledge, the mana
	/// or stamina, or a target.
	bool heroCast(int spell, size_t index);
	/// Cast a spell at a thing of the room: the noun `noun`, or (person >= 0) people()[person]. The room hears of it when the casting is
	/// done, as it hears of a key item used on the thing. False without the knowledge or the mana, or for a spell that is not aimed.
	bool heroCastAt(int spell, int noun, int person);
	/// Throw a dagger or spear at people()[index].
	bool heroThrow(size_t index);
	/// Is a spell's (or potion's) effect on the hero?
	bool heroHas(int spell) const;
	/// Whether the hero floats (Levitate), and so cannot walk or handle things: says so if it does.
	bool aloft();
	/// Poison the hero, as rooms do.
	void poison(int amount, int dose) {
		poisonHero(amount, dose);
	}
	/// The game's difficulty, a preference of 0 to 100 (QGGame+0x100).
	void setDifficulty(int difficulty) {
		_difficulty = difficulty;
	}
	int difficulty() const {
		return _difficulty;
	}
	/// The sixteen figures of a character made with points of its own, after setHeroClass.
	void setHeroFigures(const int *stats);
	/// Puzzle points, which raise Honor.
	void awardPoints(int points);
	/// Wear or wield a weapon, shield, armour or helm from the pack. False if `item` is none of those or not carried.
	bool wear(int item);
	/// Is it what the hero has on or in hand?
	bool isWorn(int item) const;
	/// Swallow a pill or potion from the pack. False if it is not one, or would do nothing.
	bool useOnSelf(int item, bool quiet = false);
	bool heroDead() const {
		return _health <= 0 || _gameOver;
	}
	/// The hero's actor in the world while there is a fight (0 none), and its model.
	int heroActor() const {
		return _heroActor;
	}
	uint32_t heroModel() const;
	/// What happened in the fight since the last call.
	std::vector<std::string> takeCombatLog();

	/* what the room has made */
	const std::vector<RoomPerson> &people() const {
		return _people;
	}
	/// Number of the room's context tree (scenery lines), 0 none.
	int contextTree() const {
		return _contextTree;
	}
	bool locked() const {
		return _inputLocks > 0;
	}
	bool menuOpen() const {
		return !_choices.empty();
	}
	int menuTree() const {
		return _menuTree;
	}
	/// The page the room has open, null when it has none.
	const RoomPanel *panel() const {
		if (!_boxes.empty())
			return boxedPanel();
		return _panelKind ? &_panel : 0;
	}
	/// A button of the page was pressed, or a key typed at it (a digit, 8 to rub one out, 13 to confirm, 27 to leave).
	void panelButton(int id);
	void panelKey(int key);

	const std::vector<RoomDialogChoice> &choices() const {
		return _choices;
	}
	void choose(size_t index);
	/// Drop the conversation menu, shop window or list of what a search has found.
	void closeMenu();
	/// The game is over and its screen is up (the panel); its buttons are the host's to carry out (RoomPanel::kDeathRestore and on).
	bool deathScreen() const {
		return _panelKind == kDeathPanel;
	}
	/// The room change asked for since the last call, if any.
	bool takeExit(RoomExitRequest *exit);
	/// The film (DATA/MOV number) a room has asked for, 0 none. Whoever shows it calls filmEnded() afterwards and does not update() until then;
	/// one nobody has ended by the next update() is taken as over.
	int film() const {
		return _film;
	}
	void filmEnded();
	/// A picture of the world as it is drawn over a view: the graphic and its sub-frame, -1 the last one.
	struct ShownPicture {
		uint32_t graphic;
		int sub;
	};
	/// The pictures (doors, shutters and the like) standing in one view of the room.
	std::vector<ShownPicture> shownPictures(int view) const;
	/// Has a room asked for the game to be saved since the last call?
	bool takeAutosave() {
		const bool asked = _autosave;
		_autosave = false;
		return asked;
	}
	/// Stand the hero at an entry point of the room entered (rooms measure distances from there).
	void placeHero(int entry);
	/// How fast a script is turning the hero's view, radians a second to the left of where they face; 0 none.
	double heroSpin() const {
		return _heroSpin;
	}
	/// Entry point the hero was last sent to by the room, -1 none since the last call.
	int takeHeroEntry();

	/// Engine calls that did nothing, as "Class+0xNN name" (for finding what is left to model).
	const std::map<std::string, int> &ignored() const {
		return _ignored;
	}
	uint32_t hero() const {
		return _hero;
	}
	/// The track of the last StartMusic, -1 none.
	int musicTrack() const {
		return _playlist.track();
	}
	/// Resources of the sounds being played (or about to be), the music first.
	std::vector<uint32_t> playingSounds() const;
	/// How solid a character or prop is drawn now, 1 as usual and 0 not at all.
	double opacity(const RoomPerson &p) const;
	ModelTint tint(const RoomPerson &p);
	/// The animation and frame the room has posed a character or prop at, false if it goes by its own.
	bool posed(const RoomPerson &p, uint32_t &anim, uint32_t &frame) const;

private:
	void initColours(uint32_t model);
	bool animCommand(int offset, uint32_t self, int32_t datum);   ///< false when the slot is no animation command
	void copyVector(uint32_t to, uint32_t from);   ///< three doubles in the rooms' memory
	/// Something that happens later: a script step to finish, a room function to call, or a menu to open.
	struct Later {
		uint32_t dueMs;
		uint32_t atom, script;               ///< finish this step of this script
		uint32_t fn, a, b;                   ///< call fn(a, b)
		int menuTree, menuNoun, menuVerb, menuCond;
		uint32_t menuFn;
	};
	struct Sequence {                        ///< a step waiting for a character's sequence to end
		std::unique_ptr<ScriptAtom> proxy;
		uint32_t atom, script;
	};
	/// A point of the room that calls its function when the hero comes within `radius` of it, and again when the hero leaves (QGRoom +0x4).
	struct Trigger {
		uint32_t fn, object;            ///< the function, and the object it is handed
		double pos[3], radius;
		bool flat, inside;              ///< flat: only the distance along the floor counts
	};
	void checkTriggers();
	/* the pages (roompanels.cpp) */
	enum PanelKind { kNoPanel, kBankPanel, kNewsPanel, kBulletinPanel, kPosterPanel, kQuizPanel, kKeypadPanel, kContestPanel, kDeedsPanel, kHelpPanel, kWhirlPanel, kSignPanel, kAcademyPanel, kArenaPanel, kBetPanel, kDeathPanel };
	/* the entrance quiz of the Academy of Science (roompanels.cpp) */
	enum AcademyView { kAcademyWelcome, kAcademyAsking, kAcademyReply, kAcademyVerdict };
	AcademyView _academyView = kAcademyWelcome;
	/// How it stands, as the room is told it.
	enum AcademyResult { kAcademyRight, kAcademyWrong, kAcademyPassed, kAcademyFailed };
	int _academyResult = kAcademyRight;
	int _academyRights = 0, _academyWrongs = 0, _academyQuestion = 0, _academyPick = 0;
	uint32_t _academyDone = 0;           ///< the room's function for its reactions
	void openAcademy(uint32_t done);
	void showAcademy();
	void academyButton(int id);
	void resumeAcademy();                ///< the room's reaction to an answer is over
	/* the notice at the foot of Science Island (roompanels.cpp) */
	bool openSign();
	/* the box of the Wizard's Whirl (roompanels.cpp) */
	void openWhirl(uint32_t done);
	void showWhirl();
	void whirlButton(int id);
	/* the help screens (roomhelp.cpp) */
	struct HelpLine {
		int depth;
		std::string text, column[2];    ///< the table of keys has two more columns
		bool shown;
	};
	void helpTopic(int tree, const QgmNode *node, int depth);
	void helpColumn(int tree, const QgmNode *node, size_t &at, int column, int depth);
	std::vector<std::string> wrapText(const std::string &text, int width) const;
	void showHelp();
	void helpButton(int id);
	void helpKey(int key);
	void helpClick(size_t at);
	void helpSearch();
	void closeHelp();
	/* the deeds and scores (roomdeeds.cpp) */
	std::string deedsLine(int cond) const;
	void showDeeds();
	void deedsButton(int id);
	void openBank(uint32_t done, int roomTree, int labels);
	void showBank();
	void bankButton(int id);
	void closePanel();
	/** The Chief Thief contest (roomcontest.cpp). */
	void openContest();
	void showContest();
	void contestDays();
	void contestRival(int rival, int state, int amount, bool raised);
	void contestBet(int delta);
	void contestTurn();
	void contestButton(int id);
	void contestKey(int key);
	int contestState() const;
	void setContestState(int state);
	std::string contestLine(int cond) const;
	void openNews();
	void openBulletin();
	/* message boxes: the rooms' own (QGGame +0x150) and those of the engine's pages */
	enum BoxAnswer { kBoxNothing, kBoxChallenge };
	struct Box {
		std::string text, buttons[3];    ///< from the right
		BoxAnswer answer;
		uint32_t page, fn, arg;          ///< a room's: its function is told which button through the page
	};
	std::deque<Box> _boxes;
	mutable RoomPanel _boxed;            ///< the page with the first box over it
	void openBox(const std::string &text, const std::string &first, const std::string &second = std::string(),
	             const std::string &third = std::string(), BoxAnswer answer = kBoxNothing);
	uint32_t openRoomBox(const uint32_t *a);
	const RoomPanel *boxedPanel() const;
	void boxButton(int id);
	/* the tote board of the arena (roomarena.cpp) */
	std::string arenaSettle();
	bool arenaVictory() const;
	void showArena();
	void arenaButton(int id);
	void arenaChallenge();
	bool arenaPay(int cost);
	void openBet(int row);
	void showBet();
	void betAdd(int delta);
	void betButton(int id);
	void betKey(int key);
	std::string arenaLine(int noun, int cond) const;
	std::string arenaName(int noun) const;
	std::string arenaHero() const;
	int arenaChallenger(int match) const;
	std::string arenaNumber(int n) const;
	std::string arenaOdds(int row, bool onA) const;
	int arenaWord(int table, int match) const;
	void setArenaWord(int table, int match, int value);
	void arenaKnown(int match);
	int _arenaDay = 0, _arenaWeek = 0, _arenaStart = 0, _arenaToday = 0;
	uint32_t _arenaStandIns = 0;        ///< a bit for each match Gort fights in Kokeeno's place
	double _arenaTime = 0;
	bool _arenaForfeit[5] = {}, _arenaNoShow = false;
	int _betRow = 0, _betPrevious = 0, _betAdded = 0, _betSide = 0;
	int _betCaret = 0;                   ///< digits of the typed amount to the right of where typing goes
	/* the Science Academy (roompanels.cpp) */
	void openPoster(int which);
	void openQuiz();
	void showQuiz();
	void quizButton(int id);
	void openKeypad(uint32_t done);
	void showKeypad();
	void keypadButton(int id);
	std::string scienceLine(int cond) const;
	void openBoard(PanelKind kind, int tree);
	void showBoard();
	void boardButton(int id);
	void story(int section, int seq, bool happened) {
		if (happened)
			_stories[section] |= 1u << seq;
	}
	std::string newsStandings(int stage) const;
	uint32_t newTrigger(const uint32_t *a);
	void heroGesture(const uint32_t *a);
	struct ScriptObject {
		uint32_t atoms;
		uint32_t callback;
		bool started;
	};
	struct NodeCallback {
		uint32_t fn, arg;
	};
	struct Ware {
		int item, price, count, aux;     ///< count -1: as many as are wanted
	};
	struct ShopDialog {
		bool buying;
		std::vector<Ware> wares;
		uint32_t fn, arg;                ///< called when it is closed
	};
	struct SoundState {
		uint32_t id, next;                   ///< resource, and the one chained after it
		double volume;
		int loops;                           ///< -1 for ever
		uint32_t endMs;
		bool playing;
		bool playlist;                       ///< music: choose another piece when it ends
	};

	RoomClient *_client;
	Game *_world;
	struct Dead {                            ///< a finished script whose memory can be used again soon
		uint32_t script, atoms, dueMs;
	};
	std::vector<Dead> _dead;
	uint32_t _game, _app, _config, _hero, _player, _talk, _currentRoom, _view, _scene;   // persistent objects
	uint32_t _room;                          ///< the room object
	int _number, _contextTree, _inputLocks, _heroEntry, _menuTree;
	uint32_t _clock, _nextId, _menuFn, _menuSerial;
	uint32_t _rng[4];
	std::vector<uint32_t> _objects;          ///< engine allocations of this room
	std::map<uint32_t, uint32_t> _unknownObjects;   ///< stand-ins for ids nothing here was made with
	std::map<uint32_t, uint32_t> _pictures;         ///< stand-ins for what WorldLookup finds
	/// A picture on its way from one frame to another.
	struct PictureMove {
		int id, from, to;
		uint32_t startMs, stepMs;
		uint32_t script, atom;      ///< the script step waiting for it, 0 none
	};
	/// A script step waiting for another script to end.
	struct ScriptWaiter {
		uint32_t sub, script, atom;
	};
	std::vector<ScriptWaiter> _scriptWaiters;
	std::map<int, int> _pictureFrames;               ///< by id, where the frame is not the world's first
	std::vector<PictureMove> _pictureMoves;
	bool movePicture(uint32_t object, int frame, uint32_t sound, int soundDelayMs, uint32_t script, uint32_t atom);
	void updatePictures();
	void addWorldStock();
	void addWorldPeople();
	/// The room has destroyed an object: what of the world it was is gone for good.
	void removeObject(uint32_t object);
	void rememberGone(uint32_t object);
	std::set<uint32_t> _gone;                        ///< the world's characters that are dead and objects that have been taken
	/// One of the world's creatures lying where it was killed, until it is searched.
	struct Body {
		int room, id;
		double pos[3], yaw;
	};
	std::vector<Body> _bodies;
	void keepBody(const Foe &f);
	void forgetBody(uint32_t object);
	void layBodies();                                ///< those of the room entered, once its code has set it up
	/// An item the rooms have put down.
	struct Dropped {
		int room, id, item, entry, count;
	};
	std::vector<Dropped> _dropped;
	int _nextWorldId;
	std::map<uint32_t, uint32_t> _values;            ///< the world's numbers: their id to the object holding one
	void makeWorldValues();
	/// The object a room has for picture `id`, made when first asked for.
	uint32_t pictureObject(uint32_t id);
	static bool isWorldPicture(uint32_t id);
	void layItem(int id, int item, int entry, int count);
	/// Script steps 0x43 and 0x44: put an item down at an entry point; take an object out of the world, an item going to the hero.
	void dropItem(int item, int entry);
	void removeWorldObject(int id);
	bool _leaving;                                   ///< the room is cleaning up
	std::vector<RoomPerson> _people;
	std::map<uint32_t, int> _trees;          ///< tree object to number
	std::map<int, uint32_t> _treeObjects;
	std::map<uint32_t, uint32_t> _statsObjects;     ///< the statistics of the characters asked for, by character
	std::map<std::vector<int>, uint32_t> _strings;
	std::map<uint32_t, ScriptObject> _scripts;
	std::vector<uint32_t> _started;          ///< scripts in the order they were started
	std::map<uint32_t, int> _graphics;       ///< graphic object to world handle
	std::map<uint32_t, uint32_t> _sounds;    ///< resource id to sound object
	std::map<uint32_t, SoundState> _soundStates;   ///< by sound object
	MusicPlaylist _playlist;
	uint32_t _music;                         ///< the sound object QGGame+0x24 points to while there is music
	uint32_t _musicChannel;                  ///< its mixer channel: the one before may still be fading out
	std::map<uint32_t, NodeCallback> _nodeCallbacks;
	std::map<uint32_t, NodeCallback> _timers;
	std::map<uint32_t, uint32_t> _regions;          ///< region number to the record rooms write in
	std::map<uint32_t, int> _pageTrees;
	std::vector<Later> _later;
	std::vector<Sequence> _sequences;
	std::vector<Trigger> _triggers;
	RoomPanel _panel;
	PanelKind _panelKind = kNoPanel;
	int _contestRivals[5] = {}, _contestShown = 0, _contestView = 0;
	bool _contestActed = false, _contestSpent = false;   ///< a turn taken since the page opened; no turn left today
	uint32_t _panelDone = 0;             ///< the room's function, called when the page closes
	int _panelTree = 0, _panelLabels = 0, _panelNumber = 0, _motto = 1;
	bool _bankDeposit = true, _bankDeposited = false;
	uint32_t _stories[4] = {};           ///< per section of a board of news, a bit for each story that has happened
	int _storyAt[4] = {};                ///< the story each section is showing
	int _section = -1;                   ///< the section being read, -1 the board itself
	int _quizStage = 0, _quizTest = 0, _quizSet = 0, _quizQuestion = 0, _quizRight = 0;
	bool _quizStuck = false;             ///< "Escape" has been tried
	int _codePlace = 0;                  ///< letters typed at the access panel
	std::vector<std::string> _deeds[2];  ///< those done and those to do
	bool _deedsListed = false, _deedsToDo = false;
	int _deedsAt = 0, _highScore = 0;
	std::string _scoreFile;
	std::vector<HelpLine> _help;
	PanelKind _helpFrom = kNoPanel;
	int _helpWhich = 0, _helpAt = 0;     ///< which screen, and the first line shown among those open
	bool _helpSearching = false;
	std::string _helpSought;
	enum { kWhirlStepMs = 200 };         ///< how long each picture of the Whirl's pieces stays
	bool _codeRight = true;
	std::vector<RoomDialogChoice> _choices;
	std::map<uint32_t, ShopDialog> _shops;   ///< by dialog object
	uint32_t _shop;                          ///< the one that is open, 0 none
	std::vector<size_t> _shopRows;           ///< the ware of each of its choices
	bool _searching = false;                 ///< the choices are what a search has turned up
	std::vector<RoomExitRequest> _exits;
	std::map<std::vector<int>, int> _cursors;   ///< message sequence cursors, kept from world to world
	Inventory _inventory;
	static const int kGraveVerse = 0x39;    ///< the death screen's line unless a creature or a room says otherwise
	int _deathVerse = kGraveVerse;          ///< of the last blow that reached the hero
	bool _gameOver = false;                 ///< a death screen is up, whatever the hero's health
	/// A guest object standing for a stack of the inventory, and the count it was last given.
	struct StackObject {
		int id, kind, count;
		uint32_t obj;
	};
	std::vector<StackObject> _stacks;
	std::map<int, uint32_t> _itemRecords;   ///< the guest's copies of the item table's records
	int _held = 0;                          ///< the item being used on something: what rooms find in the hero's hand
	/// The windows on what another owner keeps (the chest of the inn's bedroom is owner 1), by page object; the one open, 0 none, and its rows.
	std::map<uint32_t, int> _containers;
	uint32_t _container = 0;
	std::vector<int> _containerRows;
	void listContainer();
	void closeContainer();
	void takeFromContainer(size_t row);
	/// The guest object for a stack, made once: rooms keep such pointers, write counts through them and delete them.
	uint32_t stackObject(int id, int kind);
	/// Carry counts over between the stacks and their objects, whichever has changed.
	void syncStacks();
	uint32_t inventoryCall(int offset, uint32_t self, const uint32_t *a);
	std::map<std::string, int> _ignored;

	uint32_t engine(VmClassId cls, int slot, uint32_t self, const uint32_t *args, int numArgs) override;
	uint32_t gameCall(int offset, uint32_t self, const uint32_t *a, int n);
	uint32_t scriptCall(int offset, uint32_t self, const uint32_t *a, int n);
	void turnTo(uint32_t object, double heading);
	/// The characters that have a patrol and nothing else to do walk on.
	void patrol();
	/// A 3-D prop (QGFreeModel): a model at an entry point, at its own scale.
	uint32_t newProp(int model, int entry, double scale);
	void face(uint32_t object, uint32_t other);
	void setAttitude(uint32_t object, int attitude);
	uint32_t charCall(VmClassId cls, int offset, uint32_t self, const uint32_t *a, int n);
	uint32_t ignore(VmClassId cls, int slot, uint32_t result);

	std::vector<uint32_t> _persistent;

	uint32_t persist(uint32_t size);
	void makePersistent();
	uint32_t make(VmClassId cls, uint32_t size);         ///< an object that lives as long as the room
	uint32_t makeActorLike(VmClassId cls, uint32_t size);
	uint32_t newMessageTree(int number);
	int treeNumber(uint32_t treeObject) const;
	uint32_t newScript(VmClassId cls, uint32_t steps);
	uint32_t addAtom(uint32_t script, uint32_t timeCode, uint32_t delay, uint32_t type, uint32_t p48 = 0, uint32_t p50 = 0, uint32_t p58 = 0,
	                 uint32_t p68 = 0, uint32_t p70 = 0);
	uint32_t helperAtom(uint32_t script, int offset, const uint32_t *a, int n, bool *known);
	bool updateScript(uint32_t script, uint32_t ms);     ///< false once it is finished
	uint32_t execute(uint32_t script, uint32_t atom);
	void setStatus(uint32_t atom, uint32_t status);
	void finishAtom(uint32_t script, uint32_t atom);
	void deleteScript(uint32_t script);

	/* the two subclasses of QGScript (roommotion.cpp) */
	bool isSubScript(uint32_t script);
	void setScriptActor(uint32_t script, uint32_t actor);
	uint32_t subHelperAtom(uint32_t script, int offset, const uint32_t *a, int n, bool *known);
	uint32_t motionStep(uint32_t script, uint32_t atom, uint32_t type);
	void countStepDown(uint32_t atom, uint32_t ms);
	void placePerson(const RoomPerson &p, const double pos[3], double yaw);
	double _stepSeconds = 0;                 ///< the frame the steps are being run for

	uint32_t newPerson(uint32_t id, int model, uint32_t name, int entry, uint32_t callback);
	RoomPerson *personAt(uint32_t address);
	bool isHero(uint32_t address) const;
	uint32_t findObject(uint32_t id);
	void showView();
	bool testsResult(uint32_t afterCall) const;
	void moveTo(uint32_t target, int entry);
	void placeAt(uint32_t object, int entry, bool turnedBack);

	/// Speak a line; `done` runs when it is over, or soon if there is nothing to say.
	void speak(uint32_t treeObject, int noun, int verb, int cond, const Later &done);
	void sayLine(int tree, int noun, int verb, int cond, const Later &done);
	/// A close-up with its text (`cond` of the pages' message tree), read out; `done` runs when it has been.
	void showPage(int cond, uint32_t graphic, const Later &done);
	bool _deathMusic = false;                ///< the death screen's music is playing
	uint32_t deathMusic() const;
	void fade(RoomPerson &p, double clear, uint32_t ms);
	void dissolve(RoomPerson &p, bool away, double clear, uint32_t ms);
	double _heroSpin = 0;                    ///< radians a second a script is turning the hero's view
	bool modelCall(int offset, uint32_t model, const uint32_t *a);
	/// A room's call of a particle emitter (the object at QGGame +0x6C), `offset` its vtable slot and `a` its arguments.
	void particleCall(int offset, const uint32_t *a);
	/// What a bolt does to the air where it lands, `vel` the way it was going.
	void boltBursts(int spell, const double at[3], const double vel[3]);
	/// The flash of a spell cast or landing `up` feet above `pos`.
	void spellFlash(int spell, const double pos[3], double up);
	uint32_t _deadMs = 0;                    ///< how long the hero has lain dead, while that is short
	void openMenu(int tree, int noun, int verb, int cond, uint32_t fn);
	uint32_t askMenu(uint32_t fn, int tree, int noun, int verb, int cond, int phase);
	void run(const Later &l);
	Later later(uint32_t delayMs) const;

	uint32_t random(uint32_t n);
	uint32_t jitter(uint32_t spec);

	uint32_t _heroClass;
	Options _options;
	Hero _stats;
	void syncHeroFlags(bool toHero);
	bool useSkill(int id);
	int _health, _stamina, _mana;
	int maxStat(int stat) const;
	void setHeroStat(int stat, int value);
	void useStamina(int amount);
	/// Go where the Mystic Magnet pulls.
	void useMagnet();
	/// Whether the hero may not cast `spell` here and now, saying why.
	bool magicRefused(int spell);
	void useMana(int amount);
	void hurtHero(int amount);
	void restHero(double part);
	bool skillCheck(int stat, int difficulty, int bonus);
	uint32_t heroCall(int slot, int offset, const uint32_t *a);

	std::vector<Foe> _foes;
	std::vector<SpellBolt> _bolts;              ///< spells in the air
	std::vector<ThrownThing> _thrown;           ///< thrown and shot things in the air
	std::vector<SpellStream> _streams;
	uint32_t _heroBurn;       ///< burning not yet taken off the hero, in 65536ths of a point
	uint32_t _heroBurnBy;     ///< and the casting it was of
	uint32_t _castings;       ///< how many spells have poured particles, to mark them by
	std::vector<std::string> _combatLog;
	int _heroActor, _heroAction, _heroStrike;    ///< _heroStrike: 1 or 2 while an attack waits to be made
	uint32_t _heroUntilMs, _heroTarget, _heroLingerMs;
	int _heroSpell;                              ///< the spell the hero is casting
	int _heroSpellCost;                          ///< what the ability being used took
	int _spellNoun = 0;                          ///< the thing of the room the spell is aimed at
	uint32_t _spellPerson = 0;                   ///< or the person or lying item, by its object
	void spellArrives(int spell);
	/* roomfx.cpp: the effect objects */
	effects::Place hostPlace(uint32_t host);
	void beforeHero(double ahead, double up, double turn, double out[3]) const;
	void roomEffect(uint32_t object, int offset, const uint32_t *a);
	bool effectStep(uint32_t script, int offset, const uint32_t *a, uint32_t &atom);
	void boltEffects(const SpellBolt &b);
	void staffFlash(const double *to);
	void juggle(int durationMs);
	void fascinate(const Foe &f, int durationMs);
	bool sendSpell(int spell);
	void areaSpell(int spell, const combat::SpellStrength &s, const Foe *aimed);
	std::map<uint32_t, std::function<void(uint32_t host)> > _effectSteps;   ///< by atom
	uint32_t _boltIds = 0;
	double _eye[3] = {0, 0, 0}, _heading = 0;
	bool _looking = false;
	int _heroThrown;                             ///< the item in the air
	int _poison, _poisonDose;                    ///< what is still to come out of the poison, and how much at a time
	uint32_t _heroTickMs;
	int _difficulty;
	std::string _heroName;
	int _film;                               ///< asked for by the room, 0 none
	uint32_t _filmDone;                      ///< its callback
	bool _autosave;
	int _worn[4];                                ///< what was chosen of each kind of gear (types 2 to 5), 0 the best carried
	int _heroCharge, _augment;                   ///< what Zap adds to the next blow, Augment to the next spell
	std::map<int, uint32_t> _effects;            ///< spells on the hero, by when they wear off
	uint32_t _effectTickMs;
	void releaseSpell();
	void spellOnFoe(Foe &f, int spell, const combat::SpellStrength &s);
	void shrinkFoe(Foe &f, const combat::SpellStrength &s);
	void rout(Foe &f);
	void spellOnHero(Foe &f, int spell, const combat::SpellStrength &s);
	void releaseFoeSpell(Foe &f);
	/// Send a bolt from `caster` to `target`, each a creature or 0 for the hero.
	void launchBolt(int spell, const combat::SpellStrength &s, uint32_t caster, uint32_t target);
	/// Move the bolts on, leaving their trails, and let those that have arrived strike.
	void updateBolts();
	void launchThrown(int item, uint32_t thrower, uint32_t target, int strength);
	void updateThrown();
	void landThrown(const ThrownThing &t);
	/// Caster and target: a creature, or 0 the hero.
	void startStream(int spell, const combat::SpellStrength &s, uint32_t caster, uint32_t target);
	void updateStreams();
	/// What the dragon does of its own: flying, landing and whom it breathes on. False: it fights as the others do.
	bool dragonThink(Foe &f, const double hero[3], const double pos[3], double yaw);
	bool dragonBreath(Foe &f, const double pos[3], double yaw);
	void liftFoe(Foe &f, double by);
	void burnFoe(uint32_t obj, SpellStream &stream);
	/// A step's worth of a stream's particles, from a caster standing at `pos` facing `yaw`.
	void pourStream(SpellStream &stream, const double pos[3], double yaw);
	/// One frame of a burning particle: whoever it is near and coming closer to is burnt.
	void burnNear(const Particle &p, uint32_t dt);
	/// The dragon Dragon Fire calls up, as it is at time `at`; false when it has gone.
	bool summonedDragon(const SpellStream &stream, uint32_t at, GameFlyer &dragon) const;
	void watchMissiles(Foe &f);
	int wardOff(const combat::Blow &blow);
	void heroHurtBy(int damage, int kind, int verse = kGraveVerse);
	/// What is left of a blow once the hero's luck, arms, wards and defence have had their say (QGHeroChar_ReceiveBlow).
	int heroReceive(combat::Blow blow, bool guarded);
	/// A room hurts the hero itself (QGPlayer_TakeBlow): `record` is its blow, `verse` the death screen's line if that is the end.
	void roomBlow(uint32_t record, int verse);
	void calmFoe(Foe &f, int durationMs, const char *message);
	bool underSpell(const Foe &f, int spell) const;
	void tickEffects();
	/// `by` is the creature that dealt it, null the hero.
	/// Returns what it took off (a room may give some back in the same moment, as when a companion drinks a potion).
	int damageFoe(Foe &f, combat::Blow blow, const char *message, const Foe *by = 0);
	/// Whom a fighting creature goes for: another creature, or null for the hero.
	Foe *opponentOf(const Foe &f);
	/// Where a creature takes its opponent to be: the hero's place, or another creature's brought nearer by the difference in their girth.
	void opponentPlace(const Foe *o, const double pos[3], const double hero[3], double out[3]);
	/// A creature's blow or shot arrives at another.
	void strikeCreature(Foe &from, Foe &to, int strength, int kind, int weapon);
	void addFoe(const RoomPerson &p);
	Foe *foeOf(uint32_t obj);
	/// The statistics object of a character that is not the hero (QGStats).
	uint32_t statsOf(uint32_t character);
	/// A room has set the health of one of those; false if `object` is not one.
	bool setStatsHealth(uint32_t object, int health);
	void engage(Foe &f);
	bool act(int actor, int state, int block, int *action, uint32_t *untilMs);
	void settle(int actor, int *action, uint32_t *untilMs, int stance = 0);
	void showHero();
	void heroPosition(double pos[3]) const;
	int equipped(int type) const;
	int heroArmour() const;
	bool heroBusy() const;
	/// What a monster does next when it is free: attack, shoot, come closer, or one of its commands.
	void think(Foe &f, const double hero[3], double pos[3], double yaw);
	/// Carry a command on; false once it is over.
	bool carryOn(Foe &f, const double hero[3], const double pos[3], double yaw);
	void endCommand(Foe &f);
	/// The decisions and movement of the creatures that keep their distance (kinds 7 and 8).
	void thinkHitAndRun(Foe &f, const double hero[3], const double pos[3], double yaw);
	bool carryOnHitAndRun(Foe &f, const double hero[3], const double pos[3], double yaw);
	/// Strike with attack `block`, -1 whichever it likes.
	void attack(Foe &f, int block = -1);
	/// Which of an area attacker's four attacks reaches the hero from where it stands (the fuller sector), -1 none.
	int attackReaching(const Foe &f, const double hero[3], const double pos[3], double yaw) const;
	/// Whether an attack of an area attacker catches the hero.
	bool attackCatches(const Foe &f, const double hero[3], const double pos[3], double yaw) const;
	/// A guard that is not fighting watches the hero.
	void watch(Foe &f, const double hero[3], const double pos[3], double yaw);
	/// Whether the hero has a weapon out.
	bool armed() const;
	/// What one with a post does about the hero and about getting back to it; false to leave it to fight.
	bool keepPost(Foe &f, const RoomPerson &p, const double hero[3], const double pos[3], double yaw);
	/// Set it walking to `to` if nothing is in the way.
	bool walkFoe(Foe &f, const double pos[3], const double to[3], double speed);
	void strikeFoe(Foe &f, int strength);
	void strikeHero(Foe &f, int strength, int kind, int weapon);
	void kill(Foe &f, int damage, bool byHero = true);
	void writePosition(uint32_t obj, const double pos[3]);
	void combatMessage(const Foe &f, const char *format, int a, int b);
	void updateCombat();
	void giveStartingKit();
	void syncHeroStats();
	void paladinGifts(bool announce);
	void systemLine(int cond);
	bool poisonHero(int amount, int dose);
	void heroTick(bool resting);
	void heroRecover(bool resting, bool moving);
	void holdBreath();
	void poisonTick();
	void mealTime();
	void newMorning(bool resting);
	void fullyRested();
	bool eat(int amount);
	bool readScroll(int verb);
	bool selfChoice(int cond, int phase);
	bool selfLine(int noun, int verb, int cond);
	void heroSound(uint32_t id);
	void setPosture(int posture);
	void setBits(uint32_t offset, uint32_t mask) {
		write32(_game + offset, read32(_game + offset) | mask);
	}
	void clearBits(uint32_t offset, uint32_t mask) {
		write32(_game + offset, read32(_game + offset) & ~mask);
	}
	enum {
		kGameBank = 0x560,
		kSelfMenu = 1                        ///< the "room function" behind the hero's own menu
	};

	/// The hero's own clocks (QGHeroChar+0x3BC..0x3E8), saved with the game.
	struct HeroDay {
		uint32_t lastDay = 1;                ///< the day last looked at
		double checkpoint = 43450;           ///< the next time of day something happens
		double meal = 64800;                 ///< the next meal
		int tired = 0, slept = 0;            ///< nights missed, and hours slept
		int regen = 5, phase = 0, strain = 0;
	};
	HeroDay _today;
	int _posture;
	bool _runs = false;                  ///< the preferences' Default Movement
	uint32_t _walkMs;

	double distance(uint32_t from, uint32_t to, int axes, double lift) const;
	void setHeroPosition(const NavPoint &pos);
	bool clickPersonAs(size_t index, int event, int verb);
	bool characterQuery(int offset, uint32_t self, const uint32_t *a);
	bool spaceQuery(int offset, const uint32_t *a);

	uint32_t shopCall(int offset, uint32_t self, const uint32_t *a);
	void listShop();
	/* Searching a body (roomsearch.cpp). */
	void search(Foe &f);
	void searchFinds(int model, std::vector<std::pair<int, int> > &finds);
	void trade(size_t row);

	uint32_t newSound(uint32_t id);
	uint32_t soundCall(int offset, uint32_t self, const uint32_t *a, int n);
	uint32_t soundLength(uint32_t id);                   ///< milliseconds
	uint32_t channelOf(uint32_t object) const;
	void startSound(uint32_t object, uint32_t delayMs);
	void stopSound(uint32_t object);
	void setSoundPlaying(uint32_t object, bool playing);
	void updateSounds();
	void startMusic(int track, uint32_t fadeInMs, uint32_t fadeOutMs);
	void stopMusic(uint32_t fadeMs);
	void playCue(const MusicCue &cue, uint32_t fadeInMs);
};

#endif
