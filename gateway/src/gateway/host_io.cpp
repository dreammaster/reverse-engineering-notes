/* Host implementation of the C library / DOS level functions the original program calls: files, strings, memory blocks, time.
 * Pointer arguments of the generated code arrive either as one merged far pointer (segment << 16 | offset) or as two words (offset, segment): see ArgCursor.
 */
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <vector>

#include "common/files.h"
#include "gateway/host.h"
#include "gateway/rt.h"

namespace GW {

struct ArgCursor {
	const intptr_t *a;
	int n, i;
	ArgCursor(const intptr_t *args, int nargs) : a(args), n(nargs), i(0) {}
	intptr_t word() { return i < n ? a[i++] : 0; }
	/** a far pointer: merged (value >= 0x10000) or the two words offset, segment */
	intptr_t ptr() {
		intptr_t v = word();
		if ((uint64_t)v >= 0x10000 || i >= n)
			return v;
		intptr_t hiw = word();
		return (intptr_t)(((uint32_t)(hiw & 0xFFFF) << 16) | (uint32_t)(v & 0xFFFF));
	}
	/** a 32-bit value: merged or two words (low, high) */
	intptr_t dword() {
		intptr_t v = word();
		if ((uint64_t)v >= 0x10000 || i >= n)
			return v;
		intptr_t hiw = word();
		return (intptr_t)(((uint32_t)(hiw & 0xFFFF) << 16) | (uint32_t)(v & 0xFFFF));
	}
};

static Common::GameFiles g_files;
static std::string g_gameFolder;

void setGameFolder(const std::string &folder) {
	g_gameFolder = folder;
	g_files.setFolder(folder);
}

struct OpenFile {
	bool used, writing;
	Common::Bytes data;
	size_t pos;
	std::string name;
};
static std::vector<OpenFile> g_open(1);       // slot 0 unused
static const uint32_t kFileSeg = 0xFFF0;      // FILE pointers: kFileSeg << 16 | slot

static intptr_t fileHandle(size_t slot) {
	return (intptr_t)((kFileSeg << 16) | (uint32_t)slot);
}
static OpenFile *fileOf(intptr_t p) {
	if (((p >> 16) & 0xFFFF) != kFileSeg)
		return 0;
	size_t slot = (size_t)(p & 0xFFFF);
	return slot > 0 && slot < g_open.size() && g_open[slot].used ? &g_open[slot] : 0;
}
static std::string cstr(intptr_t p) {
	return p ? std::string((const char *)resolve(p)) : std::string();
}

static intptr_t io_fopen(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	std::string name = cstr(c.ptr()), mode = cstr(c.ptr());
	OpenFile f;
	f.used = true;
	f.pos = 0;
	f.name = name;
	f.writing = mode.find('w') != std::string::npos || mode.find('a') != std::string::npos;
	if (!f.writing) {
		if (!g_files.load(name, f.data))
			return 0;
	}
	for (size_t i = 1; i < g_open.size(); i++)
		if (!g_open[i].used) {
			g_open[i] = f;
			return fileHandle(i);
		}
	g_open.push_back(f);
	return fileHandle(g_open.size() - 1);
}
static intptr_t io_fclose(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	OpenFile *f = fileOf(c.ptr());
	if (!f)
		return -1;
	if (f->writing)
		g_files.save(f->name, f->data);
	f->used = false;
	f->data.clear();
	return 0;
}
static intptr_t io_fread(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t buf = c.ptr();
	intptr_t size = c.word(), count = c.word();
	OpenFile *f = fileOf(c.ptr());
	if (!f || size <= 0)
		return 0;
	size_t want = (size_t)(size & 0xFFFF) * (size_t)(count & 0xFFFF);
	size_t have = f->pos < f->data.size() ? f->data.size() - f->pos : 0;
	size_t got = want < have ? want : have;
	size_t items = got / (size & 0xFFFF);
	got = items * (size & 0xFFFF);
	if (got)
		::memcpy(resolve(buf), &f->data[f->pos], got);
	f->pos += got;
	return (intptr_t)items;
}
static intptr_t io_fwrite(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t buf = c.ptr();
	intptr_t size = c.word(), count = c.word();
	OpenFile *f = fileOf(c.ptr());
	if (!f)
		return 0;
	size_t bytes = (size_t)(size & 0xFFFF) * (size_t)(count & 0xFFFF);
	const byte *src = resolve(buf);
	if (f->pos + bytes > f->data.size())
		f->data.resize(f->pos + bytes);
	if (bytes)
		::memcpy(&f->data[f->pos], src, bytes);
	f->pos += bytes;
	return count;
}
static intptr_t io_fseek(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	OpenFile *f = fileOf(c.ptr());
	intptr_t off = c.dword(), whence = c.word();
	if (!f)
		return -1;
	long base = whence == 1 ? (long)f->pos : whence == 2 ? (long)f->data.size() : 0;
	long at = base + (long)(int32_t)off;
	if (at < 0)
		return -1;
	f->pos = (size_t)at;
	return 0;
}
static intptr_t io_ftell(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	OpenFile *f = fileOf(c.ptr());
	return f ? (intptr_t)f->pos : -1;
}

static intptr_t io_strlen(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	return (intptr_t)strlen((const char *)resolve(c.ptr()));
}
static intptr_t io_strcpy(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t d = c.ptr(), s = c.ptr();
	strcpy((char *)resolve(d), (const char *)resolve(s));
	return d;
}
static intptr_t io_strcat(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t d = c.ptr(), s = c.ptr();
	strcat((char *)resolve(d), (const char *)resolve(s));
	return d;
}
static intptr_t io_strcmp(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t x = c.ptr(), y = c.ptr();
	return (intptr_t)strcmp((const char *)resolve(x), (const char *)resolve(y));
}
static intptr_t io_strncmp(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t x = c.ptr(), y = c.ptr();
	intptr_t len = c.word();
	return (intptr_t)strncmp((const char *)resolve(x), (const char *)resolve(y), (size_t)(len & 0xFFFF));
}
static intptr_t io_strncpy(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t d = c.ptr(), s = c.ptr();
	intptr_t len = c.word();
	strncpy((char *)resolve(d), (const char *)resolve(s), (size_t)(len & 0xFFFF));
	return d;
}
static intptr_t io_memset(const intptr_t *a, int n) {      // _memset(dest far, value, count)
	ArgCursor c(a, n);
	intptr_t d = c.ptr(), v = c.word(), len = c.word();
	::memset(resolve(d), (int)(v & 0xFF), (size_t)(len & 0xFFFF));
	return d;
}
static intptr_t io_memmove(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t d = c.ptr(), s = c.ptr();
	intptr_t len = c.word();
	memmove(resolve(d), resolve(s), (size_t)(len & 0xFFFF));
	return d;
}
static intptr_t io_rand(const intptr_t *, int) {
	return rand() & 0x7FFF;
}
static intptr_t io_nop(const intptr_t *, int) {
	return 0;
}
static intptr_t io_time(const intptr_t *, int) {
	return (intptr_t)time(0);
}

/* ---- keyboard: the commands come from a script (one line = the characters typed followed by Enter, `{SPACE}` and `{F4}` for special keys) */
static std::vector<uint16_t> g_keys;
static size_t g_keyPos = 0;
static unsigned g_idlePolls = 0;

void setKeyScript(const std::string &text) {
	g_keys.clear();
	g_keyPos = 0;
	size_t i = 0;
	while (i < text.size()) {
		size_t e = text.find('\n', i);
		if (e == std::string::npos)
			e = text.size();
		std::string line = text.substr(i, e - i);
		i = e + 1;
		while (!line.empty() && (line[line.size() - 1] == '\r'))
			line.erase(line.size() - 1);
		if (!line.empty() && line[0] == '#')
			continue;
		bool enter = true;
		if (line.size() >= 9 && line.compare(line.size() - 9, 9, "{NOENTER}") == 0) {
			enter = false;
			line.erase(line.size() - 9);
		}
		for (size_t k = 0; k < line.size(); k++) {
			if (line.compare(k, 7, "{SPACE}") == 0) {
				g_keys.push_back(0x3920);
				k += 6;
			} else if (line.compare(k, 4, "{F4}") == 0) {
				g_keys.push_back(0x3E00);
				k += 3;
			} else if (line.compare(k, 5, "{ESC}") == 0) {
				g_keys.push_back(0x011B);
				k += 4;
			} else {
				g_keys.push_back((uint16_t)(unsigned char)line[k]);
			}
		}
		if (enter)
			g_keys.push_back(0x1C0D);
	}
}

/** the script ran out and the game wants another key: the run is over */
static void inputExhausted() {
	hostReport();
	exit(0);
}

/** next key as ax of INT 16h (scan code << 8 | ascii); remove = false only looks */
static intptr_t nextKey(bool remove, bool blocking) {
	if (g_keyPos >= g_keys.size()) {
		if (blocking || ++g_idlePolls > 20000)
			inputExhausted();
		return 0;
	}
	g_idlePolls = 0;
	uint16_t k = g_keys[g_keyPos];
	if (remove)
		g_keyPos++;
	return k;
}

static intptr_t io_bios_keybrd(const intptr_t *a, int) {
	intptr_t cmd = a[0] & 0xFF;
	if (cmd == 1)
		return nextKey(false, false);
	return nextKey(true, true);
}

/** _int86(intno, in regs, out regs): REGS = ax, bx, cx, dx, si, di, cflag */
static intptr_t io_int86(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t intno = c.word() & 0xFF;
	uint16_t *in = (uint16_t *)resolve(c.ptr());
	uint16_t *out = (uint16_t *)resolve(c.ptr());
	uint16_t ax = in[0];
	if (out != in)
		::memcpy(out, in, 14);
	if (intno == 0x21) {
		unsigned ah = ax >> 8;
		if (ah == 0x07 || ah == 0x08 || ah == 0x01) {          // read a key without echo: al = ascii, or 0 and the scan code on the next call
			static uint16_t pending = 0;
			uint16_t k;
			if (pending) {
				k = pending;
				pending = 0;
			} else {
				k = (uint16_t)nextKey(true, true);
				if ((k & 0xFF) == 0) {
					pending = (uint16_t)(k >> 8);
					k = 0;
				}
			}
			out[0] = (uint16_t)(k & 0xFF);
		} else if (ah == 0x0C) {                                   // flush the keyboard buffer (the script keeps its keys)
			out[0] = (uint16_t)(ax & 0xFF);
		} else if (ah == 0x30) {
			out[0] = 5;
		}
	} else if (intno == 0x16) {
		out[0] = (uint16_t)nextKey((ax >> 8) == 0, (ax >> 8) == 0);
	}
	return out[0];
}

/** get_keypress(): a key from the keyboard: the ascii code, or the scan code + 0x100 for extended keys (what the original builds from DOS function 7) */
static intptr_t io_get_keypress(const intptr_t *, int) {
	uint16_t k = (uint16_t)nextKey(true, true);
	return (k & 0xFF) ? (intptr_t)(k & 0xFF) : (intptr_t)((k >> 8) | 0x100);
}

static intptr_t io_atoi(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	return (intptr_t)atoi((const char *)resolve(c.ptr()));
}
static intptr_t io_exit(const intptr_t *a, int) {
	hostReport();
	exit((int)a[0]);
}
static intptr_t io_fixed_zero(const intptr_t *, int) {
	return 0;
}

void installIO() {
	registerHost("__bios_keybrd", io_bios_keybrd);
	registerHost("_int86", io_int86);
	registerHost("get_keypress", io_get_keypress);
	registerHost("atoi_0", io_atoi);
	registerHost("atoi", io_atoi);
	registerHost("exit", io_exit);
	registerHost("__dos_getvect", io_fixed_zero);
	registerHost("__dos_setvect", io_fixed_zero);
	registerHost("_fopen", io_fopen);
	registerHost("_fclose", io_fclose);
	registerHost("_fread", io_fread);
	registerHost("_fwrite", io_fwrite);
	registerHost("_fseek", io_fseek);
	registerHost("_ftell", io_ftell);
	registerHost("strlen", io_strlen);
	registerHost("strcpy", io_strcpy);
	registerHost("strcat", io_strcat);
	registerHost("_strcmp", io_strcmp);
	registerHost("_strncmp", io_strncmp);
	registerHost("_strncpy", io_strncpy);
	registerHost("_memset", io_memset);
	registerHost("_memmove", io_memmove);
	registerHost("_rand", io_rand);
	registerHost("_chkstk", io_nop);
	registerHost("_time", io_time);
	registerHost("_clock", io_time);
}

} // namespace GW
