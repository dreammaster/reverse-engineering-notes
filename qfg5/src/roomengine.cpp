#include "qfg5_flags.h"
#include "roomengine.h"
#include "npcseq.h"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

namespace {

const double kDefaultAmbient = 0.6;   // what Model_ByObjectId gives a model; its light is 1

const uint32_t kDone = 0x80000000u;
const uint32_t kPending = 0xB0000000u;
const uint32_t kEventTake = 5;           // the hand on an item lying in the room
const int kEventUseItem = 14, kEventUseKeyItem = 15;   // an item of the pack used on something; a key item or spell
const int kFirstNewId = 1000;           // the ids of objects made after the world's own
const uint32_t kNotYet = 0x20000000u;     // try the step again next frame
const uint32_t kAtomSize = 0x78;
const uint32_t kScriptAtoms = 128;   // the most steps a script can hold

/// {slot of QGScript, step type, sources of p48 p50 p58 p68 p70}
struct VmHelper {
	int slot;
	int type;
	int source[5];        // argument index, -1 the constant, -2 computed
	uint32_t constant[5];
};
const VmHelper kHelpers[] = {
#include "roomvm_helpers.inc"
};

/* offsets in the QGGame object */
const double kParticleFrameMs = 33.0;        // what the emitters that ask for the frame's time get from a room

enum {
	kGameBusy = 0x04, kGameLock = 0x08, kGameTrack = 0x0C, kGameMusic = 0x24, kGameApp = 0x54, kGameConfig = 0x58, kGameTalk = 0x5C, kGameInventory = 0x60, kGameNet = 0x64,
	kGameParticles = 0x6C, kGameResMgr = 0x70, kGameHero = 0x80, kGameNavMgr = 0x84, kGameSys = 0x88, kGameFlags = 0x90,
	kGameContextCallback = 0x30, kGameTime = 0xF8, kGameStateEnd = 0x690, kGameDay = 0x104, kGameRoomNumber = 0x690, kGameContextTree = 0x69C, kGameSize = 0x6A8
};
/* offsets in g_app, the player and characters */
enum {
	kAppRoom = 0xBC, kAppClockMs = 0xEC, kAppFrameMs = 0x118, kAppPlayer = 0x144, kPlayerHero = 0x588,
	kObjSecondary = 0x10, kObjNested = 0x20, kObjId = 0x24, kObjModel = 0x30, kCharPos = 0x40, kObjClickable = 0x78, kCharName = 0xC0, kCharOnClick = 0xE0, kCharStruct = 0x280, kCharSequence = 0x50 /* in that */,
	/* three doubles each in a QGModel */
	kModelAmbient = 0xA8, kModelLight = 0xC0, kModelFactor = 0x108
};

} // End of anonymous namespace

bool parseVoiceName(const std::string &s, int *noun, int *verb, int *cond) {
	// 'a' + tree(3) + noun(2) + verb(2) + '.' + cond(2) + seq(1), base 36
	if (s.size() < 12 || s[8] != '.')
		return false;
	const std::string fields[3] = {s.substr(4, 2), s.substr(6, 2), s.substr(9, 2)};
	int v[3];
	for (int i = 0; i < 3; i++)
		v[i] = (int)strtol(fields[i].c_str(), 0, 36);
	*noun = v[0];
	*verb = v[1];
	*cond = v[2];
	return true;
}

/// Whether the code at `a`, just after a call, tests the pointer it got. MSVC turns a pointer to a second base class back into one to the object
/// with "test eax,eax; je; add eax,-16; jmp; xor eax,eax", which is not a test of anything: what follows it decides.
bool RoomEngine::testsResult(uint32_t a) const {
	const uint16_t kTest = 0xC085;   // test eax,eax
	int reg = 0;                     // the register the pointer is in: eax, unless moved first
	if (cpu.read8(a) == 0x8B && (cpu.read8(a + 1) & 0xC7) == 0xC0) {
		reg = (cpu.read8(a + 1) >> 3) & 7;
		a += 2;
	}
	if (cpu.read16(a) != (uint16_t)(0x0085 | (0xC0 | (reg << 3) | reg) << 8))
		return false;
	// the middle instruction is "add eax,-16" or "lea reg,[eax-16]"
	const bool cast = cpu.read8(a + 2) == 0x74 && cpu.read8(a + 3) == 0x05 && (cpu.read8(a + 4) == 0x83 || cpu.read8(a + 4) == 0x8D) &&
	                  cpu.read8(a + 6) == 0xF0 && cpu.read16(a + 7) == 0x02EB && cpu.read8(a + 9) == 0x33;
	return !cast || cpu.read8(a + 11) == (kTest & 0xFF);
}

RoomEngine::RoomEngine(RoomClient *client) : _client(client), _world(0), _game(0), _app(0), _config(0), _hero(0), _player(0), _talk(0), _currentRoom(0), _view(0), _scene(0),
	_room(0), _number(0), _contextTree(0), _inputLocks(0), _heroEntry(-1), _menuTree(0), _clock(0), _nextId(1000), _menuFn(0), _menuSerial(0), _shop(0), _heroClass(Hero::kFighter) {
	_difficulty = combat::kDefaultDifficulty;
	_film = 0;
	_filmDone = 0;
	_autosave = false;
	_leaving = false;
	newGame();
}

/*------------------------------------------------------------------------ the story ------------------------------------------------------------*/

/// The objects that exist before any room does.
uint32_t RoomEngine::persist(uint32_t size) {
	const uint32_t a = engineAlloc(size);
	_persistent.push_back(a);
	return a;
}

/// The objects that are there whatever room the hero is in.
void RoomEngine::makePersistent() {
	_game = persist(kGameSize);
	write32(_game, vtable(kVmGame));
	_app = persist(0x200);
	write32(_app, vtable(kVmApp));
	_player = persist(0x700);
	write32(_player, vtable(kVmPlayer));
	write32(_player + kObjSecondary, vtable(kVmPlayerSub));
	_hero = persist(0x700);
	write32(_hero, vtable(kVmHero));
	write32(_hero + kObjSecondary, vtable(kVmCharSub));
	_config = persist(0x400);
	write32(_config + 0xD0, 50);   // difficulty, percent
	_talk = persist(0x200);
	write32(_talk, vtable(kVmTalk));
	_currentRoom = persist(0x68);
	write32(_currentRoom, vtable(kVmRoom));
	_view = persist(0x200);   // the panorama view shown
	write32(_view, vtable(kVmPanorama));
	write32(_view + 0xB8, persist(0x40));
	write32(read32(_view + 0xB8), vtable(kVmRegions));
	_scene = persist(0x800);   // the view's NOD resource: room at +0x58, view number at +0x5C
	write32(_view + 0x14, _scene);
	write32(_currentRoom + 0x24, _view);

	// everything else the game object points to: zeroed blocks that answer nothing
	const uint32_t others[] = {kGameNet, 0x68, 0x74, 0x78, 0x7C};
	for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); i++) {
		const uint32_t o = persist(0x2000);
		write32(o, vtable(kVmNull));
		write32(_game + others[i], o);
	}
	// the nav manager keeps a 72 byte record per region at +0x54; rooms read a height there
	const struct {
		uint32_t offset;
		VmClassId cls;
	} classed[] = {{kGameInventory, kVmInventory}, {kGameParticles, kVmParticles}, {kGameResMgr, kVmResMgr}, {kGameNavMgr, kVmNavMgr},
		{kGameSys, kVmSys}
	};
	for (size_t i = 0; i < sizeof(classed) / sizeof(classed[0]); i++) {
		const uint32_t o = persist(0x2000);
		write32(o, vtable(classed[i].cls));
		write32(_game + classed[i].offset, o);
		if (classed[i].offset == kGameNavMgr) {
			write32(o + 0x54, persist(72 * 256));
		}
	}
	write32(_game + kGameApp, _app);
	write32(_game + kGameConfig, _config);
	write32(_game + kGameTalk, _talk);
	write32(_game + kGameHero, _hero);
	write32(_app + kAppRoom, _currentRoom);
	write32(_app + kAppPlayer, _player);
	write32(_player + kPlayerHero, _hero);
	const uint32_t plain[2] = {_player, _hero};
	for (int i = 0; i < 2; i++) {
		const uint32_t model = persist(0x400), extra = persist(0x1000);
		write32(model, vtable(kVmModel));
		initColours(model);
		write32(extra, vtable(kVmNull));
		write32(extra + 0x8C, persist(0x400));
		write32(plain[i] + kObjModel, model);
		write32(plain[i] + 0x51C, persist(0x200));   // rooms set the speed (?) of what this points to
		write32(plain[i] + kCharStruct, extra);
	}
}

void RoomEngine::setView(const uint8_t *nod, size_t size) {
	clear(_scene, 0x800);
	for (size_t i = 0; i < size && i < 0x800; i++)
		cpu.write8(_scene + (uint32_t)i, nod[i]);
	showView();
}

/// Vtable +0x18: the room puts up what belongs to the view, such as the graphics of what has changed there.
void RoomEngine::showView() {
	if (_room)
		call(method(_room, 6), _room, 1, 0);
}

void RoomEngine::newGame() {
	leaveRoom();
	_effects.clear();
	_poison = _poisonDose = 0;
	_heroTickMs = 0;
	_walkMs = 0;
	_posture = _runs ? 2 : 0;
	_today = HeroDay();
	_heroName.clear();
	_pictureFrames.clear();
	memset(_contestRivals, 0, sizeof _contestRivals);
	_gone.clear();
	_bodies.clear();
	_dropped.clear();
	_nextWorldId = kFirstNewId;
	memset(_worn, 0, sizeof _worn);
	_stacks.clear();
	_itemRecords.clear();
	_held = 0;
	// made afresh: rooms write in them
	for (size_t i = 0; i < _persistent.size(); i++)
		engineFree(_persistent[i]);
	_persistent.clear();
	makePersistent();
	makeWorldValues();
	writeDouble(_game + kGameTime, 12 * 3600.0);
	write32(_game + kGameDay, 1);
	if (_client->mixer())
		_client->mixer()->stopAll();
	_soundStates.clear();
	_playlist.reset();
	_music = persist(0x40);
	write32(_music, vtable(kVmSound));
	write32(_music + kObjSecondary, vtable(kVmNodeSub));
	write32(_music + 0x1C, persist(0x100));
	write32(read32(_music + 0x1C), vtable(kVmNull));
	_musicChannel = 1;
	_cursors.clear();
	_inventory = Inventory();
	setHeroClass(_heroClass);
	_clock = 0;
	_rng[0] = 0x2545F491;
	_rng[1] = 1;
	_rng[2] = _rng[3] = 0;
}

bool RoomEngine::flag(int n) const {
	return n >= 0 && n < 32 * 24 && (read32(_game + kGameFlags + 4 * (n >> 5)) >> (n & 31) & 1);
}

void RoomEngine::setFlag(int n, bool on) {
	if (n < 0 || n >= 32 * 24)
		return;
	const uint32_t a = _game + kGameFlags + 4 * (n >> 5);
	write32(a, on ? read32(a) | 1u << (n & 31) : read32(a) & ~(1u << (n & 31)));
}

/* MapScreen_Setup: the island where Erana waits (room 770), Katrina's (780), and room 680 are there only once their story flag is set. */
bool RoomEngine::mapShows(int number) const {
	if (number == room())
		return true;
	return number == 770 ? flag(QG_fEranaAlive) : number == 780 ? flag(QG_fKatrinaAlive) : number == 680 ? flag(QG_fSifnosDone) : true;
}

int RoomEngine::day() const {
	return (int)read32(_game + kGameDay);
}

void RoomEngine::setDay(int n) {
	write32(_game + kGameDay, (uint32_t)n);
}

double RoomEngine::timeOfDay() const {
	return readDouble(_game + kGameTime);
}

void RoomEngine::setTimeOfDay(double seconds) {
	while (seconds < 0)
		seconds += 86400.0;
	while (seconds >= 86400.0)
		seconds -= 86400.0;
	writeDouble(_game + kGameTime, seconds);
}

/* "QG5S", version, the hero's class and statistics, the state words of the game object (0x90..0x690, as the original saves them), the message cursors as tree, noun, verb, cond,
   next, the item stacks as id, count, kind, and on. All 32 bit little endian. */
std::vector<uint8_t> RoomEngine::saveState() const {
	std::vector<uint8_t> out;
	auto put = [&out](uint32_t v) {
		for (int i = 0; i < 4; i++)
			out.push_back((uint8_t)(v >> (8 * i)));
	};
	put(0x53354751);
	put(14);
	put(_heroClass);
	for (int i = 0; i < Hero::kNumStats; i++) {
		put((uint32_t)_stats.value[i]);
		put((uint32_t)_stats.experience[i]);
	}
	put((uint32_t)_stats.statTotal);
	put((uint32_t)_stats.skillTotal);
	put((uint32_t)_stats.specialUses);
	put((uint32_t)_health);
	put((uint32_t)_stamina);
	put((uint32_t)_mana);
	for (uint32_t a = kGameFlags; a < kGameStateEnd; a += 4)
		put(read32(_game + a));
	std::map<std::vector<int>, int> cursors = _cursors;
	if (_world)
		for (const auto &c : _world->seqCursors())
			cursors[c.first] = c.second;
	put((uint32_t)cursors.size());
	for (const auto &c : cursors) {
		for (size_t i = 0; i < 4; i++)
			put((uint32_t)c.first[i]);
		put((uint32_t)c.second);
	}
	std::vector<ItemStack> stacks = _inventory.items();
	stacks.insert(stacks.end(), _inventory.stock().begin(), _inventory.stock().end());
	put((uint32_t)stacks.size());
	for (const ItemStack &s : stacks) {
		put((uint32_t)s.id);
		put((uint32_t)s.count);
		put((uint32_t)s.kind);
	}
	for (int item : _worn)
		put((uint32_t)item);
	put((uint32_t)_poison);
	put((uint32_t)_poisonDose);
	put((uint32_t)_heroName.size());
	for (char ch : _heroName)
		put((uint8_t)ch);
	put((uint32_t)_pictureFrames.size());
	for (const auto &p : _pictureFrames) {
		put((uint32_t)p.first);
		put((uint32_t)p.second);
	}
	put((uint32_t)_gone.size());
	for (uint32_t key : _gone)
		put(key);
	put((uint32_t)_values.size());
	for (const std::pair<const uint32_t, uint32_t> &v : _values) {
		put(v.first);
		put(read32(v.second + 0x1C));
	}
	put((uint32_t)_dropped.size());
	for (const Dropped &d : _dropped)
		for (int v : {
		            d.room, d.id, d.item, d.entry, d.count
		        })
			put((uint32_t)v);
	for (int v : {
	            (int)_today.lastDay, (int)_today.checkpoint, (int)_today.meal, _today.tired, _today.slept, _today.regen, _today.phase,
	            _today.strain, _posture
	        })
		put((uint32_t)v);
	put((uint32_t)_bodies.size());
	for (const Body &b : _bodies) {
		put((uint32_t)b.room);
		put((uint32_t)b.id);
		for (double v : {
		            b.pos[0], b.pos[1], b.pos[2], b.yaw
		        }) {
			uint64_t bits;
			memcpy(&bits, &v, sizeof bits);
			put((uint32_t)bits);
			put((uint32_t)(bits >> 32));
		}
	}
	return out;
}

bool RoomEngine::restoreState(const std::vector<uint8_t> &data) {
	size_t at = 0;
	bool ok = true;
	auto get = [&]() -> uint32_t {
		if (at + 4 > data.size()) {
		ok = false;
		return 0;
	}
	uint32_t v = 0;
	for (int i = 0; i < 4; i++)
		v |= (uint32_t)data[at++] << (8 * i);
		return v;
	};
const uint32_t magic = get(), version = get();
	if (magic != 0x53354751 || version < 5 || version > 14)
		return false;
	const uint32_t heroClass = get();
	Hero stats;
	for (int i = 0; i < Hero::kNumStats; i++) {
		stats.value[i] = (int)get();
		stats.experience[i] = (int)get();
	}
	stats.statTotal = (int)get();
	stats.skillTotal = (int)get();
	stats.specialUses = (int)get();
	const int health = (int)get(), stamina = (int)get(), mana = (int)get();
	// before version 13 only the flag words and the clock, and the day apart, counted from 0
	const size_t stateEnd = version >= 13 ? (size_t)kGameStateEnd : 0x100;
	std::vector<uint32_t> state((stateEnd - kGameFlags) / 4);
	for (size_t i = 0; i < state.size(); i++)
		state[i] = get();
	const uint32_t day = version >= 13 ? 0 : get() + 1;
	std::map<std::vector<int>, int> cursors;
	for (uint32_t i = 0, n = get(); i < n && ok; i++) {
		std::vector<int> key(4);
		for (int j = 0; j < 4; j++)
			key[j] = (int)get();
		cursors[key] = (int)get();
	}
	Inventory inventory;
	const uint32_t savings = version >= 13 ? 0 : get();
	for (uint32_t i = 0, n = get(); i < n && ok; i++) {
		const int id = (int)get(), count = (int)get(), kind = (int)get();
		inventory.add(id, count, kind);
	}
	int worn[4] = {};
	for (int i = 0; i < 4 && version >= 6; i++)
		worn[i] = (int)get();
	const int poison = version >= 7 ? (int)get() : 0, poisonDose = version >= 7 ? (int)get() : 0;
	std::string heroName;
	for (uint32_t n = version >= 8 ? get() : 0; ok && n && heroName.size() < 64; n--)
		heroName += (char)get();
	std::map<int, int> pictures;
	for (uint32_t i = 0, n = version >= 9 ? get() : 0; i < n && ok; i++) {
		const int id = (int)get();
		pictures[id] = (int)get();
	}
	std::set<uint32_t> gone;
	for (uint32_t i = 0, n = version >= 10 ? get() : 0; i < n && ok; i++)
		gone.insert(get());
	std::map<uint32_t, uint32_t> values;
	for (uint32_t i = 0, n = version >= 12 ? get() : 0; i < n && ok; i++) {
		const uint32_t id = get();
		values[id] = get();
	}
	std::vector<Dropped> dropped;
	for (uint32_t i = 0, n = version >= 11 ? get() : 0; i < n && ok; i++) {
		Dropped d;
		d.room = (int)get();
		d.id = (int)get();
		d.item = (int)get();
		d.entry = (int)get();
		d.count = (int)get();
		dropped.push_back(d);
	}
	int today[9] = {};
	for (int i = 0; i < 9 && version >= 13; i++)
		today[i] = (int)get();
	std::vector<Body> bodies;
	for (uint32_t i = 0, n = version >= 14 ? get() : 0; i < n && ok; i++) {
		Body b;
		b.room = (int)get();
		b.id = (int)get();
		for (double *v : {
		            &b.pos[0], &b.pos[1], &b.pos[2], &b.yaw
		        }) {
			const uint64_t low = get();
			const uint64_t bits = low | (uint64_t)get() << 32;
			memcpy(v, &bits, sizeof bits);
		}
		bodies.push_back(b);
	}
	if (!ok)
		return false;
	newGame();
	setHeroClass(heroClass);      // first: the saved state overrides what a new hero would be given
	for (size_t i = 0; i < state.size(); i++)
		write32(_game + kGameFlags + 4 * (uint32_t)i, state[i]);
	if (version >= 13) {
		_today.lastDay = (uint32_t)today[0];
		_today.checkpoint = today[1];
		_today.meal = today[2];
		_today.tired = today[3];
		_today.slept = today[4];
		_today.regen = today[5];
		_today.phase = today[6];
		_today.strain = today[7];
		setPosture(today[8]);
	} else {
		write32(_game + kGameDay, day);
		setBankMoney((int)savings);
		_today.lastDay = day;
		_today.checkpoint = timeOfDay();
		_today.meal = timeOfDay() >= 21600 && timeOfDay() < 64800 ? 64800 : 21600;
	}
	_cursors = cursors;
	if (version < 9)
		inventory.setStock(_inventory.stock());   // saved before the others had their stock
	_inventory = inventory;
	_pictureFrames = pictures;
	_gone = gone;
	_bodies = bodies;
	_dropped = dropped;
	for (const std::pair<const uint32_t, uint32_t> &v : values)
		if (_values.count(v.first))
			write32(_values[v.first] + 0x1C, v.second);
	for (const Dropped &d : _dropped)
		_nextWorldId = std::max(_nextWorldId, d.id + 1);
	memcpy(_worn, worn, sizeof _worn);
	_poison = poison;
	_poisonDose = poisonDose;
	_heroName = heroName;
	for (int i = 0; i < Hero::kNumStats; i++) {
		_stats.value[i] = stats.value[i];
		_stats.experience[i] = stats.experience[i];
	}
	_stats.statTotal = stats.statTotal;
	_stats.skillTotal = stats.skillTotal;
	_stats.specialUses = stats.specialUses;
	_health = health;
	_gameOver = false;
	_stamina = stamina;
	_mana = mana;
	for (int pool = 16; pool <= 18; pool++)      // unlimited ones come back full
		setHeroStat(pool, heroStat(pool));
	return true;
}

/*------------------------------------------------------------------------ a room ---------------------------------------------------------------*/

bool RoomEngine::enterRoom(int number, const uint8_t *dll, size_t size, Game *world, bool restoring, std::string *error) {
	leaveRoom();
	log.clear();
	if (_deathMusic) {       // or the room would take its own music to be playing still
		stopMusic(500);
		_deathMusic = false;
	}
	_world = world;
	_world->seqCursors() = _cursors;
	_number = number;
	write32(_game + kGameRoomNumber, (uint32_t)number);
	write32(_game + kGameBusy, 0);
	write32(_game + kGameLock, 0);
	write32(_currentRoom + 8, (uint32_t)number);
	if (!load(dll, size, error))
		return false;
	_room = construct(_game);
	if (!_room) {
		if (error)
			*error = "the room's constructor failed";
		return false;
	}
	write32(_currentRoom + 0x14, _room);
	addWorldPeople();
	call(method(_room, 2), _room, 1, restoring ? 1 : 0);
	layBodies();
	showView();
	return true;
}

void RoomEngine::leaveRoom() {
	_leaving = true;
	if (_room)
		call(method(_room, 3), _room, 0);
	_leaving = false;
	_heroSpin = 0;
	if (_world) {
		_cursors = _world->seqCursors();
		_world->particlePool().clear();
		_world->clearEffects();
	}
	write32(_player + 0x33C, 0);   // the room's say in the hero's death goes with its code
	_room = 0;
	_world = 0;
	_contextTree = 0;
	_inputLocks = 0;
	_heroEntry = -1;
	_people.clear();
	_foes.clear();
	_bolts.clear();
	_thrown.clear();
	_streams.clear();
	_heroBurn = 0;
	_heroBurnBy = 0;
	_castings = 0;
	_foes.reserve(256);       // the rooms' callbacks can add some while the fighting code holds on to others
	_combatLog.clear();
	_heroActor = _heroAction = _heroStrike = 0;
	_heroUntilMs = _heroTarget = _heroLingerMs = 0;
	_heroSpell = 0;
	_heroSpellCost = _heroThrown = 0;
	_spellNoun = 0;
	_spellPerson = 0;
	_heroCharge = _augment = 0;
	_effectTickMs = 0;
	_unknownObjects.clear();
	_pictures.clear();
	_pictureMoves.clear();
	_scriptWaiters.clear();
	_trees.clear();
	_treeObjects.clear();
	_statsObjects.clear();
	_strings.clear();
	_scripts.clear();
	_started.clear();
	_graphics.clear();
	// the room's sounds end with it; the music goes on
	for (std::map<uint32_t, SoundState>::iterator s = _soundStates.begin(); s != _soundStates.end();) {
		if (s->first == _music) {
			++s;
			continue;
		}
		if (_client->mixer())
			_client->mixer()->stop(s->first);
		_soundStates.erase(s++);
	}
	_sounds.clear();
	_nodeCallbacks.clear();
	_timers.clear();
	_triggers.clear();
	_panelKind = kNoPanel;
	_boxes.clear();
	for (size_t i = 0; i < _dead.size(); i++)
		engineFree(_dead[i].atoms);
	_dead.clear();
	for (const auto &s : _scripts)
		engineFree(s.second.atoms);
	_regions.clear();
	_effectSteps.clear();
	_pageTrees.clear();
	_later.clear();
	_sequences.clear();
	_choices.clear();
	_shops.clear();
	_shop = 0;
	_searching = false;
	_containers.clear();
	_container = 0;
	_containers.clear();
	_container = 0;
	_film = 0;
	_exits.clear();
	for (size_t i = 0; i < _objects.size(); i++)
		engineFree(_objects[i]);
	_objects.clear();
	if (_game) {
		write32(_game + kGameContextCallback, 0);
		write32(_game + kGameContextTree, 0);
	}
	unload();
}

uint32_t RoomEngine::make(VmClassId cls, uint32_t size) {
	const uint32_t a = engineAlloc(size);
	if (a) {
		write32(a, vtable(cls));
		_objects.push_back(a);
	}
	return a;
}

/// An object with a 3-D model and the usual nested parts.
uint32_t RoomEngine::makeActorLike(VmClassId cls, uint32_t size) {
	const uint32_t o = make(cls, size), model = make(kVmModel, 0x400), extra = make(kVmNull, 0x1000);
	write32(extra + 0x8C, make(kVmNull, 0x400));
	write32(model + 0x100, 0);
	initColours(model);
	write32(o + kObjModel, model);
	write32(o + kCharStruct, extra);
	return o;
}

RoomEngine::Later RoomEngine::later(uint32_t delayMs) const {
	Later l = Later();
	l.dueMs = _clock + delayMs;
	return l;
}

void RoomEngine::update(uint32_t ms) {
	if (!_room)
		return;
	filmEnded();   // nobody showed it
	syncStacks();   // a count a room has written since it last asked for anything
	_clock += ms;
	if (_panelKind == kWhirlPanel && _clock / kWhirlStepMs != (_clock - ms) / kWhirlStepMs)
		showWhirl();
	for (_heroTickMs += ms; _heroTickMs >= 1000; _heroTickMs -= 1000) {
		heroTick(false);
		_walkMs -= std::min<uint32_t>(_walkMs, 1000);
	}
	checkTriggers();
	const double now = timeOfDay() + _world->timeScale * _options.clockSpeed * ms / 1000.0;
	if (now >= 86400.0)
		write32(_game + kGameDay, read32(_game + kGameDay) + 1);
	else if (now < 0 && read32(_game + kGameDay) > 1)    // a clock running backwards stops counting at the first day
		write32(_game + kGameDay, read32(_game + kGameDay) - 1);
	setTimeOfDay(now);
	_world->update(ms);
	updateCombat();
	patrol();
	syncHeroStats();   // practice raises stats as things are done
	// once the hero has had time to fall, the verse that fits the death
	const uint32_t kFallMs = 2000;
	if (!heroDead())
		_deadMs = 0;
	else if (_deadMs < kFallMs && (_deadMs += ms) >= kFallMs) {
		// A room may refuse a death, asked as the fall ends (QGAnimCtl_Execute, +0x32C of the second base): in Hades a life given for a
		// life is not the end.
		const uint32_t dying = read32(_player + 0x33C);
		if (!isCode(dying) || (call(dying, 0, 1, _player + kObjSecondary) & 0xFF))
			showPage(_deathVerse, 0, later(0));
	}
	writeDouble(_app + kAppFrameMs, ms);   // how long the frame took: rooms move things by it
	tickCount = _clock + 1;
	write32(_app + kAppClockMs, _clock);   // and the clock they time things by, such as how long the dragon stays
	call(method(_room, 7), _room, 0);      // vtable +0x1C: every frame
	updateSounds();
	updatePictures();
	while (!_dead.empty() && _dead.front().dueMs <= _clock) {
		engineFree(_dead.front().atoms);
		engineFree(_dead.front().script);
		_objects.erase(std::remove(_objects.begin(), _objects.end(), _dead.front().script), _objects.end());
		_dead.erase(_dead.begin());
	}

	for (size_t i = 0; i < _sequences.size();) {
		if (_sequences[i].proxy->done()) {
			const uint32_t atom = _sequences[i].atom, script = _sequences[i].script;
			_sequences.erase(_sequences.begin() + i);
			finishAtom(script, atom);
		} else
			i++;
	}
	// what has come due, in the order it was queued; running one may queue more
	for (size_t i = 0; i < _later.size();) {
		if (_later[i].dueMs <= _clock) {
			const Later l = _later[i];
			_later.erase(_later.begin() + i);
			run(l);
		} else
			i++;
	}
	const std::vector<uint32_t> running = _started;
	for (size_t i = 0; i < running.size(); i++) {
		if (!_scripts.count(running[i]))
			continue;
		if (!updateScript(running[i], ms))
			deleteScript(running[i]);
	}
}

/// QGRoom +0x4(function, position, radius as a double, flat): made by rooms whose floor does something where the hero steps.
uint32_t RoomEngine::newTrigger(const uint32_t *a) {
	if (!isCode(a[0]) || !a[1])
		return 0;
	Trigger t = Trigger();
	t.fn = a[0];
	for (int k = 0; k < 3; k++) {
		const uint64_t bits = read32(a[1] + 8 * k) | (uint64_t)read32(a[1] + 8 * k + 4) << 32;
		memcpy(&t.pos[k], &bits, sizeof(double));
	}
	const uint64_t bits = a[2] | (uint64_t)a[3] << 32;
	memcpy(&t.radius, &bits, sizeof(double));
	t.flat = a[4] != 0;
	// the object the function is handed, laid out as the original's (position at +0x10, radius at +0x28, flag at +0x30, function at +0x34)
	t.object = make(kVmNull, 0x40);
	for (int k = 0; k < 6; k++)
		write32(t.object + 0x10 + 4 * k, read32(a[1] + 4 * k));
	write32(t.object + 0x28, a[2]);
	write32(t.object + 0x2C, a[3]);
	write32(t.object + 0x30, a[4]);
	write32(t.object + 0x34, a[0]);
	_triggers.push_back(t);
	return t.object;
}

void RoomEngine::checkTriggers() {
	if (_triggers.empty())
		return;
	double hero[3];
	heroPosition(hero);
	const uint32_t room = _room;
	for (size_t i = 0; i < _triggers.size() && room == _room; i++) {
		const Trigger t = _triggers[i];
		const double dx = hero[0] - t.pos[0], dy = hero[1] - t.pos[1], dz = t.flat ? 0 : hero[2] - t.pos[2];
		const bool inside = dx * dx + dy * dy + dz * dz <= t.radius * t.radius;
		if (inside == t.inside)
			continue;
		_triggers[i].inside = inside;
		write32(t.object + 0x38, inside);
		call(t.fn, 0, 2, t.object, inside ? 1 : 0);
	}
}

/* QGGame +0x148(tree, noun, verb, condition, function, argument): the hero makes a gesture (animation 52), the line is said, and the room's
   function is called. It is a script of the original's own, built with the calls rooms build theirs with. */
void RoomEngine::heroGesture(const uint32_t *a) {
	const uint32_t s = newScript(kVmScript, 4), relative = 0xC0000000u;
	bool known;
	const uint32_t lock[] = {0, 0}, gesture[] = {relative, 500, _player + kObjSecondary, 0x34, 0}, unlock[] = {relative, 0, 1};
	helperAtom(s, 0xD0, lock, 2, &known);
	helperAtom(s, 0x40, gesture, 5, &known);
	helperAtom(s, 0xD4, unlock, 3, &known);
	if (a[0] && (a[1] & 0xFFFF)) {
		const uint32_t say[] = {relative, 250, a[0], a[1], a[2], a[3], 0, 0xFFFFFFFFu, 0};
		helperAtom(s, 0xF4, say, 9, &known);
	}
	if (isCode(a[4])) {
		const NodeCallback c = {a[4], a[5]};
		_nodeCallbacks[s] = c;
	}
	scriptCall(0x08, s, a, 0);
}

void RoomEngine::filmEnded() {
	if (!_film)
		return;
	_film = 0;
	if (_filmDone && isCode(_filmDone)) {
		Later l = Later();
		l.dueMs = _clock;
		l.fn = _filmDone;
		_later.push_back(l);
	}
}

void RoomEngine::run(const Later &l) {
	if (l.atom)
		finishAtom(l.script, l.atom);
	if (l.fn) {
		if (l.fn == trap(kVmFunction, 0)) {   // QGScript_StepDone(x, atom)
			for (const auto &s : _scripts)
				if (l.b >= s.second.atoms && l.b < s.second.atoms + read32(s.first + 0x30) * kAtomSize) {
					finishAtom(s.first, l.b);
					break;
				}
		} else if (l.fn == trap(kVmFunction, 1)) {
			resumeAcademy();
		} else if (isCode(l.fn))
			call(l.fn, 0, 2, l.a, l.b);
	}
	if (l.menuTree)
		openMenu(l.menuTree, l.menuNoun, l.menuVerb, l.menuCond, l.menuFn);
}

bool RoomEngine::takeExit(RoomExitRequest *exit) {
	if (_exits.empty())
		return false;
	*exit = _exits.front();
	_exits.clear();
	return true;
}

int RoomEngine::takeHeroEntry() {
	const int e = _heroEntry;
	_heroEntry = -1;
	return e;
}

/*------------------------------------------------------------------------ input ----------------------------------------------------------------*/

bool RoomEngine::click(int noun, int verb, int event) {
	if (!_room)
		return false;
	if (event != kEventUseItem && event != kEventUseKeyItem)
		_held = 0;
	const uint32_t msg = make(kVmNull, 0x40);
	write32(msg, read32(_game + kGameContextTree));
	cpu.write16(msg + 0xC, (uint16_t)noun);
	cpu.write16(msg + 0xE, (uint16_t)verb);
	write32(msg + 0x14, (uint32_t)event);
	// OnEvent returns nonzero for "not mine"
	return (call(method(_room, 8), _room, 2, (uint32_t)event, msg) & 0xFF) == 0;
}

namespace {
/// What a click with an item in hand says: the item is a key item (type 10) or not (QGClick_Dispatch).
int itemEvent(int item) {
	const ItemInfo *info = Inventory::info(item);
	return info && info->type == 10 ? kEventUseKeyItem : kEventUseItem;
}
const int kAnyItemVerb = 0xB5;   // the line for items nothing particular is said about
} // End of anonymous namespace

int RoomEngine::itemVerb(int item) {
	const ItemInfo *info = Inventory::info(item);
	return info ? info->name : 0;
}

bool RoomEngine::useItem(int item, int noun) {
	if (item < Inventory::kFirstKeyItem && aloft())
		return true;
	_held = item;
	return click(noun, itemVerb(item), itemEvent(item));
}

bool RoomEngine::useItemOn(size_t index, int item) {
	if (item < Inventory::kFirstKeyItem && aloft())
		return true;
	_held = item;
	return clickPersonAs(index, itemEvent(item), itemVerb(item));
}

bool RoomEngine::clickable(size_t index) {
	return index < _people.size() && read32(_people[index].obj + kObjClickable) != 0;
}

bool RoomEngine::clickPerson(size_t index, int event) {
	if (event != 9 && aloft())
		return true;
	_held = 0;
	return clickPersonAs(index, event, event == 9 ? 1 : 4);
}

bool RoomEngine::clickPersonAs(size_t index, int event, int verb) {
	if (!_room || index >= _people.size())
		return false;
	const RoomPerson p = _people[index];
	const uint32_t tree = p.tree ? _treeObjects[p.tree] : 0;
	if (p.id == 0xFFFFFFFF && _room) {   // a model that is no character: the room hears of it, with the object in the message
		const uint32_t msg = make(kVmNull, 0x40);
		write32(msg, tree ? tree : read32(_game + kGameContextTree));
		write32(msg + 8, p.obj);
		cpu.write16(msg + 0xC, (uint16_t)p.noun);
		cpu.write16(msg + 0xE, (uint16_t)verb);
		write32(msg + 0x14, (uint32_t)event);
		if (!(call(method(_room, 8), _room, 2, (uint32_t)event, msg) & 0xFF))
			return true;
	}
	if (p.item && _room) {   // taking and looking at an item are the room's business: the event carries the object's id, not a noun
		const int told = event == 13 ? (int)kEventTake : event;
		const uint32_t msg = make(kVmNull, 0x40);
		write32(msg, tree ? tree : read32(_game + kGameContextTree));
		cpu.write16(msg + 0xE, (uint16_t)verb);
		write32(msg + 0x14, (uint32_t)told);
		write32(msg + 0x18, p.id);
		if (!(call(method(_room, 8), _room, 2, (uint32_t)told, msg) & 0xFF))
			return true;
	}
	if (p.callback) {
		const uint32_t msg = make(kVmNull, 0x40);
		write32(msg, tree ? tree : read32(_game + kGameContextTree));
		cpu.write16(msg + 0xC, (uint16_t)p.noun);
		cpu.write16(msg + 0xE, (uint16_t)verb);
		write32(msg + 0x14, (uint32_t)event);
		if (!call(p.callback, 0, 3, p.obj + kObjSecondary, (uint32_t)(event - 8), msg))
			return true;
		if (!call(p.callback, 0, 3, p.obj + kObjSecondary, (uint32_t)event, msg))
			return true;
	}
	// The handler the room has given this character since it was made: (second base, event, message), 0 when it has dealt with the click. It hears
	// of a click twice (QGClick_Dispatch): at once, as 1 look, 4 attack, 5 act, 6 item or 7 key item, and then as 8 more than that, which the
	// message says both times. Talking is answered at the first.
	const uint32_t handler = read32(p.obj + kCharOnClick);
	if (isCode(handler)) {
		const uint32_t msg = make(kVmNull, 0x40);
		write32(msg, tree ? tree : read32(_game + kGameContextTree));
		cpu.write16(msg + 0xC, (uint16_t)p.noun);
		cpu.write16(msg + 0xE, (uint16_t)verb);
		write32(msg + 0x14, (uint32_t)event);
		if (!call(handler, 0, 3, p.obj + kObjSecondary, (uint32_t)(event - 8), msg))
			return true;
		if (!call(handler, 0, 3, p.obj + kObjSecondary, (uint32_t)event, msg))
			return true;
	}
	// the hand or an ordinary item on a body lying there goes through it (QGCharacter_OnClickEvent)
	if (event == 13 || event == 14) {
		Foe *f = foeOf(p.obj);
		if (f && f->dead && !f->apart) {
			search(*f);
			return true;
		}
	}
	if (tree) {
		const QgmTree *t = _client->tree(p.tree);
		const bool item = event == 14 || event == 15;
		speak(tree, p.noun, item && (!t || !qgmFind(*t, p.noun, verb, 0, 1)) ? kAnyItemVerb : verb, 0, later(0));
	}
	return false;
}

/// Vtable +0x24.  The walker the original names is the player (g_app +0x144); several rooms look before they act (QGApp_RoomTrigger).
void RoomEngine::trigger(int id) {
	if (_room && !aloft())
		call(method(_room, 9), _room, 2, _player + kObjSecondary, (uint32_t)id);
}

/*------------------------------------------------------------------------ people ---------------------------------------------------------------*/

uint32_t RoomEngine::newProp(int model, int entry, double scale) {
	const uint32_t o = makeActorLike(kVmFreeModel, 0x700);
	write32(o + kObjNested, read32(o + kObjModel));
	write32(o + kObjClickable, 1);
	RoomPerson p = RoomPerson();
	p.obj = o;
	p.id = 0xFFFFFFFF;
	p.model = model;
	p.entry = entry;
	p.scale = scale > 0 && scale < 100 ? scale : 0;
	p.actor = _world->spawnActor((uint32_t)model, entry);
	_world->setActorPresent(p.actor, true);
	_world->setActorRest(p.actor, (uint32_t)model * 100, 0);
	_people.push_back(p);
	moveTo(o, entry);
	return o;
}

uint32_t RoomEngine::newPerson(uint32_t id, int model, uint32_t name, int entry, uint32_t callback) {
	const uint32_t o = makeActorLike(kVmChar, 0x700);
	write32(o + kObjSecondary, vtable(kVmCharSub));
	const uint32_t nested = make(kVmChar, 0x400);
	write32(nested + kObjSecondary, vtable(kVmCharSub));
	write32(o + kObjNested, nested);
	write32(o + kObjId, id);
	if (name)
		writeString(o + kCharName, readString(name).substr(0, 31));
	write32(o + kObjClickable, 1);   // the original's constructors set it; a room clears it to let clicks through
	RoomPerson p = RoomPerson();
	p.obj = o;
	p.id = id;
	p.model = model;
	p.entry = entry;
	p.callback = isCode(callback) ? callback : 0;
	p.actor = _world->spawnActor((uint32_t)model, entry);
	_world->setActorClass(p.actor, npcSeqClass((uint32_t)model));
	_world->setActorPresent(p.actor, true);
	// resting, until the room says otherwise
	if (!_world->seqStart(p.actor, 0, 0))
		_world->setActorRest(p.actor, (uint32_t)model * 100, 0);
	if (name)
		p.name = readString(name);
	_people.push_back(p);
	addFoe(p);
	moveTo(o, entry);
	return o;
}

RoomPerson *RoomEngine::personAt(uint32_t address) {
	for (size_t i = 0; i < _people.size(); i++)
		if (address == _people[i].obj || address == _people[i].obj + kObjSecondary)
			return &_people[i];
	return 0;
}

bool RoomEngine::isHero(uint32_t a) const {
	return a == _hero || a == _hero + kObjSecondary || a == _player || a == _player + kObjSecondary;
}

/// What FindObject returns: the address of the object's second base class.
uint32_t RoomEngine::findObject(uint32_t id) {
	const std::map<uint32_t, uint32_t>::const_iterator value = _values.find(id);
	if (value != _values.end())
		return value->second;
	for (size_t i = 0; i < _people.size(); i++)
		if (_people[i].id == id && !(_people[i].item && _people[i].hidden))
			return _people[i].item ? _people[i].obj : _people[i].obj + kObjSecondary;
	if (isWorldPicture(id))
		return pictureObject(id);
	// Rooms also look up numbers that none of their factories made: world objects of the running game, such as other players or pictures the
	// engine placed. Where the room tests the result, there is none (some rooms count the ones they find into small tables). Where it uses the
	// result without a test, the game must have one, so it gets a stand-in that does nothing.
	if (testsResult(returnAddress()))
		return 0;
	std::map<uint32_t, uint32_t>::const_iterator it = _unknownObjects.find(id);
	if (it != _unknownObjects.end())
		return it->second + kObjSecondary;
	// The slots such code calls are those of a character's first base class. Some code takes 0x10 off the pointer first, so that
	// address has the same table.
	const uint32_t o = makeActorLike(kVmChar, 0x700);
	write32(o + kObjSecondary, vtable(kVmStandIn));
	write32(o + kObjId, id);
	_unknownObjects[id] = o;
	return o + kObjSecondary;
}

/// Put a character (or the hero) at an entry point: there is no walking.
void RoomEngine::moveTo(uint32_t target, int entry) {
	NavPoint pos;
	double orient = 0;
	int region = 0;
	const bool found = _world->nav().getEntryPoint(entry, &pos, &orient, &region);
	if (isHero(target)) {
		_heroEntry = entry;
		if (found) {
			setHeroPosition(pos);
			walked();
		}
		return;
	}
	RoomPerson *p = personAt(target);
	if (!p)
		return;
	p->entry = entry;
	_world->moveActor(p->actor, entry);
	if (found) {
		writeDouble(p->obj + kCharPos, pos.x);
		writeDouble(p->obj + kCharPos + 8, pos.y);
		writeDouble(p->obj + kCharPos + 16, pos.z);
	}
}

/// Where a character now is and faces, told to the world and to rooms that read its position.
void RoomEngine::placePerson(const RoomPerson &p, const double pos[3], double yaw) {
	_world->placeActor(p.actor, pos, yaw);
	for (int i = 0; i < 3; i++)
		writeDouble(p.obj + kCharPos + 8 * i, pos[i]);
}

/*------------------------------------------------------------------------ speech and menus -----------------------------------------------------*/

uint32_t RoomEngine::newMessageTree(int number) {
	std::map<int, uint32_t>::const_iterator it = _treeObjects.find(number);
	if (it != _treeObjects.end())
		return it->second;
	const uint32_t o = make(kVmTree, 0x40);
	cpu.write16(o + 0xC, (uint16_t)number);
	_treeObjects[number] = o;
	_trees[o] = number;
	const QgmTree *t = _client->tree(number);
	if (t)
		_world->addTree(number, *t);
	return o;
}

int RoomEngine::treeNumber(uint32_t object) const {
	std::map<uint32_t, int>::const_iterator it = _trees.find(object);
	return it == _trees.end() ? -1 : it->second;
}

void RoomEngine::speak(uint32_t treeObject, int noun, int verb, int cond, const Later &done) {
	sayLine(treeNumber(treeObject), noun, verb, cond, done);
}

/* QGPage: a picture that fills the view, with a line of message tree 109 (QGGame +0x1F8, step 0x14). */
/*
 * QGGame's ShowPage (slot +0x1F8) makes the death screen (QGDeathPage, 0x43ABA0): whoever asks for it, the game is over, and unlimited health
 * does not change that. The sounds give way to the music of a death, the verse (tree 109, line 2/8/cond, else the hero's grave's) stands over
 * the picture and is spoken, and three buttons lead on.
 */
void RoomEngine::showPage(int cond, uint32_t graphic, const Later &done) {
	const uint32_t kPageGraphic = 130000;
	const int kPageTree = 109, kGraveLine = 0x39;
	_gameOver = true;
	_deadMs = UINT32_MAX;       // the verse is up: none is to follow for the fall
	newMessageTree(kPageTree);
	std::string verse = _world ? _world->lineText(kPageTree, 2, 8, cond) : std::string();
	if (verse.empty() && _world) {
		cond = kGraveLine;
		verse = _world->lineText(kPageTree, 2, 8, cond);
	}
	verse.erase(std::remove(verse.begin(), verse.end(), '\r'), verse.end());
	std::replace(verse.begin(), verse.end(), '\t', ' ');
	_boxes.clear();
	_panelDone = 0;
	_panelKind = kDeathPanel;
	_panel = RoomPanel();
	_panel.background = graphic ? graphic : kPageGraphic;
	_panel.textWidth = 320;
	_panel.texts.push_back({210, false, verse});
	_panel.buttons.push_back({RoomPanel::kDeathRestore, "", 165, 365, RoomPanel::kDeath});       // the host names them
	_panel.buttons.push_back({RoomPanel::kDeathLoad, "", 273, 365, RoomPanel::kDeath});
	_panel.buttons.push_back({RoomPanel::kDeathQuit, "", 381, 365, RoomPanel::kDeath});
	stopMusic(2000);
	_musicChannel = _musicChannel == 1 ? 2 : 1;
	const MusicCue cue = {deathMusic(), 0, 0, 1.0, 0, true, false};
	playCue(cue, 1000);
	_deathMusic = true;
	sayLine(kPageTree, 2, 8, cond, done);
}

/* The piece a death has (sub_43AD00): the first of these story flags that is set names the rooms of its quest, which have one of their own, as
 * have the dragon's and the room 355. */
uint32_t RoomEngine::deathMusic() const {
	static const struct {
		int flag, from, to;
	} kQuests[] = {{0x191, 500, 520}, {0x193, 440, 460}, {0x17E, 550, 570}, {0x182, 480, 480}, {0x196, 530, 530}, {0x19B, 680, 690},
		{0x18A, 580, 629}
	};
	const uint32_t kQuestPiece = 0x111CC, kRoom355Piece = 0x111CB, kPiece = 0x11236;
	for (const auto &q : kQuests)
		if (flag(q.flag)) {
			if ((_number >= q.from && _number <= q.to) || (q.flag == 0x18A && (_number == 633 || _number == 634)))
				return kQuestPiece;
			break;
		}
	return _number >= 730 && _number <= 740 ? kQuestPiece : _number == 355 ? kRoom355Piece : kPiece;
}

void RoomEngine::sayLine(int number, int noun, int verb, int cond, const Later &done) {
	std::shared_ptr<bool> said(new bool(false));
	const bool started = number >= 0 && _world->say(number, noun, verb, cond, [this, done, said]() {
		*said = true;
		Later l = done;
		l.dueMs = _clock;
		_later.push_back(l);
	});
	if (!started && !*said) {
		Later l = done;
		l.dueMs = _clock;
		_later.push_back(l);
	}
}

/// The room function behind a menu: phase 1 asks whether a choice is offered, phase 2 says it was picked.
uint32_t RoomEngine::askMenu(uint32_t fn, int tree, int noun, int verb, int cond, int phase) {
	if (fn == kSelfMenu)
		return selfChoice(cond, phase) ? 1 : 0;
	if (!fn || !isCode(fn))
		return 1;
	const uint32_t msg = make(kVmNull, 0x40);
	write32(msg, newMessageTree(tree));
	cpu.write16(msg + 0xC, (uint16_t)noun);
	cpu.write16(msg + 0xE, (uint16_t)verb);
	cpu.write16(msg + 0x10, (uint16_t)cond);
	return call(fn, 0, 2, msg, (uint32_t)phase);
}

void RoomEngine::openMenu(int tree, int noun, int verb, int cond, uint32_t fn) {
	const QgmTree *t = _client->tree(tree);
	const QgmNode *root = t ? qgmFind(*t, noun, verb, cond, 1) : 0;
	if (!root)
		return;
	const std::vector<std::string> names = root->names;
	std::vector<RoomDialogChoice> choices;
	for (size_t i = 0; i < names.size(); i++) {
		RoomDialogChoice c;
		if (!parseVoiceName(names[i], &c.noun, &c.verb, &c.cond) || !askMenu(fn, tree, c.noun, c.verb, c.cond, 1))
			continue;
		const QgmTree *again = _client->tree(tree);
		const QgmNode *line = again ? qgmFind(*again, c.noun, c.verb, c.cond, 1) : 0;
		if (!line)
			continue;
		c.label = line->text;
		choices.push_back(c);
	}
	_choices = choices;
	_shop = 0;
	_searching = false;
	_container = 0;
	_menuTree = tree;
	_menuFn = fn;
	_menuSerial++;
}

void RoomEngine::choose(size_t index) {
	if (index >= _choices.size())
		return;
	if (_searching) {   // any of its rows puts the list away: what it names is the hero's already
		closeMenu();
		return;
	}
	if (_container) {
		takeFromContainer(index);
		return;
	}
	if (_shop) {
		trade(index);   // the last row is past the wares: it closes the window
		return;
	}
	const RoomDialogChoice c = _choices[index];
	const int tree = _menuTree;
	const uint32_t fn = _menuFn, serial = _menuSerial;
	_choices.clear();
	const uint32_t r = askMenu(fn, tree, c.noun, c.verb, c.cond, 2);
	if (serial != _menuSerial || !r)
		return;   // the room opened another menu, or did everything itself
	const QgmTree *t = _client->tree(tree);
	const QgmNode *line = t ? qgmFind(*t, c.noun, c.verb, c.cond, 1) : 0;
	int noun, verb, cond;
	if (!line || line->names.empty() || !parseVoiceName(line->names[0], &noun, &verb, &cond))
		return;
	Later l = later(0);
	const QgmNode *reply = qgmFind(*t, noun, verb, cond, 1);
	if (reply && !reply->names.empty() && !(reply->flags & 1)) {
		l.menuTree = tree;
		l.menuNoun = noun;
		l.menuVerb = verb;
		l.menuCond = cond;
		l.menuFn = fn;
	}
	speak(newMessageTree(tree), noun, verb, cond, l);
}

/*------------------------------------------------------------------------ scripts --------------------------------------------------------------*/

uint32_t RoomEngine::newScript(VmClassId cls, uint32_t steps) {
	// the rooms say how many steps they are going to add; leave some slack
	const uint32_t capacity = std::min(std::max<uint32_t>(steps, 8) + 8, kScriptAtoms);
	const uint32_t s = make(cls, 0x400), atoms = engineAlloc(capacity * kAtomSize);
	write32(s + kObjSecondary, vtable(kVmNodeSub));
	write32(s + 0x28, atoms);
	write32(s + 0x2C, atoms);
	write32(s + 0x30, capacity);
	ScriptObject o = ScriptObject();
	o.atoms = atoms;
	_scripts[s] = o;
	return s;
}

uint32_t RoomEngine::addAtom(uint32_t script, uint32_t timeCode, uint32_t delay, uint32_t type, uint32_t p48, uint32_t p50, uint32_t p58,
                             uint32_t p68, uint32_t p70) {
	std::map<uint32_t, ScriptObject>::const_iterator s = _scripts.find(script);
	if (s == _scripts.end())
		return 0;
	const uint32_t count = read32(script + 0x34);
	const uint32_t capacity = read32(script + 0x30);
	if (count >= capacity) {
		note("script full");
		return s->second.atoms + (capacity - 1) * kAtomSize;
	}
	const uint32_t a = s->second.atoms + count * kAtomSize;
	clear(a, kAtomSize);
	write32(a, vtable(kVmAtom));
	write32(a + 8, timeCode ? timeCode : jitter(delay));
	write32(a + 0xC, delay);
	write32(a + 0x18, timeCode);
	write32(a + 0x38, script);
	write32(a + 0x3C, type);
	write32(a + 0x48, p48);
	write32(a + 0x50, p50);
	write32(a + 0x58, p58);
	write32(a + 0x68, p68);
	write32(a + 0x70, p70);
	write32(script + 0x34, count + 1);
	write32(script + 0x2C, a + kAtomSize);
	return a;
}

/// The typed AddAtom slots of QGScript. Most just put their arguments into an atom (roomvm_helpers.inc, read from the executable); the rest
/// compute something first and are written out here.
uint32_t RoomEngine::helperAtom(uint32_t script, int offset, const uint32_t *a, int n, bool *known) {
	if (offset >= 0x21C && isSubScript(script))
		return subHelperAtom(script, offset, a, n, known);
	*known = true;
	uint32_t made = 0;
	if (effectStep(script, offset, a, made))
		return made;
	const uint32_t time = n > 0 ? a[0] : 0, delay = n > 1 ? a[1] : 0;
	switch (offset) {
	case 0xB4:      // a close-up page(number, picture, gesture)
		return addAtom(script, time, delay, 0x14, 1, a[2] & 0xFFFF, a[3], a[4]);
	case 0x1C8:     // change the number at a[4] to a[5,6] in a[8] seconds, as a[7] says
	case 0x210: {   // the same for the height of the character a[2]: to a[3,4] in a[6] seconds, as a[5] says
		const bool number = offset == 0x1C8;
		if (n < (number ? 9 : 7))
			break;
		const uint32_t atom = number ? addAtom(script, time, delay, 0x51, a[7], 0, a[4]) : addAtom(script, time, delay, 0x62, a[5], 0, a[2]);
		if (!atom)
			return 0;
		if (number) {
			write32(atom + 0x10, a[2]);
			write32(atom + 0x14, a[3]);
			write32(atom + 0x1C, a[3]);
		}
		write32(atom + 0x50, a[number ? 5 : 3]);
		write32(atom + 0x54, a[number ? 6 : 4]);
		writeDouble(atom + 0x70, (double)(int32_t)a[number ? 8 : 6]);
		return atom;
	}
	case 0x64: {    // walk to where an entry point is (sub_4B7F00): the step carries the position, not the number
		NavPoint pos;
		double orient = 0;
		int region = 0;
		if (!_world->nav().getEntryPoint((int)a[3], &pos, &orient, &region))
			return 0;
		const uint32_t atom = addAtom(script, time, delay, 0x07, a[2]);
		if (atom) {
			writeDouble(atom + 0x50, pos.x);
			writeDouble(atom + 0x58, pos.y);
			writeDouble(atom + 0x68, pos.z);
		}
		return atom;
	}
	case 0x44:   // walk to an entry point
	case 0x54:
		return addAtom(script, time, delay, 0x06, a[2], a[3]);
	case 0x7C:
		return addAtom(script, time, delay, 0x0A, a[2], a[3]);
	case 0x84:
		return addAtom(script, time, delay, 0x0C, a[2], a[3]);
	case 0x88:
		return addAtom(script, time, delay, 0x0D, a[2], a[3]);
	case 0x8C:
		return addAtom(script, time, delay, 0x06, a[2], a[3]);
	case 0xA4:
		// (command, datum): for the commands that walk to a position (bit 1 of the table at 0x508340) the datum is an entry point
		if (a[3] == 0x104 || a[3] == 0x108 || a[3] == 0x109 || a[3] == 0x117)
			return addAtom(script, time, delay, 0x06, a[2], a[4]);
		return addAtom(script, time, delay, 0x11, a[2], a[4], a[3]);
	case 0x19C:     // a character fades into view, or (+0x1A0) out of it: (character, ms, a double: how see-through)
	case 0x1A0: {
		if (n < 6)
			break;
		const uint32_t atom = addAtom(script, time, delay, 0x22, a[2], a[3], offset == 0x1A0, a[4]);
		if (atom)
			write32(atom + 0x6C, a[5]);
		return atom;
	}
	case 0xE8:
		return addAtom(script, time, delay, 0x25, a[2], a[3] ? a[3] | 0x20 : 0);
	case 0xF4:   // Say(tree, noun, verb, cond, text, p68, p70)
		return addAtom(script, time, delay, 0x28, a[2], (((uint32_t)(int16_t)a[3] << 12) + (uint32_t)(int16_t)a[4]) * 0x1000 + (uint32_t)(int16_t)a[5],
		               a[6], a[7], a[8]);
	case 0xF8:
		return addAtom(script, time, delay, 0x29, a[3], (((a[4] & 0xFFFF) << 12) + (a[5] & 0xFFFF)) * 0x1000 + (a[6] & 0xFFFF), a[8], a[7] & 0xFFFF,
		               a[2]);
	case 0x10C:   // fade a sound
		return addAtom(script, time, delay, 0x2D, a[4], a[3], a[2]);
	case 0x154:
		return addAtom(script, time, delay, 0x15, a[2], a[5], a[3], 0, a[7]);
	case 0x17C:   // make a character a while from now (where to put it, id, name, entry point, callback)
	case 0x180: { // the same, by its model: (where to put it, model, name, entry point, callback)
		if (n < 7)
			break;
		uint32_t name = 0;   // copied, as the original copies it: the line it came from may be gone when the step runs
		if (a[4]) {
			name = make(kVmNull, 0x40);
			writeString(name, readString(a[4]).substr(0, 31));
		}
		return addAtom(script, time, delay, offset == 0x17C ? 0x49 : 0x4A, a[2], a[3], name, a[5], a[6]);
	}
	case 0x174:   // ShowDialogPage(tree, noun, verb, cond, function, 1)
		return addAtom(script, time, delay, 0x47, a[2], (a[3] << 16) | (a[4] & 0xFFFF), a[7], a[5] & 0xFFFF, a[6]);
	default:
		break;
	}
	for (size_t i = 0; i < sizeof(kHelpers) / sizeof(kHelpers[0]); i++) {
		const VmHelper &h = kHelpers[i];
		if (h.slot != offset)
			continue;
		uint32_t p[5];
		for (int j = 0; j < 5; j++)
			p[j] = h.source[j] >= 0 && h.source[j] < n ? a[h.source[j]] : h.source[j] == -1 ? h.constant[j] : 0;
		return addAtom(script, time, delay, (uint32_t)h.type, p[0], p[1], p[2], p[3], p[4]);
	}
	*known = false;
	return 0;
}

void RoomEngine::setStatus(uint32_t atom, uint32_t status) {
	write32(atom + 8, status);
	if (status != kDone)
		return;
	const uint32_t repeat = read32(atom + 0x10);
	if (repeat == 0x90000000u) {
		write32(atom + 8, jitter(read32(atom + 0x14)));
	} else if (repeat == kDone) {   // again at once, a number of times
		write32(atom + 8, 0);
		uint32_t left = read32(atom + 0x14);
		if (!left)
			return;
		if (left & 0xFF000000u)
			left = jitter(left);
		write32(atom + 0x14, --left);
		if (!left)
			write32(atom + 8, kDone);
	}
}

void RoomEngine::finishAtom(uint32_t script, uint32_t atom) {
	if (_scripts.count(script))
		setStatus(atom, kDone);
}

void RoomEngine::deleteScript(uint32_t script) {
	const std::map<uint32_t, ScriptObject>::const_iterator s = _scripts.find(script);
	if (s == _scripts.end())
		return;
	// nothing waiting on one of its steps may act on whatever the memory is used for next
	const uint32_t first = s->second.atoms, last = first + read32(script + 0x30) * kAtomSize;
	for (size_t i = 0; i < _sequences.size(); i++)
		if (_sequences[i].script == script) {
			_sequences[i].atom = 0;
			_sequences[i].script = 0;
		}
	for (size_t i = 0; i < _later.size(); i++) {
		if (_later[i].script == script)
			_later[i].atom = _later[i].script = 0;
		if (_later[i].fn == trap(kVmFunction, 0) && _later[i].b >= first && _later[i].b < last)
			_later[i].fn = 0;
	}
	for (size_t i = 0; i < _scriptWaiters.size();) {
		const ScriptWaiter w = _scriptWaiters[i];
		if (w.sub != script && w.script != script) {
			i++;
			continue;
		}
		_scriptWaiters.erase(_scriptWaiters.begin() + i);
		if (w.script != script)
			finishAtom(w.script, w.atom);
	}
	for (size_t i = 0; i < _pictureMoves.size(); i++)
		if (_pictureMoves[i].script == script)
			_pictureMoves[i].atom = _pictureMoves[i].script = 0;
	// freed later: the room may still be in one of the script's own functions
	const Dead dead = {script, first, _clock + 5000};
	_dead.push_back(dead);
	_scripts.erase(script);
	for (size_t i = 0; i < _started.size(); i++)
		if (_started[i] == script) {
			_started.erase(_started.begin() + i);
			break;
		}
	_nodeCallbacks.erase(script);
}

/* Port of QGScript_Update (0x4B73C0), see Script::update in script.cpp. */
bool RoomEngine::updateScript(uint32_t script, uint32_t ms) {
	const std::map<uint32_t, ScriptObject>::const_iterator s = _scripts.find(script);
	if (s == _scripts.end())
		return false;
	const uint32_t atoms = s->second.atoms;
	_stepSeconds = ms / 1000.0;
	for (uint32_t i = 0; _scripts.count(script) && i < read32(script + 0x34) && i < read32(script + 0x30); i++) {
		const uint32_t a = atoms + i * kAtomSize;
		const int32_t t = (int32_t)read32(a + 8);
		int32_t newTime = t;
		bool wait = false;
		if (t < 0) {
			switch ((uint32_t)t & 0xFBFFFFFFu) {
			case 0x80000000u:
				continue;
			case 0x88000000u:   // wait for a sound or film position: there is none to wait for
			case 0x98000000u:
			case 0xA8000000u:
				newTime = 0;
				break;
			case 0x90000000u:
				wait = true;
				break;
			case 0xA0000000u: {
				const uint32_t other = read32(a + 0xC);
				wait = !(other >= atoms && other < atoms + read32(script + 0x30) * kAtomSize && read32(other + 8) == kDone);
				newTime = 0;
				break;
			}
			case 0xB0000000u:
				continue;
			case 0xC0000000u: {
				uint32_t j = i ? i - 1 : 0;
				if (read32(atoms + j * kAtomSize + 0x18) & 0x04000000)
					while (j > 0 && (read32(atoms + (j - 1) * kAtomSize + 0x18) & 0x04000000))
						j--;
				wait = i > 0 && read32(atoms + j * kAtomSize + 8) != kDone;
				if (!wait)
					newTime = (int32_t)jitter(read32(a + 0xC));
				break;
			}
			case 0xE0000000u:
				newTime = (int32_t)jitter(read32(a + 0xC));
				break;
			default:
				continue;
			}
		}
		if (!wait && newTime >= 0 && newTime != 0x20000000) {
			newTime -= (int32_t)ms;
			if (newTime < 0)
				newTime = 0;
			write32(a + 8, (uint32_t)newTime);
			wait = newTime > 0;
		}
		if (!wait) {
			// how long the step has been running
			if (read32(a + 8) == kNotYet)
				writeDouble(a + 0x40, readDouble(a + 0x40) + _stepSeconds);
			else if (readDouble(a + 0x40) == 0)
				writeDouble(a + 0x40, _stepSeconds);
			const uint32_t before = read32(a + 8), callback = _scripts[script].callback;
			uint32_t status;
			if (callback) {
				status = call(callback, 0, 1, a);
				if (status == 1)
					status = kDone;
			} else
				status = execute(script, a);
			if (!_scripts.count(script))
				return false;
			if (read32(a + 8) == before)
				setStatus(a, status);
			countStepDown(a, ms);
		}
		if (wait && !(read32(a + 0x18) & 0x04000000))
			while (i + 1 < read32(script + 0x34) && (read32(atoms + (i + 1) * kAtomSize + 8) & 0x40000000))
				i++;   // skip the atoms chained to this one
	}
	if (!_scripts.count(script))
		return false;
	const uint32_t count = read32(script + 0x34);
	for (uint32_t i = 0; i < count && i < read32(script + 0x30); i++)
		if (read32(atoms + i * kAtomSize + 8) != kDone)
			return true;
	if (!count)
		return true;
	const std::map<uint32_t, NodeCallback>::const_iterator done = _nodeCallbacks.find(script);
	if (done != _nodeCallbacks.end()) {
		Later l = later(0);
		l.fn = done->second.fn;
		l.a = script + kObjSecondary;
		l.b = done->second.arg;
		_later.push_back(l);
	}
	return false;
}

/* QGScriptAtom_Execute (0x4B9910): the step types, see docs/script_step_types.tsv. Returns the atom's new status. */
uint32_t RoomEngine::execute(uint32_t script, uint32_t atom) {
	// a subclass's script fills in its character, whatever the step says
	if (read32(atom + 0x3C) < 0x25 && isSubScript(script))
		write32(atom + 0x48, read32(script + 0x40));
	const uint32_t type = read32(atom + 0x3C), p48 = read32(atom + 0x48), p50 = read32(atom + 0x50), p58 = read32(atom + 0x58);
	const uint32_t p54 = read32(atom + 0x54), p68 = read32(atom + 0x68), p70 = read32(atom + 0x70);
	// Play sequence `seq` on a character; the step waits for it
	const auto play = [&](uint32_t seq, int32_t block) -> uint32_t {
		RoomPerson *p = personAt(p48);
		// rooms ask a character what it was last told to do: the dragon pillar counts who is heaving at it
		if (p || p48 == _player + kObjSecondary || p48 == _hero + kObjSecondary)
			write32(read32((p ? p->obj : p48 - kObjSecondary) + kCharStruct) + kCharSequence, seq);
		if (!p)
			return kDone;
		Sequence q;
		q.proxy.reset(new ScriptAtom());
		q.proxy->time = ST_PENDING;
		q.atom = atom;
		q.script = script;
		if (!_world->postSeqActor(p->actor, (int)seq, block < 0 ? 0 : block, q.proxy.get()))
			return kDone;
		_sequences.push_back(std::move(q));
		return kPending;
	};
	// Stand: whatever the character was doing is over
	const auto stand = [&]() -> uint32_t {
		RoomPerson *p = personAt(p48);
		if (p || p48 == _player + kObjSecondary || p48 == _hero + kObjSecondary)
			write32(read32((p ? p->obj : p48 - kObjSecondary) + kCharStruct) + kCharSequence, 1);
		const Foe *f = p ? foeOf(p->obj) : 0;
		if (p && !(f && f->dead))
			_world->standActor(p->actor);
		return kDone;
	};
	// Walk a character to a point; rooms reading its position see where it is bound for
	const auto walkTo = [&](RoomPerson & p, const double to[3]) -> uint32_t {
		Sequence q;
		q.proxy.reset(new ScriptAtom());
		q.proxy->time = ST_PENDING;
		q.atom = atom;
		q.script = script;
		for (int i = 0; i < 3; i++)
			writeDouble(p.obj + kCharPos + 8 * i, to[i]);
		if (_world->walkActorTo(p.actor, to, q.proxy.get())) {
			_sequences.push_back(std::move(q));
			return kPending;
		}
		double pos[3], yaw;
		if (_world->actorPlace(p.actor, pos, &yaw))
			_world->placeActor(p.actor, to, yaw);
		return kDone;
	};
	switch (type) {
	case 0x18:     // the steps that make particles (roomfx.cpp)
	case 0x23:
	case 0x24:
	case 0x42: {
		const auto it = _effectSteps.find(atom);
		if (it != _effectSteps.end())
			it->second(p48);
		return kDone;
	}
	case 0x00:     // play a sequence
		return play(p50, (int32_t)p58);
	case 0x10:     // stand
		return stand();
	case 0x11: {
		// Post a command to a character: one from 0x100 in p70, else p58 with p50 its datum. The ones with nothing to show here (loading ahead,
		// the walk's waits, sounds) do nothing.
		switch (p70 >= 0x100 ? p70 : p58) {
		case 0x1B:   // play the sequence in the low word, the block of it in the high
			return play(p50 & 0xFFFF, (int32_t)p50 >> 16);
		case 0x1C:
			return stand();
		case 0x01:   // the commands that have a sequence of their own (the table at 0x556D80)
		case 0x02:
			return play(p58, 0);
		case 0x12:   // fall dead
			return play(22, 0);
		case 0x16:
			return play(12, 0);
		case 0x03:   // stop turning, or turn at p50 ten-thousandths of a radian a ms: room 390 spins the hero's view
		case 0x04:
			if (isHero(p48))
				_heroSpin = p58 == 0x04 ? (int32_t)p50 * 0.1 : 0;
			return kDone;
		default:
			return kDone;
		}
	}
	case 0x05:     // walk up to a character, the hero if none is named (command 0x101, which follows it)
		if (RoomPerson *p = personAt(p48)) {
			double to[3], pos[3], yaw, gap = 1.25;
			if (const RoomPerson *other = personAt(p50)) {
				if (!_world->actorPlace(other->actor, to, &yaw))
					return kDone;
				gap = combat::classData(npcSeqClass(other->model)).radius;
			} else
				heroPosition(to);
			if (!_world->actorPlace(p->actor, pos, &yaw))
				return kDone;
			// it stops with the two bodies touching
			gap += std::max(combat::classData(npcSeqClass(p->model)).radius, 1.25);
			const double dx = pos[0] - to[0], dy = pos[1] - to[1], d = hypot(dx, dy);
			if (d <= gap) {
				face(p48, p50 && personAt(p50) ? p50 : _player + kObjSecondary);
				return kDone;
			}
			to[0] += dx / d * gap;
			to[1] += dy / d * gap;
			return walkTo(*p, to);
		}
		return kDone;
	case 0x01:     // go to a position
	case 0x04:     // (the same along the floor)
	case 0x07:     // (and another way of saying it)
		if (isHero(p48)) {   // the hero is not watched walking: they are there
			const NavPoint to = {readDouble(atom + 0x50), readDouble(atom + 0x58), readDouble(atom + 0x68)};
			setHeroPosition(to);
			walked();
		} else if (RoomPerson *p = personAt(p48)) {
			const double to[3] = {readDouble(atom + 0x50), readDouble(atom + 0x58), readDouble(atom + 0x68)};
			return walkTo(*p, to);
		}
		return kDone;
	case 0x06:     // walk to an entry point
		if (RoomPerson *p = personAt(p48)) {
			Sequence q;
			q.proxy.reset(new ScriptAtom());
			q.proxy->time = ST_PENDING;
			q.atom = atom;
			q.script = script;
			if (_world->walkActor(p->actor, (int)p50, q.proxy.get())) {
				p->entry = (int)p50;
				NavPoint pos;
				double orient;
				int region;
				if (_world->nav().getEntryPoint(p->entry, &pos, &orient, &region)) {
					// rooms reading the position see where the character is bound for
					writeDouble(p->obj + kCharPos, pos.x);
					writeDouble(p->obj + kCharPos + 8, pos.y);
					writeDouble(p->obj + kCharPos + 16, pos.z);
				}
				_sequences.push_back(std::move(q));
				return kPending;
			}
		}
		moveTo(p48, (int)p50);   // the hero, who is not seen, is there at once
		return kDone;
	case 0x1B:     // take a character's model out of the scene
	case 0x1C:     // and put it back
		if (RoomPerson *p = personAt(p48))
			p->hidden = type == 0x1B;
		return kDone;
	case 0x25: {   // show a graphic, playing it as the flags say: 0x21 once forward, 0x28 once backward
		const std::map<uint32_t, int>::const_iterator g = _graphics.find(p48);
		if (g == _graphics.end())
			return kDone;
		int subs = 1, delay = 100;
		_client->graphicInfo(_world->graphics()[g->second - 1].id, &subs, &delay);
		_world->graphicPlay(g->second, (p50 & 8) != 0);
		if (!(p50 & 0x20))
			return kDone;
		Later l = later((uint32_t)subs * std::max(delay, 1));
		l.script = script;
		l.atom = atom;
		_later.push_back(l);
		return kPending;
	}
	case 0x34:     // start another script; the step waits for it to end
		if (!_scripts.count(p48) || p48 == script)
			return kDone;
		_scriptWaiters.push_back({p48, script, atom});
		if (!_scripts[p48].started) {
			_scripts[p48].started = true;
			_started.push_back(p48);
			if (!updateScript(p48, 0))
				deleteScript(p48);
		}
		return kPending;
	case 0x39: {   // wait until the integer at p48 compares with p58 as p50 says
		if (!p48)
			return kDone;
		const int32_t x = (int32_t)read32(p48), y = (int32_t)p58;
		const bool results[] = {x == y, x != y, x > y, x >= y, x < y, x <= y};
		return p50 < 6 && !results[p50] ? kNotYet : kDone;
	}
	case 0x43:     // put item p48 down at entry point p50
		dropItem((int)p48, (int)p50);
		return kDone;
	case 0x44:     // take object p48 out of the world
		removeWorldObject((int)p48);
		return kDone;
	case 0x51:     // a number changes over time
	case 0x62:     // so does a character's height
	case 0x63:     // and the motions of a subclass's script
	case 0x64:
	case 0x65:
	case 0x66:
	case 0x67:
	case 0x68:
	case 0x69:
	case 0x6A:
	case 0x6C:
	case 0x6D:
	case 0x22:     // a character fades out of view or into it
		return motionStep(script, atom, type);
	case 0x14: {   // a close-up page: the usual one, one of the game's (p50, picture p58), or one the room wrote
		if (p48 > 1)
			return kDone;
		Later l = later(0);
		l.script = script;
		l.atom = atom;
		showPage(p48 ? (int)p50 : 0x39, p48 ? p58 : 0, l);
		return kPending;
	}
	case 0x5D:     // a word of the conversation window
		write32(_talk + 0x84, p48);
		return kDone;
	case 0x27:     // a picture moves to a frame: with a sound it is animated, else it just changes
		if (!p48)
			return kDone;
		return movePicture(p48, (int)p50, p58, (int)p68, script, atom) ? kPending : kDone;
	case 0x03:     // be at an entry point
		moveTo(p48, (int)p50);
		return kDone;
	case 0x08:     // put at an entry point
		moveTo(p48, (int)p50);
		return kDone;
	case 0x0E: {   // turn to a heading
		double heading;
		memcpy(&heading, &p50, 4);
		memcpy((uint8_t *)&heading + 4, &p54, 4);
		turnTo(p48, heading);
		return kDone;
	}
	case 0x0F:     // turn to face someone
		face(p48, p50);
		return kDone;
	case 0x12:
		if (RoomPerson *p = personAt(p48))
			_world->setActorPosture(p->actor, (int)p50);
		return kDone;
	case 0x0C:
	case 0x13:     // attitude
		setAttitude(p48, (int)p50);
		return kDone;
	case 0x16:     // fight
		if (Foe *f = foeOf(p48))
			engage(*f);
		return kDone;
	case 0x17:     // stop fighting
		if (Foe *f = foeOf(p48))
			f->fighting = false;
		return kDone;
	case 0x28:     // say
	case 0x29: {
		Later l = later(0);
		l.atom = atom;
		l.script = script;
		speak(p48, (int)(p50 >> 24), (int)((p50 >> 12) & 0xFFF), (int)(p50 & 0xFFF), l);
		return kPending;
	}
	case 0x2B:
	case 0x2C:     // a new sound of resource p48 at volume p50, played p68 more times; the step waits for it
	case 0x2E: {   // the same for the sound p58 points to
		const uint32_t sound = type == 0x2E ? (p58 ? read32(p58) : 0) : newSound(p48);
		if (!_soundStates.count(sound))
			return kDone;
		if (type != 0x2E && p58)
			write32(p58, sound);
		SoundState &s = _soundStates[sound];
		float volume;
		memcpy(&volume, &p50, sizeof(volume));
		s.volume = volume;
		s.loops = (int32_t)p68;
		startSound(sound, 0);
		if (s.loops < 0)
			return kDone;
		Later l = later(s.endMs - _clock);
		l.atom = atom;
		l.script = script;
		_later.push_back(l);
		return kPending;
	}
	case 0x2D: {   // fade the sound p58 points to to volume p50 over p48 ms; silence stops it
		const uint32_t sound = p58 ? read32(p58) : 0;
		if (!_soundStates.count(sound))
			return kDone;
		float volume;
		memcpy(&volume, &p50, sizeof(volume));
		uint32_t args[4];
		const double v = volume;
		memcpy(args, &v, sizeof(v));
		args[2] = p48;
		args[3] = volume == 0 ? 1 : 0;
		soundCall(0x48, sound, args, 4);
		Later l = later(p48);
		l.atom = atom;
		l.script = script;
		_later.push_back(l);
		return kPending;
	}
	case 0x31:
		_inputLocks++;
		return kDone;
	case 0x32:
		if (_inputLocks > 0)
			_inputLocks--;
		return kDone;
	case 0x33:
		write32(_game + kGameLock, read32(_game + kGameLock) + (p48 ? 1 : -1));
		return kDone;
	case 0x37:
	case 0x38: {
		if (!isCode(p48))
			return kDone;
		// the function gets the step (and an argument); what it returns is the step's new status, 1 meaning done
		const uint32_t r = type == 0x37 ? call(p48, 0, 1, atom) : call(p48, 0, 2, atom, p50);
		return r == 1 ? kDone : r;
	}
	case 0x3A:     // drop what is left of the script
		for (uint32_t i = 0; i < read32(script + 0x34) && i < read32(script + 0x30); i++)
			write32(_scripts[script].atoms + i * kAtomSize + 8, kDone);
		return kDone;
	case 0x3D:
		setFlag((int)p48, true);
		return kDone;
	case 0x3E:
		setFlag((int)p48, false);
		return kDone;
	case 0x3F:
		setFlag((int)p48, !flag((int)p48));
		return kDone;
	case 0x40:
		if (p48)
			cpu.write8(p48, (uint8_t)p58);
		if (p50)
			write32(p50, p58);
		return kDone;
	case 0x41: {   // go to another room
		const RoomExitRequest exit = {(int)p48, (int)p50, (int)p58};
		_exits.push_back(exit);
		return kDone;
	}
	case 0x47: {
		Later l = later(0);
		l.menuTree = treeNumber(p48);
		l.menuNoun = (int)(p50 >> 16);
		l.menuVerb = (int)(p50 & 0xFFFF);
		l.menuCond = (int)p68;
		l.menuFn = p70;
		if (l.menuTree > 0)
			_later.push_back(l);
		return kDone;
	}
	case 0x49:   // NewCharacterD4(id, name, entry, callback), put where p48 says
	case 0x4A: { // NewCharacter(model, name, entry, callback)
		const uint32_t id = type == 0x49 ? p50 : _nextId++;
		const uint32_t made = newPerson(id, (int)p50, p58, (int)p68, p70);
		if (p48)
			write32(p48, made);
		return kDone;
	}
	case 0x4C:
	case 0x4D:
	case 0x4E:
		if (p48 && read32(p48)) {
			const uint32_t object = read32(p48);
			if (RoomPerson *p = personAt(object))
				_world->setActorPresent(p->actor, false);
			write32(p48, 0);
		}
		return kDone;
	case 0x5E:
		_world->setRegionState((int)p48, (int)p50);
		return kDone;
	default:
		return kDone;   // the other step types change nothing that is modelled
	}
}

/*------------------------------------------------------------------------ calls from the room --------------------------------------------------*/

uint32_t RoomEngine::ignore(VmClassId cls, int slot, uint32_t result) {
	char text[96];
	snprintf(text, sizeof(text), "%s+0x%X %s", className(cls), slot * 4, slotName(cls, slot));
	_ignored[text]++;
	return result;
}

/* A room's own box (sub_481C40): the buttons' words are lines of its tree, and the page it gets back says which was pressed (+0x4C0). */
uint32_t RoomEngine::openRoomBox(const uint32_t *a) {
	const uint32_t page = makeActorLike(kVmPage, 0x500);
	write32(page + kObjSecondary, vtable(kVmNodeSub));
	write32(page + 0x40, vtable(kVmNodeSub));
	_pageTrees[page] = 0;
	Box box = {a[0] ? readString(a[0]) : std::string(), {}, kBoxNothing, page, a[4], a[5]};
	for (int i = 0; i < 3; i++)
		if (a[1 + i])
			box.buttons[i] = readString(a[1 + i]);
	_boxes.push_back(box);
	return page;
}

uint32_t RoomEngine::random(uint32_t n) {
	_rng[0] = _rng[0] * 0x16DA7C95u + 1;
	_rng[1] = 1 - _rng[1] * 0x7058C113u;
	_rng[2] = _rng[2] * 0x562EF535u + 1;
	_rng[3] = 1 - _rng[3] * 0x44BF19D3u;
	const uint32_t r = (_rng[0] + _rng[1] + _rng[2] + _rng[3]) >> 16;
	return (uint32_t)(((uint64_t)r * n) >> 16);
}

/// Time_ApplyJitter: a time in milliseconds, with how much it may vary (of 256) in the top byte.
uint32_t RoomEngine::jitter(uint32_t spec) {
	const uint32_t base = spec & 0xFFFFFF, range = (uint32_t)(((uint64_t)(spec >> 24) * base) >> 8);
	if (!range)
		return base;
	const uint32_t r = random(range);
	return random(2) ? base - r : base + r;
}

uint32_t RoomEngine::stackObject(int id, int kind) {
	const ItemStack *s = _inventory.find(id, kind);
	for (const StackObject &o : _stacks)
		if (o.id == id && o.kind == kind)
			return o.obj;
	const StackObject o = {id, kind, s ? s->count : 1, persist(0x24)};
	write32(o.obj, vtable(kVmStack));
	write32(o.obj + 0x14, (uint32_t)id);
	write32(o.obj + 0x18, (uint32_t)o.count);
	write32(o.obj + 0x1C, (uint32_t)kind);
	_stacks.push_back(o);
	return o.obj;
}

void RoomEngine::syncStacks() {
	for (StackObject &o : _stacks) {
		ItemStack *s = _inventory.find(o.id, o.kind);
		const int written = (int)read32(o.obj + 0x18);
		if (written != o.count) {   // the room has set it
			if (s && written > 0)
				s->count = written;
			else if (s)
				_inventory.removeStack(o.id, o.kind);
			o.count = written;
		} else if (s && s->count != o.count) {
			o.count = s->count;
			write32(o.obj + 0x18, (uint32_t)o.count);
		}
	}
}

/* QGInventory's slots. */
uint32_t RoomEngine::inventoryCall(int offset, uint32_t self, const uint32_t *a) {
	enum { kGearSlots = 4 };   // weapon, shield, armour, helm; the original has a fifth for jewellery
	const int held = a[0] && (offset == 0x08 || offset == 0x1C) ? (int)read32(a[0] + 0x14) : 0;
	switch (offset) {
	case 0x04:   // SetSlot(index, item, notify): put it on
		if ((int)a[0] >= 0 && (int)a[0] < kGearSlots)
			_worn[a[0]] = a[1] ? (int)read32(a[1] + 0x14) : 0;
		return 0;
	case 0x08:   // take it off
		for (int i = 0; held && i < kGearSlots; i++)
			if (_worn[i] == held)
				_worn[i] = 0;
		return 0;
	case 0x0C: {   // GetItemInfo(id): the record in the item table
		const ItemInfo *info = Inventory::info((int)a[0]);
		if (!info)
			return 0;
		uint32_t &record = _itemRecords[(int)a[0]];
		if (!record) {
			record = persist(0x14);
			write32(record, (uint32_t)info->type | (uint32_t)info->flags << 16);
			write32(record + 4, (uint32_t)info->power | (uint32_t)info->weight << 16);
			write32(record + 8, (uint32_t)info->name);
			write32(record + 0xC, (uint32_t)info->icon);
			write32(record + 0x10, (uint32_t)info->aux);
		}
		return record;
	}
	case 0x10:
	case 0x14:   // AddItem(id, count, kind), with or without its sound
		_inventory.add((int)a[0], (int)a[1], (int)a[2]);
		return 0;
	case 0x18:   // FindItem(id, kind)
		return _inventory.find((int)a[0], (int)a[1]) ? stackObject((int)a[0], (int)a[1]) : 0;
	case 0x1C: {   // hand a stack to another owner
		if (!held)
			return (uint32_t) -1;
		const int from = (int)read32(a[0] + 0x1C), to = (int)a[1];
		_inventory.move(held, from, to);
		if (!from && to) {
			for (int i = 0; i < kGearSlots; i++)
				if (_worn[i] == held)
					_worn[i] = 0;
			if (_held == held)
				_held = 0;
		}
		// the object goes with its stack
		for (size_t i = 0; i < _stacks.size(); i++)
			if (_stacks[i].obj == a[0]) {
				const ItemStack *s = _inventory.find(held, to);
				_stacks[i].kind = to;
				_stacks[i].count = s ? s->count : 0;
				write32(a[0] + 0x18, (uint32_t)_stacks[i].count);
				write32(a[0] + 0x1C, (uint32_t)to);
			} else if (_stacks[i].id == held && _stacks[i].kind == to) {
				_stacks.erase(_stacks.begin() + i--);
			}
		return (uint32_t) -1;
	}
	default:
		break;
	}
	return ignore(kVmInventory, offset / 4, 0);
}

uint32_t RoomEngine::engine(VmClassId cls, int slot, uint32_t self, const uint32_t *args, int n) {
	const int offset = slot * 4;
	syncStacks();
	uint32_t a[16] = {0};
	for (int i = 0; i < n && i < 16; i++)
		a[i] = args[i];

	switch (cls) {
	case kVmGame:
		return gameCall(offset, self, a, n);
	case kVmScript:
	case kVmScript2:
	case kVmScript3:
		return scriptCall(offset, self, a, n);
	case kVmChar:
		return charCall(cls, offset, self, a, n);
	case kVmCharSub:
		if (animCommand(offset, self, n > 0 ? (int32_t)a[0] : 0))
			return 0;
		return charCall(cls, offset, self, a, n);
	case kVmFreeModel:
		if (RoomPerson *p = personAt(self)) {
			if (offset == 0x00 || offset == 0x04) {
				removeObject(self);
				return 0;
			}
			if (offset == 0x38) {   // SetMessageTree(tree, noun)
				p->tree = treeNumber(a[0]) < 0 ? 0 : treeNumber(a[0]);
				p->noun = (int)(a[1] & 0xFFFF);
				return 0;
			}
		}
		break;
	case kVmObject2D:
		if (offset == 0x38) {   // animate to a frame(frame, sound, sound delay)
			movePicture(self, (int)a[0], a[1], (int)a[2], 0, 0);
			return 0;
		}
		if (offset == 0x3C) {   // be on a frame
			movePicture(self, (int)a[0], 0, 0, 0, 0);
			return 0;
		}
		break;
	case kVmApp:
		if (offset == 0x10) {   // Autosave
			_autosave = true;
			return 0;
		}
		if (offset == 0x08)
			return random(a[0]);
		if (offset == 0x0C)
			return random(a[0] + 1);
		break;
	case kVmAtom:
		if (offset == 0x00)
			return execute(read32(self + 0x38), self);
		if (offset == 0x04) {   // fire: the script's Execute
			return execute(read32(self + 0x38), self);
		}
		if (offset == 0x08) {
			setStatus(self, a[0]);
			return 0;
		}
		if (offset == 0x0C) {
			write32(self + 0x10, a[0]);
			write32(self + 0x14, a[1]);
			write32(self + 0x1C, a[1]);
			return 0;
		}
		if (offset == 0x10)
			return trap(kVmFunction, 0);
		break;
	case kVmMenuDlg:
		return shopCall(offset, self, a);
	case kVmSound:
		return soundCall(offset, self, a, n);
	case kVmEffect:
		if (offset == 0x00) {   // deleted
			_world->removeEffects(self);
			return 0;
		}
		break;
	case kVmEmitter:   // the value an effect swings by: self is its second base
		if (offset == 0x00) {
			_world->removeEffects(self - 0x20);
			return 0;
		}
		if (offset == 0x08 && n >= 7) {   // Start(value, high, rate, flags)
			double d[3];
			memcpy(d, a, sizeof d);
			_world->restartEffects(self - 0x20, d[0], d[1], d[2], (int)a[6]);
			return 0;
		}
		break;
	case kVmNodeSub:
		if (offset == 0x04) {   // SetCallback(function, argument)
			const uint32_t object = self - kObjSecondary;
			const NodeCallback c = {a[0], a[1]};
			_nodeCallbacks[object] = c;
			// a sound calls it when it has been played; a script when it ends; a window when it is put away
			if (!_scripts.count(object) && !_soundStates.count(object) && !_containers.count(self - 0x40) && isCode(a[0])) {   // an animation: it is soon over
				Later l = later(1000);
				l.fn = a[0];
				l.a = self;
				l.b = a[1];
				_later.push_back(l);
			}
			return 0;
		}
		break;
	case kVmTree:
		if (offset == 0x08) {   // NextIndex(noun, verb, cond, type): which of the line's sub messages comes next
			const int number = treeNumber(self);
			const int next = _world->nextSeq(number, (int)(a[0] & 0xFFFF), (int)(a[1] & 0xFFFF), (int)(a[2] & 0xFFFF));
			const QgmTree *t = _client->tree(number);
			const QgmNode *first = t ? qgmFind(*t, (int)(a[0] & 0xFFFF), (int)(a[1] & 0xFFFF), (int)(a[2] & 0xFFFF), 1) : 0;
			if (a[3] && first)
				cpu.write16(a[3], (uint16_t)first->mode);
			return next < 0 ? 0 : (uint32_t)next;
		}
		if (offset == 0x04) {   // GetValue(noun, verb, cond, seq): the text
			const int number = treeNumber(self);
			std::vector<int> key(5);
			key[0] = number;
			for (int i = 0; i < 4; i++)
				key[i + 1] = (int)(a[i] & 0xFFFF);
			std::map<std::vector<int>, uint32_t>::const_iterator it = _strings.find(key);
			if (it != _strings.end())
				return it->second;
			const QgmTree *t = _client->tree(number);
			const QgmNode *line = t ? qgmFind(*t, key[1], key[2], key[3], key[4]) : 0;
			const uint32_t s = newString(line ? line->text : std::string());
			_objects.push_back(s);
			_strings[key] = s;
			return s;
		}
		break;
	case kVmTimer: {
		const std::map<uint32_t, NodeCallback>::const_iterator t = _timers.find(self);
		if (t == _timers.end())
			return 0;
		// Start(ms) calls the function once, when the time is up; anything else forgets the timer
		for (size_t i = 0; i < _later.size(); i++)
			if (_later[i].fn && _later[i].a == self + kObjSecondary)
				_later.erase(_later.begin() + i--);
		if (offset == 0x08 && isCode(t->second.fn)) {
			Later l = later(a[0]);
			l.fn = t->second.fn;
			l.a = self + kObjSecondary;
			l.b = t->second.arg;
			_later.push_back(l);
		}
		return 0;
	}
	case kVmValue:
		if (offset == 0x34)   // Set(value)
			write32(self + 0x1C, a[0]);
		return 0;
	case kVmRegions:
		if (offset == 0x04) {   // the record of walk region a[0]; rooms switch regions off and on in it
			std::map<uint32_t, uint32_t>::const_iterator it = _regions.find(a[0]);
			if (it != _regions.end())
				return it->second;
			return _regions[a[0]] = make(kVmNull, 0x80);
		}
		return 0;
	case kVmPanorama:
		if (offset == 0x1C) {   // AddGraphic(graphic)
			const std::map<uint32_t, int>::const_iterator g = _graphics.find(a[0]);
			if (g != _graphics.end())
				_world->viewAddGraphic(g->second);
			return 0;
		}
		break;
	case kVmGraphic:
		if (offset == 0x14) {   // Draw(on)
			const std::map<uint32_t, int>::const_iterator g = _graphics.find(self);
			if (g != _graphics.end())
				_world->graphicDraw(g->second, a[0] != 0);
			return 0;
		}
		break;
	case kVmModel:
		if (offset == 0x18)   // a pointer into the model's data
			return make(kVmNull, 0x400);
		if (modelCall(offset, self, a))
			return 0;
		if (offset == 0x04 || offset == 0x08) {   // stop and start drawing the body it belongs to
			for (size_t i = 0; i < _people.size(); i++)
				if (read32(_people[i].obj + kObjModel) == self) {
					_people[i].hidden = offset == 0x04;
					return 0;
				}
		}
		if (offset == 0x4C) {   // its colours (ambient, light, at once); rooms read what is there and multiply it
			copyVector(self + kModelAmbient, a[0]);
			copyVector(self + kModelLight, a[1]);
			return 0;
		}
		if (offset == 0x50) {   // and what both are multiplied by
			copyVector(self + kModelFactor, a[0]);
			return 0;
		}
		break;
	case kVmVoice:
		if (offset == 0x04 && n > 0 && setStatsHealth(self, (int)a[0]))
			return 0;
		if (offset == 0x20 && n > 1) {   // Rest(nights, a double): health comes back by that part of the most
			double nights;
			memcpy(&nights, a, sizeof nights);
			if (setStatsHealth(self, (int)read32(self + 0x4C) + (int)(read32(self + 0x48) * nights)))
				return 0;
		}
		break;
	case kVmStandIn:
		if (offset == 0xD8)
			return make(kVmVoice, 0x100);
		break;
	case kVmParticles:
		if (_world)
			particleCall(offset, a);
		return 0;
	case kVmNavMgr:
		if (offset == 0x18 || offset == 0x20) {   // the height of a region's ceiling or floor over a point
			double height = 0;
			if (_world && a[0] < _world->nav().numRegions()) {
				const RgdRegion &r = _world->nav().region((int)a[0]);
				const double x = readDouble(a[1]), y = readDouble(a[1] + 8);
				height = offset == 0x20 ? r.floorAt(x, y) : r.ceilAt(x, y);
			}
			cpu.returnDouble(height);
			return 0;
		}
		break;
	case kVmInventory:
		return inventoryCall(offset, self, a);
	case kVmTalk:   // the panel the belt is on
		if (offset == 0x28)   // the item in the hero's hand
			return _held ? stackObject(_held, 0) : 0;
		if (offset == 0x2C) {
			_held = 0;
			return 0;
		}
		break;
	case kVmStack:
		if (offset == 0) {   // the object's destructor takes the stack with it
			for (size_t i = 0; i < _stacks.size(); i++)
				if (_stacks[i].obj == self) {
					_inventory.removeStack(_stacks[i].id, _stacks[i].kind);
					if (_held == _stacks[i].id && !_stacks[i].kind)
						_held = 0;
					_stacks.erase(_stacks.begin() + i);
					break;
				}
			return 0;
		}
		break;
	case kVmHero:
		return heroCall(slot, offset, a);
	case kVmRoom:
		if (offset == 0x04)
			return newTrigger(a);
		break;
	case kVmPlayerSub:
		if (offset == 0xA8) {   // TakeBlow(blow, verse)
			roomBlow(a[0], (int)(a[1] & 0xFFFF));
			return 0;
		}
		if (characterQuery(offset, self, a))
			return 0;
		if (offset == 0xD8)
			return _hero;
		if (offset == 0x48 || offset == 0x9C) {   // walk to an entry point, or be put there
			moveTo(self, (int)a[0]);
			return 0;
		}
		if (animCommand(offset, self, n > 0 ? (int32_t)a[0] : 0))
			return 0;
		break;
	default:
		break;
	}
	return ignore(cls, slot, 0);
}

/* The Set_cmd slots of a character's second base post an animation command to it, as script step 0x11 does. Those with a sequence in the table
 * at 0x556D80 play it: from its first block, or for command 6 from the block the datum names (0x556E00 says which). */
bool RoomEngine::animCommand(int offset, uint32_t self, int32_t datum) {
	uint32_t sequence = 0;
	int32_t block = 0;
	switch (offset) {
	case 0xE4:   // command 6
		sequence = 0x17;
		block = datum;
		break;
	case 0xEC:   // command 2
		sequence = 2;
		break;
	case 0xF0:   // command 0: stand
		sequence = 0;
		break;
	case 0xF4:   // command 1
		sequence = 1;
		break;
	default:
		return false;
	}
	RoomPerson *p = personAt(self);
	if (!p && !isHero(self))
		return false;
	const uint32_t obj = p ? p->obj : self - kObjSecondary;
	write32(read32(obj + kCharStruct) + kCharSequence, sequence ? sequence : 1);
	const Foe *f = p ? foeOf(p->obj) : 0;
	if (!p || (f && f->dead))
		return true;
	if (sequence)
		_world->postSeqActor(p->actor, (int)sequence, block < 0 ? 0 : block, 0);
	else
		_world->standActor(p->actor);
	return true;
}

void RoomEngine::initColours(uint32_t model) {
	const double initial[3] = {kDefaultAmbient, 1.0, 1.0};
	const uint32_t at[3] = {kModelAmbient, kModelLight, kModelFactor};
	for (int v = 0; v < 3; v++)
		for (int i = 0; i < 3; i++)
			writeDouble(model + at[v] + 8 * i, initial[v]);
}

/* Each slot's arguments: v a pointer to a vector, d a double, n a number. */
void RoomEngine::particleCall(int offset, const uint32_t *a) {
	static const struct {
		int slot;
		const char *args;
	} kEmitters[] = {
		{0x00, "vn"}, {0x04, "vvn"}, {0x08, "vvdn"}, {0x0C, "vvdn"}, {0x10, "vn"}, {0x14, "vvn"}, {0x18, "vn"}, {0x1C, "vn"},
		{0x20, "vnv"}, {0x24, "vvnn"}, {0x28, "vvnn"}, {0x2C, "vvnn"}, {0x30, "vvnn"}, {0x34, "vvnn"}, {0x38, "vvnn"}, {0x3C, "vvnn"},
		{0x40, "vvnn"}, {0x44, "vvnn"}, {0x48, "vvvn"}, {0x4C, "vvn"}, {0x50, "vvvn"}, {0x54, "vvn"}, {0x58, "vvn"}, {0x5C, "vvn"},
		{0x60, "vvn"}, {0x64, "vvdddd"}, {0x68, "vvv"}, {0x6C, "vn"}, {0x70, "vn"}, {0x74, "vvn"}, {0x78, "vv"}, {0x7C, "vv"},
		{0x80, "v"}, {0x84, "vv"}, {0x88, "vvvn"}, {0x8C, "vvn"}, {0x90, "v"}
	};
	const char *kinds = 0;
	for (size_t i = 0; i < sizeof kEmitters / sizeof kEmitters[0]; i++)
		if (kEmitters[i].slot == offset)
			kinds = kEmitters[i].args;
	if (!kinds)
		return;
	double v[3][3] = {}, d[4] = {};
	int number[2] = {}, vectors = 0, doubles = 0, numbers = 0;
	for (const char *k = kinds; *k; k++) {
		if (*k == 'v') {
			const uint32_t at = *a++ + (offset == 0x84 && !vectors ? 0x40 : 0);      // +0x84 takes a character: its place
			for (int i = 0; i < 3; i++)
				v[vectors][i] = readDouble(at + 8 * i);
			vectors++;
		} else if (*k == 'd') {
			memcpy(&d[doubles++], a, sizeof(double));
			a += 2;
		} else {
			number[numbers++] = (int) * a++;
		}
	}
	particles::Pool &pool = _world->particlePool();
	const particles::Random random = _world->particleRandom();
	if (offset == 0x00 || offset == 0x04) {
		particles::burst(pool, random, v[0], offset ? v[1] : 0, number[0]);
	} else if (offset == 0x4C || offset == 0x50) {
		particles::trail(pool, random, v[0], v[1], kParticleFrameMs, offset == 0x50 ? v[2] : 0, number[0]);
	} else if (offset >= 0x24 && offset <= 0x44) {   // no room pours a spell's; nobody's, so it burns nobody
		static const int kSpell[] = {0x18C81, 0x18C81, 0x18D4E, 0x18D44, 0x18D47, 0x18C96, 0x18D48, 0x18D4C, 0x18D4D};
		const int spell = kSpell[(offset - 0x24) / 4];
		if (particles::isCone(spell))
			particles::cone(pool, random, spell, v[0], v[1], number[0], number[1]);
		else
			particles::spray(pool, random, spell, v[0], v[1], number[0], number[1]);
	} else {
		const particles::Emit e = {{v[0], v[1], v[2]}, {d[0], d[1], d[2], d[3]}, number[0], kParticleFrameMs};
		particles::emit(pool, random, offset, e);
	}
}

void RoomEngine::copyVector(uint32_t to, uint32_t from) {
	for (int i = 0; i < 6; i++)
		write32(to + 4 * i, read32(from + 4 * i));
}

ModelTint RoomEngine::tint(const RoomPerson &p) {
	ModelTint t;
	const uint32_t model = read32(p.obj + kObjModel);
	if (!model)
		return t;
	for (int i = 0; i < 3; i++) {
		const double factor = readDouble(model + kModelFactor + 8 * i);
		t.ambient[i] = (float)(readDouble(model + kModelAmbient + 8 * i) * factor / kDefaultAmbient);
		t.light[i] = (float)(readDouble(model + kModelLight + 8 * i) * factor);
	}
	return t;
}

uint64_t RoomPerson::hiddenParts() const {
	uint64_t hidden = 0;
	if (!partsCount && partCounts.empty())
		return hidden;
	for (int part = 0; part < 64; part++) {
		const std::map<int, int>::const_iterator own = partCounts.find(part);
		if (1 + partsCount + (own != partCounts.end() ? own->second : 0) <= 0)
			hidden |= (uint64_t)1 << part;
	}
	return hidden;
}

double RoomEngine::opacity(const RoomPerson &p) const {
	const uint32_t since = _clock - p.fadeStartMs;
	const double clear = since >= p.fadeMs ? p.clearTo : p.clearFrom + (p.clearTo - p.clearFrom) * since / p.fadeMs;
	return std::max(0.0, std::min(1.0, 1.0 - clear));
}

/* QGModel +0x44 runs a ramp of the model's see-throughness from `clear` up to 1; +0x48 from 1 down to `clear`, drawing the model again first. */
void RoomEngine::dissolve(RoomPerson &p, bool away, double clear, uint32_t ms) {
	p.clearFrom = away ? clear : 1.0;
	p.clearTo = away ? 1.0 : clear;
	p.fadeStartMs = _clock;
	p.fadeMs = ms;
	if (!away)
		p.hidden = false;
}

void RoomEngine::fade(RoomPerson &p, double clear, uint32_t ms) {
	p.clearFrom = 1.0 - opacity(p);
	p.clearTo = clear;
	p.fadeStartMs = _clock;
	p.fadeMs = ms;
}

bool RoomEngine::posed(const RoomPerson &p, uint32_t &anim, uint32_t &frame) const {
	const GameActor &a = _world->actors()[p.actor - 1];
	if (!p.posedUnder || a.walking || a.anim != p.posedUnder)
		return false;
	anim = p.poseAnim ? (uint32_t)p.model * 100 + p.poseAnim - 1 : a.anim;
	frame = (uint32_t)p.poseFrame;
	return true;
}

/* The calls of a model that change how it looks: its pose, parts hidden and shown, how far it shows through. */
bool RoomEngine::modelCall(int offset, uint32_t model, const uint32_t *a) {
	if (offset != 0x0C && offset != 0x10 && (offset < 0x30 || offset > 0x48))
		return false;
	for (RoomPerson &p : _people) {
		if (read32(p.obj + kObjModel) != model)
			continue;
		double amount = 0;
		if (offset >= 0x40)
			memcpy(&amount, offset >= 0x44 ? a + 1 : a, sizeof amount);
		switch (offset) {
		case 0x0C:           // pick an animation, -1 none
			p.poseAnim = (int)a[0] < 0 ? 0 : (int)a[0] + 1;
			break;
		case 0x10:           // and pose it at a frame of it
			p.poseFrame = (int)a[0] < 0 ? 0 : (int)a[0];
			p.posedUnder = _world->actors()[p.actor - 1].anim;
			break;
		case 0x30:           // hide a part
			p.partCounts[(int)a[0]]--;
			break;
		case 0x34:           // and show it again
			p.partCounts[(int)a[0]]++;
			break;
		case 0x38:           // the same for all of them
			p.partsCount--;
			break;
		case 0x3C:
			p.partsCount++;
			break;
		case 0x40:           // how far it shows through from now on
			fade(p, amount, 0);
			break;
		case 0x44:           // (ms, how see-through to start): fade from there out of sight
		case 0x48:           // (ms, how see-through to end): come into sight and fade to there
			dissolve(p, offset == 0x44, amount, a[0]);
			break;
		}
		return true;
	}
	return false;
}

/* QGCharacter +0x58 queues (entry point, ms) pairs; with no command to carry out the character goes round them (sub_427340): it takes the
 * entry point's heading, waits, and walks there. A route of one is walked once. */
void RoomEngine::patrol() {
	if (locked() || menuOpen())
		return;
	for (size_t i = 0; i < _people.size(); i++) {
		RoomPerson &p = _people[i];
		if (p.route.empty() || p.hidden || _world->actors()[p.actor - 1].walking)
			continue;
		const Foe *f = foeOf(p.obj);
		if (f && (f->fighting || f->dead || f->action))
			continue;
		const std::pair<int, uint32_t> leg = p.route[p.leg % p.route.size()];
		if (!p.legDueMs) {
			NavPoint pos;
			double heading;
			int region;
			if (_world->nav().getEntryPoint(leg.first, &pos, &heading, &region))
				_world->turnActor(p.actor, heading);
			p.legDueMs = _clock + leg.second + 1;
		} else if (_clock >= p.legDueMs) {
			p.legDueMs = 0;
			p.leg = (p.leg + 1) % p.route.size();
			if (p.route.size() == 1)
				p.route.clear();
			NavPoint pos;
			double heading;
			int region;
			if (_world->walkActor(p.actor, leg.first, 0) && _world->nav().getEntryPoint(leg.first, &pos, &heading, &region)) {
				p.entry = leg.first;
				writeDouble(p.obj + kCharPos, pos.x);   // rooms reading the position see where it is bound for
				writeDouble(p.obj + kCharPos + 8, pos.y);
				writeDouble(p.obj + kCharPos + 16, pos.z);
			} else {
				moveTo(p.obj, leg.first);
			}
		}
	}
}

/// QGCharacter_PlaceAt and QGPlayer_PlaceAt: to an entry point, facing as it does or the other way.
void RoomEngine::placeAt(uint32_t object, int entry, bool turnedBack) {
	moveTo(object, entry);
	NavPoint pos;
	double heading = 0;
	int region;
	if (turnedBack && _world->nav().getEntryPoint(entry, &pos, &heading, &region))
		turnTo(object, heading + 3.14159265358979323846);
}

/* Characters are turned at once; the original turns them over a few frames. Headings are in radians, as the entry points have them. */
void RoomEngine::turnTo(uint32_t object, double heading) {
	RoomPerson *p = personAt(object);
	if (p && heading == heading)          // not a NaN
		_world->turnActor(p->actor, heading);
}

void RoomEngine::face(uint32_t object, uint32_t other) {
	RoomPerson *p = personAt(object);
	double from[3], yaw, to[3];
	if (!p || !other || !_world->actorPlace(p->actor, from, &yaw))
		return;
	const RoomPerson *q = personAt(other);
	if (isHero(other))
		heroPosition(to);
	else if (!q || !_world->actorPlace(q->actor, to, &yaw))
		return;
	if (to[0] != from[0] || to[1] != from[1])
		turnTo(object, atan2(to[1] - from[1], to[0] - from[0]));
}

/*
 * The attitude is the kind a monster is decided by (+0x2EC, set by message 0x11): at 0 nothing is decided for it at all, and only from 4 up does it
 * start a fight by itself (sub_41D750), once it has noticed the hero. Here such a one goes for the hero at once, unless it has a post to keep.
 */
void RoomEngine::setAttitude(uint32_t object, int attitude) {
	Foe *f = foeOf(object);
	if (!f)
		return;
	f->calm = !attitude;
	f->passive = attitude > 0 && attitude < 4;
	const RoomPerson *p = personAt(object);
	const bool keeps = p && p->posted && combat::monsterKind(f->model) != combat::kAreaCaster;   // the dragon pays its post no heed
	if (!attitude)
		f->fighting = false;
	else if (attitude >= 4 && !keeps)
		engage(*f);
}

uint32_t RoomEngine::charCall(VmClassId cls, int offset, uint32_t self, const uint32_t *a, int n) {
	RoomPerson *p = personAt(self);
	if (cls == kVmChar && offset == 0x00 && p) {   // destroyed: it has left or been removed
		removeObject(self);
		return 0;
	}
	if (cls == kVmChar && offset == 0x0C && p) {   // to another entry point, or its back turned to that heading
		placeAt(self, (int)a[1], a[2] != 0);
		return 0;
	}
	if (cls == kVmChar && p && offset == 0x2C && a[0]) {   // search it
		if (Foe *f = foeOf(self))
			search(*f);
		return 0;
	}
	if (cls == kVmChar && p && offset == 0x18 && a[0] == 12) {   // change a word of its record: (word, value, added to it); only Shrink's is
		if (Foe *f = foeOf(self))
			f->monster.shrinks = std::max(0, (int)a[1] + (a[2] & 0xFF ? f->monster.shrinks : 0));
		return 0;
	}
	if (cls == kVmChar && p && (offset == 0x3C || offset == 0x48)) {
		if (Foe *f = foeOf(self)) {
			if (offset == 0x3C) {   // the death screen's line, should it kill the hero
				f->verse = (int)(a[0] & 0xFFFF);
			} else {   // how far to the side it sees, a double; 0 leaves that alone (the second one bears on height)
				double arc;
				memcpy(&arc, a, sizeof arc);
				if (arc != 0)
					f->sightArc = arc;
			}
		}
		return 0;
	}
	if (cls == kVmChar && p && offset == 0x34) {   // how long it waits between its attacks, packed as the times of Time_ApplyJitter are
		if (Foe *f = foeOf(self))
			f->monster.attackSpec = a[0];
		return 0;
	}
	if (cls == kVmChar && p && offset == 0x68 && a[0]) {   // it is to fight without guarding or stepping away (QGCharacter_StandFast)
		if (Foe *f = foeOf(self))
			combat::standFast(f->monster, npcSeqClass(f->model));
		return 0;
	}
	if (cls == kVmChar && p && (offset == 0x50 || offset == 0x54)) {   // forget its post; keep a post(place)
		p->posted = offset == 0x54 && a[0];
		if (p->posted) {   // the place: a heading at +0, a position from +0x10
			p->postYaw = readDouble(a[0]);
			for (int i = 0; i < 3; i++)
				p->post[i] = readDouble(a[0] + 0x10 + 8 * i);
		}
		return 0;
	}
	if (cls == kVmChar && p && offset == 0x58) {   // add a place to its patrol(entry, ms to wait first)
		p->route.push_back(std::make_pair((int)a[0], a[1]));
		return 0;
	}
	if (cls == kVmChar && p && offset == 0x5C) {   // forget the patrol; unless the argument says so, stand where it is
		p->route.clear();
		p->leg = 0;
		p->legDueMs = 0;
		if (!a[0])
			_world->stopActor(p->actor);
		return 0;
	}
	if (cls == kVmChar && p && offset == 0x20)     // the entry point of the leg it is on
		return p->route.empty() ? 0 : (uint32_t)p->route[(p->leg + p->route.size() - 1) % p->route.size()].first;
	if (cls == kVmCharSub && characterQuery(offset, self, a))
		return 0;
	if (cls == kVmCharSub) {
		switch (offset) {
		case 0x38:   // SetMessageTree(tree, noun)
			if (p) {
				p->tree = treeNumber(a[0]) < 0 ? 0 : treeNumber(a[0]);
				p->noun = (int)(a[1] & 0xFFFF);
			}
			return 0;
		case 0xD8: {   // its voice and body stats; the hero's are the hero's own
			return isHero(self) ? _hero : statsOf(p ? p->obj : self);
		}
		case 0x94: {   // turn to a heading, a double
			double heading;
			memcpy(&heading, a, sizeof heading);
			turnTo(self, heading);
			return 0;
		}
		case 0x98:     // turn to face someone
			face(self, a[0]);
			return 0;
		case 0x9C:     // to another entry point, its back to the heading there if asked (the second base's own way of +0x0C)
			if (p)
				placeAt(p->obj, (int)a[0], a[1] != 0);
			return 0;
		case 0xE8:
			setAttitude(self, (int)a[0]);
			return 0;
		case 0xEC: {   // whose side it is on (+0x35C): those on different sides fight, and only side 0 starts on the hero by itself
			Foe *f = foeOf(self);
			if (f)
				f->monster.side = (int)a[0];
			return 0;
		}
		case 0xA0: {   // fight (at the one named, or the nearest)
			Foe *f = foeOf(self);
			if (f)
				engage(*f);
			return 0;
		}
		case 0xA4: {   // stop fighting
			Foe *f = foeOf(self);
			if (f)
				f->fighting = false;
			return 0;
		}
		case 0xE4:     // posture: the block of the resting sequence
			if (p)
				_world->setActorPosture(p->actor, (int)a[0]);
			return 0;
		case 0x108:    // fidget timer: wait and active times
			if (p)
				_world->setActorIdleCycle(p->actor, a[0], a[1], 0, 0);
			return 0;
		default:
			break;
		}
	}
	return ignore(cls, offset / 4, 0);
}

uint32_t RoomEngine::gameCall(int offset, uint32_t self, const uint32_t *a, int n) {
	if (spaceQuery(offset, a))
		return 0;
	switch (offset) {
	case 0x00: { // WorldLookup(room, id): the world's numbers, characters and items, else its pictures
		if (_values.count(a[1]))
			return _values[a[1]];
		for (size_t i = 0; i < _people.size(); i++)
			if (_people[i].id == a[1])
				return _people[i].obj;
		return pictureObject(a[1]);
	}
	case 0x04:   // FindObject(id)
		return findObject(a[0]);
	case 0x14: { // NewQGGraphic(id)
		const uint32_t o = make(kVmGraphic, 0x60);
		write32(o + kObjSecondary, vtable(kVmNodeSub));
		_graphics[o] = _world->newGraphic(a[0]);
		return o;
	}
	case 0x238:   // PlayMovie(number, whenDone)
		_film = (int)a[0];
		_filmDone = a[1];
		return 1;
	case 0x1D8:   // Pay(amount)
		return _inventory.pay((int)a[0]) ? 1 : 0;
	case 0x1DC:   // GetMoney
		return (uint32_t)_inventory.money();
	case 0x1C0: { // NewQGTimer(function, argument)
		const uint32_t o = make(kVmTimer, 0x40);
		const NodeCallback c = {a[0], a[1]};
		_timers[o] = c;
		return o;
	}
	case 0x1C: { // GetEntryPoint(entry, position, orientation, region)
		NavPoint pos;
		double orient = 0;
		int region = 0;
		pos.x = pos.y = pos.z = 0;
		const bool found = _world->nav().getEntryPoint((int)a[0], &pos, &orient, &region);
		if (a[1]) {
			writeDouble(a[1], pos.x);
			writeDouble(a[1] + 8, pos.y);
			writeDouble(a[1] + 16, pos.z);
		}
		if (a[2])
			writeDouble(a[2], orient);
		if (a[3])
			write32(a[3], (uint32_t)region);
		return found ? 1 : 0;
	}
	case 0x20:
		_world->setRegionState((int)a[0], 1);
		return 0;
	case 0x24:
		_world->setRegionState((int)a[0], 0);
		return 0;
	case 0x28:
		_world->setRegionState((int)a[0], -1);
		return 0;
	case 0x2C:   // NewScript, and two subclasses of QGScript with further helpers
		return newScript(kVmScript, a[0]);
	case 0x30:
	case 0x34: {
		const uint32_t s = newScript(offset == 0x30 ? kVmScript2 : kVmScript3, a[0]);
		setScriptActor(s, a[1]);
		return s;
	}
	case 0x38:   // ChangeRoom(destination {room, view, entry}, mode)
		if (a[0]) {
			const RoomExitRequest exit = {(int)read32(a[0]), (int)read32(a[0] + 4), (int)read32(a[0] + 8)};
			_exits.push_back(exit);
		}
		return 0;
	case 0x64:   // puts the caption away (QGTalkMgr_Clear); ours go by themselves
		return 0;
	case 0xB4:   // NewSound(resource, flag)
		return _sounds[a[0]] = newSound(a[0]);
	case 0xB8: {   // how long the a[1] sounds listed at a[0] are
		uint32_t total = 0;
		for (uint32_t i = 0; i < a[1] && i < 64; i++)
			total += soundLength(read32(a[0] + 4 * i));
		return total;
	}
	case 0xC0:   // StartMusic(track, fade in ms, fade out ms)
		startMusic((int)a[0], a[1], a[2]);
		return 0;
	case 0xC4:   // StopMusic(fade ms)
		stopMusic(a[0]);
		return 0;
	case 0xBC: { // GetSound(resource)
		std::map<uint32_t, uint32_t>::const_iterator s = _sounds.find(a[0]);
		if (s != _sounds.end())
			return s->second;
		return gameCall(0xB4, self, a, n);
	}
	case 0xD4:   // NewCharacterD4(id, name, entry, callback)
		return newPerson(a[0], (int)a[0], a[1], (int)a[2], a[3]);
	case 0xD8: { // NewCharacterD8(id, model, name, entry, callback)
		for (size_t i = 0; i < _people.size(); i++)
			if (_people[i].id == a[0]) {
				_people[i].callback = isCode(a[4]) ? a[4] : 0;
				return _people[i].obj;
			}
		return newPerson(a[0], (int)a[1], a[2], (int)a[3], a[4]);
	}
	case 0xDC:   // NewCharacter(model, name, entry, callback)
		return newPerson(_nextId++, (int)a[0], a[1], (int)a[2], a[3]);
	case 0x11C:  // NewMessageTree(number)
		return newMessageTree((int)a[0]);
	case 0x120:
		return newMessageTree(0);
	case 0x124: { // FindMessageNode(tree, noun, verb, cond, seq)
		const QgmTree *t = _client->tree(treeNumber(a[0]));
		if (!t || !qgmFind(*t, (int)(a[1] & 0xFFFF), (int)(a[2] & 0xFFFF), (int)(a[3] & 0xFFFF), (int)(a[4] & 0xFFFF)))
			return 0;
		return make(kVmNull, 0x40);
	}
	case 0x128:  // Say(tree, noun, verb, cond, x)
	case 0x12C:
		speak(a[0], (int)(a[1] & 0xFFFF), (int)(a[2] & 0xFFFF), (int)(a[3] & 0xFFFF), later(0));
		return 0;
	case 0x130: { // SayAs(speaker, tree, noun, verb, cond, seq, node, onDone, context)
		Later l = later(0);
		l.fn = a[7];
		l.a = a[8];
		l.b = a[8];
		speak(a[1], (int)(a[2] & 0xFFFF), (int)(a[3] & 0xFFFF), (int)(a[4] & 0xFFFF), l);
		return 0;
	}
	case 0x134: { // Say(tree, noun, verb, cond, onDone, context, text, ...)
		Later l = later(0);
		l.fn = a[4];
		l.a = a[5];
		l.b = a[5];
		speak(a[0], (int)(a[1] & 0xFFFF), (int)(a[2] & 0xFFFF), (int)(a[3] & 0xFFFF), l);
		return 0;
	}
	case 0x150:  // NewQGPage(text, button, button, button, function, argument): a message box
		return openRoomBox(a);
	case 0x254:  // the tote board of the arena (roomarena.cpp)
		openArena();
		return 0;
	case 0x138: { // NewQGPage(tree, ...)
		const uint32_t o = makeActorLike(kVmPage, 0x400);
		write32(o + kObjSecondary, vtable(kVmNodeSub));
		write32(o + 0x40, vtable(kVmNodeSub));
		_pageTrees[o] = treeNumber(a[0]);
		return o;
	}
	case 0x13C: { // RunDialogPage(page, noun, verb, cond)
		const std::map<uint32_t, int>::const_iterator page = _pageTrees.find(a[0]);
		if (page != _pageTrees.end())
			openMenu(page->second, (int)(a[1] & 0xFFFF), (int)(a[2] & 0xFFFF), (int)(a[3] & 0xFFFF), read32(a[0] + 0x54));
		return 0;
	}
	case 0x184:  // SetRoomContext(tree, ?, function, quiet)
		write32(_game + kGameContextTree, a[0]);
		write32(_game + 0x28, a[1]);
		write32(_game + kGameContextCallback, a[2]);
		_contextTree = treeNumber(a[0]) < 0 ? 0 : treeNumber(a[0]);
		return 0;
	case 0x0C:   // particle, water and light effects: the viewer has the water from tables
	case 0x10:
	case 0x1FC:
	case 0x200:
	case 0x208:
	case 0x20C:
	case 0x210:
	case 0x214:
	case 0x218:
	case 0x21C:
	case 0x220:
	case 0x224:
	case 0x228: {
		const uint32_t o = makeActorLike(kVmEffect, 0x400);
		write32(o + kObjSecondary, vtable(kVmNodeSub));
		write32(o + 0x20, vtable(kVmEmitter));
		roomEffect(o, offset, a);
		return o;
	}
	case 0x22C:  // world objects: rooms hold the address of their second base class
	case 0x230: {
		const uint32_t o = makeActorLike(kVmWorldObject, 0x700);
		write32(o + kObjNested, read32(o + kObjModel));
		return o;
	}
	case 0x10C: {   // NewQGFreeModel(model, entry point, scale as a double)
		double scale;
		memcpy(&scale, a + 2, sizeof scale);
		return newProp((int)a[0], (int)a[1], scale);
	}
	// further factories: pages, interface elements and other objects nothing is done with yet
	case 0x70: {   // NewQGPage(owner, argument): the pack, or for another owner a window on what it keeps
		const uint32_t o = makeActorLike(kVmPage, 0x400);
		write32(o + kObjSecondary, vtable(kVmNodeSub));
		write32(o + 0x40, vtable(kVmNodeSub));
		if (a[0])
			_containers[o] = (int)a[0];
		return o;
	}
	case 0x58:   // open a page
		if (_containers.count(a[0])) {
			_container = a[0];
			_shop = 0;
			_searching = false;
			listContainer();
		}
		return 0;
	case 0x80: {  // NewMenuDlg(buying, owner): a shop window
		const uint32_t o = make(kVmMenuDlg, 0x100);
		const ShopDialog shop = {a[0] != 0, std::vector<Ware>(), 0, 0};
		_shops[o] = shop;
		return o;
	}
	case 0x54:
	case 0x68:
	case 0x6C:
	case 0x74:
	case 0x78:
	case 0x7C:
	case 0x84:
	case 0x88:
	case 0x8C:
	case 0x90:
	case 0x94:
	case 0x98:
	case 0x9C:
	case 0xA0:
	case 0xA4:
	case 0xA8:
	case 0xAC:
	case 0x154:
	case 0x1C4:
	case 0x1F4:
	case 0x234:
	case 0x248:
	case 0x250:
	case 0x284:
	case 0xB0:
	case 0x110:
	case 0x114:
	case 0x118:
	case 0x144: {
		const uint32_t o = makeActorLike(kVmPage, 0x400);
		write32(o + kObjSecondary, vtable(kVmNodeSub));
		write32(o + 0x40, vtable(kVmNodeSub));
		return o;
	}
	case 0x240:   // (character) forget which walk region it is in, after it has been moved
	case 0x244:   // and look it up again if so: the port keeps none
		return 0;
	case 0x104:   // FindSceneItem(item): one lying in the room, if there is one
		for (size_t k = 0; k < _people.size(); k++)
			if (_people[k].item && _people[k].item == (int)a[0] && !_people[k].hidden)
				return _people[k].obj;
		return 0;
	case 0x25C:   // the bank: (function for when it is left, the room's tree, the tree of its labels)
		openBank(a[0], treeNumber(a[1]), treeNumber(a[2]));
		return 0;
	case 0x24C:   // the news board
		openNews();
		return 0;
	case 0x260:   // the bulletin board of the Adventurers' Guild
		openBulletin();
		return 0;
	case 0x258:   // the Thieves' Guild's Chief Thief contest
		openContest();
		return 0;
	case 0x26C:   // a poster of the Science Academy
		openPoster((int)a[0]);
		return 0;
	case 0x270:   // the access panel of the secret laboratory: (function told whether the code was right)
		openKeypad(a[0]);
		return 0;
	case 0x274:   // the science aptitude test
		openQuiz();
		return 0;
	case 0x264:   // the notice at the foot of Science Island; says whether it is business as usual
		return openSign() ? 1 : 0;
	case 0x268:   // the Academy of Science's quiz; answers with what the room calls once it has reacted to an answer
		openAcademy(a[0]);
		return trap(kVmFunction, 1);
	case 0x278:   // the box of the Wizard's Whirl: (function for when it is put away)
		openWhirl(a[0]);
		return 0;
	case 0x27C:   // a help screen
		openHelp((int)a[0]);
		return 0;
	case 0x280:   // the deeds and scores: (function for when the page is put away)
		openDeeds(a[0]);
		return 0;
	case 0x148:   // the hero's gesture, a line and the room's function
		heroGesture(a);
		return 0;
	case 0x1F8:   // show a close-up page(number, picture, the hero's gesture)
		if ((int32_t)a[0] > 0)
			showPage((int)a[0], a[1], later(0));
		return 0;
	default:
		return ignore(kVmGame, offset / 4, 0);
	}
}

uint32_t RoomEngine::scriptCall(int offset, uint32_t self, const uint32_t *a, int n) {
	if (!_scripts.count(self))
		return ignore(kVmScript, offset / 4, 0);
	switch (offset) {
	case 0x00:   // destructor
	case 0x04:
	case 0x10:   // Cancel
		deleteScript(self);
		return 0;
	case 0x08:   // Start
		if (!_scripts[self].started) {
			_scripts[self].started = true;
			_started.push_back(self);
			if (!updateScript(self, 0))
				deleteScript(self);
		}
		return 0;
	case 0x0C:   // the steps that cancel and rewind
		return addAtom(self, a[0], a[1], 0x3A, 0x11);
	case 0x14:
		return addAtom(self, a[0], a[1], 0x3B, a[2]);
	case 0x18:
		return addAtom(self, a[0], a[1], 0x3B, 0, a[2]);
	case 0x24:
		updateScript(self, 0);
		return 0;
	case 0x28:
		_scripts[self].callback = isCode(a[0]) ? a[0] : 0;
		return 0;
	case 0x2C:
		setStatus(a[0], a[1]);
		return 0;
	case 0x30:
		return execute(self, a[0]);
	case 0x38: { // change the timing of the last step
		const uint32_t count = read32(self + 0x34);
		if (count && count <= read32(self + 0x30)) {
			const uint32_t last = _scripts[self].atoms + (count - 1) * kAtomSize;
			write32(last + 0x10, a[0]);
			write32(last + 0x14, a[1]);
			write32(last + 0x1C, a[1]);
		}
		return 0;
	}
	case 0x3C:   // AddAtom
		return addAtom(self, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
	default: {
		bool known;
		const uint32_t atom = helperAtom(self, offset, a, n, &known);
		return known ? atom : ignore(kVmScript, offset / 4, 0);
	}
	}
}
