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
/** thrown by the host's _longjmp; the harness catches it, stores the value for the next _setjmp and runs main again (startup is not repeated) */
struct LongJmp {
	int code;
};
void setNextSetjmp(int code);
/** Prints what the game wrote and the host functions that were missing, to stdout / stderr (called when a run ends). */
void hostReport();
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

} // namespace GW

#endif
