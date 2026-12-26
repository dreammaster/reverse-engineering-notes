// Lua 5.4 (third_party/lua54), the Lua of the games of the engine from 5.0.3 on, inside Visionnaire::Shared::Lua54. The
// sources are built as one unit (like Lua's own onelua.c); the system headers are included first, outside the namespace.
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

#ifdef _WIN32
	#include <windows.h>
#else
	#include <dlfcn.h>
	#include <sys/types.h>
	#include <sys/wait.h>
	#include <unistd.h>
#endif

namespace Visionnaire {
namespace Shared {
namespace Lua54 {

#include <lapi.c>
#include <lauxlib.c>
#include <lbaselib.c>
#include <lcode.c>
#include <lcorolib.c>
#include <lctype.c>
#include <ldblib.c>
#include <ldebug.c>
#include <ldo.c>
#include <ldump.c>
#include <lfunc.c>
#include <lgc.c>
#include <linit.c>
#include <liolib.c>
#include <llex.c>
#include <lmathlib.c>
#include <lmem.c>
#include <loadlib.c>
#include <lobject.c>
#include <lopcodes.c>
#include <loslib.c>
#include <lparser.c>
#include <lstate.c>
#include <lstring.c>
#include <lstrlib.c>
#include <ltable.c>
#include <ltablib.c>
#include <ltm.c>
#include <lundump.c>
#include <lutf8lib.c>
#include <lvm.c>
#include <lzio.c>

} // End of namespace Lua54
} // End of namespace Shared
} // End of namespace Visionnaire
