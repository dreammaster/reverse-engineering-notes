#include "vsplayer/control/gameControl.h"
#include "vsplayer/control/THGameControl.h"

#include <algorithm>
#include <cmath>

#include "vsplayer/main/AppGlobals.h"
#include "utils/Diagnostics.h"
#include "baselib/TComposedFileManager.h"
#include "vsplayer/actions/TGAction.h"
#include "vsplayer/animationGame.h"
#include "vsplayer/TGInterface.h"
#include "vsplayer/handlers/THCharacter.h"
#include "vsplayer/handlers/THInterface.h"
#include "vsplayer/handlers/THText.h"
#include "vsplayer/managed/TMSavegame.h"
#include "vsplayer/managed/TManagedObject.h"
#include "vstables/TTText.h"
#include "baselib/TTempFile.h"
#include "baselib/composedfile.h"
#include "baselib/file.h"
#include "datastruct/visionaireobject.h"
#include "graphicslib/graphics.h"
#include "graphicslib/picture.h"
#include "graphicslib/preloadedPicManager.h"
#include "vscommon/scripting/argument.h"
#include "vscommon/scripting/id.h"
#include <cstdio>
#include <cwchar>
#include "vscommon/scripting/lua.h"
#include "vstables/fieldIds.h"
#include "stubs/WxFileConfig.h"
#include "baselib/memfile.h"
#include "vscommon/scripting/visLua.h"
#include "vscommon/scripting/luaApi.h"
#include <map>

namespace Visionnaire {
namespace Shared {

namespace {
// Confirmed global (not per-instance) engine-event queue guarded by a
// global critical section (TGameControl::PushEngineEvent, Deponia_Linux.asm
// lines 473304-473417: uses the global symbols EngineEvents/
// EngineEventLock, not any `this`-relative field) - a growable buffer of
// (name, arg) string pairs, matching std::vector<std::pair<std::string,
// std::string>>::push_back()'s own inlined codegen exactly.
wxCriticalSection EngineEventLock;
std::vector<std::pair<std::string, std::string>> EngineEvents;

/**
 * EngineVersion::k2009: the key codes of The Whispered World's data are those of SDL 1.2, which gives the arrows 273 to 276
 * and F1 to F12 282 to 293. The other keys its actions use have the same codes in SDL 2.
 */
int keyCodeFromSdl12(int code) {
	static const int kArrows[] = { SDLK_UP, SDLK_DOWN, SDLK_RIGHT, SDLK_LEFT };

	if (code >= 273 && code <= 276)
		return kArrows[code - 273];
	if (code >= 282 && code <= 293)
		return SDLK_F1 + (code - 282);
	return code;
}

/**
 * Does this message of the mouse skip a line that is spoken, or pick a line of a dialog? A click or a double click does. In The Whispered
 * World (2009) every button that goes up does (sub_4438F0 does not look at which): also the left one after it was held for the game's
 * hold time (150 ms), which an unhurried click is, and the right one.
 */
bool isClick(TMouseMessageEnum msg) {
	if (msg == TMouseMessageEnum::kLeftDoubleClick || msg == TMouseMessageEnum::kLeftUp)
		return true;

	return g_engineVersion == EngineVersion::k2009 && (msg == TMouseMessageEnum::kLeftLongClick || msg == TMouseMessageEnum::kRightUp);
}
}  // namespace

TTimer TGameControl::s_stopTime;

TGameControl::TGameControl() {
	// TMasterControl's own base subobject is constructed automatically.
	// TGameControl embeds a real TSceneControl and points TMasterControl's
	// (protected) _sceneControl at it - TMasterControl's own constructor
	// never sets that pointer, so this is presumed to be TGameControl's
	// job (not otherwise confirmed - see masterControl.h).
	_sceneControl = &_ownedSceneControl;

	_visionaireGame = new TVisionaireGame();
	_visionaire = _visionaireGame;

	// Confirmed: the constructor makes *this* the global game-controller
	// singleton itself, rather than leaving that to the caller.
	g_pGameControl = this;

	// Confirmed: registers a TComposedFile::onError handler (logs the
	// failing archive's exe-filename + the error string) - the handler
	// body itself wasn't traced in detail (see TComposedFile::onError's
	// declaration).
	TComposedFile::onError = [](TComposedFile */*file*/, std::string /*message*/) {};
}

TGameControl::~TGameControl() {
	// Confirmed (asm lines 474222-474270): sets _isClearingAnimations
	// before tearing down, then deletes every owned TGCharacter*. The
	// destructor also calls into ModelContainer::Destroy - not modeled,
	// since that class hasn't been reversed at all yet - and a virtual
	// teardown call through a pointer at a still-unidentified field - left
	// out rather than guessing.
	_isClearingAnimations = true;
	TGAction::ClearActions();
	TGAnimation::ClearAnimations();
	ClearTexts();
	for (TGCharacter *character : _characters)
		delete character;
	_characters.clear();
}

bool TGameControl::Update() {
	// Confirmed (Deponia_Linux.asm lines 469514-470955, ~1440 lines,
	// TGameControl's largest method) - the per-frame dispatcher. Bracketed
	// throughout by TCPDebuggerClient::BeginArea()/EndArea() calls (a
	// network profiler with no gameplay effect - kept as no-op stubs purely
	// to mark the same section boundaries the original has). The real
	// return value isn't confirmed (the epilogue never sets eax explicitly,
	// unlike a normal bool return) - kept as `true` unconditionally, matching
	// this method's pre-existing stub behavior.
	{
		wxCriticalSectionLocker locker(EngineEventLock);
		for (auto &event : EngineEvents)
			HandleEngineEvent(event.first, event.second);
		EngineEvents.clear();
	}

	if (!EngineUpdatePaused) {
		MoveScene();
		UpdateWalkingSounds();
		UpdateRandomTimers();
	}

	debugger.BeginArea(ProfileArea::kValue4, "Animations", -1);
	TGAnimation::ContinueAnimations();
	if (!EngineUpdatePaused)
		HandleCharacters();

	if (!_dialog.IsEmpty()) {
		if (_dialog.IsActiveDialogPart())
			GetCursorControl()->SetActiveCursor();
		else
			GetCursorControl()->SetInactiveCursor();
	} else {
		if (_objectManager.IsCurrentObjectDetectable())
			GetCursorControl()->SetActiveCursor();
		else
			GetCursorControl()->SetInactiveCursor();
	}
	debugger.EndArea(ProfileArea::kValue4, -1);

	debugger.BeginArea(ProfileArea::kValue4, "Texts", -1);
	UpdateTexts();
	debugger.EndArea(ProfileArea::kValue4, -1);

	TGAction::ContinueRunningActions(false);

	debugger.BeginArea(ProfileArea::kValue4, "DeleteActions", -1);
	// (EngineVersion::k2009: the finished actions stay while a change of scene is under way, as in sub_4474A0 of The Whispered World)
	if (g_engineVersion != EngineVersion::k2009 || !_ownedSceneControl.FadingToNewScene())
		TGAction::DeleteFinishedActions();
	debugger.EndArea(ProfileArea::kValue4, -1);

	if (!EngineUpdatePaused)
		ScrollUpdate();
	_ownedSceneControl.GetScene()->SortAllObjects();
	if (!EngineUpdatePaused)
		_ownedSceneControl.GetScene()->UpdateSnoopAnimAlpha();

	// Confirmed (asm lines 469761-469767; Night of the Rabbit has only the first): the sound manager (TMasterControl +0x178) is
	// updated - the streams it plays, and the fades of its sounds (vtable slot 0x100 Update()).
	debugger.BeginArea(ProfileArea::kValue4, "Sounds", -1);
	GetSoundManager()->Update();
	GetSoundManager()->UpdateSoundFade(false); // (the fade of 5.0.1's sound engine; nothing in the later one)
	debugger.EndArea(ProfileArea::kValue4, -1);

	debugger.BeginArea(ProfileArea::kValue1, "create <sprite path>", -1);
	for (TPictureIO *picture : graphics->GetPreloadedPicManager()->GetPreloadedPictures())
		picture->CreateSprite(false);
	debugger.EndArea(ProfileArea::kValue1, -1);

	if (graphics->GetCacheSpriteCount() != _spriteCacheCount) {
		_spriteCacheCount = graphics->GetCacheSpriteCount();
		graphics->UpdateCache();
	}

	debugger.BeginArea(ProfileArea::kValue4, "Tweens", -1);
	if (!EngineUpdatePaused) {
		double deltaMs = static_cast<double>(SDL_GetTicks() - _lastUpdateTicks);

		// (a tween that is over is taken out; the one after it is next)
		for (auto it = _visObjTweens.begin(); it != _visObjTweens.end();) {
			if (!it->update(deltaMs))
				it = _visObjTweens.erase(it);
			else
				++it;
		}

		// Confirmed (asm lines 469910-470176): each tween the scripts named sets the Lua variable of
		// its name to its value (a dotted name - "table.field" - by running "name = value", a plain
		// one directly) and ends with the tween.
		for (auto it = _pendingTweens.begin(); it != _pendingTweens.end();) {
			it->Update(static_cast<float>(deltaMs));

			if (it->name.find('.') != std::string::npos) {
				char value[64];

				snprintf(value, sizeof(value), "%f", it->GetValue());
				LuaDoString(it->name + " = " + value);
			} else {
				LuaSetNumber(it->name, it->GetValue());
			}

			if (it->IsFinished())
				it = _pendingTweens.erase(it);
			else
				++it;
		}

		for (auto it = _delaysByName.begin(); it != _delaysByName.end();) {
			it->first -= deltaMs;
			if (it->first > 0.0) {
				++it;
				continue;
			}
			LuaDoString(it->second);
			it = _delaysByName.erase(it);
		}

		for (auto it = _delaysById.begin(); it != _delaysById.end();) {
			it->first -= deltaMs;
			if (it->first > 0.0) {
				++it;
				continue;
			}
			LuaDoRef(it->second);
			it = _delaysById.erase(it);
		}
	}
	_lastUpdateTicks = SDL_GetTicks();
	debugger.EndArea(ProfileArea::kValue4, -1);

	if (!_engineEventHandlerNamesMainLoop.empty() && !MainLoopsPaused) {
		// (Confirmed, asm lines 470380-470449: each registered "mainLoop" function is called once, without
		// arguments; the list is read by position, a handler may register others.)
		LuaDebugName("MainLoop");

		for (size_t i = 0; i < _engineEventHandlerNamesMainLoop.size(); i++) {
			std::vector<TArgument *> arguments;
			std::vector<TArgument *> results;

			LuaExecuteFunction(std::string(wxString(_engineEventHandlerNamesMainLoop[i]).mb_str()), arguments, results);
		}
	}

	TSteamSDK *steam = GetGameClientSDK()->GetSteam();
	if (steam->GetStatus())
		steam->Update();
	TGalaxySDK *galaxy = GetGameClientSDK()->GetGalaxy();
	if (galaxy->IsActive())
		galaxy->Update();

	return true;
}

bool TGameControl::DisplayDialog() {
	// Confirmed (asm lines 455780-455803): only draws/activates the cursor
	// when a dialog is actually active (_dialog's TVisObjRef target is
	// non-empty).
	if (_dialog.IsEmpty())
		return false;
	GetCursorControl()->SetActive(true);
	_dialog.Draw();
	return true;
}

namespace {
// Shared by DisplayTexts()'s two identical flag computations: true unless
// the text has a speaker whose TVisObjRef field id 0x319 reads as 0 - field
// id meaning unresolved.
bool ShouldPushMatrices(TGText *text) {
	TGCharacter *speaker = text->GetSpeaker();
	return speaker == nullptr || speaker->GetRef().GetInt(kCharacterMatrixId) != 0;
}
}  // namespace

bool TGameControl::DisplayTexts() {
	// Confirmed (asm lines 455890-456037). First, drop every active text
	// whose target no longer reads as "displayed" (field id 0x211, matching
	// several other text methods); then draw everything that's left, plus
	// _currentText if it's still displayed too.
	for (auto it = _activeTexts.begin(); it != _activeTexts.end();) {
		if (!(*it)->GetTarget().GetBool(kTextActive)) {
			(*it)->ClearText();
			delete *it;
			it = _activeTexts.erase(it);
		} else {
			++it;
		}
	}

	_ownedSceneControl.GetScene()->SetCurrent();

	for (TGText *text : _activeTexts) {
		bool saved = matricesActive;
		matricesActive = ShouldPushMatrices(text);
		text->Draw(1.0f);
		matricesActive = saved;
	}

	if (_currentText == nullptr || !_currentText->GetTarget().GetBool(kTextActive))
		return false;

	bool saved = matricesActive;
	matricesActive = ShouldPushMatrices(_currentText);
	_currentText->Draw(1.0f);
	matricesActive = saved;
	return true;
}

bool TGameControl::DisplayConsole() {
	// Confirmed tail-call (asm lines 455750-455756): DisplayConsole() is
	// exactly TConsole::Draw() on the embedded console.
	return _console.Draw();
}

void TGameControl::DisplayInSceneConsole() {
	// Confirmed tail-call (asm lines 455758-455764).
	_console.DrawInScene();
}

void TGameControl::HandleMouseMove(const wxPoint &pos, bool isHolding) {
	// Confirmed (Deponia_Linux.asm lines 471985-472461).
	wxPoint hookPos = pos;
	if (!_sceneMousePositionHookName.empty() && !isHolding)
		hookPos = CallSceneMousePositionHook(pos);

	// Confirmed: the cursor goes to the raw, un-overridden pos, never hookPos (asm lines 472143-472146 read
	// straight from the original argument) - but not while the button is held.
	if (!isHolding)
		GetCursorControl()->SetCursorPosition(pos.x, pos.y);
	if (!GetCursorControl()->IsActive())
		return;

	if (!_dialog.IsEmpty()) {
		_dialog.HandleMouseMove(pos);
		return;
	}

	TVList previousHovered;
	previousHovered.copy(_hoveredInterfaceObjects);
	_hoveredInterfaceObjects.clear();
	_lastHookMousePos = hookPos;
	_lastMousePos = pos;

	TVisObjRef game = _visionaire->GetGame();

	// Confirmed (asm lines 472198-472447): while holding (dragging), or when
	// field 0x1DF is set, the hover set is simply left empty rather than
	// rebuilt. Field 0x274, if set, defers to the current scene's own field
	// 0x124 instead. Real meaning of all three flags is unresolved.
	bool rebuild = !isHolding;
	if (rebuild && game.GetBool(kGameHideInterfaces))
		rebuild = false;
	else if (rebuild && game.GetBool(kGameAutoHideInterfacesInMenu))
		rebuild = !_ownedSceneControl.GetScene()->GetRef().GetBool(kSceneIsMenu);

	if (rebuild) {
		bool firstMatch = true;
		for (TGInterface *interface : _activeInterfaces) {
			if (!interface->IsInside(pos))
				continue;
			_hoveredInterfaceObjects.push_back(interface->GetRef());
			if (firstMatch) {
				_objectManager.MouseMove(interface->GetObject(pos));
				firstMatch = false;
			}
		}
	}

	if (_hoveredInterfaceObjects.empty() && !EngineUpdatePaused)
		_objectManager.MouseMove(_ownedSceneControl.GetScene()->GetObject(hookPos));

	// Confirmed (asm lines 472218-472259): anything in the previous hover
	// set no longer present in the new one fires a "mouse left" action via
	// its field 0x184 link.
	for (TVisionaireObject *object : previousHovered) {
		bool stillHovered = false;
		for (TVisionaireObject *current : _hoveredInterfaceObjects) {
			if (current == object) {
				stillHovered = true;
				break;
			}
		}
		if (!stillHovered)
			TGAction::AddRunningAction(TVisObjRef(object->GetLink(kInterfaceLeaveAction)));
	}
}

void TGameControl::HandleMouseUp(const wxPoint &pos, TMouseMessageEnum msg) {
	// Confirmed (Deponia_Linux.asm lines 472489-473301, ~810 lines).
	if (!GetCursorControl()->IsActive()) {
		if (isClick(msg))
			SkipCurrentText();
		return;
	}

	if (!_dialog.IsEmpty()) {
		if (isClick(msg))
			_dialog.HandleMouseClick();
		else if (msg == TMouseMessageEnum::kWheelUp || msg == TMouseMessageEnum::kWheelDown)
			_dialog.HandleMouseWheel(msg);
		return;
	}

	TVisObjRef game = _visionaire->GetGame();
	// Field ids 0x283/0x1FC gate two "ignore this mouse-up entirely" states;
	// real meaning of both flags/values is unresolved.
	int stateFlag = game.GetInt(kGameDisableInteractionDuringAnim);
	int charFlag = _currentCharacter->GetRef().GetInt(kCharacterAnimState);
	if ((stateFlag == 2 && (charFlag == 4 || charFlag == 5)) || (stateFlag == 1 && charFlag == 4))
		return;

	// Confirmed (jpt_61B832, asm lines 472818-473039): each handled case
	// optionally fires a game-data-linked action, then (except 12/13, which
	// return immediately) converts msg to a TMouseEventEnum for the object
	// manager; `handled` feeds the click-position bookkeeping further below.
	// Unhandled values (0, 1, 3, 6, 7, 8, 10) fall straight through to the
	// scene-hook/hover dispatch with handled left false.
	bool handled = false;
	switch (msg) {
	case TMouseMessageEnum::kLeftDoubleClick: {
		TVisObjRef link = game.GetLink(kGameLeftDblClickAction);
		if (!link.IsEmpty())
			TGAction::AddRunningAction(link);
		handled = true;
		break;
	}
	case TMouseMessageEnum::kLeftUp: {
		TVisObjRef link = game.GetLink(kGameLeftClickAction);
		if (!link.IsEmpty())
			TGAction::AddRunningAction(link);
		handled = true;
		break;
	}
	case TMouseMessageEnum::kLeftLongClick: {
		// (the objects do not hear of it: only the action of the game)
		TVisObjRef link = game.GetLink(kGameLeftHoldAction);
		if (!link.IsEmpty())
			TGAction::AddRunningAction(link);
		handled = game.GetInt(kGameLeftHoldBehaviour) == 1;
		break;
	}
	case TMouseMessageEnum::kRightUp: {
		if (GetCursorControl()->IsActiveMoveObject()) {
			_objectManager.RemoveItem(true);
		} else {
			TVisObjRef link = game.GetLink(kGameRightClickAction);
			if (!link.IsEmpty())
				TGAction::AddRunningAction(link);
		}
		_objectManager.HandleEvent(TGAction::ConvertToEvent(msg));
		handled = game.GetInt(kGameRightClickBehaviour) == 1;
		break;
	}
	case TMouseMessageEnum::kMiddleUp: {
		TVisObjRef link = game.GetLink(kGameMiddleClickAction);
		if (!link.IsEmpty())
			TGAction::AddRunningAction(link);
		_objectManager.HandleEvent(TGAction::ConvertToEvent(msg));
		handled = game.GetInt(kGameMiddleClickBehaviour) == 1;
		break;
	}
	case TMouseMessageEnum::kWheelUp:
	case TMouseMessageEnum::kWheelDown: {
		TVisObjRef link = game.GetLink(msg == TMouseMessageEnum::kWheelUp ? 0x2FF : 0x300);
		if (!link.IsEmpty())
			TGAction::AddRunningAction(link);
		_objectManager.HandleEvent(TGAction::ConvertToEvent(msg));
		return;
	}
	default:
		break;
	}

	wxPoint hookPos = pos;
	if (!_sceneMousePositionHookName.empty())
		hookPos = CallSceneMousePositionHook(pos);

	TGScene *scene = _ownedSceneControl.GetScene();
	if (scene->IsMenu())
		scene->SelectSavegame(hookPos);

	// Confirmed (asm lines 472782-473133): while a matrix is set for the drawing (invMatrix1, 9 numbers),
	// the position goes back through it, as the row vector (x, y, 1), before it is used below.
	wxPoint clickPos = hookPos;

	if (hasInverseMatrix())
		clickPos = transformByInverseMatrix(hookPos);

	bool objEmpty = _objectManager.IsCurrentObjectEmpty();

	if (!_hoveredInterfaceObjects.empty()) {
		_objectManager.HandleEvent(TGAction::ConvertToEvent(msg));
		return;
	}

	// Confirmed (asm lines 473059-473091): only reached when the current
	// object was already empty on entry, distinct from the identical-looking
	// block below it's paired with a different gate (paused/handled here,
	// walkability below).
	if (objEmpty && !EngineUpdatePaused && handled) {
		if (_currentCharacter->GetRef().GetLink(kCharacterScene) == scene->GetRef()) {
			wxPoint relPos = scene->GetRelativePoint(clickPos);
			_currentCharacter->GetRef().SetValue(kCharacterDestination, relPos, TSendEventEnum::kSendEvent);
		}
	}

	// Confirmed (asm lines 472995-473038): reached whenever the hover set is
	// empty, whether or not the block above ran.
	if (!_objectManager.IsCurrentObjectWalkable()) {
		_objectManager.HandleEvent(TGAction::ConvertToEvent(msg));
		return;
	}
	if (EngineUpdatePaused)
		return;
	if (_currentCharacter->GetRef().GetLink(kCharacterScene) == scene->GetRef()) {
		wxPoint relPos = scene->GetRelativePoint(clickPos);
		_currentCharacter->GetRef().SetValue(kCharacterDestination, relPos, TSendEventEnum::kSendEvent);
	}
}

void TGameControl::HandleMouseHolding(const wxPoint &/*pos*/) {
	// Confirmed (asm lines 455671-455746): `pos` itself is never read - only
	// whether the cursor is currently active. Field id 0x182 meaning not
	// resolved.
	if (!GetCursorControl()->IsActive())
		return;
	TVisObjRef game = _visionaire->GetGame();
	TVisObjRef link = game.GetLink(kGameLeftHoldingAction);
	if (!link.IsEmpty())
		TGAction::AddRunningAction(link);
}

void TGameControl::UpdateTexts() {
	// Confirmed (asm lines 456183-456282): every text that is active is recalculated (it
	// goes on to its next part or ends); the text that is shown is dropped once it has ended.
	for (TGText *text : _activeTexts) {
		if (text->GetTarget().GetBool(kTextActive))
			text->CalculateCurrentText();
	}

	if (_currentText != nullptr && _currentText->GetTarget().GetBool(kTextActive)) {
		_currentText->CalculateCurrentText();
		if (!_currentText->GetTarget().GetBool(kTextActive))
			ClearCurrentText();
	}
}

TSceneControl *TGameControl::GetSceneControl() {
	return &_ownedSceneControl;
}

TGScene *TGameControl::GetScene() {
	return _ownedSceneControl.GetScene();
}

TGCharacter *TGameControl::GetCurrentCharacter() {
	// Confirmed (asm line 456332): plain field access, not always-nullptr.
	return _currentCharacter;
}

TGCharacter *TGameControl::GetCurrentCharacterPointer() const {
	// Confirmed (asm line 456349): same field as GetCurrentCharacter().
	return _currentCharacter;
}

// GetCharacter/GetCharacterPointer/GetCharacterPointerEx (asm lines
// 456362-456578): all three share one pattern - if the TVisObjRef arg
// IsEmpty(), return a fallback (_currentCharacter for the first two,
// nullptr for GetCharacterPointerEx); otherwise pack TVisObjRef::GetId()
// via PackVisId() and look it up in _charactersByHash (see its
// declaration - InitCharacters populates it with the very same formula),
// falling back the same way on a miss.
TGCharacter *TGameControl::GetCharacter(const TVisObjRef &character) {
	if (character.IsEmpty())
		return _currentCharacter;
	auto it = _charactersByHash.find(PackVisId(character.GetId()));
	return it != _charactersByHash.end() ? it->second : _currentCharacter;
}

TGCharacter *TGameControl::GetCharacterPointer(const TVisObjRef &character) const {
	if (character.IsEmpty())
		return _currentCharacter;
	auto it = _charactersByHash.find(PackVisId(character.GetId()));
	return it != _charactersByHash.end() ? it->second : _currentCharacter;
}

TGCharacter *TGameControl::GetCharacterPointerEx(const TVisObjRef &character) const {
	if (character.IsEmpty())
		return nullptr;
	auto it = _charactersByHash.find(PackVisId(character.GetId()));
	return it != _charactersByHash.end() ? it->second : nullptr;
}

std::vector<TGCharacter *> &TGameControl::GetAllCharacters() {
	return _characters;
}

TGInterface *TGameControl::GetInterface(const TVisObjRef &interfaceObj) const {
	// Confirmed (asm lines 456603-456648).
	for (TGInterface *interface : _activeInterfaces) {
		if (interface->GetRef() == interfaceObj)
			return interface;
	}
	return nullptr;
}

TManagedObject *TGameControl::GetObject(const TVisObjRef &object) const {
	// Confirmed (asm lines 456656-456737): scene lookup first; then, only
	// when the id's 4th byte is zero (meaning unconfirmed - some kind of
	// "is a character" type tag), a character lookup; either way, falls
	// back to searching the active interfaces last.
	if (TManagedObject *obj = _ownedSceneControl.GetScene()->GetObject(object))
		return obj;

	if (object.GetId()[3] == 0) {
		if (TGCharacter *character = GetCharacterPointerEx(object))
			return character;
	}

	for (TGInterface *interface : _activeInterfaces) {
		if (TManagedObject *obj = interface->GetObject(object))
			return obj;
	}
	return nullptr;
}

TGObjectManager *TGameControl::GetObjectManager() {
	// Confirmed (asm line 456751): embedded by value in TGameControl itself,
	// not TMasterControl as first guessed.
	return &_objectManager;
}

void TGameControl::SkipCurrentText() {
	// Confirmed (asm lines 456762-456956): field id 0x1E0 normally blocks
	// skipping outright, unless field id 0x235 overrides that (both
	// unresolved). Otherwise identical to letting the text handle its own
	// skip, then - if it finished as a result - clearing it exactly like
	// ClearCurrentText() does (same field id 0x1DD).
	TVisObjRef game = _visionaire->GetGame();
	if (game.GetBool(kGameHideCursor)) {
		TVisObjRef allowOverride = _visionaire->GetGame();
		if (!allowOverride.GetBool(kGameAlwaysAllowSkipText))
			return;
	}

	if (_currentText == nullptr || !_currentText->GetTarget().GetBool(kTextActive))
		return;

	_currentText->SkipCurrentText();
	if (_currentText->GetTarget().GetBool(kTextActive))
		return;

	TVisObjRef game2 = _visionaire->GetGame();
	game2.ClearLink(kGameCurrentText, true);
	delete _currentText;
	_currentText = nullptr;
}

void TGameControl::UpdateCurrentObject() {
	// Confirmed (asm lines 456964-456999): re-dispatches the last known
	// mouse position through HandleMouseMove(pos, false) unless it's still
	// at the {-1,-1} "no position yet" sentinel.
	if (_lastMousePos.x != -1 || _lastMousePos.y != -1)
		HandleMouseMove(_lastMousePos, false);
}

// Confirmed (asm lines 472097-472116 and 472725-472750): the Lua function registered for the hook "sceneMousePosition"
// ("SceneMousePositionHook") is given the position of the mouse and answers with the one the scene is to use.
wxPoint TGameControl::CallSceneMousePositionHook(const wxPoint &pos) {
	TArgument position;
	TArgument result;

	position.Set(pos);
	result.SetType(TArgType::kPoint);

	std::vector<TArgument *> arguments = {&position};
	std::vector<TArgument *> results = {&result};

	LuaDebugName("SceneMousePositionHook");

	if (LuaExecuteFunction(std::string(wxString(_sceneMousePositionHookName).mb_str()), arguments, results))
		return result.GetPoint();

	return pos;
}

void TGameControl::RegisterHookFunctionSceneMousePosition(const wxString &name) {
	// Confirmed (asm line 457015): a tail-call to std::wstring::assign on a
	// single field - not a map as first guessed.
	_sceneMousePositionHookName = name.ToStdWstring();
}

TConsole *TGameControl::GetConsole() {
	return &_console;
}

int TGameControl::ConvertControllerButtonToSymKey(SDL_ControllerButtonEvent button) {
	// Confirmed (asm lines 457044-457058, table CSWTCH_876 at 3147444):
	// buttons 0-14 map to a custom keysym space starting at 1000001
	// (presumably reserved above the Unicode range used for regular
	// keyboard keys); anything else yields -1.
	if (button.button > 0x0E)
		return -1;
	return 1000001 + button.button;
}

wxString TGameControl::ConvertControllerAxisToUnicode(SDL_GameControllerAxis axis) {
	// Confirmed (asm lines 457066-457125): a 6-case switch, each case
	// assigning one literal wide string; default (and any axis outside the
	// 6 known ones) leaves it empty. Cases 0/1/4/5 were read directly from
	// the binary's string data ("LEFTX"/"LEFTY"/"TRIGGERLEFT"/
	// "TRIGGERRIGHT"); 2/3 ("RIGHTX"/"RIGHTY") follow the same naming
	// pattern but weren't individually byte-checked.
	switch (axis) {
	case SDL_CONTROLLER_AXIS_LEFTX:
		return wxString(L"LEFTX");
	case SDL_CONTROLLER_AXIS_LEFTY:
		return wxString(L"LEFTY");
	case SDL_CONTROLLER_AXIS_RIGHTX:
		return wxString(L"RIGHTX");
	case SDL_CONTROLLER_AXIS_RIGHTY:
		return wxString(L"RIGHTY");
	case SDL_CONTROLLER_AXIS_TRIGGERLEFT:
		return wxString(L"TRIGGERLEFT");
	case SDL_CONTROLLER_AXIS_TRIGGERRIGHT:
		return wxString(L"TRIGGERRIGHT");
	default:
		return wxString();
	}
}

void TGameControl::StartGameAction(TKeyboardMessageEnum msg, const wxString &/*name*/, int a,
                                   unsigned short /*b*/) {
	// Confirmed (asm lines 457301-457406): `name`/`b` are never read in this
	// function (only used by its caller, HandleKeyEvent, to build up the
	// wxString and passed through for a different purpose). Field id 0x242
	// is unresolved. Stops at the first (a, msg)-matching action, whether
	// or not it actually fires.
	TVisObjRef game = _visionaire->GetGame();
	bool overrideBlock = game.GetBool(kGameExecuteActionsDuringDialog);

	for (const SGameAction &action : _gameActions) {
		if (action.a != a || action.msg != static_cast<int>(msg))
			continue;

		if (action.flag) {
			TGAction::AddRunningAction(action.target);
		} else if (_dialog.IsEmpty() || overrideBlock) {
			bool textBlocking = _currentText != nullptr && _currentText->GetTarget().GetBool(kTextActive);
			if (!textBlocking)
				TGAction::AddRunningAction(action.target);
		}
		return;
	}
}

void TGameControl::UpdateAspectRatio() {
	// Confirmed (asm lines 457414-457458): picks width/height from either
	// renderSize (if g_unlockAspect) or the game data's aspect point (field
	// id 0x7E, meaning unconfirmed), stores them, then reconfigures the
	// inherited TPaintControl surface. TVisObjRef::GetPoint()'s field-id
	// meaning is not resolved - see visobjref.h.
	TVisObjRef game = _visionaire->GetGame();
	const wxPoint *aspectPoint = game.GetPoint(kGameWindowResolution);
	if (g_unlockAspect) {
		_windowWidth = renderSize.width;
		_windowHeight = renderSize.height;
	} else {
		_windowWidth = aspectPoint->x;
		_windowHeight = aspectPoint->y;
	}
	InitControl(_windowWidth, _windowHeight);
}

void TGameControl::InitAfterLoadingScreen() {
	// Confirmed (asm lines 457468-457503): the scene that is the current one (the first scene of the game) is shown - its actions of the
	// beginning run - unless there is none (`test al, al / jz` on IsEmpty(): not empty goes on to ShowScene).
	if (_soundManager != nullptr)
		_soundManager->CleanUp();

	TGScene *scene = _ownedSceneControl.GetScene();
	if (scene->GetRef().IsEmpty())
		return;

	TVisObjRef sceneRef = scene->GetRef();
	_ownedSceneControl.ShowScene(sceneRef, false, false);
}

void TGameControl::SaveEventHandlers() {
	// Confirmed (Deponia_Linux.asm lines 457514-458044) - the inverse of
	// LoadEventHandlers, rebuilding the "type:names;..." specification
	// string (field 0x2F7) from the live handler containers. Per-name mouse
	// filters are pipe-joined after the name itself ("name|f1|f2"), distinct
	// from the comma used between entries - confirmed via the literal
	// separator constants at each append site. Two further single-value
	// categories (animation/text started/stopped) are stored on TGAnimation/
	// TGText themselves, not in any TGameControl container.
	wxString result = L"mainLoop:";
	for (std::size_t i = 0; i < _engineEventHandlerNamesMainLoop.size(); i++) {
		if (i != 0)
			result += L",";
		result += wxString(_engineEventHandlerNamesMainLoop[i]);
	}

	result += L";mouseEvent:";
	for (std::size_t i = 0; i < _mouseEventHandlers.size(); i++) {
		if (i != 0)
			result += L",";
		const TMouseEventHandler &handler = _mouseEventHandlers[i];
		result += handler.name;
		for (unsigned int filterVal : handler.mouseButtonFilter) {
			result += L"|";
			result += CONVTOSTR(static_cast<int>(filterVal));
		}
	}

	result += L";keyEvent:";
	for (std::size_t i = 0; i < _keyboardEventHandlers.size(); i++) {
		if (i != 0)
			result += L",";
		result += _keyboardEventHandlers[i].name;
	}

	result += L";engineEvent:";
	for (std::size_t i = 0; i < _engineEventHandlerNames.size(); i++) {
		if (i != 0)
			result += L",";
		wxString converted;
		toUTF(&converted, _engineEventHandlerNames[i].c_str());
		result += converted;
	}

	result += L";animationStarted:";
	result += TGAnimation::GetEventHandlerAnimStarted();
	result += L";animationStopped:";
	result += TGAnimation::GetEventHandlerAnimStopped();
	result += L";textStarted:";
	result += TGText::GetEventHandlerTextStarted();
	result += L";textStopped:";
	result += TGText::GetEventHandlerTextStopped();

	TVisObjRef game = _visionaire->GetGame();
	game.SetValue(kGameRegisteredEventHandlers, result, TSendEventEnum::kNoEvent);
}

void TGameControl::ExecuteStartingAction() {
	// Confirmed (asm lines 458052-458116): field id 0x170, meaning not
	// resolved.
	TVisObjRef game = _visionaire->GetGame();
	TVisObjRef link = game.GetLink(kGameStartAction);
	if (!link.IsEmpty()) {
		TGAction::AddRunningAction(link);
		TGAction::ContinueRunningActions(false);
	}
}

void TGameControl::InitInterfaces() {
	// Confirmed (asm lines 458124-458250): field id 0x296 and TypeOrder
	// value 1 are both unresolved.
	TVisObjRef game = _visionaire->GetGame();
	TVList links;
	game.GetLinks(kGameInterfaces, TypeOrder::kValue1, links);

	for (TVisionaireObject *object : links)
		_allInterfaces.push_back(new THInterface(TVisObjRef(*object)));
}

void TGameControl::SetCharacterInterfaces() {
	// Confirmed (asm lines 458260-458285).
	for (TGCharacter *character : _characters)
		character->SetInterfaces();
}

void TGameControl::InitFonts() {
	// Confirmed (asm lines 458293-458322): field id 3, flag true - meaning
	// of either not resolved.
	TVList fonts;
	_visionaire->GetList(3, fonts, true);
	GetFontManager()->Initialize(fonts);
}

// The names of the action parts of the plugin that is being loaded, with the numbers of their commands (the original keeps them in a global of
// this name): the Lua file of the plugin registers a function for each by name.
static std::map<std::string, int> fieldsForCurrentPlugin;

// Confirmed (Night of the Rabbit, registeractionpart(lua_State *), the Lua function registerActionPart(name, function)): the function is
// kept in the registry (luaL_ref) and put in TGAction::ActionPartToLuaRef under the number of the command of the name; a name that is
// not one of the plugin's, or something else than a function, gives "%s id not found or wrong arg type".
static int registeractionpart(lua_State *state) {
	const char *name = luaL_checklstring(state, 1, nullptr);
	auto known = fieldsForCurrentPlugin.find(std::string(name));

	if (known != fieldsForCurrentPlugin.end() && lua_type(state, 2) == LUA_TFUNCTION) {
		int reference = luaL_ref(state, LUA_REGISTRYINDEX);

		TGAction::ActionPartToLuaRef[known->second] = reference;
		return 0;
	}

	if (wxLog::loglevel >= 0) {
		wxString text;

		toUTF(&text, name);
		wxLog::logexpanded(L"%s id not found or wrong arg type", text.wc_str());
	}
	return 0;
}

// The plugins of the game (Night of the Rabbit, read in TGameControl::InitScripts: the records of the game's `GamePlugins` that are active).
// A plugin is a folder `plugins/<directory>` with `config.ini` and `player.lua`, or its files are in the data (the directory then ends with
// `#`, as a reference to a file of a container does: the config is that file and the Lua is the record's own text). The config says
// `Name`, `Author`, `Date`, `Version`, `Description` and `ActionParts`: the names of the action parts that the plugin brings, separated by commas.
// Each of them has to be a name in the game's list of the custom action parts (`GameCustomActionParts`); its command number is 10000 plus the
// place of the name in that list (an inference: the original takes the number from the same list). The plugin's Lua then registers a function for each name.
static void loadPlugins(TVisionaireGame &visionaire) {
	TVisObjRef game = visionaire.GetGame();
	TVList plugins;
	std::vector<TCharHolder> customParts;

	game.GetList(kGamePlugins, plugins);
	game.GetStrings(kGameCustomActionParts, customParts);

	wxString root = wxFileName::GetCwd();

	root += wxString(L"/plugins");

	for (TVisionaireObject *plugin : plugins) {
		wxString directory = plugin->GetStr(kPluginDirectory);
		const std::wstring directoryText(directory.wc_str());
		const bool embedded = !directoryText.empty() && directoryText.back() == L'#';
		wxFileConfig config;

		if (!plugin->GetBool(kPluginActive))
			continue;

		if (embedded) {
			TMemoryFile file;

			TComposedFileManager::GetMemoryFile(file, wxFileName(directoryText));
			config = wxFileConfig(reinterpret_cast<const char *>(file.GetBuffer()), file.GetSize(), true);
		} else {
			wxString folder = root + wxString(L"/") + directory;

			if (!wxDir::Exists(folder) || !wxFile::Exists(folder + wxString(L"/config.ini"))) {
				if (wxLog::loglevel >= 0)
					wxLog::logexpanded(L"plugin directory '%s' or files missing", directory.wc_str());
				continue;
			}
			config = wxFileConfig(wxFileName(std::wstring((folder + wxString(L"/config.ini")).wc_str())), true);
		}

		wxString name;
		wxString author;
		wxString date;
		wxString version;
		wxString description;
		wxString actionParts;

		if (!config.Read(wxString(L"Name"), &name)) {
			if (wxLog::loglevel >= 0)
				wxLog::logexpanded(L"plugin info '%s' missing", directory.wc_str());
			continue;
		}

		config.Read(wxString(L"Author"), &author);
		config.Read(wxString(L"Date"), &date);
		config.Read(wxString(L"Version"), &version);
		config.Read(wxString(L"Description"), &description);
		config.Read(wxString(L"ActionParts"), &actionParts);

		// the names of the plugin's action parts, each of them one of the game's custom ones and none twice
		fieldsForCurrentPlugin.clear();

		std::wstring list(actionParts.wc_str());
		size_t start = 0;

		while (start <= list.size() && !list.empty()) {
			size_t end = list.find(L',', start);

			if (end == std::wstring::npos)
				end = list.size();

			wxString part(list.substr(start, end - start).c_str());
			start = end + 1;

			for (size_t i = 0; i < customParts.size(); i++) {
				if (!(customParts[i] == part))
					continue;

				std::string narrow(static_cast<const char *>(part.mb_str()));

				if (fieldsForCurrentPlugin.count(narrow)) {
					if (wxLog::loglevel >= 0)
						wxLog::logexpanded(L"tried to register a claimed action part");
				} else {
					fieldsForCurrentPlugin[narrow] = 10000 + static_cast<int>(i);
				}
				break;
			}
		}

		if (embedded) {
			wxString code = plugin->GetStr(kPluginData);
			std::string narrowCode(static_cast<const char *>(code.mb_str()));

			LuaDoString(narrowCode, IdStrStd(plugin->GetId()));
		} else {
			LuaDoFile(wxFileName(std::wstring((root + wxString(L"/") + directory + wxString(L"/player.lua")).wc_str())));
		}
	}

	fieldsForCurrentPlugin.clear();
}

void TGameControl::InitScripts() {
	// Confirmed (asm lines 458341-458620+). Field ids 0x28B (the game's
	// script-object links, TypeOrder::kValue1), 0x28D (a script "type" flag -
	// only type 1 is executed), and 0x28C (the script's own Lua source text)
	// are unresolved beyond their raw ids. Scripts whose name contains
	// "sha1" are skipped entirely (presumably signature/checksum files, not
	// executable scripts, that happen to live in the same link list).
	wxString luaPath;
	toUTF(&luaPath, "controller.lua");
	if (wxFile::Exists(luaPath)) {
		wxFile file(luaPath);
		long len = file.Length();
		std::string buf;
		buf.resize(static_cast<std::size_t>(len));
		file.Read(buf.empty() ? nullptr : &buf[0], static_cast<unsigned long>(len));
		file.Close();
		LuaDoString(buf, "controller");
	}

	// (Night of the Rabbit) the function that the scripts of the plugins register their action parts with, and the plugins
	if (g_engineVersion >= EngineVersion::k503) {
		lua_pushcclosure(L, registeractionpart, 0);
		lua_setglobal(L, "registerActionPart");
		loadPlugins(*_visionaireGame);
	}

	TVList scriptLinks;
	_visionaire->GetGame().GetLinks(kGameScriptLinks, TypeOrder::kValue1, scriptLinks);
	for (TVisionaireObject *object : scriptLinks) {
		if (object->GetInt(kScriptType) != 1)
			continue;

		wxString sha1Str;
		toUTF(&sha1Str, "sha1");
		wxString nameStr(object->GetName().c_str());
		if (nameStr.Contains(sha1Str))
			continue;

		wxString script = object->GetStr(kScriptScript);
		script.Replace(wxString(L"<br/>"), wxString(L"\n"), true);

		std::string scriptNarrow(static_cast<const char *>(script.mb_str()));
		std::string chunkName = IdStrStd(object->GetId());
		LuaDoString(scriptNarrow, chunkName);
	}
}

TVisionaireGame *TGameControl::GetGameSystem() {
	return _visionaireGame;
}

TVisionaireGame *TGameControl::GetVisionaire() {
	return _visionaireGame;
}

void TGameControl::ScrollToCharacterIfNeeded(const TVisObjRef &character) {
	// Confirmed (asm lines 458931-459278). The character read throughout is
	// _previousCharacter (offset 0x290), not _currentCharacter - see that
	// field's own comment for why they're modeled as separate members
	// despite always holding the same value. Field ids are best-effort names
	// from context, not confirmed beyond their raw ids: 0x263 ("the active
	// character" link - ChangeCharacter/InitCharacters keep it in sync with
	// _currentCharacter/_previousCharacter, same value set at the same time
	// in all three), 0x231 (a "scrolling enabled" toggle), 0x29B/0x29C (an
	// x/y offset added before the visible-area comparisons below), and
	// 0x1D9/0x1DA (horizontal/vertical scroll-direction codes - CenterScene
	// resets both to 0; here, 1=left, 2=right, 3=up, 4=down).
	TVisObjRef game = _visionaire->GetGame();
	TGScene *scene = _ownedSceneControl.GetScene();
	if (scene->IsMenu() || _previousCharacter == nullptr)
		return;

	bool shouldScroll = false;
	if (game.GetLink(kGameScrollCharacter) == character && game.GetBool(kGameScrollCenterCharacter)) {
		TVisObjRef charSceneLink = _previousCharacter->GetRef().GetLink(kCharacterScene);
		shouldScroll = (charSceneLink == scene->GetRef());
	}
	if (!shouldScroll)
		return;

	const FloatPoint &scrollPos = scene->GetFloatScrollPos();
	int worktopWidth = scene->GetWorktopWidth();
	int worktopHeight = scene->GetWorktopHeight();
	const wxSize &visibleSize = scene->GetVisibleSize();

	wxPoint charPos = _previousCharacter->GetPosition();
	wxRect charRect = _previousCharacter->GetCurrentSpriteRect();
	if (charRect.IsEmpty()) {
		charRect.SetLeft(charPos.x);
		charRect.SetWidth(0);
		charRect.SetTop(charPos.y);
		charRect.SetHeight(0);
	}

	int offsetX = game.GetInt(kGameHorizontalScrollDistance);
	int offsetY = game.GetInt(kGameVerticalScrollDistance);

	// Horizontal: the left-scroll is only looked at when the right-scroll did not start.
	bool scrollRight = false;

	if (static_cast<float>(worktopWidth) > visibleSize.width + scrollPos.x) {
		if (static_cast<float>(charRect.GetRight() + offsetX) - scrollPos.x > visibleSize.width) {
			game.SetValue(kGameScrollDirectionHorizontal, 2, TSendEventEnum::kNoEvent);
			scrollRight = true;
		}
	}
	if (!scrollRight && scrollPos.x > 0.0f) {
		if (static_cast<float>(charRect.GetLeft() - offsetX) - scrollPos.x < 0.0f)
			game.SetValue(kGameScrollDirectionHorizontal, 1, TSendEventEnum::kNoEvent);
	}

	// Vertical: scroll-up returns immediately on a match, so scroll-down is
	// only ever checked when scroll-up didn't fire.
	if (scrollPos.y > 0.0f) {
		if (static_cast<float>(charRect.GetTop() - offsetY) - scrollPos.y < 0.0f) {
			game.SetValue(kGameScrollDirectionVertical, 3, TSendEventEnum::kNoEvent);
			return;
		}
	}
	if (static_cast<float>(worktopHeight) > visibleSize.height + scrollPos.y) {
		if (static_cast<float>(charRect.GetBottom() + offsetY) - scrollPos.y > visibleSize.height)
			game.SetValue(kGameScrollDirectionVertical, 4, TSendEventEnum::kNoEvent);
	}
}

// Confirmed (asm lines 459288-460538): the scroll of the scene after the character, or - when the game has a point to
// scroll to (kGameScrollTo) - to that point. Nothing moves while the mouse scrolls the scene (IsScrolling()), without a
// current character in the scene that is shown, in a menu, or while the scene fades. The speed (xspeed, yspeed) eases in
// and out with startspeed when the game has smooth scrolling, else it is 1, -1 or 0 at once. Returns whether the scene
// was moved.
//
// To a point: horizontally with the eased speed (at most speedDownX, the smaller of what is left to scroll and what is
// left to the point, in 1/40 of a step), vertically a whole step at a time. The point is reached when it is less than a
// step away. Then the setting is cleared and the scene scrolls with the mouse again as the scene says.
//
// After the character: kGameScrollDirectionHorizontal/Vertical say what the scene does (0 nothing, 1 left, 2 right; 0 nothing,
// 3 up, 4 down). A character that comes within the scroll distance (kGameHorizontalScrollDistance/VerticalScrollDistance) of
// an edge of the window starts the scroll, if its direction (kCharacterDirection, in degrees) does not point away from
// that edge or it stands still; it goes on until the character is in the middle or the scene cannot go further, or until
// the character walks away from that side.
bool TGameControl::MoveScene() {
	static TTimer scrollTimer;

	TVisObjRef game = _visionaire->GetGame();
	TGScene *scene = _ownedSceneControl.GetScene();

	if (!game.GetBool(kGameScrollTo)) {
		if (IsScrolling() || _currentCharacter == nullptr ||
		    !(_currentCharacter->GetRef().GetLink(kCharacterScene) == scene->GetRef())) {
			scrollTimer.SetTime();
			return false;
		}
	}

	if (scene->IsMenu() || _previousCharacter == nullptr || _ownedSceneControl.FadingToNewScene()) {
		scrollTimer.SetTime();
		return false;
	}

	const FloatPoint scroll = scene->GetFloatScrollPos();
	const int worktopWidth = scene->GetWorktopWidth();
	const int worktopHeight = scene->GetWorktopHeight();
	const wxSize visible = scene->GetVisibleSize();
	const wxPoint target = *game.GetPoint(kGameScrollToPoint);
	const wxPoint position = _previousCharacter->GetPosition();
	wxRect rect = _previousCharacter->GetCurrentSpriteRect();

	if (rect.IsEmpty()) {
		rect.SetLeft(position.x);
		rect.SetWidth(0);
		rect.SetTop(position.y);
		rect.SetHeight(0);
	}

	// the time since the last time, in the units of the scroll speed of the game
	float step = 1.0f;

	if (scrollTimer.GetTime() <= 500)
		step = (float)scrollTimer.GetTime() * _timingValueSeconds;

	const int horizontalDistance = game.GetInt(kGameHorizontalScrollDistance);
	const int verticalDistance = game.GetInt(kGameVerticalScrollDistance);
	const bool smooth = _smoothScrolling;
	const double start = startspeed;
	const double rest = 1.0 - start;
	const float visibleWidth = (float)visible.width;
	const float visibleHeight = (float)visible.height;
	bool moved = false;

	if (game.GetBool(kGameScrollTo)) {
		// to the point
		const float targetX = (float)target.x;

		if ((float)worktopWidth > visibleWidth + scroll.x && targetX > scroll.x) {
			if (target.x < (int)(step + scroll.x)) {
				xspeed = 0.0f;
				scene->AdjustWindowHorizontal(targetX);
			} else {
				float room = ((float)worktopWidth - (visibleWidth + scroll.x)) / step;
				float distance = std::fabs(targetX - scroll.x) / step;

				room = (float)((double)room * 0.025);
				distance = (float)((double)distance * 0.025);

				const float limit = (room < 1.0f) ? room : 1.0f;

				speedDownX = (distance < limit) ? distance : limit;
				xspeed = (float)((double)speedDownX * start + rest * (double)xspeed);

				if (!smooth)
					xspeed = 1.0f;

				scene->AdjustWindowHorizontal(xspeed * step + scroll.x);
				moved = true;
			}
		} else if (scroll.x > 0.0f && scroll.x > targetX) {
			if (target.x > (int)(scroll.x - step)) {
				xspeed = 0.0f;
				scene->AdjustWindowHorizontal(targetX);
			} else {
				float room = scroll.x / step;
				float distance = std::fabs(targetX - scroll.x) / step;

				room = (float)((double)room * 0.025);
				distance = (float)((double)distance * 0.025);

				const float limit = (room < 1.0f) ? room : 1.0f;

				speedDownX = (distance < limit) ? distance : limit;
				xspeed = (float)(rest * (double)xspeed - (double)speedDownX * start);

				if (!smooth)
					xspeed = -1.0f;

				scene->AdjustWindowHorizontal(xspeed * step + scroll.x);
				moved = true;
			}
		}

		const float targetY = (float)target.y;

		if ((float)worktopHeight > visibleHeight + scroll.y && targetY > scroll.y) {
			const float next = step + scroll.y;

			if (target.y < (int)next) {
				scene->AdjustWindowVertical(targetY);
			} else {
				scene->AdjustWindowVertical(next);
				moved = true;
			}
		} else if (scroll.y > 0.0f && scroll.y > targetY) {
			const float next = scroll.y - step;

			if (target.y > (int)next) {
				scene->AdjustWindowVertical(targetY);
			} else {
				scene->AdjustWindowVertical(next);
				moved = true;
			}
		}

		if (!moved) {
			// it is there
			game.SetValue(kGameScrollTo, false, TSendEventEnum::kNoEvent);
			scene->SetIsScrollable(scene->GetRef().GetBool(kSceneScrollOnEdges));
		}
	} else if (!game.GetBool(kGameScrollCenterCharacter)) {
		// (the scene stays where it is)
	} else {
		// after the character
		const unsigned int angle = (unsigned int)_previousCharacter->GetRef().GetInt(kCharacterDirection);
		const int angleNumber = (int)angle;

		if (game.GetInt(kGameScrollDirectionHorizontal) == 0) {
			bool started = false;

			if ((float)worktopWidth > visibleWidth + scroll.x &&
			    (float)(rect.GetRight() + horizontalDistance) - scroll.x > visibleWidth &&
			    (!(angle - 0x5B <= 0xB2) || !_previousCharacter->IsWalking())) {
				game.SetValue(kGameScrollDirectionHorizontal, 2, TSendEventEnum::kNoEvent);
				started = true;
			}

			if (!started && scroll.x > 0.0f && 0.0f > (float)(rect.GetLeft() - horizontalDistance) - scroll.x &&
			    (angle - 0x5A <= 0xB4 || !_previousCharacter->IsWalking()))
				game.SetValue(kGameScrollDirectionHorizontal, 1, TSendEventEnum::kNoEvent);
		} else {
			const bool away = (game.GetInt(kGameScrollDirectionHorizontal) == 2) ? (angle - 0x5B <= 0xB2) : !(angle - 0x5A <= 0xB4);

			if (away && _previousCharacter->IsWalking())
				game.SetValue(kGameScrollDirectionHorizontal, 0, TSendEventEnum::kNoEvent);
		}

		if (game.GetInt(kGameScrollDirectionVertical) == 0) {
			bool started = false;

			if (scroll.y > 0.0f && 0.0f > (float)(rect.GetTop() - verticalDistance) - scroll.y &&
			    (!(angleNumber > 0xB4) || !_previousCharacter->IsWalking())) {
				game.SetValue(kGameScrollDirectionVertical, 3, TSendEventEnum::kNoEvent);
				started = true;
			}

			if (!started && (float)worktopHeight > visibleHeight + scroll.y &&
			    (float)(rect.GetBottom() + verticalDistance) - scroll.y > visibleHeight &&
			    (!(angleNumber <= 0xB3) || !_previousCharacter->IsWalking()))
				game.SetValue(kGameScrollDirectionVertical, 4, TSendEventEnum::kNoEvent);
		} else {
			const bool away = (game.GetInt(kGameScrollDirectionVertical) == 3) ? (angle - 0xB5 <= 0xB2) : (angle - 1 <= 0xB2);

			if (away && _previousCharacter->IsWalking())
				game.SetValue(kGameScrollDirectionVertical, 0, TSendEventEnum::kNoEvent);
		}

		// then the scene moves as the states say
		const int horizontal = game.GetInt(kGameScrollDirectionHorizontal);

		if (horizontal == 0) {
			xspeed = (float)(0.0 * start + rest * (double)xspeed);

			if (!smooth)
				xspeed = 0.0f;
			else if (xspeed != 0.0f)
				scene->AdjustWindowHorizontal(xspeed * step + scroll.x);
		} else if (horizontal == 1) {
			if (scroll.x > 0.0f && 0.0f > (float)(position.x - (visible.width >> 1)) - scroll.x) {
				float room = scroll.x / step;

				room = (float)((double)room * 0.025);
				speedDownX = (room < 1.0f) ? room : 1.0f;
				xspeed = (float)(rest * (double)xspeed - (double)speedDownX * start);

				if (!smooth)
					xspeed = -1.0f;

				scene->AdjustWindowHorizontal(step * xspeed + scroll.x);
				moved = true;
			} else {
				game.SetValue(kGameScrollDirectionHorizontal, 0, TSendEventEnum::kNoEvent);
			}
		} else if (horizontal == 2) {
			if ((float)worktopWidth > scroll.x + visibleWidth &&
			    (float)((visible.width >> 1) + position.x) - scroll.x > visibleWidth) {
				float room = ((float)worktopWidth - (scroll.x + visibleWidth)) / step;

				room = (float)((double)room * 0.025);
				speedDownX = (1.0f > room) ? room : 1.0f;
				xspeed = (float)((double)speedDownX * start + rest * (double)xspeed);

				if (!smooth)
					xspeed = 1.0f;

				scene->AdjustWindowHorizontal(step * xspeed + scroll.x);
				moved = true;
			} else {
				game.SetValue(kGameScrollDirectionHorizontal, 0, TSendEventEnum::kNoEvent);
			}
		}

		const int vertical = game.GetInt(kGameScrollDirectionVertical);

		if (vertical == 0) {
			yspeed = (float)(0.0 * start + rest * (double)yspeed);

			if (!smooth)
				yspeed = 0.0f;
			else if (yspeed != 0.0f)
				scene->AdjustWindowVertical(scroll.y + yspeed * step);
		} else if (vertical == 3) {
			if (scroll.y > 0.0f && 0.0f > (float)(((rect.GetBottom() + rect.GetTop()) >> 1) - (visible.height >> 1)) - scroll.y) {
				float room = scroll.y / step;

				room = (float)((double)room * 0.025);
				speedDownY = (1.0f > room) ? room : 1.0f;
				yspeed = (float)(rest * (double)yspeed - (double)speedDownY * start);

				if (!smooth)
					yspeed = -1.0f;

				scene->AdjustWindowVertical(yspeed * step + scroll.y);
				moved = true;
			} else {
				game.SetValue(kGameScrollDirectionVertical, 0, TSendEventEnum::kNoEvent);
			}
		} else if (vertical == 4) {
			if ((float)worktopHeight > visibleHeight + scroll.y &&
			    (float)(((rect.GetBottom() + rect.GetTop()) >> 1) + (visible.height >> 1)) - scroll.y > visibleHeight) {
				float room = ((float)worktopHeight - (visibleHeight + scroll.y)) / step;

				room = (float)((double)room * 0.025);
				speedDownY = (1.0f > room) ? room : 1.0f;
				yspeed = (float)((double)speedDownY * start + rest * (double)yspeed);

				if (!smooth)
					yspeed = 1.0f;

				scene->AdjustWindowVertical(scroll.y + yspeed * step);
				moved = true;
			} else {
				game.SetValue(kGameScrollDirectionVertical, 0, TSendEventEnum::kNoEvent);
			}
		}
	}

	game.SetValue(kGameScrollPosition, scene->GetScrollPos(), TSendEventEnum::kNoEvent);
	scrollTimer.SetTime();
	return moved;
}

void TGameControl::CenterScene() {
	// Confirmed (asm lines 460533-460715): only proceeds when the current
	// character's scene-link (field id 0x1F7) matches the current scene's
	// own identifying TVisObjRef. Field ids 0x1D9/0x1DA/0x1D6 (all
	// SetValue()d at the end) are unresolved.
	TVisObjRef game = _visionaire->GetGame();
	TGScene *scene = _ownedSceneControl.GetScene();

	TVisObjRef link = _currentCharacter->GetRef().GetLink(kCharacterScene);
	if (!(link == scene->GetRef()))
		return;

	const wxSize &visibleSize = scene->GetVisibleSize();
	wxPoint charPos = _currentCharacter->GetPosition();
	wxRect charRect = _currentCharacter->GetCurrentSpriteRect();

	if (!(charPos == wxPoint{-1, -1})) {
		scene->AdjustWindowHorizontal(static_cast<float>(charPos.x - visibleSize.width / 2));

		int verticalAdjust;
		if (!charRect.IsEmpty() && charRect.GetHeight() > 0)
			verticalAdjust = charRect.GetTop() + charRect.GetHeight() / 2 - visibleSize.height / 2;
		else
			verticalAdjust = charPos.y - visibleSize.height / 2;
		scene->AdjustWindowVertical(static_cast<float>(verticalAdjust));
	}

	game.SetValue(kGameScrollDirectionHorizontal, 0, TSendEventEnum::kNoEvent);
	game.SetValue(kGameScrollDirectionVertical, 0, TSendEventEnum::kNoEvent);
	game.SetValue(kGameScrollPosition, scene->GetScrollPos(), TSendEventEnum::kNoEvent);
}

void TGameControl::SetOnScrollDestination() {
	// Confirmed (asm lines 460720-460821): field ids 0x1D7 (a scroll
	// adjustment point), 0x1D6 (write-back of the resulting scroll pos),
	// 0x231 (whether to re-center), and 0x1D8 (cleared afterward) are all
	// unresolved. GetPoint() is called twice (once per axis) in the
	// original - matched here rather than caching, since our TVisObjRef
	// stub always returns the same value anyway.
	TVisObjRef game = _visionaire->GetGame();
	TGScene *scene = _ownedSceneControl.GetScene();

	scene->AdjustWindowHorizontal(static_cast<float>(game.GetPoint(kGameScrollToPoint)->x));
	scene->AdjustWindowVertical(static_cast<float>(game.GetPoint(kGameScrollToPoint)->y));

	game.SetValue(kGameScrollPosition, scene->GetScrollPos(), TSendEventEnum::kNoEvent);
	if (game.GetBool(kGameScrollCenterCharacter))
		CenterScene();

	TVisObjRef game2 = _visionaire->GetGame();
	game2.SetValue(kGameScrollTo, false, TSendEventEnum::kNoEvent);
}

void TGameControl::HandleCharacters() {
	// Confirmed (asm lines 460829-460866): skipped entirely while the scene
	// is a menu.
	if (GetScene()->IsMenu())
		return;
	for (TGCharacter *character : _characters) {
		character->WalkWay();
		character->UpdateCharacter();
	}
}

void TGameControl::SetAllCharactersOnDestination() {
	// Confirmed (asm lines 460874-460902).
	for (TGCharacter *character : _characters)
		character->SetOnDestination();
}

void TGameControl::ResetState() {
	// Confirmed (asm lines 460910-460953): field id 0x1E6 on the game's
	// TVisObjRef, meaning unconfirmed.
	_objectManager.ResetCurrentObject();
	_objectManager.ResetEventInfo();
	TVisObjRef game = _visionaire->GetGame();
	game.ClearLink(kGameSavedObject, false);
	_objectManager.RemoveItem(true);
	_pendingItems.clear();
}

const TGDialog *TGameControl::GetDialog() const {
	return &_dialog;
}

void TGameControl::StartDialog(const TVisObjRef &dialog) {
	// Confirmed (asm lines 460983-461073): only a game without a dialog starts one (the test in the asm is
	// "is the dialog empty": the rest of the function is reached by the jnz). Field ids 0x11B (the
	// character's dialog cursor) and 0x1DC (the game's dialog link).
	if (!_dialog.IsEmpty())
		return;

	TVisObjRef cursorLink = _currentCharacter->GetRef().GetLink(kCharacterDialogCursor);
	GetCursorControl()->SetCursor(PackVisId(cursorLink.GetId()), true);

	TVisObjRef game = _visionaire->GetGame();
	game.SetLink(kGameDialog, dialog, true);

	_dialog.SetDialog(dialog);
}

void TGameControl::EndDialog() {
	// Confirmed (asm lines 461079-461192): field ids 0x1DC (matches
	// StartDialog's) and 0x262, both unresolved.
	if (_dialog.IsEmpty())
		return;

	_dialog.Clear();

	TVisObjRef game = _visionaire->GetGame();
	game.ClearLink(kGameDialog, true);

	TVisObjRef link = _visionaire->GetGame().GetLink(kGameActiveCommand);
	if (!link.IsEmpty())
		GetCursorControl()->SetCursor(false, PackVisId(link.GetId()), false);
}

void TGameControl::StartText(const TVisObjRef &text, TGCharacter *character, TextAlignmentEnum alignment,
                             const TVisObjRef &target, const wxPoint &pos) {
	// Confirmed (asm lines 461200-461415): dedupes against an existing
	// active text with the same speaker, drops any current text, creates
	// the new one, and keeps it as _currentText only if its target reads
	// as "displayed" (field id 0x211) - otherwise discards it immediately.
	if (character != nullptr) {
		for (auto it = _activeTexts.begin(); it != _activeTexts.end(); ++it) {
			if ((*it)->GetSpeaker() == character) {
				(*it)->ClearText();
				delete *it;
				_activeTexts.erase(it);
				break;
			}
		}
	}

	if (_currentText != nullptr) {
		delete _currentText;
		TVisObjRef game = _visionaire->GetGame();
		game.ClearLink(kGameCurrentText, true);
		_currentText = nullptr;
	}

	TVisObjRef activeObject = _visionaire->CreateActiveObject(0x18, text);
	TVisObjRef emptyObject = _visionaire->GetEmptyObject();
	_currentText = new THText(activeObject, text, character, emptyObject, alignment, target, pos, false, true);

	if (_currentText->GetTarget().GetBool(kTextActive)) {
		TVisObjRef game = _visionaire->GetGame();
		game.SetLink(kGameCurrentText, _currentText->GetTarget(), true);
	} else {
		delete _currentText;
		_currentText = nullptr;
	}
}

void TGameControl::StartBackgroundText(const TVisObjRef &text, TGCharacter *character, TextAlignmentEnum alignment,
                                       const TVisObjRef &target, const wxPoint &pos) {
	// Confirmed (asm lines 461420-461589): skips creating a duplicate when
	// `character` is already speaking - either as _currentText, or as one
	// of the active texts - matched by TGText::GetSpeaker() pointer
	// equality. Type id 0x18 (matches StartObjectText's CreateActiveObject
	// call) and the two trailing THText constructor bools are unresolved.
	if (character != nullptr) {
		if (_currentText != nullptr && _currentText->GetTarget().GetBool(kTextActive) &&
		        _currentText->GetSpeaker() == character)
			return;

		for (TGText *activeText : _activeTexts) {
			if (activeText->GetSpeaker() == character)
				return;
		}
	}

	TVisObjRef activeObject = _visionaire->CreateActiveObject(0x18, text);
	TVisObjRef emptyObject = _visionaire->GetEmptyObject();
	THText *newText = new THText(activeObject, text, character, emptyObject, alignment, target, pos, true, true);
	_activeTexts.push_back(newText);
}

void TGameControl::ReattachSceneObjectTexts() {
	// Confirmed (asm lines 461599-461666): the texts of the scene whose owner is an object (table 6)
	// are given to the object again.
	for (TGText *text : _sceneTexts) {
		TVisObjRef linked = text->GetTarget().GetLink(kTextOwner);
		if (linked.GetId()[3] != 6)
			continue;
		if (TManagedObject *object = _ownedSceneControl.GetScene()->GetObject(linked))
			object->SetText(text);
	}
}

bool TGameControl::IsTextActive(const TVisObjRef &text) const {
	// Confirmed (asm lines 461674-461739).
	if (_currentText == nullptr)
		return false;
	if (!(_currentText->GetDataObject() == text))
		return false;
	return _currentText->GetTarget().GetBool(kTextActive);
}

bool TGameControl::IsNoTextDisplayed() const {
	// Confirmed (asm lines 461747-461777): a text counts as "displayed"
	// when its target's GetBool(kTextActive) is set; otherwise fall back to
	// whether a dialog is active.
	if (_currentText != nullptr && _currentText->GetTarget().GetBool(kTextActive))
		return false;
	return _dialog.IsEmpty();
}

bool TGameControl::IsTalking(const TVisObjRef &character) const {
	// Confirmed (asm lines 461785-461846): a text with no speaker
	// (GetSpeaker() == nullptr) never counts as this character talking,
	// regardless of its target.
	for (TGText *text : _activeTexts) {
		TGCharacter *speaker = text->GetSpeaker();
		if (speaker != nullptr && speaker->GetRef() == character)
			return true;
	}
	return false;
}

void TGameControl::ClearTexts() {
	// Confirmed (asm lines 461872-461993): drains _activeTexts and
	// _sceneTexts (ClearText() then delete on each), then separately
	// discards _currentText (delete only, no ClearText()) and clears
	// its game-data link (field id 0x1DD, matching ClearCurrentText).
	for (TGText *text : _activeTexts) {
		text->ClearText();
		delete text;
	}
	_activeTexts.clear();

	for (TGText *text : _sceneTexts) {
		text->ClearText();
		delete text;
	}
	_sceneTexts.clear();

	if (_currentText != nullptr) {
		delete _currentText;
		_currentText = nullptr;
		TVisObjRef game = _visionaire->GetGame();
		game.ClearLink(kGameCurrentText, true);
	}
}

void TGameControl::ClearCurrentText() {
	// Confirmed (asm lines 462001-462040): field id 0x1DD, meaning not
	// resolved.
	if (_currentText != nullptr) {
		delete _currentText;
		_currentText = nullptr;
		TVisObjRef game = _visionaire->GetGame();
		game.ClearLink(kGameCurrentText, true);
	}
}

void TGameControl::ClearText(const TVisObjRef &text) {
	// Confirmed (asm lines 462048-462150): removes at most one matching
	// entry from _activeTexts (by GetDataObject() equality), then
	// separately clears _currentText too if it also matches.
	for (auto it = _activeTexts.begin(); it != _activeTexts.end(); ++it) {
		TGText *activeText = *it;
		if (activeText->GetDataObject() == text) {
			activeText->ClearText();
			delete activeText;
			_activeTexts.erase(it);
			break;
		}
	}

	if (_currentText != nullptr && _currentText->GetDataObject() == text)
		ClearCurrentText();
}

void TGameControl::ClearObjectText(const TVisObjRef &object) {
	// Confirmed (asm lines 462158-462228): find the one scene text whose
	// target's GetLink(kTextOwner) matches `object`, discard and remove it, then
	// stop (only ever removes at most one entry).
	for (auto it = _sceneTexts.begin(); it != _sceneTexts.end(); ++it) {
		TGText *text = *it;
		if (text->GetTarget().GetLink(kTextOwner) == object) {
			delete text;
			_sceneTexts.erase(it);
			return;
		}
	}
}

void TGameControl::StartObjectText(const TVisObjRef &text, const TVisObjRef &object, TextAlignmentEnum alignment,
                                   const TVisObjRef &target, const wxPoint &pos) {
	// Confirmed (asm lines 462233-462396): clears any existing scene text
	// of the object, creates a new THText and adds it to _sceneTexts,
	// then attaches it to whichever managed object claims `text` - the
	// scene itself, the current character (only tried when the object id's
	// 4th byte is 0 - meaning unconfirmed), or failing that, whichever
	// active interface recognizes it. Type id 0x18 (passed to
	// CreateActiveObject) and the two trailing THText constructor bools
	// are unresolved.
	ClearObjectText(object);

	TVisObjRef activeObject = _visionaire->CreateActiveObject(0x18, text);
	THText *newText = new THText(activeObject, text, nullptr, object, alignment, target, pos, true, false);
	_sceneTexts.push_back(newText);

	TManagedObject *managed = _ownedSceneControl.GetScene()->GetObject(object);
	if (managed == nullptr && object.GetId()[3] == 0)
		managed = GetCharacterPointerEx(object);
	if (managed == nullptr) {
		for (TGInterface *interface : _activeInterfaces) {
			managed = interface->GetObject(object);
			if (managed != nullptr)
				break;
		}
	}
	if (managed != nullptr)
		managed->SetText(newText);
}

const wxFileName &TGameControl::GetGamePath() const {
	// Confirmed (asm line 462534): returns the member by reference.
	return _gamePath;
}

bool TGameControl::IsClearingAnimations() const {
	// Confirmed (asm line 462551): plain field access, set true by the
	// destructor before it tears anything down (see ~TGameControl below).
	return _isClearingAnimations;
}

bool TGameControl::SavegameExists(int slot) {
	// Confirmed (asm lines 462562-462679): slot has 3 special negative
	// values in addition to real (>=0) slot numbers - -1 asks the current
	// scene which savegame is selected, -2 asks which one is at
	// _savegameClickPos, -3 asks whether any savegame exists at all
	// (a static query, no specific slot). Any other negative value is a
	// logic error (x_assert(false) in the original).
	if (slot == -1) {
		TMSavegame *selected = _ownedSceneControl.GetScene()->GetSelectedSavegame(false);
		return selected != nullptr && selected->Exists();
	}
	if (slot == -2) {
		TMSavegame *found = _ownedSceneControl.GetScene()->GetSavegameAt(_savegameClickPos);
		return found != nullptr && found->Exists();
	}
	if (slot == -3)
		return TMSavegame::SavegameExists();

	TMSavegame save(true, slot, 0, 0, _visionaireGame);
	return save.Exists();
}

bool TGameControl::DeleteSavegame(int slot) {
	// Confirmed (asm lines 462687-462773): slot==-1 deletes the scene's
	// currently-selected savegame; any other slot deletes that numbered
	// save directly.
	if (slot == -1) {
		TGScene *scene = _ownedSceneControl.GetScene();
		TMSavegame *selected = scene->GetSelectedSavegame(false);
		if (selected == nullptr || !selected->Delete())
			return false;
		scene->DeleteSelectedSavegame();
		return true;
	}

	TMSavegame save(true, slot, 0, 0, _visionaireGame);
	return save.Delete();
}

void TGameControl::Save() {
	// Confirmed (asm lines 462781-462971): field ids 0x219 (the save name),
	// 0x1D5/0x1D6 (last playable scene + position), and 0x1DC (matches
	// StartDialog/EndDialog's active-dialog link) are all unresolved.
	TVisObjRef game = _visionaire->GetGame();

	TVisObjRef sceneLink = _currentCharacter->GetRef().GetLink(kCharacterScene);
	wxString saveName = TMSavegame::MakeSaveGameName(sceneLink);
	game.SetValue(kGameSaveGameName, saveName, TSendEventEnum::kSendEvent);

	TVisObjRef lastScene;
	wxPoint lastPos{};
	_ownedSceneControl.GetLastPlayableSceneParams(lastScene, lastPos);
	game.SetLink(kGameCurrentScene, lastScene, false);
	game.SetValue(kGameScrollPosition, lastPos, TSendEventEnum::kNoEvent);
	game.SetLink(kGameDialog, _dialog.GetTarget(), false);

	if (_currentText != nullptr)
		_currentText->Save();
	for (TGText *text : _activeTexts)
		text->Save();
	for (TGText *text : _sceneTexts)
		text->Save();

	TGAction::SaveActions();
	TGAnimation::SaveAnimations();

	for (TGCharacter *character : _characters)
		character->Save();

	SaveEventHandlers();
	SaveGlobalScriptVariables(*_visionaireGame);
}

void TGameControl::SaveGame(int slot) {
	// Confirmed (asm lines 462981-463264). slot==-1 saves over the scene's
	// currently-selected savegame (bails out if there isn't one); any other
	// slot creates and owns a new numbered TMSavegame, deleted again at the
	// end of this function. Field id 0x1D5 matches Save()'s own "last
	// playable scene" field, overwritten here with the definitive scene
	// reference right before persisting.
	TMSavegame *savegame;
	if (slot != -1) {
		savegame = new TMSavegame(true, slot, 0, 0, _visionaireGame);
	} else {
		savegame = _ownedSceneControl.GetScene()->GetSelectedSavegame(true);
		if (savegame == nullptr)
			return;
	}

	TTimer timer1;
	TTimer timer2;
	timer1.SetTime();
	timer2.SetTime();
	Save();

	// fileName is populated but never read again afterward - kept for
	// fidelity even though its purpose here is unclear (possibly vestigial
	// debug/profiling instrumentation, like the two unused timers above).
	wxFileName fileName;
	int nr = savegame->GetSavegameNr();
	fileName.SetFullName(wxString(L"vtp_savedata" + std::to_wstring(nr) + L".xml"));

	TXMLStringWriter xmlWriter;
	_visionaire->SaveSaveGame(xmlWriter);
	savegame->SaveGame(xmlWriter);
	TTempFile::DeleteTempFiles();
	_visionaire->ResetActiveData(eVisionaireTable::kValue34);

	if (slot != -1)
		delete savegame;

	TVisObjRef gameRef = _visionaire->GetGame();
	gameRef.SetLink(kGameCurrentScene, _ownedSceneControl.GetScene()->GetRef(), false);
}

bool TGameControl::UnregisterEventHandlerMainLoop(const wxString &name) {
	for (size_t i = 0; i < _engineEventHandlerNamesMainLoop.size(); ++i) {
		if (_engineEventHandlerNamesMainLoop[i] == name.ToStdWstring()) {
			_engineEventHandlerNamesMainLoop.erase(_engineEventHandlerNamesMainLoop.begin() +
			                                       static_cast<long>(i));
			return true;
		}
	}
	return false;
}

void TGameControl::UpdateRandomTimers() {
	// Confirmed (asm lines 463363-463466): iterates a COPY of the scene's
	// character list (matching a std::vector<TGCharacter*> destructor call
	// in the exception-cleanup path), not the live one - presumably so a
	// timer callback can safely add/remove characters mid-iteration.
	std::vector<TGCharacter *> characters = _ownedSceneControl.GetScene()->GetCharacters();
	for (TGCharacter *character : characters)
		character->CheckRandomTimer();
}

void TGameControl::UpdateWalkingSounds() {
	// Confirmed (asm lines 463474-463680) - previously deliberately deferred
	// (see NOTES.md) pending identification of the unresolved virtual call
	// this makes on _soundManager (TSoundBase::SetStats(), vtable slot 0x70). Rate-limited to run at most once every
	// 500ms via a function-local static timer. Field id 0x2ED (a character's
	// walking-sound volume, clamped to [0,100]) is unresolved beyond that.
	// The pan calculation (a character's on-screen x position relative to
	// the viewport, mapped to [-100,100]) is confirmed exactly via its
	// derivation, not approximated.
	static TTimer updateTimer;

	if (updateTimer.GetTime() <= 499)
		return;
	if (_soundManager == nullptr) {
		updateTimer.SetTime();
		return;
	}

	TGScene *scene = _ownedSceneControl.GetScene();
	std::vector<TGCharacter *> characters = scene->GetCharacters();
	int scrollX = scene->GetScrollPos().x;
	int visibleWidth = scene->GetVisibleSize().width;
	float panDivisor = static_cast<float>(visibleWidth) / 200.0f;

	for (TGCharacter *character : characters) {
		if (!character->IsWalkingSoundPlaying())
			continue;

		wxPoint charPos = character->GetPosition();
		int dx = charPos.x - scrollX;
		float distFactor = (dx < 0) ? 0.0f : static_cast<float>(std::min(dx, visibleWidth));
		int pan = static_cast<int>(distFactor / panDivisor - 100.0f);

		float rawVolume = character->GetRef().GetFloat(kCharacterSize);
		int volume;
		if (rawVolume > 100.0f)
			volume = 100;
		else if (rawVolume < 0.0f)
			volume = 0;
		else
			volume = static_cast<int>(rawVolume);

		wxFileName walkSound = character->GetWalkingSound();
		_soundManager->SetStats(walkSound, volume, pan, TSoundTypeEnum::kSound2, false, 0);
	}

	updateTimer.SetTime();
}

bool TGameControl::PreLoad(wxString &filePath, wxString &warning, bool isEditor) {
	// Confirmed (asm lines 463692-464965) - see the header declaration's own
	// comment for the parameter-naming notes. Resolves filePath to an
	// absolute path under the resources directory if it wasn't one already,
	// sniffs the file to decide whether it's a password-protected container
	// (extension "vis"/"exe"/"ved", or a "VIS3" magic header) or a plain
	// data file, then loads it either via TComposedFileManager or directly
	// via TVisionaire::Load. The name of the data file of a container is
	// the file with the extension "<ext>#v#-01#<index of the last entry, 5
	// digits>#". The rare sub-case where field 0x323's string list comes back
	// empty (a 5-pair TComposedFileManager::Init overload, asm lines
	// 464411-464478) is implemented from its confirmed field ids alone,
	// without independently verifying how those 5 (path, int) pairs are
	// actually used downstream.
	_gamePath.Assign(filePath);
	if (!_gamePath.IsAbsolute()) {
		TStandardPaths paths;
		wxString resourcesDir = paths.GetResourcesDir(false);
		_gamePath = wxFileName((resourcesDir + wxString(L"/")).ToStdWstring(), filePath.ToStdWstring());
	}

	if (!_gamePath.IsOk())
		return false;

	TFile file;
	file.OpenRead(_gamePath);
	char magic[5] = "EOF_";
	file.ReadByte(magic[0]);
	file.ReadByte(magic[1]);
	file.ReadByte(magic[2]);
	file.ReadByte(magic[3]);
	magic[4] = 0;
	file.Close();

	warning = wxString();

	// Engine 5.3 (asm lines 490885-491540): the kind of file is told by its first four bytes alone ("<?xm" an XML project, "VBIN" a binary
	// one, "VIS3" and "VIS5" a container; 5.0.x also took the extensions vis, exe and ved for a container). The project of a VIS5
	// container is the entry "game.veb" (found by the hash of that name); of a VIS3 one the last entry.
	bool isVis3 = magic[0] == 'V' && magic[1] == 'I' && magic[2] == 'S' && magic[3] == '3';
	bool isVis5 = magic[0] == 'V' && magic[1] == 'I' && magic[2] == 'S' && magic[3] == '5';

	bool isContainer = isVis3 || isVis5;

	if (g_engineVersion < EngineVersion::k53) {
		wxString ext = _gamePath.GetExt();

		isContainer = isContainer || ext.CmpNoCase(wxString(L"vis")) == 0 || ext.CmpNoCase(wxString(L"exe")) == 0 ||
		              ext.CmpNoCase(wxString(L"ved")) == 0;
	}

	if (isContainer) {
		warning = passw;
		if (!TComposedFileManager::InitMainContainer(_gamePath, warning))
			return false;

		if (isVis5) {
			filePath = wxString(L"game.veb");
		} else {
			TComposedFile *container = TComposedFileManager::GetMainContainer();
			int numEntries = container->GetNumberOfEntries();
			int entryIndex = (numEntries == 0) ? 0 : (numEntries - 1);

			wxFileName altFile(filePath.ToStdWstring());
			wchar_t indexText[32];
			swprintf(indexText, 32, L"%05ld", static_cast<long>(entryIndex));
			wxString newExt = altFile.GetExt() + wxString(L"#v#-01#") + wxString(indexText) + wxString(L"#");
			altFile.SetExt(newExt);
			filePath = altFile.GetFullPath();
		}
	} else if ((magic[0] == '<' && magic[1] == '?' && magic[2] == 'x' && magic[3] == 'm') ||
	           (magic[0] == 'V' && magic[1] == 'B' && magic[2] == 'I' && magic[3] == 'N')) {
		filePath = _gamePath.GetFullPath();
	}

	if (!_gamePath.FileExists())
		return false;

	_gamePath.SetCwd();
	SLoadingScreen loadingScreen;
	TVisObjRef currentRef;
	wxFileName loadFile(filePath.ToStdWstring());
	int unusedFlag = 0;
	bool loadOk = _visionaire->Load(loadFile, warning, eSaveGame::kValue0, TLoadingTypeEnum::kValue0, &unusedFlag,
	                                nullptr, nullptr);
	if (!loadOk)
		return false;

	g_projectVersion = unusedFlag;
	currentRef = _visionaire->GetGame();
	if (currentRef.IsEmpty()) {
		if (isEditor)
			SetLoadingScreen(loadingScreen);
	} else {
		TVList list15;
		_visionaire->GetList(kParentLink, list15, false);
		TVisObjRef pickedRef = list15.empty() ? currentRef : TVisObjRef(list15.front());
		if (isEditor)
			FillLoadingScreen(loadingScreen, pickedRef);
	}

	std::vector<TCharHolder> strings;
	currentRef.GetStrings(kGameContainers, strings);
	if (!strings.empty()) {
		TComposedFileManager::Init(_gamePath, passw, strings);
	} else {
		// (the order of the parameters of Init(): the game's, the scenes', the characters', the interfaces' and the movies'
		// containers; the arguments are evaluated from the last to the first in the original: asm 464380-464478)
		TComposedFileManager::Init(_gamePath, passw, currentRef.GetInt(kGameGameComposedFiles), wxFileName(currentRef.GetPath(kGameGameComposedFile)),
		                           currentRef.GetInt(kGameSceneComposedFiles), wxFileName(currentRef.GetPath(kGameSceneComposedFile)),
		                           currentRef.GetInt(kGameCharacterComposedFiles), wxFileName(currentRef.GetPath(kGameCharacterComposedFile)),
		                           currentRef.GetInt(kGameInterfaceComposedFiles), wxFileName(currentRef.GetPath(kGameInterfaceComposedFile)),
		                           currentRef.GetInt(kGameMovieComposedFiles), wxFileName(currentRef.GetPath(kGameMovieComposedFile)));
	}

	return true;
}

void TGameControl::AdjustInterfacesOnScreen(bool force, TPaintControl *scene) {
	// Confirmed (asm lines 464975-465524). Refreshes the current character's
	// own interfaces' item lists (field 0x297) when the character has
	// changed since the last call, then - unless a specific `scene` was
	// requested and isn't currently active - repositions every active
	// interface according to its own field 0x13A (position mode, see
	// TInterfacePositionEnum) and field 0x144 (a margin/reserved-space
	// amount for the docking modes), before giving whatever screen space is
	// left over to the current scene. Field id 0x1DF (an "always centered"/
	// manual-positioning-override toggle checked once per call, not per
	// interface) is unresolved beyond its call shape.
	if (_lastInterfaceCharacter != _currentCharacter) {
		_lastInterfaceCharacter = _currentCharacter;
		TVList items;
		_currentCharacter->GetRef().GetLinks(kCharacterItems, TypeOrder::kValue0, items);
		for (TGInterface *interface : _currentCharacter->GetInterfaces())
			interface->UpdateItems(items);
	}

	if (scene != nullptr) {
		bool found = false;
		for (TGInterface *interface : _activeInterfaces) {
			if (interface == scene) {
				found = true;
				break;
			}
		}
		if (!found)
			return;
	}

	int windowWidth = 0;
	int windowHeight = 0;
	GetWindowSize(&windowWidth, &windowHeight);
	TGScene *ownedScene = _ownedSceneControl.GetScene();
	bool isMenu = ownedScene->IsMenu();

	bool overrideAll = false;
	if (!isMenu) {
		TVisObjRef game = _visionaire->GetGame();
		overrideAll = game.GetBool(kGameHideInterfaces);
	}

	int remainingWidth = windowWidth;
	int remainingHeight = windowHeight;
	int accumX = 0;
	int accumY = 0;

	if (!isMenu && !_activeInterfaces.empty()) {
		for (TGInterface *interface : _activeInterfaces) {
			if (interface->GetRef().IsEmpty() || !interface->IsActive() || overrideAll)
				continue;

			int margin = interface->GetRef().GetInt(kInterfaceSize);
			auto posMode = static_cast<TInterfacePositionEnum>(interface->GetRef().GetInt(kInterfaceDisplacement));

			int x = 0;
			int y = 0;
			switch (posMode) {
			case TInterfacePositionEnum::kDockTopStacked:
				if (margin > 0) {
					y = accumY;
					remainingHeight -= margin;
					accumY += margin;
				} else {
					int h = interface->GetWorktopHeight();
					y = accumY;
					remainingHeight -= h;
					accumY += h;
				}
				break;
			case TInterfacePositionEnum::kDockBottomStacked:
				if (margin > 0) {
					y = (accumY + remainingHeight) - interface->GetWorktopHeight();
					remainingHeight -= margin;
				} else {
					int h = interface->GetWorktopHeight();
					remainingHeight -= h;
					y = remainingHeight + accumY;
				}
				break;
			case TInterfacePositionEnum::kDockTopRow:
				if (margin > 0) {
					x = accumX;
					remainingWidth -= margin;
					accumX += margin;
				} else {
					int w = interface->GetWorktopWidth();
					x = accumX;
					remainingWidth -= w;
					accumX += w;
				}
				break;
			case TInterfacePositionEnum::kFixedReserveWidth: {
				remainingWidth -= (margin > 0) ? margin : interface->GetWorktopWidth();
				const wxPoint *pt = interface->GetRef().GetPoint(kInterfaceOffset);
				x = pt->x;
				y = pt->y;
				break;
			}
			case TInterfacePositionEnum::kFixed: {
				const wxPoint *pt = interface->GetRef().GetPoint(kInterfaceOffset);
				x = pt->x;
				y = pt->y;
				break;
			}
			case TInterfacePositionEnum::kDraggableClamped: {
				const wxPoint *pt = interface->GetRef().GetPoint(kInterfaceOffset);
				if (force && interface == scene) {
					const wxPoint &mousePos = GetMousePos();
					x = mousePos.x - pt->x;
					y = mousePos.y - pt->y;
				} else {
					const wxPoint &origin = interface->GetOrigin();
					x = origin.x;
					y = origin.y;
				}
				if (x < 0)
					x = 0;
				else if (windowWidth < interface->GetWorktopWidth() + x)
					x = windowWidth - interface->GetWorktopWidth();
				if (y < 0)
					y = 0;
				else if (windowHeight < interface->GetWorktopHeight() + y)
					y = windowHeight - interface->GetWorktopHeight();
				break;
			}
			}

			wxPoint pos{x, y};
			interface->GetRef().SetValue(kInterfacePosition, pos, TSendEventEnum::kSendEvent);
			interface->SetOrigin(x, y);

			int worktopHeight = interface->GetWorktopHeight();
			int worktopWidth = interface->GetWorktopWidth();
			interface->SetWorktopSize(worktopWidth, worktopHeight);

			int visibleWidth = (windowWidth < worktopWidth + x) ? (windowWidth - x) : worktopWidth;
			int visibleHeight = (windowHeight < worktopHeight + y) ? (windowHeight - y) : worktopHeight;
			interface->SetVisibleSize(visibleWidth, visibleHeight);
		}
	}

	ownedScene->SetOrigin(accumX, accumY);
	ownedScene->SetVisibleSize(remainingWidth, remainingHeight);

	const FloatPoint &scrollPos = ownedScene->GetFloatScrollPos();
	ownedScene->AdjustWindowHorizontal(scrollPos.x);
	ownedScene->AdjustWindowVertical(scrollPos.y);

	TVisObjRef game = _visionaire->GetGame();
	game.SetValue(kGameScrollPosition, wxPoint{static_cast<int>(scrollPos.x), static_cast<int>(scrollPos.y)},
	              TSendEventEnum::kNoEvent);
}

void TGameControl::SetInterfaces() {
	// Confirmed (asm lines 465533-465671): rebuilds _activeInterfaces from
	// the current character's own interface list, calling
	// RemoveSpritesAndAnimations() on any interface that's leaving the
	// active set (not present in the new list) before replacing the list
	// wholesale.
	std::list<TGInterface *> newInterfaces = _currentCharacter->GetInterfaces();

	for (TGInterface *active : _activeInterfaces) {
		bool stillActive = false;
		for (TGInterface *candidate : newInterfaces) {
			if (candidate->GetRef() == active->GetRef()) {
				stillActive = true;
				break;
			}
		}
		if (!stillActive)
			active->RemoveSpritesAndAnimations();
	}

	_activeInterfaces.clear();
	for (TGInterface *interface : newInterfaces) {
		interface->SetObjectsActive(false);
		_activeInterfaces.push_back(interface);
	}
}

void TGameControl::SetCharacterActiveCommand() {
	// Confirmed (asm lines 465679-465841): field ids 0x25F, 0x205, and 0x262
	// are all unresolved. Stops at the first interface with a non-empty
	// 0x25F link, whether or not it matches the character's own 0x205 link.
	if (_currentCharacter == nullptr)
		return;

	for (TGInterface *interface : _currentCharacter->GetInterfaces()) {
		TVisObjRef link = interface->GetRef().GetLink(kInterfaceActiveCommand);
		if (link.IsEmpty())
			continue;

		TVisObjRef commandLink = _currentCharacter->GetRef().GetLink(kCharacterActiveCommand);
		if (commandLink == link) {
			TVisObjRef game = _visionaire->GetGame();
			game.SetLink(kGameActiveCommand, link, true);
		} else {
			_currentCharacter->GetRef().SetLink(kCharacterActiveCommand, link, true);
		}
		return;
	}
}

void TGameControl::ChangeCharacter(const TVisObjRef &character, bool immediate, const TVisObjRef &scene) {
	// Confirmed (asm lines 465849-466072). Field ids 0x1D4/0x263 and the
	// meaning of _previousCharacter are unresolved.
	if (!(_currentCharacter->GetRef() == character)) {
		TGCharacter *newChar = GetCharacter(character);
		for (TGCharacter *candidate : _characters) {
			if (candidate->GetRef() == newChar->GetRef()) {
				_currentCharacter->SetRandomTime();
				_currentCharacter = candidate;
				_previousCharacter = candidate;

				TVisObjRef game = _visionaire->GetGame();
				game.SetLink(kGameCurrentCharacter, candidate->GetRef(), false);
				TVisObjRef game2 = _visionaire->GetGame();
				game2.SetLink(kGameScrollCharacter, candidate->GetRef(), false);

				_currentCharacter->SetRandomTime();
				ResetState();
				SetInterfaces();
				SetCharacterActiveCommand();
				break;
			}
		}
	}

	TVisObjRef targetScene = scene.IsEmpty() ? _currentCharacter->GetRef().GetLink(kCharacterScene) : scene;

	TGScene *currentScene = _ownedSceneControl.GetScene();
	if (targetScene == currentScene->GetRef()) {
		AdjustInterfacesOnScreen(false, nullptr);
		ScrollToCharacterIfNeeded(character);
	} else {
		_ownedSceneControl.ShowScene(targetScene, immediate, false);
	}

	if (_lastMousePos.x != -1 || _lastMousePos.y != -1)
		HandleMouseMove(_lastMousePos, false);
}

std::list<TGInterface *> TGameControl::GetActiveInterfaces() const {
	// Confirmed (asm lines 466080-466133): a plain copy.
	return _activeInterfaces;
}

std::list<TGInterface *> TGameControl::GetAllInterfaces() const {
	// Confirmed (asm lines 466141-466193): a plain copy.
	return _allInterfaces;
}

bool TGameControl::InitCharacters() {
	// Confirmed (asm lines 466201-466735): every character is put in the scene of its start object (kCharacterStartObject), at
	// the place (kObjectPosition) and with the direction (kObjectDirection, 0x10E when unset) of that object; the character
	// the game starts with (kGameFirstCharacter) becomes the current one.
	TVList characterList;
	_visionaire->GetList(0, characterList, false);
	if (characterList.empty()) {
		if (wxLog::loglevel >= 0)
			wxLog::logexpanded(L"There must be at least one character for a valid game.");
		return false;
	}

	for (TVisionaireObject *object : characterList) {
		// (the place and the direction are those of the object the character starts at, not of the character)
		TVisObjRef ref(object);
		TVisObjRef startObject = ref.GetLink(kCharacterStartObject);
		TVisObjRef parent = startObject.GetParent();
		THCharacter *character = new THCharacter(ref, parent);

		wxPoint pos = *startObject.GetPoint(kObjectPosition);
		int direction = startObject.GetInt(kObjectDirection);
		if (direction == -1)
			direction = 0x10E;

		character->Init();
		character->AssignToScene(parent, pos, direction);

		_characters.push_back(character);
		_charactersByHash[PackVisId(character->GetRef().GetId())] = character;
	}

	TVisObjRef startingLink = _visionaire->GetGame().GetLink(kGameFirstCharacter);
	TGCharacter *starting = nullptr;
	for (TGCharacter *candidate : _characters) {
		if (candidate->GetRef() == startingLink) {
			starting = candidate;
			break;
		}
	}

	if (starting != nullptr) {
		_currentCharacter = starting;
		_previousCharacter = starting;

		_visionaire->GetGame().SetLink(kGameCurrentCharacter, starting->GetRef(), false);
		_visionaire->GetGame().SetLink(kGameScrollCharacter, starting->GetRef(), false);
		_visionaire->GetGame().SetLink(kGameActiveCommand, starting->GetRef().GetLink(kCharacterActiveCommand), false);
	}

	if (_currentCharacter == nullptr) {
		if (wxLog::loglevel >= 0)
			wxLog::logexpanded(L"An active character must be defined for a valid game.");
		return false;
	}

	_startingCharacter = _currentCharacter;
	UpdateCurrentObject();
	return true;
}

void TGameControl::InitGameActions() {
	// Confirmed (asm lines 466743-467222). Builds _gameActions from the
	// game's list of actions (kGameActions, 0x13E): the key code is the
	// action's kActionExecutionType (0x9F); a code of (key + 10000) is the
	// release of that key, and the action keeps the key itself.
	_gameActions.clear();

	TVList links;
	_visionaire->GetGame().GetLinks(kGameActions, TypeOrder::kValue0, links);

	// A fixed table of "special" key codes - everything an action can be
	// bound to besides a plain digit, letter, or controller-button pseudo-
	// code (ConvertControllerButtonToSymKey's 1000001-1000015 range).
	// Confirmed byte-for-byte from the binary's own data (Deponia_Linux.asm,
	// address 0xD6D220): a mix of plain ASCII and real SDL2 keycodes,
	// matching this being a wx/SDL-flavored unified "keysym" space.
	static const int kSpecialActionKeyCodes[] = {
		' ', '\r', WXK_ESCAPE, WXK_BACK, ',', '.', '+', '-',
		SDLK_F1, SDLK_F2, SDLK_F3, SDLK_F4, SDLK_F5, SDLK_F6,
		SDLK_F7, SDLK_F8, SDLK_F9, SDLK_F10, SDLK_F11, SDLK_F12,
		SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN,
	};
	std::vector<int> validKeyCodes(std::begin(kSpecialActionKeyCodes), std::end(kSpecialActionKeyCodes));
	for (int c = '0'; c <= '9'; c++)
		validKeyCodes.push_back(c);
	for (int c = 'a'; c <= 'z'; c++)
		validKeyCodes.push_back(c);
	for (int c = 1000001; c <= 1000015; c++)
		validKeyCodes.push_back(c);

	for (TVisionaireObject *object : links) {
		TVisObjRef actionRef(object);
		int keyCode = actionRef.GetInt(kActionExecutionType);

		if (g_engineVersion == EngineVersion::k2009) {
			const int release = (keyCode >= 10000 && keyCode < 1000000) ? 10000 : 0;
			keyCode = release + keyCodeFromSdl12(keyCode - release);
		}

		// The message of the action: kControllerButtonHit if it is a
		// controller-button pseudo-code, else kKeyDown; or, if (keyCode - 10000)
		// names a valid key/button instead, kControllerButtonRelease/kKeyUp.
		bool isControllerCode = keyCode >= 1000001 && keyCode <= 1000015;
		int msg = isControllerCode ? static_cast<int>(TKeyboardMessageEnum::kControllerButtonHit)
		          : static_cast<int>(TKeyboardMessageEnum::kKeyDown);
		for (int validCode : validKeyCodes) {
			if (keyCode != validCode + 10000)
				continue;
			bool shiftedControllerCode = validCode >= 1000001 && validCode <= 1000015;
			msg = shiftedControllerCode ? static_cast<int>(TKeyboardMessageEnum::kControllerButtonRelease) : static_cast<int>(TKeyboardMessageEnum::kKeyUp);
			// the action keeps the key itself: the 10000 only says that it is the release of the key
			keyCode = validCode;
			break;
		}

		// Confirmed loop/field-access shape, not confirmed meaning: scans the
		// action's condition list (0xA2) for a type-0x6B entry, or a type-
		// 0x99 entry whose own 0xF2 field is 1 - either makes this action
		// fire unconditionally (see StartGameAction's `if (action.flag)`).
		bool flag = false;
		TVList conditions;
		actionRef.GetList(kActionActionParts, conditions);
		for (TVisionaireObject *condition : conditions) {
			int type = condition->GetInt(kActionPartCommand);
			if (type == 0x6B) {
				flag = true;
				break;
			}
			if (type == 0x99 && condition->GetInt(kActionPartInt) == 1) {
				flag = true;
				break;
			}
		}

		SGameAction action;
		action.a = keyCode;
		action.flag = flag;
		action.msg = msg;
		action.target = actionRef;
		_gameActions.push_back(action);
	}
}

bool TGameControl::Init() {
	// Confirmed (asm lines 467226-467624). Field ids 0x79 (starting scene
	// link) and 0x231/0x1D8/0x1D6/0x1D9/0x1DA (matching CenterScene/
	// SetOnScrollDestination's fields) are all unresolved.
	TVisObjRef startScene = _visionaire->GetGame().GetLink(kGameFirstScene);
	_ownedSceneControl.Set(startScene);

	_visionaire->GetGame().SetLink(kGameCurrentScene, startScene, false);
	_visionaire->GetGame().SetValue(kGameScrollCenterCharacter, true, TSendEventEnum::kNoEvent);
	_visionaire->GetGame().SetValue(kGameScrollTo, false, TSendEventEnum::kNoEvent);
	_visionaire->GetGame().SetValue(kGameScrollPosition, wxPoint{}, TSendEventEnum::kNoEvent);
	_visionaire->GetGame().SetValue(kGameScrollDirectionHorizontal, 0, TSendEventEnum::kNoEvent);
	_visionaire->GetGame().SetValue(kGameScrollDirectionVertical, 0, TSendEventEnum::kNoEvent);

	_sceneControl = &_ownedSceneControl;
	_currentCharacter = nullptr;
	_savegameClickPos = wxPoint{-1, -1};
	_lastMousePos = wxPoint{-1, -1};

	TGScene::InitActionAreas();

	TTimer timer;
	timer.SetTime();

	if (!InitCharacters())
		return false;

	InitInterfaces();
	for (TGCharacter *character : _characters)
		character->SetInterfaces();

	SetInterfaces();
	SetCharacterActiveCommand();

	if (wxLog::loglevel > 1)
		wxLog::logexpanded(L"Interfaces loaded. Needed time: %ld ms", timer.GetTime());

	timer.SetTime();
	TVList fontList;
	_visionaire->GetList(3, fontList, true);
	GetFontManager()->Initialize(fontList);

	InitGameActions();
	InitScripts();

	if (wxLog::loglevel > 1)
		wxLog::logexpanded(L"Scripts loaded. Needed time: %ld ms", timer.GetTime());

	timer.SetTime();
	_console.Init();

	return true;
}

bool TGameControl::LoadAndInitGame(wxString &filePath, const wxString &extra, wxString language, bool isEditor) {
	// Confirmed (asm lines 467635-468496) - see the header declaration's own
	// comment for the parameter-naming corrections this pass made. Field ids
	// 0x224/0x225 (graphics filter modes), 0x2E7/0x29D (texture cache
	// sizes), 0xE5 (a button's linked cursor object), and 0xF6 (feeds
	// _timingValueSeconds) are unresolved. `TSignalSlot`, the not-yet-
	// integrated `TVisionaire::LoadDataGame`, and the fact that `this` gets
	// passed as a TSignalSlot* when isEditor is true are all flagged in
	// their own declarations' comments rather than guessed at further here.
	TVisObjRef game = _visionaire->GetGame();
	graphics->SetFilters(static_cast<TInterpolationEnum>(game.GetInt(kGameMinificationFilter)),
	                     static_cast<TInterpolationEnum>(game.GetInt(kGameMagnificationFilter)));
	graphics->PreallocateTextures(game.GetInt(kGamePreallocatedTextures));

	const wxPoint *aspectPoint = game.GetPoint(kGameWindowResolution);
	if (g_unlockAspect) {
		_windowWidth = renderSize.width;
		_windowHeight = renderSize.height;
	} else {
		_windowWidth = aspectPoint->x;
		_windowHeight = aspectPoint->y;
	}
	InitControl(_windowWidth, _windowHeight);
	_loadingControl->InitControl(_windowWidth, _windowHeight);
	if (isEditor)
		ShowLoadingScreen();

	TDiagnostic::BeginFixedRegion(wxString(L"Struktur"));
	wxFileName resolvedFile(filePath.ToStdWstring());
	resolvedFile.NormalizePath();
	TSignalSlot *slot = isEditor ? reinterpret_cast<TSignalSlot *>(this) : nullptr;
	bool loaded = _visionaire->LoadDataGame(resolvedFile, extra, TLoadingTypeEnum::kValue1, false, slot, nullptr);

	if (!loaded) {
		if (wxLog::loglevel >= 0) {
			wxString fmt;
			toUTF(&fmt, "Error loading game data from file '%s'");
			wxString gameDirPath = _gamePath.GetFullPath();
			wxLog::logexpanded(fmt.wc_str(), gameDirPath.wc_str());
		}
		return false;
	}

	TDiagnostic::EndFixedRegion();
	graphics->SetCacheSize(game.GetInt(kGamePictureCacheSize));

	// (engine 5.3, TSoundFFMPEG::LoadMixers(TVisionaire *): the mixer busses of the game)
	if (_soundManager != nullptr)
		_soundManager->LoadMixers(_visionaire->GetGame());

	if (language.ToStdWstring().empty()) {
		TVisObjRef link = game.GetLink(kGameStandardLanguage);
		language = link.GetName().GetFullPath();
	}

	TVList languageList;
	_visionaire->GetList(kNewId, languageList, false);
	if (!languageList.empty()) {
		TVisionaireObject *match = nullptr;
		for (TVisionaireObject *obj : languageList) {
			if (obj->GetName() == language) {
				match = obj;
				break;
			}
		}
		TVisObjRef languageRef(match != nullptr ? match : languageList.front());
		TTText::SetLanguage(languageRef);
	}

	TVList cursorDefs;
	_visionaire->GetList(kLink, cursorDefs, false);
	for (TVisionaireObject *obj : cursorDefs) {
		TVisObjRef ref(obj);
		if (!ref.IsEmpty())
			GetCursorControl()->LoadCursor(ref);
	}

	TVList buttonList;
	_visionaire->GetList(2, buttonList, false);
	for (TVisionaireObject *obj : buttonList) {
		TVisObjRef linkedRef(obj->GetLink(kButtonCursor));
		if (!linkedRef.IsEmpty())
			GetCursorControl()->LinkButtonCursor(PackVisId(linkedRef.GetId()), PackVisId(obj->GetId()));
	}

	TVisObjRef game2 = _visionaire->GetGame();
	_timingValueSeconds = static_cast<float>(game2.GetInt(kGameScrollSpeed)) / 1000.0f;

	if (!Init()) {
		if (wxLog::loglevel >= 0) {
			wxString fmt;
			toUTF(&fmt, "Failed to initialize game.");
			wxLog::logexpanded(fmt.wc_str());
		}
		return false;
	}

	_sceneControl = &_ownedSceneControl;
	if (isEditor)
		_loadingControl->EndLoading(_soundManager);
	return true;
}

bool TGameControl::ReplaceGame(wxFileName file, bool isEditor) {
	// Confirmed (asm lines 468504-468965). The "prepend the game's own
	// directory, then normalize" string-concatenation step here is a
	// COW-string capacity-check optimization in the disassembly (choosing
	// between append-in-place and insert-at-front based on which operand
	// has spare capacity) - not meaningful control flow, so reproduced as a
	// plain concatenation (same reasoning as StartTween's erase()+
	// push_back(), batch 18). Field id 0x132 (linked from the game, whose
	// GetName() feeds LoadAndInitGame's third argument) and 0x170 (an action
	// run only in editor mode) are unresolved. Calls LoadAndInitGame/
	// RegisterEventHandler/GetCursorControl via the g_pGameControl global
	// rather than `this` - distinct from the `this->_visionaire` used for
	// the editor-mode branch below - reproduced as observed rather than
	// simplified to `this->`. The member read via wxFileName::GetPath() at
	// asm line 468573 is _gamePath (confirmed independently by PreLoad,
	// batch 27 - see that member's own comment). Calls PreLoad (asm line
	// 468791, added in batch 27 - this call was missed in the original pass
	// here since PreLoad was still a stub at the time) before
	// LoadAndInitGame, threading its by-ref outputs through unchanged.
	TStandardPaths standardPaths;

	std::wstring prefix = _gamePath.GetPath() + L"/";
	wxFileName resolved(prefix + file.GetFullPath().ToStdWstring());
	resolved.NormalizePath();
	file = resolved;

	if (!file.Exists()) {
		if (wxLog::loglevel >= 0) {
			wxString fmt;
			toUTF(&fmt, "game file does not exists %s");
			wxString fullPath = file.GetFullPath();
			wxLog::logexpanded(fmt.wc_str(), fullPath.wc_str());
		}
		return false;
	}

	wxString fullPath = file.GetFullPath();
	TVisObjRef game = _visionaire->GetGame();
	TVisObjRef link = game.GetLink(kGameStandardLanguage);
	wxString warning = link.GetName().GetFullPath();
	wxString emptyFile;

	auto *gameControl = static_cast<TGameControl *>(g_pGameControl);
	gameControl->GetCursorControl()->Clear();
	TId id(-1, -1);
	UnrefLuaFieldsCache(id, -1);

	if (!gameControl->PreLoad(fullPath, emptyFile, false))
		return false;

	if (!gameControl->LoadAndInitGame(fullPath, emptyFile, warning, false))
		return false;

	static_cast<THGameControl *>(gameControl)->RegisterEventHandler();
	if (!isEditor)
		return true;

	gameControl->InitAfterLoadingScreen();
	TVisObjRef game2 = _visionaire->GetGame();
	TVisObjRef target = game2.GetLink(kGameStartAction);
	TGAction::AddRunningAction(target);
	return true;
}

void TGameControl::HandleEngineEvent(const std::string &name, const std::string &arg) {
	// Confirmed (asm lines 469160-469504): each function registered for the engine events
	// (RegisterEngineEventHandler) is called with the name of the event and its argument ("EngineEventHandler").
	if ((g_traceFlags & 8) && wxLog::loglevel > 1) {
		wxLog::logexpanded(L"Engine event \"%s\" for %d functions", wxString(name.c_str()).wc_str(),
		                   static_cast<int>(_engineEventHandlerNames.size()));
	}

	for (size_t i = 0; i < _engineEventHandlerNames.size(); i++) {
		wxString convertedName;
		toUTF(&convertedName, name.c_str());
		TArgument nameArg;
		nameArg.Set(convertedName);

		wxString convertedArg;
		toUTF(&convertedArg, arg.c_str());
		TArgument argArg;
		argArg.Set(convertedArg);

		std::vector<TArgument *> arguments = {&nameArg, &argArg};
		std::vector<TArgument *> results;

		LuaDebugName("EngineEventHandler");
		LuaExecuteFunction(_engineEventHandlerNames[i], arguments, results);
	}

	// Confirmed (Night of the Rabbit, TGameControl::HandleEngineEvent): the protected handler (set with
	// system.protectedEngineEventHandler, kept over a loaded game) is called last, with the same two arguments.
	if (!protectedEngineEventHandler.empty()) {
		wxString convertedName;
		toUTF(&convertedName, name.c_str());
		TArgument nameArg;
		nameArg.Set(convertedName);

		wxString convertedArg;
		toUTF(&convertedArg, arg.c_str());
		TArgument argArg;
		argArg.Set(convertedArg);

		std::vector<TArgument *> arguments = {&nameArg, &argArg};
		std::vector<TArgument *> results;

		LuaDebugName("ProtectedEngineEventHandler");
		LuaExecuteFunction(protectedEngineEventHandler, arguments, results);
	}
}

void TGameControl::HandleKeyEvent(TKeyboardMessageEnum msg, const wxString &key, int a, unsigned short b) {
	// Confirmed (asm lines 470963-471714). Field ids 0x279 ("an override
	// action link" - if non-empty, dispatches straight to StartGameAction
	// subject to a 0x1E0 override-block flag, skipping the ESC/cutscene and
	// _gameActions checks below entirely) and 0x235 (a "game actions
	// enabled" toggle, same role as ScrollToCharacterIfNeeded's 0x231) are
	// unresolved. The a==27(ESC)/msg==2 cutscene-skip is a nice
	// cross-confirmation of batch 17's guess that InitGameActions'
	// "shifted key code" category 2 is a real, used TKeyboardMessageEnum
	// value, not just an artifact.
	if (_ownedSceneControl.FadingToNewScene())
		return;
	if (_console.HandleKeyEvent(msg, key, a, b))
		return;

	// (EngineVersion::k2009: the plus and minus keys of the number pad are those of the main keys, as in the event loop of
	// The Whispered World, sub_450F20)
	if (g_engineVersion == EngineVersion::k2009 && a == SDLK_KP_PLUS)
		a = '+';
	else if (g_engineVersion == EngineVersion::k2009 && a == SDLK_KP_MINUS)
		a = '-';

	// Confirmed (asm lines 471068-471230): each function registered for the keys is called with the message, the name
	// of the key (the text given for the messages 3 and 6, the name SDL has for the key code otherwise), the key code
	// and the modifiers, and a true answer ends the handling.
	bool useKey = msg == TKeyboardMessageEnum::kAxisMove || msg == TKeyboardMessageEnum::kText;
	for (std::size_t i = 0; i < _keyboardEventHandlers.size(); i++) {
		TArgument msgArg;
		msgArg.Set(static_cast<int>(msg));

		TArgument nameArg;
		if (useKey) {
			nameArg.Set(key);
		} else {
			wxString converted;
			toUTF(&converted, SDL_GetKeyName(a));
			nameArg.Set(converted);
		}

		TArgument aArg;
		aArg.Set(a);
		TArgument bArg;
		bArg.Set(static_cast<int>(b));
		TArgument result;
		result.SetType(TArgType::kBool);

		std::vector<TArgument *> arguments = {&msgArg, &nameArg, &aArg, &bArg};
		std::vector<TArgument *> results = {&result};

		LuaDebugName("KeyEventHandler");

		if (LuaExecuteFunction(std::string(_keyboardEventHandlers[i].name.mb_str()), arguments, results) &&
		        result.GetBool())
			return;
	}

	// Confirmed (asm lines 471400-471520): outside of a cutscene a key starts the game action of the key, unless the cursor is
	// hidden; in a cutscene the escape key (released: 2) skips it.
	TVisObjRef game = _visionaire->GetGame();
	if (game.GetLink(kGameCutsceneAction).IsEmpty()) {
		TVisObjRef game2 = _visionaire->GetGame();
		if (!game2.GetBool(kGameHideCursor)) {
			StartGameAction(msg, key, a, b);
			return;
		}
	} else if (a == 0x1B && static_cast<int>(msg) == 2) {
		TGAction::SkipCutscene();
		return;
	}

	TVisObjRef game3 = _visionaire->GetGame();
	if (!game3.GetBool(kGameAlwaysAllowSkipText))
		return;

	for (const SGameAction &action : _gameActions) {
		if (action.a != a || action.msg != static_cast<int>(msg))
			continue;
		if (!action.flag)
			return;
		if (_currentText != nullptr && _currentText->GetTarget().GetBool(kTextActive))
			return;
		TGAction::AddRunningAction(action.target);
		return;
	}
}

void TGameControl::HandleControllerAxis(SDL_GameControllerAxis axis, int value, int index) {
	// Confirmed (asm lines 471722-471817): the two branches (value>0 vs
	// <=0) use different-looking constant-division codegen, but both
	// compute the same value*100/32768 (checked via the magic-multiplier
	// math for the >0 branch) - almost certainly rescaling SDL's +-32768
	// raw axis range to a +-100 one. Skipped entirely for an unrecognized
	// axis (empty name).
	wxString axisName = ConvertControllerAxisToUnicode(axis);
	if (!axisName.IsEmpty()) {
		int scaled = value * 100 / 32768;
		HandleKeyEvent(TKeyboardMessageEnum::kAxisMove, axisName, scaled, static_cast<unsigned short>(index));
	}
}

void TGameControl::HandleControllerButtonRelease(SDL_ControllerButtonEvent button, int index) {
	// Confirmed (asm lines 471825-471896): re-dispatches through
	// HandleKeyEvent with an empty key name, the same symkey lookup as
	// ConvertControllerButtonToSymKey, and msg=ControllerButtonRelease.
	HandleKeyEvent(TKeyboardMessageEnum::kControllerButtonRelease, wxString(),
	               ConvertControllerButtonToSymKey(button), static_cast<unsigned short>(index));
}

void TGameControl::HandleControllerButtonHit(SDL_ControllerButtonEvent button, int index) {
	// Confirmed (asm lines 471904-471975): same as ...Release() above but
	// msg=ControllerButtonHit.
	HandleKeyEvent(TKeyboardMessageEnum::kControllerButtonHit, wxString(),
	               ConvertControllerButtonToSymKey(button), static_cast<unsigned short>(index));
}

void TGameControl::PushEngineEvent(const std::string &name, const std::string &arg) {
	wxCriticalSectionLocker locker(EngineEventLock);
	EngineEvents.push_back({name, arg});
}

void TGameControl::SetDelay(double seconds, const std::string &name) {
	_delaysByName.push_back({seconds, name});
}

void TGameControl::SetDelay(double seconds, int id) {
	_delaysById.push_back({seconds, id});
}

void TGameControl::RegisterEventHandlerMainLoop(const wxString &name) {
	for (const std::wstring &existing : _engineEventHandlerNamesMainLoop) {
		if (existing == name.ToStdWstring())
			return;
	}
	_engineEventHandlerNamesMainLoop.push_back(name.ToStdWstring());
}

// Confirmed (Night of the Rabbit, TGameControl::RegisterEventHandlerActionArea / UnregisterEventHandlerActionArea): a name is kept once.
void TGameControl::RegisterEventHandlerActionArea(const wxString &name) {
	for (const std::wstring &existing : _engineEventHandlerNamesActionArea) {
		if (existing == name.ToStdWstring())
			return;
	}
	_engineEventHandlerNamesActionArea.push_back(name.ToStdWstring());
}

bool TGameControl::UnregisterEventHandlerActionArea(const wxString &name) {
	for (size_t i = 0; i < _engineEventHandlerNamesActionArea.size(); ++i) {
		if (_engineEventHandlerNamesActionArea[i] == name.ToStdWstring()) {
			_engineEventHandlerNamesActionArea.erase(_engineEventHandlerNamesActionArea.begin() + static_cast<long>(i));
			return true;
		}
	}
	return false;
}

// Confirmed (Night of the Rabbit, TGameControl::ActionAreaEvent, asm lines 456234-456420): each function registered is called (debug name
// "ActionAreaEvent") with "ENTER" or "LEAVE", the action area and the character; what it answers is not used.
void TGameControl::ActionAreaEvent(bool enter, TVisObjRef &area, TVisObjRef &character) {
	for (size_t i = 0; i < _engineEventHandlerNamesActionArea.size(); i++) {
		TArgument kind;
		TArgument areaArgument;
		TArgument characterArgument;

		kind.Set(wxString(enter ? L"ENTER" : L"LEAVE"));
		areaArgument.Set(area);
		characterArgument.Set(character);

		std::vector<TArgument *> arguments = {&kind, &areaArgument, &characterArgument};
		std::vector<TArgument *> results;

		LuaDebugName("ActionAreaEvent");
		LuaExecuteFunction(std::string(wxString(_engineEventHandlerNamesActionArea[i]).mb_str()), arguments, results);
	}
}

void TGameControl::GetWalkingSounds(std::vector<wxFileName> &outSounds) {
	// Confirmed (asm lines 474770-474985): field ids 0x1F7 (scene link,
	// matches CenterScene's usage) and 0x110 (a filesystem path) are both
	// unresolved.
	TGScene *scene = _ownedSceneControl.GetScene();
	for (TGCharacter *character : _characters) {
		if (!(character->GetRef().GetLink(kCharacterScene) == scene->GetRef()))
			continue;

		wxFileName fileName(character->GetRef().GetPath(kCharacterWalkingSound));
		if (!fileName.IsOk())
			continue;

		fileName.NormalizePath();
		outSounds.push_back(fileName);
	}
}

void TGameControl::StartTween(const TVisObjTween &tween) {
	// Confirmed (asm lines 474993-475136): removes any existing tween
	// targeting the same object, then appends the new one. The disassembly's
	// hand-rolled shift/placement-new/growth-path branches are just -O2's
	// inlined std::vector<TVisObjTween>::erase()/push_back() - writing it
	// that way directly reproduces the same behavior without transliterating
	// the vector internals by hand.
	for (auto it = _visObjTweens.begin(); it != _visObjTweens.end();) {
		if (it->target == tween.target)
			it = _visObjTweens.erase(it);
		else
			++it;
	}
	_visObjTweens.push_back(tween);
}

// Confirmed (asm lines 475143-476661): the inverse of SaveEventHandlers(). The specification (field 0x2F7 of the game)
// is "type:names;type:names ...", an entry with anything but one ':' is skipped. For the types of the handlers that
// the game keeps (mainLoop, mouseEvent, keyEvent, engineEvent) the list is made new from the comma-separated names
// (the handlers are not registered one by one: the old ones go, even if the entry has no names that survive); a name
// of a mouse handler is followed by the numbers of its filter, "name|1|2", and a handler without a filter is not kept.
// The types animationStarted, animationStopped, textStarted and textStopped have one name each (a whole text).
void TGameControl::LoadEventHandlers() {
	TVisObjRef game = _visionaire->GetGame();
	wxString handlersStr = game.GetStr(kGameRegisteredEventHandlers);

	wxStringTokenizer entries(handlersStr, L';');
	while (entries.HasMoreTokens()) {
		wxString entry = entries.GetNextToken();
		wxStringTokenizer parts(entry, L':');
		if (parts.CountTokens() != 2)
			continue;

		wxString type = parts.GetNextToken();
		wxString namesStr = parts.GetNextToken();
		const std::wstring typeName = type.ToStdWstring();

		if (typeName == L"mainLoop") {
			_engineEventHandlerNamesMainLoop.clear();

			wxStringTokenizer names(namesStr, L',');
			while (names.HasMoreTokens())
				_engineEventHandlerNamesMainLoop.push_back(names.GetNextToken().ToStdWstring());
		} else if (typeName == L"mouseEvent") {
			_mouseEventHandlers.clear();

			wxStringTokenizer names(namesStr, L',');
			while (names.HasMoreTokens()) {
				wxStringTokenizer fields(names.GetNextToken(), L'|');
				TMouseEventHandler handler;

				if (!fields.HasMoreTokens())
					continue;

				handler.name = fields.GetNextToken();

				while (fields.HasMoreTokens()) {
					long value;

					if (fields.GetNextToken().ToLong(&value, 10))
						handler.mouseButtonFilter.push_back(static_cast<unsigned int>(value));
				}

				if (!handler.mouseButtonFilter.empty())
					_mouseEventHandlers.push_back(handler);
			}
		} else if (typeName == L"engineEvent") {
			_engineEventHandlerNames.clear();

			wxStringTokenizer names(namesStr, L',');
			while (names.HasMoreTokens())
				_engineEventHandlerNames.push_back(std::string(names.GetNextToken().mb_str()));
		} else if (typeName == L"keyEvent") {
			_keyboardEventHandlers.clear();

			wxStringTokenizer names(namesStr, L',');
			while (names.HasMoreTokens()) {
				TKeyboardEventHandler handler;

				handler.name = names.GetNextToken();
				_keyboardEventHandlers.push_back(handler);
			}
		} else if (typeName == L"animationStarted") {
			TGAnimation::RegisterEventHandlerAnimStarted(namesStr);
		} else if (typeName == L"animationStopped") {
			TGAnimation::RegisterEventHandlerAnimStopped(namesStr);
		} else if (typeName == L"textStarted") {
			TGText::RegisterEventHandlerTextStarted(namesStr);
		} else if (typeName == L"textStopped") {
			TGText::RegisterEventHandlerTextStopped(namesStr);
		}
	}
}

bool TGameControl::Load() {
	// Confirmed (Deponia_Linux.asm lines 476661-477395, ~735 lines) -
	// restores per-session state after TVisionaire::LoadSaveGame()/Load()
	// populate the underlying game data. Called only from LoadGame
	// (TMSavegame*) (asm line 477944), which discards this method's own
	// return value.
	TVisObjRef game = _visionaire->GetGame();
	s_stopTime.SetTime();
	_timingValueSeconds = game.GetInt(kGameScrollSpeed) / 1000.0f;
	ClearTexts();

	TVisObjRef game2 = _visionaire->GetGame();

	// Confirmed (asm lines 476724-476747): both branches of this field's
	// IsEmpty() check perform the identical hash-lookup-by-id that
	// GetCharacterPointer() itself implements (falling back to the current
	// _currentCharacter on a miss or an empty link) - collapsed to a single
	// call rather than reproducing the redundant inlined branch.
	_currentCharacter = GetCharacterPointer(game2.GetLink(kGameCurrentCharacter));

	TVisObjRef sceneRef = game2.GetLink(kGameCurrentScene);
	_dialog.SetDialog(game2.GetLink(kGameDialog));

	// Confirmed (asm lines 476776-476908): rebuilds every text linked from
	// field 0x18's list, sorting each into _currentText (the one matching
	// field 0x1DD - the same field ClearTexts() clears), a plain "active"
	// text (_activeTexts), or a scene-attached one (_sceneTexts, which also
	// tries to reattach it to whatever managed object sits at its own field-
	// 0x2AC target).
	TVisObjRef currentTextTarget = game2.GetLink(kGameCurrentText);
	TVList textTargets;
	_visionaire->GetList(24, textTargets, false);  // (table 24: the active texts)
	for (TVisionaireObject *obj : textTargets) {
		TVisObjRef textLink(obj->GetLink(kTextSavedObject));
		if (textLink.IsEmpty())
			continue;

		TVisObjRef objRef(obj);
		THText *newText = new THText(objRef, textLink);
		newText->Load();

		TVisObjRef sceneTarget = newText->GetTarget().GetLink(kTextOwner);
		if (sceneTarget.IsEmpty()) {
			if (currentTextTarget == *obj)
				_currentText = newText;
			else
				_activeTexts.push_back(newText);
			continue;
		}

		_sceneTexts.push_back(newText);
		TManagedObject *managedObj = _ownedSceneControl.GetScene()->GetObject(sceneTarget);
		if (managedObj == nullptr) {
			// Confirmed (asm lines 476931-476960): the target id's own
			// byte[3] picks which fallback subsystem to search next - a
			// character (byte[3]==0) or an interface (otherwise, or if the
			// character lookup itself misses).
			if (sceneTarget.GetId()[3] == 0)
				managedObj = GetCharacterPointerEx(sceneTarget);
			if (managedObj == nullptr) {
				for (TGInterface *interface : _activeInterfaces) {
					managedObj = interface->GetObject(sceneTarget);
					if (managedObj != nullptr)
						break;
				}
			}
		}
		if (managedObj != nullptr)
			managedObj->SetText(newText);
	}

	for (TGInterface *interface : _allInterfaces)
		interface->RemoveAllItems();

	TGAction::LoadActions();

	for (TGCharacter *character : _characters)
		character->Load();

	for (TGInterface *interface : _allInterfaces)
		interface->Load();

	_objectManager.SavedObjectChanged();
	SetInterfaces();
	TGAnimation::LoadAnimations();

	// FIXME: only for Deponia 2, and not the original's behaviour as far as is known (its Load() has no such step, asm
	// 476852-477029): a stand-in until the real difference is found (see this tree's VERSIONS.md, "OPEN: Deponia 2: the board of
	// the inventory"). Without it the board of the inventory (bg_inventory) is missing the first time the inventory is opened after
	// a load: the button got no animation (the game's own is preloaded there, and the old entry of it has no state any more when
	// SetInterfaces() starts it), and nothing joins it to the one LoadAnimations() makes. Here the buttons take them up. Deponia 1
	// is not given it: its show_inventory starts the animation again itself.
	if (_visionaire->GetGame().GetStr(kGameGameName).Cmp(wxString(L"Deponia 2")) == 0) {
		for (TGInterface *interface : _allInterfaces)
			interface->ReattachAnimations();
	}

	LoadEventHandlers();
	LoadGlobalScriptVariables(*_visionaireGame);
	// WORKAROUND: the originals leave the loaded records in the table (only SaveGame() empties it, after writing), so the
	// first savegame after a load holds them and a new set, and a chain of loads and saves grows without end. They have no
	// use once the variables are restored. (A savegame that has grown loses the extra records when saved again.)
	_visionaire->ResetActiveData(eVisionaireTable::kValue34);

	_isClearingAnimations = false;
	// Confirmed a further qword field reset to 0 here (asm line 477018) -
	// not confidently identified with any currently-modeled member; left
	// unimplemented rather than guessed.

	_ownedSceneControl.SetNextStartScrollPos(*game2.GetPoint(kGameScrollPosition));
	// WORKAROUND (EngineVersion::k2009): the scene of a loaded game is shown without the fade. With the fade the actions go on inside
	// it (the fade loop updates the game), and the scene action that The Whispered World of 2009 has on its first scene (it starts
	// GoToStart, which changes the scene after the "New Game" of the title screen has loaded the autosave) has its "Change scene"
	// refused as the scene is currently faded: the game stayed in 1000_black. The 2009 executable has the same refusal (the flag of
	// the scene control, the same place), and its game starts, so it cannot have run the action in a fade here; that the load of the
	// 2009 engine is without the fade is the explanation that fits, not something read from its Load().
	_ownedSceneControl.ShowScene(sceneRef, g_engineVersion != EngineVersion::k2009, true);

	if (game2.GetBool(kGameScrollTo)) {
		GetMainControl()->SetIsScrollable(false);
	} else {
		TGScene *scene = _ownedSceneControl.GetScene();
		GetMainControl()->SetIsScrollable(scene->GetRef().GetBool(kSceneScrollOnEdges));
	}

	// Confirmed (asm lines 477042-477247): same "either branch performs the
	// identical hash lookup" shape as _currentCharacter's own update above.
	_previousCharacter = GetCharacterPointer(game2.GetLink(kGameScrollCharacter));

	// Confirmed (asm lines 477063-477077): re-fetches field 0x132, clears
	// it, then sets it right back to the same value - presumably to force a
	// change notification without actually changing it (ClearLink/SetLink
	// are called with different bool flags: false then true).
	TVisObjRef gameNameLink = game2.GetLink(kGameStandardLanguage);
	game2.ClearLink(kGameStandardLanguage, false);
	game2.SetLink(kGameStandardLanguage, gameNameLink, true);

	if (game2.GetBool(kGameQuake))
		StartEarthquake(game2.GetInt(kGameQuakeForce), game2.GetInt(kGameQuakeSpeed));
	else
		StopEarthquake();

	// Confirmed (asm lines 477095-477149): the same "_lastMousePos != {-1,-1}
	// -> HandleMouseMove(_lastMousePos, false)" logic UpdateCurrentObject()
	// already implements, inlined here as a direct vtable-slot-0x40 call
	// rather than a call to UpdateCurrentObject() itself.
	UpdateCurrentObject();

	return true;
}

bool TGameControl::LoadGame(TMSavegame *savegame) {
	// Confirmed (Deponia_Linux.asm lines 477405-478377, ~970 lines).
	TVisObjRef game = _visionaire->GetGame();
	wxString fileName = wxFileName(game.GetPath(kGameComposedFile)).GetFullName();

	// Confirmed re-fetched from `savegame` up to 3 separate times in the
	// original (once to check emptiness/compare, once more inside the
	// "names differ" branch below) - collapsed to one call here since our
	// TVisObjRef/TMSavegame stubs always return the same value anyway (same
	// reasoning as ScrollToCharacterIfNeeded's own GetPoint() comment).
	wxString composedFile = savegame->GetSavegameComposedFile();
	bool namesDiffer = !composedFile.IsEmpty() && fileName.Cmp(composedFile) != 0;

	// Both declared/destroyed but never otherwise touched (confirmed -
	// neither is read between construction and destruction) - kept for
	// fidelity, matching this project's established "timer/object never
	// read" precedent (e.g. SaveGame's fileName).
	TTimer unusedTimer1;
	unusedTimer1.SetTime();
	TComposedFile unusedComposedFile;

	wxString containerId(L"SAVEGAMEPWD30");
	wxFileName normalizedName(savegame->GetFileName().ToStdWstring());
	normalizedName.NormalizePath();

	if (!TComposedFileManager::SetSavegameFile(normalizedName, containerId)) {
		HandleEngineEvent("LoadingSavegameFailed",
		                  std::string(static_cast<const char *>(savegame->GetFileName().mb_str())));
		return false;
	}

	wxFileName saveDataFile;
	if (namesDiffer) {
		saveDataFile = wxFileName(composedFile.ToStdWstring());
		ReplaceGame(saveDataFile, false);
	}
	// Confirmed fixed literal, recovered byte-for-byte from the binary
	// ("vtp_savedata.xml#g#-01#00000#") - the '#'-delimited placeholders
	// (game id? slot number? a counter?) aren't substituted anywhere in this
	// function, so presumably get resolved inside the still-unreversed
	// TComposedFileManager::SetSavegameFile/TVisionaire::LoadSaveGame -
	// passed through here verbatim rather than guessed at.
	saveDataFile.SetFullName(L"vtp_savedata.xml#g#-01#00000#");

	TTimer unusedTimer2;
	unusedTimer2.SetTime();
	if (!_visionaire->LoadSaveGame(saveDataFile, containerId)) {
		HandleEngineEvent("LoadingSavegameFailed",
		                  std::string(static_cast<const char *>(savegame->GetFileName().mb_str())));
		return false;
	}

	// Confirmed (asm lines 477645-477651): Load()'s own return value is
	// discarded - success is reported unconditionally once LoadSaveGame()
	// itself succeeds.
	Load();

	HandleEngineEvent("LoadingSavegameSuccess",
	                  std::string(static_cast<const char *>(savegame->GetFileName().mb_str())));
	return true;
}

bool TGameControl::LoadGame(int slot) {
	// Confirmed (asm lines 478385-478469): slot==-1 loads the scene's
	// currently-selected savegame; any other slot constructs a numbered
	// TMSavegame first. _isClearingAnimations is toggled around the
	// actual load in both cases (same field used elsewhere - see
	// ~TGameControl/IsClearingAnimations).
	if (slot == -1) {
		TMSavegame *selected = _ownedSceneControl.GetScene()->GetSelectedSavegame(false);
		if (selected == nullptr)
			return false;
		_isClearingAnimations = true;
		bool result = LoadGame(selected);
		_isClearingAnimations = false;
		return result;
	}

	TMSavegame save(true, slot, 0, 0, _visionaireGame);
	save.CheckVisPaths();
	_isClearingAnimations = true;
	bool result = LoadGame(&save);
	_isClearingAnimations = false;
	return result;
}

// Confirmed (asm lines 478477-478700): a tween a script names replaces the one that has the same name.
void TGameControl::StartTween(const Tween &tween, const std::string &name) {
	for (auto it = _pendingTweens.begin(); it != _pendingTweens.end();) {
		if (it->name == name)
			it = _pendingTweens.erase(it);
		else
			++it;
	}

	_pendingTweens.push_back(tween);
	_pendingTweens.back().name = name;
}

} // End of namespace Shared
} // End of namespace Visionnaire
