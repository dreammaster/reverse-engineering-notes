/* Films in a frame, with a text below them for each part (original: 0x53B55). */
#ifndef DGATE_SCREENS_CUTSCENE_H
#define DGATE_SCREENS_CUTSCENE_H

#include "dgate/screens/special.h"

namespace DGate {

class CutsceneScreen : public SpecialScreen {
public:
	explicit CutsceneScreen(MainScreen &main) : SpecialScreen(main) {}
	/** parts: a list in the program; sounds: the function that the original calls for each frame, 0 = none. */
	void run(uint32 parts, int count, uint32 sounds);

private:
	/** What is heard from a frame on. */
	struct Cue {
		int frame;
		int what;       // Sound
		int id;
		int volume;     // 0: as it is
	};
	enum Sound { kSound, kLine, kAwaitLine, kStopLine };

	/** The part of the film that is seen. */
	void showFrame(const byte *pixels);
	void play(const Cue *cues, size_t count, int frame);
	void soundsOf(uint32 function, const std::string &film, int frame);
	/** At the storeroom of the elven ship. */
	void fight(int frame);
	void sound(int id, int volume = 0, int times = 1);
};

} // namespace DGate

#endif
