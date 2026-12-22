/* Yendor1::Shared runtime: the routines every Chapter 1 program carries its own copy of (SW.EXE's file record API, tile cache,
 * input polling, string drawing, tick delays; fingerprints show the copies are instruction-identical, see docs1/program-graph.md).
 * The names follow the SW.EXE disassembly (sw.idb). Platform services (keys, time, speaker) come in through System. */

#ifndef YENDOR1_SHARED_RUNTIME_H
#define YENDOR1_SHARED_RUNTIME_H

#include "data/Tiles.h"
#include "shared/Blob.h"
#include "shared/Types.h"
#include "vid/Video.h"

#include <stdio.h>
#include <string>
#include <vector>

namespace Yendor1 {
namespace Shared {

/** Thrown by a platform's pump() when the player closes the game: it unwinds every program and the shell at once, so nothing after
 *  the point of closing runs or writes to the party files (returning false only asks each wait to give up, and the code after the
 *  wait carries on). The tests' doubles return false instead. */
struct QuitRequested {};

/** What the runtime needs from the platform (SDL host, ScummVM backend, or a scripted test double). */
class System {
public:
	System() : _timerLast(0), _timerPending(0), _timerSeen(false) {}
	virtual ~System() {}
	/** Let the platform process events (window, mouse, keyboard). Returns false to quit. */
	virtual bool pump() = 0;
	/** DOS INT 21h/06h style key byte, or -1. Extended keys arrive as 0 followed by the scan code. */
	virtual int pollKey() = 0;
	/** The poll a translated program makes: the `sinceCall`-th (from 0) INT 21h/06h of the program since its last driver call. Real
	 *  systems just answer pollKey(); the tests of the translated programs use the count to give a key at the poll the original read it. */
	virtual int pollKeyFor(uint64_t sinceCall) { (void)sinceCall; return pollKey(); }
	/** The `n`-th BIOS tick read (INT 1Ah) of a translated program; real systems answer ticks(). */
	virtual uint32 ticksFor(uint64_t n) { (void)n; return ticks(); }
	/** How many times VIDP16.DRV's timer handler counted ES:684h down since the last poll of a translated program (the idle animations of PROG10
	 *  wait for it; in the original it is every fifth BIOS tick). Real systems answer from ticks(); the tests give them at the poll the original had
	 *  them (the I lines of the reference's events). */
	virtual int timerTicksFor(uint64_t sinceCall) {
		(void)sinceCall;
		const uint32 t = ticks();
		if (!_timerSeen) {
			_timerSeen = true;
			_timerLast = t;
		}
		_timerPending += t - _timerLast;                // the handler counts ES:684h down on every fifth tick (3.6 times a second: measured)
		_timerLast = t;
		const int n = (int)(_timerPending / 5);
		_timerPending %= 5;
		return n;
	}
	/** The launcher is about to run / has finished a program (`generated`: the translation of the exe rather than a hand port). */
	virtual void programStarted(int program, bool generated) { (void)program; (void)generated; }
	virtual void programEnded() {}
	/** The mouse buttons held now (INT 33h AX=3, BX): bit 0 left, bit 1 right. */
	virtual int mouseButtons() { return 0; }
	/** The same for a translated program: the `sinceCall`-th input poll (INT 21h/06h or 33h) since its last driver call. */
	virtual int mouseButtonsFor(uint64_t sinceCall) { (void)sinceCall; return mouseButtons(); }
	/** Discard any pending key presses (DOS INT 21h/AH=0Ch). */
	virtual void flushKeys() = 0;
	/** BIOS clock ticks (18.2 per second) since start. */
	virtual uint32 ticks() = 0;
	/** The DOS clock (INT 21h/2Ch DX): seconds in the high byte, hundredths in the low byte. The game's random generator seeds itself
	 *  from it. The default derives it from ticks(). */
	virtual uint16 dosClock() {
		const uint32 t = ticks();
		return (uint16)((((t * 10 / 182) % 60) << 8) | ((t * 1000 / 182) % 100));
	}
	/** The DOS text screen, which PROG0 uses for its party list (INT 10h): write a string at a text cell (80x25) ... */
	virtual void textOut(int col, int row, const char *s) { (void)col; (void)row; (void)s; }
	/** ... and read a line typed by the player (INT 21h/0Ah); "" when the platform has none. */
	virtual std::string readLine() { return std::string(); }
	/** Give the CPU back for a moment (busy-wait loops call this). */
	virtual void idle() = 0;
	/** PC speaker tone (frequency in Hz) or silence (0). */
	virtual void speaker(uint16 hz) = 0;
	/** SW.EXE's detectCpuClass result: 0x88 (8088), 0x186, 0x286 or 0x386. Selects the busy-wait counts programs use. */
	virtual uint16 cpuClass() = 0;

protected:
	uint32 _timerLast, _timerPending;
	bool _timerSeen;
};

/** One of the game's data files: a flat array of fixed-size records (SW.EXE's file descriptor). */
class RecordFile {
public:
	RecordFile();
	~RecordFile();

	/** fileOpen: returns false (and counts an error) when the file cannot be opened. */
	bool open(const char *path, uint16 recordSize, bool writable);
	void close();
	bool isOpen() const { return _f != 0; }
	uint16 recordSize() const { return _recordSize; }

	// fileSeekRecord / fileReadRecord / fileWriteRecord: `record` is the 16-bit record number
	bool read(uint16 record, byte *buf);
	bool write(uint16 record, const byte *buf);
	/** Number of whole records in the file. */
	uint32 recordCount() const;

private:
	RecordFile(const RecordFile &);
	RecordFile &operator=(const RecordFile &);
	FILE *_f;
	uint16 _recordSize;
};

/** The result of one pollInput: what kind of event and the key/scan byte (SW.EXE: ctx+2Ch and byte ds:0EDFh). */
struct InputEvent {
	enum Source { None = 0, Key = 1, Extended = 2, LeftClick = 3, RightClick = 4 };
	byte source;
	byte code;      ///< ASCII (letters upper-cased), scan code for Extended, 0Dh for clicks
	InputEvent() : source(None), code(0) {}
};

class Runtime {
public:
	Runtime(Vid::Video &video, System &system);

	Vid::Video &video;
	System &system;

	/**
	 * The bytes of the video context block (ES) above the driver's own fields (offset 40h on) that the programs use to hand the game state
	 * to each other: the encounter PROG4 starts a fight with (ES:914h/916h), the flags (912h), the party's marker pointers. The original keeps
	 * the block in memory owned by SW.EXE, so it outlives every child; a translated program (Machine16) maps its ES:40h.. onto this.
	 */
	byte ctxShared[0x1000];

	/**
	 * The driver's tile store (ES:0..7, the slot table and the slots' picture buffers) belongs to the resident driver in the original, so the
	 * tiles a program has cached are there for the next one -- PROG15 draws the picture tiles PROG4 composed (file 0Fh), which exist nowhere
	 * else. A Machine16 takes the store when it starts and hands it back when it ends or starts a child (Machine16::acquireTileStore).
	 */
	std::vector<byte> tileStoreBlocks[3];
	byte tileStoreCtx[8];
	bool tileStoreReady;
	/** Build the store in its start state (the constructor does it). */
	void initTileStore();

	/** The game directory (FILE0n.16 etc.). */
	bool openGameFiles(const char *gameDir);
	/** The directory given to openGameFiles (programs read their texts from the original executables there). */
	const std::string &dataDir() const { return _dataDir; }
	/** Where CURRGAME\ (the working copy of the party, NPC and area files) lives; the game directory unless the shell says otherwise. */
	const std::string &workDir() const { return _workDir.empty() ? _dataDir : _workDir; }
	void setWorkDir(const std::string &dir) { _workDir = dir; }
	Data::TileFile tiles[Data::kTileFileCount];

	// ---- input (pollInput, waitInput) ----
	/** Poll the keyboard and the mouse button flags once; clicks become Enter. Also refreshes the cursor. */
	InputEvent pollInput();
	/** Block until pollInput returns an event (or the platform asks to quit, then returns None). */
	InputEvent waitInput();
	/** The result of the most recent pollInput (the original's byte_12DE6 / ctx+2Ch pair). */
	InputEvent last;
	/** Write a command for the palette helper (VIDP16) into the driver's mailbox: waits until the previous one was taken. */
	void sendPaletteCommand(byte command);
	/** The palette records the shell loads from FILE00.PAL (17 bytes each: 16 EGA registers and the overscan) that commands 1..4 select. */
	const byte *paletteRecord(int n);

	// ---- text (drawString, drawStringLines) ----
	/** Draw an ASCIZ string at ctx text cell (textCol, textRow) with the mouse hidden; the cell position is restored afterwards. */
	void drawString(const char *s);
	/** Draw `count` consecutive strings, one per text row, starting at the current cell. `strings` points at an array of char*. */
	void drawStringLines(const char *const *strings, int count);

	// ---- time ----
	/** delayTicks: wait `n` BIOS ticks. */
	void delayTicks(uint16 n);

	// ---- tiles (tileOp) ----
	/** tileOp AL=1: draw tile (file, index) at (ctx.x1, ctx.y1) on the current draw page. Returns false if the tile does not exist. */
	bool drawTile(byte file, uint16 index);
	/** tileOp AL=5: drop the cached copy of tile (file, index) (the party strip does so after storing a portrait tile in BATPIC.DAT). */
	void dropTile(byte file, uint16 index);
	/** Draw `count` consecutive tiles left to right, advancing ctx.x1 by 32 each (drawTileRun). */
	void drawTileRun(byte file, uint16 firstIndex, int count);

	/** The tile "file" that is not a FILE0n.16: the party portraits in CURRGAME\BATPIC.DAT. */
	enum { kBatpicFile = 7 };
	bool readBatpic(uint16 record, byte *tile512);
	bool writeBatpic(uint16 record, const byte *tile512);

	// ---- driver shortcuts ----
	void vid(byte ah, byte al = 0) { video.call(ah, al); }

private:
	int pickTileSlot();
	byte _palRec[4][17];
	bool _palLoaded;
	int _palCurrent;       ///< the record the last command 1..4 chose (the fade commands go back to it)
	std::string _dataDir;
	std::string _workDir;
	Runtime(const Runtime &);
	Runtime &operator=(const Runtime &);
};

} // namespace Shared
} // namespace Yendor1

#endif
