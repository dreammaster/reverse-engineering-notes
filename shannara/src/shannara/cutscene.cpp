// Cutscenes. play_cutscene? is a script of video, voice and conversation calls (twelve scenes: the opening, the deaths, the endings). It is translated mechanically (tools/gen_cutscenes.py,
// game_out/gen_cut.cpp) and runs at once here: the video routines record what the original would play, in order, and the front end plays the list (Interface::startCutscene).
// The original opens NNNN.Q first and NNNN.FLC after it; the recording keeps the name the game uses and the player looks for both.
#include "shannara/game.h"

namespace Shannara {

#ifdef SHANNARA_GEN_CUTSCENES
uint32_t play_cutscene_(Game &g, uint32_t eax, uint32_t ecx, uint32_t argp);
#endif

uint32_t Game::play_cutscene_(uint32_t eax, uint32_t ecx, uint32_t s) {
	(void)s;
#ifdef SHANNARA_GEN_CUTSCENES
	const bool was = cutRecording;
	cutRecording = true;
	uint32_t r = Shannara::play_cutscene_(*this, eax, ecx, 0);
	cutRecording = was;
	return r;
#else
	(void)eax; (void)ecx;
	return 0;
#endif
}

// video_open?: the file name is a C string in the exe's data
uint32_t Game::video_open_(uint32_t, uint32_t edx, uint32_t, uint32_t, uint32_t) {
	_curVideo.clear();
	for (uint32_t i = 0; i < 64; i++) {
		uint32_t b = rd8(edx + i);
		if (!b)
			break;
		_curVideo += (char)b;
	}
	return 1;
}

// video_play?: plays the open video `edx` times (-1: until something stops it); nothing stops it here, so it always ends by itself (0)
uint32_t Game::video_play_(uint32_t, uint32_t edx, uint32_t, uint32_t, uint32_t) {
	if (cutRecording)
		cutAdd(CutEvent::Video, _curVideo, (int)edx, 0);
	return 0;
}

}
