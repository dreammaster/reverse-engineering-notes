// The AdLib music (legend/adlibmusic, legend/opl2) of the logo, the flames and the credits: the tunes render to their length, sound, do not clip and fade to silence; the intro with
// the music on plays the logo to the music's own clock and captures the audio of the whole scene.
// Environment: XANTH_DATA (game files; skipped without), XANTH_WAVDIR (optional: the tunes and the intro are written there as 16-bit mono WAV files to listen to).
#include <math.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "common/files.h"
#include "legend/adlibmusic.h"
#include "legend/audiofiles.h"
#include "xanth/display.h"

static int g_failures = 0;

static void fail(const char *what, const char *detail = "") {
	printf("FAIL: %s %s\n", what, detail);
	g_failures++;
}

static void writeWav(const std::string &path, const std::vector<int16_t> &s) {
	FILE *f = fopen(path.c_str(), "wb");
	if (!f)
		return;
	unsigned bytes = (unsigned)s.size() * 2, rate = 44100;
	unsigned char h[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 16, 0, 'd', 'a', 't', 'a', 0, 0, 0, 0};
	unsigned riff = 36 + bytes, brate = rate * 2;
	memcpy(h + 4, &riff, 4);
	memcpy(h + 24, &rate, 4);
	memcpy(h + 28, &brate, 4);
	memcpy(h + 40, &bytes, 4);
	fwrite(h, 1, 44, f);
	if (!s.empty())
		fwrite(&s[0], 2, s.size(), f);
	fclose(f);
}

struct Stats {
	int peak;
	size_t clipped, loud;
	double rms;
};

static Stats measure(const std::vector<int16_t> &s) {
	Stats st = {0, 0, 0, 0};
	double sum = 0;
	for (size_t i = 0; i < s.size(); i++) {
		int a = s[i] < 0 ? -s[i] : s[i];
		if (a > st.peak)
			st.peak = a;
		st.clipped += a >= 32767;
		st.loud += a > 1000;
		sum += (double)s[i] * s[i];
	}
	st.rms = s.empty() ? 0 : sqrt(sum / s.size());
	return st;
}

/** Lets the time pass by itself, like test_flame. */
struct Clock : Xanth::InputSource {
	virtual Xanth::InputEvent wait() {
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Quit;
		return e;
	}
	virtual Xanth::InputEvent wait(unsigned) {
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Timeout;
		return e;
	}
};

int main() {
	const char *dir = getenv("XANTH_DATA");
	const char *wavDir = getenv("XANTH_WAVDIR");
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!dir || !gf.setFolder(dir) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("test_music: XANTH_DATA not set, skipped\n");
		return 0;
	}

	// the four tunes: entry (file << 8 | tune), expected length in seconds (from the tempo and the ticks of the file)
	static const struct {
		int entry;
		double seconds;
	} kTunes[] = {{0x20A, 19.54}, {0x302, 131.6}, {0x30B, 109.7}, {0x10A, 88.7}};
	for (size_t t = 0; t < sizeof(kTunes) / sizeof(kTunes[0]); t++) {
		char name[32];
		snprintf(name, sizeof(name), "XANTH_%02d.MUS", kTunes[t].entry >> 8);
		Common::Bytes d, smf;
		Legend::MusFile mus;
		if (!gf.load(name, d) || !mus.load(d)) {
			fail("cannot load", name);
			continue;
		}
		const Legend::MusFile::Record *r = mus.tune(kTunes[t].entry & 0xFF, 1);
		Legend::AdlibMusic music;
		if (!r || !mus.midi(*r, smf) || !music.load(smf)) {
			fail("cannot load the AdLib arrangement of", name);
			continue;
		}
		double len = music.lengthSeconds();
		if (len < kTunes[t].seconds - 1 || len > kTunes[t].seconds + 1)
			fail("unexpected length", name);
		music.start(false);
		std::vector<int16_t> pcm;
		int16_t buf[1000];
		unsigned guard = 0;
		while (music.playing() && guard++ < 44100 * 300 / 1000) {
			music.render(buf, 1000);
			pcm.insert(pcm.end(), buf, buf + 1000);
		}
		Stats st = measure(pcm);
		double secs = pcm.size() / 44100.0;
		printf("test_music: entry %03X: %.1f s (file %.1f s), peak %d, rms %.0f, clipped %u\n", kTunes[t].entry, secs, len, st.peak, st.rms, (unsigned)st.clipped);
		if (music.playing() || secs < len - 0.1 || secs > len + 3)
			fail("the tune does not end at its length", name);
		if (st.peak < 3000 || st.loud < 44100)
			fail("the tune is silent", name);
		if (st.clipped > pcm.size() / 200)
			fail("the tune clips", name);
		int tail = 0;
		for (size_t i = pcm.size() > 4410 ? pcm.size() - 4410 : 0; i < pcm.size(); i++)
			tail = tail < pcm[i] ? pcm[i] : tail;
		if (tail > 100)
			fail("the tune does not fade to silence", name);
		if (wavDir) {
			char file[32];
			snprintf(file, sizeof(file), "/tune_%03X.wav", kTunes[t].entry);
			writeWav(std::string(wavDir) + file, pcm);
		}
	}

	// the intro with the music: the audio of the scene is captured by the display (rendered over the game's own clock)
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("test_music: cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	unsigned withMusic = 0;
	std::vector<int16_t> pcm;
	{
		Xanth::Display display(gf);
		if (!display.init()) {
			printf("test_music: cannot load the interface pictures and fonts\n");
			return 1;
		}
		Xanth::Game game(display, messages, names);
		display.attach(&game);
		game.newGame();
		Clock clock;
		display.setInput(&clock);
		display.enableMusic(true);
		display.captureAudio(&pcm);
		game.showCutscene(0);
		withMusic = display.now();
	}
	Stats st = measure(pcm);
	printf("test_music: intro with music %u ms, %.1f s of audio, peak %d, rms %.0f\n", withMusic, pcm.size() / 44100.0, st.peak, st.rms);
	if (withMusic < 180000 || withMusic > 320000)
		fail("the intro with music is shorter or longer than expected");
	if (pcm.size() < (size_t)withMusic * 44 - 100 || pcm.size() > (size_t)withMusic * 44 + (size_t)withMusic / 5 + 100)
		fail("the captured audio does not cover the scene");
	if (st.peak < 3000)
		fail("the intro is silent");
	// the logo's tune is heard in the first twenty seconds, the flames' tune after it
	std::vector<int16_t> first(pcm.begin(), pcm.begin() + (pcm.size() < 44100 * 20 ? pcm.size() : 44100 * 20));
	std::vector<int16_t> later(pcm.begin() + (pcm.size() < 44100 * 40 ? pcm.size() : 44100 * 40), pcm.begin() + (pcm.size() < 44100 * 60 ? pcm.size() : 44100 * 60));
	if (measure(first).peak < 3000 || measure(later).peak < 3000)
		fail("the music is missing in the logo or in the flames");
	if (wavDir)
		writeWav(std::string(wavDir) + "/intro.wav", pcm);
	// the music of the rooms (set_room_music?): rooms of the table, the bedroom and a room that is not in it (the tune goes on)
	{
		Xanth::Display display(gf);
		display.init();
		Xanth::Game game(display, messages, names);
		display.attach(&game);
		game.newGame();
		display.enableMusic(true);
		std::vector<int16_t> room;
		display.captureAudio(&room);
		static const int kRooms[] = {0x22, 0x5A, 0x1F0, 0x13E};
		for (size_t i = 0; i < sizeof(kRooms) / sizeof(kRooms[0]); i++) {
			size_t before = room.size();
			display.roomMusic(kRooms[i]);
			display.advance(4000);
			std::vector<int16_t> part(room.begin() + before, room.end());
			char what[48];
			snprintf(what, sizeof(what), "room %X plays no music", kRooms[i]);
			if (measure(part).peak < 1000)
				fail(what);
		}
		size_t before = room.size();
		display.roomMusic(0x7777);                         // (not in the table: the tune of the last room goes on)
		display.advance(2000);
		if (measure(std::vector<int16_t>(room.begin() + before, room.end())).peak < 1000)
			fail("the tune stops in a room that has none");
	}
	// a sound effect (realsound_play) is mixed in: no music plays here, so any sound is the clip
	{
		Xanth::Display display(gf);
		display.init();
		Xanth::Game game(display, messages, names);
		display.attach(&game);
		game.newGame();
		display.enableMusic(true);
		std::vector<int16_t> fx;
		display.captureAudio(&fx);
		display.playSound("DOORBELL.RS");
		display.advance(1500);
		Stats st = measure(fx);
		printf("test_music: DOORBELL.RS peak %d rms %.0f\n", st.peak, st.rms);
		if (st.peak < 2000)
			fail("the sound effect is silent");
	}
	// the speech of the ending credits (track 0x52D starts 3 s into the scroll): with the Voice option on the audio differs from the music alone
	if (gf.exists("XANTH_01.VOC")) {
		double rms[2] = {0, 0};
		for (int voice = 0; voice < 2; voice++) {
			Xanth::Display display(gf);
			display.init();
			Xanth::Game game(display, messages, names);
			display.attach(&game);
			game.newGame();
			Clock clock;
			display.setInput(&clock);
			display.enableMusic(true);
			game.state.v.voice_on = voice;
			if (!display.hasVoice(0x52D)) {
				fail("the recording 0x52D is not there");
				break;
			}
			std::vector<int16_t> credits;
			display.captureAudio(&credits);
			intptr_t none[5] = {0, 0, 0, 0, 0};
			display.other("sub_31257", none, 5);
			size_t from = 44100 * 5, to = credits.size() < 44100 * 25 ? credits.size() : 44100 * 25;
			if (to > from)
				rms[voice] = measure(std::vector<int16_t>(credits.begin() + from, credits.begin() + to)).rms;
		}
		printf("test_music: ending credits rms without voice %.0f, with voice %.0f\n", rms[0], rms[1]);
		if (rms[1] < rms[0] * 1.3)
			fail("the speech of the ending credits is not heard");
	}
	printf("test_music: %s\n", g_failures ? "FAILED" : "ok");
	return g_failures ? 1 : 0;
}
