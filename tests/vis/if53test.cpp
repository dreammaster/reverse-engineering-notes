#include <cstdio>
#include <string>

#include "AppGlobals.h"
#include "TStandardPaths.h"
#include "THGameControl.h"
#include "TSceneControl.h"
#include "TGAction.h"
#include "TGCharacter.h"
#include "TGScene.h"
#include "graphicslib/graphics.h"
#include "vscommon/scripting/command.h"
#include "vscommon/scripting/visLua.h"
#include "vstables/eCommand.h"
#include "vstables/fieldIds.h"
#include "vstables/records.h"
#include "vstables/visionaireGame.h"
#include "fakepictures.h"

#include <lauxlib.h>
#include <lua.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

class NullGraphics : public TGraphicsInterface {
};

// The ifs of engine 5.3 (build it with `tools/tbuild.py if53test.cpp --game 5.3 -r`): `If .. Else If .. Else If .. Else .. End if` with one end if (an
// if whose second integer is 1 is the else if of the if before it), a branch that is not taken is skipped at once (also with ifs inside
// it), a part that is disabled is passed. What the actions do is told by a string that their scripts add words to.
int main() {
	setvbuf(stdout, nullptr, _IONBF, 0);
	wxLog::loglevel = 2;

	useFakePictures();

	{
		TVisionaireGame game;
		TVisObjRef gameRef = game.GetGame();
		gameRef.SetValue(kGameWindowResolution, wxPoint{640, 480}, TSendEventEnum::kNoEvent);
		gameRef.SetValue(kGameCompanyName, wxString(L"Test Company"), TSendEventEnum::kNoEvent);
		gameRef.SetValue(kGameGameName, wxString(L"Test Game"), TSendEventEnum::kNoEvent);

		TVisObjRef scene = game.CreateObject(4, gameRef, kGameSceneLinks);
		scene.SetName(TCharHolder("Hall"));
		TVisObjRef hero = game.CreateObject(0, gameRef, kGameCharacterLinks);
		hero.SetName(TCharHolder("Hero"));
		TVisObjRef startObject = game.CreateObject(6, scene, kSceneObjects);
		startObject.SetName(TCharHolder("Start"));
		startObject.SetValue(kObjectPosition, wxPoint{100, 200}, TSendEventEnum::kNoEvent);
		hero.SetLink(kCharacterStartObject, startObject, true);
		gameRef.SetLink(kGameFirstCharacter, hero, true);
		TVisObjRef ways = game.CreateObject(29, scene, kSceneWaySystems);
		std::vector<wxPoint> border = {{0, 0}, {640, 0}, {640, 480}, {0, 480}};
		ways.SetValue(kWaySystemBorder, border, TSendEventEnum::kNoEvent);
		scene.SetLink(kSceneCurrentWaySystem, ways, true);
		TVisObjRef outfit = game.CreateObject(17, hero, kCharacterOutfits);
		hero.SetLink(kCharacterCurrentOutfit, outfit, true);

		TVisObjRef start = game.CreateObject(7, gameRef, kGameActions);
		start.SetName(TCharHolder("Start"));
		TVisObjRef change = game.CreateObject(8, start, kActionActionParts);
		change.SetValue(kActionPartCommand, kCommandChangeScene, TSendEventEnum::kNoEvent);
		change.SetLink(kActionPartLink, startObject, true);
		change.SetLink(kActionPartAltLink, hero, true);
		gameRef.SetLink(kGameStartAction, start, true);

		auto makeAction = [&](const char *name) {
			TVisObjRef action = game.CreateObject(7, gameRef, kGameActions);

			action.SetName(TCharHolder(name));
			return action;
		};
		auto addPart = [&](TVisObjRef action, int command, const char *text, int elseIf = 0) {
			TVisObjRef part = game.CreateObject(8, action, kActionActionParts);

			part.SetValue(kActionPartCommand, command, TSendEventEnum::kNoEvent);
			if (text)
				part.SetValue(kActionPartString, wxString(text), TSendEventEnum::kNoEvent);
			part.SetValue(kActionPartAltInt2, elseIf, TSendEventEnum::kNoEvent);
			return part;
		};
		auto ifScript = [&](TVisObjRef action, bool value, bool elseIf = false) {
			return addPart(action, kCommandIfScript, value ? "return true" : "return false", elseIf ? 1 : 0);
		};
		auto log = [&](TVisObjRef action, const char *word) {
			return addPart(action, kCommandRunPartScript, (std::string("trace = (trace or '') .. '") + word + "'").c_str());
		};
		auto endIf = [&](TVisObjRef action) {
			addPart(action, kCommandEndIf, nullptr);
		};
		auto elsePart = [&](TVisObjRef action) {
			addPart(action, kCommandElse, nullptr);
		};

		// the first else if is the one that is taken
		TVisObjRef a = makeAction("ElseIfTaken");
		ifScript(a, false);
		log(a, "a");
		ifScript(a, true, true);
		log(a, "b");
		ifScript(a, true, true);
		log(a, "c");
		elsePart(a);
		log(a, "d");
		endIf(a);
		log(a, "e");

		// the if is taken: the else ifs and the else are skipped
		a = makeAction("IfTaken");
		ifScript(a, true);
		log(a, "a");
		ifScript(a, true, true);
		log(a, "b");
		elsePart(a);
		log(a, "c");
		endIf(a);
		log(a, "e");

		// nothing is taken but the else
		a = makeAction("ElseTaken");
		ifScript(a, false);
		log(a, "a");
		ifScript(a, false, true);
		log(a, "b");
		elsePart(a);
		log(a, "c");
		endIf(a);
		log(a, "e");

		// nothing is taken, and there is no else
		a = makeAction("NothingTaken");
		ifScript(a, false);
		log(a, "a");
		ifScript(a, false, true);
		log(a, "b");
		endIf(a);
		log(a, "e");

		// an if inside a branch that is skipped (with an else if of its own) does not end it
		a = makeAction("Nested");
		ifScript(a, false);
		log(a, "a");
		ifScript(a, true);
		log(a, "b");
		ifScript(a, true, true);
		log(a, "c");
		endIf(a);
		elsePart(a);
		log(a, "d");
		ifScript(a, false);
		log(a, "e");
		ifScript(a, true, true);
		log(a, "f");
		endIf(a);
		endIf(a);
		log(a, "g");

		// an if inside the branch that is done
		a = makeAction("NestedDone");
		ifScript(a, true);
		ifScript(a, false);
		log(a, "a");
		elsePart(a);
		log(a, "b");
		endIf(a);
		elsePart(a);
		log(a, "c");
		endIf(a);
		log(a, "d");

		// a part that is disabled is passed, in the branches too
		a = makeAction("Disabled");
		log(a, "a").SetValue(kActionPartDisabled, true, TSendEventEnum::kNoEvent);
		log(a, "b");
		ifScript(a, false);
		log(a, "c");
		elsePart(a);
		log(a, "d").SetValue(kActionPartDisabled, true, TSendEventEnum::kNoEvent);
		log(a, "e");
		endIf(a);

		wxFileName out(L"if53.dat");
		CHECK(game.BinarySave(out, nullptr, false, nullptr));
	}

	graphics = new NullGraphics();
	THGameControl *control = new THGameControl();
	g_pGameControl = control;
	TVisionaire::SetVisPlayerMode(true);

	wxString file(L"if53.dat");
	wxString warning;

	CHECK(control->PreLoad(file, warning, true));
	InitPlayerCommands(control->GetVisionaire(), wxString(L"."), wxString(L"."), wxString(L"."));
	wxString language;
	bool loaded = control->LoadAndInitGame(file, warning, language, true);

	CHECK(loaded);
	if (loaded) {
		control->RegisterEventHandler();
		control->InitAfterLoadingScreen();
		control->ExecuteStartingAction();

		auto frames = [&](int count) {
			for (int i = 0; i < count; i++) {
				TGAction::ContinueRunningActions(false);
				control->Update();
				control->Draw(true);
				wxMilliSleep(5);
			}
		};
		auto run = [&](const char *name) {
			LuaDoString("trace = ''");
			LuaDoString(std::string("startAction(Actions['") + name + "'])");
			frames(10);
			lua_getglobal(L, "trace");

			std::string result = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(none)";

			lua_settop(L, 0);
			return result;
		};

		frames(20);

		CHECK(run("ElseIfTaken") == "be");
		CHECK(run("IfTaken") == "ae");
		CHECK(run("ElseTaken") == "ce");
		CHECK(run("NothingTaken") == "e");
		CHECK(run("Nested") == "dfg");
		CHECK(run("NestedDone") == "bd");
		CHECK(run("Disabled") == "be");
	}

	printf("%d failures%c", failures, 10);
	return failures ? 1 : 0;
}
