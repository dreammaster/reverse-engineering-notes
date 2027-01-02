/* The videos: the intro, the way between a realm and the Nexus, the end with the credits (original: 0x5D13F - 0x5E246).
 * Each is a list of cues in the program: at which frame a sound starts, when it fades and so on. */
#ifndef DGATE_SCREENS_VIDEO_H
#define DGATE_SCREENS_VIDEO_H

#include "dgate/screens/special.h"

namespace DGate {

class VideoScreen : public SpecialScreen {
public:
	explicit VideoScreen(MainScreen &main) : SpecialScreen(main, true) {}
	~VideoScreen() override;

	/** The intro, the credits and what happened before the game starts. */
	void playIntro();
	/** The ship flies through the Death Gate. */
	void playFlight();
	void playEnding();
	/** atEnd: with other music, and slower. */
	void showCredits(bool atEnd);

private:
	struct Cue {
		int frame, what, id, times, volume;
	};
	struct Fade {
		int level, step;    // of 63; step 0: none
	};

	/** The screen black and without the pointer. */
	void begin();
	void clear();
	/** A list of cues; a key or a click ends it and all lists after it. */
	void play(uint32 address, int count);
	void showPalette(int level, int of);
	void waitForRetrace();
	void fade(bool in, int step);
	/** A fade that goes on with the frames. */
	void fadeWithFrames();
	void stopSounds();
	/** A picture with what is told about it. how: 1 = it fades in, 0 = with the palette that is there, -1 = the last one. */
	void showStory(int picture, int voice, int ms, int how);
	/** Texts at the end that fade in and out. */
	void showEpilogue();
	void setWhite(int level);
	void speakUntilRead(int voice);
	/** False if the player wants to go on. */
	bool wait(int ms);

	bool _begun = false;
	byte _colors[768] = {};
	Fade _fade = {0, 0};
};

} // namespace DGate

#endif
