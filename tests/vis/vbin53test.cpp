#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "TCharHolder.h"
#include "baselib/composedfile.h"
#include "baselib/file.h"
#include "baselib/memfile.h"
#include "datastruct/binaryProjectReader.h"
#include "datastruct/table.h"
#include "datastruct/visionaireobject.h"
#include "datastruct/vlist.h"
#include "vstables/fieldIds.h"
#include "vstables/visionaireGame.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

// The project (VBIN) of engine 5.3 (/VERSIONS.md "Engine 5.3.x"): the marker 0x06054AB6 before the project type, the time the Game object was
// last modified, the versioned ids of the tables, project version 205 and the larger schema (the tables of the curves and the components).
// With the file of the environment variable VIS5_FILE (Not Another Weekend's naw.vis) its VBIN entry is read out of the container, written
// to a file and loaded; the numbers of the records are the ones `tools/vbin.py` reads from the same stream.
static int countOf(TVisionaireGame &game, int table) {
	TVList list;

	game.GetList(table, list, false);
	return (int)list.size();
}

int main() {
	setvbuf(stdout, nullptr, _IONBF, 0);
	wxLog::loglevel = 2;

	// the schema of 5.3: the new fields have their ids, the tables of the curves and the components exist
	{
		TVisionaireGame game;

		CHECK(kComponentType == 0x383);
		CHECK(kCurveType == 0x380);

		TTable *table = nullptr;

		CHECK(game.GetTable(42, &table) && table);
		CHECK(game.GetTable(43, &table) && table);

		// a component and a curve of a new game
		TVisObjRef gameRef = game.GetGame();
		TVisObjRef component = game.CreateObject(43, gameRef, kGameBehaviours);

		CHECK(component.GetObjectPointer() != nullptr);
		CHECK(component.GetInt(kComponentType) == 0);
	}

	// A project of engine 5.3.2 (Nine Noir Lives, project version 207): VIS5_VBIN is the VBIN entry written to a file (`game.veb`, container 227 of NineNoirLives.vis); the numbers are the ones `tools/vbin.py` decodes with the schema of its executable.
	if (const char *vbin = std::getenv("VIS5_VBIN")) {
		TVisionaireGame game;
		int version = 0;
		std::string path(vbin);

		CHECK(game.Load(wxFileName(std::wstring(path.begin(), path.end())), wxString(L""), eSaveGame::kValue0, TLoadingTypeEnum::kValue2, &version, nullptr, nullptr));
		CHECK(version == 207);

		static const struct {
			int table;
			int count;
			const char *name;
		} nine[] = {{0, 53, "Character"}, {1, 38, "Interface"}, {2, 579, "Button"}, {3, 37, "Font"}, {4, 141, "Scene"}, {6, 1734, "Object"},
		            {7, 5517, "Action"}, {8, 36076, "ActionPart"}, {9, 4707, "Animation"}, {10, 2183, "Condition"}, {14, 13300, "Text"},
		            {20, 474, "Value"}, {37, 153, "AudioBus"}, {43, 2, "Component"}};

		for (const auto &entry : nine) {
			int number = countOf(game, entry.table);

			if (number != entry.count)
				printf("table %d (%s): %d records, expected %d\n", entry.table, entry.name, number, entry.count);

			CHECK(number == entry.count);
		}

		printf("%d failures (Nine Noir Lives' project)\n", failures);
		return failures ? 1 : 0;
	}

	const char *real = std::getenv("VIS5_FILE");

	if (!real) {
		printf("%d failures (set VIS5_FILE to naw.vis to load Weekend's project)\n", failures);
		return failures ? 1 : 0;
	}

	const wxString password(L"AGAME4VISPL4");
	std::string path(real);
	TComposedFile container;

	CHECK(container.Init(wxFileName(std::wstring(path.begin(), path.end())), password, -1));

	// the entry that begins with "VBIN"
	int project = -1;

	for (int i = 0; i < container.GetNumberOfEntries() && project < 0; i++) {
		if (container.GetEntry(i)->byteSize < 16)
			continue;

		TFile file;
		char magic[4] = {0, 0, 0, 0};

		if (container.Open(file, wxFileName(L"x"), i) && file.ReadMem(magic, 4) == 4 && std::memcmp(magic, "VBIN", 4) == 0)
			project = i;
	}

	CHECK(project >= 0);

	if (project < 0)
		return 1;

	{
		TMemoryFile memory;

		CHECK(container.GetMemoryFile(memory, wxFileName(L"x"), project));

		FILE *stream = std::fopen("naw.vbin", "wb");

		std::fwrite(memory.GetBuffer(), 1, (size_t)memory.GetSize(), stream);
		std::fclose(stream);
		printf("VBIN entry %d: %ld bytes\n", project, (long)memory.GetSize());
	}

	TVisionaireGame game;
	int version = 0;

	CHECK(game.Load(wxFileName(L"naw.vbin"), wxString(L""), eSaveGame::kValue0, TLoadingTypeEnum::kValue2, &version, nullptr, nullptr));
	CHECK(version == 205);

	TVisObjRef gameRef = game.GetGame();

	CHECK(gameRef.GetStr(kGameGameName).ToStdWstring() == L"Not Another Weekend");
	CHECK(gameRef.GetStr(kGameCompanyName).ToStdWstring() == L"Dionous Games");
	CHECK(gameRef.GetPoint(kGameWindowResolution)->x == 1920 && gameRef.GetPoint(kGameWindowResolution)->y == 1080);

	// the records of the tables (the numbers `tools/vbin.py` decodes)
	static const struct {
		int table;
		int count;
		const char *name;
	} tables[] = {
		{21, 1, "Loading"}, {0, 159, "Character"}, {1, 3, "Interface"}, {2, 166, "Button"}, {3, 107, "Font"}, {4, 113, "Scene"},
		{5, 650, "Point"}, {6, 2583, "Object"}, {7, 5451, "Action"}, {8, 40928, "ActionPart"}, {9, 4155, "Animation"},
		{10, 2127, "Condition"}, {11, 64, "Dialog"}, {12, 313, "DialogPart"}, {13, 1779, "Sprite"}, {14, 9559, "Text"},
		{15, 7, "Cursor"}, {17, 349, "Outfit"}, {18, 5, "Language"}, {20, 192, "Value"}, {28, 691, "AnimationFrame"},
		{29, 103, "WaySystem"}, {30, 21, "Script"}, {31, 5, "InterfaceClass"}, {32, 39, "ActionArea"}, {33, 40, "AreaAction"},
		{37, 15, "AudioBus"}, {43, 11, "Component"}};

	for (const auto &entry : tables) {
		int number = countOf(game, entry.table);

		if (number != entry.count)
			printf("table %d (%s): %d records, expected %d\n", entry.table, entry.name, number, entry.count);

		CHECK(number == entry.count);
	}

	// a scene, and a component
	TVisObjRef scene;

	CHECK(game.GetObjectByName(wxString(L"Notemap"), 4, scene));

	if (scene.GetObjectPointer())
		CHECK(scene.GetSprite(kSceneSprite).GetPath().GetFullPath().ToStdWstring() == L"Interface/Notemap/Notemap_2024_JANUARY.webp");

	TVList components;

	game.GetList(43, components, false);

	for (TVisionaireObject *object : components)
		printf("component %d: type %d\n", object->GetId24(), TVisObjRef(object).GetInt(kComponentType));

	// the way the player loads a game: LoadDataGame (Load, UpdateVersion, InitWithVersion for another version)
	{
		TVisionaireGame again;

		CHECK(again.LoadDataGame(wxFileName(L"naw.vbin"), wxString(L""), TLoadingTypeEnum::kValue2, false, nullptr, nullptr));
		CHECK(countOf(again, 8) == 40928);
		CHECK(countOf(again, 43) == 11);
	}

	printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
