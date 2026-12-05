#!/bin/sh
# Generates the C++ for the decompiled functions of a game into a build directory and builds the harness gw_run against it.
#   build_gen.sh <build dir> [gen_cpp options]       e.g. build_gen.sh "$TEMP/gwgen" --exclude bad_functions.txt
#   Gateway II:  GW_DEFS=-DGW_GAME2 build_gen.sh <build dir> --asm c:/dev/legend/gateway2/homemain.asm --syms c:/dev/legend/gateway2/ida_scripts --exclude <list from find_bad_functions.py>
# The generated code is not committed (it is produced from the disassembly). Build directories belong under c:\dev\legend\temp (git-ignored, whitelisted
# for executables in the virus scanner) - not in the user's Local/Temp.
set -e
OUT="$1"; shift
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/.."
mkdir -p "$OUT"
python "$SRC/../reversing/gen_cpp.py" "$OUT" "$@"
INC="-I$OUT -I$SRC -I$SRC/gateway -I$SRC/../../xanth/src"
CXX="g++ -std=c++11 -O0 -w -fexceptions -fno-rtti $GW_DEFS $INC"
if [ ! -f "$OUT/functions.o" ] || [ "$OUT/functions.cpp" -nt "$OUT/functions.o" ] || [ "$SRC/gateway/rt.h" -nt "$OUT/functions.o" ]; then $CXX -c "$OUT/functions.cpp" -o "$OUT/functions.o" & fi
$CXX -c "$SRC/gateway/host.cpp" -o "$OUT/host.o" &
$CXX -c "$SRC/gateway/host_io.cpp" -o "$OUT/host_io.o" &
$CXX -c "$SRC/gateway/cpu86.cpp" -o "$OUT/cpu86.o" &
$CXX -c "$SRC/gateway/hw.cpp" -o "$OUT/hw.o" &
$CXX -O2 -c "$SRC/gateway/sound.cpp" -o "$OUT/sound.o" &
$CXX -c "$SRC/../../xanth/src/common/files.cpp" -o "$OUT/files.o" &
$CXX -c "$SRC/gateway/image.cpp" -o "$OUT/image.o" &
$CXX -c "$SRC/../../xanth/src/legend/messages.cpp" -o "$OUT/messages.o" &
$CXX -c "$SRC/gateway/savegame.cpp" -o "$OUT/savegame.o" &
$CXX -c "$SRC/tools/gw_run.cpp" -o "$OUT/gw_run.o" &
$CXX -c "$SRC/frontend/win32ui.cpp" -o "$OUT/win32ui.o" &
wait
g++ -o "$OUT/gw_run.exe" "$OUT"/*.o -lgdi32 -luser32 -lwinmm
echo built "$OUT/gw_run.exe"
