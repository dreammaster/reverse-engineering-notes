#ifndef ULTIMA6_ULTIMA6_SESSION_H
#define ULTIMA6_ULTIMA6_SESSION_H

#include "engine/backend.h"
#include <functional>
#include "ultima6/map_renderer.h"
#include "ultima6/movement.h"
#include "ultima6/actors.h"
#include "ultima6/combat.h"
#include "ultima6/creatures.h"
#include "ultima6/magic.h"
#include "ultima6/talk.h"
#include "ultima6/text_window.h"
#include "ultima6/world.h"

#include <memory>
#include <functional>
#include <string>
#include <vector>

namespace Ultima6 {
namespace Ultima6 {

/**
 * The game gameClock as the saved game keeps it (objlist +0x1BF3..): minute, hour, day (1-28), month
 * (1-13) and year; GAME.EXE's time advance (sub_13305) steps it by minutes.
 */
struct GameClock {
	int minute, hour, day, month, year;

	void advance(int minutes);
	/** Day of the week 1-7 as the schedule check computes it: (day - 1) % 7 + 1. */
	int dayOfWeek() const {
		return (day - 1) % 7 + 1;
	}
};

/**
 * The running game: party position, gameClock, message log and the commands. Movement and time follow the
 * original in structure (one step is one minute; directions are the eight-way table at ds:01A2 / 01AA
 * with north first, clockwise); walkability is the port of GAME.EXE's sub_25D7F in Movement.
 */
class Game {
public:
	explicit Game(World &world);
	~Game() {
		_world.canEnter = nullptr; // (the hook of the world points into this game)
	}

	/** Handles one key; false when the game should end. */
	bool handleKey(int key);
	/** The "more" pause of the originals' text windows (TextWindow::setPaging): off unless the program asks for it. */
	void setPaging(bool on) {
		scroll.setPaging(on);
		_convWin.setPaging(on);
		_beforePrompt.setPaging(on); // (the window as it was before the prompt is put back in places: it must not bring the old setting back)
	}
	/** The text that follows, up to the next input, waits when the message window is full. */
	void pageLines() {
		scroll.setByLines(true);
	}
	/** A window of text waits for a key (Space, Enter, Escape or a button) before it goes on. */
	bool textWaiting() const {
		return scroll.paused() || _convWin.paused();
	}
	/** A click at (x, y) of the 320 x 200 screen as the key it stands for (0: none); see the definition. */
	int mouseKey(int x, int y, bool right);
	/** Is `key`, just given by mouseKey, a step of walking towards the click? (the original goes on walking while the button is held) */
	bool mouseWalk(int key) const {
		return _mouseMove && key != KEY_ENTER && key != KEY_NONE && !_pending && !_cursor && !_talk && !_inventory && !_textActive;
	}
	/** The keys a click on the party panel stands for (mouseKey): the list, the arrows (1, 2), the next and previous member (3, 4), 0x100 + n the stats of member n. */
	static constexpr int KEY_PANEL = 0x5000;
	void render(Framebuffer &screen);
private:
	void drawScreen(Framebuffer &screen);
	/** redraw_screen with word_40298 set (the driver's entry 0x48): the map window's new picture comes in pixel by pixel over the one shown last. */
	enum { DISSOLVE_STEPS = 32, WINDOW = 160 };
	std::vector<uint8_t> _shownView, _oldView;
	int _dissolved = 0;
public:
	void drawSky(Framebuffer &screen, int z);
	void drawPanelSky(Framebuffer &screen);
	static int moonGate(int day, int moon);
	/**
	 * One redraw of the idle game (the key poll sub_154AE redraws the map, sub_12C6C): the frame counter of the animated tiles (word_3DB88) and the counter of the palette cycling
	 * (byte_3DA22, sub_114D0) both step; neither does while time is stopped (byte_404BA). The host calls it about eight times a second while it waits for a key. APPROX(75)
	 */
	void animate() {
		if (_timeStop <= 0) {
			++_animTick;
			++_palTick;
			ambientSounds();
		}
		if (_xray > 0)
			--_xray;
		idleAnimation();
	}
	/** Ultima VI at every idle redraw: the clocks, fires, fountains and such in view are heard (draw_map_view gathers them: sub_3725B; sub_37345 plays). */
	void ambientSounds();
	/** The part of the map redraw (sub_135C0 of Savage Empire) that lets the people and some creatures near the party fidget by chance. APPROX(75): once for each animate() */
	void idleAnimation();
	void idleAnimationU6();

	/** Moves the party leader one step in a direction (0 = north, clockwise); false if blocked. */
	bool step(int dir);
	/** Whether the party leader can enter a tile. */
	bool canWalk(int x, int y, int z);

	/** Lets game time pass: the gameClock, the hourly schedules and the people walking about. */
	void advanceTime(int minutes);
	/** sub_2AB7A: runs the actors' turns after a command until it is the player's turn again; a game minute passes whenever nobody has moves left. */
	void runTurns();

	/** Writes the saved game (the world and the gameClock) to `saveDir`. */
	bool save();
	std::string saveDir;
	/** True once after "Restore game? " was answered Y: the owner loads the saved game again and makes a new Game of it. */
	bool takeRestore() {
		const bool r = _restore;
		_restore = false;
		return r;
	}
	/** Takes over the message window of the game that was left by "Restore game?" (the original keeps it) and prompts below it. */
	void continueFrom(const TextWindow &window, const std::vector<std::string> &lines);

	void message(const std::string &text);
	int moreGlyph();
	unsigned _moreTick = 0;
	/** Prints the command prompt: the name of the party member in control, a colon, and '>'. */
	void prompt();

	/** Set when the Codex has been taken to the ending (use_vortex_cube): the front end then plays Ending. */
	/** The music that goes with the place (sub_377C8): a track number for the list in MusicTrack names, 0 for none. */
	/** Set by the host: plays sound effect `effect` of sub_36E85 with its first argument `param`. */
	std::function<void(int, int)> sound;
	/** Shows one frame of something that moves while the game waits (a missile in flight): the host renders and presents, and lets the frame's time pass. Without it nothing is shown. */
	std::function<void()> animationFrame;
	/** fly_missile: see Combat::onFly. */
	/** sub_37940: a thing on the view flashes in outline, the one who casts in colour 0x0C, what is worked on in 9. */
	void sparkle(int object, bool affected);
	/** The map's next picture comes in pixel by pixel (word_40298 before redraw_screen): call it when the world has been changed. */
	void dissolve();
	/** teleport_party with its last argument set (the moongates): the party dissolves away, and in again where it comes out. */
	void gateTravel(int nx, int ny, int nz);
	/**
	 * The party walks into the square (fromX, fromY) and leaves the map (gather_party), `move` is done, and it appears where it now stands. gather: 0 only `move`; 1 each member dissolves away
	 * and the party dissolves in at the far side; 2 without either (ladders, ropes and holes).
	 */
	void travelParty(int gather, int fromX, int fromY, const std::function<void()> &move);
	void gatherParty(int tx, int ty, bool dissolveEach);
	void flyMissiles(int tile, int flags, int z, int fromX, int fromY, const std::vector<std::pair<int, int>> &goals, int reach);
	/**
	 * Martian Dreams' music for the place and time (GAME.EXE sub_2FD00): level 2 or 3 song 3, any other level above the surface 2, combat 8, otherwise the day (hours 6 to 17) song 0 and the
	 * night song 1 (the numbers are the items of MUSIC.LZC).
	 */
	int mdSong() const;
	/**
	 * Savage Empire's song: music_choose (sub_37201) picks it (level 3 song 3, any other level above the ground 2, combat 8, otherwise song 0 or 1 by chance, random_range (sub_3B58F)) and music_play
	 * (sub_371A0) crossfades to it over 60 ticks. The original calls music_choose when a game starts or is loaded (sub_14FF5, sub_160A2), when the party changes level or place (climb_between_levels,
	 * sub_1983B, sub_252BB, sub_25433) and at the end of the story scenes, so combat starts no song of its own. APPROX(107): a change of level is every place the original calls it from.
	 */
	void partyHazardsForTest() { // partyHazards for the tests
		partyHazards();
	}
	void advanceTimeForTest(int minutes) { // u6AdvanceTime for the tests
		u6AdvanceTime(minutes);
	}
	void rumbleForTest() { // the flag of advance_time set and sub_1312A run, for the tests
		_quake = true;
		volcanoRumble();
	}
	void performAttackForTest(int actor, int target, int weaponObj) {
		_creatures.attackForTest(actor, target, weaponObj);
	}
	bool hurtForTest(int attacker, int defender, int damage) { // applyDamage, for the tests
		return _combat.applyDamage(attacker, defender, damage);
	}
	int chooseWeaponForTest(int actor, int target) {
		return _combat.chooseWeapon(actor, target);
	}
	bool spellSpecialForTest(const Magic::SpellInfo &spell, int caster, int tx, int ty, int target) { // cast_spell_effect's own part, for the tests
		return spellSpecial(spell, caster, tx, ty, target);
	}
	void useObjectForTest(int idx) {
		useObject(idx);
	}
	void setDrunkForTest(int n) {
		_drunk = n;
	}
	void changeLevelForTest(int nx, int ny, int nz) {
		changeLevel(nx, ny, nz);
	}
	bool actorStepForTest(int actor, int dir) { // sub_29046: one step of an actor
		_creatures.setPartyPlace(x, y);
		return _creatures.step(actor, dir);
	}
	void combatModeForTest(bool on) {
		_combatMode = on;
	}
	const Magic::BookView &bookViewForTest() const { // the spellbook's page while casting
		return _book;
	}
	int holderForTest() const { // the container opened in the pack view
		return _holder;
	}
	const std::vector<int> &packItemsForTest() const {
		return _items;
	}
	void readyForTest(int idx) {
		readyObject(idx);
	}
	void unreadyForTest(int idx) {
		unreadyObject(idx);
	}
	void fallAsleepForTest(int actor) {
		_combat.fallAsleep(actor);
	}
	int xrayForTest() const {
		return _xray;
	}
	int drunkForTest() const {
		return _drunk;
	}
	void setTimeStopForTest(int minutes) {
		_timeStop = minutes;
	}
	bool noMagicForTest() const {
		return noMagicNow();
	}
	void setNoMagicForTest(bool on) {
		setNoMagicTimer(on ? 0x14 : 0);
	}
	void actForTest(int actor) { // one turn of a creature (Creatures::act) with the party where it is, for the tests
		_creatures.act(actor, x, y, z);
	}
	void hurtThingForTest(int idx, int damage) { // actor_dies for a thing, for the tests
		hurtThing(idx, damage);
	}
	void decayForTest() { // actorStatusDecay for the tests
		actorStatusDecay();
	}
	void seedRandom(uint16_t seed) { // the generator of the game, for the tests that run the original beside the engine
		_rng.seed(seed);
	}
	void logEggPlacements(std::vector<int> *log) { // where the tries of eggs to put things about them are noted, for the tests
		_creatures.placeLog = log;
	}
	void hatchEggForTest(int egg, int hour, int px, int py) { // an egg looked at with the party at (px, py), for the tests
		_creatures.hatchForTest(egg, hour, px, py);
	}
	int nextRandomForTest() { // the next number of the game's generator, for the tests that compare how many numbers were rolled
		return (int)_rng.next();
	}
	ActorManager &actorsForTest() { // the actors' manager, for the tests
		return _actors;
	}
	int makeCreatureAtForTest(int typeWord, int px, int py, int pz) { // a creature made on the square with its pieces (sub_363E9), for the tests: its actor
		return _creatures.makeCreatureAt(typeWord, px, py, pz);
	}
	void makeU6CreatureForTest(int actor, int typeWord) { // the making of a creature of Ultima VI (sub_363E9 after the actor is allocated), for the tests
		_creatures.makeU6Creature(actor, typeWord);
	}
	void seAdvanceForTest(int minutes) { // seAdvanceTime for the tests
		seAdvanceTime(minutes);
	}
	int seLight() const { // the light of Savage Empire (byte_42253)
		return _seLight;
	}
	bool takesItem(int container, int item) const { // whether a container takes a thing (dropRecipient: container_takes_item in Savage Empire), for the tests
		return dropRecipient(container, item);
	}
	int seSong() const {
		return _seSong;
	}
	void seChooseSong();
	/** The music is on (Ctrl-A switches it, as GAME.EXE's sub_23C1A does): the song of mdSong() plays, else none. */
	bool mdMusicOn() const {
		return _mdMusicOn;
	}
	int music() const {
		return _music;
	}
	bool endingStarted() const {
		return _ending == 2;
	}
	/** Savage Empire's ending (SAVAGE.EXE's D, B and Y arguments, built by GAME.EXE's ending_launch (sub_2E34E)): the days, months and years that have gone since the start (day 1, month 1, year 0), and 'A' / 'T' (the talk flags of actors 2 and 0x33, bit 0x20: 0 when neither). */
	void seElapsed(int &days, int &months, int &years, char &who) const;
	/** Years, months and days of play since the new game's start (4/7/161), borrowing 28 days and 13 months. */
	void timePlayed(int &years, int &months, int &days) const;

	int x, y, z;
	GameClock gameClock;
	std::vector<std::string> log;
	TextWindow scroll; // the text scroll of the play screen
	TextWindow _convWin{2, 3, 18, 16, 0, 0x48}; // Savage Empire's conversation window over the map (the window at ds:B656: column 2, row 3, 18 x 16 characters)

	int actingActor() const;
	bool talking() const {
		return _talk != nullptr;
	}
	void mdEvent(int n); // a story event of a Martian Dreams conversation (the script command 0xD1, md_events.cpp)
	int mdExit() const {
		return _mdExit;
	}
	int mdPsychic(int actor, int which) const; // Martian Dreams: the psychic numbers of a member (ds:16B0)
	void mdSetPsychic(int actor, int which, int value);
	int mdDistance(int x1, int y1, int x2, int y2) const; // sub_1B2B8
	void mdTalk(int tx, int ty);
	int _mdExit = -1;                                     // word_41F2A: the exit code a story event left for the conversation
	void mdGet(int tx, int ty);                           // Martian Dreams' Get (md_commands.cpp)
	int mdThingAt(int tx, int ty) const;
	int mdTake(int idx, int actor, int location);
	void mdTent(int idx);                                 // recipe 0 (md_rest.cpp)
	void mdRestStart(int tx, int ty);
	bool mdRestCamp();
	bool mdRestSleep();
	bool mdRestRun();
	bool mdDream(int actor);
	bool mdMale(int actor);
	std::string mdMemberName(int actor) const;
	std::string bareName(const World::Obj &o) const; // object_name (Savage Empire) / name_without_article (Martian Dreams): a member's name, else the tile's name, no article and no quantity
	std::vector<int> _seBlankets; // the objects made over Savage Empire's sleepers
	int _mdRestX = 0, _mdRestY = 0, _mdRestHours = 0, _mdRestStep = 0, _mdTent[5] = {0, 0, 0, 0, 0};
	int mdReach() const;
	bool mdInReach(int tx, int ty);
	// Martian Dreams' dream machines and dreams (md_dream.cpp)
	void mdPowerUnderground(bool on);               // sub_53550 / sub_53760
	void mdPowerSurface();                         // sub_53D8D
	void mdPowerReset();                           // sub_53E92
	void mdLensScene();                            // sub_5415A
	void mdCanalScene();                           // sub_542B1
	void mdChsheketScene(std::function<void()> then = nullptr);
	void mdChsheketPlace();
	void mdSceneReset();                           // sub_3F798
	void mdScenePower();                           // sub_3F793                        // sub_543C4
	void mdLamps();                                // sub_538EE
	void mdCoalBelt();                             // sub_4F323
	int mdWarmth(int type) const;                  // sub_2020C
	bool mdInViewAt(int ox, int oy, int oz) const;
	void mdJet(int jet);                           // sub_55BA0
	void mdJets(int jet);                          // sub_55D62
	void mdSaveState() const;                      // our own file beside the save: the dream the party is in (the original keeps it in its own variables)
	void mdBarges();                               // sub_13F41: the barges of the canals
	void mdThings();                               // sub_22B27's loop over the things in view
	bool mdInView(int actor) const;                // sub_270D2 == 0
	int mdFindCarried(int actor, int type) const;  // sub_2BC7E
	void mdGasp(int actor, bool gasping);
	int mdLight() const;                           // byte_4112B
	int mdDefence(int actor) const;                // sub_18286
	void mdRayShot(int attacker, int weapon, int tx, int ty); // sub_18A64
	bool mdStrike(int attacker, int victim, int damage, int kind = 0); // sub_1A45C: a blow cut by the armour
	int mdTargetStrongest(int actor) const;        // sub_1BDB5's choice
	int mdTarget(int actor) const;                 // sub_1B69D: who a fighter goes for
	bool mdWorktype(int actor);
	bool mdWorktypeInner(int actor);                    // sub_29CE2's own worktypes
	void mdHazard(int actor);                      // sub_22780 / sub_22382
	void mdMinute(int minutes = 1);                // sub_22B27(n) for n = 0 or 1: with 0 the cold is looked at and what is on the squares, no time passes
	void mdHour();                                 // its hour loop
	void mdStreetLamps();                          // the street lamps (0xE4) follow the hour
	void mdBlocksLoaded();                         // sub_2E283: the things that run on the power, as the map's things are loaded
	void mdViewThings();                           // draw_map_view: the doors, the mirror and the 0xC9 in view change at the redraw of each turn
	void mdAmbient();                              // draw_map_view and sub_30435: the background sound of the nearest machine in view
	void mdLeverBridge(int lever);                 // sub_4F5A0
	void mdLeverPanel(int lever);                  // sub_5328B
	void mdLeverWorld(int lever);                  // sub_53496
	void mdDreamMachine(int cabinet);              // sub_5BC53
	void mdDreamStartNow(int quality, int sitter);
	void mdDreamStart(int quality, int sitter);    // sub_4FB90
	void mdDreamStartLevel3Now();
	void mdDreamStartLevel3();                     // sub_4FE5E
	void mdDreamWake();                            // sub_50007
	void mdDreamEnd(int actor);                    // sub_50651
	void mdDreamFinish(int actor);                 // sub_3F615 + sub_3F61A
	void mdDreamTouch(int obj);                    // sub_50218
	bool mdProtected(int attacker, int victim);    // sub_19A74 + sub_17D85: the people the story keeps alive
	int mdBreakableAt(int tx, int ty) const;       // sub_2043E: a thing that can be struck
	void mdHitThing(int attacker, int thing, int weapon, int damage = -1); // sub_19A74's thing branch
	int mdAttack(int attacker, int weapon, int tx, int ty, int aimed = -1);   // attack_with_weapon of Martian Dreams (ray_gun_setting): 2 out of range, 1 no ammunition
	void mdAttackCommand(int attacker, int weapon, int tx, int ty);          // weapon_ammo_spend's target and blow
	void mdSegments();                             // sub_2F8F8: the frames of the pieces of a 0x17F
	void mdClearTemp();                            // sub_2CAAD(-1, -1, -1)
	void mdBelt(bool pass);                        // sub_4EEB0: the conveyor belt of the factory
	void mdTeleport(int pad);                      // sub_25CAC: the teleporting pads
	void mdRaxachkScene();                         // sub_544F0: the person 0x66 is struck
	void seBurn(int x, int y);                     // fire_start (sub_32B5E): the fire at a square
	void seHazardEffect(int actor, int tile);      // sub_14338: what a hazard tile does to an actor
	void seHazards();
	void seHazardsOf(int actor);                              // sub_145A4 / sub_14338: the squares of Savage Empire
	bool seWorktype(int actor);                    // sub_27211's own worktypes (7, 9, 10, 11, 19, 154)
	void seAwaken();                               // sub_37566: the Avatar is dead (Savage Empire)
	void seHurtThing(int idx, int dmg);            // sub_2A99B for a thing that is not a person (a tree, the panel)
	void seTreeFalls(int x, int y);                // sub_2A29F
	void seControlPanel();                         // sub_2DED4: the scene of the destroyed control panel
	void blastPieces(int shape, int x, int y);    // the nine pieces of a blast, seen flying (Savage Empire's sub_38535, Martian Dreams' sub_1F08A)
	void mdBurst(int x, int y);                    // sub_1DC3B: a creature of the class flag 0x800 explodes as it dies
	void seExplode(int ex, int ey, bool device);   // sub_29A41 / sub_29AC1 with the chain of sub_318F5
	void mdAwaken();                               // sub_30093: the Avatar is dead outside a dream
	void mdDying(int actor);                       // sub_19300 before the body falls: the story of the dead (the people the game needs, the sand creature's brood, the vine's ends)
	void mdKilled(int actor);                      // sub_19300's count of the deaths of a dream; the last of the battle is the faint (sub_50836)
	void mdFaint();
	void mdExitCode(int code);                     // sub_55F77: what the exit code of a conversation does
	std::vector<int> mdContents(int box) const;    // the things inside a container
	void mdLoadState();                            // reads it back (main, after the save directory is set)
	void mdStart();                                // command_loop begins with advance_time(0), before the first prompt (main, after mdLoadState)
	void mdStepOn();                               // sub_27EE6's part for the squares of the dream
	void mdFaster();                               // sub_507F3: the animation of the terrain 0x6F speeds up
	int _mdPace = 0;                               // word_418FA
	bool mdDreaming() const {
		return _mdDreaming;
	}
	/** sub_2FF7D: the jingle of a fight that begins (song 5 on the surface, 15 below) unless the music is off or a fight is on; the host plays it with `MdMusic::sting`, -1 for none. */
	void mdSting() {
		if (_mdMusicOn && !_combatMode)
			_mdStingPending = z == 0 ? 5 : 15;
	}
	int mdTakeSting() {
		int s = _mdStingPending;
		_mdStingPending = -1;
		return s;
	}
	/** True once after a dream or a sleep until dawn: the host plays the morning song (sub_2FD5E(1)). */
	bool mdTakeMorning() {
		bool m = _mdMorning;
		_mdMorning = false;
		return m;
	}

private:
	void mdDreamBody(int bx, int by, int bz, int id, bool checkpoint = false);
	void mdDreamDied();
	int _mdCheck[2] = {0, 0}; // byte_41134 / 41135: the square the body comes back to when it dies in a dream
	void mdDreamGo(int frame, int qual, int qty);
	void mdDreamLeave();
	int mdMakeThing(int type, int word, int mx, int my, int level = 2);
	int mdMakeCreature(int word, int mx, int my, int worktype);
	void mdSceneFour(int qty, int qual);
	void mdSceneStore(bool first, int qual, int qty);
	void mdSceneAmmo();
	void mdSceneFive();
	void mdSceneMaze();
	void mdSceneSix();
	void mdSceneBattle(int qty, int qual);
	void mdEach(int x1, int y1, int x2, int y2, const std::function<bool(int)> &f, int level = -1);
	int _mdNoSave = 0;             // byte_409C5: 1 somebody the game needs is dead, 2 an important figure is
	bool _mdDreaming = false;      // word_4115A bit 4
	int _mdDreamId = 0;            // word_41184
	int _mdDreamFlag = 0;          // byte_41153
	int _mdWake[3] = {1, 1, 1};    // byte_41180 / 41181 / word_41182: the day, month and year the dreamer wakes on
	bool _mdMorning = false;
	int _mdStingPending = -1;
	bool _mdSleeping = false;      // byte_41BEE: a member dreams until dawn
	int _mdTurn = 0;               // word_4115E: the turn of the world (eighths) the lever of sub_53496 asks for
	World &_world;
	MapRenderer _renderer;
	Movement _movement;
	ActorManager _actors;
	MoveRules _rules;
	BorlandRandom _rng;
	Combat _combat;
	Creatures _creatures;
	Magic _magic;
	const Magic::SpellInfo *_spell = nullptr; // the spell being cast, waiting for its target
	Magic::BookView _book;                    // cmd_cast: the spellbook's page
	int _enchantStaff = -1;                   // spell_enchant: the staff the page is shown for (the spell chosen goes into it)
	int _castTyped = 0;                       // byte_3DD05: how many letters of a spell's words have been typed (four at most)
	int _castWord[4] = {};                    // ds:B6DB: the letters (0 = A)
	uint32_t _castLetters = 0;                // word_3DD06/08: the set of them
	void castKey(int key);
	int _stealing = -1; // the person whose things are on show for the Pickpocket spell
	void stealItem(int idx);
	void castSpell(const Magic::SpellInfo *spell, int caster, bool promptAfter = true);
	void useStaff(int staff);
	std::string restCheck();
	bool useHorse(int tx, int ty);
	void mountAt(int actor, int hx, int hy, int frame, bool existingRear); // sub_34AC1
	bool handleKeyInner(int key);
	void minutePassed();
	bool boardOrLeave(int tx, int ty);
	bool useVehicle(int tx, int ty); // Ultima VI's use_vehicle (34919)
	int dropVehicle(int type, int frame, int quality, int quantity); // sub_274B5: the vehicle thing made on the party's square
	bool shipParts(int part, int &mid, int &bow, int &stern);
	int shipHeading(int dir) const;
	void shipEnds(int mx, int my, int h, int &bx, int &by, int &sx, int &sy) const;
	void moveShipParts(int h);
	int _shipBow = -1, _shipStern = -1, _shipQuality = 0, _shipQuantity = 150; // the parts of the ship being sailed, and the number and hit points of its middle part
	std::vector<std::pair<int, int>> &_stowed = _world.stowed; // the skiffs and rafts stowed in the vehicle (type, frame): children of the vehicle actor 0 that stay with it from one vehicle to the next
	// byte_404B9 is the timer at globals[0x1F] (index 13 of the timers from 0x12): a storm cloak (0x51) worn sets it to 1 at each advance of time (0x14 when it is readied), the Negate Magic
	// spell to 0x14; while it is not 0 no one casts ("No magic at this time!") and the people do not use spell charges
	bool noMagicNow() const {
		return _world.game == GameId::Ultima6 && _world.actors.globals.size() > 0x1F && _world.actors.globals[0x1F] != 0;
	}
	void setNoMagicTimer(int v) {
		if (_world.game == GameId::Ultima6 && _world.actors.globals.size() > 0x1F)
			_world.actors.globals[0x1F] = (uint8_t)v;
	}
	bool _aboard = false;     // the party is on a skiff or raft: the leader's body has the vehicle's type
	int _footType = 0;        // the leader's own type while aboard
	int _footFrame = 0;
	void tileHazard(int actor);                       // sub_12F9B: the square under an actor hurts it
	void applyTileDamage(int actor, int tile);        // apply_tile_damage (12CD2)
	void partyHazards(int only = -1, int minutes = 1); // (only: the one actor to do; minutes: how many minutes advance_time was asked for, what is held in the hands takes them at once)
	void u6AdvanceTime(int minutes);                  // advance_time (sub_13305) of Ultima VI
	void castAt(int tx, int ty);
	void attackAt(int tx, int ty);
	void attackWeapon(); // announces the weapon of this round of the Attack command and asks for a target
	std::vector<int> _attackWeapons; // sub_2D7B5: the readied weapons (up to 8) the Attack command goes through, one target for each
	size_t _attackIndex = 0;
	std::unique_ptr<Talk> _talk; // a conversation in progress
	std::function<void()> _talkEnd; // what to do when it is over (a Martian Dreams scene)
	void talkEnded();
	bool _dreamShow = false; // a picture of a dream (MDREAM.LZC, 128 x 118) is in the right panel until a key is pressed
	std::vector<uint8_t> _dreamPixels;
	bool _mapShow = false; // a map picture of Martian Dreams is on the screen
	std::vector<uint8_t> _mapPixels;
	int _mapW = 0, _mapH = 0;
	int _mdDist = 1; // word_4E6F6: the distance of the partner chosen last (a carried one is 1)
	int _cx = 5, _cy = 5;        // cursor cell in the map view while targeting with it
	bool _cursor = false;
	bool _cursorHidden = false; // Martian Dreams / Savage Empire: Escape or the space bar take the cross of Look, Get, Talk and Attack away (the cursor mode of sub_17811 is 0): the command still waits and any other key is "what?"
	void look(int tx, int ty, int thing = -1); // (thing: an object chosen on a member's page, not a square of the map)
	int _lever = -1;             // Martian Dreams: the command whose lever is down on the strip under the map (0-7: Attack, Talk, Look, Get, Drop, Move, Use, Combat), from the key to the prompt
	int _pending = 0;            // command letter waiting for its target (a direction), or 0
	bool selectTarget(int key, int &tx, int &ty) const;
	void command(int key);
	void talkAt(int tx, int ty);
	bool directionKey(int cmd, int key); // Ultima VI's Get, Use and Move: the key after the command
	void seTalk(int tx, int ty);
	std::string talkName(int actor) const; // the name Talk prints: the person's own when his talk flag 1 is set (party_member_name), else what he is (name_without_article)
	bool _convLeaving = false; // Savage Empire: the conversation is over and "Press any key..." waits
	void drawConversationSE(Framebuffer &screen);
	void drawPortraitPanel(Framebuffer &screen, int who, const std::string &name);
	bool _mouseMove = false; // the key just made by a click on the map (mouseKey); _clickTx, _clickTy are the square clicked
	int _clickTx = 0, _clickTy = 0;
	bool _panelEvent = false; // Savage Empire: a Ready or Unready from the inventory page is on (its prompt differs)
	int _lookWho = -1; // Martian Dreams: the person looked at (sub_149EB): his portrait is in the right panel until a key is pressed
	void startTalk(int actor);
	void getAt(int tx, int ty);
	void useAt(int tx, int ty);
	void useObject(int idx);
	int _useSqX = -1, _useSqY = -1; // the square the cursor chose for Use (the reach of Martian Dreams is measured to it, sub_361AC)
	bool spellSpecial(const Magic::SpellInfo &spell, int caster, int tx, int ty, int target);
	void updateMoons();
	void placeGates();
	void buryMoonstone(int idx);
	void digAt(int key);
	void telescopeAt(int key);
	void endCharm(int actor);
	World::Obj _vanished; // the thing the Vanish spell took away (word_404BC), for Reappear
	bool _haveVanished = false;
	void operateDrawbridge(int crank);
	bool _eclipse = false; // byte_404BB: the Eclipse spell
	int _compassShown = -1; // word_3FC70: the direction the needle of the compass shows
	int _idleStep = 0x1E, _idleSign = -1; // word_3FC6E, word_3FC6C of Savage Empire: the count down to the next swing of the creatures 0x149 and the way they swing
	uint8_t _idleFlag[256] = {}, _idleCount[256] = {}; // the bytes at ds:54F0 and ds:54F1 of each actor: the state and the count down of the creatures 0x11E, 0x11F and 0x149
	unsigned _animTick = 0;    // word_3DB88
	int _chimes = 0;           // byte_4010C: the strokes of the clocks still to come
	int _tune = 0, _tuneAt = 0; // byte_4010B and byte_4010A: which of the two tunes the musician plays, and how far it has got
	bool _musicianSeen = false; // word_3DEA4
	BorlandRandom _noises;      // the chances of the background sounds (the original takes them from the game's numbers, but by the clock of its idle loop)
	uint8_t _palTick = 0;      // byte_3DA22
	int _timeStop = 0; // minutes of time stop left (byte_404BA)
	int _drunk = 0;    // the drunkenness counter (byte_404C0): wine, mead and ale raise it, an hour lowers it, above 3 a step may stagger ("Hic!")
	void toggleCombat();
	void helpParty();
	void avatarDied();
	bool _combatMode = false;
	int _seSong = -1, _seZ = -1;
	int _music = 0;
	void sfx(int effect, int param = 0) {
		if (sound && _world.game != GameId::MartianDreams && _mdSoundOn) // (the numbers of Ultima VI's effects mean nothing to Martian Dreams)
			sound(effect, param);
	}
	/** Martian Dreams' sound effect n (GAME.EXE sub_303A9). */
	void mdSfx(int effect) {
		if (sound && _world.game == GameId::MartianDreams && _mdSoundOn) {
			sound(effect, 0);
			if (_mdNoise >= 0)
				sound(_mdNoise, 1); // play_sound_effect starts the background sound again
		}
	}
	int _mdNoise = -1; // word_410C0: the effect that goes on and on, -1 none
	bool _mdSoundOn = true, _mdMusicOn = true; // word_41137 and word_3FB86 of GAME.EXE: the sound effects and the music are on // the track that should be playing: 1 to 12 in the order of the list at ds:2955 (ULTIMA, BOOTUP, INTRO, CREATE, FOREST, HORNPIPE, ENGAGE, STONES, DUNGEON, BRIT, GARGOYLE, END), 0 none
	void chooseMusic();
	void drawGem(Framebuffer &screen) const;
	bool _gem = false; // the overhead map of a gem is on the screen until a key is pressed
	int vehicleDirection(int requested);
	void windChanges();
	bool _spellQuiet = false;  // the spell has said its result itself (or the original says none)
	bool _telekinesis = false; // Use from a distance (the Telekinesis spell)
	void actorStatusDecay(int only = -1);
	void useSilverHorn();
	void readyObject(int idx);
	void unreadyObject(int idx);
	void dropStart(int idx);
	void dropWhere(int count);
	void moveItemStart(int idx, bool named = true); // (named: "Move-" is not on the screen yet)
	void moveWhere(int count);
	void moveGive(int target);
	void moveInto(int dest);
	bool moveBlocked(int idx, int x, int y, int dir);
	bool memberNear(int actor) const;
	bool _moveTarget = false; // "To " waits for the party member to receive the object chosen in the pack
	void dropAt(int tx, int ty);
	bool dropSurface(int tx, int ty) const;
	bool dropRecipient(int target, int item) const;
	void dropPlace(int item, int count, int tx, int ty, int recipient, bool free = true);
	int _instrument = 0;       // play_instrument (329EA): the effect of the instrument being played; the digit keys are its notes until another key is pressed
	int _actorView = -1;       // the person Look is showing (sub_2F969), until a key is pressed
	std::string _actorName;
	int _holder = -1;          // the container opened in the pack view (word_4BF59), -1 for the person
	int _packScroll = 0;       // the first of the objects the pack view shows (a multiple of four)
	bool _dropPending = false; // "Drop-" is waiting for the object to be chosen in the inventory
	int _dropItem = -1;		// the object chosen, while "Location: " waits for its place
	int _dropCount = 0;
	int _crystalLat = 0;
	static bool degrees(const std::string &s, char plus, char minus, int &out);
	bool _gemSpell = false; // the gem on show is the Peer spell's: "Done" follows it
	bool _eye = false;      // the Wizard Eye is being steered
	int _eyeX = 0, _eyeY = 0, _eyeLeft = 0, _eyeObject = -1;
	void eyeKey(int key);
	int _xray = 0;      // the X-ray spell or potion (spell_xray): the map shows through the walls for 100 redraws of the idle game (APPROX 75: about eight a second, the host's animate())
	bool _peek = false; // the map shows somewhere else (a telescope) until a key is pressed
	int _peekX = 0, _peekY = 0;
	void textKey(int key);
	void shrineChant(const std::string &mantra);
	bool _textActive = false; // a line of text is being typed (sub_1737A): the mantra at a shrine
	std::string _textBuf;
	int _textMax = 0;
	int _textPurpose = 0; // 1 a mantra, 2 a wish
	void wishDone(const std::string &wish);
	void gateTo(int n);
	bool enterMoongate(int px, int py);
	void useOrb(int idx);
	void orbAt(int tx, int ty);
	uint8_t _gateA = 0, _gateB = 0, _phaseA = 0, _phaseB = 0; // byte_40516..40519: the moons' gates and phases
	void moveSelect(int tx, int ty);
	void moveTo(int key);
	void readBook(int idx);
	bool _scrollStudied = false; // word_404F8: after "You study the scroll!" the Gargish translations in books are shown
	void useKeyOnDoor(int idx, bool lock, bool magic, bool unlock);
	void useChest(int idx, bool lock, bool magic, bool unlock);
	void searchHere(int idx);
	void extinguishLight(int idx);
	void useLever(int idx);
	void useLadder(int idx);
	void useKeyOn(int tx, int ty);
	void usePotionOn(int actor);
	void consumeOne(int idx);
	int findInInventory(int type);
	void fillBucket(bool milk);
	void useFishingPole();
	void explodeKeg();
	void explodeKegObject(int idx);
	void blastAt(int kx, int ky);  // the second half of sub_333BB: what is in the blast about a square takes 1-60, the doors there are blown up
	void volcanoRumble();          // sub_1312A with the flag of advance_time (word_3DB92): a volcano or fumarole in view shakes the screen, a fumarole sometimes erupts
	void blowUpDoors(int cx, int cy);
	void blastActors(int tx, int ty, std::vector<int> &out, int piece = 0x189);
	int attackableThing(int tx, int ty) const; // attackable_actor_at (sub_2B8E1) for a square with nobody on it: the first thing that can be a target
	void hurtThing(int idx, int damage);       // actor_dies (2C2E5) for a thing
	bool trapIn(int idx) const;   // sub_21B03: a trap (0x151, quality 0x16) lies in the thing
	void triggerTrap(int idx);    // trigger_trap (31E3C)
	bool _fishedToday = false; // one fish a day (byte_404BF, cleared when the day changes)
	bool _quake = false;       // word_3DB92 = 1: advance_time rolled the one in eight for a rumble
	int _kegTimer = 0;         // minutes until a lit powder keg explodes (word_404F4)
	int _kegObject = -1;
	bool carriedObject(const World::Obj &o) const;
	int _useItem = -1; // the key, lock pick or potion waiting for its target
	void changeLevel(int nx, int ny, int nz);
	void restKey(int key);
	void restCamp(int guard);
	bool eatFood(int member);
	void restHeal(int member, bool say);
	int _restCooldown = 0; // byte_4049B: hours before another rest mends the party
	void followLeader(int mode = 0);
	bool heldFollower(int actor);
	int formationBusy(int slot, int x, int y);
	int _formation[16] = {};
	bool _confirmSave = false;
	bool _promptLast = false;                    // the last thing printed is the spin-offs' prompt
	TextWindow _beforePrompt{0, 0, 1, 1};        // the message window before it
	int _confirmOther = 0; // 1: "Exit to DOS?" is asked, 2: "Restore game?"
	bool _restore = false; // "Restore game? Y": takeRestore
	bool _firstPrompt = true;
	bool _internalKey = false; // a key the game sends itself (the inventory a click opens), not one of the keyboard's
	int _cursorTick = 0, _cursorGlyph = 5; // the text cursor of Martian Dreams and Savage Empire
	bool _invShown = false; // the inventory page that Drop opened stays on the panel after the object is chosen (the running original of Savage Empire keeps it through Look, a step and Escape); a click on it takes it over
	bool _inventory = false; // the panel shows the inventory instead of the statistics
	int _selected = 0;
	int _pageMember = 0; // whose page the right panel shows while the game goes on (_invShown)
	int _swapMember = -1; // Ultima VI: the member in control, kept while "Drop-" works on the member whose page it is (put back at the prompt)
	bool panelKey(int key); // Ultima VI's keys of the right panel (sub_16399)
	void openPackContainer(int idx); // a container of the pack, opened on the member's page
	bool targetPending() const; // a command that waits for its target, the right panel staying at work
	bool tabKey(int key);       // Ultima VI's Tab cursor (sub_16399, byte_3DCE2): on the member's page or on the map
	bool mapCross(int key);     // an arrow or diagonal moves the cross on the map
	bool moveCross(int key);    // an arrow or diagonal moves the cross over the page's grid
	bool runIcon(int px, int py); // the selected command icon's command, with a click at (px, py) for what it asks first (event 0xA9)
	int _icon = -1;               // Ultima VI's selected command icon (byte_40515 - 0x81), -1 none
	int _iconX = 0, _iconY = 0;   // where the right click that runs it was
	bool _iconClick = false;      // mouseKey has just given the key of an icon clicked
	bool _noCross = false;        // the command was started by the mouse: the original has no keyboard cursor (byte_3DCE2 stays 0)
	void startedByMouse(bool page); // ... so what it asks for answers clicks only (`page`: a member's page was in the panel)
	void crossPoint(int &px, int &py) const; // where the cross of the page is on the screen
	void aimAt(int item);       // ... which takes a thing (-1: an empty place) of a member's page
	bool _invMouse = false; // the inventory of a non-Ultima VI game was opened by a click on a face: no cursor until a key moves one
	std::vector<int> _items;
	bool inventoryKey(int key);
	bool dropCursorKey(int key); // Ultima VI's cross on the member's page while "Drop-" waits for the thing
	int _dropView = 0; // what Ultima VI's panel shows while "Drop-" chooses: 0 the page, 1 the stats, 2 the party's list
	bool _tabPanel = false; // Tab's cross on the member's page (or the stats' buttons)
	bool _tabMap = false;   // ... and on the map while no command waits (at _cx, _cy)
	int _dropCol = 3, _dropRow = 0; // its place: column 0-6, row -1 (the name) to packRows() (the buttons)
	int packRows() const { // the rows of four of the page's pack
		return _world.game == GameId::Ultima6 ? 3 : 4;
	}
	void statsButtonPoint(int &px, int &py) const;
	void countDrawnPack(); // what drawing a spin-off's page does to the pack
	bool _dead = false;
	int _ending = 0; // 1 once the Codex has vanished and a key is awaited, 2 when the ending is to be played
	bool useVortexCube();
	std::string _number;
	int _restHours = 0; // digits typed for the Rest command
	int _panelMember = 0;     // word_3DD03: the member the stats page shows
	bool _panelStats = false; // the panel shows a member's stats (mode 0x90) instead of the party list (0x91)
	int _partyTop = 0;        // byte_3E01C: the first member the party list shows
	int _member = 0; // party member shown in the panel (the one the player controls, byte_404A4, while no other is looked at in the inventory)
	int _solo = -1;      // byte_40513: the roster place of the member who walks alone (the digit keys), -1 for party mode
	int _seAid = 0;      // word_4E53E: the helper Motazz sent (0 for none)
	int _seLight = 7;    // byte_42253: the light of Savage Empire (0 dark ... 7 full day), worked out by every advance of time
	int _seLastHour = -1; // byte_3FC97: the hour the last advance saw (-1 before the first)
	int _soloSaved = 0;  // byte_40514: the worktype the controlling member had before it was made to be controlled
	void soloKey(int key);
	// Martian Dreams' Use (md_use.cpp)
	std::vector<int> mdRecipesOf(int type) const;
	bool mdUsable(int type) const;
	void mdUseObject(int idx);
	// Savage Empire's Use (se_use.cpp)
	void seUseObject(int idx);
	bool seUsable(int type) const;
	void seAction(uint32_t sub, int idx);
	void seSearch(int idx);
	void seEnd();
	bool seInView(int actor) const;
	bool seGive(int actor, int type, int quantity);
	void seFlash(int fx, int fy);
	void seUseTerrain(int tx, int ty);
	void seFill(int container, int type, int quantity);
	int seMake(int type, int x, int y, int z, int quantity, int quality = 0); // sub_1B486: a new object on the map
	int seFind(int type, int x, int y) const;                                  // sub_1AC47: an object of the type on the square
	bool _seAsync = false;
	std::function<void(int, int, int)> _seThen; // what a handler does with the object chosen by "On " (-2 for none chosen) and its square
	void seAsk(std::function<void(int, int, int)> then);
	void seTotem(int totem);                                                    // sub_22EF7
	void seRitual(int code);                                                    // sub_22D86
	void seDanger();                                                            // sub_227AB
	void seGroup(int code);                                                     // sub_229F8
	void seAid(int member);                                                     // sub_2259E
	void seLook(int idx, const std::string &name);                              // sub_2EE8D: what the look at a thing says in Savage Empire
	void seRest();                                                             // sub_3A28B: Savage Empire's Rest
	bool seRestSleep();
	bool seRestRun();
	bool seDream(int actor);                                                   // sub_39F78
	void seGemScene();                                                         // sub_2DD70
	void seMoveItemTo(int tx, int ty);                                         // sub_302B8 (cmd_move): where a thing of the pack is moved to
	void seMoveItemOnto(int target, int tx, int ty);                           // the same once the target is known (Martian Dreams too)
	void seGetAt(int tx, int ty);
	void seChain(int x, int y, std::vector<int> &out) const;
	int seTargetAt(int tx, int ty) const;
	int seMainPart(int who, bool personOnly) const;                                             // sub_2FBBA: Get in Savage Empire
	int sePickUp(int idx, int actor);                                          // sub_1C4AB: a thing with what it holds goes into a pack (its new index)
	void seStepOn();                                                            // sub_254F4: the ladders and stairs of Savage Empire
	void seClimb(int idx);                                                      // sub_19505 for ropes and holes
	void sePad(int pad);                                                        // sub_1983B: the teleporting pads
	bool seBurns(int type) const;                                               // sub_2E7A2
	void seFire();                                                              // sub_3215F
	int sePackItem(int actor, int type) const;                                  // sub_1ADDA
	int seRoll(int lo, int hi);                                                 // sub_3B58F
	int seStrength(int actor) const;                                            // sub_285A0: the strength, less 3 / plus 3 by the status bits
	int seMaxHp(int actor) const;                                               // sub_2872A: twice the strength and four times the level, 1 to 255
	int seTimerLeft() const;
	void seSetTimer(int minutes, int object);
	void seAttackCommand(int attacker, int weapon, int tx, int ty);             // the Attack command's target and blow (sub_2B9E7)
	void seAdvanceTime(int minutes);                                            // advance_time (sub_14746) of Savage Empire
	void seActorMinute(int actor);                                              // what a minute does to one actor there
	void seTorches(int actor, int minutes, bool &lit);                          // the lit torches the member holds burn down
	void seLightLevel(bool lit);                                                // the light of the place and the hour
	void seTimerTick(int minutes);                                              // the device timer of sub_14746 (globals 0x5A / 0x5C)
	bool seTooWeak(int strength);                                               // sub_30E72: a roll of 1-30 below (45 - strength) / 2
	bool seReach(const World::Obj &target, int tx, int ty);                     // the "Out of range!" test of the "On " handlers (prints it)
	void seChosen(int tx, int ty);
	void mdContinue(int stage, int partner);
	void mdChosen(int tx, int ty);
	void mdAction(int recipe, int item, int first, int second);
	void mdLight(int lighter, int target);
	std::string mdLookExtra(const World::Obj &o) const;
	bool _mdAsync = false;
	int _mdItem = -1, _mdFirst = -1, _mdSecond = -1, _mdStage = 0;
	int _mdFail = 0; // word_4EB7A: set by the loading and unloading recipes when the thing was not done
	std::function<void()> _keyAfter;   // run when the waiting for keys has ended
	std::function<bool(int)> _keyHook; // a recipe waiting for keys: called with each key, true when it is done (then mdFinish)
	void mdAskKey(std::function<bool(int)> hook);
	void mdAskText(std::function<void(const std::string &)> done);
	void mdMidgame(int file, int pages, std::function<void()> then); // sub_53960: the pictures and texts of an intermission, a key after each line
	void mdFinish();                    // the end of a Use that waited: five moves and the prompt
	void mdPlant(int tx, int ty);       // sub_5CC45 after the location is chosen
	int _mdSqX[4] = {0, 0, 0, 0}, _mdSqY[4] = {0, 0, 0, 0}; // word_4E6A6 / word_4E6A8: the square chosen as the first (1) and as the second (2) partner; the object-less ones are the ground
	void mdPlace(int idx, int x, int y, int zz);                              // sub_2CFE2
	std::string mdGroundName(int tx, int ty) const;                           // the terrain of a square, as "a ..."
	void mdSpill(int x, int y);                                                // sub_5A35B: what is in a hole on the square spills out
	std::vector<int> _mdRecipes;
	void setControl(int index); // sub_13AE6
	int _leaderObject; // index of the leader's body in the world's object list
};

} // namespace Ultima6
} // namespace Ultima6

#endif
