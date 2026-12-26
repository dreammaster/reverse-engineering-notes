#include "vscommon/scripting/luaApi.h"

namespace Visionnaire {
namespace Shared {

/** Large enough for the messages of the engine (names of files, objects and fields). */
static const int kMessageSize = 2048;

const char *lua_pushfstring(lua_State *s, const char *format, ...) {
	char message[kMessageSize];
	va_list arguments;

	va_start(arguments, format);
	std::vsnprintf(message, sizeof(message), format, arguments);
	va_end(arguments);
	lua_pushstring(s, message);
	return lua_tostring(s, -1);
}

int luaL_error(lua_State *s, const char *format, ...) {
	// (a buffer on the stack: raising the error leaves the function without unwinding it in Lua 5.1)
	char message[kMessageSize];
	va_list arguments;

	va_start(arguments, format);
	std::vsnprintf(message, sizeof(message), format, arguments);
	va_end(arguments);
	return luaBackend().raise(s, message);
}

} // End of namespace Shared
} // End of namespace Visionnaire
