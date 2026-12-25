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
uint32_t Game::sub_286C8(uint32_t eax, uint32_t s) {
	(void)s;
	const int mode = (int)eax, first = mode == 1 ? 1 : 3;
	int r = cutChoice ? cutChoice(mode) : first;
	if (r != first && r != first + 1)
		r = first;
	static const uint32_t kVideo[4] = {0xA3F7C, 0xA3F88, 0xA3F94, 0xA3FA0};     // 9510, 9505, 9530, 9520.flc
	wr32(0xC4644, (uint32_t)r);
	wr32(0xCFC28, kVideo[r - 1]);
	return (uint32_t)r;
}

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
	// (outside a video it is a handler's own animation of the room: once through)
	animation(CutEvent::Video, _curVideo, cutRecording ? (int)edx : 1, 0);
	return 0;
}

}
