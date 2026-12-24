#!/bin/bash
# Builds the DOSBox that oracle/run.py uses: DOSBox 0.74-3 with Gateway's patches (gateway/docs/dosbox-*.patch), plus timed_script.inc.
# Works on a copy; the source folder isn't changed. Needs Visual Studio 2022 and SDL 1.2.15 (the project file has their paths).
#     bash oracle/dosbox/make.sh [source] [target]
set -e
here="$(cd "$(dirname "$0")" && pwd)"
from="${1:-/c/dev/dosbox-0.74-3}"
to="${2:-$here/../../../temp/dosbox-dgate}"
mkdir -p "$to/visualc_net"
cp -a "$from/src" "$from/include" "$to/"
cp -a "$from"/visualc_net/{dosbox.vcxproj,dosbox.vcxproj.filters,iob_func_stub.c} "$to/visualc_net/"
cp "$here/timed_script.inc" "$to/src/ints/"
cd "$to"
python - <<'PY'
p = 'src/ints/bios_keyboard.cpp'
s = open(p, 'rb').read()
nl = b'\r\n' if b'\r\n' in s else b'\n'
a = b'void BIOS_SetupKeyboard(void) {'
assert s.count(a) == 1 and b'Script_MouseInfo' in s, 'not the source with the patches of Gateway'
open(p, 'wb').write(s.replace(a, b'#include "timed_script.inc"' + nl + a + nl + b'\tts_setup();'))
p = 'visualc_net/dosbox.vcxproj'                  # the release settings want libraries that aren't needed
s = open(p, encoding='utf-8-sig').read()
open(p, 'w', encoding='utf-8-sig').write(s.replace('zlib.lib;libpng.lib;sdl_net.lib;', '').replace('sdl.lib;curses.lib;', 'sdl.lib;'))
PY
"/c/Program Files/Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin/amd64/MSBuild.exe" "$(cygpath -w visualc_net/dosbox.vcxproj)" -p:Configuration=Release \
	-p:Platform=Win32 -p:MultiProcessorCompilation=true -p:SolutionDir="$(cygpath -w visualc_net)\\\\" -v:q -nologo -clp:ErrorsOnly
cp "$from/visualc_net/Debug/SDL.dll" visualc_net/Release/
ls -l visualc_net/Release/dosbox.exe
