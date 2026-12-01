/* gw_run: first harness for the generated Gateway code: loads the decoded executable into the image, optionally restores a savegame, calls a
 * generated function and prints the result and a few globals. Built with build_gen.sh (needs the generated sources).
 *
 *   gw_run <gatemain_decoded.exe> [-s save.sav] [-t] <function> [args...]
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gateway/host.h"
#include "gateway/image.h"
#include "gateway/rt.h"
#include "gateway/savegame.h"
#include "early/messages.h"
#include "segments.inc"
#include "symbols.inc"
#include "protos.inc"

static bool readAll(const char *path, Common::Bytes &out) {
	FILE *f = fopen(path, "rb");
	if (!f)
		return false;
	byte buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, f)) > 0)
		out.insert(out.end(), buf, buf + n);
	fclose(f);
	return true;
}

/** Writes a savegame's data into the image (entity records and SaveField blobs at the addresses of the tables, the extra word and the queue). */
static void restoreSave(const Gateway::SaveGame &sg) {
	const Gateway::SaveLayout &L = sg.layout();
	for (int i = 0; i < L.numEntities; i++) {
		const Gateway::EntitySave &e = L.entities[i];
		if (e.sectionCount && !sg.entities[i].empty())
			::memcpy(GW::at((uint32_t)e.segment * 16 + e.offset), &sg.entities[i][0], sg.entities[i].size());
	}
	for (int i = 0; i < L.numFields; i++) {
		const Gateway::SaveField &f = L.fields[i];
		::memcpy(GW::at((uint32_t)f.segment * 16 + f.offset), &sg.fields[i][0], sg.fields[i].size());
	}
}

int main(int argc, char **argv) {
	int a = 1;
	if (argc < 3) {
		fprintf(stderr, "usage: gw_run <decoded exe> [-s save] [-t] <function> [args]\n");
		return 2;
	}
	Common::Bytes exe;
	if (!readAll(argv[a++], exe) || !GW::loadImage(exe)) {
		fprintf(stderr, "cannot load the image\n");
		return 1;
	}
	GW::installHost();
	GW::g_traceFn = getenv("GW_TRACE_FN") != 0;
	if (getenv("GW_GAME"))
		GW::setGameFolder(getenv("GW_GAME"));
	if (getenv("GW_KEYS")) {
		Common::Bytes kb;
		if (readAll(getenv("GW_KEYS"), kb))
			GW::setKeyScript(std::string(kb.begin(), kb.end()));
	}
	Early::Messages messages;
	{
		Common::Bytes sd;
		const char *sp = getenv("GW_STRINGS");
		if (sp && readAll(sp, sd) && messages.load(sd, Early::Messages::kGateway))
			GW::setMessages(&messages);
	}
	for (;;) {
		if (!strcmp(argv[a], "-s") && a + 1 < argc) {
			Common::Bytes f;
			Gateway::SaveGame sg(Gateway::kGatewayLayout);
			if (!readAll(argv[a + 1], f) || !sg.parse(f)) {
				fprintf(stderr, "cannot read the savegame\n");
				return 1;
			}
			restoreSave(sg);
			a += 2;
		} else if (!strcmp(argv[a], "-t")) {
			GW::setHostTrace(true);
			a++;
		} else {
			break;
		}
	}
	printf("score %d turns %d clock %d\n", (int)(uint16_t)_score, (int)GW::mem16(0xCB7F, 0xFE), (int)GW::mem16(0xCB80, 0));
	const char *fn = argv[a++];
	intptr_t v[12] = {0};
	for (int i = 0; a < argc && i < 12; a++, i++)
		v[i] = (intptr_t)strtol(argv[a], 0, 0);
	intptr_t r = 0;
	if (!strcmp(fn, "chain")) {
		// debugging: the entity list starting at Logics_getUnkHandler(0x161, 0), followed through Logics_getVal1 (as GatewayEngine_initPersisted does)
		const char *args[9] = {"GATEMAIN", "0", "258", "9", "2", "816", "1", "7", "544"};
		uint32_t seg = 0x1081, strAt = 0x40;
		for (int i = 0; i < 9; i++) {
			::memcpy(GW::at(seg * 16 + strAt), args[i], strlen(args[i]) + 1);
			GW::mem16(seg, i * 4) = (uint16_t)strAt;
			GW::mem16(seg, i * 4 + 2) = (uint16_t)seg;
			strAt += (uint32_t)strlen(args[i]) + 1;
		}
		gatemain_start(9, 0, seg);
		intptr_t e = Logics_getUnkHandler(0x161, 0);
		printf("chain from %d:", (int)e);
		for (int i = 0; i < 40 && e; i++) {
			e = Logics_getVal1(e);
			printf(" %d", (int)e);
		}
		printf("\n");
		return 0;
	}
	if (!strcmp(fn, "start") || !strcmp(fn, "run")) {
		// argv of gatemain_start (gw.bat: GATEMAIN.EXE 0 258 9 2 816 1 7 544) built at 1081:0
		const char *args[9] = {"GATEMAIN", "0", "258", "9", "2", "816", "1", "7", "544"};
		uint32_t seg = 0x1081, strAt = 0x40;
		for (int i = 0; i < 9; i++) {
			::memcpy(GW::at(seg * 16 + strAt), args[i], strlen(args[i]) + 1);
			GW::mem16(seg, i * 4) = (uint16_t)strAt;
			GW::mem16(seg, i * 4 + 2) = (uint16_t)seg;
			strAt += (uint32_t)strlen(args[i]) + 1;
		}
		r = gatemain_start(9, 0, seg);
		if (!strcmp(fn, "run")) {
			for (;;) {
				try {
					r = gw_main();
					break;
				} catch (const GW::LongJmp &j) {
					GW::setNextSetjmp(j.code);
				}
			}
			GW::hostReport();
		}
	} else if (!strcmp(fn, "Score_add"))
		r = Score_add(v[0]);
	else if (!strcmp(fn, "Logic_call"))
		r = GW::hostCall("Logic_call", v, 2);
	else {
		fprintf(stderr, "function not in the table of gw_run\n");
		return 1;
	}
	printf("%s -> %d\nscore %d turns %d\n", fn, (int)r, (int)(uint16_t)_score, (int)GW::mem16(0xCB7F, 0xFE));
	printf("output: %s\n", GW::hostOutput().c_str());
	for (std::set<std::string>::const_iterator it = GW::hostMissing().begin(); it != GW::hostMissing().end(); ++it)
		printf("unimplemented host function: %s\n", it->c_str());
	return 0;
}
