/* Host implementation of the non-generated functions (see host.h). Compiled together with the generated code: it includes its symbol tables. */
#include "gateway/host.h"

#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <map>

#include "gateway/args.h"
#include "gateway/cpu86.h"
#include "gateway/rt.h"
#include "gateway/sound.h"
#include "segments.inc"
#include "symbols.inc"
#include "protos.inc"

namespace GW {

uint8_t g_mem[kImageSize];
static const uint32_t kHeapStart = 0xD8000, kHeapEnd = 0x10FFE0;
static uint32_t g_heapNext = kHeapStart;
uint32_t g_sp = 0x8000;
uint32_t g_bridgeArgs = 0;

static std::map<std::string, HostFn> &registry() {
	static std::map<std::string, HostFn> r;
	return r;
}
static std::set<std::string> &missing() {
	static std::set<std::string> m;
	return m;
}
static bool g_trace = false;

void registerHost(const char *name, HostFn fn) {
	registry()[name] = fn;
}
const std::set<std::string> &hostMissing() {
	return missing();
}
static std::string g_out;
static int g_noOut = 0;           // > 0 while the original's save/restore dialog (a window of its own, not the story) runs
void hostReport() {
	if (const char *de = getenv("GW_DUMPEND")) {          // debugging: GW_DUMPEND=<hex linear address>,<hex length>: hex dump of the image when the run ends
		unsigned long st = strtoul(de, 0, 16), n = 0x40;
		if (const char *c = strchr(de, ','))
			n = strtoul(c + 1, 0, 16);
		for (unsigned long i = 0; i < n; i++) {
			if (i % 16 == 0)
				fprintf(stderr, "%c%05lX:", 10, st + i);
			fprintf(stderr, " %02X", g_mem[st + i]);
		}
		fprintf(stderr, "%c", 10);
	}
	flushOpenFiles();
	soundStop();
	if (getenv("GW_HWDBG"))
		fprintf(stderr, "[hw] heap next %05X%c", (unsigned)g_heapNext, 10);
	if (getenv("GW_HWDBG"))
		fprintf(stderr, "[hw] word_4DAA4 %04X word_4DAA6 %04X%c", g_mem[0x4DAA4] | (g_mem[0x4DAA5] << 8), g_mem[0x4DAA6] | (g_mem[0x4DAA7] << 8), 10);
	if (getenv("GW_HWDBG")) {
		uint32_t fp = 0xD2122 + 0x1A;
		fprintf(stderr, "[hw] font ptr %02X%02X:%02X%02X record at %05X:", g_mem[0xD2121], g_mem[0xD2120], g_mem[0xD211F], g_mem[0xD211E], fp);
		for (int i = 0; i < 32; i++)
			fprintf(stderr, " %02X", g_mem[fp + i]);
		fprintf(stderr, "%c", 10);
	}
	if (getenv("GW_STRDBG")) {          // the status line buffers (data segment 0x852A / 0x8552)
		uint32_t at = 0xC7F20 + 0x852A;
		fprintf(stderr, "[str] 852A '");
		for (int i = 0; i < 40 && g_mem[at + i]; i++)
			fputc(g_mem[at + i] >= 32 && g_mem[at + i] < 127 ? g_mem[at + i] : '.', stderr);
		at = 0xC7F20 + 0x8552;
		fprintf(stderr, "' 8552 '");
		for (int i = 0; i < 40 && g_mem[at + i]; i++)
			fputc(g_mem[at + i] >= 32 && g_mem[at + i] < 127 ? g_mem[at + i] : '.', stderr);
		fprintf(stderr, "'%c", 10);
	}
	if (const char *shot = getenv("GW_SHOT"))          // GW_SHOT=<file.ppm>: the video memory at the end of the run
		hwSavePPM(shot);
	if (getenv("GW_ECHO") && getenv("GW_LOG") && getenv("GW_GAME")) {      // GW_ECHO=1: the transcript the game wrote (GW_LOG) also goes to the console
		std::string path = std::string(getenv("GW_GAME")) + "/" + getenv("GW_LOG");
		if (FILE *f = fopen(path.c_str(), "rb")) {
			char buf[4096];
			size_t n;
			while ((n = fread(buf, 1, sizeof buf, f)) > 0)
				fwrite(buf, 1, n, stdout);
			fclose(f);
		}
	}
	fputs(g_out.c_str(), stdout);
	fflush(stdout);
	for (std::set<std::string>::const_iterator it = missing().begin(); it != missing().end(); ++it)
		fprintf(stderr, "[host] never implemented: %s\n", it->c_str());
}
void setHostTrace(bool on) {
	g_trace = on;
}

bool g_traceFn = false;
int g_noLog = 0;
static unsigned long g_fnTraceLeft = getenv("GW_TRACE_FN_LINES") ? strtoul(getenv("GW_TRACE_FN_LINES"), 0, 10) : (getenv("GW_TRACE_FN") ? 20000 : 0);
/** GW_WATCH=<hex linear address>: reports the function entry after which the word at that address changed (needs GW_TRACE_FN=1 to be active) */
static void watchWord(const char *name) {
	static const char *w = getenv("GW_WATCH");
	if (!w)
		return;
	static uint32_t at = (uint32_t)strtoul(w, 0, 16);
	static int have = 0;
	static uint16_t last = 0;
	uint16_t now = (uint16_t)(g_mem[at] | (g_mem[at + 1] << 8));
	if (have && now != last)
		fprintf(stderr, "[watch] %04x -> %04x, changed before entering %s\n", (unsigned)last, (unsigned)now, name);
	last = now;
	have = 1;
}

static std::string textOf(intptr_t v);
/** GW_RANDSKIP=<n>: harness for comparisons with the original, whose random numbers run differently (it draws some more of them while it waits for the clock):
    after the game's srand the generator is advanced by n numbers (the 32-bit state of the C library at word_CB7C0), so a course code table, which is made of the next
    random numbers, comes out like the original's (find n with oracle/seedsearch.py; the seed is the low 16 bits of the clock: GW_TIME) */
static void randSkip(const char *name) {
	static const char *rs = getenv("GW_RANDSKIP");
	static bool armed = false;
	if (!rs)
		return;
	if (armed) {
		armed = false;
		uint32_t st = g_mem[0xCB7C0] | (g_mem[0xCB7C1] << 8) | (g_mem[0xCB7C2] << 16) | ((uint32_t)g_mem[0xCB7C3] << 24);
		for (long i = strtol(rs, 0, 10); i > 0; i--)
			st = st * 214013u + 2531011u;
		g_mem[0xCB7C0] = (uint8_t)st; g_mem[0xCB7C1] = (uint8_t)(st >> 8); g_mem[0xCB7C2] = (uint8_t)(st >> 16); g_mem[0xCB7C3] = (uint8_t)(st >> 24);
	}
	if (!strcmp(name, "_srand"))
		armed = true;
}

/** GW_PATIENT=1: the keys of a script are typed like a patient player types them: at the command prompt as soon as the game asks, but while the game shows
    something else (a cutscene, a pause, a text it prints with delays) only after a long time without a key being taken (see nextKey in host_io.cpp). Whether the
    game is reading a command is told by the function entries: InputWindow_getLine starts the input, Parser_parseLineSetup (the next command's parse) ends it. */
bool g_inCommandInput = false;
static void patient(const char *name) {
	static const bool on = getenv("GW_PATIENT") != 0;
	if (!on)
		return;
	if (name[0] == 'I' && !strcmp(name, "InputWindow_getLine"))
		g_inCommandInput = true;
	else if (name[0] == 'P' && !strcmp(name, "Parser_parseLineSetup"))
		g_inCommandInput = false;
}

void traceEnter(const char *name, intptr_t a0, intptr_t a1) {
	watchWord(name);
	randSkip(name);
	patient(name);
	static const bool logDbg = getenv("GW_LOGDBG") != 0;      // debugging: the text that reaches the transcript
	static const bool lineDbg = getenv("GW_LINEDBG") != 0;      // debugging: the input line buffer at every parse
	if (lineDbg && (!strcmp(name, "Parser_parseLine") || !strcmp(name, "Parser_parseWord"))) {
		fprintf(stderr, "[line %s pos=%d]", name, g_mem[0x4DE20]);
		for (int i = 0; i < 24; i++)
			fprintf(stderr, " %02X", g_mem[0x4DD20 + i]);
		fprintf(stderr, "\n");
	}
	static const bool fontDbg = getenv("GW_FONTDBG") != 0;      // debugging: the characters drawn and the font record they use
	if (fontDbg && !strcmp(name, "Font_writeChar")) {
		uint32_t rec = ((uint32_t)(g_mem[0xD2120] | (g_mem[0xD2121] << 8)) << 4) + (g_mem[0xD211E] | (g_mem[0xD211F] << 8));
		fprintf(stderr, "[font] char %02X rec %05X:", (unsigned)(a0 & 0xFFFF), rec);
		for (int i = 0; i < 28; i++)
			fprintf(stderr, " %02X", g_mem[rec + i]);
		uint32_t h = ((uint32_t)(g_mem[rec + 0x18] | (g_mem[rec + 0x19] << 8)) << 4) + (g_mem[rec + 0x16] | (g_mem[rec + 0x17] << 8));
		uint32_t d = ((uint32_t)(g_mem[h + 2] | (g_mem[h + 3] << 8)) << 4) + (g_mem[h] | (g_mem[h + 1] << 8));
		fprintf(stderr, " | handle at %05X -> data %05X:", h, d);
		for (int i = 0; i < 16; i++)
			fprintf(stderr, " %02X", g_mem[d + i]);
		fprintf(stderr, "%c", 10);
	}
	if (fontDbg && (!strcmp(name, "Font_writeString") || !strcmp(name, "Font_writeSubstring"))) {
		uint32_t at = ((uint32_t)(a1 & 0xFFFF) << 4) + (uint32_t)(a0 & 0xFFFF);
		fprintf(stderr, "[font] %s %04X:%04X '", name, (unsigned)(a1 & 0xFFFF), (unsigned)(a0 & 0xFFFF));
		for (int i = 0; i < 40 && g_mem[at + i]; i++)
			fputc(g_mem[at + i] >= 32 && g_mem[at + i] < 127 ? g_mem[at + i] : '.', stderr);
		fprintf(stderr, "'%c", 10);
	}
	if (logDbg && !strcmp(name, "LogFile_write"))
		fprintf(stderr, "[log] '%s'\n", textOf(a1).c_str());
	static const int clicks = getenv("GW_TRACE_FN_CLICKS") ? atoi(getenv("GW_TRACE_FN_CLICKS")) : 0;          // debugging: no trace until the program has seen n mouse presses
	extern int g_mouseDowns;
	if (g_mouseDowns < clicks)
		return;
	static const bool quiet = getenv("GW_TRACE_FN_QUIET") != 0;          // debugging: the functions of the idle polling loops are not traced
	if (quiet && (!strncmp(name, "Mouse_poll", 10) || !strcmp(name, "Events_waitForPress") || !strcmp(name, "thunk_Events_waitForPress") || !strcmp(name, "Windows_SetImageOffsetPos") || !strcmp(name, "AnimPics_tick") || !strcmp(name, "get_mouse_buttons") || !strcmp(name, "_clock") || !strcmp(name, "Windows_getPosition") || !strcmp(name, "Mouse_show") || !strcmp(name, "Mouse_Hide")))
		return;
	static unsigned long skip = getenv("GW_TRACE_FN_SKIP") ? strtoul(getenv("GW_TRACE_FN_SKIP"), 0, 10) : 0;          // debugging: the first n entries are not traced
	if (skip) {
		skip--;
		return;
	}
	if (g_fnTraceLeft == 0)
		return;
	g_fnTraceLeft--;
	fprintf(stderr, "[fn] %s %llx %llx\n", name, (unsigned long long)a0, (unsigned long long)a1);
}

/* The non-generated functions the interpreter (cpu86.cpp) runs: emutable.inc lists every function of the disassembly the generator did not turn into C++. The host
 * implementations registered above win; the others are interpreted when they are on the allow list (GW_EMU=all: every one, GW_EMU=none: none). */
static const EmuFn kEmuTable[] = {
#include "emutable.inc"
	{0, 0, 0, false, false}};
const EmuFn *emuTable() {
	return kEmuTable;
}
const EmuFn *emuFind(uint32_t ea) {
	static std::map<uint32_t, const EmuFn *> index;
	if (index.empty())
		for (const EmuFn *e = kEmuTable; e->name; e++)
			index[e->ea] = e;
	std::map<uint32_t, const EmuFn *>::const_iterator it = index.find(ea);
	return it == index.end() ? 0 : it->second;
}
const EmuFn *emuFindName(const char *name) {
	static std::map<std::string, const EmuFn *> index;
	static const EmuFn kAliases[] = {
#ifdef GW_GAME2
	    {0x1FFEA, 0x1F34, "PictureDecoder_load2", true, false},      // the RTLink thunk of seg028:0CAA
#else
	    {0x2142A, 0x2078, "PictureDecoder_load2", true, false},      // `call j_PictureDecoder_load2`: the RTLink thunk of seg030:0CAA
#endif
	    {0, 0, 0, false, false}};
	if (index.empty()) {
		for (const EmuFn *e = kEmuTable; e->name; e++)
			index[e->name] = e;
		for (const EmuFn *e = kAliases; e->name; e++)
			index[e->name] = e;
	}
	std::map<std::string, const EmuFn *>::const_iterator it = index.find(name);
	return it == index.end() ? 0 : it->second;
}
/** the graphics library (0x2A4E0..0x2D0FF) is hand written assembly with register conventions (results in the carry flag, es:di ...) and its routines share their
 *  frame with callees: interpreted code interprets it even where the decompiler produced a function */
bool emuForcedAt(uint32_t ea) {
#ifdef GW_GAME2
	return (ea >= 0x1F8E1 && ea < 0x20500) || (ea >= 0x21AD0 && ea < 0x22EE3) /* the video library, seg033 */ || (ea >= 0x25610 && ea < 0x2F800);
#endif
	if (soundEnabled() && ((ea >= 0x1CAF6 && ea < 0x1CC00) || (ea >= 0x1CD72 && ea < 0x1D500)))      // the AdLib driver's register level code
		return true;
	return ea == 0x170F6 || (ea >= 0x21352 && ea < 0x21900) /* the picture decoder */ || (ea >= 0x2A4E0 && ea < 0x2D100);
}
static bool emuForced(const char *name) {
	return !strcmp(name, "sub_2A6F8");
}

/** the hardware dependent routines of the original: the picture decoder's assembly part, the EGA/VGA initialisation, palette and blits, the graphics library */
static bool emuAllowed(const char *name) {
	static const char *mode = getenv("GW_EMU");
	if (mode && !strcmp(mode, "none"))
		return false;
	if (mode && !strcmp(mode, "all"))
		return true;
	const EmuFn *f = emuFindName(name);
	if (!f)
		return false;
	if (!strcmp(name, "prompt_for_filename") && hwVideoMode() == 0x12)      // the save/restore dialog of the graphics layout is the original's (the host's line prompt is for the text layout)
		return true;
	if (registry().count(name))           // a host implementation wins
		return false;
	if (soundEnabled() && ((f->ea >= 0x1CAF6 && f->ea < 0x1CC00) || (f->ea >= 0x1CD72 && f->ea < 0x1D500)))      // the AdLib driver code runs against the emulated chip
		return true;
	if (emuForced(name))
		return true;
	if (!strcmp(name, "Commset_show"))           // the modal CommNet screen (mouse cursor, menus): drawn by the interpreted graphics library
		return true;
	uint32_t ea = f->ea;
#ifdef GW_GAME2
	return true;          // (Gateway II: whatever is neither generated nor provided by the host is run by the interpreter)
#endif
	return ea == 0x170F6 || (ea >= 0x21352 && ea < 0x21900) || (ea >= 0x22600 && ea < 0x23500) || (ea >= 0x2A4E0 && ea < 0x2D100);
}

static unsigned long g_calls = 0;
void loopTick() {
	static unsigned long n = 0;
	if (soundEnabled() && (++n & 0xFFF) == 0)
		soundPoll(true);
}
static const char *g_lastCall = "";
unsigned long hostCallCount() {
	return g_calls;
}
const char *hostLastCall() {
	return g_lastCall;
}
static unsigned long g_traceLeft = getenv("GW_TRACE_LINES") ? strtoul(getenv("GW_TRACE_LINES"), 0, 10) : 400;
intptr_t hostCall(const char *name, const intptr_t *args, int nargs) {
	soundPoll();
	g_lastCall = name;
	static unsigned long limit = getenv("GW_MAXCALLS") ? strtoul(getenv("GW_MAXCALLS"), 0, 10) : 5000000UL;
	if (++g_calls > limit && limit != 0) {          // (GW_MAXCALLS=0: no limit, the way `play` runs)
		fprintf(stderr, "[host] call limit reached (last: %s)\n", name);
		hostReport();
		exit(3);
	}
	if (g_trace && g_traceLeft == 0)
		g_trace = false;
	if (g_trace)
		g_traceLeft--;
	if (const EmuFn *ef = emuFindName(name))
		if (emuAllowed(name)) {
			static const bool names = getenv("GW_EMUNAMES") != 0;
			if (g_trace || names)
				fprintf(stderr, "[emu] %s\n", name);
			intptr_t patched[20];
			if (!strcmp(name, "init_graphics") && getenv("GW_FORCEVIDEO")) {         // debugging: another video index than the game's own choice
				for (int i = 0; i < 20; i++)
					patched[i] = i < nargs ? args[i] : 0;
				patched[0] = atoi(getenv("GW_FORCEVIDEO"));
				args = patched;
			}
			uint32_t picStart = *(uint32_t *)&g_mem[0xD22C6];
			if (!strcmp(name, "Surface_draw") && getenv("GW_NOUNDBG")) {          // debugging: the noun list buffer
				fprintf(stderr, "[status] cols %u..%u row %u size4DA78 %u", *(uint16_t *)&g_mem[0xD30F0], *(uint16_t *)&g_mem[0xD30F2], *(uint16_t *)&g_mem[0xD30EE], *(uint16_t *)&g_mem[0x4DA78]);
				for (int win = 0; win < 4; win++) {
					uint32_t w2 = 0xC7F20 + ((win * 2) & 0xFFFF);
					fprintf(stderr, "[win %d] linesRemaining %04X y(53E0) %04X h(541C) %04X top(5428) %04X ", win, *(uint16_t *)&g_mem[w2 + ((0x10000 - 0x53C8) & 0xFFFF)], *(uint16_t *)&g_mem[w2 + ((0x10000 - 0x53E0) & 0xFFFF)], *(uint16_t *)&g_mem[w2 + ((0x10000 - 0x541C) & 0xFFFF)], *(uint16_t *)&g_mem[w2 + ((0x10000 - 0x5428) & 0xFFFF)]);
				}
				fprintf(stderr, "[noun] items %04X:%04X buf:",*(uint16_t *)&g_mem[0xCBCD4], *(uint16_t *)&g_mem[0xCBCD2]);
				for (int i = 0; i < 48; i++)
					fprintf(stderr, " %02X", g_mem[0x5B12C + i]);
				fprintf(stderr, "%c[lb] wins %04X %04X map", 10, *(uint16_t *)&g_mem[0xCBCF8], *(uint16_t *)&g_mem[0xCBCFA]);
				for (int i = 0; i < 6; i++)
					fprintf(stderr, " %04X", *(uint16_t *)&g_mem[0xC7F20 + 0xB1E0 + i * 2]);
				fprintf(stderr, "%c[lb] ptrs", 10);
				for (int i = 0; i < 4; i++)
					fprintf(stderr, " %04X:%04X", *(uint16_t *)&g_mem[0xC7F20 + 0xB1F4 + i * 4 + 2], *(uint16_t *)&g_mem[0xC7F20 + 0xB1F4 + i * 4]);
				fprintf(stderr, "%c", 10);
			}
			if (!strcmp(name, "Surface_draw") && getenv("GW_DRAWDBG")) {          // debugging: the surface a draw reads
				uint32_t hdr = (((uint32_t)args[5] & 0xFFFF) << 4) + ((uint32_t)args[4] & 0xFFFF);
				uint32_t dp = *(uint32_t *)&g_mem[hdr + 0x18];
				uint32_t da = ((dp >> 16) << 4) + (dp & 0xFFFF);
				fprintf(stderr, "[draw] y=%d x=%d mode=%d header at %05X:", (int)(int16_t)args[1], (int)(int16_t)args[2], (int)args[3], hdr);
				for (int i = 0; i < 0x36; i++)
					fprintf(stderr, " %02X", g_mem[hdr + i]);
				fprintf(stderr, " | saved handle %02X%02X:%02X%02X slot ->", g_mem[hdr + 0x83], g_mem[hdr + 0x82], g_mem[hdr + 0x81], g_mem[hdr + 0x80]);
				{
					uint32_t sl = (((uint32_t)(g_mem[hdr + 0x82] | (g_mem[hdr + 0x83] << 8))) << 4) + (g_mem[hdr + 0x80] | (g_mem[hdr + 0x81] << 8));
					fprintf(stderr, " %05X: %02X %02X %02X %02X", sl, g_mem[sl], g_mem[sl + 1], g_mem[sl + 2], g_mem[sl + 3]);
				}
				fprintf(stderr, " | data at %05X:", da);
				for (int i = 0; i < 24; i++)
					fprintf(stderr, " %02X", g_mem[da + i]);
				fprintf(stderr, "%c", 10);
			}
			const bool dialog = !strcmp(name, "prompt_for_filename");
			if (dialog)
				g_noOut++, g_noLog++;
			intptr_t r = emuCall(ef->seg, (uint16_t)(ef->ea - ((uint32_t)ef->seg << 4)), ef->farProc, ef->dwordRet, args, nargs > 20 ? 20 : nargs);
			if (dialog)
				g_noOut--, g_noLog--;
			if (!strcmp(name, "PictureDecoder_load2") && getenv("GW_DUMPPIC")) {       // debugging: the destination of the decoder (dword_D22C6 at its end) is dumped
				static int n = 0;
				uint32_t d = *(uint32_t *)&g_mem[0xD22C6];
				uint32_t end = ((d >> 16) << 4) + (d & 0xFFFF);
				char fn[300];
				snprintf(fn, sizeof(fn), "%s/pic%02d.bin", getenv("GW_DUMPPIC"), n++);
				if (FILE *f = fopen(fn, "wb")) {
					fprintf(f, "%u%c", (unsigned)end, 10);
					uint32_t start = ((picStart >> 16) << 4) + (picStart & 0xFFFF);
				fprintf(f, "%u" "%c", start, 10);
				fwrite(&g_mem[start], 1, 0xC000, f);
					fclose(f);
				}
			}
			if (names)
				fprintf(stderr, "[emu] %s(%llx, %llx, %llx, %llx, %llx, %llx) = %llx" "%c", name, (long long)args[0], (long long)args[1], (long long)args[2], (long long)args[3], (long long)args[4], (long long)args[5], (long long)r, 10);
			return r;
		}
	std::map<std::string, HostFn>::iterator it = registry().find(name);
	if (it == registry().end()) {
		static const bool reportMissing = getenv("GW_MISSING") != 0;          // debugging: every function that is neither generated nor a host function nor interpreted
		if (missing().insert(name).second && (g_trace || reportMissing))
			fprintf(stderr, "[host] unimplemented: %s (%d args)\n", name, nargs);
		return 0;
	}
	if (g_trace && strcmp(name, "fread") && strcmp(name, "_chkstk") && strcmp(name, "atoi_0") && strcmp(name, "__bios_keybrd")) {
		fprintf(stderr, "[host] %s(", name);
		for (int i = 0; i < nargs && i < 8; i++)
			fprintf(stderr, "%s%llx", i ? ", " : "", (unsigned long long)args[i]);
		fprintf(stderr, ")\n");
	}
	return it->second(args, nargs);
}

typedef intptr_t (*GenFn)(intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t);

struct FuncEntry {
	uint32_t ea;
	void *fn;
	const char *name;
};
static const FuncEntry kFuncTable[] = {
#include "functable.inc"
	{0, 0, 0}};

intptr_t callIndirectImpl(intptr_t fp, const intptr_t *args, int nargs) {
	uint32_t ea = (((uint32_t)(fp >> 16) & 0xFFFF) << 4) + (uint32_t)(fp & 0xFFFF);
	for (const FuncEntry *e = kFuncTable; e->fn; e++)
		if (e->ea == ea) {
			intptr_t a[20] = {0};
			for (int i = 0; i < nargs && i < 20; i++)
				a[i] = args[i];
			if (g_trace)
				fprintf(stderr, "[call] %s\n", e->name);
			return ((GenFn)e->fn)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12], a[13], a[14], a[15], a[16], a[17], a[18], a[19]);
		}
	// an RTLink overlay thunk that is not a function in the listing: `call rtlink_thunk` (E8 rel16) followed by `jmp far target` (EA off seg): the flattened program
	// has the target in memory, call it directly
	if (ea + 8 < sizeof g_mem && g_mem[ea] == 0xE8 && g_mem[ea + 3] == 0xEA) {
		uint32_t tOff = g_mem[ea + 4] | (g_mem[ea + 5] << 8), tSeg = g_mem[ea + 6] | (g_mem[ea + 7] << 8);
		return callIndirectImpl((intptr_t)((tSeg << 16) | tOff), args, nargs);
	}
#ifdef GW_GAME2
	// code the disassembly has no function for (reached through tables only, e.g. the description routines of rooms): interpreted
	if (ea >= 0x10000 && ea < 0xA5100)
		return emuCall((uint16_t)(fp >> 16), (uint16_t)fp, true, false, args, nargs > 20 ? 20 : nargs);
#endif
	char name[32];
	snprintf(name, sizeof name, "indirect@%05X", ea);
	if (getenv("GW_INDIRECTDBG"))
		fprintf(stderr, "[indirect] %s%c", name, 10);
	return hostCall(name, args, nargs);
}

static const struct { uint32_t ea; uint16_t pop; } kPops[] = {
#include "pops.inc"
	{0, 0}};
/** the bytes of arguments the function at ea removes on its return (`ret N`) */
unsigned emuPopBytes(uint32_t ea) {
	static std::map<uint32_t, uint16_t> index;
	if (index.empty())
		for (int i = 0; kPops[i].ea; i++)
			index[kPops[i].ea] = kPops[i].pop;
	std::map<uint32_t, uint16_t>::const_iterator it = index.find(ea);
	return it == index.end() ? 0 : it->second;
}

/** a call from interpreted code: generated functions and host functions are called as C++, everything else is interpreted */
bool emuRegisterHelper(uint32_t target, uint16_t &ax, uint16_t &dx, uint16_t cx) {
	const EmuFn *f = emuFind(target);
	if (!f || strcmp(f->name, "__aFlshl"))
		return false;
	uint32_t x = ((uint32_t)dx << 16) | ax;
	unsigned n = cx & 0xFF;
	x = n >= 32 ? 0 : x << n;
	ax = (uint16_t)x;
	dx = (uint16_t)(x >> 16);
	return true;
}

bool emuBridge(uint32_t target, const uint16_t *a, intptr_t *result) {
	intptr_t w[20];
	for (int i = 0; i < 20; i++)
		w[i] = a[i];
	for (const FuncEntry *e = kFuncTable; e->fn; e++)
		if (e->ea == target) {
			if (emuForcedAt(target) || emuForced(e->name))
				return false;
			if (g_trace)
				fprintf(stderr, "[emu->gen] %s\n", e->name);
			*result = ((GenFn)e->fn)(w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19]);
			return true;
		}
	const EmuFn *f = emuFind(target);
	if (f && !emuAllowed(f->name)) {
		std::map<std::string, HostFn>::iterator it = registry().find(f->name);
		if (it != registry().end()) {
			if (g_trace)
				fprintf(stderr, "[emu->host] %s\n", f->name);
			g_bridgeArgs = 0;          // (a host function that calls generated code must not hand them the live arguments)
			*result = it->second(w, 20);
			return true;
		}
	}
	return false;
}

#ifndef GW_GAME2          // (the logic handler tables of Gateway: hand written because the decompiler failed on them; Gateway II has its own addresses)
/* sub_12497(entity) (0x12497): the handler index of an entity. The entity table (paragraph in word seg_D107C, 6 bytes per entity from +0xBA) holds a type byte
 * (1..8) and a far pointer to the type's record; the index is a word of that record at a type dependent offset. */
static uint32_t entityHandlerIndex(uint32_t entity) {
	static const uint8_t kField[9] = {0, 0x10, 0x22, 0x0A, 0x12, 0x14, 0x16, 0x1E, 0x16};
	if (entity == 0 || entity > (uint16_t)word_CBB0E)
		return 0;
	uint32_t table = (uint32_t)(*(uint16_t *)&g_mem[0xD107C]) << 4;
	uint32_t rec = table + 6 * entity + 0xBA;
	unsigned type = g_mem[rec];
	if (type < 1 || type > 8)
		return 0;
	uint32_t ptr = ((uint32_t)(g_mem[rec + 4] | (g_mem[rec + 5] << 8)) << 4) + (uint32_t)(g_mem[rec + 2] | (g_mem[rec + 3] << 8));
	return (uint32_t)(g_mem[ptr + kField[type]] | (g_mem[ptr + kField[type] + 1] << 8));
}
static intptr_t host_sub_12497(const intptr_t *a, int) {
	return (intptr_t)entityHandlerIndex((uint32_t)a[0] & 0xFFFF);
}

/* Logic_call(entity, action) (0x148A0): the handler of an entity is found through the entity table, a handler index and two tables of far pointers. */
static intptr_t host_Logic_call(const intptr_t *a, int) {
	uint32_t entity = (uint32_t)a[0] & 0xFFFF;
	if (g_traceFn)
		fprintf(stderr, "[fn] Logic_call(%u, %u)\n", entity, (unsigned)(a[1] & 0xFFFF));
	if (entity == 0 || entity > (uint16_t)word_CBB0E)
		return 0;
	uint32_t k = entityHandlerIndex(entity);     // handler index, 1 based
	if (k == 0 || k > 0x2B8)
		return 0;
	k--;
	uint16_t tableSeg = *(uint16_t *)&g_mem[(k >> 9) == 0 ? 0xD10E0 : 0xD10E2];
	uint32_t at = ((uint32_t)tableSeg << 4) + (k & 0x1FF) * 4;
	intptr_t fp = (intptr_t)(g_mem[at] | (g_mem[at + 1] << 8) | (g_mem[at + 2] << 16) | ((uint32_t)g_mem[at + 3] << 24));
	// stored as offset:segment words -> the far pointer value segment << 16 | offset
	fp = (intptr_t)(((uint32_t)(g_mem[at + 2] | (g_mem[at + 3] << 8)) << 16) | (uint32_t)(g_mem[at] | (g_mem[at + 1] << 8)));
	const intptr_t arg = a[1];
	static const bool logicDbg = getenv("GW_LOGICDBG") != 0;      // debugging: every logic handler call (entity, action, handler index, far pointer)
	if (logicDbg)
		fprintf(stderr, "[logic] entity %u action %u -> handler %u at %04X:%04X\n", entity, (unsigned)(a[1] & 0xFFFF), k + 1, (unsigned)((uint32_t)fp >> 16), (unsigned)((uint32_t)fp & 0xFFFF));
	return callIndirect(fp, arg);
}

/* The two functions below could not be decompiled to structured code (jumps into loops); they are written out by hand from the disassembly. */
static inline uint16_t rd16(uint32_t linear) {
	return (uint16_t)(g_mem[linear] | (g_mem[linear + 1] << 8));
}
static inline uint16_t segWord(uint32_t holder) {      // a word of the image holding a paragraph
	return rd16(holder);
}

/* sub_5FC4A(record, arg): does the object/noun record (far pointer, offset and segment words) match the vocabulary word set `arg`? */
static intptr_t host_sub_5FC4A(const intptr_t *a, int) {
	uint32_t off = (uint32_t)a[0] & 0xFFFF, seg = (uint32_t)a[1] & 0xFFFF;
	intptr_t arg4 = a[2];
	uint32_t rec = (seg << 4) + off;
	uint32_t word0 = rd16(rec);
	uint32_t var2 = rd16(rec + 0x26);
	if (var2 == 0) {
		if (word0 == 0)
			return 0;
		return sub_14111(off, seg, arg4) & 0xFFFF;
	}
	uint32_t t1 = (uint32_t)segWord(0xD11C4) << 4, t2 = (uint32_t)segWord(0xD11C6) << 4, t3 = (uint32_t)segWord(0xD11C8) << 4;
	uint32_t v8 = rd16(t1 + 0xA * var2 + 0x558), v4 = g_mem[t1 + 0xA * var2 + 0x55A];
	if (v8 != 0 && (v4 & 2) != 0)
		var2 = v8;
	uint32_t c = sub_119B8(arg4) & 0xFFFF;
	if (c == 0)
		return 0;
	c--;
	for (;;) {
		uint32_t w = rd16(t2 + c * 2 + 0x11F4);
		if (var2 == ((w & 0xFF) | (((w >> 8) & 0x7F) << 8)))
			break;
		if (w & 0x8000)
			return 0;
		c++;
	}
	for (uint32_t i = 0; g_mem[rec + 4] > i; i++) {
		uint32_t e = rd16(rec + i * 2 + 6);
		if (e != 0) {
			v8 = rd16(t1 + 0xA * e + 0x558);
			v4 = g_mem[t1 + 0xA * e + 0x55A];
			if (v8 != 0 && (v4 & 4) != 0)
				e = v8;
		}
		c = sub_11A37(arg4) & 0xFFFF;
		if (c == 0)
			return 0;
		c--;
		for (;;) {
			uint32_t w = rd16(t3 + c * 2 + 0x29AE);
			if (e == ((w & 0xFF) | (((w >> 8) & 0x7F) << 8)))
				break;
			if (w & 0x8000)
				return 0;
			c++;
		}
	}
	if (word0 == 0)
		return 1;
	return (sub_14111(off, seg, arg4) & 0xFFFF) ? 1 : 0;
}

/* Logics_savedLogicHandler(entity, callback (far pointer), flag): walks the tree of handlers below an entity depth first and calls callback(entity, depth, mode) for every
 * node until it returns non-zero */
static intptr_t host_Logics_savedLogicHandler(const intptr_t *a, int) {
	const uint32_t arg0 = (uint32_t)a[0] & 0xFFFF;
	const intptr_t callback = (intptr_t)(((uint32_t)(a[2] & 0xFFFF) << 16) | (uint32_t)(a[1] & 0xFFFF));
	const bool flag = (a[3] & 0xFFFF) != 0;
	struct Frame3 {
		uint16_t entity;
		uint8_t idx, mode;
	} stack[16];
	int sp = -1;
	uint32_t cur = arg0, idx = 0, depth = 0, mode = 0xFFFF, var2 = 0, h = 0, type = 0;
	const uint32_t entityTable = (uint32_t)segWord(0xD1026) << 4, typeTable = (uint32_t)segWord(0xD1028) << 4;
	for (;;) {
		if (cur == 0)
			return 0;
		intptr_t r = callIndirect(callback, (intptr_t)cur, (intptr_t)depth, (intptr_t)mode);
		if (r & 0xFFFF)
			return r & 0xFFFF;
		for (;;) {
			type = g_mem[entityTable + 6 * cur + 0xBA];
			h = 0;
			while ((uint32_t)g_mem[typeTable + 3 * type - 2] > idx) {
				if (flag && !(Logics_getLogicHandlerBit(cur, idx) & 0xFFFF)) {
					idx++;
					continue;
				}
				h = Logics_getUnkHandler(cur, idx) & 0xFFFF;
				if (h == 0) {
					idx++;
					continue;
				}
				break;
			}
			if (h != 0) {
				if (cur == arg0 && type == 1)
					var2 = 0;
				else if (rd16(0xCB7FA) == cur)
					var2 = 1;
				else if (mode == 0)
					var2 = 2;
				else if (mode == 1)
					var2 = 3;
				if (sp >= 15)
					return 0;
				sp++;
				stack[sp].entity = (uint16_t)cur;
				stack[sp].idx = (uint8_t)idx;
				stack[sp].mode = (uint8_t)mode;
				cur = h;
				idx = 0;
				mode = var2;
				depth++;
				break;       // back to the callback for the new node
			}
			if (sp < 0) {
				cur = 0;
				break;
			}
			uint32_t v = Logics_getVal1(cur) & 0xFFFF;
			if (v != 0) {
				cur = v;
				idx = 0;
				break;
			}
			cur = stack[sp].entity;
			idx = stack[sp].idx;
			mode = stack[sp].mode;
			sp--;
			depth--;
			idx++;
		}
	}
}

#endif

/** The timer interrupt of the sound driver (seg029:006E, assembler with iret and port writes, so it is not generated): once per tick it counts, and while a track
 *  is playing (word_C8582 bits 0x80 and 0x10) it calls Sound_serviceTick, the sequencer step; the programming of the timer chip (tempo) is skipped. The caller decides
 *  when ticks happen (see nextKey in host_io.cpp: one per keyboard poll). */
#ifndef GW_GAME2
void soundTimerTick() {
	auto rd = [&](uint32_t at) { return (uint16_t)(g_mem[at] | (g_mem[at + 1] << 8)); };
	auto wr = [&](uint32_t at, uint32_t v) { g_mem[at] = (uint8_t)v; g_mem[at + 1] = (uint8_t)(v >> 8); };
	soundNoteTick();
	wr(0xC866E, rd(0xC866E) + 1);
	uint32_t acc = rd(0xC8596) + 0x187u;
	wr(0xC8596, acc);
	wr(0xC8598, rd(0xC8598) + (acc >> 16));
	if ((rd(0xC8582) & 0x80) && (rd(0xC8582) & 0x10) && rd(0xC866E) == 1 && rd(0xC85A2) == 0 && rd(0xC859E) != 0) {
		intptr_t r = Sound_serviceTick();
		wr(0xD2104, (uint16_t)r);
		if ((uint16_t)r == 0)
			wr(0xC85A0, 0);
	}
	if (rd(0xC85A0) != rd(0xC859E))
		wr(0xC859E, rd(0xC85A0));
	wr(0xC866E, rd(0xC866E) - 1);
}

#else
void soundTimerTick() {}
#endif

uint16_t biosTicks() {
	static unsigned reads = 0;
	return (uint16_t)(++reads / 64);
}

static const Early::Messages *g_msgs = 0;
void setMessages(const Early::Messages *m) {
	g_msgs = m;
}
std::string &hostOutput() {
	return g_out;
}

/** text of a dword argument: a message id (hi word 0xF0bb, lo = id) or a far pointer to a NUL terminated string */
static std::string textOf(intptr_t v) {
	uint32_t hiw = ((uint32_t)(v >> 16)) & 0xFFFF;
	if (hiw >= 0xF000 && hiw <= 0xF0FF)
		return g_msgs ? g_msgs->string((uint32_t)(v & 0xFFFF)) : std::string("<message>");
	return std::string((const char *)resolve(v));
}

/** printf style formatting of `fmt` with the argument words that follow (a `%s` takes two words: a far pointer or a message id; `%ld` two words) */
static std::string formatText(const std::string &fmt, ArgCursor &c) {
	std::string out;
	for (size_t i = 0; i < fmt.size(); i++) {
		if (fmt[i] != '%') {
			out += fmt[i];
			continue;
		}
		std::string spec = "%";
		i++;
		while (i < fmt.size() && strchr("-+ #0", fmt[i]))
			spec += fmt[i++];
		while (i < fmt.size() && isdigit((unsigned char)fmt[i]))
			spec += fmt[i++];
		if (i < fmt.size() && fmt[i] == '.') {
			spec += fmt[i++];
			while (i < fmt.size() && isdigit((unsigned char)fmt[i]))
				spec += fmt[i++];
		}
		bool longArg = false, nearArg = false;
		while (i < fmt.size() && strchr("hlLFN", fmt[i])) {
			if (fmt[i] == 'l' || fmt[i] == 'L')
				longArg = true;
			if (fmt[i] == 'N')
				nearArg = true;
			i++;
		}
		if (i >= fmt.size())
			break;
		char conv = fmt[i];
		char buf[256];
		switch (conv) {
		case '%':
			out += '%';
			break;
		case 'd':
		case 'i': {
			intptr_t v = longArg ? c.dword() : c.word();
			snprintf(buf, sizeof buf, (spec + "ld").c_str(), longArg ? (long)(int32_t)v : (long)(int16_t)v);
			out += buf;
			break;
		}
		case 'u':
		case 'x':
		case 'X':
		case 'o': {
			intptr_t v = longArg ? c.dword() : c.word();
			snprintf(buf, sizeof buf, (spec + "l" + conv).c_str(), longArg ? (unsigned long)(uint32_t)v : (unsigned long)(uint16_t)v);
			out += buf;
			break;
		}
		case 'c':
			out += (char)c.word();
			break;
		case 's': {
			std::string t = textOf(nearArg ? farPtr(kDataSeg, c.word()) : c.ptr());
			snprintf(buf, sizeof buf, (spec + "s").c_str(), "");
			out += t;
			break;
		}
		default:
			out += spec + conv;
		}
	}
	return out;
}

/** TextWindow_add(text, args...) (0x29A29): text is a message id or a far string, then the format arguments */
static intptr_t host_TextWindow_add(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	std::string fmt = textOf(c.ptr());
	if (!g_noOut) g_out += formatText(fmt, c);
	return 0;
}

/** get_message(id or far pointer): the text as a far pointer (returned as dx:ax); message ids are decoded into a cache area of the image */
static intptr_t host_get_message(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t v = c.ptr();
	uint32_t hiw = ((uint32_t)(v >> 16)) & 0xFFFF;
	if (!(hiw >= 0xF000 && hiw <= 0xF0FF))
		return v;
	static uint32_t cacheAt = 0;
	const uint32_t base = 0x8800, size = 0x6000;
	std::string s = textOf(v);
	static const bool dbg = getenv("GW_MSGDBG") != 0;
	if (dbg)
		fprintf(stderr, "[msg] %04X len %d: %.60s\n", (unsigned)(v & 0xFFFF), (int)s.size(), s.c_str());
	if (cacheAt + s.size() + 1 > size)
		cacheAt = 0;
	::memcpy(&g_mem[base + cacheAt], s.c_str(), s.size() + 1);
	intptr_t p = farPtrFromLinear(base + cacheAt);
	cacheAt += (uint32_t)s.size() + 1;
	return p;
}

/* DOS memory: one heap block 0xD8000..0x10FFE0 (the largest range that far pointers can reach behind the image), handed out in paragraphs. The paragraphs 0xF000..0xF0FF
 * are message ids (get_message): a block never reaches into them. */
static uint32_t heapSkipMessageIds(uint32_t at, uint32_t size) {
	if (at < 0xF1000 && at + size > 0xF0000)
		return 0xF1000;
	return at;
}

static intptr_t host_get_max_memory(const intptr_t *, int) {
	// (the generated init_memory subtracts 0x800 with a borrow tested on the low word: keep the low word above 0x800)
	return 0x1F000;
}
static uint32_t heapAlloc(uint32_t bytes);
static intptr_t host_allocate_mem(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	uint32_t size = (uint32_t)c.dword();
	uint32_t at = heapAlloc(size);
	return at ? farPtrFromLinear(at) : 0;
}
/** the original's handle manager is replaced by a bump allocator over the heap: a fixed handle is a pointer to the block, a movable handle a pointer to a
 * 4-byte master slot that holds the block's pointer (the generated code reads `*handle` directly); nothing is ever freed */
static std::map<uint32_t, uint32_t> g_heapFree;     // free ranges below g_heapNext: start -> size
static std::map<uint32_t, uint32_t> g_heapUsed;     // blocks handed out: start -> size
static uint32_t heapAlloc(uint32_t bytes) {
	bytes = (bytes + 15) & ~15u;
	if (bytes == 0)
		bytes = 16;
	for (std::map<uint32_t, uint32_t>::iterator it = g_heapFree.begin(); it != g_heapFree.end(); ++it) {
		if (it->second < bytes)
			continue;
		uint32_t at = it->first, rest = it->second - bytes;
		g_heapFree.erase(it);
		if (rest)
			g_heapFree[at + bytes] = rest;
		g_heapUsed[at] = bytes;
		::memset(&g_mem[at], 0, bytes);
		return at;
	}
	uint32_t at = heapSkipMessageIds(g_heapNext, bytes);
	if (at + bytes > kHeapEnd) {
		if (getenv("GW_HEAPDBG"))          // debugging: the heap is exhausted
			fprintf(stderr, "[heap] cannot allocate %u bytes (top %05X, used blocks %u, free ranges %u)\n", bytes, g_heapNext, (unsigned)g_heapUsed.size(), (unsigned)g_heapFree.size());
		return 0;
	}
	if (at > g_heapNext)
		g_heapFree[g_heapNext] = at - g_heapNext;
	g_heapNext = at + bytes;
	g_heapUsed[at] = bytes;
	::memset(&g_mem[at], 0, bytes);
	return at;
}
/** returns a block to the heap (ranges that touch are merged; the end of the heap is given back to the bump pointer) */
static void heapFree(uint32_t at) {
	std::map<uint32_t, uint32_t>::iterator u = g_heapUsed.find(at);
	if (u == g_heapUsed.end())
		return;
	uint32_t size = u->second;
	g_heapUsed.erase(u);
	std::map<uint32_t, uint32_t>::iterator n = g_heapFree.lower_bound(at);
	if (n != g_heapFree.end() && n->first == at + size) {
		size += n->second;
		n = g_heapFree.erase(n);
	}
	if (n != g_heapFree.begin()) {
		std::map<uint32_t, uint32_t>::iterator p = n;
		--p;
		if (p->first + p->second == at) {
			at = p->first;
			size += p->second;
			g_heapFree.erase(p);
		}
	}
	if (at + size == g_heapNext)
		g_heapNext = at;
	else
		g_heapFree[at] = size;
}
/** DOS memory services of the interpreted C runtime (int 21h 48h/49h): blocks of paragraphs from the same heap; a segment number must fit in 16 bits */
bool dosAllocate(uint16_t paragraphs, uint16_t &segment) {
	uint32_t at = heapAlloc((uint32_t)paragraphs * 16);
	if (!at || at >= 0xFFFF0) {
		if (at)
			heapFree(at);
		return false;
	}
	segment = (uint16_t)(at >> 4);
	return true;
}
void dosFree(uint16_t segment) {
	heapFree((uint32_t)segment << 4);
}
static uint32_t heapLinear(intptr_t p) {
	return linearOf((uint32_t)((p >> 16) & 0xFFFF), p & 0xFFFF);
}
/** kill_pointer(p): frees a fixed block */
static intptr_t host_kill_pointer(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t p = c.ptr();
	if (p)
		heapFree(heapLinear(p));
	return 0;
}
/** kill_handle(h): frees the block of a movable handle and its master slot */
static intptr_t host_kill_handle(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t h = c.ptr();
	if (!h)
		return 0;
	uint32_t slot = heapLinear(h);
	if (g_heapUsed.find(slot) == g_heapUsed.end())
		return 0;
	uint32_t bp = (uint32_t)(g_mem[slot] | (g_mem[slot + 1] << 8) | (g_mem[slot + 2] << 16) | ((uint32_t)g_mem[slot + 3] << 24));
	if (bp)
		heapFree(heapLinear((intptr_t)bp));
	heapFree(slot);
	return 0;
}
static intptr_t host_new_fixed_handle(const intptr_t *a, int) {
	uint32_t at = heapAlloc((uint32_t)(a[0] & 0xFFFF));
	return at ? farPtrFromLinear(at) : 0;
}
static intptr_t host_new_handle(const intptr_t *a, int) {
	uint32_t block = heapAlloc((uint32_t)(a[0] & 0xFFFF)), slot = heapAlloc(4);
	if (!block || !slot)
		return 0;
	intptr_t p = farPtrFromLinear(block);
	::memcpy(&g_mem[slot], &p, 0);
	g_mem[slot] = (byte)(p & 0xFF);
	g_mem[slot + 1] = (byte)((p >> 8) & 0xFF);
	g_mem[slot + 2] = (byte)((p >> 16) & 0xFF);
	g_mem[slot + 3] = (byte)((p >> 24) & 0xFF);
	return farPtrFromLinear(slot);
}
static intptr_t host_lock_handle(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	uint32_t slot = (uint32_t)((c.ptr() >> 16) & 0xFFFF) * 16 + (uint32_t)(a[0] & 0xFFFF);
	return (intptr_t)(g_mem[slot] | (g_mem[slot + 1] << 8) | (g_mem[slot + 2] << 16) | ((uint32_t)g_mem[slot + 3] << 24));
}
static intptr_t host_free_block(const intptr_t *, int) {
	{
		uint32_t largest = kHeapEnd - g_heapNext;
		for (std::map<uint32_t, uint32_t>::iterator it = g_heapFree.begin(); it != g_heapFree.end(); ++it)
			if (it->second > largest)
				largest = it->second;
		uint32_t paragraphs = largest >> 4;          // the memory manager counts in paragraphs
		return (intptr_t)(paragraphs > 0xFFFF ? 0xFFFF : paragraphs);
	}
}
/** sub_1AA0C(size) = the C library's near malloc: a block in the data segment (returns its offset, 0 when exhausted). The original grew the segment with DOS; here a bump
    allocator over the unused tail of the 64 KB data segment (linear 0xD5E00..0xD7C00) */
static uint32_t g_nearNext = 0xD5E00;
static intptr_t host_near_malloc(const intptr_t *a, int) {
	uint32_t &next = g_nearNext;
	uint32_t size = ((uint32_t)a[0] + 1) & ~1u;
	if (next + size > 0xD7C00)
		return 0;
	uint32_t at = next;
	next += size;
	return (intptr_t)(at - (uint32_t)kDataSeg * 16u);
}
#ifdef GW_GAME2
/* The handle manager of Gateway II (seg036) has the same shape as Gateway's; its original code works in 16-bit paragraphs and needs conventional memory, so the host's allocator
 * stands in for it too. Sizes are dwords here (two argument words). */
static uint32_t argDword(const intptr_t *a, int at) {
	return (uint32_t)(a[at] & 0xFFFF) | ((uint32_t)(a[at + 1] & 0xFFFF) << 16);
}
/** sub_242A4(size dword): a fixed block */
static intptr_t host_g2_new_fixed(const intptr_t *a, int) {
	uint32_t at = heapAlloc(argDword(a, 0));
	return at ? farPtrFromLinear(at) : 0;
}
/** new_handle(size dword): a movable block, the handle is the address of its pointer */
static intptr_t host_g2_new_handle(const intptr_t *a, int) {
	uint32_t block = heapAlloc(argDword(a, 0)), slot = block ? heapAlloc(4) : 0;
	if (!slot)
		return 0;
	const uint32_t p = (uint32_t)farPtrFromLinear(block);
	for (int i = 0; i < 4; i++)
		g_mem[slot + i] = (uint8_t)(p >> (8 * i));
	return farPtrFromLinear(slot);
}
/** sub_2433A(pointer, size dword): the block is freed and one of the new size is returned with the old contents */
static intptr_t host_g2_realloc(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	const intptr_t old = c.ptr();
	const uint32_t size = c.dword();
	std::vector<uint8_t> keep;
	if (old) {
		std::map<uint32_t, uint32_t>::iterator u = g_heapUsed.find(heapLinear(old));
		if (u != g_heapUsed.end())
			keep.assign(&g_mem[u->first], &g_mem[u->first] + std::min(u->second, size));
		heapFree(heapLinear(old));
	}
	const uint32_t at = heapAlloc(size);
	if (at && !keep.empty())
		::memcpy(&g_mem[at], &keep[0], keep.size());
	return at ? farPtrFromLinear(at) : 0;
}
#endif
/** the memory is as it was at the start of the program (a second program is loaded over the first one: the introduction, then the game) */
void resetHeap() {
	g_heapNext = kHeapStart;
	g_heapFree.clear();
	g_heapUsed.clear();
	g_nearNext = 0xD5E00;
}
/** init_graphics(mode): the data part of the original (video hardware detection and mode switching are skipped): the geometry words of the video mode out of the mode
 *  tables at DS:12F8.. (width, height, ..) and the colour words, as `init_graphics` stores them. Mode 0 is the one Gateway selects for the graphics layout. */
static intptr_t host_init_graphics(const intptr_t *a, int) {
	uint32_t m = (uint32_t)a[0] & 0xFFFF;
	if (m > 4)
		return 0;
	const uint32_t ds = (uint32_t)kDataSeg * 16u;
	auto rdw = [&](uint32_t at) { return (uint16_t)(g_mem[at] | (g_mem[at + 1] << 8)); };
	auto wrw = [&](uint32_t at, uint32_t v) { g_mem[at] = (uint8_t)v; g_mem[at + 1] = (uint8_t)(v >> 8); };
	wrw(0xC8EEE, m);
	uint32_t w = rdw(ds + 0x12F8 + 2 * m), h = rdw(ds + 0x1302 + 2 * m), h80 = rdw(ds + 0x130C + 2 * m), h82 = rdw(ds + 0x1316 + 2 * m);
	wrw(0x4DA7A, w);
	wrw(0x4DA7E, h);
	wrw(0x4DA80, h80);
	wrw(0x4DA82, h82);
	uint32_t cell = h82 ? (h + 1) / h82 : 8;
	wrw(0x4DA78, cell);
	wrw(0x4DA84, cell / 2);
	wrw(0x4DA86, rdw(ds + 0x1320 + 2 * m));
	static const uint16_t kColours[3][5] = {{0, 0, 1, 1, 1}, {0xF, 2, 1, 0, 0xF}, {0, 2, 1, 0xFF, 0xFF}};
	const uint16_t *c = kColours[m == 0 ? 0 : (m == 3 ? 2 : 1)];
	wrw(0x4DA88, c[0]);
	wrw(0x4DA8A, c[1]);
	wrw(0x4DA8C, c[2]);
	wrw(0x4DA8E, c[3]);
	wrw(0x4DA90, c[4]);
	wrw(0xD215E, c[4]);
	wrw(0xD215C, c[4]);
	wrw(0xD215A, 0);
	wrw(0xC91FC, 0);
	return 1;
}
static intptr_t host_return_zero(const intptr_t *, int) {
	return 0;
}
static intptr_t host_return_one(const intptr_t *, int) {
	return 1;
}

/** sprintf(buffer, format, args...): both pointers far; returns the length */
static intptr_t host_sprintf(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t dst = c.ptr();
	std::string fmt = textOf(c.ptr());
	std::string t = formatText(fmt, c);
	static const bool dbg = getenv("GW_FMTDBG") != 0;      // debugging: every formatted string
	if (dbg)
		fprintf(stderr, "[fmt] '%s' -> '%s'\n", fmt.c_str(), t.c_str());
	::memcpy(resolve(dst), t.c_str(), t.size() + 1);
	return (intptr_t)t.size();
}

/** vsprintf(buffer, format, arglist): the arguments are the words behind the far pointer `arglist` (the caller's frame: `&arg` of a variadic function) */
static intptr_t host_vsprintf(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t dst = c.ptr();
	std::string fmt = textOf(c.ptr());
	const uint8_t *va = resolve(c.ptr());
	intptr_t words[24];
	for (int i = 0; i < 24; i++)
		words[i] = (intptr_t)(uint16_t)(va[2 * i] | (va[2 * i + 1] << 8));
	ArgCursor vc(words, 24);
	std::string t = formatText(fmt, vc);
	::memcpy(resolve(dst), t.c_str(), t.size() + 1);
	return (intptr_t)t.size();
}

/** printf(format, args...): the format is a far pointer; formatted like TextWindow_add into the output */
static intptr_t host_printf(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	std::string fmt = textOf(c.ptr());
	std::string t = formatText(fmt, c);
	if (!g_noOut) g_out += t;
	if (g_trace)
		fprintf(stderr, "[printf] %s", t.c_str());
	return 0;
}

static int g_setjmpValue = 0;
void setNextSetjmp(int code) {
	g_setjmpValue = code;
}
static intptr_t host_setjmp(const intptr_t *, int) {
	int v = g_setjmpValue;
	g_setjmpValue = 0;
	return v;
}
static intptr_t host_longjmp(const intptr_t *a, int n) {
	LongJmp j;
	j.code = n >= 3 ? (int)(a[2] & 0xFFFF) : 1;
	if (j.code == 0)
		j.code = 1;
	throw j;
}
static intptr_t host_noop_startup(const intptr_t *, int) {
	return 0;
}

#ifndef GW_GAME2
/** The two RTLink overlay thunks whose targets the listing has no function for (the code is in the image; docs/roadmap.md): the call goes to the routine itself.
 *  0x69F13 (the restore command: restore_game(2), returns 1) is a generated function; 0x69EDA (the restart command) is written out here:
 *      if (Dialog_prompt(message 0x27, "Restart", "Cancel")) Game_refuseRestart(); else TextWindow_add(message 0x28);  return 1;
 *  (the segment word 0xF000 of a far pointer marks a message id, see textOf) */
static intptr_t farCall(uint32_t ea, const intptr_t *args, int n) {
	return callIndirectImpl((intptr_t)((((ea >> 4) & 0xFFFF) << 16) | (ea & 0xF)), args, n);
}
static intptr_t host_thunk_restore(const intptr_t *a, int n) {
	return farCall(0x69F13, a, n);
}
static intptr_t host_thunk_restart(const intptr_t *, int) {
	const intptr_t prompt[6] = {0x27, 0xF000, 0x453E, kDataSeg, 0x4537, kDataSeg};
	if (farCall(0x29EB9, prompt, 6) & 0xFFFF) {          // Dialog_prompt
		farCall(0x1057E, 0, 0);                              // Game_refuseRestart
	} else {
		const intptr_t message[2] = {0x28, 0xF000};
		farCall(0x29A29, message, 2);                        // TextWindow_add
	}
	return 1;
}
#endif

/** TextWindow_addChar(c) / TextWindow_addDirect(text far, window): the window's own formatting (word wrap, MORE prompts, fonts) is not reproduced; the text goes to the output */
static intptr_t host_TextWindow_addChar(const intptr_t *a, int) {
	if (!g_noOut) g_out += (char)(a[0] & 0xFF);
	return 0;
}
static intptr_t host_TextWindow_addDirect(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	c.word();                       // the window number comes first (cdecl: the last pushed argument is the first parameter)
	if (!g_noOut) g_out += textOf(c.ptr());
	return 0;
}

/** seg215:0000 (called through a table): `cmp byte_CED1E, 1 / sbb ax, ax / neg ax` = 1 when the byte is 0 */
static intptr_t host_indirect_A3E20(const intptr_t *, int) {
	return g_mem[0xCED1E] == 0 ? 1 : 0;
}

/** Image_clearFrames(images far, count): clears the first byte (the "loaded" flag) of `count` Image records of 0x8C bytes */
static intptr_t host_Image_clearFrames(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	uint8_t *p = resolve(c.ptr());
	int count = (int16_t)c.word();
	for (int i = 0; i < count; i++)
		p[i * 0x8C] = 0;
	return 0;
}

void installHost() {
	registerHost("TextWindow_addChar", host_TextWindow_addChar);
	registerHost("TextWindow_addDirect", host_TextWindow_addDirect);
	registerHost("Image_clearFrames", host_Image_clearFrames);
	registerHost("indirect@A3E20", host_indirect_A3E20);
	registerHost("_setjmp", host_setjmp);
	registerHost("_longjmp", host_longjmp);
#ifdef GW_GAME2
	registerHost("thunk_sub_601C8", host_noop_startup);
#else
	registerHost("thunk_gatemain_start", host_noop_startup);
	registerHost("thunk_0x69f13", host_thunk_restore);
	registerHost("thunk_0x69eda", host_thunk_restart);
	registerHost("indirect@69EDA", host_thunk_restart);          // (the thunk reached through a pointer: the verb table jumps to the code behind it)
#endif
	registerHost("_printf", host_printf);
	registerHost("_sprintf", host_sprintf);
	registerHost("sprintf", host_sprintf);
	registerHost("_vsprintf", host_vsprintf);
	registerHost("printf", host_printf);
	registerHost("get_max_memory", host_get_max_memory);
#ifndef GW_GAME2          // (Gateway's handle manager is replaced by the host's allocator; Gateway II runs its original one in the interpreter)
	registerHost("init_memory", host_return_zero);
	registerHost("new_fixed_handle", host_new_fixed_handle);
	registerHost("new_fixed_handle_", host_new_fixed_handle);
	registerHost("new_handle", host_new_handle);
	registerHost("lock_handle", host_lock_handle);
	registerHost("unlock_handle", host_return_zero);
	registerHost("delete_handle", host_return_zero);
#endif
	// graphics, sound and hardware probes: the port is text only (see docs/playable-plan.md); they report "nothing there"
	registerHost("Stream_selectHandler", host_return_zero);
	registerHost("nullsub_2", host_return_zero);
	registerHost("scene_update", host_return_zero);
	registerHost("thunk_scene_update", host_return_zero);
	if (!soundEnabled()) {
		registerHost("sub_1CE20", host_return_zero);          // (the sound hardware is not emulated: the AdLib detection fails)
		registerHost("Sound_setTimerRate", host_return_zero);
		registerHost("sub_1CC58", host_return_zero);
		registerHost("sub_1CCB5", host_return_zero);
	} else {
		soundInstallHost();
	}
	registerHost("sub_2D83B", host_return_zero);
	registerHost("rtlink_check_filenames2", host_return_zero);
	registerHost("rtlink_thunk", host_return_zero);
	registerHost("sub_2AA24", host_return_zero);
	registerHost("rtlink_check_filenames", host_return_zero);
#ifndef GW_GAME2
	registerHost("kill_handle", host_kill_handle);
	registerHost("kill_pointer", host_kill_pointer);
#endif
	registerHost("sub_1AA0C", host_near_malloc);
#ifndef GW_GAME2
	registerHost("get_largest_free_block_1", host_free_block);
	registerHost("get_largest_free_block_2", host_free_block);
	registerHost("compact_memory", host_return_zero);
	registerHost("memmgr_info", host_return_zero);
#endif
#ifdef GW_GAME2
	registerHost("sub_1A5AE", host_sprintf);
	registerHost("sub_1A664", host_vsprintf);
	registerHost("_printf", host_printf);
	registerHost("sub_232E6", host_return_zero);          // init_memory
	registerHost("sub_2427E", host_new_fixed_handle);     // new_fixed_handle(word size)
	registerHost("sub_242A4", host_g2_new_fixed);
	registerHost("sub_2433A", host_g2_realloc);
	registerHost("new_handle", host_g2_new_handle);
	registerHost("lock_handle", host_lock_handle);
	registerHost("unlock_handle", host_return_zero);
	registerHost("delete_handle", host_return_zero);
	registerHost("kill_handle", host_kill_handle);
	registerHost("kill_pointer", host_kill_pointer);
	registerHost("sub_24292", host_kill_pointer);
	registerHost("compact_memory", host_return_zero);
	registerHost("sub_24408", host_free_block);           // the largest free block, in paragraphs
	registerHost("get_largest_free_block_2", host_free_block);
#endif
	registerHost("allocate_mem", host_allocate_mem);
#ifndef GW_GAME2          // (hand written for Gateway; Gateway II runs its own)
	registerHost("get_message", host_get_message);
#endif
	installIO();
#ifndef GW_GAME2          // (hand written for Gateway; Gateway II runs its own)
	registerHost("TextWindow_add", host_TextWindow_add);
#endif
#ifndef GW_GAME2
	registerHost("Logic_call", host_Logic_call);
	registerHost("sub_5FC4A", host_sub_5FC4A);
	registerHost("Logics_savedLogicHandler", host_Logics_savedLogicHandler);
	registerHost("sub_12497", host_sub_12497);
#endif
}

} // namespace GW
