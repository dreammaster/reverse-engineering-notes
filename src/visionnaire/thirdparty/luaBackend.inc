// The LuaBackend of one version of Lua: included by luaBackend51.cpp and luaBackend54.cpp, which set LUA_LIBRARY (the namespace
// of the library) and the BACKEND_... expressions of the functions that differ.

namespace Visionnaire {
namespace Shared {

namespace {

class Backend : public LuaBackend {
	static LUA_LIBRARY::lua_State *S(lua_State *state) {
		return reinterpret_cast<LUA_LIBRARY::lua_State *>(state);
	}

	static LUA_LIBRARY::lua_CFunction F(lua_CFunction function) {
		return reinterpret_cast<LUA_LIBRARY::lua_CFunction>(function);
	}

	static const LUA_LIBRARY::luaL_Reg *R(const luaL_Reg *functions) {
		return reinterpret_cast<const LUA_LIBRARY::luaL_Reg *>(functions);
	}

	static LUA_LIBRARY::lua_Writer W(lua_Writer writer) {
		return reinterpret_cast<LUA_LIBRARY::lua_Writer>(writer);
	}

public:
#define LUA_BACKEND_FUNCTION(result, name, parameters, call) \
	result name parameters override { return static_cast<result>(call); }
#include "vscommon/scripting/luaFunctions.inc"
#undef LUA_BACKEND_FUNCTION

	int registryIndex() const override {
		return LUA_REGISTRYINDEX;
	}

	int globalsIndex() const override {
		return BACKEND_GLOBALSINDEX;
	}

	int upvalueIndex(int index) const override {
		return lua_upvalueindex(index);
	}

	int getstack(lua_State *state, int level, lua_Debug *debug) override {
		static_assert(sizeof(LUA_LIBRARY::lua_Debug) <= sizeof(debug->activation), "lua_Debug is too small");
		std::memset(debug, 0, sizeof(*debug));
		return LUA_LIBRARY::lua_getstack(S(state), level, reinterpret_cast<LUA_LIBRARY::lua_Debug *>(debug->activation));
	}

	int getinfo(lua_State *state, const char *what, lua_Debug *debug) override {
		LUA_LIBRARY::lua_Debug *record = reinterpret_cast<LUA_LIBRARY::lua_Debug *>(debug->activation);
		const int result = LUA_LIBRARY::lua_getinfo(S(state), what, record);

		static_assert(sizeof(debug->short_src) == sizeof(record->short_src), "the size of short_src differs");
		debug->name = record->name;
		debug->namewhat = record->namewhat;
		debug->what = record->what;
		debug->source = record->source;
		debug->currentline = record->currentline;
		debug->linedefined = record->linedefined;
		std::memcpy(debug->short_src, record->short_src, sizeof(debug->short_src));
		return result;
	}
};

} // End of anonymous namespace

} // End of namespace Shared
} // End of namespace Visionnaire
