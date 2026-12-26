// The player of the combined engine.
#pragma once

#include <string>

namespace Visionnaire {

/**
 * Runs the known game that is in the folder `path` (see detection.h).
 *
 * @param programName  the name the program was started with
 * @return the program's exit code
 */
int runGame(const std::string &programName, const std::string &path);

} // End of namespace Visionnaire
