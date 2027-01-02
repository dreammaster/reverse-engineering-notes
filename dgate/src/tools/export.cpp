// Writes things from the game's files out for looking at or listening to. The output is game data: keep it in game_out/, which git ignores.
//     export <game folder> text OUT.txt                          every message as "block:index<TAB>text"
//     export <game folder> pic FILE ENTRY OUT.bmp [PALETTE_ENTRY]    a picture, with the palette of another entry if it has none
//     export <game folder> list FILE                             the pictures of a file
//     export <game folder> video NUMBER FRAME OUT.bmp            a frame of a .Q video of the SVGA version
//     export <game folder> videosums NUMBER                   a checksum of each of its frames (tests/compare_video.py)
//     export <game folder> sound NUMBER OUT.wav
//     export <game folder> tune NUMBER OUT.xmi
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "common/files.h"
#include "dgate/datafiles.h"
#include "legend/messages.h"
#include "legend/pic.h"

static bool write(const char *name, const Common::Bytes &d) {
	FILE *f = fopen(name, "wb");
	bool ok = f && fwrite(&d[0], 1, d.size(), f) == d.size();
	if (f)
		fclose(f);
	return ok;
}

static void put(Common::Bytes &d, uint32 v, int bytes) {
	for (int i = 0; i < bytes; i++)
		d.push_back((byte)(v >> (8 * i)));
}

static Common::Bytes bmp(const Legend::PicImage &im, const byte *palette) {
	uint32 pitch = (im.width + 3u) & ~3u;
	Common::Bytes d;
	put(d, 0x4D42, 2), put(d, 54 + 1024 + pitch * im.height, 4), put(d, 0, 4), put(d, 54 + 1024, 4);
	put(d, 40, 4), put(d, im.width, 4), put(d, im.height, 4), put(d, 1, 2), put(d, 8, 2), put(d, 0, 4), put(d, 0, 4), put(d, 0, 4), put(d, 0, 4), put(d, 256, 4), put(d, 0, 4);
	for (int i = 0; i < 256; i++)
		put(d, Legend::palette8(palette[i * 3 + 2]) | Legend::palette8(palette[i * 3 + 1]) << 8 | Legend::palette8(palette[i * 3]) << 16, 4);
	for (int y = im.height - 1; y >= 0; y--)
		for (uint32 x = 0; x < pitch; x++)
			d.push_back(x < im.width ? im.pixels[(size_t)y * im.width + x] : 0);
	return d;
}

static Common::Bytes wav(const Common::Bytes &samples) {
	Common::Bytes d;
	const uint32 rate = DGate::VocFile::kSampleRate;
	put(d, 0x46464952, 4), put(d, 36 + (uint32)samples.size(), 4), put(d, 0x45564157, 4), put(d, 0x20746D66, 4), put(d, 16, 4);
	put(d, 1, 2), put(d, 1, 2), put(d, rate, 4), put(d, rate, 4), put(d, 1, 2), put(d, 8, 2), put(d, 0x61746164, 4), put(d, (uint32)samples.size(), 4);
	d.insert(d.end(), samples.begin(), samples.end());
	return d;
}

static int fail(const char *what) {
	printf("%s\n", what);
	return 1;
}

int main(int argc, char **argv) {
	Common::GameFiles files;
	Common::Bytes d;
	if (argc < 4 || !files.setFolder(argv[1]))
		return fail("usage: see the top of tools/export.cpp");
	const char *what = argv[2];
	const int number = atoi(argv[3]);
	if (!strcmp(what, "text")) {
		Legend::MessageFile text;
		if (!files.load("DGATESTR.DAT", d) || !text.load(d))
			return fail("DGATESTR.DAT");
		d.clear();
		for (size_t b = 0; b < text.blockCount(); b++)
			for (size_t i = 0; i < text.stringCount(b); i++) {
				char id[32];
				snprintf(id, sizeof(id), "%u:%u\t", (unsigned)b, (unsigned)i);
				std::string s = id + text.string(b, i) + "\n";
				d.insert(d.end(), s.begin(), s.end());
			}
		return write(argv[3], d) ? 0 : fail("can't write");
	}
	if (!strcmp(what, "list") || (!strcmp(what, "pic") && argc >= 6)) {
		Legend::PicFile pf;
		Legend::PicImage im, other;
		if (!files.load(DGate::dataFileName(number, "PIC"), d) || !pf.load(d, false))
			return fail("no such picture file");
		if (*what == 'l') {
			for (size_t i = 0; i < pf.size(); i++)
				if (pf.entry(i).offset && pf.decode(i, im))
					printf("%u: %ux%u at %d,%d flags %02x frames %u%s\n", (unsigned)i, im.width, im.height, im.x, im.y, im.flags, im.frames, im.hasPalette ? " palette" : "");
			return 0;
		}
		size_t entry = (size_t)atoi(argv[4]), palette = argc > 6 ? (size_t)atoi(argv[6]) : entry;
		if (entry >= pf.size() || palette >= pf.size() || !pf.decode(entry, im) || !pf.decode(palette, other))
			return fail("no such picture");
		if (!other.hasPalette)
			printf("no palette: shades of grey\n");
		for (int i = 0; !other.hasPalette && i < 768; i++)
			other.palette[i] = (byte)(i / 3 / 4);
		return write(argv[5], bmp(im, other.palette)) ? 0 : fail("can't write");
	}
	if (!strcmp(what, "video") && argc >= 6) {
		DGate::Q3File video;
		Legend::PicImage im;
		if (!files.load(DGate::dataFileName(number, "Q"), d) || !video.load(d))
			return fail("no such video");
		im.width = (uint16)video.width();
		im.height = (uint16)video.height();
		im.pixels.resize((size_t)im.width * im.height);
		for (int i = 0; i <= atoi(argv[4]); i++)
			if (!video.decode((size_t)i, im.pixels))
				return fail("no such frame");
		return write(argv[5], bmp(im, video.palette())) ? 0 : fail("can't write");
	}
	if (!strcmp(what, "videosums")) {
		DGate::Q3File video;
		if (!files.load(DGate::dataFileName(number, "Q"), d) || !video.load(d))
			return fail("no such video");
		Common::Bytes picture((size_t)video.width() * video.height());
		for (size_t i = 0; i < video.frameCount(); i++) {
			if (!video.decode(i, picture))
				return fail("wrong frame");
			uint32 a = 1, b = 0;                       // Adler-32
			for (byte p : picture)
				b = (b + (a = (a + p) % 65521)) % 65521;
			printf("%08x\n", (unsigned)(b << 16 | a));
		}
		return 0;
	}
	if (!strcmp(what, "sound") && argc >= 5) {
		DGate::VocFile voc;
		return voc.open(files, "DGATE001.VOC") && voc.samples(number, d) && write(argv[4], wav(d)) ? 0 : fail("no such sound");
	}
	if (!strcmp(what, "tune") && argc >= 5) {
		DGate::MusFile mus;
		return files.load("DGATE001.MUS", d) && mus.load(d) && mus.xmidi(number, d) && write(argv[4], d) ? 0 : fail("no such tune");
	}
	return fail("usage: see the top of tools/export.cpp");
}
