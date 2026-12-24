/* Boxes over the main screen: options, saving and restoring, help, quitting; and for now what milestones 5 - 7 will show instead. */
#include "dgate/mainscreen.h"

namespace DGate {

void MainScreen::askToQuit() { ask(kQuit); }
void MainScreen::save() {}
void MainScreen::restore() {}
void MainScreen::options() {}
void MainScreen::help() {}
void MainScreen::undo() { ask(kUndo); }
void MainScreen::gameOver() { ask(kRestart); }

// Conversations
void MainScreen::conversationStarts(int) {}
void MainScreen::conversationEnds() {}
bool MainScreen::hasVoice(int) { return false; }
void MainScreen::conversationText(int, const std::string &text, int, Following) {
	print(text + "\v");
	waitForInput(0);
}
int MainScreen::chooseLine(const std::vector<std::string> &lines, int) {
	const int chosen = choose(std::string(), lines);
	return leaving() ? -1 : chosen - 1;
}
void MainScreen::speakLine(int) {}
void MainScreen::changePortrait(int, int) {}
void MainScreen::changePalette(int) {}

// Special screens
int MainScreen::readBook(int, int page) { return page; }
int MainScreen::chooseSpell() { return 0; }
int MainScreen::choosePlace(int, uint32, int) { return -1; }
void MainScreen::playCutscene(uint32, int, uint32) {}
int MainScreen::pipePuzzle() { return 0; }
int MainScreen::valvePuzzle() { return 0; }
int MainScreen::clockPuzzle() { return 0; }
int MainScreen::boardPuzzle() { return 0; }
int MainScreen::focusPuzzle(int) { return 0; }
void MainScreen::shipLeaves(int) {}
void MainScreen::nexusVideo() {}
int MainScreen::gatewayVideo() { return 0; }
void MainScreen::ending() { ask(kQuit); }

} // namespace DGate
