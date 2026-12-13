/* The host side of the generated code: the functions of the original that are not generated (DOS, BIOS, hardware, the C library, the memory handle
 * manager, windows ...) are implemented here, in C++, by name; everything else is generated (reversing/gen_cpp.py).
 */
#ifndef GATEWAY_HOST_H
#define GATEWAY_HOST_H

#include <set>
#include <string>

#include "common/types.h"
#include "early/messages.h"

namespace GW {

typedef intptr_t (*HostFn)(const intptr_t *args, int nargs);

/** Registers (or replaces) the implementation of a host function. */
void registerHost(const char *name, HostFn fn);
/** Registers the implementations in host.cpp (Logic_call, ...). */
void installHost();
/** Names of host functions that were called but have no implementation (each reported once, call counts in hostMissingCalls). */
const std::set<std::string> &hostMissing();
void setHostTrace(bool on);
/** the virtual clock of reproducible runs (GW_TIME set): milliseconds that advance with every read of a clock (host_io.cpp) */
unsigned long long hostVirtualMs();
/** thrown by the host's _longjmp; the harness catches it, stores the value for the next _setjmp and runs main again (startup is not repeated) */
struct LongJmp {
	int code;
};
void setNextSetjmp(int code);
/** Prints what the game wrote and the host functions that were missing, to stdout / stderr (called when a run ends). */
void hostReport();
/** debugging: the number of host calls so far and the name of the last one (a watchdog reports where a run stands when it does not call the host any more) */
unsigned long hostCallCount();
const char *hostLastCall();
void flushOpenFiles();
void soundTimerTick();
void soundNoteTick();
bool soundEnabled();
/** Folder with the game's data files (file functions of the host open files there). */
void setGameFolder(const std::string &folder);
/** C library / DOS level host functions (host_io.cpp), called by installHost. */
void installIO();
/** The commands the game reads, one line per command (see host_io.cpp). */
void setKeyScript(const std::string &text);
/** The string file (GATESTR.DAT / HOMESTR.DAT) message ids are decoded with; not owned. */
void setMessages(const Early::Messages *m);
/** Everything the game printed with TextWindow_add since the last clear (the original wraps it into its window; here it is plain text). */
std::string &hostOutput();

/** The interactive side of the host: what the player does (keyboard, mouse) and where the screen is shown. Without one the keys come from the key script
 * (setKeyScript). The methods are called from the game's own thread, whenever it polls for input or waits for a key, so a front end that has a message loop
 * pumps it in pump(). Mouse positions are in the virtual 640x480 screen. */
struct HostUI {
	virtual ~HostUI() {}
	/** processes the pending events and repaints the screen when it is time; waits up to a few milliseconds for an event when wait is set (called all the time) */
	virtual void pump(bool wait) = 0;
	/** the oldest key as ax of INT 16h (scan code << 8 | ascii); remove = false only looks */
	virtual bool key(uint16_t &k, bool remove) = 0;
	/** position and buttons (bit 0 left, bit 1 right) */
	virtual void mouse(int &x, int &y, int &buttons) = 0;
	/** int 33h function 5 / 6: how often the button was pressed / released since the last call, and where the last time was (cleared by the call) */
	virtual int mouseClicks(int button, bool release, int &x, int &y) = 0;
	/** int 33h function 0Bh: the movement since the last call */
	virtual void mouseMotion(int &dx, int &dy) = 0;
	/** int 33h function 4: the game moves the pointer */
	virtual void setMouse(int x, int y) = 0;
};
/** forgets every block the program allocated (a new program is loaded into the image) */
void resetHeap();
void setHostUI(HostUI *ui);
HostUI *hostUI();
#ifdef _WIN32
/** a window showing the virtual screen (frontend/win32ui.cpp) */
HostUI *createWin32UI(const char *title);
#endif

} // namespace GW

#endif
