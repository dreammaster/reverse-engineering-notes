// Included before a test when it is built against the combined engine (tools/tbuild.py --game combined --engine <version>): the
// tests name the engine's classes as the trees of one version have them, without the namespace, and run as that version
// (VIS_TEST_VERSION, an enumerator of EngineVersion; VIS_TEST_V503 for those that use the sound of 5.0.3 on).
#pragma once

#define VISIONNAIRE_COMBINED

#include "AppGlobals.h"
#include "vscommon/scripting/luaApi.h"

// (the tests of one version include the headers of its Lua: the engine's layer replaces them)
#define lua_h
#define lauxlib_h
#define lualib_h

namespace Visionnaire {
namespace V501 {}
namespace V503 {}
} // End of namespace Visionnaire

using namespace Visionnaire::Shared;
#ifdef VIS_TEST_V503
using namespace Visionnaire::V503;
#else
using namespace Visionnaire::V501;
#endif

namespace {

struct SelectTestVersion {
	SelectTestVersion() {
		g_engineVersion = EngineVersion::VIS_TEST_VERSION;
	}
} g_selectTestVersion;

// Lua 5.4 has no pseudo-index for the table of the globals, which the tests (written for Lua 5.1) use: for 5.4 the backend gives
// 0 for LUA_GLOBALSINDEX, which is never an index otherwise.
inline void testGetField(lua_State *state, int index, const char *name) {
	if (index == 0)
		lua_getglobal(state, name);
	else
		lua_getfield(state, index, name);
}

inline void testSetField(lua_State *state, int index, const char *name) {
	if (index == 0)
		lua_setglobal(state, name);
	else
		lua_setfield(state, index, name);
}

} // End of anonymous namespace

#define lua_getfield testGetField
#define lua_setfield testSetField
