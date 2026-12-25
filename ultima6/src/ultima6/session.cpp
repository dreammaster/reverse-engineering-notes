#include "ultima6/session.h"

#include "files/shape.h"
#include "ultima6/describe.h"
#include "ultima6/equipment.h"
#include "ultima6/stats_view.h"
#include "ultima6/ui.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Ultima6 {
namespace Ultima6 {

// ds:01A2 / ds:01AA of GAME.EXE: north, north-east, east, ... north-west
static const int DIR_DX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
static const int DIR_DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

// APPROX(7): not the original's exact behaviour, see docs/approximations.md
void GameClock::advance(int minutes) {
	minute += minutes;
	while (minute >= 60) {
		minute -= 60;
		++hour;
	}
	while (hour >= 24) {
		hour -= 24;
		++day;
	}
	while (day > 28) {
		day -= 28;
		++month;
	}
	while (month > 12) { // advance_time 137A0: the original checks the month against 0Ch, not Nuvie's 13
		month -= 12;
		++year;
	}
}

Game::Game(World &world) : scroll(22, 14, 17, 10), _world(world), _renderer(world), _movement(world), _actors(world, _movement), _combat(world, _rng, scroll), _creatures(world, _movement, _actors, _combat, _rng, scroll), _magic(world, _combat, _rng, scroll) {
	scroll.setFont(&world.font);
	// Ultima VI's combat flag (byte_40512) is globals[0x78] of the saved game: a game saved in a fight loads in it (and the new game's saved state is one, as the running original shows with its
	// "Break off combat!"; the spin-offs' flags, 0x78 and 0x34, are not read here: their new games say "Begin combat!")
	_combatMode = world.game == GameId::Ultima6 && world.actors.globals.size() > 0x78 && world.actors.globals[0x78] != 0;
	_world.canEnter = [this](int obj, int px, int py, int pz) { // can_actor_enter
		MoveRules rules;
		rules.partyMayShuffle = false;
		return _movement.check(px, py, pz, obj, rules).passable;
	};
	_combat.onHurt = [this](int actor) {
		_creatures.divide(actor);
	};
	_combat.onSfx = [this](int effect, int param) { sfx(effect, param); };
	_combat.onFly = [this](int tile, int flags, int level, int fx, int fy, const std::vector<std::pair<int, int>> &goals, int reach) { flyMissiles(tile, flags, level, fx, fy, goals, reach); };
	_combat.beforeHurt = [this](int attacker, int defender) { return mdProtected(attacker, defender); };
	_combat.onDying = [this](int actor) { mdDying(actor); };
	_combat.onDeath = [this](int actor) { mdKilled(actor); };
	_combat.onBurst = [this](int bx, int by) { mdBurst(bx, by); };
	_combat.onVanish = [this](int vx, int vy) {
		if (std::abs(vx - x) <= 5 && std::abs(vy - y) <= 5)
			dissolve();
	};
	if (_world.game == GameId::SavageEmpire) {
		_creatures.ownTurn = [this](int actor) { return seWorktype(actor); };
		_combat.onExplode = [this](int ex, int ey, bool device) { seExplode(ex, ey, device); };
		_combat.onHurtThing = [this](int thing, int damage) { seHurtThing(thing, damage); };
		_combat.onBurn = [this](int bx, int by) { seBurn(bx, by); };
	}
	_combat.noMagic = [this]() { return noMagicNow(); };
	_creatures.combatMode = [this]() { return _combatMode; };
	_combat.timeStop = &_timeStop;
	_combat.onShipHit = [this](int defender, int damage) { // actor_dies 2C3A9 for the party's own ship (actor 0 in the original; here the leader's body): the ship's hit points go down; when they are gone its pieces vanish and the party is on a raft of 10 hit points
		if (_world.game != GameId::Ultima6 || defender != 1 || !_aboard || _leaderObject < 0 || _world.objects[_leaderObject].type != 0x19C)
			return false;
		World::Obj &me = _world.objects[_leaderObject];
		if (damage < _shipQuantity) {
			_shipQuantity -= damage;
			me.quantity = (uint8_t)_shipQuantity;
			return true;
		}
		_world.moveParts(_leaderObject, me.x, me.y, true);
		me.type = 0x19F;
		me.frame = 0;
		_shipQuantity = 10;
		me.quantity = 10;
		_shipBow = _shipStern = -1;
		return true;
	};
	_creatures.castCharge = [this](int caster, int spellIndex, int target, int tx, int ty) { // perform_attack's cast_spell_effect: no words, no cost, no "Success"
		const Magic::SpellInfo *spell = Magic::byIndex(spellIndex);
		if (!spell)
			return false;
		const Magic::SpellInfo *saved = _spell;
		_spell = spell;
		_spellQuiet = true;
		bool done = spellSpecial(*spell, caster, tx, ty, target);
		if (!done)
			done = _magic.cast(caster, *spell, target);
		_spell = saved;
		return done;
	};
	if (_world.game == GameId::MartianDreams)
		_creatures.ownTurn = [this](int actor) { return mdWorktype(actor); };
		_creatures.dreaming = [this]() { return _mdDreaming; };
	_combat.onSwing = [this](int defender) {
		// perform_attack 2D63A: a blow that is not a missile makes its noise (effect 0x11) when it is struck within five squares of the party's place
		int k = _world.actorObject(defender);
		if (k < 0)
			return;
		int dx = std::abs((int)_world.objects[k].x - x), dy = std::abs((int)_world.objects[k].y - y);
		if (dx < 8 && dy < 8 && Combat::distance(dx, dy) < 6)
			sfx(0x11);
	};
	if (world.game != GameId::Ultima6) {
		scroll = TextWindow(23, 16, 16, 8); // the message window of both games (define_text_window at sub_12E93 7979-8027: columns 23-38, rows 16-23), not Ultima VI's (22, 14, 17, 10)
		scroll.setFont(&world.font);
		scroll.setBottomAligned(world.game == GameId::MartianDreams);
		scroll.setColours(0, world.paper.pixels[170 * world.paper.width + 200]); // black on the colour of the frame's message area
		_convWin.setFont(&world.font);
		_convWin.setAltColour(1);
	}
	world.avatarPosition(x, y, z);
	_leaderObject = world.actorObject(1);
	if (world.game == GameId::Ultima6 && _leaderObject >= 0) { // a game saved aboard: the leader's body is the vehicle (its quality and quantity are the ship's number and hit points)
		World::Obj &me = world.objects[_leaderObject];
		if (me.type == 0x19C || me.type == 0x19E || me.type == 0x19F || me.type == 0x1A7) {
			_aboard = true;
			_footType = 0x19A;
			_footFrame = 0;
			_shipQuality = me.quality;
			_shipQuantity = me.quantity;
			int mid;
			if (me.type == 0x19C)
				shipParts(_leaderObject, mid, _shipBow, _shipStern);
		}
	}
	chooseMusic();
	if (world.game == GameId::SavageEmpire)
		seChooseSong(); // the game starts: music_choose
	_rules.questFlag = !world.actors.globals.empty() && world.actors.globals[0] != 0;
	prompt();
	const std::vector<uint8_t> &g = world.actors.globals;
	// objlist +0x1BF3: minute, hour, day, month, year (u16)
	gameClock.minute = g[2];
	gameClock.hour = g[3];
	gameClock.day = g[4];
	gameClock.month = g[5];
	gameClock.year = g[6] | (g[7] << 8);
	if (world.game == GameId::SavageEmpire) {
		seAdvanceTime(0); // the start calls advance_time with nothing: the light, the hazards
	} else {
		_actors.hourChanged(gameClock);
		updateMoons();
		if (world.game == GameId::MartianDreams)
			mdBlocksLoaded();
	}
	if (world.game != GameId::MartianDreams) // (a loaded Martian Dreams game has not looked at its eggs: the original does that when the map cache is made again, which its moves do when the party leaves the 8 x 8 block)
		_creatures.checkEggs(x, y, z, gameClock.hour);
	else
		_creatures.noteCache(x, y, z);
}

bool Game::save() {
	std::vector<uint8_t> &g = _world.actors.globals;
	g[2] = (uint8_t)gameClock.minute;
	g[3] = (uint8_t)gameClock.hour;
	g[4] = (uint8_t)gameClock.day;
	g[5] = (uint8_t)gameClock.month;
	g[6] = (uint8_t)(gameClock.year & 0xFF);
	g[7] = (uint8_t)(gameClock.year >> 8);
	if (_world.game == GameId::Ultima6 && g.size() > 0x78)
		g[0x78] = _combatMode ? 1 : 0; // byte_40512
	if (_world.game == GameId::MartianDreams && !saveDir.empty())
		mdSaveState();
	return !saveDir.empty() && _world.save(saveDir);
}

// APPROX(10): not the original's exact behaviour, see docs/approximations.md
// What one game minute does (sub_13305): the clock, the timers, the hourly schedules and magic points, the party's hazards, the eggs.
void Game::minutePassed() {
	if (_world.game == GameId::SavageEmpire) { // advance_time (sub_14746) is its own routine
		seAdvanceTime(1);
		return;
	}
	if (_world.game == GameId::Ultima6) {
		u6AdvanceTime(1);
		return;
	}
	// Time Stop (byte_404BA, advance_time 1330F-1334C): while it lasts the whole minute is skipped, the clock included; the minute it runs out goes on as usual
	if (_timeStop > 1) {
		--_timeStop;
		return;
	}
	_timeStop = 0;
	gameClock.advance(1);
	if (_world.game == GameId::MartianDreams) { // sub_22B27: the hazards of Mars, the clock's hour loop
		mdMinute();
		if (gameClock.minute == 0)
			mdHour();
		mdStreetLamps();
	}
	if (gameClock.minute == 0) {
		_actors.hourChanged(gameClock);
		updateMoons();
		if (_restCooldown > 0)
			--_restCooldown;
	}
	windChanges();
	// the timers of light and the like count down a minute at a time
	for (int t = 0; t < 16; ++t)
		if (_world.actors.globals[0x12 + t])
			--_world.actors.globals[0x12 + t];
	if (gameClock.minute == 0) {
		// every hour the people with magic recover as many magic points as their level
		ObjList &al = _world.actors;
		for (int m = 0; m < al.partySize; ++m) {
			int actor = al.partyRoster[m];
			int ko = _world.actorObject(actor);
			int ot = ko >= 0 ? _world.objects[ko].type : 0;
			if (ot != 0x19A && ot != 0x17A && ot != 0x179 && ot != 0x182)
				continue; // advance_time 137D4-1384D: only the Avatar and the human kinds recover magic points
			int most = ActorStats::maxMagic(_world, actor);
			if (most)
				al.unknown13f1[actor] = (uint8_t)std::min<int>(most, al.unknown13f1[actor] + al.level[actor]);
		}
	}
	if (gameClock.hour == 0 && gameClock.minute == 0)
		_fishedToday = false; // the fish bite again each day
	if (_kegTimer > 0 && --_kegTimer == 0)
		explodeKeg();
	if (_world.game == GameId::Ultima6) { // advance_time's loop over the actors (133B5): each does what it holds in its hands (a member of the party) and then its conditions, before the next
		for (int actor = 0; actor < ObjList::ACTORS; ++actor) {
			partyHazards(actor);
			actorStatusDecay(actor);
		}
	} else {
		actorStatusDecay();
		partyHazards();
	}
	_creatures.despawn(x, y, z);
	_creatures.checkEggs(x, y, z, gameClock.hour);
	if (_world.actors.hp[1] == 0 && (_world.actors.status[1] & 0x10))
		avatarDied();
}

// sub_377C8: the track for where the party is: the gargoyle world (level 5) GARGOYLE, the surface one of STONES, ULTIMA, FOREST or BRIT by chance, any other level DUNGEON;
// a ship or skiff under the leader HORNPIPE; combat ENGAGE. It is chosen again whenever the level, the vehicle or combat changes, and after resting.
void Game::chooseMusic() {
	if (_world.game != GameId::Ultima6) {
		_music = 0;
		return;
	}
	static const int SURFACE[4] = {8, 1, 5, 10};
	int track = z == 5 ? 11 : z == 0 ? SURFACE[_rng.next() % 4] : 9;
	int type = _leaderObject >= 0 ? _world.objects[_leaderObject].type : 0;
	if (type == 0x19C || type == 0x19E)
		track = 6;
	if (_combatMode)
		track = 7;
	_music = track;
}

// music_choose (sub_37201)
void Game::seChooseSong() {
	_seZ = z;
	_seSong = z == 3 ? 3 : z > 0 ? 2 : _combatMode ? 8 : seRoll(0, 1);
}

int Game::mdSong() const {
	if (z == 2 || z == 3)
		return 3;
	if (z > 0)
		return 2;
	if (_combatMode)
		return 8;
	return gameClock.hour > 5 && gameClock.hour < 18 ? 0 : 1;
}

// sub_2A86A: the Avatar has died: darkness, a voice, and the Help spell (sub_1890C) brings the party back to Lord British's court
void Game::avatarDied() {
	if (_world.game == GameId::SavageEmpire) {
		seAwaken();
		return;
	}
	if (_world.game == GameId::MartianDreams && !_mdDreaming) {
		mdAwaken();
		return;
	}
	message("\nAn unending darkness engulfs thee...\n");
	message("\nA voice in the darkness intones, \"KAL LOR!\"\n");
	helpParty();
	_leaderObject = _world.actorObject(1);
	_world.avatarPosition(x, y, z);
}

// Time that passes without anyone acting (resting): minutes at a time.
void Game::advanceTime(int minutes) {
	if (_world.game == GameId::SavageEmpire) {
		seAdvanceTime(minutes);
		for (int i = 0; i < minutes && !_dead; ++i)
			_actors.scheduleUpdate(x, y, z);
		return;
	}
	if (_world.game == GameId::Ultima6) { // advance_time takes all the minutes at once
		u6AdvanceTime(minutes);
		_actors.scheduleUpdate(x, y, z);
		return;
	}
	for (int i = 0; i < minutes && !_dead; ++i) {
		minutePassed();
		_actors.scheduleUpdate(x, y, z);
	}
}

// advance_time (sub_13305) for `minutes` minutes taken at once (the one a minute of the turns is the same with 1): Time Stop and the timers count down by the minutes; a lit powder
// keg goes off; one roll of 1 in 8 (a flag of the screen); then actor by actor what a member holds in its hands takes all the minutes together (a roll for a torch, a ring) and its conditions
// are done once for each minute; then the clock goes on by the minutes, an hour at a time (the schedules, magic points), and the wind once.
void Game::u6AdvanceTime(int minutes) {
	if (_timeStop > 0) {
		if (_timeStop > minutes) {
			_timeStop -= minutes;
			return;
		}
		_timeStop = 0;
	}
	for (int t = 0; t < 16; ++t) {
		uint8_t &timer = _world.actors.globals[0x12 + t];
		if (timer)
			timer = timer > minutes ? (uint8_t)(timer - minutes) : 0;
	}
	if (_kegTimer > minutes) {
		_kegTimer -= minutes;
	} else if (_kegTimer > 0) {
		_kegTimer = 0;
		explodeKeg();
	}
	if (_rng.next() % 8 == 0) // random_range(0, 7): one in eight sets the flag draw_map_view and sub_1312A look at
		_quake = true;
	for (int actor = 0; actor < ObjList::ACTORS; ++actor) {
		partyHazards(actor, minutes);
		for (int m = 0; m < minutes; ++m)
			actorStatusDecay(actor);
		tileHazard(actor); // sub_12F9B once for each call of advance_time, whatever the minutes; then the flag of what was dealt with goes
		_world.actors.movementFlags[actor] &= 0xF7;
	}
	bool hourPassed = false;
	for (int m = 0; m < minutes; ++m) {
		gameClock.advance(1);
		if (gameClock.minute != 0)
			continue;
		hourPassed = true;
		if (_drunk > 0) // advance_time 137BF: an hour sobers one
			--_drunk;
		_actors.hourChanged(gameClock);
		if (_restCooldown > 0)
			--_restCooldown;
		ObjList &al = _world.actors;
		for (int mm = 0; mm < al.partySize; ++mm) { // advance_time 137D4: every hour the people with magic recover as many magic points as their level
			int actor = al.partyRoster[mm];
			int ko = _world.actorObject(actor);
			int ot = ko >= 0 ? _world.objects[ko].type : 0;
			if (ot != 0x19A && ot != 0x17A && ot != 0x179 && ot != 0x182)
				continue;
			int most = ActorStats::maxMagic(_world, actor);
			if (most)
				al.unknown13f1[actor] = (uint8_t)std::min<int>(most, al.unknown13f1[actor] + al.level[actor]);
		}
		if (gameClock.hour == 0)
			_fishedToday = false; // the fish bite again each day
	}
	if (hourPassed) {
		updateMoons();
		if (_world.game == GameId::Ultima6) { // advance_time 13873: the clocks and the bell ringer are told the hour
			const int strokes = gameClock.hour % 12 ? gameClock.hour % 12 : 12;
			_chimes = strokes;
			_creatures.struck = strokes;
		}
	}
	windChanges();
	_creatures.despawn(x, y, z);
	_creatures.checkEggs(x, y, z, gameClock.hour);
	volcanoRumble();
	if (_world.actors.hp[1] == 0 && (_world.actors.status[1] & 0x10))
		avatarDied();
}

// sub_2AB7A (after every command): the schedule-walkers first, then actors act in the order of the moves they have left until it is the player-controlled
// party member's turn. Every actor gets as many moves as its dexterity each minute (what is left over, or owed, carries on); when no actor has moves
// a minute passes and they are refilled. An actor 1.. that is on the party's level, near the party (within the 40 x 40 square), not paralysed, not
// asleep, not dead, not carried and not a follower (worktype 1) is a candidate; the first with all its moves, else the one with the most moves per
// dexterity, acts. Actors far away simply lose their moves.
void Game::runTurns() {
	ObjList &a = _world.actors;
	_actors.plans = 0;
	_actors.scheduleUpdate(x, y, z);
	_creatures.formation(x, y, z);
	struct Redraw { // the map is drawn once when the player's turn comes round, and the things in view change themselves (the running original: a door moves one step a turn, none while it waits)
		Game &game;
		~Redraw() {
			game.mdViewThings();
			game.mdAmbient();
		}
	} redraw{*this};
	int mask = z == 0 ? 0x3FF : 0xFF;
	int leader = a.partyRoster[0];
	for (int guard = 0; guard < 4000 && !_dead; ++guard) {
		int best = -1, bestMoves = 0, bestDex = 1;
		int left = (x - 16) & 0x3F8, top = (y - 16) & 0x3F8;
		for (int actor = 0; actor < ObjList::ACTORS; ++actor) {
			int k = _world.actorObject(actor);
			if (k < 0 || _world.objects[k].deleted)
				continue;
			int wt = a.worktype[actor], st = a.status[actor];
			int moves = (int8_t)a.moves[actor];
			if (!(st & 0x80) && _timeStop > 0) { // Time Stop: only the party moves
				a.moves[actor] = 0;
				continue;
			}
			if (wt == 0 || (st & 0x02) || ((st & 0x04) && wt != 0x80) || (st & 0x10) || moves <= 0)
				continue;
			const World::Obj &o = _world.objects[k];
			if (!o.onMap() || o.z != z)
				continue;
			bool inside = (((int)o.x - left) & mask) <= 0x27 && (((int)o.y - top) & mask) <= 0x27;
			if (!inside) {
				a.moves[actor] = 0;
				continue;
			}
			if (wt == 1)
				continue; // followers move with the leader
			int dex = a.dexterity[actor];
			int cross = moves * bestDex - dex * bestMoves;
			if (moves >= dex || cross > 0 || (cross == 0 && dex > bestDex)) {
				best = actor;
				bestMoves = moves;
				bestDex = dex;
			}
			if (moves >= dex)
				break;
		}
		if (best < 0) {
			// nobody can act: everyone's moves are refilled and a minute passes
			for (int actor = 0; actor < ObjList::ACTORS; ++actor) {
				int moves = (int8_t)a.moves[actor];
				a.moves[actor] = (uint8_t)(moves < 0 ? moves + a.dexterity[actor] : a.dexterity[actor]);
			}
			minutePassed();
			_actors.scheduleUpdate(x, y, z);
			continue;
		}
		if (_combat.dragStruggle(best)) { // run_actor_turns 2ADD2: the held lose their turn
			if (!_dead && a.hp[1] == 0 && (a.status[1] & 0x10))
				avatarDied();
			continue;
		}
		if (best == leader || a.worktype[best] == 2)
			return; // the player's turn
		int bw = a.worktype[best];
		bool fighting = (bw >= 3 && bw <= 0x10) || bw == 0x12 || bw == 0x13 || (bw >= 0x8B && bw <= 0x90) || bw == 0x94 || (bw >= 0x96 && bw <= 0x9B);
		if (best >= Creatures::FIRST_TEMP_ACTOR || (a.status[best] & 0x80) || fighting)
			_creatures.act(best, x, y, z);
		else
			_actors.act(best, x, y, z);
		int speaker = _creatures.takeTalkRequest();
		if (speaker >= 0 && !_talk) {
			message("\n");
			startTalk(speaker);
			return;
		}
	}
}

void Game::continueFrom(const TextWindow &window, const std::vector<std::string> &lines) {
	scroll = window;
	log = lines;
	if (_world.game == GameId::MartianDreams)
		scroll.clear(); // (empty but for the prompt, as after its saving)
	prompt();
}

void Game::prompt() {
	_noCross = false;
	// the name of the party member in control, a colon and '>' (command_loop prints it with %s:\n%>)
	// command_loop prints "%s:\n%>" the first time and "\n%s:\n%>" after each later command
	// the name is that of the member in control (byte_4112A, byte_404A4 in Ultima VI: the one who walks alone, else the leader), not always the leader's
	_lever = -1;
	_cursorHidden = false;
	if (_swapMember >= 0) { // the end of Ultima VI's Drop: the page of the member it took from stays in the panel
		_pageMember = _member;
		_member = _swapMember;
		_swapMember = -1;
		_invShown = !_dropView; // (the stats or the list looked at while choosing stay)
		_panelStats = _dropView == 1;
		_tabMap = false;
		_dropView = 0;
		_holder = -1;
	}
	const int who = _solo >= 0 && _solo < _world.actors.partySize ? _solo : 0;
	if (_panelEvent) {
		message(std::string("\n") + (const char *)_world.actors.partyNames[who] + ":\n>");
		return;
	}
	if (_world.game != GameId::Ultima6) { // command_loop of Martian Dreams and Savage Empire prints "%s%>" (ds:1044), the name and '>' on one line, after the blank line the last command left (compared with the running originals)
		_beforePrompt = scroll;
		message(std::string("\n") + (const char *)_world.actors.partyNames[who] + ">");
		_promptLast = true; // (the turns of the actors that follow the command print before it: handleKey takes it back and prints it again)
		_firstPrompt = false;
		return;
	}
	message(std::string(_firstPrompt ? "" : "\n") + (const char *)_world.actors.partyNames[who] + ":\n>");
	_firstPrompt = false;
}

bool Game::canWalk(int tx, int ty, int tz) {
	MoveResult r = _movement.check(tx, ty, tz, _leaderObject, _rules);
	if (r.denied) {
		message("\n\"Thou art not upon a Sacred Quest!\nPassage denied!\"\n");
		_rules.deniedPending = false;
	}
	return r.passable;
}

// APPROX(5): not the original's exact behaviour, see docs/approximations.md
// party_move (278A0..27988): a raft (0x19F) or balloon (0x1A7) goes where the wind and the player's wish together send it: the wish (or, on a raft over a current tile 8-15, the
// current) and the opposite of the wind's direction index the table at ds:181A; with no wind the wish is followed; without a wish and without wind nothing moves.
int Game::vehicleDirection(int requested) {
	static const int8_t SAIL[8][8] = {{0, 0, 1, 1, 0, 7, 7, 0}, {1, 1, 1, 2, 2, 1, 0, 0}, {1, 2, 2, 2, 3, 3, 2, 1}, {2, 2, 3, 3, 3, 4, 4, 3},
									  {4, 3, 3, 4, 4, 4, 5, 5}, {6, 5, 4, 4, 5, 5, 5, 6}, {7, 7, 6, 5, 5, 6, 6, 6}, {7, 0, 0, 7, 6, 6, 7, 7}};
	int type = _world.objects[_leaderObject].type;
	if (type != 0x19F && type != 0x1A7)
		return requested;
	int wind = _world.actors.globals.size() > 9 ? (int8_t)_world.actors.globals[9] : -1;
	int col = wind ^ 4, want = requested;
	if (type == 0x19F) {
		int tile = _world.map.tile(z, x, y) & 0xFF;
		if (tile >= 8 && tile < 16)
			want = tile - 8;
	}
	int d = col < 0 ? want : (want >= 0 && col < 8 ? SAIL[want][col] : -1);
	return d;
}

// sub_132A6: the wind changes now and then (one minute in 64, on the surface and on level 5): a random direction 0-6 or none (-1); under ground there is none.
void Game::windChanges() {
	std::vector<uint8_t> &g = _world.actors.globals;
	if (g.size() <= 9)
		return;
	if (z > 0 && z < 5) {
		g[9] = 0xFF;
	} else if (_rng.next() % 64 == 0) {
		g[9] = (uint8_t)((int)(_rng.next() % 8) - 1);
	}
}

bool Game::step(int dir) {
	bool slid = false;
	if (_world.game == GameId::Ultima6 && dir >= 0 && _drunk > 3 && _rng.next() % 2 != 0) { // party_move 278C8: drunk, a step may go the wrong way
		message("Hic!\n");
		dir = (int)(_rng.next() % 8);
	}
	dir = vehicleDirection(dir);
	// sub_28167: dizzy from a bad berry (byte_41136, the counter in globals[0x14] that counts down with the minutes) half the steps go in a random direction
	if (_world.game == GameId::MartianDreams && dir >= 0 && _world.actors.globals.size() > 0x14 && _world.actors.globals[0x14] && seRoll(0, 1)) {
		message("you are dizzy!\n");
		dir = seRoll(0, 7);
	}
	if (dir < 0) {
		message("Thou canst not move without wind!\n");
		return false;
	}
	int mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
	int nx = (x + DIR_DX[dir]) & mask, ny = (y + DIR_DY[dir]) & mask;
	const bool mouse = _mouseMove;
	_mouseMove = false;
	if (mouse && _world.game == GameId::SavageEmpire && DIR_DX[dir] && DIR_DY[dir] && !canWalk(nx, ny, z)) {
		// party_move 255B3-2570A (a step by the mouse): a diagonal step that cannot be made slides along the wall, on the axis along which the clicked square is farther (the other if equal) first
		const bool horizontalFirst = std::abs(_clickTx - x) > std::abs(_clickTy - y);
		const int hx = nx, hy = y, vx = x, vy = ny;
		if (horizontalFirst ? canWalk(hx, hy, z) : canWalk(vx, vy, z)) {
			if (horizontalFirst)
				ny = y;
			else
				nx = x;
		} else if (horizontalFirst ? canWalk(vx, vy, z) : canWalk(hx, hy, z)) {
			if (horizontalFirst)
				nx = x;
			else
				ny = y;
		}
		slid = nx == x || ny == y;
	}
	if (!canWalk(nx, ny, z)) {
		sfx(1, 0x137); // party_move 27AC9: a tone, the only answer
		return false;
	}
	if (DIR_DX[dir] && DIR_DY[dir] && !slid) {
		// a diagonal step needs one of the two squares it cuts across to be open (sub_2787E)
		if (!canWalk((x + DIR_DX[dir]) & mask, y, z) && !canWalk(x, (y + DIR_DY[dir]) & mask, z)) {
			sfx(1, 0x137);
			return false;
		}
	}
	int oldX = x, oldY = y;
	int cost = _world.moveCost(oldX, oldY, z);
	int vehicle = _aboard ? _world.objects[_leaderObject].type : 0, heading = 0;
	if (vehicle == 0x19C) {
		// the bow and stern of the ship's new heading need squares to sail in (can_actor_enter looks at the parts of a ship)
		heading = shipHeading(dir);
		int bx, by, sx, sy;
		shipEnds(nx, ny, heading, bx, by, sx, sy);
		if (!canWalk(bx, by, z) || !canWalk(sx, sy, z)) {
			sfx(1, 0x137);
			return false;
		}
	}
	// party_move 27B32-27C11: a member standing on the square the leader enters changes places with the leader (it goes to the square the leader leaves, facing the other way)
	for (int m = 0; m < _world.actors.partySize; ++m) {
		int member = _world.actors.partyRoster[m], mk = _world.actorObject(member);
		if (mk < 0 || mk == _leaderObject || (_world.actors.status[member] & 0x10) || _world.objects[mk].type == 0x162)
			continue;
		if (_world.objects[mk].x == nx && _world.objects[mk].y == ny && _world.objects[mk].z == z) {
			_world.moveObject(mk, oldX, oldY, z);
			_actors.face(member, (dir + 4) & 7, true);
		}
	}
	x = nx;
	y = ny;
	_world.moveObject(_leaderObject, x, y, z);
	_actors.face(_world.actors.partyRoster[_solo >= 0 ? _solo : 0], dir, true);
	if (_world.game != GameId::Ultima6) { // the step leaves its direction in the movement flags of the stepper, by which the followers take their places (they do not change when it sits down on a chair)
		uint8_t &mf = _world.actors.movementFlags[_world.actors.partyRoster[_solo >= 0 ? _solo : 0]];
		mf = (uint8_t)((mf & ~7) | dir);
	}
	// party_move 27C11: what a step costs a vessel. A ship goes by the wind (if there is any) through the table at ds:180A, a skiff by the current (tiles 8-15) through ds:1812
	static const uint8_t SHIP_COST[8] = {10, 5, 3, 4, 5, 4, 3, 5}, SKIFF_COST[8] = {3, 4, 5, 7, 10, 7, 5, 4};
	if (vehicle == 0x19C) {
		moveShipParts(heading);
		int wind = _world.actors.globals.size() > 9 ? (int8_t)_world.actors.globals[9] : -1;
		if (wind >= 0)
			cost = SHIP_COST[(dir - wind) & 7];
	} else if (vehicle == 0x19E) {
		int tile = _world.map.tile(z, x, y) & 0xFF, current = tile >= 8 && tile < 16 ? tile - 8 : dir;
		cost = SKIFF_COST[(dir - current) & 7];
	}
	followLeader();
	if (_world.game == GameId::Ultima6)
		placeGates(); // build_terrain_cache -> place_moongates at every refresh of the view
	_rules.deniedPending = true;
	_world.spendMoves(1, cost); // sub_28F67, counted on the square that was left
	_creatures.checkEggs(x, y, z, gameClock.hour);
	enterMoongate(x, y);
	if (_world.game == GameId::MartianDreams) {
		mdStepOn();
		mdSegments();
	}
	if (_world.game == GameId::SavageEmpire)
		seStepOn();
	return true;
}

// the "more" mark is the glyphs 1 to 4 of the font in turn (word_3DD24 = 1 in read_command_key)
int Game::moreGlyph() {
	return 1 + (++_moreTick / 3 & 3);
}

void Game::message(const std::string &text) {
	_promptLast = false;
	scroll.print(text);
	log.push_back(text);
	if (log.size() > 64)
		log.erase(log.begin());
}

bool Game::selectTarget(int key, int &tx, int &ty) const {
	int dir;
	switch (key) {
	case KEY_UP:
		dir = 0;
		break;
	case KEY_RIGHT:
		dir = 2;
		break;
	case KEY_DOWN:
		dir = 4;
		break;
	case KEY_LEFT:
		dir = 6;
		break;
	default:
		return false;
	}
	int mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
	tx = (x + DIR_DX[dir]) & mask;
	ty = (y + DIR_DY[dir]) & mask;
	return true;
}

// Ultima VI's Get, Use and Move (tried in the running original): a direction, diagonals included, acts at once; Enter and the command's own key are the square of the member in control, a digit the square
// of that member of the party; Escape and the space bar take the cross away, after which every key gives up with "what?", as any other key does
bool Game::directionKey(int cmd, int key) {
	if (!_cursorHidden && (key == KEY_ESC || key == KEY_SPACE)) {
		_cursorHidden = true;
		return true;
	}
	const int size = z == 0 ? MapData::SURFACE_SIZE : MapData::DUNGEON_SIZE;
	const int own = cmd + 32;
	int tx = -1, ty = -1, dir = -1;
	switch (key) {
	case KEY_UP: dir = 0; break;
	case KEY_PGUP: dir = 1; break;
	case KEY_RIGHT: dir = 2; break;
	case KEY_PGDN: dir = 3; break;
	case KEY_DOWN: dir = 4; break;
	case KEY_END: dir = 5; break;
	case KEY_LEFT: dir = 6; break;
	case KEY_HOME: dir = 7; break;
	default: break;
	}
	const int a = _world.actorObject(actingActor());
	const int mx = a >= 0 ? (int)_world.objects[a].x : x, my = a >= 0 ? (int)_world.objects[a].y : y;
	if (!_cursorHidden) {
		if (dir >= 0) {
			tx = (mx + DIR_DX[dir]) & (size - 1);
			ty = (my + DIR_DY[dir]) & (size - 1);
		} else if (key == KEY_ENTER || key == own || key == cmd) {
			tx = mx;
			ty = my;
		} else if (key >= '1' && key - '1' < _world.actors.partySize) {
			const int ob = _world.actorObject(_world.actors.partyRoster[key - '1']);
			if (ob >= 0) {
				tx = _world.objects[ob].x;
				ty = _world.objects[ob].y;
			}
		}
	}
	_pending = 0;
	_cursor = false;
	_cursorHidden = false;
	if (tx < 0) {
		message("what?\n");
		prompt();
		return true;
	}
	if (cmd == 'G') {
		getAt(tx, ty);
	} else if (cmd == 'U') {
		useAt(tx, ty);
	} else {
		moveSelect(tx, ty);
	}
	return true;
}

// APPROX(36): not the original's exact behaviour, see docs/approximations.md
void Game::talkAt(int tx, int ty) {
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	int actor = -1;
	for (int i : here)
		if (_world.objects[i].actor >= 0)
			actor = _world.objects[i].actor;
	if (actor < 0) {
		message("nothing!\n");
		prompt();
		return;
	}
	const int k = _world.actorObject(actor);
	if (k >= 0)
		message(bareName(_world.objects[k]) + "\n"); // (the cursor's choice is named: "Talk-Shamino")
	// cmd_talk (35130): who cannot be talked to, in the original's order
	const ObjList &a = _world.actors;
	if ((a.status[actor] & 0x80) && !memberNear(actor)) {
		message("\nNot on screen.\n");
		prompt();
		return;
	}
	int wt = a.worktype[actor], side = a.status[actor] & 0x60;
	if ((a.status[actor] & 0x10) || (a.status[actor] & 0x04) || (a.status[actor] & 0x02) || wt == 0x9B || wt == 0x13 || wt == 7 || wt == 0x12 || side == 0x20 || side == 0x60) {
		message("\n\nNo response\n");
		prompt();
		return;
	}
	if (_solo > 0) { // cmd_talk 20B08: only the Avatar talks when walking alone
		message("\nNot in solo mode.\n");
		prompt();
		return;
	}
	if (actor == actingActor()) {
		message("\nTalking to yourself?\n");
		prompt();
		return;
	}
	startTalk(actor);
}

// the frame, the portrait and the name on the plate of the right panel (Martian Dreams: sub_1F72A and sub_1F548, the frame at (184, 2), the face at (209, 10); Savage Empire: sub_3925F and
// sub_39003, the frame at (183, 6), the face at (210, 7))
void Game::drawPortraitPanel(Framebuffer &screen, int who, const std::string &name) {
	const bool md = _world.game == GameId::MartianDreams;
	Shape frame;
	if (md ? _world.mdConversationFrame(frame) : _world.seConversationFrame(frame)) {
		const int fx = md ? 184 : 183, fy = md ? 2 : 6;
		for (int j = 0; j < frame.height; ++j)
			for (int i = 0; i < frame.width; ++i) {
				const uint8_t v = frame.pixels[j * frame.width + i];
				if (v != Shape::TRANSPARENT)
					screen.pixels()[(fy + j) * Framebuffer::WIDTH + fx + i] = v;
			}
	}
	Shape back, face;
	const bool have = md ? _world.mdPortrait(who, back, face) : _world.sePortrait(who, gameClock.hour * 60 + gameClock.minute, back, face);
	if (have) {
		auto drawShape = [&](const Shape &sh, int sx, int sy) {
			for (int j = 0; j < sh.height; ++j)
				for (int i = 0; i < sh.width; ++i) {
					const int px = sx - sh.hotX + i, py = sy - sh.hotY + j;
					const uint8_t v = sh.pixels[j * sh.width + i];
					if (v != Shape::TRANSPARENT && px >= 0 && px < Framebuffer::WIDTH && py >= 0 && py < Framebuffer::HEIGHT)
						screen.pixels()[py * Framebuffer::WIDTH + px] = v;
				}
		};
		if (back.width)
			drawShape(back, md ? 0xD2 : 0xD3, md ? 10 : 8);
		drawShape(face, md ? 0xD1 : 0xD2, md ? 10 : 7);
	}
	Ui::drawText(screen, _world.font, 184 + ((14 - (int)name.size()) / 2 + 1) * 8, 8 + 12 * 8, name, 0);
}

// Savage Empire's conversation screen (sub_39A7A, look_person 2E9xx, sub_21998): the map window (8, 16, 160 x 144) is cleared to colour 0x48 and holds the conversation's text window, the
// eyes of the frame's top (tiles 0x175 and 0x176 at x 64 and 80) are blue, the right panel is the frame of BKGRND.LZC item 0 at (183, 6) with the portrait (the backdrop at (211, 8), the face at
// (210, 7)) and the name centred in the plate (the window at ds:B64D: column 23, row 1, the name in column (14 - length) / 2 + 1 of its row 12)
void Game::drawConversationSE(Framebuffer &screen) {
	const bool md = _world.game == GameId::MartianDreams;
	// Martian Dreams (sub_1F72A, sub_1F548): the map window is the colour of its panel (0xDC), the frame is item 1 of MDSCREEN.LZC at (184, 2), the landscape and the face at (210, 10) and (209, 10)
	const int fill = md ? 0xDC : 0x48;
	for (int py = 16; py < 160; ++py)
		for (int px = 8; px < 168; ++px)
			screen.pixels()[py * Framebuffer::WIDTH + px] = (uint8_t)fill;
	if (!md) {
		Ui::drawTile(screen, _world, 0x175, 0x40, 0);
		Ui::drawTile(screen, _world, 0x176, 0x50, 0);
	}
	drawPortraitPanel(screen, _talk->portraitActor(), mdMemberName(_talk->portraitActor()));
	_convWin.draw(screen, _world.font);
	if (++_cursorTick % 6 == 0)
		_cursorGlyph = (_cursorGlyph * 5 + 3) % 7 < 3 ? 5 : 8;
	if (_convWin.wantsMore())
		_convWin.drawCursor(screen, _world.font, moreGlyph(), 0);
	else
		_convWin.drawCursor(screen, _world.font, md ? 0 : _convLeaving ? 1 : _cursorGlyph, 0);
}

// Savage Empire's Talk (sub_14FF5 case 133, sub_1F870, sub_21998): what the cursor chose (target_at_square) must be a person, else "nothing!"; his name and a line end are printed (the name of a
// member of the party, else the person's own), then the refusals in the original's order, then the conversation (sub_21998 loc_219C0 "No response." for all of them)
void Game::seTalk(int tx, int ty) {
	const int t = seTargetAt(tx, ty);
	if (t < 0 || _world.objects[t].actor < 0) {
		message("nothing!\n");
		prompt();
		return;
	}
	const int actor = _world.objects[t].actor;
	message(talkName(actor) + "\n");
	const ObjList &a = _world.actors;
	auto noResponse = [&]() {
		message("\nNo response.\n");
		prompt();
	};
	if (actor == actingActor()) { // (the member in control is told so before any refusal: compared with the running original by a click on his own square)
		message("\nTalking to yourself?\n");
		prompt();
		return;
	}
	int ax = _world.objects[t].x, ay = _world.objects[t].y;
	if ((a.status[actor] & 0x80) && !(std::abs(ax - x) <= 5 && ay - y >= -4 && ay - y <= 4)) {
		noResponse();
		return;
	}
	if (_solo > 0 && actor != 0x19) {
		message("Not in solo mode!\n");
		prompt();
		return;
	}
	const int wt = a.worktype[actor];
	if ((a.status[actor] & 0x10) || (a.status[actor] & 0x04) || wt == 0x9B || wt == 0x13 || wt == 7 || !Talk::canTalk(_world, actor)) {
		noResponse();
		return;
	}
	if (actor == actingActor()) {
		message("\nTalking to yourself?\n");
		prompt();
		return;
	}
	startTalk(actor);
}

// sub_1EBEC: a conversation with a person begins (the player talked to them, or they walked up to the party)
void Game::startTalk(int actor) {
	const bool seConv = _world.game != GameId::Ultima6; // both spin-offs take the map window over for a conversation
	if (seConv) {
		_convWin.setColours(0, _world.game == GameId::MartianDreams ? 0xDC : 0x48);
		_convWin.clear();
	}
	std::unique_ptr<Talk> t(new Talk(_world, seConv ? _convWin : scroll, _rng, gameClock, actor));
	t->setColouredPrompt(seConv);
	if (!Talk::canTalk(_world, actor)) {
		message("\nFunny, no response.\n");
		talkEnded();
		prompt();
		return;
	}
	t->onNearby = [this](int npc) { return memberNear(npc); };
	t->onMount = [this](int npc) { // the script command 0x9C: sub_34AC1 (0, the way it faces, the party's square, the person)
		int k = _world.actorObject(npc);
		if (k >= 0)
			mountAt(npc, x, y, _world.actors.movementFlags[npc] & 7, false);
	};
	t->onSleep = [this]() {
		// the script command 0x9E (conv_execute_command 207C8): each member of the party who is near is healed as a night's rest heals (rest_heal), the screen fades, and the clock goes on an hour at a
		// time until it is five in the morning (nothing is done when it is five already)
		ObjList &al = _world.actors;
		for (int i = 0; i < al.partySize; ++i)
			if (memberNear(al.partyRoster[i]))
				restHeal(i, false);
		while (gameClock.hour != 5)
			advanceTime(60);
		dissolve(); // (207E0: the night is over)
	};
	if (_world.game == GameId::MartianDreams) { // the script command 0xD1 (sub_3F869)
		_mdExit = -1;
		t->onEvent = [this](int n) { mdEvent(n); };
	}
	_talk = std::move(t);
	_talk->start();
	_convLeaving = false;
	if (_talk->actor() < 0) {
		_talk.reset();
		talkEnded();
	} else if (seConv && _talk->state() == Conversation::ENDED) {
		_convWin.print("\n\nPress any key...");
		_convLeaving = true;
	}
}

// What a Martian Dreams scene does when its conversation is over (the original starts it with sub_3F864 and goes on afterwards)
void Game::talkEnded() {
	if (_world.game == GameId::MartianDreams && _mdExit >= 0) {
		mdExitCode(_mdExit); // (the code stays for the caller; the next conversation clears it)
	}
	std::function<void()> then;
	then.swap(_talkEnd);
	if (then)
		then();
}

// APPROX(29): not the original's exact behaviour, see docs/approximations.md
void Game::look(int tx, int ty, int thing) {
	message(_world.game == GameId::Ultima6 ? "Thou dost see " : "You see "); // the spin-offs' cmd_look says "You see " (ds:0AC8 of SE, MD's string table)
	std::vector<int> here;
	_world.objectsAt(tx, ty, z, here);
	int top = -1;
	for (int i : here)
		if (!_world.objects[i].invisible())
			top = i;
	if (_world.game != GameId::Ultima6) { // the cursor's target_object (sub_16DC0, sub_3390A -> sub_188F1): what target_at_square finds, the wide and tall things that spill over the square included
		top = seTargetAt(tx, ty);
		if (top >= 0 && _world.objects[top].invisible())
			top = -1;
	}
	if (thing >= 0) {
		top = thing;
		here.assign(1, thing);
	}
	std::string text;
	if (top < 0) {
		int tile = _world.map.tile(z, tx, ty);
		if (tile == 0xFF || tile == ViewGrid::darkTile(_world.game)) { // cmd_look 30348: a blank cell (word_48F2F, set by sub_15747) is "darkness."
			text = "darkness.\n";
		} else {
			text = Describe::article(_world, tile) + Describe::tileName(_world, tile, false) + ".\n";
			if (_world.game == GameId::Ultima6 && std::abs(tx - x) <= 1 && std::abs(ty - y) <= 1) // looking at nothing on a square next to the party (the spin-offs' cmd_look does not search the ground: compared with the running originals)
				text += "\nSearching here, you find nothing.\n";
		}
	} else {
		const World::Obj &o = _world.objects[top];
		text = Describe::object(_world, o);
		if (o.actor >= 0 && o.actor <= 1 && _world.game == GameId::MartianDreams) { // cmd_look (1507A): the Avatar is "Yourself" (no portrait)
			message("Yourself\n");
			prompt();
			return;
		}
		if (o.actor >= 0 && _world.game == GameId::MartianDreams) { // cmd_look (15086-150C8): the person is named (a member of the party by his name, the rest with an article), nothing more is
			// printed, and sub_149EB shows his portrait in the right panel until a key is pressed
			message(_world.actors.status[o.actor] & 0x80 ? mdMemberName(o.actor) : text);
			_lookWho = o.actor;
			return;
		}
		if (o.actor >= 0) { // cmd_look: a person is named and shown (sub_2F969) unless the party is aboard a ship
			if ((_world.game == GameId::SavageEmpire || (_world.game == GameId::Ultima6 && !_aboard)) && (_world.actors.status[o.actor] & 0x80))
				text = mdMemberName(o.actor); // a member of the party is named, without article (the running originals: "You see Tesla.", "Thou dost see Shamino", cmd_look 304B2: no article for a member unless aboard)
			message(text + (_world.game == GameId::Ultima6 ? "" : ".") + "\n"); // the spin-offs end the name of a person with a full stop too
			if (!_aboard && _world.game == GameId::SavageEmpire) { // sub_2E9xx: the portrait panel of the conversation, until a key
				_lookWho = o.actor;
				return;
			}
			if (!_aboard) {
				_actorView = o.actor;
				_actorName = text;
				return;
			}
			prompt();
			return;
		}
		if (o.actor < 0 && _world.game == GameId::SavageEmpire) { // sub_2EE8D, Savage Empire's own look: the name, what some things add (the notes found on the headless statue, what a bucket holds), the full stop,
			// the time that a sundial shows by day, then the search of a container beside the member
			seLook(top, text);
			return;
		}
		if (o.actor < 0 && _world.game == GameId::MartianDreams) { // MD's own look: the name and what the thing tells of its state
			message(text + ".\n" + mdLookExtra(o));
			if (o.type == 0x124) { // sub_14ED4: the picture of the dream that its quality names (sub_1F771) is shown until a key
				Bytes pic;
				Shape shape;
				if (_world.mdDreamItem(o.quality, pic) && pic.size() > 4 && shape.load(&pic[4], pic.size() - 4) && shape.width == 128 && shape.height == 118) {
					_dreamPixels = shape.pixels;
					_dreamShow = true;
					return;
				}
			}
			if (o.type == 0x1CC) { // sub_14ED4: a thing that starts a scene (flag 0x40 of actor 2 and his talk)
				_world.actors.talkFlags[2] |= 0x40;
				startTalk(2);
				return;
			}
			// sub_14D04: a container (the types of ds:0D60) that is not carried, within a square, and open (a frame 0 below type 0x151) gives up what it holds
			static const uint16_t HOLDERS[15] = {0x50, 0x51, 0x52, 0x53, 0x55, 0x56, 0x57, 0x59, 0x130, 0x8B, 0x155, 0x101, 0x68, 0x11C, 0x11D};
			bool holder = false;
			for (uint16_t h : HOLDERS)
				holder |= o.type == h;
			if (holder && !carriedObject(o) && (o.type >= 0x151 || o.frame == 0))
				searchHere(top);
			prompt();
			return;
		}
		if (o.actor < 0) {
			// cmd_look (30567-30653): the weight when it is 1-254 (". It weighs" / ". They weigh" N.M "stones"), what the thing can do as a weapon and
			// absorb as armour
			int w = _world.weightOf(top) + _world.contentsWeight(top);
			bool one = _world.quantityOf(o) == 1;
			bool weighed = w > 0 && w < 0xFF;
			if (weighed)
				text += std::string(one ? ". It weighs" : ". They weigh") + " " + std::to_string(w / 10) + "." + std::to_string(w % 10) + " stones";
			int dmg = Combat::weaponDamageOf(o.type), arm = Combat::armourOf(o.type);
			if (dmg > 0)
				text += std::string(!weighed ? ". It" : arm == 0 ? " and" : ",") + " can do " + std::to_string(dmg) + " point" + (dmg == 1 ? "" : "s") + " of damage";
			if (arm > 0)
				text += " and can absorb " + std::to_string(arm) + " point" + (arm == 1 ? "" : "s") + " of damage";
		}
		// the readable things (the table at ds:1CDA: 0x97, 0x3D, 0x98, 0x10E, 0x3B) are followed by what they say instead of the full stop
		if (o.actor < 0 && (o.type == 0x97 || o.type == 0x3D || o.type == 0x98 || o.type == 0x10E || o.type == 0x3B)) {
			message(text);
			bool read = false;
			std::vector<int> stack;
			if (carriedObject(o))
				stack.push_back(top);
			else
				for (size_t i = here.size(); i-- > 0;)
					stack.push_back(here[i]);
			for (int i : stack)
				if (_world.objects[i].quality != 0) {
					if (!read)
						message(":");
					readBook(i);
					read = true;
				}
			message("\n");
			prompt();
			return;
		}
		text += ".\n";
	}
	message(text);
	prompt();
}

// Ultima VI's keys of the right panel (sub_16399, tried in the running original): F1 to F8 open a member's page (his stats while stats are shown); on a page '*' turns to the stats, '/' to the party's
// list, '+' and '-' to the next and the previous member, the backquote to the next combat mode; on the stats '*' is the page; '+' and '-' scroll a long list
bool Game::panelKey(int key) {
	const int size = _world.actors.partySize;
	const bool member = key >= KEY_F1 && key < KEY_F1 + size;
	if ((_pending && !targetPending()) || _inventory) {
		if (member && _inventory && _dropPending) { // the page "Drop-" chooses from
			_member = key - KEY_F1;
			_holder = -1;
			_packScroll = 0;
			return true;
		}
		return false;
	}
	if (member) {
		if (_panelStats) {
			_panelMember = key - KEY_F1;
			return true;
		}
		return handleKey(KEY_PANEL + 0x200 + key - KEY_F1);
	}
	if (_invShown) {
		if (key == '*')
			return handleKey(KEY_PANEL + 0x352);
		if (key == '/')
			return handleKey(KEY_PANEL + 0x351);
		if (key == '+')
			return _pageMember < size - 1 ? handleKey(KEY_PANEL + 0x353) : true;
		if (key == '-')
			return _pageMember > 0 ? handleKey(KEY_PANEL + 0x354) : true;
		if (key == '`' || key == '~')
			return _pageMember > 0 ? handleKey(KEY_PANEL + 0x355) : true;
	} else if (_panelStats) {
		if (key == '*')
			return handleKey(KEY_PANEL + 0x200 + _panelMember);
		if (key == '/')
			return handleKey(KEY_PANEL);
		if (key == '+')
			return handleKey(KEY_PANEL + 3);
		if (key == '-')
			return handleKey(KEY_PANEL + 4);
	} else if (key == '+' && _partyTop < size - 5) {
		return handleKey(KEY_PANEL + 2);
	} else if (key == '-' && _partyTop > 0) {
		return handleKey(KEY_PANEL + 1);
	}
	return false;
}

// an arrow or diagonal of the cross on the map (loc_16ACA: within the map's eleven squares and seven squares' distance from the middle)
bool Game::mapCross(int key) {
	int dx = 0, dy = 0;
	switch (key) {
	case KEY_UP: dy = -1; break;
	case KEY_DOWN: dy = 1; break;
	case KEY_LEFT: dx = -1; break;
	case KEY_RIGHT: dx = 1; break;
	case KEY_HOME: dx = dy = -1; break;
	case KEY_PGUP: dx = 1; dy = -1; break;
	case KEY_END: dx = -1; dy = 1; break;
	case KEY_PGDN: dx = dy = 1; break;
	default: return false;
	}
	const int nx = _cx + dx, ny = _cy + dy;
	if (nx >= 0 && nx <= 10 && ny >= 0 && ny <= 10 && Combat::distance(std::abs(nx - 5), std::abs(ny - 5)) <= 7) {
		_cx = nx;
		_cy = ny;
	}
	return true;
}

// Tab (sub_16399, every case tried in the running original): from the party's list or the stats it puts the cross on the map, from a member's page on the first place of his pack; while a command
// waits it goes from the map to the page and back. On the map the arrows move it (to seven squares' distance) and Enter gives "what?"; on the page Enter is a click where it stands. Escape and
// the space bar take it away
bool Game::tabKey(int key) {
	if (_mouseMove || key == KEY_NONE || key >= KEY_PANEL) {
		if (_mouseMove)
			_tabMap = false;
		return false;
	}
	const int size = _world.actors.partySize;
	if (_inventory && _dropPending) { // the choice of "Drop-" has the page's cross already: Tab takes it to the map and back
		if (key == '\t') {
			_tabMap = !_tabMap;
			_cx = _cy = 5;
			return true;
		}
		if (!_tabMap)
			return false;
		if (key == KEY_ENTER) {
			_tabMap = false;
			return handleKey(KEY_PANEL + 0x358);
		}
		if (mapCross(key))
			return true;
		_tabMap = false;
		if (key == KEY_ESC || key == KEY_SPACE) {
			_cursorHidden = true;
			return true;
		}
		return false;
	}
	if (_inventory || (_pending && !targetPending()))
		return false;
	if (_actorView >= 0 || _lookWho >= 0)
		return false; // (the picture of the one looked at takes the next key)
	if (key == '\t' && _pending && _cursorHidden && !_tabPanel) { // no cross yet: Tab brings it to the map
		_cursorHidden = _noCross = false;
		_cx = _cy = 5;
		return true;
	}
	if (key == '\t') {
		if (_tabPanel) {
			_tabPanel = false;
			_cursorHidden = false;
			if (!_pending) {
				_tabMap = true;
				_cx = _cy = 5;
			}
		} else if (_tabMap || _pending || _invShown) {
			if (!_invShown) { // the page of the member in control
				_pageMember = _member;
				_invShown = true;
				_panelStats = false;
				_holder = -1;
				_packScroll = 0;
			}
			_tabPanel = true;
			_tabMap = false;
			_dropCol = 3;
			_dropRow = 0;
		} else {
			_tabMap = true;
			_cx = _cy = 5;
		}
		return true;
	}
	if (_tabPanel) {
		if (!_invShown) { // the stats page: the row of its buttons
			_dropRow = 3;
			_dropCol = std::max(0, std::min(3, _dropCol + (key == KEY_RIGHT) - (key == KEY_LEFT)));
			if (key == KEY_LEFT || key == KEY_RIGHT || key == KEY_UP || key == KEY_DOWN)
				return true;
		} else {
			const int shown = std::min(_pageMember, size - 1);
			inventoryItems(_world, shown, _items, _holder);
			const int acting = _member;
			_member = shown;
			const bool moved = moveCross(key);
			_member = acting;
			if (moved)
				return true;
		}
		if (key == KEY_ENTER) {
			int px, py;
			crossPoint(px, py);
			const bool waiting = _pending != 0;
			const int code = mouseKey(px, py, false);
			if (code)
				handleKey(code);
			if ((waiting && !_pending) || (!_invShown && !_panelStats))
				_tabPanel = false;
			return true;
		}
		if (key == KEY_ESC || key == KEY_SPACE) {
			_tabPanel = false;
			if (_pending)
				_cursorHidden = true;
			return true;
		}
		const bool panel = (key >= KEY_F1 && key <= KEY_F10) || key == '*' || key == '/' || key == '+' || key == '-' || key == '`' || key == '~' || (key >= '0' && key <= '9');
		if (!panel)
			_tabPanel = false;
		return false;
	}
	if (!_tabMap)
		return false;
	if (mapCross(key))
		return true;
	_tabMap = false;
	if (key == KEY_ENTER && _icon >= 0 && !_pending) { // sub_16399 16A28: the first Enter of the Tab cursor runs the selected command there
		runIcon(std::max(8, std::min(167, _cx * 16 + 8)), std::max(8, std::min(167, _cy * 16 + 8)));
		return true;
	}
	if (key == KEY_ESC || key == KEY_SPACE)
		return true;
	if (key == KEY_ENTER || (key >= '1' && key < '1' + size)) {
		message("what?\n");
		prompt();
		return true;
	}
	return false;
}

void Game::startedByMouse(bool page) {
	if (_world.game != GameId::Ultima6 || !(_pending || _cursor || _dropPending))
		return; // (the next thing asked for would be at the prompt)
	_noCross = true;
	_cursorHidden = true; // any key gives up with "what?" (Look-what?, Get-what?), Tab brings the cross
	if (_dropPending && !page) { // the panel stays as it is: only the key 'd' opens the page to choose from
		_dropView = _panelStats ? 1 : 2;
		if (_panelStats)
			_panelMember = std::min(_panelMember, _world.actors.partySize - 1);
	}
}

bool Game::runIcon(int px, int py) {
	static const char ICONS[] = "ACTLGDMURB"; // the keys of the ten icons
	const int icon = _icon;
	if (icon < 0)
		return true;
	const bool page = _invShown;
	if (!handleKey(ICONS[icon]))
		return false;
	startedByMouse(page);
	// (read_command_key case 169: the next thing read is a click at the cursor, except after Cast and Rest)
	if (icon == 1 || icon == 8)
		return true;
	if (!(_pending || _cursor || _dropPending || _moveTarget)) { // nothing asked for it: the prompt does
		if (!_talk && !_textActive && _actorView < 0 && !_confirmSave && !_confirmOther) {
			message("what?\n");
			prompt();
		}
		return true;
	}
	const int k = mouseKey(px, py, false);
	return k ? handleKey(k) : true;
}

void Game::command(int key) {
	int c = key >= 'a' && key <= 'z' ? key - 32 : key;
	if (_world.game == GameId::Ultima6 && !_internalKey && c >= 'A' && c <= 'Z') {
		// the letters of Ultima VI's commands (the others, tried in the running original, answer "what?"; the port keeps I for the inventory)
		const bool known = c == 'T' || c == 'C' || c == 'A' || c == 'G' || c == 'U' || c == 'M' || c == 'B' || c == 'R' || c == 'L' || c == 'I' || c == 'D';
		if (!known) {
			message("what?\n");
			prompt();
			return;
		}
	}
	if (!_internalKey && (key == KEY_ENTER || (key > 32 && key < 127 && !(c >= 'A' && c <= 'Z')) || (_world.game == GameId::Ultima6 && key >= KEY_F1 && key <= KEY_F10))) {
		// Enter, the digits that are no party member's number and every other printable key (the digits, the punctuation, tried in the three running originals): "what?"
		message("what?\n");
		prompt();
		return;
	}
	if (_world.game != GameId::Ultima6 && !_internalKey && c >= 'A' && c <= 'Z') {
		// the keys of Martian Dreams and Savage Empire (all the letters were tried in both running originals, the answer to the others is "what?"): Attack, Combat, Drop, Get, Look, Move, Talk and Use, and
		// Savage Empire's Rest too
		const bool known = c == 'A' || c == 'B' || c == 'D' || c == 'G' || c == 'L' || c == 'M' || c == 'T' || c == 'U' || (c == 'R' && _world.game == GameId::SavageEmpire);
		if (!known) {
			message("what?\n");
			prompt();
			return;
		}
	}
	if (_world.game == GameId::MartianDreams) { // the lever of the command goes down until the prompt (the pictures of MDSCREEN.LZC)
		static const char KEYS[8] = {'A', 'T', 'L', 'G', 'D', 'M', 'U', 'B'};
		for (int i = 0; i < 8; ++i)
			if (KEYS[i] == c && i != 7)
				_lever = i;
	}
	switch (c) {
	case 'T':
		message("Talk-");
		_pending = 't'; // the cursor chooses in all three games (sub_23C1A case 130; Savage Empire's cmd at sub_14FF5 case 133 too; Ultima VI's Talk waits for Enter as its Look does)
		_cursor = true;
		_cx = _cy = 5;
		break;
	case 'C': { // check_spellbook and cmd_cast 25A0F-25A56: a readied book, magic that works, spells in the books; the page is shown and a spell chosen with the arrows or typed
		message("Cast-");
		int caster = _world.actors.partyRoster[_member];
		_book = Magic::BookView();
		if (!_magic.checkBook(caster, _book.book)) {
			prompt();
			break;
		}
		if (noMagicNow()) {
			message("No magic at this time!\n");
			prompt();
			break;
		}
		_magic.buildView(_book);
		if (_book.empty()) {
			message("No spells in the spellbook!\n");
			prompt();
			break;
		}
		_magic.layoutView(_book, caster);
		_pending = 'C';
		_castTyped = 0;
		_castLetters = 0;
		break;
	}
	case 'A':
		message("Attack");
		if (_aboard && _world.objects[_leaderObject].type != 0x19C) { // cmd_attack: only a ship can fight
			message("-Not while aboard ship!\n");
			prompt();
			break;
		}
		message(" ");
		// sub_2D7B5: the weapons the attacker holds in its hands (up to eight)
		_attackWeapons.clear();
		_attackIndex = 0;
		{
			std::vector<int> inv;
			_world.inventory(_world.actors.partyRoster[_member], inv, false);
			for (int i : inv)
				if (_world.objects[i].location() == ObjRecord::READIED && Combat::weaponDamageOf(_world.objects[i].type) >= 0 && _attackWeapons.size() < 8)
					_attackWeapons.push_back(i);
		}
		attackWeapon();
		break;
	case 'G':
		message("Get-");
		if (_world.game == GameId::MartianDreams) { // Martian Dreams chooses with the cursor, so that the psychic reach can be used
			_pending = 'g';
			_cursor = true;
			_cx = _cy = 5;
		} else {
			_pending = 'G';
		}
		break;
	case 'U':
		message("Use-");
		_pending = 'U';
		break;
	case 'M':
		message("Move-");
		_pending = 'M';
		break;
	case 'B': // the Combat command (key 0x42 is event 0x8A of command_loop, 14178): the party fights by its members' own combat worktypes, or follows again
		if (_solo >= 0) {
			message("Not in solo mode!\n");
			prompt();
			break;
		}
		toggleCombat();
		prompt();
		break;
	case 'R':
		if (_world.game == GameId::SavageEmpire) { // sub_3A28B
			seRest();
			break;
		}
		message("Rest");
		{
			std::string why = restCheck();
			if (!why.empty()) {
				message("-" + why + "\n");
				prompt();
				break;
			}
		}
		message("\nHow many hours? ");
		_pending = 'R';
		_number.clear();
		break;
	case 'L':
		message("Look-");
		_pending = 'L';
		_cursor = true;
		_cx = _cy = 5;
		break;
	case 'I':
		_inventory = true;
		_invShown = false;
		_selected = 0;
		_holder = -1;
		_invMouse = false;
		break;
	case 'D':
		message("Drop-");
		if (_world.game == GameId::Ultima6) { // cmd_drop's page: the one in the panel while no member is controlled on his own (byte_404A4 is the party's size), else the member's
			_swapMember = _member;
			if (_invShown && _solo < 0 && !_combatMode)
				_member = std::min(_pageMember, _world.actors.partySize - 1);
		}
		_inventory = true; // the object is chosen in the inventory view (Enter or D takes the selected one)
		_invShown = false;
		_dropPending = true;
		_dropView = 0;
		_tabMap = _tabPanel = false;
		_selected = 0;
		_holder = -1;
		_dropCol = 3;
		_dropRow = 0;
		_packScroll = 0;
		break;
	case 1: // ctrl-A (sub_23C1A): the music on or off (Martian Dreams)
		if (_world.game == GameId::MartianDreams) {
			_mdMusicOn = !_mdMusicOn;
			message(_mdMusicOn ? "Music on\n" : "Music off\n");
			prompt();
		}
		break;
	case 22: // ctrl-V: the version
		if (_world.game != GameId::Ultima6) {
			message(_world.game == GameId::MartianDreams ? "Version 1.4\n" : "Version 1.6\n");
			prompt();
		}
		break;
	case 5:  // ctrl-E and ctrl-Q: "Exit to DOS? " waits for Y or N (the spin-offs' command_loop 241D8, SE 'Exit to DOS?' without the blank)
	case 17:
		if (_world.game != GameId::Ultima6) {
			message(_world.game == GameId::MartianDreams ? "Exit to DOS? " : "Exit to DOS?");
			_confirmOther = 1;
		}
		break;
	case 18: // ctrl-R: "Restore game? " waits for Y or N (command_loop 14358; Martian Dreams 24500)
		message("Restore game? ");
		_confirmOther = 2;
		break;
	case 26: // ctrl-Z: the sound effects on or off; off stops the ones playing (sub_30762)
		if (_world.game != GameId::Ultima6) {
			_mdSoundOn = !_mdSoundOn;
			if (!_mdSoundOn && sound)
				sound(-1, 0);
			message(_mdSoundOn ? "Sound on\n" : "Sound off\n");
			prompt();
		}
		break;
	case 19: // ctrl-S
		if (_world.game == GameId::MartianDreams && _mdNoSave) { // byte_409C5: somebody the story needs is dead (sub_23C1A)
			message(_mdNoSave == 1 ? "You have killed someone whose help you need to win the game!\n" : "One of the important historical figures you were here to rescue is dead!\n");
			prompt();
			break;
		}
		if (_world.game == GameId::MartianDreams && _combatMode) {
			message("Not while in combat mode!\n");
			prompt();
			break;
		}
		message("Save game? ");
		_confirmSave = true;
		break;
	case KEY_ESC: // (Escape passes in all three running originals)
	case ' ':
		message("Pass!\n");
		_world.actors.moves[_world.actors.partyRoster[_member]] = 0; // loc_14395: the leader's moves are set to 0
		if (_world.game == GameId::MartianDreams)
			mdBelt(true); // sub_3F545
		prompt();
		break;
	default:
		break;
	}
}

// sub_24A61, the Wizard Eye: the eye moves a square for each direction key (the eight directions), at most 0x28 times more; Escape, a tile of 0xFC or over under it or the last move
// ends it, the eye goes and the map is the party's again
void Game::eyeKey(int key) {
	int dir = key == KEY_UP || key == '8' ? 0 : key == '9' || key == KEY_PGUP ? 1 : key == KEY_RIGHT || key == '6' ? 2 : key == '3' || key == KEY_PGDN ? 3 : key == KEY_DOWN || key == '2' ? 4 : key == '1' || key == KEY_END ? 5 : key == KEY_LEFT || key == '4' ? 6 : key == '7' || key == KEY_HOME ? 7 : -1;
	bool done = key == KEY_ESC;
	if (dir >= 0) {
		int mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
		_eyeX = (_eyeX + DIR_DX[dir]) & mask;
		_eyeY = (_eyeY + DIR_DY[dir]) & mask;
		_world.moveObject(_eyeObject, _eyeX, _eyeY, z);
		--_eyeLeft;
		done = _eyeLeft < 0 || (_world.map.tile(z, _eyeX, _eyeY) & 0xFF) >= 0xFC;
	}
	if (!done)
		return;
	_world.deleteObject(_eyeObject);
	_eyeObject = -1;
	_eye = false;
	message("\nDone\n");
	prompt();
}

// The mouse (sub_16399 / sub_15D54): a click on the row of ten command icons (eight in the spin-offs) under the map (screen 8,176 to 167,191) is the command of that icon (Attack, Cast, Talk, Look, Get, Drop,
// Move, Use, Rest, Combat); on the map a click is a step towards the cell clicked (or, while a cursor asks for a square, the square: the cursor goes there and is confirmed) and
// a right click gives a question up. Returns the key it stands for, 0 for none. APPROX(43): the other regions of the original are not mapped,
// and the cursor of the mouse is not drawn.
int Game::mouseKey(int mx, int my, bool right) {
	if (_world.game == GameId::Ultima6 && right && !_talk && !_textActive) { // sub_15D54: the right button selects an icon, and runs the selected command on the map or the panel
		if (mx >= 8 && mx <= 167 && my >= 176 && my <= 191) {
			_icon = (mx - 8) >> 4;
			return KEY_NONE;
		}
		const bool onMap = mx >= 8 && mx <= 167 && my >= 8 && my <= 167, onPanel = mx >= 176 && mx <= 311 && my >= 8 && my < 0x68;
		if (_icon >= 0 && (onMap || onPanel) && !_pending && !_cursor && !_inventory) {
			_iconX = mx;
			_iconY = my;
			return KEY_PANEL + 0x400;
		}
	}
	if (mx >= 8 && mx <= 167 && my >= 176 && my <= 191 && !right && !_cursor && !_pending && !_talk && !_inventory && !_textActive) {
		static const char ICONS[10] = {'A', 'C', 'T', 'L', 'G', 'D', 'M', 'U', 'R', 'B'}; // (the last is the fight's, the key B)
		static const char SPINOFF_ICONS[8] = {'A', 'T', 'L', 'G', 'D', 'M', 'U', 'B'}; // Martian Dreams and Savage Empire: eight icons, 20 pixels each, no Cast and no Rest
		if (_world.game != GameId::Ultima6)
			return SPINOFF_ICONS[(mx - 8) / 20];
		_iconClick = true;
		return ICONS[(mx - 8) >> 4];
	}
	const bool live = (!_cursor && !_pending) || targetPending(); // Ultima VI's panel is at work while a command waits for its target
	if (_world.game == GameId::Ultima6 && !right && mx >= 176 && mx <= 311 && live && !_talk && !_inventory && !_invShown && !_textActive && _actorView < 0) {
		// the party panel (sub_1585F for the list, sub_158F7 for the stats page): a click on a name shows that member's stats, the arrows scroll the list, the buttons under the stats go back to
		// the list or to the next and the previous member. (the pictures open the member's page)
		const int size = _world.actors.partySize;
		if (!_panelStats) {
			if (my > 0x18 && mx > 0xB0 && mx <= 0xC0) { // sub_1585F: the picture opens the member's page (event 0x92)
				const int m = ((my - 0x18) >> 4) + _partyTop;
				return m >= 0 && m < size ? KEY_PANEL + 0x200 + m : 0;
			}
			if (my > 0x18 && mx > 0xC0) {
				const int m = ((my - 0x1C) >> 4) + _partyTop;
				return m >= 0 && m < size ? KEY_PANEL + 0x100 + m : 0;
			}
			if (mx <= 0xB0 && my >= 0x18 && my < 0x28)
				return _partyTop > 0 ? KEY_PANEL + 1 : 0;
			if (mx <= 0xB0 && my >= 0x58)
				return _partyTop < size - 5 ? KEY_PANEL + 2 : 0;
		} else if (my >= 0x58) {
			if (mx >= 0xC0 && mx < 0xD0)
				return KEY_PANEL;
			if (mx >= 0xD0 && mx < 0xE0)
				return KEY_PANEL + 0x200 + _panelMember; // sub_158F7: event 0x92
			if (mx >= 0xE0 && mx < 0xF0)
				return KEY_PANEL + 3;
			if (mx >= 0xB0 && mx < 0xC0)
				return KEY_PANEL + 4;
		}
	}
	if (_world.game == GameId::Ultima6 && !right && _inventory && _dropPending && _dropView && mx >= 176 && mx <= 311 && my >= 8 && my < 0x68 && !_textActive) {
		if (_dropView == 1 && my >= 0x58) { // sub_158F7: previous, list, the member's page, next
			if (mx < 0xC0)
				return mx >= 0xB0 ? KEY_PANEL + 0x354 : 0;
			return mx < 0xD0 ? KEY_PANEL + 0x351 : mx < 0xE0 ? KEY_PANEL + 0x359 : mx < 0xF0 ? KEY_PANEL + 0x353 : 0;
		}
		return 0;
	}
	if (_world.game == GameId::Ultima6 && !right && (_inventory || _invShown) && mx >= 176 && mx <= 311 && my >= 8 && my < 0x68 && live && !_talk && !_textActive && _stealing < 0) {
		// Ultima VI's page of a member (panel_click_command): the buttons of the bottom row, the arrows of a long pack, the corner picture of an open container, the pack and the doll
		const int shownMember = _inventory ? _member : std::min(_pageMember, _world.actors.partySize - 1);
		if (my >= 0x58) {
			if (mx < 0xC0)
				return shownMember > 0 ? KEY_PANEL + 0x354 : 0;
			if (mx < 0xD0)
				return KEY_PANEL + 0x351;
			if (mx < 0xE0)
				return KEY_PANEL + 0x352;
			if (mx < 0xF0)
				return shownMember < _world.actors.partySize - 1 ? KEY_PANEL + 0x353 : 0;
			return mx < 0x100 && shownMember > 0 ? KEY_PANEL + 0x355 : 0;
		}
		if (mx >= 0xF0 && mx < 0xF8 && my >= 0x20 && my < 0x28)
			return KEY_PANEL + 0x356;
		if (mx >= 0xF0 && mx < 0xF8 && my >= 0x48 && my < 0x50)
			return KEY_PANEL + 0x357;
		if (mx >= 0x110 && mx < 0x120 && my >= 0x10 && my < 0x20)
			return targetPending() && _holder < 0 ? '1' + shownMember : KEY_PANEL + 0x350; // (the member's picture stands for his square)
		if (mx >= 0xF8 && my >= 0x20 && my < 0x50)
			return KEY_PANEL + 0x300 + ((mx - 0xF8) >> 4) + ((my - 0x20) >> 4) * 4;
		for (int k = 0; k < Equipment::SLOTS; ++k)
			if (mx >= Equipment::SLOT_X[k] && mx < Equipment::SLOT_X[k] + 16 && my >= Equipment::SLOT_Y[k] && my < Equipment::SLOT_Y[k] + 16)
				return KEY_PANEL + 0x340 + k;
		return 0;
	}
	if (_world.game != GameId::Ultima6 && !right && _invShown && !_inventory && mx >= 184 && mx <= 311 && my >= 2 && my <= 119 && !_cursor && !_pending && !_talk && !_textActive && _actorView < 0 && _stealing < 0) {
		_invShown = false; // (a click on the page that Drop left there takes it over as the inventory page)
		_inventory = true;
		_holder = -1;
		_selected = 0;
		inventoryItems(_world, _member, _items, _holder);
	}
	if (_world.game != GameId::Ultima6 && !right && _inventory && mx >= 184 && mx <= 311 && my >= 2 && my <= 119 && !_cursor && !_pending && !_talk && !_textActive && _actorView < 0 && _stealing < 0) {
		// the inventory page of Martian Dreams and Savage Empire (sub_33B2C, sub_31CE2, sub_31D93): a thing of the pack (the 16 places from (248, 32)) or of the doll's places is used as with Enter,
		// the picture at (272, 16) of an open container leads out of it, and under it (y 102-117) the buttons: the previous member, the list, the stats, the next member and the command
		const int size = _world.actors.partySize;
		if (my >= 0x66) {
			if (mx >= 0xB8 && mx < 0xC8 && _member > 0)
				return KEY_PANEL + 0x354;
			if (mx >= 0xC8 && mx < 0xD8)
				return KEY_PANEL + 0x351;
			if (mx >= 0xD8 && mx < 0xE8)
				return KEY_PANEL + 0x352;
			if (mx >= 0xE8 && mx < 0xF8 && _member < size - 1)
				return KEY_PANEL + 0x353;
			if (mx >= 0xF8 && mx < 0x108 && _member > 0)
				return KEY_PANEL + 0x355;
			return 0;
		}
		if (mx >= 0xF8 && my >= 0x20 && my < 0x60)
			return KEY_PANEL + 0x300 + ((mx - 0xF8) >> 4) + ((my - 0x20) >> 4) * 4;
		if (mx >= 0x110 && mx < 0x120 && my >= 0x10 && my < 0x20)
			return KEY_PANEL + 0x350;
		int place = -1; // sub_31D93
		if (mx >= 0xD0 && mx < 0xE0 && my >= 0x10 && my < 0x20)
			place = 0;
		else if (mx >= 0xB8 && mx < 0xC8 && my >= 0x18 && my < 0x48)
			place = 1 + ((my - 0x18) >> 4);
		else if (mx >= 0xE8 && mx < 0xF8 && my >= 0x18 && my < 0x48)
			place = 4 + ((my - 0x18) >> 4);
		else if (mx >= 0xD0 && mx < 0xE0 && my >= 0x40 && my < 0x60)
			place = 7;
		return place >= 0 ? KEY_PANEL + 0x340 + place : 0;
	}
	if (_world.game != GameId::Ultima6 && !right && mx >= 184 && mx <= 311 && my >= 2 && my <= 119 && !_cursor && !_pending && !_talk && !_inventory && !_textActive && _actorView < 0 && !_dreamShow && !_mapShow) {
		// Martian Dreams (`sub_33A22`: a click at y 8 or more on the member there, x over 0xD0 shows the stats page, x 0xC1-0xD0 the inventory); Savage Empire is taken to be the same with its
		// rows of 16 pixels. Under the stats the buttons (y 0x66-0x75, tiles at x 0xB8, 0xC8, 0xD8, 0xE8) are the previous member, the list, the inventory and the next member.
		// APPROX(43): the clicks of Savage Empire and of the buttons are guessed from the pictures
		const int size = _world.actors.partySize;
		if (!_panelStats) {
			const int rowHeight = _world.game == GameId::MartianDreams ? 24 : 16;
			const int m = (_world.game == GameId::MartianDreams ? (my - 8) : (my - 12)) / rowHeight + _partyTop; // (Savage Empire: the rows end at y 27, 43, 59 ... in the running original)
			const bool se = _world.game == GameId::SavageEmpire; // (the running original of Savage Empire: the inventory from x 185 to 200, the stats from 201; Martian Dreams from 193 to 208 and from 209)
			const int low = se ? 0xB8 : 0xC0, high = se ? 0xC8 : 0xD0;
			if (my < 8 || m < 0 || m >= size || mx <= low)
				return 0;
			return mx > high ? KEY_PANEL + 0x100 + m : KEY_PANEL + 0x200 + m;
		}
		if (my >= 0x66 && my < 0x76) {
			if (mx >= 0xB8 && mx < 0xC8)
				return KEY_PANEL + 4;
			if (mx >= 0xC8 && mx < 0xD8)
				return KEY_PANEL;
			if (mx >= 0xD8 && mx < 0xE8)
				return KEY_PANEL + 0x200 + _panelMember;
			if (mx >= 0xE8 && mx < 0xF8)
				return KEY_PANEL + 3;
		}
		return 0;
	}
	if (mx >= 8 && mx <= 167 && my >= 8 && my <= 167) {
		int cx = mx / 16, cy = my / 16;
		if (_cursor) {
			if (right)
				return KEY_ESC;
			_cx = std::max(1, std::min(9, cx));
			_cy = std::max(1, std::min(9, cy));
			_cursorHidden = false;
			return KEY_ENTER;
		}
		if (right)
			return _pending || _talk ? KEY_ESC : 0;
		if (_world.game == GameId::Ultima6 && _inventory && _dropPending)
			return KEY_PANEL + 0x358; // the map clicked while "Drop-" chooses: "nothing"
		if ((_world.game != GameId::Ultima6 ? _pending == 'G' || _pending == 'U' || _pending == 'M' || _pending == 'T' : _pending == 'G' || _pending == 'U' || _pending == 'M') && !_talk && !_inventory && !_textActive) {
			// Get, Use, Move and Talk waiting for a direction: a click chooses its square (Enter at the clicked square)
			_mouseMove = true;
			_clickTx = x + cx - 5;
			_clickTy = y + cy - 5;
			return KEY_ENTER;
		}
		const bool directionAsked = _world.game != GameId::Ultima6 && (_pending == 'm' || _pending == 'W' || _pending == 'v'); // (the second half of Move, the wish of the Wind and digging ask for a direction: a click gives it as in walking)
		if ((_pending && !directionAsked) || _talk || _inventory || _textActive)
			return 0;
		// sub_33E5C / sub_323E2: the click is taken as pixels from the middle of the map window (88, 88), turned as the world is in Martian Dreams. A click within 24 pixels (the 3 x 3 squares
		// around the party) is the direction of the square it is on, the middle one (16 pixels) being none; farther away a click is a diagonal when neither distance is twice the other (integer division),
		// else the nearer axis. The step that follows slides along a wall towards the clicked square (party_move, 255B3-2570A).
		int ox = 88, oy = 88; // (cmd_move sets byte_41666/41667 to the pixel of the thing being moved: the direction of its "Where?" is measured from there)
		if (_pending == 'm' && _useItem >= 0 && _useItem < (int)_world.objects.size()) {
			ox = 88 + 16 * ((int)_world.objects[_useItem].x - x);
			oy = 88 + 16 * ((int)_world.objects[_useItem].y - y);
		}
		int dxp = mx - ox, dyp = my - oy;
		if (_world.game == GameId::MartianDreams && _mdTurn && !(_mdTurn & 1)) {
			static const int COS[8] = {1, 1, 0, -1, -1, -1, 0, 1}, SIN[8] = {0, 1, 1, 1, 0, -1, -1, -1};
			int c = COS[_mdTurn & 7], sn = SIN[_mdTurn & 7], nx = dxp * c - dyp * sn, ny = dxp * sn + dyp * c;
			dxp = nx;
			dyp = ny;
		}
		int dir = -1;
		if (dxp >= -24 && dxp < 24 && dyp >= -24 && dyp < 24) {
			const int col = dxp < -8 ? 0 : dxp < 8 ? 1 : 2, row = dyp < -8 ? 0 : dyp < 8 ? 1 : 2;
			static const int NEAR[3][3] = {{7, 0, 1}, {6, -1, 2}, {5, 4, 3}};
			dir = NEAR[row][col];
		} else {
			const int ax = std::abs(dxp), ay = std::abs(dyp);
			if (ax > ay) {
				if (ay == 0 || ax / ay >= 2)
					dir = dxp >= 0 ? 2 : 6;
			} else if (ax == 0 || ay / ax >= 2) {
				dir = dyp >= 0 ? 4 : 0;
			}
			if (dir < 0)
				dir = dxp < 0 ? (dyp < 0 ? 7 : 5) : (dyp < 0 ? 1 : 3);
		}
		if (dir < 0)
			return 0;
		_mouseMove = true;
		_clickTx = x + cx - 5;
		_clickTy = y + cy - 5;
		static const int KEYS[8] = {KEY_UP, KEY_PGUP, KEY_RIGHT, KEY_PGDN, KEY_DOWN, KEY_END, KEY_LEFT, KEY_HOME};
		return KEYS[dir];
	}
	return 0;
}

bool Game::handleKey(int key) {
	struct ClearMouse {
		bool &flag;
		~ClearMouse() { flag = false; }
	} clearMouse{_mouseMove};
	if (textWaiting()) { // read_command_key in scroll_put_char: nothing but Space, Enter, Escape and the buttons goes on
		if (key == ' ' || key == KEY_ENTER || key == KEY_ESC || key >= KEY_PANEL) {
			scroll.resume();
			_convWin.resume();
		}
		return true;
	}
	scroll.inputTaken();
	_convWin.inputTaken();
	if (key == KEY_NONE && _pending) // a click on nothing leaves a command waiting
		return true;
	if (_iconClick) { // the command of an icon clicked
		_iconClick = false;
		const bool page = _invShown;
		const bool more = handleKey(key);
		startedByMouse(page);
		return more;
	}
	if (key >= KEY_ALT && key <= KEY_ALT + 'Z') { // sub_16399: Alt and the letter of a command selects its icon (not ported for the spin-offs)
		static const char LETTERS[] = "ACTLGDMURB";
		const char *p = key > KEY_ALT ? std::strchr(LETTERS, key - KEY_ALT) : nullptr;
		if (p && _world.game == GameId::Ultima6 && !_talk && !_textActive)
			_icon = (int)(p - LETTERS);
		return true;
	}
	if (key == KEY_PANEL + 0x400) // a right click on the map or the panel with a command selected
		return runIcon(_iconX, _iconY);
	if (key >= KEY_PANEL + 0x300 && key < KEY_PANEL + 0x400) { // a click on the inventory page of a member
		struct ShownPage { // Ultima VI's page stays up while the game goes on: what is done on it is done by its member
			int &member, &page;
			const int acting;
			const bool on;
			ShownPage(int &m, int &p, bool o) : member(m), page(p), acting(m), on(o) {
				if (on)
					member = page;
			}
			~ShownPage() {
				if (on) {
					page = member;
					member = acting;
				}
			}
		} shownPage(_member, _pageMember, _world.game == GameId::Ultima6 && !_inventory);
		const int size = _world.actors.partySize, code = key - KEY_PANEL - 0x300;
		const int actor = _world.actors.partyRoster[std::min(_member, size - 1)];
		inventoryItems(_world, _member, _items, _holder);
		Equipment::Slots slots = Equipment::of(_world, actor);
		int equipped = 0;
		for (int o : slots.object)
			equipped += o >= 0;
		int item = -1;
		if (code == 0x59) { // the stats' inventory button while "Drop-" chooses: back to the page
			_dropView = 0;
			_panelStats = false;
			return true;
		}
		if (code == 0x58) {
			_dropPending = false;
			_inventory = false;
			message("nothing\n");
			prompt();
			return true;
		}
		if (code < 16) { // the pack: what is not readied, from the place the page was scrolled to
			std::vector<int> pack;
			for (size_t i = equipped; i < _items.size(); ++i)
				if (_world.objects[_items[i]].location() != ObjRecord::READIED)
					pack.push_back(_items[i]);
			if (_packScroll + code < (int)pack.size())
				item = pack[_packScroll + code];
		} else if (code >= 0x40 && code < 0x48) {
			item = slots.object[code - 0x40];
		} else if (code == 0x50 && _holder >= 0 && _world.game == GameId::Ultima6 && !_inventory) { // out of the container, to the one it lies in or to the person
			const World::Obj &o = _world.objects[_holder];
			_holder = o.location() == ObjRecord::IN_CONTAINER ? o.parent : -1;
			_packScroll = 0;
			return true;
		} else if (code == 0x50 && _holder >= 0) {
			return handleKeyInner(KEY_ESC);
		} else if (code == 0x51 || code == 0x52 || (code == 0x50 && _world.game == GameId::Ultima6 && !_inventory)) { // the list (also by the member's own picture), the stats of the member
			if (_dropPending && _world.game == GameId::Ultima6) { // the view changes and the choice goes on
				_dropView = code == 0x52 ? 1 : 2;
				_panelStats = code == 0x52;
				_panelMember = _member;
				return true;
			}
			_inventory = false;
			_invShown = false;
			_holder = -1;
			_dropPending = false;
			_panelStats = code == 0x52;
			_panelMember = _member;
			if (_world.game != GameId::Ultima6)
				prompt();
			return true;
		} else if (code == 0x53 || code == 0x54) { // the next or the previous member's page
			_member = std::max(0, std::min(size - 1, _member + (code == 0x53 ? 1 : -1)));
			if (_dropPending)
				_panelMember = _member;
			_selected = 0;
			_holder = -1;
			_packScroll = 0;
			return true;
		} else if (code == 0x56 || code == 0x57) { // events 0x95 and 0x96: the pack a row up or down
			const int packCount = (int)_items.size() - equipped;
			if (code == 0x56)
				_packScroll = std::max(0, _packScroll - 4);
			else if (packCount - _packScroll > 12)
				_packScroll += 4;
			return true;
		} else if (code == 0x55 && _world.game == GameId::Ultima6) { // panel_click_command: the next combat mode (2-8), which in a fight a member who is not the one in control takes up at once
			uint8_t &mode = _world.actors.unknown12f1[actor];
			if (++mode >= 9)
				mode = 2;
			const int k = _world.actorObject(actor);
			if (_combatMode && actor != actingActor() && !(k >= 0 && (_world.objects[k].status & 0x04)))
				_world.actors.worktype[actor] = mode;
			return true;
		} else if (code == 0x55) { // sub_33B2C: the command goes on to the next of 2 (CMND), 4, 7 and 8, as the button shows
			uint8_t &mode = _world.actors.unknown13f1[actor];
			const int k = _world.actorObject(actor);
			if (!(k >= 0 && (_world.objects[k].status & 0x80))) {
				++mode;
				if (mode > 8)
					mode = 2;
				else if (mode == 3)
					mode = 4;
				else if (mode == 5)
					mode = 7;
			}
			return true;
		}
		if (targetPending() && (code < 16 || (code >= 0x40 && code < 0x48))) {
			aimAt(item);
			return true;
		}
		if (item < 0 && _dropPending && _world.game == GameId::Ultima6 && (code < 16 || (code >= 0x40 && code < 0x48)))
			return handleKey(KEY_PANEL + 0x358);
		if (item < 0)
			return true;
		for (size_t i = 0; i < _items.size(); ++i)
			if (_items[i] == item)
				_selected = (int)i;
		if (_dropPending && _world.game == GameId::Ultima6) {
			_inventory = false;
			dropStart(item);
			return true;
		}
		if (_dropPending || _moveTarget)
			return handleKeyInner(KEY_ENTER); // the thing is the one chosen for Drop or Move
		if (_world.game == GameId::Ultima6 && _world.objects[item].location() != ObjRecord::READIED && isPackContainer(_world, item)) {
			openPackContainer(item); // event 0xA0: the container opens (with its lock and its trap)
			return true;
		}
		if (_world.game != GameId::Ultima6 && code < 16 && !_dropPending) { // sub_33B2C / sub_16FB1: a click on a thing of the pack that is_search_type knows (MD: the 15 types of ds:0D60, SE: the 9 of ds:1122) opens it (event 0xA0)
			static const uint16_t MD_HOLDERS[15] = {0x50, 0x51, 0x52, 0x53, 0x55, 0x56, 0x57, 0x59, 0x130, 0x8B, 0x155, 0x101, 0x68, 0x11C, 0x11D};
			static const uint16_t SE_HOLDERS[9] = {0x3B, 0x3C, 0x102, 0xB5, 0xBC, 0xB7, 0xB6, 0xB8, 0x61};
			const World::Obj &o = _world.objects[item];
			bool holder = false;
			if (_world.game == GameId::MartianDreams)
				for (uint16_t h : MD_HOLDERS)
					holder |= o.type == h;
			else
				for (uint16_t h : SE_HOLDERS)
					holder |= o.type == h;
			if (holder) {
				if (_world.game == GameId::MartianDreams && o.frame == 2 && o.type != 0x155) { // sub_34C4C case 0xA0: "Locked!" and the sound 5
					mdSfx(5);
					message("Locked!\n");
				} else {
					_holder = item;
					_selected = 0;
					_packScroll = 0;
				}
				return true;
			}
		}
		// event 0xA7 (a thing of the pack) readies it, 0xA8 (a thing of the doll) puts it away; "Can't be readied!" says what the originals do with a pocketwatch
		_panelEvent = _world.game == GameId::SavageEmpire; // (Savage Empire's panel events end with the prompt of Ultima VI's command loop, "Tesla:" and '>' on the next line)
		if (_world.objects[item].location() == ObjRecord::READIED)
			unreadyObject(item);
		else
			readyObject(item);
		_panelEvent = false;
		inventoryItems(_world, _member, _items, _holder);
		_selected = std::max(0, std::min(_selected, (int)_items.size() - 1));
		return true;
	}
	if (key >= KEY_PANEL && key < KEY_PANEL + 0x300) { // a click on the party panel: it only changes what the panel shows
		const int size = _world.actors.partySize, code = key - KEY_PANEL;
		if (code >= 0x200 && _world.game == GameId::Ultima6) { // event 0x92: the member's page, beside the game
			_pageMember = std::min(code - 0x200, size - 1);
			_invShown = true;
			_panelStats = false;
			_holder = -1;
			_packScroll = 0;
		} else if (code >= 0x200) { // the inventory of that member
			_member = std::min(code - 0x200, size - 1);
			_internalKey = true;
			const bool done = handleKey('I');
			_internalKey = false;
			_invMouse = true;
			return done;
		} else if (code >= 0x100) {
			_panelStats = true;
			_panelMember = code - 0x100;
		} else if (code == 0) {
			_panelStats = false;
		} else if (code == 1) {
			--_partyTop;
		} else if (code == 2) {
			++_partyTop;
		} else if (code == 3 && _panelMember < size - 1) {
			++_panelMember;
		} else if (code == 4 && _panelMember > 0) {
			--_panelMember;
		}
		return true;
	}
	if (_world.game == GameId::Ultima6 && !_talk && !_textActive && !_confirmSave && !_confirmOther && !_dead && !_instrument && tabKey(key))
		return true;
	if (_world.game == GameId::Ultima6 && !_talk && !_textActive && !_confirmSave && !_confirmOther && !_dead && panelKey(key))
		return true;
	if (_ending == 1 && key != KEY_NONE) {
		_ending = 2;
		return false;
	}
	bool more = handleKeyInner(key);
	if (_ending == 2)
		return false;
	if (_world.game == GameId::SavageEmpire && z != _seZ)
		seChooseSong(); // a change of level: climb_between_levels and the places call music_choose
	// after every completed command the actors take their turns (command_loop 145FD)
	if (more && !_pending && !_instrument && !_talk && !_confirmSave && !_confirmOther && !_inventory && !_dead && !_eye) {
		// the spin-offs' command_loop runs the turns and prints the prompt after them ("Begin combat!", the blank line, what the actors say, the blank line, "Tesla>")
		const bool unprompt = _promptLast && _world.game != GameId::Ultima6 && !log.empty();
		if (unprompt) {
			scroll = _beforePrompt;
			log.pop_back();
			_promptLast = false;
		}
		runTurns();
		if (unprompt && !_talk && !_pending && !_instrument && !_confirmSave && !_confirmOther && !_inventory && !_dead && !_eye)
			prompt();
	}
	return more;
}

bool Game::handleKeyInner(int key) {
	if (key == KEY_QUIT)
		return false;
	if (_dead)
		return false; // any key after the Avatar's death ends the game
	if (_gem && key != KEY_NONE) {
		_gem = false;
		if (_gemSpell)
			message("\nDone\n");
		_gemSpell = false;
		prompt();
		return true;
	}
	if (_eye && key != KEY_NONE) {
		eyeKey(key);
		return true;
	}
	if (_instrument && key != KEY_NONE) {
		// play_instrument 329F5: a digit key plays the note of ds:1CEE[digit] in the instrument's effect; any other key ends it
		static const uint16_t NOTES[10] = {0x1EAB, 0x0C2C, 0x0DA9, 0x0F56, 0x103F, 0x123C, 0x1478, 0x16FA, 0x1857, 0x1B53};
		if (key >= '0' && key <= '9') {
			sfx(_instrument, NOTES[key - '0']);
		} else {
			_instrument = 0;
			prompt();
		}
		return true;
	}
	if (_actorView >= 0 && key != KEY_NONE) { // sub_2F969 waits for a key
		_actorView = -1;
		prompt();
		return true;
	}
	if (_lookWho >= 0 && key != KEY_NONE) {
		_lookWho = -1;
		prompt();
		return true;
	}
	if (_dreamShow && key != KEY_NONE) {
		_dreamShow = false;
		prompt();
		return true;
	}
	if (_peek && key != KEY_NONE) {
		_peek = false;
		message("\nDone\n");
		prompt();
		return true;
	}
	if (_keyHook && key != KEY_NONE) {
		if (_keyHook(key)) {
			_keyHook = nullptr;
			mdFinish();
			if (_keyAfter) { // what goes on once the question is over (a midgame's end)
				std::function<void()> f = _keyAfter;
				_keyAfter = nullptr;
				f();
			}
		}
		return true;
	}
	if (_textActive) {
		textKey(key);
		return true;
	}
	if (key >= '0' && key <= '8' && !_talk && !_pending && !_confirmSave && !_moveTarget && (key == '0' || key - '1' < _world.actors.partySize)) {
		if (_world.game == GameId::MartianDreams && _mdDreaming) { // sub_23C1A: the digit keys that choose a member
			message("Not while dreaming!\n");
			prompt();
			return true;
		}
		if (_inventory && _dropPending && _world.game == GameId::Ultima6)
			return inventoryKey(key); // (a digit is no member's number here: "what?")
		if (_inventory) {
			if (key != '0') {
				_member = key - '1';
				_selected = 0;
				_holder = -1;
			}
		} else {
			soloKey(key);
		}
		return true;
	}
	if (_inventory && !_talk)
		return inventoryKey(key);
	if (_talk) {
		if (_convLeaving) { // the key that ends Savage Empire's conversation screen (sub_21998 loc_21F0E: "\n\nPress any key..." and cursor_prompt)
			_convLeaving = false;
			_talk.reset();
			if (_world.game == GameId::SavageEmpire)
				dissolve(); // (sub_21998: the map comes back over the conversation)
			message("\n");
			talkEnded();
			prompt();
			return true;
		}
		if (!_talk->key(key)) {
			if (_world.game != GameId::Ultima6) {
				_convWin.print("\n\nPress any key...");
				_convLeaving = true;
				return true;
			}
			_talk.reset();
			message("\n");
			talkEnded();
			prompt();
		}
		return true;
	}
	if (_confirmOther) { // "Exit to DOS? " / "Restore game? ": only Y and N are taken (command_loop 241EA / 24530), echoed as "%c\n"
		const int k = key >= 'a' && key <= 'z' ? key - 32 : key;
		if (k != 'Y' && k != 'N')
			return true;
		const int what = _confirmOther;
		_confirmOther = 0;
		message(std::string(1, (char)k) + "\n");
		if (k == 'Y' && what == 1)
			return false; // out of the game
		if (k == 'Y') {
			_restore = true; // (sub_149D7 loads the saved game again: the prompt is the loaded game's)
			return true;
		}
		prompt();
		return true;
	}
	if (_confirmSave) {
		// the running originals of all three games echo the letter in capitals and say nothing else (neither "Yes" nor "Game saved."); any other key is left waiting
		if (key != 'y' && key != 'Y' && key != 'n' && key != 'N')
			return true;
		_confirmSave = false;
		if (key == 'y' || key == 'Y') {
			message("Y\n");
			if (!save())
				message("Cannot save!\n"); // (the originals do not say anything: the writing cannot fail there)
			if (_world.game == GameId::MartianDreams)
				scroll.clear(); // (Martian Dreams' message window is empty after the saving: only the prompt is there)
		} else {
			message("N\n");
		}
		prompt();
		return true;
	}
	if (_pending == 'C') {
		castKey(key);
		return true;
	}
	if (_pending == 'L' || _pending == 'Z' || _pending == 'g' || _pending == 't' || _pending == 'Y' || _pending == 'c' || _pending == 'a' || _pending == 'o' || _pending == 'd' || _pending == 'q') {
		// the cursor: arrows move it, Enter looks at the cell, Escape gives up
		if (_world.game == GameId::MartianDreams && _pending == 'g' && (key == KEY_UP || key == KEY_DOWN || key == KEY_LEFT || key == KEY_RIGHT)) {
			// Get of the running original takes an arrow as the direction at once (the square next to the member; Enter is his own square): only the mouse chooses a farther square (the psychic reach)
			_cx = 5 + (key == KEY_RIGHT) - (key == KEY_LEFT);
			_cy = 5 + (key == KEY_DOWN) - (key == KEY_UP);
			key = KEY_ENTER;
		}
		// the keys of the running originals' cursor (sub_17811 of Savage Empire; Martian Dreams answers the same): the command's own key (Look: L) is Enter, a digit is the party member of that number,
		// Escape and the space bar take the cross away and the command goes on waiting (then every other key, Enter and the arrows included, gives up with "what?"), and so does any other key
		const bool seCursor = (_world.game != GameId::Ultima6 ? (_pending == 'L' || _pending == 'g' || _pending == 't' || _pending == 'a') : (_pending == 'L' || _pending == 't' || _pending == 'a' || _pending == 'd' || _pending == 'q')) && key != KEY_MOUSE_LEFT; // (Ultima VI's Look, Talk, Attack, Drop's "Location:" and Move's "To " answer the same)
		if (seCursor) {
			const int own = _pending == 'L' ? 'l' : _pending == 'g' ? 'g' : _pending == 't' ? 't' : _pending == 'd' || _pending == 'q' ? -1000 : 'a'; // (in Ultima VI 'a' is the Attack's own key; "Location:" has none)
			if (_cursorHidden && (_world.game == GameId::Ultima6 || (key != KEY_ESC && key != KEY_SPACE)))
				key = KEY_ESC + 1000; // (gives up below; Ultima VI's second Escape too, compared with the running original)
			else if (!_cursorHidden && (key == own || key == own - 32))
				key = KEY_ENTER;
			else if (!_cursorHidden && key >= '1' && key <= '9') {
				if (key - '1' < _world.actors.partySize) {
					const int ob = _world.actorObject(_world.actors.partyRoster[key - '1']);
					if (ob >= 0) {
						const int size = z == 0 ? MapData::SURFACE_SIZE : MapData::DUNGEON_SIZE;
						auto wrapDelta = [size](int d) { d = ((d % size) + size) % size; return d > size / 2 ? d - size : d; };
						_cx = std::max(0, std::min(10, 5 + wrapDelta(_world.objects[ob].x - x)));
						_cy = std::max(0, std::min(10, 5 + wrapDelta(_world.objects[ob].y - y)));
						key = KEY_ENTER;
					}
				}
				if (key != KEY_ENTER)
					key = KEY_ESC + 1000;
			} else if (!_cursorHidden && key != KEY_UP && key != KEY_DOWN && key != KEY_LEFT && key != KEY_RIGHT && key != KEY_ENTER && key != KEY_ESC && key != KEY_SPACE
					   && key != KEY_PGUP && key != KEY_PGDN && key != KEY_HOME && key != KEY_END)
				key = KEY_ESC + 1000;
			else if (!_cursorHidden && (key == KEY_ESC || key == KEY_SPACE)) {
				_cursorHidden = true;
				return true;
			}
		}
		if (key == KEY_ESC + 1000) {
			const bool location = _world.game == GameId::Ultima6 && _pending == 'd'; // cmd_drop: no square is "Not possible" (word_48EFF = -1)
			const bool to = _world.game == GameId::Ultima6 && _pending == 'q';
			if (to)
				_dropItem = -1;
			_pending = 0;
			_cursor = false;
			_cursorHidden = false;
			message(location ? "\n\nNot possible\n" : to ? "nobody.\n" : "what?\n");
			prompt();
			return true;
		}
		switch (key) {
		case KEY_UP:
		case KEY_DOWN:
		case KEY_LEFT:
		case KEY_RIGHT: {
			const int nx = _cx + (key == KEY_RIGHT) - (key == KEY_LEFT), ny = _cy + (key == KEY_DOWN) - (key == KEY_UP);
			if (_world.game != GameId::Ultima6) {
				_cx = std::max(1, std::min(9, nx));
				_cy = std::max(1, std::min(9, ny));
			} else if (nx >= 0 && nx <= 10 && ny >= 0 && ny <= 10 && Combat::distance(std::abs(nx - 5), std::abs(ny - 5)) <= 7) { // (loc_16ACA: to seven squares' distance, the frame hiding the outer ones)
				_cx = nx;
				_cy = ny;
			}
			break;
		}
		case KEY_SPACE:
			[[fallthrough]];
		case KEY_ENTER: {
			int mask = z == 0 ? MapData::SURFACE_SIZE - 1 : MapData::DUNGEON_SIZE - 1;
			bool mdPick = _pending == 'Z', sePick = _pending == 'Y', mdGetPick = _pending == 'g', mdTalkPick = _pending == 't';
			bool casting = _pending == 'c', attacking = _pending == 'a', orb = _pending == 'o', dropping = _pending == 'd', moving = _pending == 'q';
			_pending = 0;
			_cursor = false;
			if (sePick) {
				seChosen((x + _cx - 5) & mask, (y + _cy - 5) & mask);
			} else if (mdPick) {
				mdChosen((x + _cx - 5) & mask, (y + _cy - 5) & mask);
			} else if (mdTalkPick) {
				if (_world.game == GameId::Ultima6)
					talkAt((x + _cx - 5) & mask, (y + _cy - 5) & mask);
				else if (_world.game == GameId::SavageEmpire)
					seTalk((x + _cx - 5) & mask, (y + _cy - 5) & mask);
				else
					mdTalk((x + _cx - 5) & mask, (y + _cy - 5) & mask);
			} else if (mdGetPick) {
				mdGet((x + _cx - 5) & mask, (y + _cy - 5) & mask);
			} else if (orb) {
				orbAt((x + _cx - 5) & mask, (y + _cy - 5) & mask);
				prompt();
			} else if (moving && _world.game == GameId::Ultima6) { // the member on the square takes it
				int who = -1;
				std::vector<int> here;
				_world.objectsAt((x + _cx - 5) & mask, (y + _cy - 5) & mask, z, here);
				for (int m = 0; m < _world.actors.partySize; ++m)
					for (int i : here)
						if (i == _world.actorObject(_world.actors.partyRoster[m]))
							who = m;
				moveGive(who);
			} else if (moving) {
				seMoveItemTo((x + _cx - 5) & mask, (y + _cy - 5) & mask);
			} else if (dropping)
				dropAt((x + _cx - 5) & mask, (y + _cy - 5) & mask);
			else if (attacking)
				attackAt((x + _cx - 5) & mask, (y + _cy - 5) & mask);
			else if (casting)
				castAt((x + _cx - 5) & mask, (y + _cy - 5) & mask);
			else
				look((x + _cx - 5) & mask, (y + _cy - 5) & mask);
			break;
		}
		case KEY_ESC:
			if (_world.game != GameId::Ultima6 ? (_pending == 'L' || _pending == 'g' || _pending == 't' || _pending == 'a') : (_pending == 'L' || _pending == 't' || _pending == 'a' || _pending == 'd'))
				break; // (taken above: the cross goes away and the command stays)
			if (_pending == 'Y') { // Savage Empire's Use: no object chosen
				_pending = 0;
				_cursor = false;
				std::function<void(int, int, int)> then = _seThen;
				_seThen = nullptr;
				if (then)
					then(-2, -1, -1);
				seEnd();
				break;
			}
			if (_pending == 'Z') { // Martian Dreams' Use: no partner chosen
				_pending = 0;
				_cursor = false;
				message(_mdStage == 3 ? "nowhere.\n" : "nothing!\n");
				if (_mdStage == 3)
					mdFinish();
				else
					mdContinue(_mdStage, -2);
				break;
			}
			if (_pending == 'q') { // sub_302B8: nobody chosen
				_dropItem = -1;
				_pending = 0;
				_cursor = false;
				message("nobody.\n");
				prompt();
				break;
			}
			if (_pending == 'd') { // cmd_drop: no place chosen is "Not possible"
				_dropItem = -1;
				_pending = 0;
				_cursor = false;
				message("\nNot possible\n");
				prompt();
				break;
			}
			_pending = 0;
			_cursor = false;
			message("what?\n");
			prompt();
			break;
		default:
			break;
		}
		return true;
	}
	if (_pending == 'R') {
		restKey(key);
		return true;
	}
	if (_pending) {
		int tx, ty;
		int cmd = _pending;
		// Savage Empire's Get, Use, Move, Talk, Look and Attack wait for a direction (Enter is the leader's own square): Escape and the space bar do nothing (every key tried in the running original)
		if (_world.game == GameId::SavageEmpire && (key == KEY_ESC || key == KEY_SPACE) && (cmd == 'G' || cmd == 'U' || cmd == 'M' || cmd == 'T' || cmd == 'A'))
			return true;
		if (_world.game == GameId::Ultima6 && (cmd == 'G' || cmd == 'U' || cmd == 'M') && key != KEY_MOUSE_LEFT && !_mouseMove)
			return directionKey(cmd, key);
		_pending = 0;
		const int sx = _mouseMove && key == KEY_ENTER ? _clickTx : x, sy = _mouseMove && key == KEY_ENTER ? _clickTy : y; // (the square clicked, else the member's own)
		if (_world.game == GameId::Ultima6 && _mouseMove && key == KEY_ENTER && (cmd == 'G' || cmd == 'M')) { // the square clicked is the target
			if (cmd == 'G')
				getAt(sx, sy);
			else
				moveSelect(sx, sy);
		} else if ((_world.game == GameId::SavageEmpire && key == KEY_ENTER && (cmd == 'G' || cmd == 'M' || cmd == 'T')) || (_world.game == GameId::MartianDreams && key == KEY_ENTER && cmd == 'M')) {
			if (cmd == 'G')
				getAt(sx, sy);
			else if (cmd == 'M')
				moveSelect(sx, sy);
			else { // the leader's own square: the name, then "Talking to yourself?" (the original of Savage Empire)
				message(mdMemberName(actingActor()) + "\n\nTalking to yourself?\n");
				prompt();
			}
		} else if ((key == KEY_ENTER || key == KEY_SPACE) && cmd == 'U') {
			useAt(sx, sy); // the own square (rear horse), or the square clicked
		} else if (cmd == 'w') {
			if (key == 'y' || key == 'Y') {
				message("\nWish for: ");
				_textActive = true;
				_textBuf.clear();
				_textMax = 9;
				_textPurpose = 2;
			} else {
				message("\n");
				prompt();
			}
		} else if (cmd == 'W') {
			static const char *const NAMES[8] = {"North", "Northeast", "East", "Southeast", "South", "Southwest", "West", "Northwest"};
			int dir = key == KEY_UP || key == '8' ? 0 : key == '9' || key == KEY_PGUP ? 1 : key == KEY_RIGHT || key == '6' ? 2 : key == '3' || key == KEY_PGDN ? 3 : key == KEY_DOWN || key == '2' ? 4 : key == '1' || key == KEY_END ? 5 : key == KEY_LEFT || key == '4' ? 6 : key == '7' || key == KEY_HOME ? 7 : -1;
			if (dir >= 0)
				message(std::string(NAMES[dir]) + ".\n");
			else
				message("nowhere.\n");
			if (_world.actors.globals.size() > 9)
				_world.actors.globals[9] = (uint8_t)dir;
			prompt();
		} else if (cmd == 'm') {
			moveTo(key);
		} else if (cmd == 'v') {
			digAt(key);
		} else if (cmd == 'e') {
			telescopeAt(key);
		} else if (cmd == 'p' && key >= '1' && key <= '8') {
			// the potion's target: a party member by number
			int n = key - '1';
			usePotionOn(n < _world.actors.partySize ? _world.actors.partyRoster[n] : -1);
			prompt();
		} else if (selectTarget(key, tx, ty)) {
			if (cmd == 'k') {
				useKeyOn(tx, ty);
				prompt();
			} else if (cmd == 'p') {
				// an adjacent person
				std::vector<int> here;
				_world.objectsAt(tx, ty, z, here);
				int actor = -1;
				for (int i : here)
					if (_world.objects[i].actor >= 0)
						actor = _world.objects[i].actor;
				usePotionOn(actor);
				prompt();
			} else if (cmd == 'M') {
				moveSelect(tx, ty);
			} else if (cmd == 'T')
				talkAt(tx, ty);
			else if (cmd == 'G')
				getAt(tx, ty);
			else if (cmd == 'A')
				attackAt(tx, ty);
			else if (cmd == 'U')
				useAt(tx, ty);
		} else {
			if (cmd == 'k' || cmd == 'p')
				_useItem = -1;
			message("what?\n");
			prompt();
		}
		return true;
	}
	switch (key) {
	case KEY_UP:
		step(0);
		break;
	case KEY_RIGHT:
		step(2);
		break;
	case KEY_DOWN:
		step(4);
		break;
	case KEY_LEFT:
		step(6);
		break;
	case KEY_PGUP: // the diagonals of the number pad
		step(1);
		break;
	case KEY_PGDN:
		step(3);
		break;
	case KEY_END:
		step(5);
		break;
	case KEY_HOME:
		step(7);
		break;
	default:
		command(key);
		break;
	}
	return true;
}

/**
 * The strip across the top of the play screen that shows the time of day: what `draw_sky` (Savage Empire, `sub_38E06`) and `sub_1F39A` (Martian Dreams) draw at every advance of time.
 * APPROX(120): drawn at every redraw from the clock; the two icons in the middle of Savage Empire's strip (the original shows tiles 0x164 / 0x165 after the avatar's death, `word_4975C`) are
 * the ordinary ones.
 */
void Game::drawSky(Framebuffer &screen, int level) {
	if (_world.game == GameId::MartianDreams) {
		// sub_1F39A: the window x 32-143, y 2-12; below ground a flat colour (levels 2 and 3: 7, the others: 0), else the picture of the half day moved 16 pixels an hour and 4 a quarter
		if (level > 0) {
			const uint8_t colour = (level == 2 || level == 3) ? 7 : 0;
			for (int y = 2; y <= 12; ++y)
				for (int x = 32; x <= 143; ++x)
					screen.pixels()[y * Framebuffer::WIDTH + x] = colour;
			return;
		}
		const int hour = gameClock.hour, minute = gameClock.minute;
		const std::vector<uint8_t> &sky = _world.mdSky[hour >= 12 ? 1 : 0];
		if (sky.size() != 302 * 11)
			return;
		const int offset = (hour >= 12 ? hour - 12 : hour) * 16 + (minute / 15) * 4;
		for (int y = 0; y < 11; ++y)
			for (int x = 0; x < 112; ++x) {
				const int sx = offset + x;
				if (sx < 302 && sky[y * 302 + sx] != 255)
					screen.pixels()[(2 + y) * Framebuffer::WIDTH + 32 + x] = sky[y * 302 + sx];
			}
		return;
	}
	if (_world.game != GameId::SavageEmpire)
		return;
	// draw_sky: eleven tiles of 16 x 16 at the top left (the picture is 176 x 16): the base, the sun or the moon, the frame's pieces, the two icons in the middle
	uint8_t strip[176 * 16];
	std::memset(strip, 0, sizeof strip);
	auto put = [&](int tile, int px) {
		if (tile < 0 || tile >= TileSet::COUNT)
			return;
		const uint8_t *src = _world.tiles.pixels[tile];
		const bool transparent = _world.tiles.transparent(tile);
		for (int j = 0; j < 16; ++j)
			for (int i = 0; i < 16; ++i) {
				const int x = px + i;
				if (x < 0 || x >= 176)
					continue;
				const uint8_t v = src[j * 16 + i];
				if (!transparent || v != TileSet::TRANSPARENT_PIXEL)
					strip[j * 176 + x] = v;
			}
	};
	const int di = gameClock.hour * 60 + gameClock.minute;
	if (level != 0) {
		for (int si = 0; si < 11; ++si)
			put(0x17A, si * 16);
	} else if (di > 0x167 && di < 0x439) {
		for (int si = 0; si < 11; ++si)
			put(0x17B, si * 16);
		put(0x171, ((0x438 - di) / 0x22) * 8);
	} else {
		for (int si = 0; si < 11; ++si)
			put(0x179, si * 16);
		put(0x172, ((0x438 - (di + 0x2D1) % 0x5A0) / 0x22) * 8);
	}
	for (int si = 0; si < 4; ++si)
		put(0x160 + si, si * 16);
	for (int si = 6; si < 11; ++si)
		put(0x160 + si, si * 16);
	if (_combatMode) {
		put(0x177, 0x40);
		put(0x178, 0x50);
	} else {
		put(0x173, 0x40);
		put(0x174, 0x50);
	}
	for (int y = 0; y < 16; ++y)
		std::memcpy(&screen.pixels()[y * Framebuffer::WIDTH], &strip[y * 176], 176);
}

/**
 * `sub_39255`: the sky at the top of the party list of Ultima VI, drawn on a 144 x 24 picture and copied (136 x 20 from row 4) to (176, 6): nine tiles of the night sky (0x19B), the sun
 * (0x169 at dawn and dusk, 0x16A, the dark 0x16B in an eclipse) at the hour's place of its arc, the two moons (the tile of byte 0x92 of the base tiles + the phase) at the place of their hour,
 * the nine tiles of the hills (0x160-0x168); below ground a ceiling (0x174-0x176).
 */
void Game::drawPanelSky(Framebuffer &screen) {
	static const uint8_t ARC[15] = {10, 7, 5, 3, 2, 1, 0, 0, 0, 1, 2, 3, 5, 7, 10};
	uint8_t surf[144 * 24];
	std::memset(surf, 0x31, sizeof surf); // (what the surface holds under the tiles is the panel colour the fill left)
	auto put = [&](int tile, int px, int py) {
		if (tile < 0 || tile >= TileSet::COUNT)
			return;
		const uint8_t *src = _world.tiles.pixels[tile];
		const bool transparent = _world.tiles.transparent(tile);
		for (int j = 0; j < 16; ++j)
			for (int i = 0; i < 16; ++i) {
				const int x = px + i, y = py + j;
				if (x < 0 || x >= 144 || y < 0 || y >= 24)
					continue;
				const uint8_t v = src[j * 16 + i];
				if (!transparent || v != TileSet::TRANSPARENT_PIXEL)
					surf[y * 144 + x] = v;
			}
	};
	const bool eclipse = (gameClock.day == 1 && gameClock.month % 3 == 0) || _eclipse;
	for (int si = 0; si < 9; ++si)
		put(0x19B, si * 16, 4);
	if (z == 0 || z == 5) {
		const int h = gameClock.hour;
		if (h > 4 && h < 20) {
			const int tile = eclipse ? 0x16B : (h == 5 || h == 0x13) ? 0x169 : 0x16A;
			put(tile, (0x13 - h) * 8, ARC[0x13 - h]);
		}
		if (!eclipse) {
			const int day = gameClock.day < 1 ? 1 : (gameClock.day > 28 ? 28 : gameClock.day);
			for (int m = 0; m < 2; ++m) {
				const int gate = moonGate(day, m);
				const int pos = (uint8_t)((gate * 3 + (m ? 0x14 : 0x12) - h) % 24);
				if (pos <= 14)
					put(_world.baseTile.firstTile[0x49] + gate, pos * 8, ARC[pos]);
			}
		}
		for (int si = 0; si < 9; ++si)
			put(0x160 + si, si * 16, 4);
	} else {
		put(0x174, 0, 4);
		for (int si = 1; si < 8; ++si)
			put(0x175, si * 16, 4);
		put(0x176, 0x80, 4);
	}
	for (int y = 0; y < 20; ++y)
		std::memcpy(&screen.pixels()[(6 + y) * Framebuffer::WIDTH + 176], &surf[(4 + y) * 144], 136);
}

void Game::sparkle(int object, bool affected) {
	if (_world.game != GameId::Ultima6 || !animationFrame || object < 0)
		return;
	const World::Obj &o = _world.objects[object];
	if (o.deleted || o.location() != 0 || o.z != z)
		return;
	const int mask = z == 0 ? 0x3FF : 0xFF;
	const int col = ((int)o.x - (_eye ? _eyeX : x) + 5) & mask, row = ((int)o.y - (_eye ? _eyeY : y) + 5) & mask;
	if (col >= 11 || row >= 11)
		return;
	_renderer.sparkle = {col, row, _world.baseTile.firstTile[o.type] + o.frame, affected ? 9 : 0x0C, 0};
	// the outline dissolves in and out again
	for (int k = 1; k <= 16; ++k) {
		_renderer.sparkle.shown = k <= 8 ? k : 16 - k;
		animationFrame();
	}
}

void Game::dissolve() {
	if (!animationFrame)
		return;
	_oldView = _shownView;
	for (int k = 1; k < DISSOLVE_STEPS; ++k) {
		_dissolved = k;
		animationFrame();
	}
	_dissolved = 0;
	animationFrame();
}

void Game::gateTravel(int nx, int ny, int nz) {
	travelParty(1, x, y, [this, nx, ny, nz]() { changeLevel(nx, ny, nz); });
}

void Game::travelParty(int gather, int fromX, int fromY, const std::function<void()> &move) {
	if (!animationFrame || !gather) {
		move();
		return;
	}
	gatherParty(fromX, fromY, gather == 1);
	move();
	if (gather == 1)
		animationFrame(); // (refresh_map_view: the far side without them)
	_renderer.hidden.clear();
	if (gather == 1)
		dissolve();
}

// gather_party (Ultima VI 183B2; Savage Empire's party_leave and Martian Dreams' sub_258D9 are the same): up to thirty rounds in which each member that is not yet gone walks a step towards the
// square and, standing on it, goes off the map, dissolving. A member that cannot find a way is put there when it is a square away, else takes a step at random.
void Game::gatherParty(int tx, int ty, bool dissolveEach) {
	if (!animationFrame) // (nothing to show: the callers move the party themselves)
		return;
	static const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
	ObjList &al = _world.actors;
	auto gone = [&](int k) { return std::find(_renderer.hidden.begin(), _renderer.hidden.end(), k) != _renderer.hidden.end(); };
	auto leave = [&](int k) {
		_renderer.hidden.push_back(k);
		if (dissolveEach)
			dissolve();
	};
	animationFrame();
	if (_solo >= al.partySize) { // (Martian Dreams' dream body goes alone)
		leave(_leaderObject);
		return;
	}
	const int mask = z == 0 ? 0x3FF : 0xFF;
	MoveRules rules;
	rules.partyMayShuffle = true;
	for (int round = 0; round < 30; ++round) {
		bool all = true;
		for (int i = 0; i < al.partySize; ++i) {
			const int si = al.partyRoster[i], k = _world.actorObject(si);
			if (k < 0 || gone(k) || _world.objects[k].z != z || (al.status[si] & 0x16) || (al.movementFlags[si] & 0x10))
				continue;
			const int ox = _world.objects[k].x, oy = _world.objects[k].y;
			if (ox == tx && oy == ty) {
				leave(k);
				continue;
			}
			all = false;
			const uint8_t moves = al.moves[si];
			int dx = (tx - ox) & mask, dy = (ty - oy) & mask;
			dx = dx > mask / 2 ? dx - mask - 1 : dx;
			dy = dy > mask / 2 ? dy - mask - 1 : dy;
			if (std::abs(dx) <= 1 && std::abs(dy) <= 1) {
				al.movementFlags[si] = (uint8_t)((al.movementFlags[si] & ~7) | (ActorManager::directionOf(dx, dy) & 7));
				_actors.face(si, ActorManager::directionOf(dx, dy), true);
				_world.moveObject(k, tx, ty, z);
			} else if (!_actors.walkToward(si, k, tx, ty, z)) {
				const int dir = (int)(_rng.next() % 4), nx = (ox + DX[dir]) & mask, ny = (oy + DY[dir]) & mask;
				if (_movement.check(nx, ny, z, k, rules).passable) {
					al.movementFlags[si] = (uint8_t)((al.movementFlags[si] & ~7) | 2 * dir);
					_actors.face(si, 2 * dir, true);
					_world.moveObject(k, nx, ny, z);
				}
			}
			al.moves[si] = moves;
		}
		animationFrame();
		if (all)
			break;
	}
	for (int i = 0; i < al.partySize; ++i) // those who did not get there go as well
		if (!gone(_world.actorObject(al.partyRoster[i])))
			_renderer.hidden.push_back(_world.actorObject(al.partyRoster[i]));
}

void Game::flyMissiles(int tile, int flags, int level, int fromX, int fromY, const std::vector<std::pair<int, int>> &goals, int reach) {
	if (!animationFrame || level != z)
		return;
	const FlightGame game = _world.game == GameId::MartianDreams ? FLIGHT_MD : _world.game == GameId::SavageEmpire ? FLIGHT_SE : FLIGHT_U6;
	std::vector<Missile> missiles;
	for (const std::pair<int, int> &goal : goals) {
		Missile m;
		m.toX = goal.first;
		m.toY = goal.second;
		_world.boltPath(level, fromX, fromY, goal.first, goal.second, reach, m.squares);
		missiles.push_back(m);
	}
	for (const MissileFrame &frame : missileFlight(tile, flags, fromX, fromY, missiles, _eye ? _eyeX : x, _eye ? _eyeY : y, game)) {
		if (frame.sound >= 0)
			sfx(frame.sound, frame.param);
		_renderer.missiles = frame.sprites;
		animationFrame();
	}
	_renderer.missiles.clear();
}

void Game::render(Framebuffer &screen) {
	drawScreen(screen);
	const bool mix = _dissolved > 0 && _oldView.size() == (size_t)WINDOW * WINDOW;
	_shownView.resize((size_t)WINDOW * WINDOW);
	for (int row = 0; row < WINDOW; ++row) {
		uint8_t *line = screen.pixels() + (MapRenderer::SCREEN_Y + row) * Framebuffer::WIDTH + MapRenderer::SCREEN_X;
		if (mix)
			for (int col = 0; col < WINDOW; ++col)
				if ((int)(((uint32_t)(row * WINDOW + col) * 2654435761u) >> 27) >= _dissolved) // (the pixels in a scattered order: 32 lots of them)
					line[col] = _oldView[row * WINDOW + col];
		std::memcpy(&_shownView[row * WINDOW], line, WINDOW);
	}
}

void Game::drawScreen(Framebuffer &screen) {
	// sub_114D0: the palette turns round. The grey of colour 0xFF swells and fades (a triangle from 12 to 19 and back), 0xE0-0xE7 and 0xE8-0xEF each pass their eight colours on one place a
	// tick, 0xF0-0xF3, 0xF4-0xF7 and 0xF8-0xFB their four colours one place every second tick
	uint8_t cycled[256][3];
	std::memcpy(cycled, _world.palette.rgb, sizeof cycled);
	{
		int tri = _palTick & 0xF;
		if (tri > 7)
			tri = 15 - tri;
		cycled[0xFF][0] = cycled[0xFF][1] = cycled[0xFF][2] = (uint8_t)(tri + 0xC);
		for (int i = 0; i < 8; ++i) {
			std::memcpy(cycled[0xE0 + ((_palTick - i) & 7)], _world.palette.rgb[0xE7 - i], 3);
			std::memcpy(cycled[0xE8 + ((_palTick - i) & 7)], _world.palette.rgb[0xEF - i], 3);
		}
		for (int i = 0; i < 4; ++i) {
			int step = (_palTick >> 1) - i;
			std::memcpy(cycled[0xF0 + (step & 3)], _world.palette.rgb[0xF3 - i], 3);
			std::memcpy(cycled[0xF4 + (step & 3)], _world.palette.rgb[0xF7 - i], 3);
			std::memcpy(cycled[0xF8 + (step & 3)], _world.palette.rgb[0xFB - i], 3);
		}
	}
	_renderer.bellSwings = _creatures.tolls > 0;
	_renderer.setFrame(_animTick);
	screen.setPalette(cycled);
	screen.clear(0);
	screen.blit(0, 0, &_world.paper.pixels[0], _world.paper.width, _world.paper.height, _world.paper.width);
	// the daylight (advance_time 13984-13A05): 0 in a dungeon, at night (hours 20-4) and during an eclipse (the first day of every third month, or the spell), 7 by day, climbing
	// 1-6 through the hour from five and falling 6-1 through the hour from seven in the evening; a torch or the Light spell make it 4 at least. It is the radius (in squares) in which
	// the party sees.
	const ObjList &al = _world.actors;
	bool eclipse = (gameClock.day == 1 && gameClock.month % 3 == 0) || _eclipse;
	int light;
	if (eclipse || gameClock.hour < 5 || gameClock.hour > 19 || (z > 0 && z < 5))
		light = 0;
	else if (gameClock.hour == 5)
		light = gameClock.minute / 10 + 1;
	else if (gameClock.hour == 19)
		light = (59 - gameClock.minute) / 10 + 1;
	else
		light = 7;
	_renderer.setTurn(_world.game == GameId::MartianDreams ? _mdTurn : 0);
	_renderer.setClock(gameClock.hour, gameClock.minute);
	if (_world.game == GameId::MartianDreams)
		light = mdLight(); // byte_4112B: Mars's own day and the lamps in hand
	else if (_world.game == GameId::SavageEmpire)
		light = _seLight; // byte_42253, worked out by the last advance of time
	const bool se = _world.game == GameId::SavageEmpire; // its light needs none of Ultima VI's torches and spell
	bool lit = !se && al.globals[0x12 + Magic::TIMER_LIGHT] != 0;
	for (int m = 0; m < al.partySize && !lit && !se; ++m) {
		std::vector<int> inv;
		_world.inventory(al.partyRoster[m], inv, false);
		for (int i : inv)
			lit |= _world.objects[i].type == 90 && (_world.objects[i].frame & 1);
	}
	if (light < 4 && lit)
		light = 4;
	// Great Light (timer 255) lights no more than Light (100): both only keep the ambient level at 4 or more (advance_time 139EC-13A00, byte_404AC); it just lasts longer
	if (_peek || _xray > 0) {
		// word_3DE38: the raw terrain, all of it lit, seen from the place looked at (a telescope, the crystal ball) or from the party (X-ray)
		ViewGrid view;
		ViewBuilder builder(_world);
		int vx = _peek ? _peekX : x, vy = _peek ? _peekY : y;
		builder.buildAll(vx, vy, z, view);
		_renderer.draw(screen, vx, vy, z, view, false);
	} else {
		// sub_18F86 and sub_1CB82: what the party sees from where it is (a Wizard Eye from where the eye is)
		ViewGrid view;
		ViewBuilder builder(_world);
		int vx = _eye ? _eyeX : x, vy = _eye ? _eyeY : y;
		builder.build(vx, vy, z, light, view);
		_renderer.draw(screen, vx, vy, z, view, al.globals[0x12 + Magic::TIMER_INFRAVISION] != 0);
	}
	drawSky(screen, z);
	if (_world.game == GameId::Ultima6) { // the ten command icons under the map (main, 11E97-11ED8), which Game::mouseKey takes clicks on
		for (int i = 0; i < 10; ++i) // the last one is 0x19F while the fight is on (begin_combat), else 0x19E
			Ui::drawTile(screen, _world, i < 9 ? 0x190 + i : _combatMode ? 0x19F : 0x19E, 8 + 16 * i, 176);
		if (_icon >= 0) // sub_15CAD: a line under the selected one
			for (int x = 8 + 16 * _icon; x < 24 + 16 * _icon; ++x)
				screen.pixels()[192 * Framebuffer::WIDTH + x] = 9;
	}
	if (noMagicNow()) { // redraw_screen 12A54-12AB5: while magic is out, a hundred dots of colour 8 are scattered over the map's square (8 to 0xA7) at every redraw
		static unsigned dots = 12345;
		for (int i = 0; i < 100; ++i) {
			dots = dots * 1103515245u + 12345u;
			int dx = 8 + (int)((dots >> 16) % 160);
			dots = dots * 1103515245u + 12345u;
			int dy = 8 + (int)((dots >> 16) % 160);
			screen.pixels()[dy * Framebuffer::WIDTH + dx] = 8;
		}
	}
	if (_pending == 'C' && _world.game == GameId::Ultima6)
		drawSpellbookView(screen, _world, _book);
	else if (_lookWho >= 0)
		drawPortraitPanel(screen, _lookWho, talkName(_lookWho));
	else if (_actorView >= 0)
		drawActorView(screen, _world, _actorView, _actorName, [this, &screen] {
			if (_world.game == GameId::Ultima6 && !_invShown && !_panelStats) // looked at with the party's list shown, the sky above stays
				drawPanelSky(screen);
		});
	else if (_talk && _world.game != GameId::Ultima6)
		drawConversationSE(screen);
	else if (_talk)
		drawTalkView(screen, _world, _talk->portraitActor());
	else if ((_invShown || (_world.game == GameId::Ultima6 && _pending == 'd')) && !_inventory) { // (Ultima VI too keeps the page while it asks "Location:")
		const bool u6Page = _world.game == GameId::Ultima6;
		const int shownMember = u6Page && _swapMember < 0 ? std::min(_pageMember, _world.actors.partySize - 1) : _member, holder = u6Page ? _holder : -1;
		inventoryItems(_world, shownMember, _items, holder);
		drawInventoryView(screen, _world, shownMember, -1, _items, _packScroll, holder, [this](int t) { return _renderer.shownTile(t); });
	}
	else if (_inventory && !(_dropPending && _dropView && _world.game == GameId::Ultima6)) {
		const bool dropCross = _dropPending && _world.game == GameId::Ultima6;
		drawInventoryView(screen, _world, _stealing >= 0 ? 100 + _stealing : _member, _invMouse || dropCross ? -1 : _selected, _items, _packScroll, _stealing >= 0 ? -1 : _holder,
		                  [this](int t) { return _renderer.shownTile(t); });
		if (dropCross && !_cursorHidden && !_tabMap) { // the cross on the page's grid (dropCursorKey)
			int cx, cy;
			crossPoint(cx, cy);
			Ui::drawTile(screen, _world, 0x16D, cx, cy); // (the tile sub_16125 draws at its cursor)
		}
		if (_world.game != GameId::Ultima6) { // sub_16A53 / sub_334A7 make a quantity of 0 one as they draw the cell of the pack (the weights above were counted before)
			for (int i : _items) {
				World::Obj &o = _world.objects[i];
				if (o.location() != ObjRecord::READIED && Describe::quantityKind(_world, o.type) && _world.quantityOf(o) == 0)
					o.quantity = 1;
			}
		}
	}
	else if (_world.game != GameId::Ultima6 && !_panelStats)
		drawPartyListView(screen, _world, _partyTop);
	else if (_world.game == GameId::Ultima6 && !_panelStats) {
		for (int y = 6; y <= 103; ++y) // draw_party_list_view: the panel is cleared (colour 0x31) first
			for (int x = 168; x <= 311; ++x)
				screen.pixels()[y * Framebuffer::WIDTH + x] = 0x31;
		drawPanelSky(screen);
		drawPartyListView(screen, _world, _partyTop);
	} else
		drawStatsView(screen, _world, std::min(_panelMember, _world.actors.partySize - 1), gameClock.hour * 60 + gameClock.minute);
	if (_inventory && _dropPending && _dropView == 1 && !_cursorHidden && !_tabMap) // the choice's cross on the buttons of the stats
		Ui::drawTile(screen, _world, 0x16D, 176 + std::min(_dropCol, 3) * 16, 88);
	if (_tabPanel && !_inventory && (_invShown || _panelStats)) { // Tab's cross on the page, or on the buttons under the stats
		int cx, cy;
		crossPoint(cx, cy);
		Ui::drawTile(screen, _world, 0x16D, cx, cy);
	}
	if (_tabMap && _cx >= 1 && _cx <= 9 && _cy >= 1 && _cy <= 9)
		Ui::drawTile(screen, _world, 0x16D, _cx * 16, _cy * 16);
	if (_dreamShow) // a picture of a dream (sub_1F771): MDREAM.LZC's 128 x 118 shape in the right panel
		screen.blit(0xB8, 2, &_dreamPixels[0], 128, 118, 128, 255);
	if (_mapShow) // a map of Martian Dreams (sub_53C8D): a 160 x 144 picture of MDMAP.LZC in the middle of the screen
		screen.blit(80, 28, &_mapPixels[0], _mapW, _mapH, _mapW, 255);
	if (_gem)
		drawGem(screen);
	if (_world.game == GameId::Ultima6) {
		// advance_time 13A13: month-day-year and the wind under the map (cell 2, row 21)
		static const char *const WIND[9] = {"C ", "N ", "NE", "E ", "SE", "S ", "SW", "W ", "NW"};
		int w = _world.actors.globals.size() > 9 ? (int8_t)_world.actors.globals[9] : -1;
		char line[40];
		std::snprintf(line, sizeof line, "%2d-%02d-%04d Wind:%2s", gameClock.month, gameClock.day, gameClock.year, WIND[w >= -1 && w < 8 ? w + 1 : 0]);
		Ui::drawText(screen, _world.font, 16, 168, line, 0x48);
	}
	if (_world.game == GameId::MartianDreams && !_world.mdLever[0].empty()) { // the lever of the command in progress is down (the pictures of MDSCREEN.LZC item 2 at x 21 + 18 n, y 169)
		const int n = _lever;
		if (n >= 0)
			screen.blit(21 + 18 * n, 169, _world.mdLever[0].data(), 12, 24, 12, -1);
	}
	scroll.draw(screen, _world.font);
	if (scroll.wantsMore()) // the mark of a page break, in place of the cursor
		scroll.drawCursor(screen, _world.font, moreGlyph(), 0);
	if (_world.game == GameId::Ultima6 && !_talk && !_dead && !scroll.wantsMore()) {
		// Ultima VI's text cursor is an ankh that flickers between the glyphs 6 (most of the time), 7 (a bar) and 5 (seen in the frames of the running original every tenth of a second; the order here is pseudo-random, APPROX 123)
		static const int GLYPH[7] = {6, 6, 7, 6, 5, 7, 6};
		if (++_cursorTick % 3 == 0)
			_cursorGlyph = (_cursorGlyph * 5 + 3) % 7;
		if (_actorView >= 0) // the key is waited for under the picture of the one looked at
			Ui::drawText(screen, _world.font, 176, 96, std::string(1, (char)GLYPH[_cursorGlyph % 7]), 0x48);
		else
			scroll.drawCursor(screen, _world.font, GLYPH[_cursorGlyph % 7], 0);
	}
	if (_world.game != GameId::Ultima6 && !_talk && !_dead && !scroll.wantsMore()) {
		// the text cursor of the originals (glyph 5 or 8 of the font, a skull, at random every tenth of a second: the glyphs 1, 7 and others show now and then); here a pseudo-random choice of 5 and 8 (APPROX 123)
		if (++_cursorTick % 6 == 0)
			_cursorGlyph = (_cursorGlyph * 5 + 3) % 7 < 3 ? 5 : 8;
		scroll.drawCursor(screen, _world.font, _world.game == GameId::MartianDreams ? 0 : _cursorGlyph, (unsigned)_cursorTick / 6 * 2654435761u); // Martian Dreams: a sparkle (glyph 0)
	}
	if (_cursor && !_cursorHidden && _world.game != GameId::Ultima6) {
		// the pointer the originals show on the square that Look, Get and the other commands ask for (a white cross with arrows from SECURSOR.PTR / MDCURSOR.PTR, whose format is not decoded here):
		// its pixels were read from the frames of both running originals (APPROX 124); '#' black, 'g' grey (7), 'w' white (15)
		static const char *const CROSS[16] = {".....#####......", ".....wwwww#.....", ".....#gwggg#....", "......#wg##.....", "......#wg#...#..", ".w#...#wg#..#w#.", "#wg###.#g#.##wg#", "#wwwww#.#wwwwwg#",
		                                      "#wggggg#.#gggwg#", "#wg####w#.###wg#", ".#g#..#wg#....g#", "..#...#wg#....#.", ".....##wg#......", "....#wwwww#.....", ".....#ggggg#....", "......#####....."};
		for (int py = 0; py < 16; ++py)
			for (int px = 0; px < 16; ++px) {
				const char c = CROSS[py][px];
				if (c != '.')
					screen.pixels()[(_cy * 16 + py) * Framebuffer::WIDTH + _cx * 16 + px] = (uint8_t)(c == 'w' ? 15 : c == 'g' ? 7 : 0);
			}
	} else if (_cursor && !_cursorHidden && !_tabPanel && (_world.game != GameId::Ultima6 || (_cx >= 1 && _cx <= 9 && _cy >= 1 && _cy <= 9))) {
		Ui::drawTile(screen, _world, 0x16D, _cx * 16, _cy * 16);
	} else if (_world.game == GameId::Ultima6 && !_cursorHidden && !_tabPanel && (_pending == 'G' || _pending == 'U' || _pending == 'M') && !_inventory) {
		// Get, Use and Move wait for a direction with the other cross on the member's square (seen in the running original)
		const int k = _world.actorObject(actingActor()), size = z == 0 ? MapData::SURFACE_SIZE : MapData::DUNGEON_SIZE;
		auto delta = [size](int d) { d = ((d % size) + size) % size; return d > size / 2 ? d - size : d; };
		const int sx = k >= 0 ? 5 + delta((int)_world.objects[k].x - x) : 5, sy = k >= 0 ? 5 + delta((int)_world.objects[k].y - y) : 5;
		if (sx >= 0 && sx <= 10 && sy >= 0 && sy <= 10)
			Ui::drawTile(screen, _world, 0x16C, sx * 16, sy * 16);
	}
}

} // namespace Ultima6
} // namespace Ultima6
