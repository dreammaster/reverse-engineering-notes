// Reads the Shannara data files with the C++11 readers and checks the invariants established in the reverse engineering (the same numbers as port/tests/verify.py).
// SHANNARA_DATA=<game folder> (SHANSTR.DAT, OBJECT.DAT, *.FNT, *.RGN, *.MUS), SHANNARA_PICS=<folder with the unpacked SHANnnn.PIC files>; without them the test is skipped.
#include <cstdio>
#include <cstdlib>

#include "common/files.h"
#include "legend/font.h"
#include "legend/messages.h"
#include "legend/pic.h"
#include "legend/rgn.h"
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

static std::string numbered(int n, const char *ext) {
	char b[64];
	snprintf(b, sizeof(b), "SHAN%03d.%s", n, ext);
	return b;
}

int main() {
	const char *dir = getenv("SHANNARA_DATA");
	if (!dir) {
		printf("test_formats: SHANNARA_DATA not set, skipped\n");
		return 0;
	}
	Common::GameFiles files, picFiles;
	if (!files.setFolder(dir)) {
		printf("test_formats: cannot read %s\n", dir);
		return 1;
	}

	// text: wide block sizes like Xanth
	Common::Bytes sd;
	Legend::MessageFile mf;
	CHECK(files.load("SHANSTR.DAT", sd) && mf.load(sd, true), "SHANSTR.DAT");
	size_t strings = 0;
	for (size_t b = 0; b < mf.blockCount(); b++)
		strings += mf.stringCount(b);
	printf("text blocks: %u, strings: %u\n", (unsigned)mf.blockCount(), (unsigned)strings);
	CHECK(strings == 7719, "expected 7,719 strings");

	// object names
	Common::Bytes od;
	Shannara::ObjectDat obj;
	CHECK(files.load("OBJECT.DAT", od) && obj.load(od), "OBJECT.DAT");
	CHECK(obj.poolSize() == 6758 && obj.stringCount() == 761, "OBJECT.DAT pool %u strings %u", (unsigned)obj.poolSize(), (unsigned)obj.stringCount());

	// fonts and regions
	size_t fonts = 0, rgns = 0;
	for (int n = 0; n < 200; n++) {
		Common::Bytes d;
		std::string name = numbered(n, "FNT");
		if (files.exists(name)) {
			Legend::Font f;
			CHECK(files.load(name, d) && f.load(d), "%s", name.c_str());
			fonts++;
		}
		name = numbered(n, "RGN");
		if (files.exists(name)) {
			Legend::RgnFile r;
			CHECK(files.load(name, d) && r.load(d), "%s", name.c_str());
			rgns++;
		}
	}
	printf("fonts: %u, region files: %u\n", (unsigned)fonts, (unsigned)rgns);
	CHECK(fonts == 13 && rgns == 12, "expected 13 fonts and 12 region files");

	// music
	Common::Bytes md;
	Shannara::MusFile mus;
	CHECK(files.load("SHAN001.MUS", md) && mus.load(md), "SHAN001.MUS");
	size_t valid = 0;
	for (size_t i = 0; i < mus.trackCount(); i++)
		valid += mus.track(i).validXmidi;
	printf("tracks: %u (%u valid XMIDI)\n", (unsigned)mus.trackCount(), (unsigned)valid);
	CHECK(mus.trackCount() == 78 && valid == 78, "expected 78 XMIDI tracks");

	// pictures (raw pixels): every entry decodes to width * height
	const char *pics = getenv("SHANNARA_PICS");
	if (pics && picFiles.setFolder(pics)) {
		size_t files29 = 0, images = 0;
		for (int n = 0; n < 200; n++) {
			std::string name = numbered(n, "PIC");
			Common::Bytes d;
			if (!picFiles.exists(name))
				continue;
			Legend::PicFile pf;
			CHECK(picFiles.load(name, d) && pf.load(d, false), "directory of %s", name.c_str());
			files29++;
			for (size_t i = 0; i < pf.size(); i++) {
				if (pf.entry(i).offset == 0)
					continue;
				Legend::PicImage im;
				CHECK(pf.decode(i, im) && im.pixels.size() == (size_t)im.width * im.height, "%s entry %u", name.c_str(), (unsigned)i);
				images++;
			}
		}
		printf("picture files: %u, pictures: %u\n", (unsigned)files29, (unsigned)images);
		CHECK(files29 == 29, "expected 29 PIC files");
	} else {
		printf("SHANNARA_PICS not set: pictures skipped\n");
	}

	printf("test_formats: %d checks, %d failures\n", g_checks, g_failures);
	return g_failures ? 1 : 0;
}
