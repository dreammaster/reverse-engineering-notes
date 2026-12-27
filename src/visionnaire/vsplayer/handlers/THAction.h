// Confirmed (Deponia_Linux.asm lines 187010-187130, all 5 manifest-listed methods): the running
// action the game creates (see TGAction): it also listens to the changes of its record (the
// handler does nothing).
#pragma once

#include "datastruct/eventhandler.h"
#include "vsplayer/actions/TGAction.h"

namespace Visionnaire {
namespace Shared {

class THAction : public TGAction, public TEventHandlerInterface {
public:
	THAction(const TVisObjRef &active, const TVisObjRef &data);
	~THAction() override;

	void OnEvent(TEventEnum event, int field, TVisionaireObject *object) override;
};

} // End of namespace Shared
} // End of namespace Visionnaire
