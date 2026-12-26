// The libraries `socket`, `mime` and the rest of LuaSocket 2.0.2 that InitLua() of the original puts into `package.preload`
// (asm of Pillars of the Earth, InitLua at 0x7E89F0: socket.core, mime.core, socket, socket.ftp, socket.http, socket.smtp,
// socket.tp, socket.url, ltn12, mime; `mobdebug`, the debugger of the script editor, is the eleventh and is not here).
//
// What is the original's: the Lua text of the eight modules (third_party/luasocket, written into luaSocketModules.h by
// tools/gen_luasocket_modules.py, the original loads the same text with luaL_loadbuffer()), `mime.core` (the encodings of
// mail, ported from mime.c) and the functions of `socket.core` that do not need a network: gettime, sleep, skip, newtry,
// protect, _VERSION.
//
// What is not: the sockets. `tcp()`, `udp()`, the DNS functions and `select()` of `socket.core` answer "network access is not
// available" instead of using the network (a game's scripts only use socket.gettime, and the engine module this is going
// into has its own networking and no use for these). The modules `socket.http`, `socket.ftp` and `socket.smtp` load but
// their requests fail the way a refused connection does.
#pragma once

#ifndef FORBIDDEN_SYMBOL_ALLOW_ALL
	#define FORBIDDEN_SYMBOL_ALLOW_ALL
#endif
#include "vscommon/scripting/luaApi.h"

namespace Visionnaire {
namespace Shared {

/** Puts the preload functions of the LuaSocket modules into package.preload of the state. */
void OpenLuaSocketLibs(lua_State *state);

} // End of namespace Shared
} // End of namespace Visionnaire
