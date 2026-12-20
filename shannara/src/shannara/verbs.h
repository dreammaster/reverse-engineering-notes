/* The verbs' default handlers (the 78 verbdef_* functions of the original, run when no object handler took the command). */
#ifndef SHANNARA_VERBS_H
#define SHANNARA_VERBS_H

#include "shannara/game.h"

namespace Shannara {

/** Registers every verb default written so far. */
void registerVerbs(Game &game);

} // namespace Shannara

#endif
