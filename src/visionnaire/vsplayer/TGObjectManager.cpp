#include "vsplayer/TGObjectManager.h"

#include <cstdlib>

#include "vsplayer/main/AppGlobals.h"
#include "vsplayer/actions/TGAction.h"
#include "vsplayer/TGCharacter.h"
#include "vsplayer/TGScene.h"
#include "vsplayer/managed/TManagedObject.h"
#include "vstables/TTButton.h"
#include "vsplayer/control/cursorControl.h"
#include "vsplayer/control/gameControl.h"
#include "vscommon/scripting/argument.h"
#include "vscommon/scripting/lua.h"
#include "vstables/visionaireGame.h"
#include "vstables/fieldIds.h"

namespace Visionnaire {
namespace Shared {

// TGameControl implements every one of these accessors, but g_pGameControl
// is only declared as TMasterControl* (AppGlobals.h) - same cast already
// established at TManagedObject::ClickedWithoutReach's own call site.
static TGameControl *gameControl() {
	return static_cast<TGameControl *>(g_pGameControl);
}

void TGObjectManager::ResetEventInfo() {
	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();
	game.ClearLink(kGameUsedItem, true);
	g_pGameControl->GetCursorControl()->ReleaseMoveObject();
	game.SetValue(kGameUsedItemPicked, false, TSendEventEnum::kSendEvent);
}

// Confirmed (asm lines 187318-187358): the object under the mouse is let go.
void TGObjectManager::ResetCurrentObject() {
	_currentObject = nullptr;

	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();
	game.ClearLink(kGameCurrentObject, true);
}

// Confirmed (asm lines 187359-187456)
void TGObjectManager::RemoveItem(const TVisObjRef &item) {
	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();
	if (!(game.GetLink(kGameUsedItem) == item))
		return;
	game.ClearLink(kGameUsedItem, true);
	if (!game.GetBool(kGameUsedItemPicked))
		return;
	g_pGameControl->GetCursorControl()->ReleaseMoveObject();
	game.SetValue(kGameUsedItemPicked, false, TSendEventEnum::kSendEvent);
}

// Confirmed (asm lines 187457-187543)
void TGObjectManager::RemoveItem(bool keepIfNotHeld) {
	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();
	bool held = game.GetBool(kGameUsedItemPicked);
	if (!held && keepIfNotHeld)
		return;
	game.ClearLink(kGameUsedItem, true);
	if (!held)
		return;
	g_pGameControl->GetCursorControl()->ReleaseMoveObject();
	game.SetValue(kGameUsedItemPicked, false, TSendEventEnum::kSendEvent);
}

// Confirmed (asm lines 187544-187630)
void TGObjectManager::SetItem(const TVisObjRef &item, bool held) {
	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();
	game.SetLink(kGameUsedItem, item, true);
	game.SetValue(kGameUsedItemPicked, held && !item.IsEmpty(), TSendEventEnum::kSendEvent);
	if (held)
		g_pGameControl->GetCursorControl()->SetMoveObject(item);
	else
		g_pGameControl->GetCursorControl()->ReleaseMoveObject();
}

void TGObjectManager::HandleEvent(TMouseEventEnum event) {
	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();

	TGEventInfo info;
	info.action = game.GetLink(kGameUsedItem);
	info.command = TTButton(game.GetLink(kGameActiveCommand));
	info.flag8 = game.GetBool(kGameUsedItemPicked);
	info.mouseEvent = static_cast<int>(event);
	info.character = GetEventCharacter();

	if (_currentObject)
		_currentObject->ExecuteEvent(info);
}

void TGObjectManager::ObjectReached(TManagedObject *object) {
	if (!object)
		return;

	TVisObjRef game = gameControl()->GetVisionaire()->GetGame();

	TGEventInfo info;
	info.flag8 = game.GetBool(kGameDestinationItemPicked);
	info.action = game.GetLink(kGameDestinationItem);
	info.command = TTButton(game.GetLink(kGameDestinationCommand));
	info.mouseEvent = game.GetInt(kGameDestinationEvent);
	info.character = GetEventCharacter();

	object->ExecuteEvent(info);
}

// Deponia 1's own data, for the workaround in ObjectReached(): the name of the game, the door of the mayor's office (object
// `e1014-|27|`) in the scene `1011 - Rathaus`, and the way system that is made the scene's while Wenzel is in front of it.
static bool isMayorsDoorBlockedByWenzel(const TGCharacter &character, const TVisObjRef &target) {
	TVisObjRef game = gameControl()->GetVisionaire()->GetGame();

	if (game.GetStr(kGameGameName).Cmp(wxString(L"Deponia")) != 0)
		return false;

	TVisObjRef scene = target.GetParent();

	if (!(target.GetName() == TCharHolder(L"e1014-|27|")) || !(scene.GetName() == TCharHolder(L"1011 - Rathaus")))
		return false;

	if (!(scene.GetLink(kSceneCurrentWaySystem).GetName() == TCharHolder(L"wegsystem_wenzel")))
		return false;

	wxPoint doorPosition = *target.GetPoint(kObjectPosition) + *target.GetPoint(kObjectOffset);
	wxPoint position = *character.GetRef().GetPoint(kCharacterPosition);

	return std::abs(position.x - doorPosition.x) + std::abs(position.y - doorPosition.y) <= 80;
}

void TGObjectManager::ObjectReached(TGCharacter &character, TVisObjRef &target) {
	TGCharacter *currentCharacter = gameControl()->GetCurrentCharacter();
	if (!currentCharacter)
		return;
	if (!(currentCharacter->GetRef().GetLink(kCharacterScene) == gameControl()->GetScene()->GetRef()))
		return;
	if (!(character.GetRef() == currentCharacter->GetRef()))
		return;
	TManagedObject *object = gameControl()->GetScene()->GetObject(target);

	// WORKAROUND: a bug of the original game that is known and has stayed (Deponia 1, the Rathaus). While Wenzel stands in front of
	// the door of the mayor's office the way system is `wegsystem_wenzel`, whose outline leaves out the place in front of the
	// door: a click on the door ends the walk at the way point next to it, the position of the door is never reached, and the
	// action of the door (which waits for that) never runs - only a double click gets in. Here the walk that ends at that way
	// point is taken as having reached the door. Nothing else is touched: the game is Deponia 1, the object the door of the
	// office in the Rathaus, the way system the one of Wenzel, and the character within 80 steps of the door.
	if (object && isMayorsDoorBlockedByWenzel(character, target)) {
		object->SetReachBypass(true);
		ObjectReached(object);
		object->SetReachBypass(false);
		return;
	}

	ObjectReached(object);
}

void TGObjectManager::SaveEventInfo(TMouseEventEnum event) {
	TVisObjRef game = gameControl()->GetVisionaire()->GetGame();
	TVisObjRef gameSystemGame = gameControl()->GetGameSystem()->GetGame();
	game.SetLink(kGameDestinationCommand, gameSystemGame.GetLink(kGameActiveCommand), true);
	game.SetLink(kGameDestinationItem, game.GetLink(kGameUsedItem), true);
	game.SetValue(kGameDestinationItemPicked, game.GetBool(kGameUsedItemPicked), TSendEventEnum::kNoEvent);
	game.SetValue(kGameDestinationEvent, static_cast<int>(event), TSendEventEnum::kNoEvent);
}

void TGObjectManager::MouseMove(TManagedObject *object) {
	if (_currentObject == object)
		return;

	// Confirmed (asm lines 188427-188451): a "mouse left" notification to
	// the object being replaced, with an empty action/command and no held
	// flag - only fired if its own game-data reference resolves to a real
	// TVisionaire (GetVisionaire() non-null).
	if (_currentObject && _currentObject->GetRef().GetVisionaire()) {
		TGEventInfo info;
		info.mouseEvent = 6;
		info.character = GetEventCharacter();
		_currentObject->ExecuteEvent(info);
	}

	if (object) {
		// Confirmed (asm lines 188500-188524): the "mouse entered"
		// counterpart, fired on the new object before it becomes
		// _currentObject.
		TGEventInfo info;
		info.mouseEvent = 5;
		info.character = GetEventCharacter();
		object->ExecuteEvent(info);

		_currentObject = object;
		if (!object->GetRef().IsEmpty())
			gameControl()->GetGameSystem()->GetGame().SetLink(kGameCurrentObject, object->GetRef(), true);
	} else {
		_currentObject = nullptr;
		gameControl()->GetGameSystem()->GetGame().ClearLink(kGameCurrentObject, true);
	}
}

void TGObjectManager::NotifyObjectRemoved(const TVisObjRef &item) {
	if (_savedObject && item == _savedObject->GetRef()) {
		_savedObject = nullptr;
		gameControl()->GetGameSystem()->GetGame().ClearLink(kGameSavedObject, true);
	}
	if (_currentObject && item == _currentObject->GetRef()) {
		_currentObject = nullptr;
		gameControl()->GetGameSystem()->GetGame().ClearLink(kGameCurrentObject, true);
	}
}

void TGObjectManager::SaveCurrentObject() {
	_savedObject = _currentObject;
	TVisObjRef game = gameControl()->GetVisionaire()->GetGame();
	if (_savedObject)
		game.SetLink(kGameSavedObject, _savedObject->GetRef(), false);
	else
		game.ClearLink(kGameSavedObject, false);
}

void TGObjectManager::ExecuteSavedObject() {
	if (_currentObject && (!_savedObject || !(_currentObject->GetRef() == _savedObject->GetRef()))) {
		// Confirmed (asm lines 188924-188980): the same "mouse left"
		// notification MouseMove() fires on the object being replaced.
		TGEventInfo info;
		info.mouseEvent = 6;
		info.character = GetEventCharacter();
		_currentObject->ExecuteEvent(info);
	}
	_currentObject = _savedObject;
	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();
	if (!_savedObject || _savedObject->GetRef().IsEmpty())
		game.ClearLink(kGameCurrentObject, true);
	else
		game.SetLink(kGameCurrentObject, _savedObject->GetRef(), true);
	HandleEvent(TMouseEventEnum::kValue1);
}

void TGObjectManager::SavedObjectChanged() {
	TVisObjRef game = gameControl()->GetVisionaire()->GetGame();
	TVisObjRef link = game.GetLink(kGameSavedObject);
	if (link.IsEmpty())
		_savedObject = nullptr;
	else
		_savedObject = gameControl()->GetObject(link);
}

bool TGObjectManager::IsCurrentObjectEmpty() const {
	return !_currentObject || _currentObject->GetRef().IsEmpty();
}

bool TGObjectManager::IsCurrentObjectDetectable() const {
	if (!_currentObject)
		return false;
	// Confirmed (asm 189142-189190): an object that is not of the type 2 (the buttons) is always detectable (the cursor is the active
	// one); a button is when its type is not 0.
	if (_currentObject->GetRef().GetId()[3] != 2)
		return true;
	return _currentObject->GetRef().GetInt(kButtonType) != 0;
}

bool TGObjectManager::IsCurrentObjectWalkable() const {
	if (!_currentObject)
		return false;
	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();
	TTButton button(game.GetLink(kGameActiveCommand));
	if (!_currentObject->IsWalkable())
		return false;
	if (!button.IsStandardCommand())
		return false;
	return !game.GetBool(kGameUsedItemPicked);
}

TVisObjRef TGObjectManager::GetCurrentObject() const {
	if (_currentObject)
		return _currentObject->GetRef();
	return gameControl()->GetGameSystem()->GetEmptyObject();
}

// Confirmed (asm lines 189354-189445): what the active command (the button) lets the mouse find: nothing active -
// everything but no character; its use 2 - the same; 0 - objects and characters, 1 - characters only; and unless
// the button is to be used on the current character too, the current character is the one that is left out.
void TGObjectManager::GetDetectInfo(TGDetectInfo &info) const {
	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();
	TVisObjRef command = game.GetLink(kGameActiveCommand);

	if (command.IsEmpty()) {
		info.flagA = true;
		info.flagB = false;
		return;
	}

	int type = command.GetInt(kButtonUse);

	if (type == 2) {
		info.flagA = true;
		info.flagB = false;
		return;
	}

	if (type != 0 && type != 1)
		return;

	info.flagA = (type == 0);
	info.flagB = true;
	if (!command.GetBool(kButtonUseOnCurrentCharacter))
		info.character = gameControl()->GetCurrentCharacter()->GetRef();
}

TGCharacter *TGObjectManager::GetEventCharacter() const {
	TGCharacter *character = gameControl()->GetCurrentCharacter();
	if (!character)
		return nullptr;
	if (character->GetRef().GetLink(kCharacterScene) == gameControl()->GetScene()->GetRef())
		return character;
	return nullptr;
}

TVisObjRef TGObjectManager::GetEventCommand() const {
	return gameControl()->GetGameSystem()->GetGame().GetLink(kGameActiveCommand);
}

// Confirmed (asm lines 189563-190177): the text of the action line. When the scripts registered a function for the
// hook "getActionText" ("GetActionTextHook", given the position of the mouse) its answer is the text. Without one:
// nothing in a menu; else the name of the command (the active button) and a space, then - when an item is used and the
// command has a conjunction ("use X with") - the item, the conjunction (each followed by a space), and the name of the
// object saved or, without one, of the current object.
wxString TGObjectManager::GetActionText() const {
	wxString text;

	if (!_actionTextHookName.IsEmpty()) {
		TArgument position;
		TArgument result;

		position.Set(g_pGameControl->GetMousePos());
		result.SetType(TArgType::kString);

		std::vector<TArgument *> arguments = {&position};
		std::vector<TArgument *> results = {&result};

		LuaDebugName("GetActionTextHook");

		if (LuaExecuteFunction(std::string(_actionTextHookName.mb_str()), arguments, results))
			text = result.GetString();

		return text;
	}

	if (gameControl()->GetScene()->IsMenu())
		return text;

	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();
	TTButton command(game.GetLink(kGameActiveCommand));

	text = command.GetLanguageName();

	if (!text.IsEmpty())
		text += L" ";

	TTObject item(game.GetLink(kGameUsedItem));

	if (!item.IsEmpty()) {
		wxString conjunction = command.GetLanguageConjunctionName();

		if (!conjunction.IsEmpty()) {
			text += item.GetLanguageName();
			text += L" ";
			text += conjunction;
			text += L" ";
		}
	}

	if (_savedObject && !_savedObject->GetRef().IsEmpty())
		text += _savedObject->GetLanguageName();
	else if (_currentObject)
		text += _currentObject->GetLanguageName();

	return text;
}

} // End of namespace Shared
} // End of namespace Visionnaire
