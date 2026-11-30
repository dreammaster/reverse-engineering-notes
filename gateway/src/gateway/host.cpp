/* Host implementation of the non-generated functions (see host.h). Compiled together with the generated code: it includes its symbol tables. */
#include "gateway/host.h"

#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <map>

#include "gateway/rt.h"
#include "segments.inc"
#include "symbols.inc"
#include "protos.inc"

namespace GW {

uint8_t g_mem[kImageSize];
uint32_t g_sp = 0x8000;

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
void hostReport() {
	fputs(g_out.c_str(), stdout);
	fflush(stdout);
	for (std::set<std::string>::const_iterator it = missing().begin(); it != missing().end(); ++it)
		fprintf(stderr, "[host] never implemented: %s\n", it->c_str());
}
void setHostTrace(bool on) {
	g_trace = on;
}

static unsigned long g_calls = 0;
static unsigned long g_traceLeft = 400;
intptr_t hostCall(const char *name, const intptr_t *args, int nargs) {
	static unsigned long limit = getenv("GW_MAXCALLS") ? strtoul(getenv("GW_MAXCALLS"), 0, 10) : 5000000UL;
	if (++g_calls > limit) {
		fprintf(stderr, "[host] call limit reached (last: %s)\n", name);
		hostReport();
		exit(3);
	}
	if (g_trace && g_traceLeft == 0)
		g_trace = false;
	if (g_trace)
		g_traceLeft--;
	std::map<std::string, HostFn>::iterator it = registry().find(name);
	if (it == registry().end()) {
		if (missing().insert(name).second && g_trace)
			fprintf(stderr, "[host] unimplemented: %s (%d args)\n", name, nargs);
		return 0;
	}
	if (g_trace)
		fprintf(stderr, "[host] %s(%d args)\n", name, nargs);
	return it->second(args, nargs);
}

typedef intptr_t (*GenFn)(intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t);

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
			intptr_t a[12] = {0};
			for (int i = 0; i < nargs && i < 12; i++)
				a[i] = args[i];
			if (g_trace)
				fprintf(stderr, "[call] %s\n", e->name);
			return ((GenFn)e->fn)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11]);
		}
	char name[32];
	snprintf(name, sizeof name, "indirect@%05X", ea);
	return hostCall(name, args, nargs);
}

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
	return callIndirect(fp, arg);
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

/** TextWindow_add(text, args...) (0x29A29): printf style formatting of a message id / far string; the arguments are the stack words that follow */
static intptr_t host_TextWindow_add(const intptr_t *a, int n) {
	std::string fmt = textOf(a[0]), out;
	int next = 1;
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
		bool longArg = false;
		while (i < fmt.size() && strchr("hlLFN", fmt[i])) {
			if (fmt[i] == 'l' || fmt[i] == 'L')
				longArg = true;
			i++;
		}
		if (i >= fmt.size())
			break;
		char c = fmt[i];
		char buf[256];
		intptr_t v = next < n ? a[next] : 0;
		switch (c) {
		case '%':
			out += '%';
			break;
		case 'd':
		case 'i':
			next++;
			snprintf(buf, sizeof buf, (spec + (longArg ? "ld" : "d")).c_str(), longArg ? (long)(int32_t)v : (long)(int16_t)v);
			out += buf;
			break;
		case 'u':
		case 'x':
		case 'X':
		case 'o':
			next++;
			snprintf(buf, sizeof buf, (spec + "l" + c).c_str(), longArg ? (unsigned long)(uint32_t)v : (unsigned long)(uint16_t)v);
			out += buf;
			break;
		case 'c':
			next++;
			out += (char)v;
			break;
		case 's': {
			intptr_t p = v;
			if ((uint64_t)v < 0x10000 && next + 1 < n) {      // the two words of a far pointer, offset first
				p = (intptr_t)(((uint32_t)(a[next + 1] & 0xFFFF) << 16) | (uint32_t)(v & 0xFFFF));
				next++;
			}
			next++;
			std::string s = textOf(p);
			snprintf(buf, sizeof buf, (spec + "s").c_str(), "");
			out += s;
			break;
		}
		default:
			out += spec + c;
		}
	}
	g_out += out;
	return 0;
}

/** get_message(id or far pointer): the text as a far pointer; message ids are decoded into a cache area of the image */
static intptr_t host_get_message(const intptr_t *a, int n) {
	intptr_t v = a[0];
	if (n >= 2 && (uint64_t)v < 0x10000)
		v = (intptr_t)(((uint32_t)(a[1] & 0xFFFF) << 16) | (uint32_t)(v & 0xFFFF));
	uint32_t hiw = ((uint32_t)(v >> 16)) & 0xFFFF;
	if (!(hiw >= 0xF000 && hiw <= 0xF0FF))
		return v;
	static uint32_t cacheAt = 0;
	const uint32_t base = 0x109000, size = 0x6000;
	std::string s = textOf(v);
	if (cacheAt + s.size() + 1 > size)
		cacheAt = 0;
	::memcpy(&g_mem[base + cacheAt], s.c_str(), s.size() + 1);
	intptr_t p = farPtr((uint16_t)((base + cacheAt) >> 4), (intptr_t)((base + cacheAt) & 15));
	cacheAt += (uint32_t)s.size() + 1;
	return p;
}

/* DOS memory: one heap block of 128 KB at 0xE8000..0x107FFF, handed out in paragraphs */
static uint32_t g_heapNext = 0xE8000;
static intptr_t host_get_max_memory(const intptr_t *, int) {
	return 0x20000;
}
static intptr_t host_allocate_mem(const intptr_t *a, int n) {
	uint32_t size = (uint32_t)(a[0] & 0xFFFF) | (n > 1 ? ((uint32_t)(a[1] & 0xFFFF) << 16) : 0);
	uint32_t at = g_heapNext;
	if (at + size > 0x108000)
		return 0;
	g_heapNext = (at + size + 15) & ~15u;
	return farPtr((uint16_t)(at >> 4), (intptr_t)(at & 15));
}
static intptr_t host_return_one(const intptr_t *, int) {
	return 1;
}

void installHost() {
	registerHost("get_max_memory", host_get_max_memory);
	registerHost("allocate_mem", host_allocate_mem);
	registerHost("init_graphics", host_return_one);
	registerHost("get_message", host_get_message);
	installIO();
	registerHost("TextWindow_add", host_TextWindow_add);
	registerHost("Logic_call", host_Logic_call);
	registerHost("sub_12497", host_sub_12497);
}

} // namespace GW
