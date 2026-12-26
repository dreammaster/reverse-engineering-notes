// The Lua 5.1 backend of vscommon/scripting/luaApi.h.
#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include "common/scummsys.h"
#include <cstring>

#include "vscommon/scripting/luaApi.h"

// The headers of the library have their own macros of these names.
#undef LUA_REGISTRYINDEX
#undef LUA_GLOBALSINDEX

namespace Visionnaire {
namespace Shared {
namespace Lua51 {

// (declared before the headers: their `typedef struct lua_State lua_State` would else take the one of luaApi.h)
struct lua_State;
struct lua_Debug;
struct luaL_Buffer;

#include "common/lua/lua.h"
#include "common/lua/lauxlib.h"
#include "common/lua/lualib.h"

} // End of namespace Lua51
} // End of namespace Shared
} // End of namespace Visionnaire

#define LUA_LIBRARY Lua51
#define BACKEND_GLOBALSINDEX LUA_GLOBALSINDEX
#define BACKEND_RAWLEN lua_objlen(S(s), index)
#define BACKEND_PUSHGLOBALTABLE lua_pushvalue(S(s), LUA_GLOBALSINDEX)
#define BACKEND_SETFENV lua_setfenv(S(s), index)
#define BACKEND_DUMP (static_cast<void>(strip), lua_dump(S(s), W(writer), userData))
#define BACKEND_SETFUNCS luaL_openlib(S(s), nullptr, R(functions), upvalues)
#define BACKEND_REGISTER luaL_register(S(s), name, R(functions))
#define BACKEND_FINDTABLE luaL_findtable(S(s), index, name, size)
#define BACKEND_REQUIREF (static_cast<void>(s), static_cast<void>(name), static_cast<void>(open), static_cast<void>(global))

#include "thirdparty/luaBackend.inc"

namespace Visionnaire {
namespace Shared {

LuaBackend &lua51Backend() {
	static Backend backend;

	return backend;
}

} // End of namespace Shared
} // End of namespace Visionnaire
