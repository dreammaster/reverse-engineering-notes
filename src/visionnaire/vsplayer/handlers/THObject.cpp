#include "vsplayer/handlers/THObject.h"

#include "vsplayer/handlers/ConditionListener.h"

#include "datastruct/visionaireobject.h"
#include "vsplayer/control/gameControl.h"
#include "vsplayer/main/AppGlobals.h"
#include "vstables/fieldIds.h"
#include "vstables/records.h"

namespace Visionnaire {
namespace Shared {

// TGameControl implements everything used from it here, but g_pGameControl is only
// declared as TMasterControl* (AppGlobals.h) - the same cast the other classes use.
static TGameControl *gameControl() {
	return static_cast<TGameControl *>(g_pGameControl);
}

// Confirmed (asm lines 114616-114682)
THObject::THObject(const TVisObjRef &ref) : TGObject(ref) {
	if (!_objRef.IsEmpty())
		_objRef.RegisterEventHandler(this, TEventEnum::kChanged);

	// (5.3: the condition and the variable the object is compared with, BasicEntity::RegisterCondVal)
	RegisterConditionAndValue(this, _objRef, kObjectCondition, kObjectValue, _conditions);
}

// Confirmed (asm lines 113494-113553)
THObject::~THObject() {
	if (!_objRef.IsEmpty())
		_objRef.UnRegisterEventHandler(this);

	UnRegisterConditions();
}

// Confirmed (asm lines 114721-114752)
void THObject::UnRegisterConditions() {
	UnRegisterConditionHandlers(this, _conditions);
}

// Confirmed (asm lines 113666-114205): see ConditionListener.h.
void THObject::RegisterConditions(TVisObjRef &condition, TVList &path) {
	RegisterConditionHandlers(this, condition, path, _conditions);
}

// Confirmed (asm lines 114212-114585). Which field changed is all that is given: the new
// value is read from the data.
void THObject::OnEvent(TEventEnum /*event*/, int field, TVisionaireObject * /*object*/) {
	switch (field) {
	case kObjectDestVisibility:
		SetDestAlpha(_objRef.GetInt(kObjectDestVisibility), _objRef.GetInt(kObjectTimeToDestVisibility));
		break;
	case kObjectVisibility:
		SetDestAlpha(_objRef.GetInt(kObjectVisibility), 0);
		break;
	case kObjectPosition:
		_position = *_objRef.GetPoint(kObjectPosition);
		break;
	case kObjectOffset:
		_sprite.SetPosition(_spritePosition + *_objRef.GetPoint(kObjectOffset), -1.0f);
		break;
	case kObjectScrollFactorX:
	case kObjectScrollFactorY:
		// (a negative factor is set to 0, also in the data)
		_scrollX = _objRef.GetInt(kObjectScrollFactorX);

		if (_scrollX < 0) {
			_scrollX = 0;
			_objRef.SetValue(kObjectScrollFactorX, 0, TSendEventEnum::kNoEvent);
		}

		_scrollY = _objRef.GetInt(kObjectScrollFactorY);

		if (_scrollY < 0) {
			_scrollY = 0;
			_objRef.SetValue(kObjectScrollFactorY, 0, TSendEventEnum::kNoEvent);
		}

		_scrolls = (_scrollX != 100 || _scrollY != 100);
		_scrollX -= 100;
		_scrollY -= 100;
		_sprite.SetParallax(_scrollX, _scrollY);

		if (_currentAnimation)
			_currentAnimation->SetParallax(_scrollX, _scrollY);
		break;
	case kObjectScale:
		// (one scale for both directions)
		_objRef.SetValue(kObjectScaleX, _objRef.GetFloat(kObjectScale), TSendEventEnum::kSendEvent);
		_objRef.SetValue(kObjectScaleY, _objRef.GetFloat(kObjectScale), TSendEventEnum::kSendEvent);
		break;
	case kObjectScaleY:
	case kObjectScaleX:
		_sprite.SetScale(_objRef.GetFloat(kObjectScaleX), _objRef.GetFloat(kObjectScaleY));
		break;
	case kObjectRotationCenter:
		_sprite.SetRotationCenter(*_objRef.GetPoint(kObjectRotationCenter));
		// (the original goes on to read the matrix id too)
		_sprite.SetMatrixId(_objRef.GetInt(kObjectMatrixId));
		break;
	case kObjectMatrixId:
		_sprite.SetMatrixId(_objRef.GetInt(kObjectMatrixId));
		break;
	case kObjectRotation:
		_sprite.SetRotation(_objRef.GetFloat(kObjectRotation));
		break;
	case kValueInt:
	case kConditionValue: {
		// the value of a variable of the condition changed
		SetActive(IsActiveWithValue(_objRef, kObjectCondition, kObjectConditionNegate, kObjectValue, kObjectValueInt, kObjectValueOperator));
		gameControl()->UpdateCurrentObject();
		break;
	}
	case kObjectValue:
	case kObjectCondition:
		// the condition itself was replaced, or the variable it is compared with
		RegisterConditionAndValue(this, _objRef, kObjectCondition, kObjectValue, _conditions);
		break;
	default:
		break;
	}
}

} // End of namespace Shared
} // End of namespace Visionnaire
