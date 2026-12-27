#pragma once

#include "stubs/WxStub.h"

namespace Visionnaire {
namespace Shared {

void CleanUp(bool forceExit);
bool ParseCommandLine(int argc, char **argv, wxCmdLineParser &parser);
bool Init(const wxString &appName, wxSize &surfaceSize, wxSize &renderSize, int argc, char **argv,
          wxCmdLineParser &parser);
void TerminateApplication();
bool CreateWindowGL(const wxSize &windowSize, wxSize &renderSize, long brightness);
void ShowMessageBox(const wxString &title, const wxString &message);
void ShowFrame(void *userData);

} // End of namespace Shared
} // End of namespace Visionnaire
