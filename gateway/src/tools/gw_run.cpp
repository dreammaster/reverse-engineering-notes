/* gw_run: first harness for the generated Gateway code: loads the decoded executable into the image, optionally restores a savegame, calls a
 * generated function and prints the result and a few globals. Built with build_gen.sh (needs the generated sources).
 *
 *   gw_run <gatemain_decoded.exe> [-s save.sav] [-t] <function> [args...]
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "gateway/sound.h"
#include "gateway/cpu86.h"
#include "gateway/host.h"
#include "gateway/image.h"
#include "gateway/rt.h"
#include "gateway/savegame.h"
#include "early/messages.h"
#include "segments.inc"
#include "symbols.inc"
#include "protos.inc"

#ifdef GW_GAME2
#define GW_START_FN sub_601C8          // the counterpart of gatemain_start (called first by main through a thunk)
#else
#define GW_START_FN gatemain_start
#endif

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

#include "gw_intro.inc"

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
	const std::string source = argv[a++];
	bool fromFolder = false;
	if (FILE *manifest = fopen((source + "/segments.txt").c_str(), "r")) {          // a folder written by gw_extract: the data of the game, no executable needed
		fclose(manifest);
		fromFolder = true;
	}
	if (fromFolder ? !GW::loadImageFromFolder(source.c_str()) : (!readAll(source.c_str(), exe) || !GW::loadImage(exe))) {
		fprintf(stderr, "cannot load the image\n");
		return 1;
	}
	if (!strcmp(argv[a], "play") && !getenv("GW_NOSOUND"))
		GW::setSoundEnabled(true);          // (the player hears the music)
	if (const char *dof = getenv("GW_DATAONLY")) {          // test: GW_DATAONLY=<gw_extract folder>,<segments.tsv>: every code segment that is not in the folder and holds no interpreted routine is zeroed
		std::string spec(dof), folder = spec.substr(0, spec.find(',')), tsv = spec.find(',') == std::string::npos ? "" : spec.substr(spec.find(',') + 1);
		std::set<std::string> kept;
		if (FILE *m = fopen((folder + "/segments.txt").c_str(), "r")) {
			char line[256], nm[64];
			while (fgets(line, sizeof line, m))
				if (sscanf(line, "%63s", nm) == 1)
					kept.insert(nm);
			fclose(m);
		}
		unsigned zeroed = 0;
		if (FILE *t = fopen(tsv.c_str(), "r")) {
			char line[256], nm[64], cls[64];
			unsigned para, size;
			while (fgets(line, sizeof line, t)) {
				if (sscanf(line, "%63s %x %x %63s", nm, &para, &size, cls) != 4 || strcmp(cls, "CODE") || kept.count(nm))
					continue;
				bool emu = false;
				for (const GW::EmuFn *e = GW::emuTable(); e->name; e++)
					if (e->ea >= (uint32_t)para * 16 && e->ea < (uint32_t)para * 16 + size)
						emu = true;
				for (uint32_t ea = (uint32_t)para * 16; ea < (uint32_t)para * 16 + size; ea += 16)
					if (GW::emuForcedAt(ea))
						emu = true;
				if (getenv("GW_DATAONLY_ALL"))          // (every routine is C++ now: the translated and interpreted code is not needed either)
					emu = false;
				if (!emu) {
					static unsigned idx = 0;          // (debugging: GW_DATAONLY_RANGE=lo,hi wipes only the segments lo .. hi-1 of the candidates)
					const char *rg = getenv("GW_DATAONLY_RANGE");
					unsigned lo = 0, hi = 100000;
					if (rg)
						sscanf(rg, "%u,%u", &lo, &hi);
					if (getenv("GW_DATAONLY_LIST"))
						fprintf(stderr, "[dataonly] %u %s %X %X%c", idx, nm, para, size, 10);
					if (idx >= lo && idx < hi) {
						::memset(GW::g_mem + (size_t)para * 16, 0xCC, size);
						zeroed++;
					}
					idx++;
				}
			}
			fclose(t);
		}
		fprintf(stderr, "[dataonly] %u code segments wiped%c", zeroed, 10);
	}
	if (const char *dm = getenv("GW_DUMPMEM")) {          // debugging: GW_DUMPMEM=<linear start hex>,<length hex>: hex dump of the loaded image
		unsigned long st = strtoul(dm, 0, 16), n = 0x100;
		if (const char *c = strchr(dm, ','))
			n = strtoul(c + 1, 0, 16);
		for (unsigned long i = 0; i < n; i++) {
			if (i % 16 == 0)
				fprintf(stderr, "%c%05lX:", 10, st + i);
			fprintf(stderr, " %02X", GW::g_mem[st + i]);
		}
		fprintf(stderr, "%c", 10);
		return 0;
	}
	if (getenv("GW_LISTMISSING")) {
		GW::listMissingRewrites();
		return 0;
	}
	GW::startWatchdog();
	GW::installHost();
	GW::soundStart();
	const bool play = !strcmp(argv[a], "play");          // interactive: a window with the screen, the keyboard and the mouse of the player (Windows)
	std::string folder;
	if (play) {
		if (!getenv("GW_MAXCALLS"))
			_putenv_s("GW_MAXCALLS", "0");          // (the call limit guards the test runs; a player waiting for a key makes millions of calls)
		folder = argv[1];
		size_t cut = folder.find_last_of("/\\");
		folder = cut == std::string::npos ? "." : folder.substr(0, cut);
		if (fromFolder && !getenv("GW_GAME")) {
			fprintf(stderr, "with a folder of extracted data GW_GAME must name the folder of the game files\n");
			return 1;
		}
		if (!getenv("GW_GAME"))
			_putenv_s("GW_GAME", folder.c_str());
		if (!getenv("GW_STRINGS"))
			_putenv_s("GW_STRINGS", (folder + "/GATESTR.DAT").c_str());
#ifdef _WIN32
		GW::setHostUI(GW::createWin32UI("Gateway"));
#else
		fprintf(stderr, "play needs the Windows front end\n");
		return 1;
#endif
	}
	GW::g_traceFn = getenv("GW_TRACE_FN") != 0 || getenv("GW_RANDSKIP") != 0 || getenv("GW_PATIENT") != 0;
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
#ifndef GW_GAME2
	// the introduction of GATE.EXE, native, before the game: on in the interactive mode (GW_NOINTRO=1 leaves it out), for `run` with GW_INTRO=1; the game then starts
	// from a freshly loaded image (what DOS does when GATE.EXE starts GATEMAIN.EXE)
	if ((!strcmp(argv[a], "play") && !getenv("GW_NOINTRO")) || (!strcmp(argv[a], "run") && getenv("GW_INTRO"))) {
		const char *gameFolder = getenv("GW_GAME");
		if (Intro::run(gameFolder ? gameFolder : ".")) {
			if (fromFolder ? !GW::loadImageFromFolder(source.c_str()) : !GW::loadImage(exe)) {
				fprintf(stderr, "cannot load the image again\n");
				return 1;
			}
			GW::resetHeap();
		}
	}
#endif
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
#ifndef GW_GAME2          // (debugging modes that know Gateway's addresses)
	if (!strcmp(fn, "parse")) {
		// debugging: run startup, put a command in the input buffer (seg126:0x2E0) and call Parser_parseWord on it a few times
		const char *args[9] = {"GATEMAIN", "0", "258", "9", "2", "816", "1", "7", "544"};
		if (getenv("GW_VIDEOARG"))      // debugging: the video word (gw.bat: 258 = VGA 640x480; 257 = EGA)
			args[2] = getenv("GW_VIDEOARG");
		uint32_t seg = 0x1081, strAt = 0x40;
		for (int i = 0; i < 9; i++) {
			::memcpy(GW::at(seg * 16 + strAt), args[i], strlen(args[i]) + 1);
			GW::mem16(seg, i * 4) = (uint16_t)strAt;
			GW::mem16(seg, i * 4 + 2) = (uint16_t)seg;
			strAt += (uint32_t)strlen(args[i]) + 1;
		}
		gatemain_start(9, 0, seg);
		{
			uint16_t vseg = (uint16_t)(GW::at(0xD125A)[0] | (GW::at(0xD125A)[1] << 8));   // seg_D125A: paragraph of the vocabulary list
			uint16_t count = (uint16_t)(GW::at(0xCBB20)[0] | (GW::at(0xCBB20)[1] << 8));
			printf("vocabulary segment %04x, count %d\n", vseg, (int)count);
			for (int i = 0; i < 4; i++) {
				uint32_t r = ((uint32_t)vseg << 4) + 0xA * (uint32_t)i + 0x55C;
				uint16_t lo = (uint16_t)(GW::at(r)[0] | (GW::at(r)[1] << 8)), hi = (uint16_t)(GW::at(r)[2] | (GW::at(r)[3] << 8));
				printf("word %d at %04x:%04x = '%s'\n", i, hi, lo, (const char *)GW::at(((uint32_t)hi << 4) + lo));
			}
		}
		{
			::memcpy(GW::at(0x5B610), "look", 5);
			printf("direct: vocab_indexOf(look) -> %d, (zebra) -> ", (int)vocab_indexOf(0xDBD0, 0x4DA4));
			::memcpy(GW::at(0x5B610), "zebra", 6);
			printf("%d\n", (int)vocab_indexOf(0xDBD0, 0x4DA4));
		}
		{
			uint16_t vseg = (uint16_t)(GW::at(0xD125A)[0] | (GW::at(0xD125A)[1] << 8));
			::memcpy(GW::at(0x5B610), "look", 5);
			for (int i : {100, 1000, 1300, 1500, 2000, 2600}) {
				uint32_t r = ((uint32_t)vseg << 4) + 0xA * (uint32_t)i + 0x55C;
				uint16_t lo = (uint16_t)(GW::at(r)[0] | (GW::at(r)[1] << 8)), hi = (uint16_t)(GW::at(r)[2] | (GW::at(r)[3] << 8));
				intptr_t a4[4] = {0xDBD0, 0x4DA4, lo, hi};
				printf("word %d = '%s' strcmp(look, it) = %d\n", i, (const char *)GW::at(((uint32_t)hi << 4) + lo), (int)GW::hostCall("_strcmp", a4, 4));
			}
		}
		{
			uint16_t vseg = (uint16_t)(GW::at(0xD125A)[0] | (GW::at(0xD125A)[1] << 8));
			int unsorted = 0;
			std::string prev;
			for (int i = 0; i < 2644; i++) {
				uint32_t r = ((uint32_t)vseg << 4) + 0xA * (uint32_t)i + 0x55C;
				uint16_t lo = (uint16_t)(GW::at(r)[0] | (GW::at(r)[1] << 8)), hi = (uint16_t)(GW::at(r)[2] | (GW::at(r)[3] << 8));
				std::string w((const char *)GW::at(((uint32_t)hi << 4) + lo));
				if (i && w < prev && unsorted++ < 5)
					printf("entry %d '%s' < previous '%s'\n", i, w.c_str(), prev.c_str());
				if (i == 1295 || i == 1537)
					printf("flags of entry %d: %d (record bytes %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x)\n", i, (int)GW::at(r)[4], GW::at(r)[0], GW::at(r)[1], GW::at(r)[2], GW::at(r)[3], GW::at(r)[4], GW::at(r)[5], GW::at(r)[6], GW::at(r)[7], GW::at(r)[8], GW::at(r)[9]);
				if (i >= 1290 && i <= 1297)
					printf("entry %d = '%s'\n", i, w.c_str());
				prev = w;
			}
			printf("unsorted pairs: %d\n", unsorted);
		}
		{
			using namespace GW;
			::memcpy(GW::at(0x5B610), "look", 5);
			Frame frame(10); const uint32_t bp = frame.bp;
			Loc<uint16_t> var_2(bp + (-2));
			Loc<uint16_t> var_4(bp + (-4));
			Loc<uint16_t> var_6(bp + (-6));
			Loc<uint16_t> var_8(bp + (-8));
			var_4 = 0;
			var_2 = mem16(seg_D125C, word_CBB20);
			printf("test: var_2 = %d\n", (int)(uint16_t)var_2);
			var_8 = 0xFFFF;
			int steps = 0;
			while ((int16)(var_2 - var_4) >= 8 && steps++ < 20) {
				var_6 = ((var_4 + var_2) - (sext(var_4 + var_2))) >> 1;
				intptr_t a4[4] = {0xDBD0, 0x4DA4, mem16(seg_D125A, (0xA * var_6) + 0x55C), mem16(seg_D125A, (0xA * var_6) + 0x55E)};
				var_8 = GW::hostCall("_strcmp", a4, 4);
				printf("test step: lo=%d hi=%d mid=%d cmp=%d\n", (int)(uint16_t)var_4, (int)(uint16_t)var_2, (int)(uint16_t)var_6, (int)(int16)(uint16_t)var_8);
				if ((int16)var_8 < 0) {
					var_2 = var_6;
					continue;
				}
				if ((int16)var_8 > 0) {
					var_4 = var_6;
					continue;
				}
				break;
			}
		}
		const char *line = a < argc ? argv[a] : "look";
		::memcpy(GW::at(0x4DA40 + 0x2E0), line, strlen(line) + 1);
		GW::mem8(0x4DA4, 0x2E0 + 0x100) = 0;
		for (int i = 0; i < 6; i++) {
			intptr_t r = Parser_parseWord(0x2E0, 0x4DA4);
			printf("token buffer: '%s'  vocab_indexOf -> %d\n", (const char *)GW::at(0x5B610), (int)vocab_indexOf(0xDBD0, 0x4DA4));
			printf("parseWord -> %d (0x%x), position %d, word index %d\n", (int)(int16_t)r, (unsigned)(r & 0xFFFF), (int)GW::mem8(0x4DA4, 0x3E0), (int)GW::mem16(0x1000 + 0, 0));
			printf("seg_D1AC8=%04x seg_D1ACA=%04x seg_D1ACC=%04x word_546E4=%04x word_CBB20=%04x seg_D125A=%04x\n", (unsigned)GW::mem16(0xC7F2, 0x9BA8), (unsigned)GW::mem16(0xC7F2, 0x9BAA), (unsigned)GW::mem16(0xC7F2, 0x9BAC), (unsigned)(GW::at(0x546E4)[0] | (GW::at(0x546E4)[1] << 8)), (unsigned)(GW::at(0xCBB20)[0] | (GW::at(0xCBB20)[1] << 8)), (unsigned)GW::mem16(0xC7F2, 0x933A));
			if (getenv("GW_DUMP")) {
				uint32_t at = (uint32_t)strtoul(getenv("GW_DUMP"), 0, 16);
				for (int k = 0; k < 64; k++)
					printf("%02x%s", (unsigned)GW::at(at)[k], (k & 15) == 15 ? "\n" : " ");
			}
		}
		return 0;
	}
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
#endif
	if (!strcmp(fn, "start") || !strcmp(fn, "run") || !strcmp(fn, "play")) {
		// argv of gatemain_start (gw.bat: GATEMAIN.EXE 0 258 9 2 816 1 7 544) built at 1081:0
#ifdef GW_GAME2          // HOME.EXE sets the video mode (12h for MODE=VGA) and starts HOMEMAIN.EXE with these arguments, the last two the folders of the game data and saves
		const char *args[11] = {"HOMEMAIN", "0", "258", "9", "2", "816", "-1", "5", "544", "C:\\", "C:\\"};
		const int argc = 11;
		GW::g_cpu.ax = 0x0012;
		GW::hwInterrupt(GW::g_cpu, 0x10);
		for (int i = 0; i < 16; i++) {          // it also makes colour n use DAC entry n (the BIOS default of mode 12h does not)
			GW::g_cpu.ax = 0x1000;
			GW::g_cpu.bx = (uint16_t)((i << 8) | i);
			GW::hwInterrupt(GW::g_cpu, 0x10);
		}
#else
		const char *args[9] = {"GATEMAIN", "0", "258", "9", "2", "816", "1", "7", "544"};
		const int argc = 9;
#endif
		uint32_t seg = 0x1081, strAt = 0x40;
		for (int i = 0; i < argc; i++) {
			::memcpy(GW::at(seg * 16 + strAt), args[i], strlen(args[i]) + 1);
			GW::mem16(seg, i * 4) = (uint16_t)strAt;
			GW::mem16(seg, i * 4 + 2) = (uint16_t)seg;
			strAt += (uint32_t)strlen(args[i]) + 1;
		}
		r = GW_START_FN(argc, 0, seg);
#ifndef GW_GAME2
		if (getenv("GW_LOG")) {      // the game's own transcript (what its SCRIPT command writes): LogFile_open(window 1 = the text window, file name)
			::memcpy(GW::at(0x10A00), getenv("GW_LOG"), strlen(getenv("GW_LOG")) + 1);
			sub_285FE(1, 0, 0x10A0);      // window 1 is what the game's own text window (word_CBCF6) turns out to be once main has set it up (not yet at this point)
		}
#endif
		if (!strcmp(fn, "run") || !strcmp(fn, "play")) {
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
