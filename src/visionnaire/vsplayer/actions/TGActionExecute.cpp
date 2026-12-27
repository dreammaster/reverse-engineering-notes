#include "vsplayer/actions/TGAction.h"

#include "vsplayer/main/AppGlobals.h"
#include "utils/Diagnostics.h"
#include "vsplayer/actions/TGActionExecutor.h"
#include "vsplayer/TGCharacter.h"
#include "vsplayer/control/TSceneControl.h"
#include "soundengine/TSoundManager.h"
#include "datastruct/visionaire.h"
#include "datastruct/visionaireobject.h"
#include "vsplayer/animationGame.h"
#include "vsplayer/control/gameControl.h"
#include "vsplayer/control/masterControl.h"
#include "vstables/fieldIds.h"
#include "vscommon/scripting/argument.h"
#include "vscommon/scripting/lua.h"
#include "vscommon/scripting/visLua.h"
#include "vstables/visionaireGame.h"

namespace Visionnaire {
namespace Shared {

// How many parts an action may do in one call before it is taken to be in an endless loop.
static const int kMaxPartsPerCall = 10000;

// Confirmed (TTActionPart::IsIFActionPart(), Deponia_Linux.asm lines 1446716-1446750; Night of the Rabbit's has 0xA1 and 0xA3 as well,
// the ifs of an item and of a script): the commands that start an if (and so are counted, with the end ifs, when a branch is skipped).
static bool isIfCommand(int command) {
	switch (command) {
	case 0x45:
	case 0x4F:
	case 0x54:
	case 0x5C:
	case 0x5F:
	case 0x67:
	case 0x7A:
	case 0x7B:
	case 0x8C:
	case 0xA0:
	case 0xA1:
	case 0xA3:
	case 0xAB: // (5.3) the if of a block of the component model
		return true;
	default:
		return false;
	}
}

// TGameControl implements everything used from it here, but g_pGameControl is only
// declared as TMasterControl* (AppGlobals.h) - the same cast the other classes use.
static TGameControl *gameControl() {
	return static_cast<TGameControl *>(g_pGameControl);
}

static int dataId(const TVisObjRef &ref) {
	return PackVisId(ref.GetId());
}

// Confirmed (asm lines 199010-199030, 198996-199013 and the loop at 562A3A-562AAC): the cutscene
// is skipped: what the parts that were done before did (animations, texts, sounds, started
// actions) is undone, from the part the cutscene started with up to the one that is next.
static void undoStartedParts(const TVisObjRef &active, const TVList &parts, t_SkipCutsceneInfo *skipInfo) {
	int current = active.GetInt(kActionActionPartIndex);

	if (current < 0)
		return;

	size_t first = 0;

	for (size_t i = 0; i < parts.size(); i++) {
		TVisObjRef part(parts.at(i));

		if (part.GetInt(kActionPartCommand) == kCommandCutscene && part.GetInt(kActionPartInt) == 0) {
			first = i;
			break;
		}
	}

	for (size_t i = first; i < parts.size() && (int)i < current; i++) {
		TVisObjRef part(parts.at(i));

		switch (part.GetInt(kActionPartCommand)) {
		case kCommandShowAnimation:
			if (part.GetInt(kActionPartInt) == 0)
				TGAction::HideAnimation(part.GetLink(kActionPartLink));
			break;
		case kCommandStopCharacterAnimation: {
			// (the integer 1 of the animation is looked at, as in the original)
			TVisObjRef animation = part.GetLink(kActionPartLink);
			TVisObjRef owner = animation.GetParent();

			if (animation.GetInt(1) != 0)
				gameControl()->GetCharacter(owner)->StopCharacterAnim(TCharacterAnimEnum::kNone, true);

			break;
		}
		case kCommandShowText:
			if (part.GetInt(kActionPartInt) == 1)
				gameControl()->ClearText(part.GetLink(kActionPartLink));
			break;
		case kCommandShowTextAt:
			if (part.GetInt(kActionPartAltInt2) == 1)
				gameControl()->ClearText(part.GetLink(kActionPartLink));
			break;
		case kCommandPlaySound: {
			wxFileName path = part.GetPath(kActionPartPath);
			TSoundManager *sounds = gameControl()->GetSoundManager();

			if (sounds->IsPlaying(path))
				sounds->Stop(path);

			break;
		}
		case kCommandStartAction:
			if (part.GetInt(kActionPartInt) == 0) {
				TVisObjRef started = part.GetLink(kActionPartLink);

				for (TGAction *action : TGAction::GetRunningActions()) {
					if (*action == started) {
						action->Execute(true, skipInfo);
						break;
					}
				}
			}

			break;
		default:
			break;
		}
	}
}

// Confirmed (asm lines 198485-199010, 562634-56291C and the commands' common exits): goes through
// the parts from the one that is next; see the top of TGAction.h.
void TGAction::Execute(bool skip, t_SkipCutsceneInfo *skipInfo) {
	if (_paused)
		return;

	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();
	TVList parts;

	_data.GetList(kActionActionParts, parts);

	if (skip)
		undoStartedParts(_active, parts, skipInfo);

	if (_stopped || _finished)
		return;

	if (_executing)
		return;

	_executing = true;

	int index = _active.GetInt(kActionActionPartIndex);
	size_t position;

	if (index < 0) {
		position = 0;
		_active.SetValue(kActionActionPartIndex, 0, TSendEventEnum::kSendEvent);
	} else {
		position = (parts.size() >= (size_t)index) ? (size_t)index : parts.size();
	}

	int guard = kMaxPartsPerCall + 1;
	bool dialogEnded = false;
	// (5.3) a skipped branch ended at an else or an else if: that part is done as it is
	bool branchFound = false;
	const bool componentIfs = g_engineVersion >= EngineVersion::k53;

	while (position != parts.size()) {
		TVisObjRef part(parts.at(position));
		int command = part.GetInt(kActionPartCommand);
		// (engines before 5.3) how deep the loop is in the branch of an if that is not taken
		const int depth = componentIfs ? 0 : _active.GetInt(kActionContinueWaitForEndIfElse);
		TGActionPartExecutor executor(*this, part, game, parts, skip, skipInfo, dialogEnded);

		if (componentIfs && part.GetBool(kActionPartDisabled)) {
			// (5.3) a part that the editor switched off is passed
			_active.SetValue(kActionActionPartIndex, _active.GetInt(kActionActionPartIndex) + 1, TSendEventEnum::kSendEvent);
			position++;
			continue;
		}

		if (componentIfs && !branchFound && (command == kCommandElse || (command != 0xA0 && isIfCommand(command) && part.GetInt(kActionPartAltInt2) == 1))) {
			// an else, or an else if, that is come to from a branch that was done: the rest of the if is skipped (the end if follows)
			bool found;

			position = skipToNextExecutable(parts, position, true, found);
			guard--;

			if (guard == 0) {
				if (wxLog::loglevel > 0) {
					wxLog::logexpanded(L"Action \"%s\" (active id: %d, data id: %d) has executed more than 10000 action parts without a pause. Action is probably in an endless loop. Execution of action is stopped.",
					                   _data.GetName().c_str().wc_str(), dataId(_active), dataId(_data));
				}

				_finished = true;
				break;
			}

			continue;
		}

		branchFound = false;

		if (depth > 0) {
			// only the ifs and their ends are counted
			if (isIfCommand(command)) {
				_active.SetValue(kActionContinueWaitForEndIfElse, depth + 1, TSendEventEnum::kSendEvent);
			} else if (depth == 1) {
				if (command == kCommandElse || command == kCommandEndIf)
					_active.SetValue(kActionContinueWaitForEndIfElse, 0, TSendEventEnum::kSendEvent);
			} else if (command == kCommandEndIf) {
				_active.SetValue(kActionContinueWaitForEndIfElse, depth - 1, TSendEventEnum::kSendEvent);
			}
		} else {
			// (Night of the Rabbit) a script that registered a hook for the command is asked first; true: it has done the part
			auto hook = actionPartHook.find(command);
			bool handled = false;

			if (hook != actionPartHook.end()) {
				static TArgument parameter;
				static TArgument returnValue;

				parameter.Set(part);
				returnValue.SetType(TArgType::kBool);

				std::vector<TArgument *> arguments = {&parameter};
				std::vector<TArgument *> results = {&returnValue};

				LuaDebugName("ObjectRenderHook"); // (the original's label for it, as it is)
				handled = LuaExecuteFunction(hook->second, arguments, results) && returnValue.GetBool();
			}

			// (engines before 5.0.3 have no commands past 0xA0, the plugins' among them)
			if (!handled && (g_engineVersion >= EngineVersion::k503 || (unsigned int)(command - 5) <= 0x9B))
				executor.run(command); // (a command that it does not know goes to the plugins' functions)

			branchFound = executor._branchFound;
		}

		if (executor._quit)
			return;

		if (executor._newPosition >= 0)
			position = (size_t)executor._newPosition;

		guard--;

		if (guard == 0) {
			if (wxLog::loglevel > 0) {
				wxLog::logexpanded(L"Action \"%s\" (active id: %d, data id: %d) has executed more than 10000 action parts without a pause. Action is probably in an endless loop. Execution of action is stopped.",
				                   _data.GetName().c_str().wc_str(), dataId(_active), dataId(_data));
			}

			_finished = true;
			break;
		}

		if (executor._wait)
			break;

		if (!executor._stay) {
			_active.SetValue(kActionActionPartIndex, _active.GetInt(kActionActionPartIndex) + 1, TSendEventEnum::kSendEvent);
			position++;
		}

		if (_paused)
			break;
	}

	if (position == parts.size())
		_finished = true;

	// a cutscene that this action started and did not end ends with it
	if (_finished && game.GetLink(kGameCutsceneAction) == _active) {
		game.SetValue(kGameHideCursor, false, TSendEventEnum::kSendEvent);
		game.SetValue(kGameHideInterfaces, false, TSendEventEnum::kSendEvent);
		game.ClearLink(kGameCutsceneAction, false);

		if (wxLog::loglevel > ((g_traceFlags & 2) ? 0 : 1)) {
			wxLog::logexpanded(L"A cutscene was started in action \"%s\" (data id: %ld) but was not terminated",
			                   _data.GetNameWithParents(3).wc_str(), (long)dataId(_active));
		}
	}

	_executing = false;
}

// Confirmed (engine 5.3, TGAction::SkipToNextExecutable(TVList &, iterator &, bool &, bool &, bool), asm 43999-44200): goes on from the
// part at `position` (the if that is not true, or the else that was come to) and counts the ifs (TTActionPart::IsIFActionPart) and the
// end ifs; a part that is disabled (0x38D) is passed. An else (command 5), or an if with the second integer (0x24F) 1 that is not an
// 0xA0, is the next branch of the if of the level it is at (it opens no level of its own and its end if is the one of the if it follows):
// at the level of the if itself the skip stops there when `toEnd` is false (and says so in `branchFound`), else it goes on to the end if.
size_t TGAction::skipToNextExecutable(const TVList &parts, size_t position, bool toEnd, bool &branchFound) {
	int depth = 1;

	branchFound = false;

	auto advance = [&]() {
		_active.SetValue(kActionActionPartIndex, _active.GetInt(kActionActionPartIndex) + 1, TSendEventEnum::kSendEvent);
		position++;
	};

	advance();

	while (position < parts.size()) {
		TVisObjRef part(parts.at(position));

		if (part.GetBool(kActionPartDisabled)) {
			advance();
			continue;
		}

		int command = part.GetInt(kActionPartCommand);
		bool nextBranch = command == kCommandElse || (command != 0xA0 && isIfCommand(command) && part.GetInt(kActionPartAltInt2) == 1);

		if (nextBranch) {
			if (depth == 1 && !toEnd) {
				branchFound = true;
				return position;
			}
		} else if (isIfCommand(command)) {
			depth++;
		} else if (command == kCommandEndIf) {
			if (depth == 1)
				return position;

			depth--;
		}

		advance();
	}

	return position;
}

// Confirmed (asm lines 211382-211541): every running action is executed once (not while a video is
// playing); an action that is added meanwhile is executed too.
void TGAction::ContinueRunningActions(bool skip) {
	static t_SkipCutsceneInfo skipInfo;

	s_deletedActions = false;

	for (size_t i = 0; i < s_runningActions.size() && !gameControl()->IsVideoPlaying(); i++)
		s_runningActions[i]->Execute(skip, &skipInfo);
}

// Confirmed (asm lines 210995-211382): the cutscene is skipped: its action is executed in the skip
// mode (the commands then do their end results and tell where the cutscene ends), the characters
// and the view are put at their destinations, the music that changed on the way is made to take
// effect, and the character and the scene the cutscene ends with are shown.
void TGAction::SkipCutscene() {
	t_SkipCutsceneInfo info;

	info.character = gameControl()->GetCurrentCharacter()->GetRef();
	info.scene = gameControl()->GetScene()->GetRef();

	TVisObjRef game = gameControl()->GetGameSystem()->GetGame();
	TVisObjRef cutscene = game.GetLink(kGameCutsceneAction);

	for (TGAction *action : s_runningActions) {
		if (!(action->_active == cutscene))
			continue;

		action->Execute(true, &info);
		gameControl()->SetAllCharactersOnDestination();
		gameControl()->SetOnScrollDestination();

		for (TVisionaireObject *object : info.objects) {
			if (info.scene == *object) {
				// the music of the scene that is shown: its path is set again, for the scene to start it
				wxFileName music = info.scene.GetPath(kSceneBackgroundMusic);

				info.scene.SetValue(kSceneBackgroundMusic, music, TSendEventEnum::kNoEvent);
				info.scene.SetValue(kSceneBackgroundMusic, music, TSendEventEnum::kSendEvent);
				break;
			}
		}

		gameControl()->ResetState();
		gameControl()->ChangeCharacter(info.character, false, info.scene);
		action->_stopped = false;

		wxPoint noScroll;

		noScroll.x = -1;
		noScroll.y = -1;
		gameControl()->GetSceneControl()->SetNextStartScrollPos(noScroll);
		break;
	}

	game.ClearLink(kGameCutsceneAction, false);
}

} // End of namespace Shared
} // End of namespace Visionnaire
