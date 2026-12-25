/* The command layer: what happens when the player (or a script) issues "verb dobj [prep iobj]".
 * Port of run_command? (0x1B7B0): the command is put in the current-command registers, then offered, in this order, to
 *   mode 1: the handler of the current room, then of the leader (word 0xADEB0) when the acting character (word 0xADE98) is somebody else, then of the
 *           acting character's location when that is not the room;
 *   mode 2: the room's handler again;
 *   the engine-wide special cases (sub_1E110: verbs that need the actor to hold or carry something);
 *   mode 3: the handler of the indirect object's location, mode 4: the indirect object's own handler;
 *   mode 5: the handler of the direct object's location, mode 6: the direct object's own handler;
 *   at last the verb's default handler.
 * The first stage to return non-zero ends the command, and that value is the result.
 * The 637 object handlers and the 78 verb defaults are registered by index; the ones not written yet are simply absent (= "not handled"). */
#ifndef SHANNARA_GAME_H
#define SHANNARA_GAME_H

#include <csetjmp>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <stdint.h>
#include <string>
#include <vector>
#include <functional>

#include "shannara/exeimage.h"
#include "shannara/text.h"
#include "shannara/picregions.h"
#include "shannara/world.h"
#include "legend/messages.h"
#include "legend/font.h"

namespace Shannara {

class Game;

/** An object handler: `mode` is the stage (1..6, see above); returns non-zero when it dealt with the command. */
typedef int (*ObjectHandler)(Game &game, int mode);
/** A verb's default handler. */
typedef int (*VerbHandler)(Game &game);

class Game {
public:
	struct CutEvent {
		enum Kind { Video, Voice, Sound, Delay, Dialog, Pictures, Music, Title };    // (Pictures: a = the first frame's id, b = how many, file "r" = backwards;
		                                                                             //  Music: a = the tune, -1 fades out; Title: picture a, held while the tune plays)
		int y = -1;                        // Video: the row it plays at, from the left edge (the opening's videos)
		std::vector<std::pair<int, int> > cues;   // Video: (frame, sound) pairs
		Kind kind;
		std::string file;      // Video: the file name as the game names it (NNNN.FLC)
		int a, b;              // Video: loops (-1: while the next voice speaks); Voice / Sound: the number (Sound: b = loops); Delay: milliseconds; Dialog: id, flags
	};
	/** `text` builds the sentences (print_obj), `messages` is SHANSTR.DAT, `exe` the user's SHANNARA.EXE (the engine's own strings). */
	Game(GameState &state, Text &text, const Legend::MessageFile &messages, const ExeImage &exe)
	    : _gs(state), _text(text), _messages(messages), _exe(exe), _subject(3), _world(state), _depth(0), _repeat(0), _verb(0), _dobj(0), _iobj(0), _lastVerb(0), _lastDobj(0), _lastIobj(0), _commonCheck(0), sp(0x7F000000u), _stackMem(0x40000) { memset(_cmd, 0, sizeof _cmd); initScratch(); }

	World &world() { return _world; }
	GameState &state() const { return _gs; }

	/** Registers the handler with the 1-based index an object record carries (ObjectRecord::handlerIndex). */
	void setObjectHandler(int index, ObjectHandler fn) { _objectHandlers[index] = fn; }
	void setVerbDefault(int verb, VerbHandler fn) { _verbDefaults[verb] = fn; }
	bool hasVerbDefault(int verb) const { return _verbDefaults.find(verb) != _verbDefaults.end(); }
	/** The engine-wide pre-check between mode 2 and mode 3 (sub_1E110); optional. */
	void setCommonCheck(VerbHandler fn) { _commonCheck = fn; }

	/** run_command?: returns the stage result (0 = nothing handled it, 2 = refused because the same command was repeated from inside a handler). */
	int command(int verb, int dobj, int iobj);

	// the current command (_verb at 0xCD918, the direct object at 0xCD92C, the indirect object at 0xCD924), as handlers see it
	int verb() const { return _verb; }
	int dobj() const { return _dobj; }
	int iobj() const { return _iobj; }

	// ---- text: what handlers print -------------------------------------------------------------------------------------------------------------
	/** print_obj with its flags (form in the low bits, see Text::Flags) for object `obj`; "(null)" where the original returns NULL and printf shows (null). */
	std::string po(uint32 flags, int obj, const char *verb = NULL) {
		std::string s, shown;
		bool ok = _text.printObj(flags, obj, verb, s, &shown);
		if (flags & 0x80) {         // printed at once
			if (!shown.empty())
				_output.push_back(shown);
			return std::string();
		}
		return ok ? s : std::string("(null)");
	}
	/** SHANSTR message (block, index), and a string constant of the exe by address (tables/engine_names.h). */
	std::string msg(int block, int index) const { return _messages.string((size_t)block, (size_t)index); }
	std::string exe(unsigned address) const { return _exe.cstring(address); }
	/** wprintf: `format` with its %s / %d replaced by the arguments in order, then printed. */
	void print(const std::string &format, const std::string &a = std::string(), const std::string &b = std::string(), const std::string &c = std::string(), const std::string &d = std::string(), const std::string &e = std::string(), const std::string &f = std::string(), const std::string &g_ = std::string(), const std::string &h = std::string(), const std::string &i_ = std::string());
	/** A decimal number as printf would show it. */
	static std::string num(int v);
	/** The character the command is about (word 0xCD92C of the original: the speaker whose verbs conjugate: print_obj's subject); the UI sets it before each command. */
	int subject() const { return _subject; }
	void setSubject(int obj) { _subject = obj; }
	Text &text() { return _text; }

	/** The player-visible text a command produced (wprintf calls), in order; the oracle comparison reads this. */
	void say(const std::string &text) { _output.push_back(text); }
	const std::vector<std::string> &output() const { return _output; }
	void clearOutput() { _output.clear(); _dialogMark = 0; conversed = false; }
	/** What was printed after the last conversation was queued. */
	std::string textAfterDialogs() const {
		std::string s;
		for (size_t i = _dialogMark; i < _output.size(); i++)
			s += _output[i];
		return s;
	}
	bool conversed = false;       // a conversation has been shown (with its text) while the command ran

	/** A byte of the original's saved data. */
	int byteAt(uint32 addr) const { const byte *p = _gs.at(addr); return p ? p[0] : 0; }
	/** Game flag n (1-based, the 800 bits at 0xCD8AC). */
	bool flag(int n) const { return _gs.flag(n); }
	int setFlag(int n, bool v) { _gs.setFlag(n, v); return 0; }
	int currentRoom() const { return state().currentRoom(); }
	/** The character who acts (word 0xADE98, Jak at the start) and the leader (word 0xADEB0). */
	int actor() { return (int16_t)rd16(0xADE98); }
	int leader() { return (int16_t)rd16(0xADEB0); }
	// ---- helpers the verbs share (named for what they do; the original's name in brackets) -------------------------------------------------------
	/** [sub_21EEC] How many things `obj` holds in `slot`; none for a room. */
	int childCount(int obj, int slot);
	/** [sub_1C94C] Prints what `obj` holds in `slot` as a list ("a, b and c", every item as print_obj form 0x83), without the party leader when `obj` is a room; returns the count. */
	int listContents(int obj, int slot);
	/** [sub_1B3F0] Whether `obj` may be put into `container`'s `slot`: 2 = the container is inside the object, 1 = over the weight limit, 0 = fits. */
	int canTake(int obj, int container, int slot);
	/** [object_carrier?] The party member carrying `obj` (its location, if that is a member) or 0. */
	int carrier(int obj);
	/** [sub_1B59C] `obj` is directly in `parent` (and in `slot` unless slot < 0). */
	int inSlot(int obj, int parent, int slot);
	/** [add_score?] Adds points and prints "[n point(s)]" (leading space when `space`, a line break after when `lineBreak`). */
	void addScore(int points, int space, int lineBreak);
	/** [sub_1F0E4] The exit of the current room for the direction `dir` (the movement system, not written yet). */
	int goDirection(int dir) { return hookGo ? hookGo(*this, dir) : 0; }
	/** [sub_1F3C0] If `door` is a door of the current room, goes through it (the movement system, not written yet); returns whether it did. */
	int goDoor(int door) { return hookDoor ? hookDoor(*this, door) : 0; }
	/** [update_room_light?] Re-evaluates the room's light (not written yet). */
	void updateRoomLight(int announce) { if (hookLight) hookLight(*this, announce); }
	/** Translated originals (generated handlers) stand in for the movement / light services; unset = the service does nothing. */
	int (*hookGo)(Game &, int) = nullptr;
	/** An object handler that the original's table points at but that is not one of the registered ones (a function with another name): called by its address. */
	int (*hookCall)(Game &, uint32_t, int) = nullptr;
	int (*hookDoor)(Game &, int) = nullptr;
	void (*hookLight)(Game &, int) = nullptr;
	/** [delay?] A pause of the animation timing; the text-only logic ignores it. */
	void delay(int a, int b, int c) { (void)a; (void)b; (void)c; }
	/** [sub_1E110] The checks every verb makes before the objects' own handlers (you must hold what you use ...); registered with setCommonCheck. */
	/** party_has_member?: Jak always, else the object is in the party table (24 entries of 8 bytes from 0xADB84, member in the dword at +4) and inside the party (object 2). */
	int partyHasMember(int obj);
	/** object_move?(obj, parent, slot) */
	int moveObject(int obj, int parent, int slot) { _world.move(obj, parent, slot); return 0; }
	/** call_object_handler?: runs the handler of `obj` (0 / unregistered = 0). */
	int callObjectHandler(int obj, int mode);

	// ---- the original's memory, for the translated handlers (shannara/gen) and the services below ------------------------------------------------
	// Saved variables and object records are the live game state, the command registers (0xCD918 ...) mirror the command being run, everything else reads the
	// exe's initial data and keeps what is written in a side table. Pointers to text are exe addresses, SHANSTR ids (0xF0000000 | block << 16 | index) or handles
	// of strings built at run time (0x80000000 | n).
	uint32_t rd8(uint32_t a);
	uint32_t rd16(uint32_t a) { return rd8(a) | (rd8(a + 1) << 8); }
	uint32_t rd32(uint32_t a);
	void wr8(uint32_t a, uint32_t v);
	uint32_t rdPtr32(uint32_t a) { return rd32(a); }
	void wr16(uint32_t a, uint32_t v) { wr8(a, v & 0xFF); wr8(a + 1, (v >> 8) & 0xFF); }
	void wr32(uint32_t a, uint32_t v) { wr16(a, v & 0xFFFF); wr16(a + 2, v >> 16); }
	/** The text a pointer-like value stands for ("(null)" for 0, as printf shows it). */
	std::string str(uint32_t v);
	uint32_t newString(const std::string &s);
	/** printf with the original's argument passing: `args` are the stack slots after the format. */
	std::string format(const std::string &fmt, uint32_t args);
	/** How often each unwritten engine service was called (see tables/engine_stubs.inc). */
	/** How often each handler (by index) handled a command: which ones matter most to replace. */
	const std::map<int, int> &handlerHits() const { return _handlerHits; }
	const std::map<std::string, int> &stubCalls() const { return _stubCalls; }
	/** The machine stack of the translated code (grows down from 0x7F000000; sp is its top). */
	uint32_t sp;
	/** Forgets what was written outside the saved state (the original's scratch variables); the tests start every command from the same snapshot. */
	void resetScratch() { _scratch.clear(); initScratch(); _strings.clear(); sp = 0x7F000000u; memset(_cmd, 0, sizeof _cmd); memset(&_stackMem[0], 0, _stackMem.size()); _depth = 0; _repeat = 0; _verb = _dobj = _iobj = 0; }
	/** An unwritten engine service: counted and returns 0. A command that keeps calling them (a loop waiting for input that never comes) is abandoned. */
	uint32_t stub(const char *name);

	// engine services in the original's calling shape: the register parameters, then the address of the stack arguments
	uint32_t print_obj(uint32_t s);
	uint32_t wprintf(uint32_t ecx, uint32_t s);
	uint32_t wputchar(uint32_t eax, uint32_t s);
	uint32_t bitset_test(uint32_t eax, uint32_t edx, uint32_t ) { uint16_t n = (uint16_t)edx; return n ? (rd8(eax + (n - 1) / 8) >> ((n - 1) % 8)) & 1 : 0; }
	uint32_t bitset_set(uint32_t eax, uint32_t edx, uint32_t ) { uint16_t n = (uint16_t)edx; if (n) wr8(eax + (n - 1) / 8, rd8(eax + (n - 1) / 8) | (1u << ((n - 1) % 8))); return eax; }
	uint32_t bitset_clear(uint32_t eax, uint32_t edx, uint32_t ) { uint16_t n = (uint16_t)edx; if (n) wr8(eax + (n - 1) / 8, rd8(eax + (n - 1) / 8) & ~(1u << ((n - 1) % 8))); return eax; }
	uint32_t object_has_attr(uint32_t eax, uint32_t edx, uint32_t ) { return _world.hasAttr((int16_t)eax, (int16_t)edx) ? 1 : 0; }
	uint32_t object_set_attr(uint32_t eax, uint32_t edx, uint32_t ) { _world.setAttr((int16_t)eax, (int16_t)edx); return eax; }
	uint32_t object_clear_attr(uint32_t eax, uint32_t edx, uint32_t ) { _world.clearAttr((int16_t)eax, (int16_t)edx); return eax; }
	uint32_t object_parent_is(uint32_t eax, uint32_t edx, uint32_t ) { return _world.location((int16_t)eax) == (int16_t)edx ? 1 : 0; }
	uint32_t object_is_within(uint32_t eax, uint32_t edx, uint32_t ) { return _world.isWithin((int16_t)eax, (int16_t)edx) ? 1 : 0; }
	uint32_t object_move_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ) { _world.move((int16_t)eax, (int16_t)edx, (int)ebx); if (rd16(0xA7E54) == (eax & 0xFFFF)) wr16(0xA7E54, 0); return eax; }   // (what moves leaves the hand: sub_10F70)
	uint32_t run_command_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ) { return (uint32_t)command((int)eax, (int16_t)edx, (int16_t)ebx); }
	uint32_t call_object_handler_(uint32_t eax, uint32_t edx, uint32_t ) { return (uint32_t)callObjectHandler((int16_t)eax, (int)edx); }
	uint32_t object_carrier_(uint32_t eax, uint32_t ) { return (uint32_t)carrier((int16_t)eax); }
	uint32_t party_has_member_(uint32_t eax, uint32_t ) { return (uint32_t)partyHasMember((int16_t)eax); }
	uint32_t add_score_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ) { addScore((int)eax, (int)edx, (int)ebx); return 0; }
	uint32_t object_get_location_(uint32_t eax, uint32_t ) { return (uint32_t)_world.location((int16_t)eax); }
	uint32_t object_get_default_verb_(uint32_t eax, uint32_t ) { return (uint32_t)_world.defaultVerb((int16_t)eax); }
	uint32_t object_set_default_verb_(uint32_t eax, uint32_t edx, uint32_t ) { _world.setDefaultVerb((int16_t)eax, (int)edx); return eax; }
	uint32_t object_get_points_(uint32_t eax, uint32_t ) { return (uint32_t)_world.points((int16_t)eax); }
	uint32_t object_set_points_(uint32_t eax, uint32_t edx, uint32_t ) { _world.setPoints((int16_t)eax, (int)edx); return eax; }
	uint32_t object_get_list_head_(uint32_t eax, uint32_t edx, uint32_t ) { return (uint32_t)_world.listHead((int16_t)eax, (int)edx); }
	uint32_t object_get_next_sibling_(uint32_t eax, uint32_t ) { return (uint32_t)_world.nextSibling((int16_t)eax); }
	uint32_t sprintf_(uint32_t s);
	/** delay_animate?: a pause in the telling. What was printed before it is shown that long (a click cuts it short; 0: until a click) before the rest. */
	uint32_t delay_animate_(uint32_t eax, uint32_t) {
		const int ms = (int32_t)eax < 0 ? -(int32_t)eax : (int32_t)eax;
		if (!(textAfterDialogs().empty() ? record(CutEvent::Delay, ms, 0) : cutRecording && (cutAdd(CutEvent::Delay, "", ms, 0), true)) && !textAfterDialogs().empty()) {
			Dialog d;
			d.id = 0xFFFF;
			d.flags = 0;
			d.pause = ms ? ms : -1;
			queueDialog(d);
		}
		return 0;
	}
	uint32_t delay_(uint32_t eax, uint32_t s) { return delay_animate_(eax, s); }      // (delay?: the same without the animations)
	// the picture regions (window 1 of the original's region library)
	uint32_t init_pic_regions_(uint32_t eax, uint32_t ) { return eax; }
	// the overland map (map.cpp)
	struct MapSprite { uint32_t id; int x, y; };
	std::vector<MapSprite> mapSprites;                    // what the map draws over its picture, in order
	uint32_t _spriteFile = 0;
	bool onMap();
	void mapEvent(uint32_t type, uint32_t key);           // an event for the map's handler
	void mapWalk(int dx, int dy);                         // one step (the compass)
	void mapTick();                                       // time passes: a walk goes on
	void mapClick(int x, int y);
	void mapKey(int code);                  // an arrow or keypad key (0x147..0x151) on the map                          // a click on the map: walk that way
	void mapReload();
	void countPicRegions();
	std::function<bool(uint32_t id, int &w, int &h)> pictureSize;      // of a picture, for the map's edges
	uint32_t send_event_code_(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t s);
	uint32_t get_region_xy_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t s);
	uint32_t move_region_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t s);
	uint32_t get_region_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t s);
	uint32_t sub_7D7D4(uint32_t edx, uint32_t s);
	uint32_t get_window_xy(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t s);
	uint32_t sub_79E98(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t s);
	uint32_t load_palette(uint32_t eax, uint32_t edx, uint32_t s);
	uint32_t sub_786E8(uint32_t eax, uint32_t s);
	uint32_t sub_786F4(uint32_t eax, uint32_t edx, uint32_t s);
	uint32_t gxVirtualDisplay(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t s);
	uint32_t freemem_block(uint32_t) { return 0x1000000; }            // (the map sizes its buffer by the free memory)
	uint32_t sub_68EAC(uint32_t, uint32_t, uint32_t) { return 0; }    // (streams the part of the map in view into the original's buffer)
	uint32_t remove_pic_regions_(uint32_t ) { _picRegions.reset(); countPicRegions(); return 0; }
	uint32_t sub_7D8A4(uint32_t eax, uint32_t ecx, uint32_t ) {      // load the regions of picture eax (file number << 8 | scene)
		(void)ecx;
		if (getenv("SHANNARA_TRACE_PIC")) fprintf(stderr, "load regions of picture %X\n", eax);
		const Legend::RgnFile *f = rgnProvider ? rgnProvider((int)(eax >> 8)) : nullptr;
		if (f && (eax & 0xFF) < f->size())
			_picRegions.load(f->scene(eax & 0xFF));
		countPicRegions();
		return eax;
	}
	uint32_t enable_pic_object_(uint32_t eax, uint32_t ) { _picRegions.enableObject((int16_t)eax); return 0; }
	uint32_t disable_pic_object_(uint32_t eax, uint32_t ) { if (getenv("SHANNARA_TRACE_PIC")) fprintf(stderr, "disable object %d\n", (int16_t)eax); _picRegions.disableObject((int16_t)eax); return 0; }
	uint32_t enable_pic_region_(uint32_t eax, uint32_t ) { _picRegions.enableRegion((int)eax); return eax; }
	uint32_t disable_pic_region_(uint32_t eax, uint32_t ) { if (getenv("SHANNARA_TRACE_PIC")) fprintf(stderr, "disable region %d\n", (int)eax); _picRegions.disableRegion((int)eax); return eax; }
	// The room picture: load_pic puts the base picture (file << 8 | entry), load_pic_in lays an overlay on it (a visible object's picture); drawing is the front end's,
	// which reads roomPicture() / overlays(). The picture object itself (magic 0xA712 at +0, "active" byte at +4) is what the game logic checks.
	uint32_t load_pic(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ) { (void)ebx; wr32(eax, 0xA712); wr8(eax + 4, 1); if (inFight) { _cbPic = edx; return 1; } _roomPic = edx; _overlays.clear(); return 1; }
	// Releasing a picture frees it; what it put on the screen stays there (the dark mirror's scene draws XOR pictures onto it).
	// refresh_room? blanks the picture window of a room with no light (picture 0x32) and loads nothing; its other calls only blank before a new picture
	uint32_t _clear_window(uint32_t, uint32_t, uint32_t) { if (!inFight && rd32(0xCC738) == 0x32) { _roomPic = 0; _overlays.clear(); } return 0; }
	uint32_t clear_pic(uint32_t eax, uint32_t ) { wr8(eax + 4, 0); return eax; }
	uint32_t load_pic_in(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ) { (void)eax; (void)ebx; _overlays.push_back(edx); return 1; }
	// Picture animations: a sequence is `count` consecutive pictures from `first`, shown one after the other (XORed onto the picture); the pictures' own delays pace them.
	// The game only records the requests (load_pic_sequence?, sub_79660 = start, stop_animation, unload_pics); the front end's Animator runs them.
	struct PicSequence {
		uint32_t first, count;
		int dir;                 // 0: forward and loop, +-1: back and forth
		uint32_t delay;          // the wait before the first frame (ms)
	};
	uint32_t load_pic_sequence_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t ) {
		if (_sequences.size() >= 5)
			return 0xFFFFFFFFu;
		PicSequence q;
		q.first = eax;
		q.count = edx;
		q.dir = (int)(int8_t)(uint8_t)ebx;
		q.delay = ecx;
		_sequences.push_back(q);
		_animGeneration++;
		return (uint32_t)_sequences.size() - 1;
	}
	uint32_t sub_79660(uint32_t ) { _animRunning = true; _animGeneration++; return 0; }          // start_animation
	uint32_t stop_animation(uint32_t ) { _animRunning = false; _animGeneration++; return 0; }
	uint32_t unload_pics(uint32_t ) { if (inFight) return 0; _animRunning = false; _sequences.clear(); _animGeneration++; return 0; }
	const std::vector<PicSequence> &sequences() const { return _sequences; }
	bool animationRunning() const { return _animRunning; }
	unsigned animationGeneration() const { return _animGeneration; }
	uint32_t roomPicture() const { return _roomPic; }
	const std::vector<uint32_t> &overlays() const { return _overlays; }
	PictureRegions &picRegions() { return _picRegions; }
	/** The region files by number (SHAN0nn.RGN), set by the front end. */
	const Legend::RgnFile *(*rgnProvider)(int) = nullptr;
	/** Whether refresh_room? (the room entry) runs: the comparison tests leave it off because the unicorn oracle stubs it. */
	bool liveRoomRefresh = false;
	int refreshDepth = 0;
	/** load_string_: the text of a SHANSTR id as bytes in memory (the original's string cache); anything else is already a pointer. */
	uint32_t load_string_(uint32_t eax, uint32_t ecx, uint32_t );
	/** The journal (the table at `_journal_table`, 22-byte records; see journal.cpp): the entry search, marking and page layout the game logic calls. The layout measures text with the journal font
	 *  (SHAN102.FNT), set by the front end. */
	const Legend::Font *journalFont = nullptr;
	uint32_t journal_find_entry_(uint32_t eax, uint32_t );
	uint32_t journal_add_entry_(uint32_t eax, uint32_t ecx, uint32_t s);
	uint32_t journal_add_entries_(uint32_t ecx, uint32_t s);
	void journalMark(int id);
	/** The journal as the original keeps it, in a file of its own beside a savegame (the table is not part of the saved state): for each record the id, the
	 * four links and the seen bit, up to and including the record with id 0xFFFF. loadJournal lays the pages out again (sub_75788); false if `data` is short. */
	std::vector<byte> saveJournal();
	bool loadJournal(const std::vector<byte> &data);
	int journalRender(int idx, int page, uint32_t pen);
	int journalHeight(const std::string &text) const;
	/** A note the player wrote (sub_75C14): a record of its own under "Player Notes" (entry 0E7h). Returns its page, 0 if it cannot be added. */
	int journalAddNote(const std::string &text);
	/** Find (sub_75480 and the arrows): the next record in direction `dir` from `from` that the player has seen and whose text holds `what`, whatever the case; 0 for none. */
	int journalSearch(const std::string &what, int from, int dir);
	/** The page a record stands on, 0 if it has none. */
	int journalPageOf(int idx) { return idx ? (int)(rd16(journalRec(idx) + 18) >> 2) : 0; }
	uint32_t journalRec(int idx) { return rd32(0xC6688) + (uint32_t)idx * 22u; }
	/* The books read with the journal's viewer. A book's descriptor (kJournalBook is the journal's): word 0 the picture of the open book, 0x16 its table of entries. */
	static const uint32_t kJournalBook = 0xC9260;
	uint32_t sub_750A8(uint32_t eax, uint32_t s);        // the book the journal routines work on from here on
	uint32_t sub_73D1C(uint32_t ebx, uint32_t ecx, uint32_t s);   // show that book to the player
	uint32_t bookOpened = 0;                             // the descriptor of the book a command asked to have shown (the front end takes it)
	/** The room music (the original's AIL sequences): `music` is the front end's player; play_music_entry_ / set_room_music_ choose the tune from the game's tables (see music.cpp). */
	struct MusicHost {
		virtual ~MusicHost() {}
		virtual void play(int track) = 0;
		virtual void stop() = 0;
		virtual bool playing() = 0;
		virtual void setVolume(int) {}                        // 0..10
		/** The tune dies away over a second (fade_music); one asked for meanwhile follows it. */
		virtual void fadeOut() { stop(); }
	};
	MusicHost *music = nullptr;
	uint32_t _musicRand = 12345;
	/** Speech and sound effects are numbered recordings (NNNN.mp3 in this release); the front end plays them. A voice does not block here: the dialog is shown at once. */
	struct SoundHost {
		virtual ~SoundHost() {}
		virtual void playSound(int id, int loops) = 0;       // loops 0 = forever
		virtual void stopSound(int id) = 0;                   // -1: all
		virtual bool soundPlaying(int id) = 0;
		virtual void setSoundVolume(int id, int vol) = 0;    // 0..127
		virtual void playVoice(int id) = 0;
		virtual bool voicePlaying() { return false; }        // (the portrait's mouth moves meanwhile)
	};
	SoundHost *sound = nullptr;
	/** The player's choices in the Music/Voice dialog of the disk menu (options_dialog?, see music.cpp). */
	bool musicOn = true, soundOn = true, voiceOn = true;
	int musicVolume = 10;                                    // 0..10
	void effect(int id, int loops) { if (soundOn && sound) sound->playSound(id, loops); }
	void voice(int id) { if (voiceOn && sound) sound->playVoice(id); }
	uint32_t options_dialog_(uint32_t argp = 0);
	/** tutorial_start?: the front end plays the recording (shannara/tutorial.h). */
	uint32_t tutorial_start_(uint32_t, uint32_t, uint32_t = 0) { hostRequest = kTutorial; return 0; }
	uint32_t make_sound(uint32_t eax, uint32_t edx, uint32_t, uint32_t) { if (!record(CutEvent::Sound, (int16_t)eax, (int)edx)) effect((int16_t)eax, (int)edx); return 0; }
	uint32_t make_voice_(uint32_t eax, uint32_t, uint32_t) { if (!record(CutEvent::Voice, (uint16_t)eax, 0)) voice((uint16_t)eax); return 0; }
	/** Takes the event into the video being recorded, or behind the animation just queued, so that it comes in its turn. */
	bool record(CutEvent::Kind k, int a, int b) {
		if (cutRecording)
			cutAdd(k, "", a, b);
		else if (!_dialogs.empty() && !_dialogs.back().cut.empty() && textAfterDialogs().empty()) {
			CutEvent e; e.kind = k; e.a = a; e.b = b;
			_dialogs.back().cut.push_back(e);
		} else
			return false;
		return true;
	}
	/** An animation a handler plays outside a video: queued with the conversations, after what was printed so far. (A fight draws its own.) */
	void animation(CutEvent::Kind k, const std::string &file, int a, int b) {
		CutEvent e; e.kind = k; e.file = file; e.a = a; e.b = b;
		if (cutRecording)
			cutEvents.push_back(e);
		else if (!inFight) {
			Dialog d;
			d.id = 0xFFFF;
			d.flags = 0;
			d.cut.push_back(e);
			queueDialog(d);
		}
	}
	/** sub_790F4: `ebx` full-screen frames from picture `edx`, one after another on the screen. */
	uint32_t sub_790F4(uint32_t, uint32_t edx, uint32_t ebx, uint32_t) { if ((int32_t)ebx > 0 && ebx < 256) animation(CutEvent::Pictures, "", (int)edx, (int)ebx); return 0; }
	/** sub_791F4: `edx` pictures from `eax`, forwards or (bl) backwards. */
	uint32_t sub_791F4(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t, uint32_t) { if ((int32_t)edx > 0 && edx < 256) animation(CutEvent::Pictures, (ebx & 0xFF) ? "r" : "", (int)eax, (int)edx); return 0; }
	uint32_t voice_on(uint32_t) { return voiceOn && sound ? 1 : 0; }
	uint32_t strstr_(uint32_t eax, uint32_t edx, uint32_t) {
		const size_t at = str(eax).find(str(edx));
		return at == std::string::npos ? 0 : eax + (uint32_t)at;
	}
	uint32_t sub_15C24(uint32_t eax, uint32_t edx, uint32_t s);          // the fights' hook (combat.cpp)
	uint32_t stop_sound(uint32_t eax, uint32_t) { if (!cutRecording && sound) sound->stopSound((int16_t)eax); return 0; }
	uint32_t sub_77AE4(uint32_t eax, uint32_t) { return !cutRecording && sound && sound->soundPlaying((int16_t)eax) ? 1 : 0; }
	uint32_t stop_music(uint32_t, uint32_t) { if (music) music->fadeOut(); return 0; }
	uint32_t update_music_volume(uint32_t eax, uint32_t edx, uint32_t) { if (sound) sound->setSoundVolume((int16_t)eax, (int)edx); return 0; }
	uint32_t play_music_entry_(uint32_t eax, uint32_t edx, uint32_t s);
	uint32_t set_room_music_(uint32_t eax, uint32_t s);
	uint32_t musicRecord(int32_t id);
	/** Called by the front end now and then: a tune that ended frees the slot, and the tune that waited starts. */
	void musicTick();
	/** Cutscenes (play_cutscene?, see cutscene.cpp): the translated script runs at once and records what plays - videos, voices, effects, pauses, conversations - for the front end. */
	bool cutRecording = false;
	std::vector<CutEvent> cutEvents;
	void cutAdd(CutEvent::Kind k, const std::string &f, int a, int b) { CutEvent e; e.kind = k; e.file = f; e.a = a; e.b = b; cutEvents.push_back(e); }
	uint32_t play_cutscene_(uint32_t eax, uint32_t ecx, uint32_t s);
	// The two-way choices inside a cutscene (a vision: up or down, then left or right). The front end plays what has been recorded so far, waits for the
	// pick and returns it: mode 1 gives 1 (up) or 2 (down), mode 2 gives 3 (left) or 4 (right). Without a front end the first is taken.
	std::function<int(int mode)> cutChoice;
	uint32_t sub_286C8(uint32_t eax, uint32_t s);
	// combat (shannara/combat.cpp)
	uint32_t start_encounter_(uint32_t eax, uint32_t s);
	uint32_t rand_(uint32_t edx, uint32_t s);
	uint32_t new_pointer(uint32_t eax, uint32_t ecx, uint32_t s);
	uint32_t kill_pointer(uint32_t eax, uint32_t s);
	uint32_t _heapTop = 0x7D000000u;
	uint32_t msleep(uint32_t eax, uint32_t ebx, uint32_t s);
	uint32_t get_clock(uint32_t ebx, uint32_t s);
	uint32_t get_event(uint32_t eax, uint32_t edx, uint32_t s);
	uint32_t sub_8447C(uint32_t eax, uint32_t edx, uint32_t s);
	uint32_t sub_84688(uint32_t eax, uint32_t edx, uint32_t s);
	uint32_t sub_84590(uint32_t eax, uint32_t s);
	std::function<uint32_t(const std::string &)> animFrames;   // the number of frames of an animation file (NNNN.FLC or a .Q name; 0: unknown)
	uint32_t q_open(uint32_t eax, uint32_t edx, uint32_t s);
	uint32_t q_load(uint32_t s);
	uint32_t q_close(uint32_t s);
	uint32_t sub_850DC(uint32_t edx, uint32_t ebx, uint32_t s);       // shows the Q video's frame in the rectangle at ebx
	uint32_t drawFlic(uint32_t state, uint32_t rect);                 // sub_23320: the same for the FLC player at `state`
	// The combat screen: the translated code's drawing calls (tools/gen_combat.py renames them to these); a host draws them
	struct Dialog {
		uint32_t id, flags;
		bool single = false;          // the chain of lines after it has been walked already
		int pause = 0;                // not a spoken line: `before` stays up this long (ms; -1: until a click), then the next comes (delay_animate?)
		std::string before;           // what was printed between the conversation queued before and this one
		std::vector<CutEvent> cut;    // not a spoken line: an animation a handler plays, with the sounds and pauses that follow it
	};
	struct CombatHost {
		virtual ~CombatHost() {}
		virtual void picture(uint32_t id, int x, int y) = 0;                 // picture id (file << 8 | entry) at offset x, y
		virtual void rect(int x1, int y1, int x2, int y2, int color, bool fill) = 0;
		/** Frame `frame` (from 1) of an animation file (NNNN.FLC or .Q) in the rectangle x1,y1..x2,y2: the top left part of the video. */
		virtual void video(const std::string &file, int frame, int x1, int y1, int x2, int y2) { (void)file; (void)frame; (void)x1; (void)y1; (void)x2; (void)y2; }
		/** A conversation's lines during the fight (the queued show_dialog_ calls): show them and wait. */
		virtual void say(const std::vector<Dialog> &lines) { (void)lines; }
		virtual void begin() {}                                              // a fight starts ...
		virtual void end() {}                                                // ... and ends
		virtual void pump(uint32_t ms) { (void)ms; }                        // the code waits ms (0: looks for a key): show the screen, feed input
	};
	CombatHost *combatHost = NULL;
	uint32_t set_offsets_(uint32_t eax, uint32_t edx, uint32_t s);
	uint32_t display_pic(uint32_t eax, uint32_t s);
	uint32_t gxSaveColors(uint32_t eax, uint32_t edx, uint32_t s);
	uint32_t gxDirtyDisplay(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t s);
	uint32_t send_event_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t s);
	uint32_t _cbPic = 0, _cbColor = 0;
	bool inFight = false;
	int _cbX = 0, _cbY = 0;
	struct Anim { std::string file; int frame = 0; };
	Anim _qAnim;                             // the open Q video ...
	std::map<uint32_t, Anim> _flics;         // ... and FLC players, by the address of their state
	std::string readName(uint32_t addr);
	std::string readText(uint32_t addr);     // the same without the length limit of a name
	/** The front end's choice box: returns 1..items.size() (the last item is the way out). Without one, the last is taken. */
	std::function<int(const std::string &title, const std::vector<std::string> &items)> chooser;
	uint32_t fightsStarted = 0, lastFight = 0;         // for tools
	bool restoreWanted = false;                          // the player chose to restore after a lost fight: the front end loads
	// What the menus asked of the front end (it takes and clears it); saving and restoring are the front end's.
	enum HostRequest { kNoRequest, kSave, kRestore, kRestart, kQuit, kUndo, kTutorial };
	HostRequest hostRequest = kNoRequest;
	std::function<bool()> undoLoad;                     // puts back the state from before the last command (false: there is none)
	uint32_t load_game_(uint32_t eax, uint32_t);        // load_game?(1 new game, 2 restore, 3 undo)
	uint32_t save_game_(uint32_t eax, uint32_t ecx, uint32_t);
	uint32_t sub_254F4(uint32_t);                       // quit
	uint32_t gameOver(uint32_t eax);                    // game_over_screen?: new game, restore, undo or quit
	void speakQueued();
	bool gameOverShown = false;                         // (while its question is up: the screen is the game-over picture)
	uint32_t choose(uint32_t title, uint32_t list);     // choice_dialog?(title, a list of string pointers ended by an empty one)
	uint32_t showHelp(uint32_t id);                     // show_help_page?(string id): the page's text in a box
	uint32_t autoKey = 0;                    // the key pressed when none is queued (the headless fight: 'a' = attack)
	std::vector<uint32_t> combatKeys;        // what the player pressed during the fight (get_event)
	/** A click during the fight, handed to get_event as a mouse event (the buttons and the monsters are found by position). */
	void combatClick(int x, int y) { combatKeys.push_back(0x80000000u | ((uint32_t)x << 12) | (uint32_t)y); }
	uint32_t fightStepLimit = 200000;        // waits after which a fight nobody finishes is ended
	uint32_t _fightSteps = 0, _combatRand = 777, _clockMs = 0, _randCalls = 0, _eventCalls = 0;
	uint32_t video_open_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t s);
	uint32_t video_play_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t s);
	uint32_t video_close_(uint32_t, uint32_t) { return 0; }
	std::string _curVideo;
	/** show_dialog_: a character speaks (dialog id, flags). The original blocks until the player clicks; here the dialog is queued for the front end. */
	uint32_t show_dialog_(uint32_t eax, uint32_t edx, uint32_t s);
	void runConversation(uint32_t id, uint32_t speaker);
	uint32_t nextDialog(uint32_t next);
	/** A line of a conversation's topic menu: what can be said, and whether it has been said before. */
	struct Topic {
		std::string text;
		bool said;
	};
	/** Conversations as the original runs them: the front end shows the lines so far (one at a time), then the topics, and answers with the chosen one's index. With
	 *  no hook (the tests) show_dialog_ only queues the line it was called with. */
	std::function<int(const std::vector<Dialog> &lines, const std::vector<Topic> &topics)> converse;
	const std::vector<Dialog> &dialogs() const { return _dialogs; }
	void clearDialogs() { _dialogs.clear(); }
	/** The OBJECT.DAT pool (what load_object_dat? loads at 0xCD9D0): the translated name routines read it. */
	void setNamePool(const std::vector<byte> &pool) { _namePool = pool; }
	// the C runtime the original links in (Watcom register calls), run on the engine's memory
	uint32_t memmove_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ) { std::string t; for (uint32_t i = 0; i < ebx; i++) t += (char)rd8(edx + i); for (uint32_t i = 0; i < ebx; i++) wr8(eax + i, (uint8_t)t[i]); return eax; }
	uint32_t memset_(uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ) { for (uint32_t i = 0; i < ebx; i++) wr8(eax + i, edx & 0xFF); return eax; }
	uint32_t strcmp_(uint32_t eax, uint32_t edx, uint32_t ) { for (uint32_t i = 0;; i++) { uint32_t a = rd8(eax + i), b = rd8(edx + i); if (a != b) return a < b ? (uint32_t)-1 : 1u; if (!a) return 0; } }
	uint32_t toupper_(uint32_t eax, uint32_t ) { return (eax >= 'a' && eax <= 'z') ? eax - 32 : eax; }
	uint32_t tolower_(uint32_t eax, uint32_t ) { return (eax >= 'A' && eax <= 'Z') ? eax + 32 : eax; }
#define HAVE_sprintf_
#define HAVE_delay_
#define HAVE_play_cutscene_
#define HAVE_sub_286C8
#define HAVE_video_open_
#define HAVE_video_play_
#define HAVE_video_close_
#define HAVE_start_encounter_
#define HAVE_rand_
#define HAVE_q_open
#define HAVE_q_load
#define HAVE_q_close
#define HAVE_sub_850DC
#define HAVE_set_offsets_
#define HAVE_display_pic
#define HAVE_gxSaveColors
#define HAVE_gxDirtyDisplay
#define HAVE_send_event_
#define HAVE_load_game_
#define HAVE_save_game_
#define HAVE_sub_254F4
#define HAVE_gameOver
#define HAVE_sub_8447C
#define HAVE_sub_84688
#define HAVE_sub_84590
#define HAVE_new_pointer
#define HAVE_kill_pointer
#define HAVE_msleep
#define HAVE_get_clock
#define HAVE_get_event
#define HAVE_init_pic_regions_
#define HAVE_memmove_
#define HAVE_memset_
#define HAVE_strcmp_
#define HAVE_toupper_
#define HAVE_tolower_
#define HAVE_load_string_
#define HAVE_choose
#define HAVE_showHelp
#define HAVE_show_dialog_
#define HAVE_make_sound
#define HAVE_make_voice_
#define HAVE_stop_sound
#define HAVE_sub_77AE4
#define HAVE_update_music_volume
#define HAVE_stop_music
#define HAVE_play_music_entry_
#define HAVE_options_dialog_
#define HAVE_delay_animate_
#define HAVE_sub_790F4
#define HAVE_sub_791F4
#define HAVE_voice_on
#define HAVE_strstr_
#define HAVE_sub_15C24
#define HAVE_tutorial_start_
#define HAVE_set_room_music_
#define HAVE_journal_find_entry_
#define HAVE_sub_750A8
#define HAVE_sub_73D1C
#define HAVE_journal_add_entry_
#define HAVE_journal_add_entries_
#define HAVE_load_pic
#define HAVE_clear_pic
#define HAVE__clear_window
#define HAVE_load_pic_in
#define HAVE_load_pic_sequence_
#define HAVE_sub_79660
#define HAVE_stop_animation
#define HAVE_unload_pics
#define HAVE_remove_pic_regions_
#define HAVE_sub_7D8A4
#define HAVE_send_event_code_
#define HAVE_get_region_xy_
#define HAVE_move_region_
#define HAVE_get_region_
#define HAVE_sub_7D7D4
#define HAVE_get_window_xy
#define HAVE_sub_79E98
#define HAVE_load_palette
#define HAVE_sub_786E8
#define HAVE_sub_786F4
#define HAVE_gxVirtualDisplay
#define HAVE_sub_68EAC
#define HAVE_freemem_block
#define HAVE_enable_pic_object_
#define HAVE_disable_pic_object_
#define HAVE_enable_pic_region_
#define HAVE_disable_pic_region_
#define HAVE_print_obj
#define HAVE_wprintf
#define HAVE_wputchar
#define HAVE_bitset_test
#define HAVE_bitset_set
#define HAVE_bitset_clear
#define HAVE_object_has_attr
#define HAVE_object_set_attr
#define HAVE_object_clear_attr
#define HAVE_object_parent_is
#define HAVE_object_is_within
#define HAVE_object_move_
#define HAVE_run_command_
#define HAVE_call_object_handler_
#define HAVE_object_carrier_
#define HAVE_party_has_member_
#define HAVE_add_score_
#define HAVE_object_get_location_
#define HAVE_object_get_default_verb_
#define HAVE_object_set_default_verb_
#define HAVE_object_get_points_
#define HAVE_object_set_points_
#define HAVE_object_get_list_head_
#define HAVE_hasVerbDefault
#define HAVE_object_get_next_sibling_
#include "shannara/tables/engine_stubs.inc"

private:
	int word(uint32 addr) const { const byte *p = _gs.at(addr); return p ? p[0] | (p[1] << 8) : 0; }
	GameState &_gs;
	Text &_text;
	const Legend::MessageFile &_messages;
	const ExeImage &_exe;
	int _subject;
	World _world;
	int _depth, _repeat, _verb, _dobj, _iobj, _lastVerb, _lastDobj, _lastIobj;
	std::map<int, ObjectHandler> _objectHandlers;
	std::map<int, VerbHandler> _verbDefaults;
	VerbHandler _commonCheck;
	std::vector<std::string> _notes;          // the player's journal notes (handles 0x88000000 | n)
	void journalNoteRecord(int idx, const std::string &text);
	std::vector<std::string> _output;
	std::map<uint32_t, byte> _scratch;
	std::vector<std::string> _strings;
	std::map<std::string, int> _stubCalls;
	PictureRegions _picRegions;
	std::vector<Dialog> _dialogs;
	size_t _dialogMark = 0;       // how much of the output the queued conversations account for
	void queueDialog(Dialog d) {  // the printed text keeps its place among the spoken lines
		d.before = textAfterDialogs();
		_dialogMark = _output.size();
		_dialogs.push_back(d);
	}
	std::vector<PicSequence> _sequences;
	bool _animRunning = false;
	unsigned _animGeneration = 0;
	uint32_t _textRing = 0;
	std::vector<byte> _namePool;
	uint32_t _roomPic = 0;
	std::vector<uint32_t> _overlays;
	std::map<int, int> _handlerHits;
	/** The acting character and the leader (words 0xADE98 / 0xADEB0) are set by the original's start-up code, outside the saved regions: Jak. */
	void initScratch() { _scratch[0xADE98] = 3; _scratch[0xADEB0] = 3; }
	byte _cmd[0x40];
	jmp_buf _abort;
	int _stubBudget;
	std::vector<byte> _stackMem;
	std::vector<uint32_t> _recStart;     // original address of every object record (from the exe's object table), see runtime.cpp
	byte *recordByte(uint32_t addr);
	uint32_t _recLo = 0, _recHi = 0;          // the address range the object records lie in
	void cmdOut();
	void cmdIn();
};

} // namespace Shannara

#endif
