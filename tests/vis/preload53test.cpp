#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "AppGlobals.h"
#include "THGameControl.h"
#include "baselib/composedfile.h"
#include "TComposedFileManager.h"
#include "graphicslib/graphics.h"
#include "vscommon/scripting/command.h"
#include "vscommon/scripting/visLua.h"
#include "vstables/fieldIds.h"
#include "vstables/visionaireGame.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

class NullGraphics : public TGraphicsInterface {
};

// The way a compiled game of engine 5.3 is started (/VERSIONS.md "Engine 5.3.x"): TGameControl::PreLoad recognizes the VIS5 container by its
// first four bytes, opens it as the main container and loads the project "game.veb", which is found by the hash of its name; then the
// containers of the game (field GameContainers) go to the manager. Needs VIS5_FILE (Not Another Weekend's naw.vis).
int main() {
	setvbuf(stdout, nullptr, _IONBF, 0);
	wxLog::loglevel = 0;

	const char *real = std::getenv("VIS5_FILE");

	if (!real) {
		printf("0 failures (set VIS5_FILE to naw.vis)\n");
		return 0;
	}

	// the name of the project is found by its hash
	TComposedFile::ClearSharedEntries();
	graphics = new NullGraphics();
	THGameControl *control = new THGameControl();

	g_pGameControl = control;
	TVisionaire::SetVisPlayerMode(true);

	wxString file(std::wstring(real, real + std::strlen(real)));
	wxString warning;

	CHECK(control->PreLoad(file, warning, false));
	CHECK(file.ToStdWstring() == L"game.veb");
	CHECK(TComposedFileManager::IsGameCompiled());

	TVisObjRef game = control->GetVisionaire()->GetGame();

	CHECK(game.GetStr(kGameGameName).ToStdWstring() == L"Not Another Weekend");

	std::vector<TCharHolder> containers;

	game.GetStrings(kGameContainers, containers);
	CHECK(containers.size() == 1);

	InitPlayerCommands(control->GetVisionaire(), wxString(L"."), wxString(L"."), wxString(L"."));

	wxString language;

	CHECK(control->LoadAndInitGame(file, warning, language, false));
	printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
