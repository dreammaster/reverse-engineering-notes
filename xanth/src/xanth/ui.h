/* What the game logic needs from the platform: text output, waiting, sounds, dialogs and all the drawing the original's logic triggers.
 *
 * The logic (src/xanth/logic, game.cpp) calls these as the original calls its screen, window, mouse and sound routines. A `Ui` implementation draws and plays;
 * the headless one used by the tests only records what was asked (`RecordingUi`), which is what the oracle of engine/host records too.
 *
 * Functions of the original that only draw or play and that are not understood yet are reached through `other(name, args)`, so the logic that calls them
 * stays complete; each is replaced by a named member when its meaning is known.
 */
#ifndef XANTH_UI_H
#define XANTH_UI_H

#include <cstdio>

#include "common/types.h"

namespace Xanth {

class Ui {
public:
	virtual ~Ui() {}

	/** Prints text in the text window (Font_WriteMessage); the message has been formatted already. Returns what the original returns (see Game::message). */
	virtual int printText(const std::string &text) = 0;
	/** Prints one character (wputchar). */
	virtual int putChar(int ch) = 0;
	/** Draws a text box (show_text_box). */
	virtual int showTextBox(const std::string &text) = 0;
	/** Plays a digital sound effect file (realsound_play). */
	virtual int playSound(const std::string &file) = 0;
	/** Waits for `ticks` timer ticks or a click (wait_ticks_or_click). */
	virtual int waitTicksOrClick(int ticks) = 0;
	/** Asks a yes/no question; true for yes (show_yes_no_dialog). */
	virtual bool askYesNo(const std::string &question) = 0;

	// ---- conversations (Conversation_Show)
	/** Starts a conversation scene: the picture (file << 8 | entry) in a frame on the marble background. */
	virtual void conversationBegin(int picNum) { (void)picNum; }
	/** One line of speech (shown to the right of the picture); `wait`: wait for a click before going on; `voiceTrack`: the recording of the line (0xFFFF: none). */
	virtual void conversationLine(const std::string &text, bool wait, int voiceTrack) { (void)text; (void)wait; (void)voiceTrack; }
	/** voc_track_length > 0: the speech of the CD has a recording with this number (false without a sound device or the voice file). */
	virtual bool hasVoice(int track) { (void)track; return false; }
	/** A menu of replies below the picture; `initial` is the entry that starts highlighted; returns the entry chosen. */
	virtual int conversationMenu(const std::vector<std::string> &options, int initial) { (void)options; return initial < 0 ? 0 : initial; }
	/** The end of the conversation: the scene is taken down and the game screen comes back. */
	virtual void conversationEnd() {}

	/** The companion selection screen: the player clicks one of the four people; returns the object id chosen, one of `ids`. */
	virtual int chooseCompanion(const int *ids, int count) { (void)count; return ids[0]; }

	/** A key or mouse button is waiting (sub_6D201): the cutscenes then stop. */
	virtual bool inputPending() { return false; }
	/** One text of a cutscene (conv_handle_text and its wait): the words in the cutscene font and the colour of the palette in the rectangle from (x, y) to x2, then taken
	 *  away again after `ms` milliseconds or a click; returns 1 if the player pressed Escape (the rest of the cutscene is skipped). With the CD's speech (`voiceTrack` can be played) the recording is
	 *  played instead and the text stays until it has ended and 300 ms more. */
	virtual int cutsceneText(const std::string &text, int x, int y, int x2, int colour, int ms, int voiceTrack) { (void)text; (void)x; (void)y; (void)x2; (void)colour; (void)ms; (void)voiceTrack; return 0; }

	// ---- the flames behind the intro and the demon scenes (overlay code sub_3F210 / sub_3F3C9 / sub_3F3E0 / sub_3F364 of the original): five layers of picture sequences over a dark
	// ---- picture, the palette fading in and out. showDemonConv drives them; the headless Ui has none and the scene is over at once.
	/** sub_3F210 (sub_31225): the scene is set up, the palette is black and starts to fade in; `intro`: the intro scene (the second layer plays too). */
	virtual void flameBegin(bool intro) { (void)intro; }
	/** sub_3F3C9 (sub_31239): the last layer has played to its end. */
	virtual bool flameDone() { return true; }
	/** sub_3F3E0 (sub_31243): one pass of the director (the original calls it in a loop; a Ui lets time pass here). */
	virtual void flameTick() {}
	/** The end of showDemonConv: the palette fades out (unk_8BCE6 = 0x3F, then sub_31243 until it is below 0). */
	virtual void flameFadeOut() {}
	/** sub_3F364 (sub_3122F): the layers are freed and the screen goes black; true if the key waiting was Escape (Events_GetKey). */
	virtual bool flameEnd() { return false; }

	/** show_title: the Legend logo that opens the game (pictures 0x6200.. of XANTH_98.PIC: it fades in, three rows of frames play, the colours fade out). A key or click stops it. */
	virtual void showTitle() {}

	/** The music (play_music_entry?): `entry` holds the number of the file XANTH_nn.MUS in its high byte and the tune in its low byte; `loop`: it starts again when it ends. A new tune
	 *  replaces the one that plays. A Ui without sound ignores it. */
	virtual void playMusic(int entry, bool loop) { (void)entry; (void)loop; }
	/** The music stops. */
	virtual void stopMusic() {}

	/** A routine of the original that draws, animates or plays; `name` is its name in the original (sub_XXXXX where nothing better is known), `args` the words it was called with. */
	virtual int other(const char *name, const intptr_t *args, int count) = 0;
};

/** A Ui that does nothing and returns 0 from everything - the behaviour of the oracle's stubs - while keeping a log of the text-producing calls. */
class RecordingUi : public Ui {
public:
	std::vector<std::string> log;
	std::vector<std::string> others;       // names of the routines reached through other(), in call order
	std::vector<int> picks;                // the options (counted from 0) the player chooses in the next conversation menus; the first one is chosen when none is left

	virtual int printText(const std::string &text) { log.push_back("Font_WriteMessage|" + text); return 0; }
	virtual int putChar(int ch) {
		std::string s("wputchar|");
		if (ch >= 0x20 && ch < 0x7F)
			s += (char)ch;
		log.push_back(s);
		return 0;
	}
	virtual int showTextBox(const std::string &text) { log.push_back("show_text_box|" + text); return 0; }
	virtual int playSound(const std::string &file) { log.push_back("realsound_play|" + file); return 0; }
	virtual int waitTicksOrClick(int) { return 0; }
	virtual bool askYesNo(const std::string &) { return false; }
	virtual int other(const char *name, const intptr_t *, int) { others.push_back(name); return 0; }
	virtual int cutsceneText(const std::string &text, int, int, int, int, int, int) { log.push_back("cutscene_text|" + text); return 0; }
	virtual int chooseCompanion(const int *ids, int count) {
		int c = 0;
		if (!picks.empty()) {
			c = picks.front();
			picks.erase(picks.begin());
		}
		others.push_back("chooseCompanion");
		return ids[c >= 0 && c < count ? c : 0];
	}
	virtual void conversationBegin(int picNum) { char b[32]; snprintf(b, sizeof(b), "conversation|%X", picNum); log.push_back(b); }
	virtual void conversationLine(const std::string &text, bool, int) { log.push_back("conversation_line|" + text); }
	virtual int conversationMenu(const std::vector<std::string> &options, int initial) {
		for (size_t i = 0; i < options.size(); i++)
			log.push_back("conversation_option|" + options[i]);
		if (!picks.empty()) {
			int c = picks.front();
			picks.erase(picks.begin());
			return c >= 0 && c < (int)options.size() ? c : 0;
		}
		return initial < 0 ? 0 : initial;
	}
};

} // namespace Xanth

#endif
