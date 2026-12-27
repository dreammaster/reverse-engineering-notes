#include "vsplayer/handlers/ConditionListener.h"

#include <cwchar>
#include <string>

#include "datastruct/visionaireobject.h"
#include "stubs/WxStub.h"
#include "vstables/fieldIds.h"
#include "vstables/records.h"

namespace Visionnaire {
namespace Shared {

// Adds "'name' (id: n)" and the suffix to the text of the way down to a condition.
static void appendCondition(std::wstring &text, const TVisObjRef &condition, const wchar_t *suffix) {
	std::wstring name = condition.GetName().c_str().ToStdWstring();
	wchar_t number[16];

	swprintf(number, 16, L"%d", PackVisId(condition.GetId()));
	text += L"'" + name + L"' (id: " + number + L")" + suffix;
}

// Confirmed (THObject::RegisterConditions(), asm lines 113666-114205, and the same code
// in THButton, 115101-115640): a condition that is a variable is listened to; one that is
// made of two others lists them (one level at a time: a condition that is already on the way
// down is a cycle, which is logged).
void RegisterConditionHandlers(TEventHandlerInterface *handler, TVisObjRef &condition, TVList &path,
                               TVList &variables) {
	if (condition.GetBool(kConditionIsVariable)) {
		condition.RegisterEventHandler(handler, TEventEnum::kChanged);
		variables.push_back(condition);
		return;
	}

	for (TVisionaireObject *item : path) {
		if (condition == *item) {
			if (wxLog::loglevel > 0) {
				// the way down to it
				std::wstring chain;

				for (TVisionaireObject *step : path)
					appendCondition(chain, TVisObjRef(step), L" - ");

				appendCondition(chain, condition, L"");

				TVisObjRef first(path.front());

				wxLog::logexpanded(L"Condition '%s' (id: %d) has a cyclic reference: %s", first.GetName().c_str().wc_str(),
				                   PackVisId(first.GetId()), wxString(chain).wc_str());
			}
			return;
		}
	}

	path.push_back(condition);

	// (Night of the Rabbit: a condition lists the conditions it is made of, any number of them, in ConditionConditions; before
	// that it has two, Condition1 and Condition2)
	TVList conditions;

	if (g_engineVersion >= EngineVersion::k503) {
		condition.GetLinks(kConditionConditions, TypeOrder::kValue0, conditions);
	} else {
		TVisObjRef first = condition.GetLink(kConditionCondition1);
		TVisObjRef second = condition.GetLink(kConditionCondition2);

		if (!first.IsEmpty())
			RegisterConditionHandlers(handler, first, path, variables);
		if (!second.IsEmpty())
			RegisterConditionHandlers(handler, second, path, variables);
	}

	for (TVisionaireObject *item : conditions) {
		TVisObjRef child(item);

		if (!child.IsEmpty())
			RegisterConditionHandlers(handler, child, path, variables);
	}

	path.pop_back();
}

// Confirmed (THObject::UnRegisterConditions(), asm lines 114721-114752)
void UnRegisterConditionHandlers(TEventHandlerInterface *handler, TVList &variables) {
	for (TVisionaireObject *item : variables)
		TVisObjRef(item).UnRegisterEventHandler(handler);

	variables.clear();
}

// Confirmed (BasicEntity::IsActive, asm lines 537875-538020)
bool IsActiveWithValue(TVisObjRef &ref, int conditionField, int negateField, int valueField, int intField, int operatorField) {
	// (only engine 5.3 has values that show an object or a button)
	TVisObjRef value(g_engineVersion >= EngineVersion::k53 ? ref.GetLink(valueField) : TVisObjRef());
	TTCondition condition(ref.GetLink(conditionField));
	bool active = false;

	if (!condition.IsEmpty() || value.IsEmpty())
		active = condition.IsTrue() != ref.GetBool(negateField);

	if (value.IsEmpty())
		return active;

	int current = value.GetInt(kValueInt);
	int number = ref.GetInt(intField);

	switch (ref.GetInt(operatorField)) {
	case 0:
		active |= (current == number);
		break;
	case 1:
		active |= (current != number);
		break;
	case 2:
		active |= (current <= number);
		break;
	case 3:
		active |= (current < number);
		break;
	case 4:
		active |= (current >= number);
		break;
	case 5:
		active |= (current > number);
		break;
	default:
		break;
	}

	return active;
}

// Confirmed (BasicEntity::RegisterCondVal, asm lines 538742-538830)
void RegisterConditionAndValue(TEventHandlerInterface *handler, TVisObjRef &ref, int conditionField, int valueField, TVList &variables) {
	UnRegisterConditionHandlers(handler, variables);

	TVisObjRef value(g_engineVersion >= EngineVersion::k53 ? ref.GetLink(valueField) : TVisObjRef());

	if (!value.IsEmpty()) {
		value.RegisterEventHandler(handler, TEventEnum::kChanged);
		variables.push_back(value);
	}

	TVisObjRef condition(ref.GetLink(conditionField));

	if (!condition.IsEmpty()) {
		TVList path;

		RegisterConditionHandlers(handler, condition, path, variables);
	}
}

} // End of namespace Shared
} // End of namespace Visionnaire
