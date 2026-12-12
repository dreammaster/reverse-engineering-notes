/* gw_extract: extracts the data of Gateway that the generated code needs from the decoded executable (GATEMAIN, flattened from the RTLink executable and its
 * overlays) into a folder of separate files, the form in which a ScummVM engine will carry them (devtools/create_legend/files/gateway -> legend.dat).
 *
 *   gw_extract <gatemain_decoded.exe> <segments.tsv> <output folder>
 *
 * The executable is loaded exactly as the port does (image.cpp: relocations and the fixes of the flattening problems), then every segment that is not code is
 * written to <name>.bin (name and paragraph from ida_scripts/segments.tsv) together with the few code segments that the generated code reads as data (string
 * constants and tables between the instructions), and a manifest:
 *
 *   segments.txt   one line per file: <name> <paragraph hex> <size hex> <class> <file>
 *
 * A segment file holds the bytes of the segment as they are in memory at the paragraph, so that the data of a function's constant `SEG(seg131)` + offset is
 * file seg131.bin + offset.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "gateway/image.h"
#include "gateway/rt.h"

namespace GW {
uint8_t g_mem[kImageSize];
uint32_t g_sp;
}

/** code segments that the generated functions use as data (SEG(name) in generated code, found by scanning functions.cpp; checked by the data-only run of gw_run) */
static const char *const kCodeUsedAsData[] = {"seg022", "seg024", "seg029", "seg030", "seg037", "seg040", "seg041", "seg045", "seg062", "seg092", "seg098", "seg127", "seg134", "seg149", "seg154", "seg242", 0};

struct Seg {
	std::string name;
	uint32_t paragraph, size;
	std::string cls;
};

int main(int argc, char **argv) {
	if (argc < 4) {
		fprintf(stderr, "usage: gw_extract <decoded exe> <segments.tsv> <output folder> [--all]\n");
		return 2;
	}
	const bool all = argc > 4 && !strcmp(argv[4], "--all");
	Common::Bytes exe;
	FILE *f = fopen(argv[1], "rb");
	if (!f) {
		fprintf(stderr, "cannot read %s\n", argv[1]);
		return 1;
	}
	byte buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, f)) > 0)
		exe.insert(exe.end(), buf, buf + n);
	fclose(f);
	if (!GW::loadImage(exe)) {
		fprintf(stderr, "cannot load the image\n");
		return 1;
	}
	if (getenv("GW_IMAGEOUT")) {          // the loaded image as one file (input of the assembly to C++ translator reversing/asm2cpp.py)
		FILE *o = fopen(getenv("GW_IMAGEOUT"), "wb");
		if (o) {
			fwrite(GW::g_mem, 1, 0xD6000, o);
			fclose(o);
		}
	}
	std::vector<Seg> segs;
	f = fopen(argv[2], "r");
	if (!f) {
		fprintf(stderr, "cannot read %s\n", argv[2]);
		return 1;
	}
	char line[256];
	while (fgets(line, sizeof line, f)) {
		char name[64], cls[64];
		unsigned para, size;
		if (sscanf(line, "%63s %x %x %63s", name, &para, &size, cls) == 4) {
			Seg s;
			s.name = name;
			s.paragraph = para;
			s.size = size;
			s.cls = cls;
			segs.push_back(s);
		}
	}
	fclose(f);
	std::set<std::string> asData;
	for (int i = 0; kCodeUsedAsData[i]; i++)
		asData.insert(kCodeUsedAsData[i]);
	std::string dir = argv[3];
	FILE *man = fopen((dir + "/segments.txt").c_str(), "w");
	if (!man) {
		fprintf(stderr, "cannot write into %s (create the folder first)\n", dir.c_str());
		return 1;
	}
	unsigned files = 0;
	unsigned long total = 0;
	for (size_t i = 0; i < segs.size(); i++) {
		const Seg &s = segs[i];
		if (!all && s.cls == "CODE" && !asData.count(s.name))
			continue;
		if (s.size == 0 || ((uint32_t)s.paragraph << 4) + s.size > GW::kImageSize)
			continue;
		std::string file = s.name + ".bin";
		FILE *out = fopen((dir + "/" + file).c_str(), "wb");
		if (!out) {
			fprintf(stderr, "cannot write %s\n", file.c_str());
			return 1;
		}
		fwrite(GW::g_mem + ((size_t)s.paragraph << 4), 1, s.size, out);
		fclose(out);
		fprintf(man, "%s %X %X %s %s\n", s.name.c_str(), s.paragraph, s.size, s.cls.c_str(), file.c_str());
		files++;
		total += s.size;
	}
	fclose(man);
	printf("%u segment files, %lu bytes\n", files, total);
	return 0;
}
