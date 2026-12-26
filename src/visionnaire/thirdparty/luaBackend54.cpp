// The Lua 5.4 backend of vscommon/scripting/luaApi.h.
#include <cstring>

#include "vscommon/scripting/luaApi.h"

// The headers of the library have their own macros of these names.
#undef LUA_REGISTRYINDEX
#undef LUA_GLOBALSINDEX

namespace Visionnaire {
namespace Shared {
namespace Lua54 {

// (declared before the headers: their `typedef struct lua_State lua_State` would else take the one of luaApi.h)
struct lua_State;
struct lua_Debug;
struct luaL_Buffer;

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

} // End of namespace Lua54
} // End of namespace Shared
} // End of namespace Visionnaire

#define LUA_LIBRARY Lua54
#define BACKEND_GLOBALSINDEX 0
#define BACKEND_RAWLEN lua_rawlen(S(s), index)
#define BACKEND_PUSHGLOBALTABLE lua_pushglobaltable(S(s))
#define BACKEND_SETFENV (static_cast<void>(s), static_cast<void>(index), 0)
#define BACKEND_DUMP lua_dump(S(s), W(writer), userData, strip)
#define BACKEND_SETFUNCS luaL_setfuncs(S(s), R(functions), upvalues)
#define BACKEND_REGISTER (static_cast<void>(s), static_cast<void>(name), static_cast<void>(functions))
#define BACKEND_FINDTABLE (static_cast<void>(s), static_cast<void>(index), static_cast<void>(name), static_cast<void>(size), nullptr)
#define BACKEND_REQUIREF luaL_requiref(S(s), name, F(open), global)

#include "thirdparty/luaBackend.inc"

namespace Visionnaire {
namespace Shared {

LuaBackend &lua54Backend() {
	static Backend backend;

	return backend;
}

} // End of namespace Shared
} // End of namespace Visionnaire
