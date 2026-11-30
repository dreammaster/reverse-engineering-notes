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
/** The string file (GATESTR.DAT / HOMESTR.DAT) message ids are decoded with; not owned. */
void setMessages(const Early::Messages *m);
/** Everything the game printed with TextWindow_add since the last clear (the original wraps it into its window; here it is plain text). */
std::string &hostOutput();

} // namespace GW

#endif
