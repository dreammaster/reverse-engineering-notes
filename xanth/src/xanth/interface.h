/* The player's side of the game: mouse clicks turn into commands (the sentence builder of the original).
 *
 * A click on a verb of the list selects it (it turns yellow); a click on an object of the room picture then completes the sentence for a verb that takes one
 * object, or gives the first object of one that takes two ("Attach <thing> to ..."), and the next object click completes that. A completed sentence is one turn:
 * Game::executeCommand, after which the screen shows the answer.
 */
#ifndef XANTH_INTERFACE_H
#define XANTH_INTERFACE_H

#include "common/files.h"
#include "xanth/display.h"
#include "xanth/game.h"

namespace Xanth {

struct VerbInfo;

class Interface {
public:
	Interface(Game &game, Display &display);

	/** Starts the game on the screen: the interface, the first room. */
	void start();
	/** The start of play after the intro (sub_1DE58): if games were saved, "Restore?" is asked once (sub_41920); a restored game is where play goes on, else the game begins. */
	void startUp();
	/** The pointer moved: the name of the object under it is shown. */
	void move(int x, int y);
	/** A click (left button) at a point of the 320x200 screen. */
	void click(int x, int y);

	/** Where saved games are written and read (the game folder by default); without it Save and Restore do nothing. */
	void setSaveFiles(const Common::GameFiles *files) { _files = files; }
	/** A double click: the thing under the pointer gets its default verb (what the sentence line shows while hovering). */
	void doubleClick(int x, int y);
	/** A key (handle_key_event?): H and ? the help, Z and F1 WAIT, F2 the system menu, U and F4 UNDO, F5 and F6 quick save and restore (a letter in either case). F-keys are 0x13B..0x140. */
	void key(int key);
	/** The Help menu (show_help_dialog): what an adventure game is, the on-line tutorial and the two quick reviews (recordings of a game played, replayed here), the keyboard shortcuts and hints. */
	void help();
	/** A tutorial of the original (tutorial_start?): the game goes back to its start, the recording of the help file plays through the interface, and the game of the player comes back. */
	void tutorial(const std::string &file);
	/** A whole command as a turn of the game (what a completed sentence does), for tests and scripted play. */
	void command(int verb, int dobj, int iobj) {
		_verb = verb;
		execute(dobj, iobj);
	}
	/** True once the player chose Quit. */
	bool quitRequested() const { return _quit; }

	int verb() const { return _verb; }
	int firstObject() const { return _dobj; }

private:
	void execute(int dobj, int iobj);
	std::string shortName(int obj);
	struct PairVerb {
		int verb, first, second;
	};
	PairVerb verbForPair(int first, int second);
	std::string prepositionFor(const VerbInfo *info, int verb, int iobj);
	int defaultVerb(int obj);
	void diskMenu();
	/** What the game asks of the system (Display::setSystemHook): start over (1), restore a saved game with its dialog (2), undo (3), quit (4), the score box (5), save the game with its dialog (6). */
	int system(int what);
	void showStatus();
	/** The verb list of the screen. */
	void showVerbs();
	/** The cell of the thing chosen first (a companion or a carried thing) gets its yellow background, or loses it when the sentence is gone. */
	void syncSelection();
	/** sub_1923E: what was chosen of a sentence so far is dropped. */
	void dropSentence();
	std::string message(unsigned id) const { return _game.messages.string(0xF0010000u | id); }
	std::vector<int> verbsOf(int obj);
	void showObjectVerbs(int obj);
	void undo();
	Common::Bytes _undoState;
	bool _canUndo;
	/** The Save and Restore dialogs (write_game_state(2), read_game_state(2)); true if a game was saved / brought back. */
	bool saveGame();
	bool restoreGame();
	/** The files of saved games (XANTHnnn.SAV, the number 0 to 198) with their descriptions, the newest (highest number) first. */
	std::vector<Display::SaveEntry> savedGames() const;
	std::string slotName(int slot) const;
	const Common::GameFiles *_files;
	bool _quit;

	Game &_game;
	Display &_display;
	std::vector<int> _verbIds, _extraIds;      // the usual verb list and the verbs of the clicked thing
	int _defaultSel;                           // the display index of the verb chosen for the clicked thing, -1 = none
	bool _putHover;                            // the pointer is over a second thing while the first one is only waiting with its default verb: "Put" is shown
	bool _fromDefault;                         // the chosen verb was chosen for a clicked thing (its default), not by the player
	int _pendingObj;                           // the thing clicked while no verb was chosen
	int _selected;               // index into _verbIds, -1 = none
	int _verb, _dobj;
};

} // namespace Xanth

#endif
