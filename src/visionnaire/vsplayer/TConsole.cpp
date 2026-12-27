#include "vsplayer/TConsole.h"

namespace Visionnaire {
namespace Shared {

bool TConsole::Draw() {
	return false;
}

void TConsole::DrawInScene() {
}

void TConsole::Init() {
}

bool TConsole::HandleKeyEvent(TKeyboardMessageEnum /*msg*/, wxString /*name*/, int /*a*/, unsigned short /*b*/) {
	return false;
}

} // End of namespace Shared
} // End of namespace Visionnaire
