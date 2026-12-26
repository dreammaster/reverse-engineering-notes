// ScummVM's Lua 5.1 (common/lua), the Lua of the games of the engine up to 5.0.1, inside Visionnaire::Shared::Lua51. The
// sources are those of ScummVM and are built as one unit; the headers that they take from the rest of ScummVM and from the
// system are included first, outside the namespace.
#define FORBIDDEN_SYMBOL_ALLOW_ALL

#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "common/scummsys.h"
#include "common/config-manager.h"
#include "common/file.h"
#include "common/language.h"
#include "common/str.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/types.h"
#include "common/util.h"
#include "common/lua/double_serialization.h"
#include "common/lua/scummvm_file.h"

namespace Visionnaire {
namespace Shared {
namespace Lua51 {

// The libraries that ScummVM's Lua leaves out: linit.cpp still names them (vscommon/scripting/luaStdLibs.cpp has ours).
struct lua_State;
int luaopen_io(lua_State *) { return 0; }
int luaopen_os(lua_State *) { return 0; }
int luaopen_package(lua_State *) { return 0; }

#include "common/lua/lapi.cpp"
#include "common/lua/lauxlib.cpp"
#include "common/lua/lbaselib.cpp"
#include "common/lua/lcode.cpp"
#include "common/lua/ldblib.cpp"
#include "common/lua/ldebug.cpp"
#include "common/lua/ldo.cpp"
#include "common/lua/lfunc.cpp"
#include "common/lua/lgc.cpp"
#include "common/lua/linit.cpp"
#include "common/lua/llex.cpp"
#include "common/lua/lmathlib.cpp"
#include "common/lua/lmem.cpp"
#include "common/lua/lobject.cpp"
#include "common/lua/lopcodes.cpp"
#include "common/lua/lparser.cpp"
#include "common/lua/lstate.cpp"
#include "common/lua/lstring.cpp"
#include "common/lua/lstrlib.cpp"
#include "common/lua/ltable.cpp"
#include "common/lua/ltablib.cpp"
#include "common/lua/ltm.cpp"
#include "common/lua/lundump.cpp"
#include "common/lua/lvm.cpp"
#include "common/lua/lzio.cpp"

} // End of namespace Lua51
} // End of namespace Shared
} // End of namespace Visionnaire
