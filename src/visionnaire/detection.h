// Which game a folder holds: the list of the games that are known (detectionTables.h) and the search for one of their main
// archives, as ScummVM detects a game: by the name of the file, its size and the MD5 of its first 5000 bytes.
#pragma once

#include <string>

#include "vsplayer/main/AppGlobals.h"

namespace Visionnaire {

/** A game: its identifier and its name. */
struct GameName {
	const char *gameId;
	const char *name;
};

/** The main archive of one release of a game. */
struct GameFile {
	const char *fileName;
	const char *md5;                 ///< of the first kDetectionBytes bytes
	long long size;
	const char *gameId;
	Shared::EngineVersion version;   ///< the engine that the release came with
	const char *password;            ///< the password of its archives
};

struct DetectedGame {
	const GameFile *file = nullptr;
	const char *name = nullptr;
	std::string directory;           ///< the directory of the archive: the one the game runs in
};

/**
 * Looks in `path` and its subdirectories (a few levels: the Linux installers keep the data in data/noarch/game) for the main
 * archive of a known game.
 *
 * @return false when there is none
 */
bool detectGame(const std::string &path, DetectedGame &result);

} // End of namespace Visionnaire
