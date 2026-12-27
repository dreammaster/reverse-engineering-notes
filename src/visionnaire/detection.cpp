#include "detection.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <vector>

#include "baselib/MD5.h"
#include "detectionTables.h"

namespace Visionnaire {

namespace fs = std::filesystem;

/** The bytes of the start of a file whose MD5 is compared (as ScummVM does). */
static const size_t kDetectionBytes = 5000;

/** How far below the given folder the archive is looked for (data/noarch/game). */
static const int kSearchDepth = 3;

static bool equalsNoCase(const std::string &first, const char *second) {
	if (first.size() != std::strlen(second))
		return false;

	for (size_t i = 0; i < first.size(); i++) {
		if (std::tolower(static_cast<unsigned char>(first[i])) != std::tolower(static_cast<unsigned char>(second[i])))
			return false;
	}

	return true;
}

static std::string md5OfStart(const fs::path &path) {
	std::FILE *file = std::fopen(path.string().c_str(), "rb");

	if (!file)
		return std::string();

	std::vector<char> data(kDetectionBytes);
	const size_t length = std::fread(data.data(), 1, data.size(), file);

	std::fclose(file);

	char *digest = Shared::MD5String(data.data(), static_cast<unsigned long>(length));
	std::string result(digest);

	std::free(digest);
	return result;
}

static const char *nameOfGame(const char *gameId) {
	for (const GameName &game : kGameNames) {
		if (std::strcmp(game.gameId, gameId) == 0)
			return game.name;
	}

	return gameId;
}

/** Is the file the main archive of a known game? */
static bool match(const fs::path &path, DetectedGame &result) {
	std::error_code error;
	const std::string fileName = path.filename().string();
	const long long size = static_cast<long long>(fs::file_size(path, error));

	if (error)
		return false;

	std::string md5;

	for (const GameFile &entry : kGameFiles) {
		if (entry.size != size || !equalsNoCase(fileName, entry.fileName))
			continue;

		if (md5.empty())
			md5 = md5OfStart(path);

		if (md5 == entry.md5) {
			result.file = &entry;
			result.name = nameOfGame(entry.gameId);
			result.directory = path.parent_path().string();
			return true;
		}
	}

	return false;
}

static bool searchDirectory(const fs::path &directory, int depth, DetectedGame &result) {
	std::error_code error;
	std::vector<fs::path> subdirectories;

	// the files of a folder come before its subfolders
	for (fs::directory_iterator entry(directory, error), end; !error && entry != end; entry.increment(error)) {
		std::error_code entryError;

		if (entry->is_directory(entryError))
			subdirectories.push_back(entry->path());
		else if (entry->is_regular_file(entryError) && match(entry->path(), result))
			return true;
	}

	if (depth < kSearchDepth) {
		for (const fs::path &subdirectory : subdirectories) {
			if (searchDirectory(subdirectory, depth + 1, result))
				return true;
		}
	}

	return false;
}

bool detectGame(const std::string &path, DetectedGame &result) {
	std::error_code error;
	const fs::path directory = fs::absolute(path, error);

	return !error && fs::is_directory(directory, error) && searchDirectory(directory, 0, result);
}

} // End of namespace Visionnaire
