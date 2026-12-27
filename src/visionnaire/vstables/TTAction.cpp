#include "vstables/TTAction.h"

#include "vstables/fieldIds.h"

namespace Visionnaire {
namespace Shared {

TVisObjRef TTAction::GetCommand() const {
	return GetLink(kActionCommand);
}

int TTAction::GetTypeAction() const {
	return GetInt(kActionExecutionType);
}

TVisObjRef TTAction::GetFixture() const {
	return GetLink(kActionFixture);
}

} // End of namespace Shared
} // End of namespace Visionnaire
