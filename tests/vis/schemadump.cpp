// Prints the record schema that the engine sets up for its project version: for each table the fields, with their type, the table
// they link into and how they are stored. Used to compare the combined engine with the tree of one version.
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "datastruct/table.h"
#include "datastruct/typegrp.h"
#include "datastruct/visionaire.h"
#include "vstables/records.h"
#include "vstables/visionaireGame.h"

static void dump(const char *name, const TTypeGroup *group) {
	std::vector<std::string> lines;

	for (const TTypeData *field : group->GetTypes()) {
		char line[160];

		std::snprintf(line, sizeof(line), "%s field %4d type %2d link %3d save %d temp %d inFile %d", name, field->GetDescription(),
		              static_cast<int>(field->GetType()), field->GetTypeLink(), static_cast<int>(field->GetSaveGameType()),
		              static_cast<int>(field->IsTempType()), static_cast<int>(field->IsInFile()));
		lines.push_back(line);
	}

	std::sort(lines.begin(), lines.end());

	for (const std::string &line : lines)
		std::printf("%s\n", line.c_str());
}

int main() {
	TVisionaireGame game;

	dump("game", &TTGame::GetTypeGroup());

	for (int id = 0; id < 64; id++) {
		TTable *table = nullptr;

		if (game.GetTable(id, &table) && table && table->GetTypeGroup()) {
			char name[16];

			std::snprintf(name, sizeof(name), "table %2d", id);
			dump(name, table->GetTypeGroup());
		}
	}

	return 0;
}
