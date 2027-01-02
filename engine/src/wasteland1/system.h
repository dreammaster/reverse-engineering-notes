#pragma once
// Start up and shut down (WL.EXE 110B6): the program image, the start up files, video mode, mouse and the title screen.
#include "wasteland1/machine.h"

namespace wl {

// maps the unpacked program (or WL.EXE itself) for its tables and texts
void loadProgram(Machine &m, const Bytes &image);
void setVideoMode(Machine &m, bool graphics);   // 1004E: the line start tables
// runs the game until it ends (ExitProgram is caught); needs loadProgram and openHost
void startGame(Machine &m);

} // namespace wl
