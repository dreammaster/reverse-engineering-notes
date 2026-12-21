// The XMIDI sequencer on every tune of SHAN001.MUS (SHANNARA_DATA=<game folder>; skipped without it): each tune loads, plays notes on its channels, and a tune that has no
// loop of its own ends; a stopped tune sends no more messages. Also a hand-made tune checks the delays, the note length and the FOR/NEXT loop.
#include <cstdio>
#include <cstdlib>
#include <functional>

#include "common/files.h"
#include "legend/xmidi.h"
#include "shannara/datafiles.h"

static int g_failures = 0, g_checks = 0;
#define CHECK(cond, ...)                                  \
	do {                                                  \
		g_checks++;                                       \
		if (!(cond)) {                                    \
			g_failures++;                                 \
			printf("FAIL %s:%d: ", __FILE__, __LINE__);   \
			printf(__VA_ARGS__);                          \
			printf("\n");                                 \
		}                                                 \
	} while (0)

static void be32(Common::Bytes &b, uint32 v) {
	for (int i = 3; i >= 0; i--)
		b.push_back((byte)(v >> (8 * i)));
}

// FORM XDIR + CAT XMID { FORM XMID { EVNT events } }
static Common::Bytes makeXmidi(const Common::Bytes &ev) {
	Common::Bytes b;
	const char *dir = "FORM\0\0\0\x0e" "XDIRINFO\0\0\0\2\1\0";
	b.insert(b.end(), dir, dir + 22);
	Common::Bytes evnt = ev;
	if (evnt.size() & 1)
		evnt.push_back(0);
	uint32 formLen = 4 + 8 + (uint32)evnt.size();
	b.insert(b.end(), "CAT ", "CAT " + 4);
	be32(b, 4 + 8 + formLen);
	b.insert(b.end(), "XMID", "XMID" + 4);
	b.insert(b.end(), "FORM", "FORM" + 4);
	be32(b, formLen);
	b.insert(b.end(), "XMID", "XMID" + 4);
	b.insert(b.end(), "EVNT", "EVNT" + 4);
	be32(b, (uint32)ev.size());
	b.insert(b.end(), evnt.begin(), evnt.end());
	return b;
}

struct Sink {
	std::vector<uint32> msgs;
	void operator()(uint32 m) { msgs.push_back(m); }
};

int main() {
	{   // delay 10 intervals, note on (note 60, velocity 100, length 20), loop twice over a program change, end
		static const byte ev[] = {0xC0, 5, 10, 0x90, 60, 100, 20, 0, 0xB0, 116, 2, 0xC1, 7, 1, 0xB0, 117, 127, 0xFF, 0x2F, 0};
		Legend::XmidiPlayer p;
		Sink s;
		p.setSink(std::ref(s));
		CHECK(p.load(makeXmidi(Common::Bytes(ev, ev + sizeof ev))), "load");
		p.start();
		p.advance(0.0);
		CHECK(s.msgs.size() == 1 && s.msgs[0] == (0xC0u | 5 << 8), "program change first");
		p.advance(0.05);                      // 6 intervals: the note waits for 10
		CHECK(s.msgs.size() == 1, "no note yet");
		p.advance(0.05);                      // 12 intervals
		CHECK(s.msgs.size() >= 2 && s.msgs[1] == (0x90u | 60 << 8 | 100 << 16), "note on");
		p.advance(0.2);                       // 36 intervals: the 20 interval note is over at 30
		bool off = false;
		for (size_t i = 0; i < s.msgs.size(); i++)
			off |= s.msgs[i] == (0x80u | 60 << 8);
		CHECK(off, "note off after its length");
		int pc1 = 0;
		for (size_t i = 0; i < s.msgs.size(); i++)
			pc1 += s.msgs[i] == (0xC1u | 7 << 8);
		CHECK(pc1 == 2, "the loop ran twice (%d)", pc1);
		p.advance(0.5);
		CHECK(!p.playing(), "the tune ended");
	}
	const char *dir = getenv("SHANNARA_DATA");
	if (!dir) {
		printf("test_music: SHANNARA_DATA not set, tunes skipped\n");
	} else {
		Common::GameFiles files;
		Common::Bytes d;
		Shannara::MusFile mus;
		CHECK(files.setFolder(dir) && files.load("SHAN001.MUS", d) && mus.load(d), "SHAN001.MUS");
		int ended = 0, looping = 0, silent = 0;
		for (size_t t = 0; t < mus.trackCount(); t++) {
			Common::Bytes x;
			Legend::XmidiPlayer p;
			Sink s;
			p.setSink(std::ref(s));
			CHECK(mus.xmidi(t, x) && p.load(x), "tune %u loads", (unsigned)t);
			p.start();
			size_t notes = 0;
			for (int i = 0; i < 6000 && p.playing(); i++)       // up to 10 minutes in 0.1 s steps
				p.advance(0.1);
			for (size_t i = 0; i < s.msgs.size(); i++)
				notes += (s.msgs[i] & 0xF0) == 0x90;
			if (!notes)
				silent++;           // a short cue without notes (tune 4)
			if (p.playing()) {
				looping++;
				size_t before = s.msgs.size();
				p.stop();
				CHECK(s.msgs.size() > before, "stopping silences tune %u", (unsigned)t);
				before = s.msgs.size();
				p.advance(1);
				CHECK(s.msgs.size() == before, "a stopped tune is quiet");
			} else
				ended++;
		}
		CHECK(silent <= 1, "%d tunes without notes", silent);
		printf("test_music: %d tunes end, %d loop, %d without notes\n", ended, looping, silent);
	}
	printf("test_music: %d checks, %d failures\n", g_checks, g_failures);
	return g_failures ? 1 : 0;
}
