// Reads every data file of a version of the game and checks counts and invariants.
//     test_formats <game folder> svga|vga
#include <cstring>

#include "common/files.h"
#include "dgate/datafiles.h"
#include "legend/flic.h"
#include "legend/font.h"
#include "legend/messages.h"
#include "legend/pic.h"
#include "legend/rgn.h"
#include "legend/xmidi.h"
#include "tests/check.h"

using DGate::dataFileName;

static void testText(const Common::GameFiles &files) {
	Common::Bytes d;
	Legend::MessageFile text;
	CHECK(files.load("DGATESTR.DAT", d) && text.load(d), "DGATESTR.DAT");
	size_t strings = 0, chars = 0, odd = 0;
	for (size_t b = 0; b < text.blockCount(); b++) {
		strings += text.stringCount(b);
		for (size_t i = 0; i < text.stringCount(b); i++) {
			std::string s = text.string(b, i);
			chars += s.size();
			for (size_t k = 0; k < s.size(); k++)
				odd += (byte)s[k] < 32 && !strchr("\t\n\v\f\r\b", s[k]);
		}
	}
	printf("text: %u blocks, %u strings, %u characters, %u unusual control characters\n", (unsigned)text.blockCount(), (unsigned)strings, (unsigned)chars, (unsigned)odd);
	CHECK(text.blockCount() == 48 && strings == 5450, "48 blocks and 5,450 strings expected");

	DGate::ObjectDat names;
	CHECK(files.load("OBJECT.DAT", d) && names.load(d) && names.stringCount() == 487, "OBJECT.DAT: %u names", (unsigned)names.stringCount());
}

static void testPictures(const Common::GameFiles &files, bool svga) {
	size_t fonts = 0, rgns = 0, pics = 0, images = 0, palettes = 0;
	for (int n = 0; n < 1000; n++) {
		Common::Bytes d;
		std::string name = dataFileName(n, "FNT");
		if (files.exists(name)) {
			Legend::Font f;
			CHECK(files.load(name, d) && f.load(d) && f.height() > 0 && f.advance('M') > 0, "%s", name.c_str());
			fonts++;
		}
		name = dataFileName(n, "RGN");
		if (files.exists(name)) {
			Legend::RgnFile r;
			CHECK(files.load(name, d) && r.load(d), "%s", name.c_str());
			rgns++;
		}
		name = dataFileName(n, "PIC");
		if (files.exists(name)) {
			Legend::PicFile pf;
			CHECK(files.load(name, d) && pf.load(d, false), "%s", name.c_str());
			pics++;
			for (size_t i = 0; i < pf.size(); i++) {
				if (pf.entry(i).offset == 0)
					continue;
				Legend::PicImage im;
				CHECK(pf.decode(i, im) && im.pixels.size() == (size_t)im.width * im.height, "%s entry %u", name.c_str(), (unsigned)i);
				CHECK(im.width <= 640 && im.height <= 480,        // the VGA version has a few in SVGA size, too
				       "%s entry %u: %ux%u", name.c_str(), (unsigned)i, im.width, im.height);
				images++;
				palettes += im.hasPalette;
			}
		}
	}
	printf("%u fonts, %u region files, %u picture files with %u pictures, %u palettes\n", (unsigned)fonts, (unsigned)rgns, (unsigned)pics, (unsigned)images, (unsigned)palettes);
	CHECK(fonts == (svga ? 11u : 7u) && rgns == 21 && pics == 61 && images == 6256, "other numbers expected");
}

static void testSound(const Common::GameFiles &files, bool svga) {
	Common::Bytes d;
	DGate::MusFile mus;
	CHECK(files.load("DGATE001.MUS", d) && mus.load(d) && mus.trackCount() == 153, "DGATE001.MUS");
	for (size_t i = 0; i < mus.trackCount(); i++) {
		Legend::XmidiPlayer player;
		Common::Bytes x;
		CHECK(mus.track(i).validXmidi && mus.xmidi(i, x) && player.load(x), "tune %u", (unsigned)i);
	}
	DGate::VocFile voc;
	if (!svga) {
		CHECK(!voc.open(files, "DGATE001.VOC"), "the VGA version has no voices");
		return;
	}
	CHECK(voc.open(files, "DGATE001.VOC") && voc.count() == 2584, "DGATE001.VOC");
	// 409 MB: a part of every sound is enough. Unsigned samples swing around 80h, signed or 16 bit ones wouldn't
	size_t empty = 0, silent = 0, seconds = 0;
	for (size_t i = 0; i < voc.count(); i++) {
		if (!voc.size(i))
			empty++;
		seconds += voc.size(i) / DGate::VocFile::kSampleRate;
	}
	for (size_t i = 0; i < voc.count(); i += 37) {
		double sum = 0;
		size_t moving = 0;
		if (!voc.size(i))
			continue;
		CHECK(voc.samples(i, d) && d.size() == voc.size(i), "sound %u", (unsigned)i);
		for (size_t k = 0; k < d.size(); k++) {
			sum += d[k];
			moving += d[k] != 0x80;
		}
		silent += moving == 0;
		CHECK(sum / d.size() > 0x7A && sum / d.size() < 0x86, "sound %u: mean %.1f", (unsigned)i, sum / d.size());
	}
	printf("%u sounds, %u:%02u minutes, %u empty, %u silent ones in the sample\n", (unsigned)voc.count(), (unsigned)(seconds / 60), (unsigned)(seconds % 60), (unsigned)empty, (unsigned)silent);
}

static bool testFlic(const Common::Bytes &d, const std::string &name) {
	Legend::FlicPlayer p;
	if (!p.load(d))
		return false;
	int n = 0;
	while (p.nextFrame())
		n++;
	CHECK(n == p.frameCount() && p.width() == 320 && p.height() == 200, "%s: %d of %d frames, %dx%d", name.c_str(), n, p.frameCount(), p.width(), p.height());
	return true;
}

static void testVideos(const Common::GameFiles &files, bool svga) {
	Common::Bytes d;
	std::vector<std::string> names = files.list(".FLI");
	CHECK(names.size() == (svga ? 21u : 0u), "%u FLI files", (unsigned)names.size());
	for (size_t i = 0; i < names.size(); i++)
		CHECK(files.load(names[i], d) && testFlic(d, names[i]), "%s", names[i].c_str());

	names = files.list(".Q");
	CHECK(names.size() == (svga ? 19u : 14u), "%u Q files", (unsigned)names.size());
	size_t frames = 0;
	for (size_t i = 0; i < names.size(); i++) {
		CHECK(files.load(names[i], d), "%s", names[i].c_str());
		if (!svga) {
			CHECK(testFlic(d, names[i]), "%s is not a FLIC file", names[i].c_str());
			continue;
		}
		DGate::Q3File q;
		CHECK(q.load(d) && q.width() == 640 && q.height() == 288 && (int)q.frameCount() == q.headerFrameCount(), "%s", names[i].c_str());
		Common::Bytes picture((size_t)(q.width() * q.height()));
		size_t good = 0;
		while (good < q.frameCount() && q.decode(good, picture))
			good++;
		CHECK(good == q.frameCount(), "%s: frame %u isn't read to its end", names[i].c_str(), (unsigned)good);
		frames += q.frameCount();
	}
	if (svga) {
		printf("%u video frames\n", (unsigned)frames);
		CHECK(frames == 2404, "2,404 frames expected");
	}
}

int main(int argc, char **argv) {
	Common::GameFiles files;
	if (argc < 3 || !files.setFolder(argv[1]) || !files.exists("DGATESTR.DAT")) {
		printf("skipped: no game files\n");
		return kSkipped;
	}
	bool svga = !strcmp(argv[2], "svga");
	testText(files);
	testPictures(files, svga);
	testSound(files, svga);
	testVideos(files, svga);
	return checkResult("test_formats");
}
