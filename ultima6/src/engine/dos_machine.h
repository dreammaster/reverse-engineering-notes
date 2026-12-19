#ifndef ULTIMA6_ENGINE_DOS_MACHINE_H
#define ULTIMA6_ENGINE_DOS_MACHINE_H

#include "engine/cpu8086.h"
#include "files/data_file.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace Ultima6 {

/**
 * A small PC that runs a real-mode DOS program (an MZ executable) on Cpu8086: the executable is loaded as IDA loads it (the image at 1000:0, so that the addresses of the listings are the linear
 * ones), the interrupt table points at stubs in the BIOS segment that the host answers (what int 10h, 16h, 1Ah, 21h and 33h of the BIOS, DOS and the mouse driver do), the PIT's timer interrupt
 * (IRQ 0, vector 8) and the keyboard's (IRQ 1, vector 9) are delivered by the clock, and the VGA's colour registers and status port, the PIT, the PC speaker and the AdLib's ports are answered.
 *
 * The program's files are read from a directory (DOS names, either case); what it creates or writes is kept in memory (files()) and the program's disk is never changed. When the program runs
 * another one (int 21h, 4Bh: a spawn or an exec), the machine stops and says which (execName()).
 *
 * The time of the machine is its own: so many instructions to the millisecond (STEPS_PER_MS), not the host's.
 */
class DosMachine {
public:
	explicit DosMachine(const std::string &dir);

	/** The time of day (seconds since 1970) at the start of the program: the clock of the host unless a test sets it (the programs seed their random numbers from it). */
	void setUnixTime(uint32_t t) {
		_unixTime = t;
	}
	/** A second folder for files that the program's own is without (the saved games of other games the program looks for on other drives). */
	void setFallbackDir(const std::string &dir) {
		_fallback = dir;
	}

	/** Loads an executable of the directory with the command tail (the text after the program's name). False when it isn't one. */
	bool load(const std::string &exe, const std::string &tail = "");

	/** The machine as it is when DOS has started another program: the memory, the screen, the interrupts and the devices are as new; what stays is the clock, the files that were written, the
	 *  time of day, the callback of the AdLib and the other folder. Call load() afterwards. */
	void restart();

	/** Runs the machine for `ms` ms of its own time (it ends sooner when the program ends, runs something else or fails). */
	void run(double ms);

	bool finished() const {
		return _finished;
	}
	int exitCode() const {
		return _exitCode;
	}
	/** The program the running one started (int 21h 4Bh), with its command tail; empty if none. */
	const std::string &execName() const {
		return _execName;
	}
	const std::string &execTail() const {
		return _execTail;
	}
	/** The reason a run stopped when it did not end by itself (an instruction or a service not known). */
	const std::string &error() const {
		return _error;
	}
	double clockMs() const {
		return (double)_totalSteps / STEPS_PER_MS;
	}
	uint64_t steps() const {
		return _totalSteps;
	}

	Cpu8086 &cpu() {
		return _cpu;
	}
	const Cpu8086 &cpu() const {
		return _cpu;
	}

	// ---- the screen ----
	int videoMode() const {
		return _videoMode;
	}
	/** The 320 x 200 of mode 13h (the VGA's segment A000). */
	const uint8_t *vram() const {
		return _cpu.memory() + 0xA0000;
	}
	/** The colour registers, 6 bits a component. */
	const uint8_t (*palette() const)[3] {
		return _dac;
	}
	/** The files the program opened, in order (names as DOS sees them: capitals, '/'), and whether they were there. */
	std::vector<std::string> openLog;
	/** The text the program wrote to the screen through DOS (handles 1 and 2, functions 2, 6 and 9). */
	const std::string &consoleText() const {
		return _console;
	}

	// ---- the keyboard and the mouse ----
	/** A key: its ASCII code (0 for an extended key) and its scan code. */
	void keyPress(uint8_t ascii, uint8_t scan);
	bool keyWaiting() const {
		return !_keys.empty();
	}
	/** The mouse: position in the coordinates of mode 13h (0-319, 0-199) and the buttons (bit 0 left, bit 1 right). */
	void mouse(int x, int y, int buttons);
	void mouseButtons(int buttons) {
		_mouseButtons = buttons;
	}

	// ---- the files ----
	/** Files the program created or wrote, and files the host puts in front of the disk's (names in capitals with '/' between the parts). */
	std::map<std::string, Bytes> &files() {
		return _files;
	}

	// ---- the sound ----
	/** Called for each write to an AdLib register (the chip at ports 388h/389h). */
	std::function<void(uint8_t reg, uint8_t value)> onOplWrite;
	/** The PIT's channel 0 divisor now (0 means 65536). */
	unsigned pitDivisor() const {
		return _pitDivisor;
	}

	/** Instructions to the millisecond: a 386 at 16-20 MHz. */
	static constexpr double STEPS_PER_MS = 2000.0;

private:
	struct Handle {
		bool open = false;
		std::string name;
		bool writable = false;
		size_t pos = 0;
		bool std = false;
	};
	struct Block {
		uint16_t seg, size;
		bool used;
	};

	void setupMachine();
	void onStep(Cpu8086 &c);
	void bios(int vec, Cpu8086 &c);
	void dos(Cpu8086 &c);
	void video(Cpu8086 &c);
	void keyboard(Cpu8086 &c);
	void mouseService(Cpu8086 &c);
	void clockService(Cpu8086 &c);
	void iretWith(Cpu8086 &c, bool carry);
	void iretKeep(Cpu8086 &c);
	void setCarry(Cpu8086 &c, bool carry);
	void block(Cpu8086 &c); // the call waits (a key): it is made again when the machine runs on
	std::string path(const Cpu8086 &c, uint16_t seg, uint16_t off) const;
	bool fileData(const std::string &name, Bytes *&data, bool forWrite);
	int newHandle();
	uint16_t allocate(uint16_t paragraphs, uint16_t &largest);
	bool freeBlock(uint16_t seg);
	bool resize(uint16_t seg, uint16_t paragraphs, uint16_t &largest);
	uint16_t in(uint16_t port, bool wide);
	void out(uint16_t port, uint16_t value, bool wide);
	void deliverTimer();
	void defaultKeyboardIrq();
	uint16_t keyWord(bool remove);
	void fail(const std::string &why);

	std::string _dir, _fallback, _error, _console, _execName, _execTail;
	Cpu8086 _cpu;
	uint64_t _totalSteps = 0;
	bool _finished = false, _blocked = false;
	int _exitCode = 0;
	std::map<std::string, Bytes> _files;
	std::vector<Handle> _handles;
	std::vector<Block> _arena;
	uint16_t _pspSeg = 0x0FF0, _dtaSeg = 0x0FF0, _dtaOff = 0x80;
	int _videoMode = 3;
	uint8_t _dac[256][3];
	int _dacWrite = 0, _dacPhase = 0, _dacRead = 0, _dacReadPhase = 0;
	std::deque<uint16_t> _keys;
	int _mouseX = 0, _mouseY = 0, _mouseButtons = 0, _mouseHidden = 1;
	int _mouseMinX = 0, _mouseMaxX = 639, _mouseMinY = 0, _mouseMaxY = 199;
	unsigned _pitDivisor = 0;
	int _pitLatch = 0; // 0 expecting the low byte
	uint8_t _pitLow = 0;
	double _nextTimer = 0;
	uint8_t _lastScan = 0;
	uint8_t _oplIndex = 0;
	uint8_t _speaker = 0;
	struct IrqKey {
		uint8_t scan, ascii;
	};
	std::deque<IrqKey> _irqKeys;
	uint8_t _extPending = 0;
	bool _extWaiting = false;
	uint32_t _unixTime;
	std::map<std::string, Bytes> _cache;
	uint16_t _pitLatched = 0;
	bool _pitHaveLatch = false, _pitReadHigh = false;
	double _oplTimerAt[2] = {-1, -1};
	uint8_t _oplTimerCount[2] = {0, 0};
	uint8_t _oplStatus = 0;
	unsigned _hostSteps = 0;
};

} // namespace Ultima6

#endif
