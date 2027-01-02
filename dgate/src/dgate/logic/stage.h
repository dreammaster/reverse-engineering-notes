/* What the rules ask of the screen, the sound and the player. The rules never draw anything themselves: a real stage does it, the comparison with the
 * original writes the calls down, and a stage that does nothing is enough to play by commands.
 *
 * Pictures are file << 8 | entry, see pic(). Addresses are those of tables and callbacks of the original (SVGA): they only say which one is meant, the
 * tables themselves come with the drawing. Slots are numbers of loaded animations. */
#ifndef DGATE_LOGIC_STAGE_H
#define DGATE_LOGIC_STAGE_H

#include "common/types.h"

namespace DGate {

class Stage {
public:
	/** For redraw(). */
	enum { kEverything = 0x10, kRoom = 0x20, kPicture = 0x40 };

	virtual ~Stage() {}

	/** Text for the main window. \n, \t and \v are part of it. */
	virtual void print(const std::string &text) = 0;
	/** A text in a window of its own, until a key or button is pressed. */
	virtual void showWindow(const std::string &text) = 0;
	/** The command line. */
	virtual void showCommand(int offered, int verb, int obj, int obj2, int verb2, int obj3) = 0;
	virtual void speak(int voice) = 0;

	/** Around each command of the player. Before it is the time to keep the state for undo. */
	virtual void turnStarts() {}
	virtual void turnEnds() {}

	// Drawing
	virtual void redraw(int what) = 0;
	virtual void drawRoom() = 0;
	virtual void drawParty(int count, bool always) = 0;
	virtual void selectPictureWindow(int which) = 0;
	virtual void showPictures(int region, int picture, int count) = 0;
	virtual void drawPicture(int picture, int mode) = 0;
	virtual void fullScreenPicture(int picture) = 0;
	virtual void hideOverlays(uint32 table, int count) = 0;
	virtual int drawOverlays(uint32 table, int count) = 0;
	virtual void highlight(uint32 table) = 0;
	virtual void clearHighlights() = 0;
	virtual void hidePointer() {}
	virtual void showPointer() {}
	virtual void busyPointer() {}

	// Animations
	virtual void unloadPictures() = 0;
	virtual void stopAnimations() = 0;
	/** Returns the slot. */
	virtual int loadAnimation(int picture, int count, int x, int y) = 0;
	virtual void setAnimationCallback(int slot, uint32 function) = 0;
	virtual void removeAnimation(int slot) = 0;
	virtual void startAnimation(int slot) = 0;
	virtual void startAnimations() = 0;
	virtual void pauseAnimation(int slot) = 0;
	virtual void showFrame(int slot, int picture, int frame) = 0;
	virtual void animate(int times) = 0;
	virtual void animateUntilInput(int times) = 0;
	/** Until a callback has set the flag. */
	virtual void animateUntil(uint8 &flag) = 0;
	virtual void nextFrame010() = 0;                 // Limbeck's Study
	virtual void animateDwarf() = 0;
	virtual void drawWorker(int how) = 0;

	// Sound
	/** times: 0 = until it is stopped. Nothing happens if it is playing. */
	virtual void playSound(int id, int times, uint32 whenDone) = 0;
	virtual void stopSound(int id) = 0;
	virtual void fadeInSound(int id) = 0;
	virtual void fadeOutSound(int id) = 0;
	virtual bool isSoundPlaying(int id) = 0;
	/** A function of the rules (Logic::goOn) that is called again and again while the player may do something; 0 = none. */
	virtual void setRegular(uint32 function) = 0;
	/** chooser: the function that chose the tune; the original gives it to its sound library, but it does nothing when called from there. */
	virtual void playMusic(int tune, uint32 chooser) = 0;
	/** volume: 0 .. 127; a sound starts with 100. */
	virtual void setSoundVolume(int id, int volume) = 0;
	/** Speaks at once, not after the command as speak() does. */
	virtual void speakNow(int voice, uint32 meanwhile) = 0;
	virtual bool hasVoices() = 0;                     // and they are switched on

	// Waiting
	virtual int waitForInput(int ticks) = 0;
	virtual void waitForRelease() = 0;
	virtual void setTimeout(int ticks) = 0;
	virtual bool isTimeout() = 0;

	// Conversations. From conversationStarts to conversationEnds there is a picture of a person instead of the main screen
	/** For conversationText: more text of the same person, or a menu, which appears while the text is still there. */
	enum Following { kText, kMenu, kNothing };
	virtual void conversationStarts(int picture) = 0;
	virtual void conversationEnds() = 0;
	virtual bool hasVoice(int voice) = 0;
	/** What the person says; words between quotation marks look different. voice: -1 = none. Comes back when the player has read it, or if a menu follows,
	 * when it has been spoken. number: for the few texts during which the picture doesn't move. */
	virtual void conversationText(int number, const std::string &text, int voice, Following following) = 0;
	/** The player chooses what to say; -1 to leave the conversation (the game ends or is restored). */
	virtual int chooseLine(const std::vector<std::string> &lines, int selected) = 0;
	virtual void speakLine(int voice) = 0;
	virtual void changePortrait(int picture, int frame) = 0;
	/** The colors that belong to a picture. */
	virtual void changePalette(int picture) = 0;

	// Special screens
	/** The page that was open at the end. */
	virtual int readBook(int book, int page) = 0;
	/** The verb of the chosen spell; 0 or less for none. */
	virtual int chooseSpell() = 0;
	/** A landing on the map; -1 if none was chosen. */
	virtual int choosePlace(int realm, uint32 how, int start) = 0;
	virtual void playCutscene(uint32 name, int number, uint32 function) = 0;
	virtual int pipePuzzle() = 0;
	virtual int valvePuzzle() = 0;
	virtual int clockPuzzle() = 0;
	virtual int boardPuzzle() = 0;
	virtual int focusPuzzle(int which) = 0;
	virtual void shipLeaves(int how) = 0;
	virtual void nexusVideo() = 0;
	virtual int gatewayVideo() = 0;
	virtual void ending() = 0;
	/** The player has died and chooses what to do now. */
	virtual void gameOver() = 0;
	virtual void quit() = 0;
};

} // namespace DGate

#endif
