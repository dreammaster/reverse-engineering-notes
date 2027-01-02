#pragma once
// Adapters between the register calling convention of the original program and the C++ functions (test code only).
//
// An adapter (listed in tools/recomp/ports.txt) receives the machine and the register set exactly as the original function
// would see them and leaves the results in the registers the callers read. Registers and flags the original leaves undefined
// are listed as `junk` in ports.txt and not compared by wlrctest.
#include "wasteland1/ports/harness.h"

#define PORT(name) void port_##name(::wl::Machine &m, ::wl::rc::Regs &r)
