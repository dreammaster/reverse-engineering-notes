#pragma once
// What WL.EXE asked DOS, the BIOS and the timer interrupt for: the game files, time and the speaker. This is the part a
// ScummVM engine replaces with its own services.
#include "wasteland1/machine.h"
#include <cstdio>
#include <map>

namespace wl {

struct ExitProgram { int code; };   // the program ends (int 21h AH=4Ch)
struct WaitForInput {};             // replays: the keyboard poll limit has been reached

struct Host {
	std::string gameDir;
	std::map<std::string, std::string> names;   // lower case -> real file name
	std::FILE *file = nullptr;                  // the game has one file open at a time
	std::string openName;
	int nextHandle = 5;                         // the DOS handle numbers end up in ds:9174
	bool readOnly = false;                      // tests: writes go to writeLog, the files stay as they are
	std::string writeLog;

	bool realtime = false;                      // front end: timer interrupts from the wall clock, delays sleep
	uint64_t pollsPerTick = 0;                  // headless runs: a timer interrupt every so many idle() calls
	uint64_t maxIdles = 0;                      // tests: idle() throws after this many calls (a wait nobody ends)
	uint64_t idles = 0, interrupts = 0;
	int64_t nextTickUs = 0;
	std::function<void()> onTick;               // called after timer interrupts (pump events, repaint)
	std::function<void(int)> onSpeaker;         // PC speaker: frequency in Hz, 0 = off
	int speakerHz = 0;
	~Host();
};

// creates m.host for the game files in `gameDir`
void openHost(Machine &m, const std::string &gameDir);

// opens a game file (case insensitive); false when there is none
bool openHostFile(Machine &m, const std::string &name);
void closeHostFile(Machine &m);
// reading, writing and seeking from the current position of the open file; `to` / `from` are linear addresses
uint16_t readHostFile(Machine &m, uint32_t to, uint16_t count);
void writeHostFile(Machine &m, uint32_t from, uint16_t count);
void seekHostFile(Machine &m, int32_t offset);
// reads a whole start up file to a linear address; false when it does not exist
bool loadHostFile(Machine &m, const std::string &name, uint32_t to, uint16_t count);

// 1CC29: one timer interrupt (126 Hz): counts ds:D150 down, runs the sound driver, every sixth one advances the BIOS tick
void timerInterrupt(Machine &m);
// called wherever the program waits for time to pass: delivers the timer interrupts that are due
void idle(Machine &m);
// 18DB4 / 18DBE: the busy waits, `al` setting the length and `count` the repetitions
void delayLoop(Machine &m, uint8_t al);
void delayFrames(Machine &m, uint8_t count);

} // namespace wl
