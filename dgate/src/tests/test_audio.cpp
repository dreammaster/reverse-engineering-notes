// The mixer of the front ends, with the game's own sounds and tunes: test_audio GAMEFOLDER
#include <cstdio>
#include <cstdlib>

#include "frontend/audio.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static int loudness(Audio &a, size_t count) {
	std::vector<int16> s(count);
	a.mix(&s[0], count);
	int most = 0;
	for (int16 v : s)
		most = std::max(most, abs(v));
	return most;
}

int main(int argc, char **argv) {
	enum { kSkipped = 77, kEffect = 2562, kLoop = 2500, kLine = 1213, kTune = 23, kFirstMissing = 100000 };
	Audio a;
	if (argc < 2 || !a.open(argv[1])) {
		printf("skipped: no game files\n");
		return kSkipped;
	}
	CHECK(loudness(a, 1000) == 0);

	a.playSound(kEffect, false);
	a.playSound(kLoop, true);
	CHECK(a.isSoundPlaying(kEffect) && a.isSoundPlaying(kLoop) && !a.isSoundPlaying(kLine));
	CHECK(loudness(a, 20000) > 0);
	for (int i = 0; i < 60; i++)
		loudness(a, Audio::kRate);
	CHECK(!a.isSoundPlaying(kEffect) && a.isSoundPlaying(kLoop));
	a.setSoundVolume(kLoop, 0);
	CHECK(loudness(a, Audio::kRate) == 0);
	a.stopSound(-1);
	CHECK(!a.isSoundPlaying(kLoop));

	CHECK(a.hasVoice(kLine) && !a.hasVoice(-1) && !a.hasVoice(kFirstMissing) && !a.playVoice(kFirstMissing));
	CHECK(a.playVoice(kLine) && a.isVoicePlaying());
	a.stopSound(-1);
	CHECK(a.isVoicePlaying());
	int pauses = 0;
	for (int i = 0; i < 6000 && a.isVoicePlaying(); i++) {
		pauses += a.isVoiceSilent();
		loudness(a, Audio::kRate / 100);
	}
	CHECK(!a.isVoicePlaying());
	printf("%d of the steps are pauses\n", pauses);

	int on = 0, volume = -1;
	a.setSink([&](uint32 m) {
		on += (m & 0xF0) == 0x90;
		if ((m & 0xFFF0) == 0x07B0)
			volume = (int)(m >> 16);
	});
	a.playMusic(kTune);
	for (int i = 0; i < 1000; i++)
		a.advanceMusic(0.01);
	CHECK(on > 10 && a.isMusicPlaying());
	a.playMusic(-1);
	for (int i = 0; i < 70; i++)
		a.advanceMusic(0.01);
	CHECK(a.isMusicPlaying() && volume >= 0 && volume < 40);
	for (int i = 0; i < 20; i++)
		a.advanceMusic(0.01);
	CHECK(!a.isMusicPlaying());
	printf(failures ? "%d failures\n" : "ok\n", failures);
	return failures != 0;
}
