/* Host implementation of the C library / DOS level functions the original program calls: files, strings, memory blocks, time.
 * Pointer arguments of the generated code arrive either as one merged far pointer (segment << 16 | offset) or as two words (offset, segment): see ArgCursor.
 */
#include "gateway/cpu86.h"
#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstring>
#include <dirent.h>
#include <map>
#include <sys/stat.h>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <vector>

#include "common/files.h"
#include "gateway/host.h"
#include "gateway/args.h"
#include "gateway/rt.h"
#include "gateway/sound.h"

namespace GW {

static Common::GameFiles g_files;
static std::string g_gameFolder;

void setGameFolder(const std::string &folder) {
	g_gameFolder = folder;
	g_files.setFolder(folder);
}

/** The name of a file of the game folder: Gateway II asks for "C:\NAME", the folder part means nothing here */
static std::string gameName(const std::string &name) {
#ifdef GW_GAME2
	size_t at = name.find_last_of("\\/:");
	return at == std::string::npos ? name : name.substr(at + 1);
#else
	return name;
#endif
}

struct OpenFile {
	bool used, writing;
	Common::Bytes data;
	size_t pos;
	std::string name;
};
static std::vector<OpenFile> g_open(1);       // slot 0 unused
/* Open files are entries of the C library's FILE table _iob (12 bytes each from DS:0x3554, entries 5..19 for files the program opens). The generated
 * code keeps a FILE far pointer in two words and sometimes loses the segment, so the offset alone identifies the file. */
static const uint32_t kIobOffset = 0x3554, kIobSize = 12;
static const size_t kFirstSlot = 5, kNumSlots = 20;

static intptr_t fileHandle(size_t slot) {
	uint32_t off = kIobOffset + (uint32_t)slot * kIobSize;
	::memset(&g_mem[(uint32_t)kDataSeg * 16 + off], 0, kIobSize);
	return farPtr(kDataSeg, (intptr_t)off);
}
static OpenFile *fileOf(intptr_t p) {
	uint32_t off = (uint32_t)(p & 0xFFFF);
	if (off < kIobOffset || (off - kIobOffset) % kIobSize)
		return 0;
	size_t slot = (off - kIobOffset) / kIobSize;
	return slot >= kFirstSlot && slot < kNumSlots && slot < g_open.size() && g_open[slot].used ? &g_open[slot] : 0;
}
static intptr_t addFile(const OpenFile &f) {
	if (g_open.size() < kNumSlots)
		g_open.resize(kNumSlots);
	for (size_t i = kFirstSlot; i < kNumSlots; i++)
		if (!g_open[i].used) {
			g_open[i] = f;
			return fileHandle(i);
		}
	return 0;
}
static std::string cstr(intptr_t p) {
	return p ? std::string((const char *)resolve(p)) : std::string();
}

static intptr_t io_fopen(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	std::string name = gameName(cstr(c.ptr())), mode = cstr(c.ptr());
	if (getenv("GW_FILEDBG"))
		fprintf(stderr, "[fopen] %s (%s)\n", name.c_str(), mode.c_str());
	OpenFile f;
	f.used = true;
	f.pos = 0;
	f.name = name;
	f.writing = mode.find('w') != std::string::npos || mode.find('a') != std::string::npos;
	if (!f.writing) {
		if (!g_files.load(name, f.data) && !g_files.loadSaved(name, f.data))      // (saved games are created after the folder was scanned)
			return 0;
	}
	return addFile(f);
}
/** __filbuf(FILE far *): getc found the buffer empty: return the next byte or -1 */
static intptr_t io_filbuf(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	OpenFile *f = fileOf(c.ptr());
	if (!f || f->pos >= f->data.size())
		return 0xFFFF;
	return f->data[f->pos++];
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

static intptr_t io_fputc(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t ch = c.word();
	OpenFile *f = fileOf(c.ptr());
	if (!f)
		return -1;
	if (f->pos >= f->data.size())
		f->data.resize(f->pos + 1);
	f->data[f->pos++] = (byte)ch;
	return ch & 0xFF;
}
static intptr_t io_fgetc(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	OpenFile *f = fileOf(c.ptr());
	if (!f || f->pos >= f->data.size())
		return -1;
	return f->data[f->pos++];
}

/* low level handles (_open / _read / _close / _lseek): small integers mapped to the same file table */
static const int kFdBase = 5;
static OpenFile *fdOf(intptr_t fd) {
	size_t slot = (size_t)(fd & 0xFFFF) - kFdBase;
	return slot > 0 && slot < g_open.size() && g_open[slot].used ? &g_open[slot] : 0;
}
static intptr_t io_open(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t name = c.ptr();
	intptr_t flags = c.word();
	intptr_t args[3];
	args[0] = name;
	static const char *modeR = "rb", *modeW = "wb";
	(void)modeR;
	(void)modeW;
	OpenFile f;
	f.used = true;
	f.pos = 0;
	f.name = gameName(cstr(name));
	f.writing = (flags & 3) != 0;
	if (getenv("GW_FILEDBG"))
		fprintf(stderr, "[open] %s\n", f.name.c_str());
	if (!f.writing && !g_files.load(f.name, f.data))
		return -1;
	(void)args;
	for (size_t i = 1; i < g_open.size(); i++)
		if (!g_open[i].used) {
			g_open[i] = f;
			return (intptr_t)(i + kFdBase);
		}
	g_open.push_back(f);
	return (intptr_t)(g_open.size() - 1 + kFdBase);
}
/** open_file(name far, flags) = DOS open (3Dh) / create (3Ch when bit 7 is set): the handle, 0 on failure */
static intptr_t io_close(const intptr_t *a, int n);
static intptr_t io_read(const intptr_t *a, int n);
static intptr_t io_write(const intptr_t *a, int n);
static intptr_t io_lseek(const intptr_t *a, int n);
/* DOS level file helpers of the original (int 21h wrappers that cannot be decompiled): handle, buffer far pointer, byte count; 0 = error */
static intptr_t io_file_read(const intptr_t *a, int n) {
	intptr_t r = io_read(a, n);
	return r < 0 ? 0 : r;
}
static intptr_t io_file_write(const intptr_t *a, int n) {
	intptr_t r = io_write(a, n);
	return r < 0 ? 0 : r;
}
static intptr_t io_file_close(const intptr_t *a, int n) {
	return io_close(a, n);
}
#ifdef GW_GAME2
/** "fseek" of Gateway II's disassembly is the DOS seek wrapper (handle, origin, offset low, offset high): 0, or -1 on error */
static intptr_t io_dos_seek(const intptr_t *a, int) {
	intptr_t b[4] = {a[0], a[2], a[3], a[1] & 0xFF};
	return io_lseek(b, 4) < 0 ? 0xFFFF : 0;
}
#endif
/** sub_21B54(handle): the current position as a 32 bit value (dx:ax), -1 on error */
static intptr_t io_file_tell(const intptr_t *a, int) {
	intptr_t b[4] = {a[0], 0, 0, 1};
	return io_lseek(b, 4);
}
static intptr_t io_open_file(const intptr_t *a, int n) {
	intptr_t b[4] = {a[0], n > 1 ? a[1] : 0, (n > 2 && (a[2] & 0x80)) ? 1 : (n > 2 ? (a[2] & 3) : 0), 0};
	intptr_t h = io_open(b, 3);
	return h < 0 ? 0 : h;
}
/** __dos_findfirst(name, attributes, dta) / __dos_findnext(dta): the files of the game folder that match the pattern (the folder of the pattern is ignored), one find_t
 * per call: 21 reserved bytes, attribute (byte), time, date (words), size (dword), name (13 bytes). 0 = found, 2 = no (more) files. */
static std::vector<std::string> g_found;
static size_t g_foundPos = 0;
static bool wildcardMatch(const char *pat, const char *name) {
	for (; *pat; pat++, name++) {
		if (*pat == '*') {
			while (pat[1] == '*')
				pat++;
			for (const char *n = name;; n++) {
				if (wildcardMatch(pat + 1, n))
					return true;
				if (!*n)
					return false;
			}
		}
		if (!*name || (*pat != '?' && toupper((unsigned char)*pat) != toupper((unsigned char)*name)))
			return false;
	}
	return *name == 0;
}
static intptr_t findFill(uint8_t *dta) {
	if (g_foundPos >= g_found.size())
		return 2;
	const std::string &name = g_found[g_foundPos++];
	::memset(dta, 0, 43);
	struct stat st;
	uint32_t size = 0;
	uint16_t dosTime = 0, dosDate = 0x21;
	if (stat((g_gameFolder + "/" + name).c_str(), &st) == 0) {
		size = (uint32_t)st.st_size;
		time_t t = st.st_mtime;
		if (struct tm *tm = localtime(&t)) {
			dosTime = (uint16_t)((tm->tm_hour << 11) | (tm->tm_min << 5) | (tm->tm_sec / 2));
			dosDate = (uint16_t)(((tm->tm_year - 80) << 9) | ((tm->tm_mon + 1) << 5) | tm->tm_mday);
		}
	}
	dta[21] = 0;
	::memcpy(dta + 22, &dosTime, 2);
	::memcpy(dta + 24, &dosDate, 2);
	::memcpy(dta + 26, &size, 4);
	for (size_t i = 0; i < 12 && i < name.size(); i++)
		dta[30 + i] = (uint8_t)toupper((unsigned char)name[i]);
	return 0;
}
/** __makepath(buffer, drive, dir, fname, ext): drive + ':' , dir (with a trailing separator), fname, ext (with a leading '.') */
static intptr_t io_makepath(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	uint8_t *buf = resolve(c.ptr());
	uint8_t *drive = resolve(c.ptr());
	uint8_t *dir = resolve(c.ptr());
	uint8_t *fname = resolve(c.ptr());
	uint8_t *ext = resolve(c.ptr());
	std::string out;
	if (drive && drive[0]) {
		out += (char)drive[0];
		out += ':';
	}
	if (dir && dir[0]) {
		out += (const char *)dir;
		char last = out[out.size() - 1];
		if (last != '\\' && last != '/')
			out += '\\';
	}
	if (fname)
		out += (const char *)fname;
	if (ext && ext[0]) {
		if (ext[0] != '.')
			out += '.';
		out += (const char *)ext;
	}
	::memcpy(buf, out.c_str(), out.size() + 1);
	return 0;
}
/** __splitpath(path, drive, dir, fname, ext): the parts of a DOS path (any destination may be null): "C:", directory with its trailing separator, up to 8 characters of name, extension with its dot */
static intptr_t io_splitpath(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	uint8_t *src = resolve(c.ptr());
	uint8_t *drive = resolve(c.ptr());
	uint8_t *dir = resolve(c.ptr());
	uint8_t *fname = resolve(c.ptr());
	uint8_t *ext = resolve(c.ptr());
	std::string path = (const char *)src;
	std::string d, dr, f, e;
	if (path.size() >= 2 && path[1] == ':') {
		dr = path.substr(0, 2);
		path.erase(0, 2);
	}
	size_t slash = path.find_last_of("\\/");
	size_t start = slash == std::string::npos ? 0 : slash + 1;
	d = path.substr(0, start);
	std::string name = path.substr(start);
	size_t dot = name.find_last_of('.');
	if (dot == std::string::npos) {
		f = name;
	} else {
		f = name.substr(0, dot);
		e = name.substr(dot);
	}
	if (getenv("GW_FINDDBG"))
		fprintf(stderr, "[splitpath] '%s' -> drive '%s' dir '%s' name '%s' ext '%s'\n", (const char *)src, dr.c_str(), d.c_str(), f.c_str(), e.c_str());
	if (drive)
		::memcpy(drive, dr.c_str(), dr.size() + 1);
	if (dir)
		::memcpy(dir, d.substr(0, 0x81).c_str(), std::min<size_t>(d.size(), 0x81) + 1);
	if (fname)
		::memcpy(fname, f.substr(0, 8).c_str(), std::min<size_t>(f.size(), 8) + 1);
	if (ext)
		::memcpy(ext, e.substr(0, 4).c_str(), std::min<size_t>(e.size(), 4) + 1);
	return 0;
}
/** remove(name): deletes the file of the game folder (any letter case); 0 = done, -1 = no such file */
static intptr_t io_remove(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	std::string name = gameName(cstr(c.ptr()));
	size_t cut = name.find_last_of("\\/:");
	if (cut != std::string::npos)
		name = name.substr(cut + 1);
	intptr_t result = -1;
	if (DIR *d = opendir(g_gameFolder.empty() ? "." : g_gameFolder.c_str())) {
		while (struct dirent *e = readdir(d))
			if (e->d_name[0] != '.' && wildcardMatch(name.c_str(), e->d_name)) {
				if (::remove((g_gameFolder + "/" + e->d_name).c_str()) == 0)
					result = 0;
				break;
			}
		closedir(d);
	}
	if (getenv("GW_FILEDBG"))
		fprintf(stderr, "[remove] %s -> %d\n", name.c_str(), (int)result);
	return result;
}
static intptr_t io_findfirst(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	if (getenv("GW_FINDDBG"))
		for (int k = 0; k < n && k < 6; k++)
			fprintf(stderr, "[findfirst arg %d] %llx\n", k, (long long)a[k]);
	std::string pattern = (const char *)resolve(c.ptr());
	c.word();          // attributes
	uint8_t *dta = resolve(c.ptr());
	if (getenv("GW_FINDDBG"))
		fprintf(stderr, "[findfirst] raw pattern '%s'\n", pattern.c_str());
	size_t cut = pattern.find_last_of("\\/:");
	if (cut != std::string::npos)
		pattern = pattern.substr(cut + 1);
	g_found.clear();
	g_foundPos = 0;
	if (DIR *d = opendir(g_gameFolder.empty() ? "." : g_gameFolder.c_str())) {
		while (struct dirent *e = readdir(d))
			if (e->d_name[0] != '.' && strlen(e->d_name) <= 12 && wildcardMatch(pattern.c_str(), e->d_name))
				g_found.push_back(e->d_name);
		closedir(d);
	}
	std::sort(g_found.begin(), g_found.end());
	if (getenv("GW_FINDDBG"))
		fprintf(stderr, "[findfirst] pattern '%s' folder '%s': %u files, dta at %p\n", pattern.c_str(), g_gameFolder.c_str(), (unsigned)g_found.size(), (void *)(dta - g_mem));
	return findFill(dta);
}
static intptr_t io_findnext(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	return findFill(resolve(c.ptr()));
}
static intptr_t io_close(const intptr_t *a, int) {
	OpenFile *f = fdOf(a[0]);
	if (!f)
		return -1;
	if (f->writing)
		g_files.save(f->name, f->data);
	f->used = false;
	f->data.clear();
	return 0;
}
static intptr_t io_read(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	OpenFile *f = fdOf(c.word());
	intptr_t buf = c.ptr();
	size_t want = (size_t)(c.word() & 0xFFFF);
	if (!f)
		return -1;
	size_t have = f->pos < f->data.size() ? f->data.size() - f->pos : 0;
	size_t got = want < have ? want : have;
	if (got)
		::memcpy(resolve(buf), &f->data[f->pos], got);
	f->pos += got;
	return (intptr_t)got;
}
static intptr_t io_write(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t fd = c.word();
	intptr_t buf = c.ptr();
	size_t len = (size_t)(c.word() & 0xFFFF);
	if (fd == 1 || fd == 2) {
		hostOutput().append((const char *)resolve(buf), len);
		return (intptr_t)len;
	}
	OpenFile *f = fdOf(fd);
	if (!f)
		return -1;
	if (f->pos + len > f->data.size())
		f->data.resize(f->pos + len);
	::memcpy(&f->data[f->pos], resolve(buf), len);
	f->pos += len;
	return (intptr_t)len;
}
static intptr_t io_lseek(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	OpenFile *f = fdOf(c.word());
	intptr_t off = c.dword(), whence = c.word();
	if (!f)
		return -1;
	long base = whence == 1 ? (long)f->pos : whence == 2 ? (long)f->data.size() : 0;
	long at = base + (long)(int32_t)off;
	if (at < 0)
		return -1;
	f->pos = (size_t)at;
	return (intptr_t)at;
}

/** fsetpos(handle, offset lo, offset hi): the DOS level seek from the start of the file (not the stdio fseek on a FILE) */
static intptr_t io_fsetpos(const intptr_t *a, int) {
	intptr_t b[4] = {a[0], a[1], a[2], 0};
	io_lseek(b, 4);
	return 0;
}

static intptr_t io_strlen(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	return (intptr_t)strlen((const char *)resolve(c.ptr()));
}
static intptr_t io_strlwr(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t p = c.ptr();
	for (char *s = (char *)resolve(p); *s; s++)
		*s = (char)tolower((unsigned char)*s);
	return p;
}
static intptr_t io_strupr(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t p = c.ptr();
	for (char *s = (char *)resolve(p); *s; s++)
		*s = (char)toupper((unsigned char)*s);
	return p;
}
static intptr_t io_toupper(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	return (intptr_t)toupper((int)(c.word() & 0xFF));
}
static intptr_t io_abs(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	int v = (int16_t)c.word();
	return (intptr_t)(v < 0 ? -v : v);
}
static intptr_t io_strchr(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t p = c.ptr();
	int ch = (int)(c.word() & 0xFF);
	const char *s = (const char *)resolve(p);
	for (int i = 0;; i++) {
		if ((unsigned char)s[i] == ch)
			return (intptr_t)(((uint32_t)(p & 0xFFFF0000)) | (uint16_t)((p & 0xFFFF) + i));
		if (!s[i])
			return 0;
	}
}
static intptr_t io_strrchr(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t p = c.ptr();
	int ch = (int)(c.word() & 0xFF);
	const char *s = (const char *)resolve(p);
	intptr_t found = 0;
	for (int i = 0;; i++) {
		if ((unsigned char)s[i] == ch)
			found = (intptr_t)(((uint32_t)(p & 0xFFFF0000)) | (uint16_t)((p & 0xFFFF) + i));
		if (!s[i])
			return found;
	}
}
static intptr_t io_stricmp(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t x = c.ptr(), y = c.ptr();
	const char *p = (const char *)resolve(x), *q = (const char *)resolve(y);
	while (*p && tolower((unsigned char)*p) == tolower((unsigned char)*q))
		p++, q++;
	return (intptr_t)(tolower((unsigned char)*p) - tolower((unsigned char)*q));
}
static intptr_t io_memcmp(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	intptr_t x = c.ptr(), y = c.ptr();
	size_t len = (size_t)(c.word() & 0xFFFF);
	return (intptr_t)memcmp(resolve(x), resolve(y), len);
}
static intptr_t io_stackavail(const intptr_t *, int) {
	return (intptr_t)g_sp;      // bytes left below the emulated stack pointer
}
/* the compiler's 32 bit arithmetic helpers (callee pops four words: a lo, a hi, b lo, b hi; result dx:ax as hi << 16 | lo) */
static inline uint32_t arg32(const intptr_t *a, int n, int word) {
	return (uint32_t)((word + 1 < n ? (uint32_t)(a[word + 1] & 0xFFFF) << 16 : 0) | (uint32_t)(a[word] & 0xFFFF));
}
static intptr_t io_lmul(const intptr_t *a, int n) {
	return (intptr_t)(uint32_t)(arg32(a, n, 0) * arg32(a, n, 2));
}
static intptr_t io_ldiv(const intptr_t *a, int n) {
	int32_t x = (int32_t)arg32(a, n, 0), y = (int32_t)arg32(a, n, 2);
	return y ? (intptr_t)(uint32_t)(x / y) : 0;
}
static intptr_t io_lrem(const intptr_t *a, int n) {
	int32_t x = (int32_t)arg32(a, n, 0), y = (int32_t)arg32(a, n, 2);
	return y ? (intptr_t)(uint32_t)(x % y) : 0;
}
static intptr_t io_uldiv(const intptr_t *a, int n) {
	uint32_t x = arg32(a, n, 0), y = arg32(a, n, 2);
	return y ? (intptr_t)(x / y) : 0;
}
static intptr_t io_ulrem(const intptr_t *a, int n) {
	uint32_t x = arg32(a, n, 0), y = arg32(a, n, 2);
	return y ? (intptr_t)(x % y) : 0;
}
static intptr_t io_lshl(const intptr_t *a, int n) {
	uint32_t x = arg32(a, n, 0), c = (uint32_t)(n > 2 ? a[2] : 0) & 0xFF;
	return (intptr_t)(uint32_t)(c >= 32 ? 0 : x << c);
}
static intptr_t io_lrotl(const intptr_t *a, int n) {
	uint32_t x = arg32(a, n, 0), c = (uint32_t)(n > 2 ? a[2] : 0) & 31;
	return (intptr_t)(uint32_t)(c ? (x << c) | (x >> (32 - c)) : x);
}
static intptr_t nextKey(bool remove, bool blocking);
/** prompt_for_filename(mode): the original shows a dialog (mode 2 = save: type a description, mode 1 = restore: pick a slot). Here the answer is read as one line from the
 * key script: a save gets the next free GATEnnn.SAV with the line as its description, a restore takes the slot number (or a file name) in the line. The result is a
 * far pointer to a 0x2F byte record: file name (13 bytes), description (0x22 bytes). An empty name means "cancelled". */
static intptr_t io_prompt_for_filename(const intptr_t *a, int) {
	int mode = (int)(a[0] & 0xFFFF);
	std::string line;
	for (;;) {
		uint16_t k = (uint16_t)nextKey(true, true);
		if ((k & 0xFF) == 13)
			break;
		if ((k & 0xFF) == 27) {
			line.clear();
			break;
		}
		line += (char)(k & 0xFF);
	}
	const uint32_t rec = 0xD7C40;
	::memset(&g_mem[rec], 0, 0x2F);
	std::string name;
	if (mode == 2) {
		for (int n = 1; n < 1000 && name.empty(); n++) {
			char buf[32];
			snprintf(buf, sizeof buf, "GATE%03d.SAV", n);
			FILE *f = fopen((g_gameFolder + "/" + buf).c_str(), "rb");
			if (f)
				fclose(f);
			else
				name = buf;
		}
	} else if (!line.empty()) {
		int n = atoi(line.c_str());
		char buf[32];
		if (n > 0) {
			snprintf(buf, sizeof buf, "GATE%03d.SAV", n);
			name = buf;
		} else {
			name = line;
		}
	}
	if (name.size() > 12)
		name.resize(12);
	::memcpy(&g_mem[rec], name.c_str(), name.size());
	if (mode == 2) {
		std::string d = line.substr(0, 0x21);
		::memcpy(&g_mem[rec + 13], d.c_str(), d.size());
	}
	return farPtr(kDataSeg, (intptr_t)(rec - (uint32_t)kDataSeg * 16u));
}
/* ---- sound hardware, as a log: with GW_SOUND=1 the game finds an Adlib (OPL2) at 0x388 and plays music; the register writes and MIDI bytes it would send go to the
 * file GW_SOUNDLOG (default sound.log in the current folder), one event per line with the number of host calls so far. Samples are not produced (yet). */
/** the earlier prototype (a register log without samples) is only used with GW_SOUNDLOG; GW_SOUND / GW_SOUNDWAV / play use the emulation of sound.cpp */
static bool legacySound() {
	return getenv("GW_SOUNDLOG") != 0 && !soundEnabled();
}
static FILE *soundLog() {
	static FILE *f = 0;
	static bool tried = false;
	if (!tried) {
		tried = true;
		if (legacySound()) {
			const char *name = getenv("GW_SOUNDLOG");
			f = fopen(name ? name : "sound.log", "w");
		}
	}
	return f;
}
static unsigned g_soundTick = 0;
void soundNoteTick() {
	g_soundTick++;
}
static intptr_t io_opl2_write(const intptr_t *a, int n) {
	if (FILE *f = soundLog())
		fprintf(f, "%u opl %02x %02x\n", g_soundTick, (unsigned)(a[0] & 0xFF), (unsigned)(n > 1 ? a[1] & 0xFF : 0));
	return 0;
}
static intptr_t io_midi_byte(const intptr_t *a, int) {
	if (FILE *f = soundLog())
		fprintf(f, "%u midi %02x\n", g_soundTick, (unsigned)(a[0] & 0xFF));
	return 0;
}
/** sub_1CD72 = Opl2 detection (status port tests): the card is there when sound is enabled */
static intptr_t io_opl2_detect(const intptr_t *, int) {
	return legacySound() ? 1 : 0;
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
	int r = strcmp((const char *)resolve(x), (const char *)resolve(y));
	if (g_traceFn)
		fprintf(stderr, "[strcmp] '%s' '%s' -> %d\n", (const char *)resolve(x), (const char *)resolve(y), r);
	return (intptr_t)r;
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
/** the virtual clock of reproducible runs (GW_TIME set, no window): milliseconds that advance with every read of a clock (delay loops of the game wait for it); the real one makes the runs differ */
unsigned long long hostVirtualMs() {
	static unsigned long long reads = 0;
	return ++reads / 50;
}
/** _ftime(struct timeb far *): time (4 bytes), millitm (2), timezone (2), dstflag (2) - real time, so the game's delay loops end */
static intptr_t io_ftime(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	byte *p = resolve(c.ptr());
	struct timespec_like {
		long sec;
		long msec;
	} t;
	if (getenv("GW_TIME")) {          // reproducible runs: the virtual clock (hostVirtualMs) after the fixed start
		unsigned long long vms = hostVirtualMs();
		t.sec = (long)(strtoul(getenv("GW_TIME"), 0, 10) + 8 * 3600 + vms / 1000);
		t.msec = (long)(vms % 1000);
	} else {
		// one consistent, never decreasing time: the wall clock at the first call plus the milliseconds that have passed since
		static const long long startMs = (long long)time(0) * 1000;
		static const clock_t startTicks = clock();
		long long ms = startMs + (long long)(clock() - startTicks) * 1000 / CLOCKS_PER_SEC;
		t.sec = (long)(ms / 1000);
		t.msec = (long)(ms % 1000);
		// the C library of the original starts the counting of _clock at the start of the program (the words the startup code leaves behind: seconds low, high,
		// milliseconds); the startup code is not run here, and with the base at 0 the clock would start at the time since 1970 (modulo 2^32: a negative number
		// half of the time, and the delays of the game, which compare it as a signed long, would never end)
		bool baseSet = false;
		for (uint32_t i = 0xCB7B6; i < 0xCB7BC; i++)
			baseSet = baseSet || g_mem[i] != 0;
		if (!baseSet) {
			uint32_t sec0 = (uint32_t)t.sec;
			g_mem[0xCB7B6] = (uint8_t)sec0; g_mem[0xCB7B7] = (uint8_t)(sec0 >> 8); g_mem[0xCB7B8] = (uint8_t)(sec0 >> 16); g_mem[0xCB7B9] = (uint8_t)(sec0 >> 24);
			g_mem[0xCB7BA] = (uint8_t)t.msec; g_mem[0xCB7BB] = (uint8_t)(t.msec >> 8);
		}
	}
	uint32_t sec = (uint32_t)t.sec;
	::memcpy(p, &sec, 4);
	p[4] = (byte)(t.msec & 0xFF);
	p[5] = (byte)((t.msec >> 8) & 0xFF);
	p[6] = p[7] = p[8] = p[9] = 0;
	return 0;
}
static HostUI *g_ui = 0;          // the interactive front end, if there is one (host.h)
/** _clock(): processor time in ticks; a virtual clock that advances with every read (delay loops of the game wait for it) */
static intptr_t io_clock(const intptr_t *, int) {
	if (g_ui) {          // interactive: real time in milliseconds (the delays of the game, like the 300 of a double click, are then what they were)
		static const clock_t start = clock();
		return (intptr_t)((clock() - start) * 1000 / CLOCKS_PER_SEC);
	}
	static unsigned reads = 0;
	return (intptr_t)(++reads / 50);
}
/** _time(time_t far *): the seconds since 1970 (GW_TIME=<seconds> fixes the clock for reproducible runs), also stored through the pointer when there is one */
static intptr_t io_time(const intptr_t *a, int n) {
	static const char *fixed = getenv("GW_TIME");
	// DOS has no time zone: its clock is the local time, and the C library's time() adds the default zone (PST, 8 hours west of Greenwich) to get "UTC", which
	// localtime() takes off again. The wall clock goes in here (GW_TIME = wall clock seconds as if it were UTC) so that the game shows the clock's own time.
	uint32_t wall;
	if (fixed) {
		wall = (uint32_t)strtoul(fixed, 0, 10);
	} else {
		time_t t = time(0);
		struct tm lt = *localtime(&t);
		long y = lt.tm_year + 1900, m = lt.tm_mon + 1, d = lt.tm_mday;
		y -= m <= 2;
		long era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
		long days = era * 146097 + doe - 719468;
		wall = (uint32_t)(days * 86400 + lt.tm_hour * 3600 + lt.tm_min * 60 + lt.tm_sec);
	}
	uint32_t now = wall + 8 * 3600;
	ArgCursor c(a, n);
	intptr_t p = c.ptr();
	if (p != 0) {
		uint8_t *at = resolve(p);
		at[0] = (uint8_t)now;
		at[1] = (uint8_t)(now >> 8);
		at[2] = (uint8_t)(now >> 16);
		at[3] = (uint8_t)(now >> 24);
	}
	return (intptr_t)now;
}

/* ---- keyboard: the commands come from a script (one line = the characters typed followed by Enter, `{SPACE}` and `{F4}` for special keys) */
static const uint16_t kShotMarker = 0xFFFF;
/** scripted mouse (headless runs): {MOVE fx fy} (per mille of the mouse range the program set), {MDOWN}, {MUP} (left button); a marker 0xFE00 | index in g_keys, performed when the program polls */
struct MouseAction {
	int kind, fx, fy;
};
static std::vector<MouseAction> g_mouseActions;
int g_mouseDowns = 0;          // debugging (GW_TRACE_FN_CLICKS): the number of mouse presses the program has seen
static int g_sMx = 320, g_sMy = 240, g_sBtn = 0, g_rangeX = 639, g_rangeY = 479;
/** The front end reports the mouse in the pixels of its 640x480 window picture; the program's mouse driver works in the range it set with INT 33h functions 7 and 8
 *  (0..639 x 0..479 on the main screen, but 0..639 x 0..199 in the video mode of the ship console, which shows 400 lines). */
static int uiToRangeX(int x) {
	return x * (g_rangeX + 1) / 640;
}
static int uiToRangeY(int y) {
	return y * (g_rangeY + 1) / 480;
}
static bool g_sPlaced = false;          // the scripted mouse has been moved (or set) by the program or the script: until then it rests in the middle of the range, where DOSBox's driver starts
static unsigned g_sPress[2] = {0, 0}, g_sRelease[2] = {0, 0};
static int g_sPressX[2], g_sPressY[2], g_sReleaseX[2], g_sReleaseY[2];
static std::map<size_t, unsigned> g_shotPolls;          // key script position of a {SHOT} -> the idle polls asked for by the {WAIT n} before it
static std::vector<uint16_t> g_keys;
static size_t g_keyPos = 0;
static unsigned g_idlePolls = 0;

void setHostUI(HostUI *ui) {
	g_ui = ui;
}
HostUI *hostUI() {
	return g_ui;
}

void setKeyScript(const std::string &text) {
	g_keys.clear();
	g_keyPos = 0;
	g_shotPolls.clear();
	g_mouseActions.clear();
	unsigned lastWait = 0;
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
		if (line.compare(0, 6, "{WAIT ") == 0) {      // (idle polls of the oracle's DOSBox: the port needs no delay, but a screenshot waits as many polls as the oracle's)
			lastWait = (unsigned)strtoul(line.c_str() + 6, 0, 10);
			continue;
		}
		if (line.compare(0, 6, "{MOVE ") == 0 || line == "{MDOWN}" || line == "{MUP}") {
			MouseAction ma = {line == "{MDOWN}" ? 1 : (line == "{MUP}" ? 2 : 0), 0, 0};
			if (ma.kind == 0)
				sscanf(line.c_str() + 6, "%d %d", &ma.fx, &ma.fy);
			g_shotPolls[g_keys.size()] = lastWait;
			lastWait = 0;
			size_t idx = 0;          // (the marker holds an index below 256: equal actions share one)
			while (idx < g_mouseActions.size() && !(g_mouseActions[idx].kind == ma.kind && g_mouseActions[idx].fx == ma.fx && g_mouseActions[idx].fy == ma.fy))
				idx++;
			if (idx == g_mouseActions.size())
				g_mouseActions.push_back(ma);
			g_keys.push_back((uint16_t)(0xFE00 | (idx & 0xFF)));
			continue;
		}
		bool enter = true;
		if (line.size() >= 9 && line.compare(line.size() - 9, 9, "{NOENTER}") == 0) {
			enter = false;
			line.erase(line.size() - 9);
		}
		for (size_t k = 0; k < line.size(); k++) {
			static const struct {
				const char *name;
				uint16_t key;
			} special[] = {{"{SPACE}", 0x3920}, {"{ESC}", 0x011B}, {"{ENTER}", 0x1C0D}, {"{TAB}", 0x0F09}, {"{BS}", 0x0E08}, {"{UP}", 0x4800}, {"{DOWN}", 0x5000}, {"{LEFT}", 0x4B00},
				{"{RIGHT}", 0x4D00}, {"{HOME}", 0x4700}, {"{END}", 0x4F00}, {"{PGUP}", 0x4900}, {"{PGDN}", 0x5100}, {"{INS}", 0x5200}, {"{DEL}", 0x5300}, {"{F1}", 0x3B00},
				{"{F2}", 0x3C00}, {"{F3}", 0x3D00}, {"{F4}", 0x3E00}, {"{F5}", 0x3F00}, {"{F6}", 0x4000}, {"{F7}", 0x4100}, {"{F8}", 0x4200}, {"{F9}", 0x4300}, {"{F10}", 0x4400}};
			bool found = false;
			for (size_t t = 0; t < sizeof special / sizeof special[0]; t++) {
				size_t len = strlen(special[t].name);
				if (line.compare(k, len, special[t].name) == 0) {
					g_keys.push_back(special[t].key);
					k += len - 1;
					found = true;
					break;
				}
			}
			if (found) {
			} else if (line.compare(k, 6, "{SHOT}") == 0) {          // a screenshot of the game waiting for the next key (the oracle's {SHOT}), GW_SHOTS=<folder>
				g_shotPolls[g_keys.size()] = lastWait;
				lastWait = 0;
				g_keys.push_back(kShotMarker);
				k += 5;
			} else {
				g_keys.push_back((uint16_t)(unsigned char)line[k]);
			}
		}
		if (enter)
			g_keys.push_back(0x1C0D);
	}
}

/** performs the scripted mouse actions that are due (each after the idle polls of its {WAIT n}; the polls of the keyboard and of the mouse driver count) */
static void scriptedMouse(bool blocking) {
	while (g_keyPos < g_keys.size() && (g_keys[g_keyPos] & 0xFF00) == 0xFE00) {
		static unsigned mousePolls = 0;
		static const unsigned waitDiv = getenv("GW_WAITDIV") ? std::max(1, atoi(getenv("GW_WAITDIV"))) : 1;          // GW_WAITDIV=n: the port needs far fewer idle polls between mouse actions than the oracle's DOSBox (a poll costs about a millisecond here)
		if (!blocking && ++mousePolls < g_shotPolls[g_keyPos] / waitDiv)
			return;
		mousePolls = 0;
		const MouseAction &ma = g_mouseActions[g_keys[g_keyPos] & 0xFF];
		if (getenv("GW_KEYDBG"))
			fprintf(stderr, "[key] mouse action %d %d %d at %u%c", ma.kind, ma.fx, ma.fy, (unsigned)g_keyPos, 10);
		g_keyPos++;
		if (ma.kind == 0) {
			g_sMx = ma.fx * g_rangeX / 1000;
			g_sMy = ma.fy * g_rangeY / 1000;
			g_sPlaced = true;
		} else {
			int b = 0;          // (the left button)
			if (ma.kind == 1) {
				g_sBtn |= 1;
				g_sPress[b]++;
				g_sPressX[b] = g_sMx;
				g_sPressY[b] = g_sMy;
			} else {
				g_sBtn &= ~1;
				g_sRelease[b]++;
				g_sReleaseX[b] = g_sMx;
				g_sReleaseY[b] = g_sMy;
			}
		}
	}
}

/** the script ran out and the game wants another key: the run is over */
static void inputExhausted() {
	hostReport();
	exit(0);
}

/** next key as ax of INT 16h (scan code << 8 | ascii); remove = false only looks. A key is reported as pending only after kGap polls without one being
 * taken: the game's "drain the keyboard buffer" loops then find nothing (a typed-ahead script must not be eaten by them), while its wait loops, which poll
 * all the time, get the key. */
static intptr_t nextKey(bool remove, bool blocking) {
	if (g_ui) {          // interactive: the keys the player types (a blocking read waits for them)
		uint16_t k;
		for (;;) {
			g_ui->pump(false);
			if (g_ui->key(k, remove))
				return k;
			if (g_keyPos < g_keys.size()) {          // testing: the keys of GW_KEYS are typed for the player, one every 400 ms
				static std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
				std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
				while (g_keyPos < g_keys.size() && g_keys[g_keyPos] == kShotMarker)
					g_keyPos++;
				if (g_keyPos < g_keys.size() && now - last >= std::chrono::milliseconds(400)) {
					k = g_keys[g_keyPos];
					if (remove) {
						g_keyPos++;
						last = now;
					}
					return k;
				}
			}
			if (!blocking)
				return 0;
			g_ui->pump(true);
			soundPoll(true);          // (the music goes on while the game waits for the player)
		}
	}
	scriptedMouse(blocking);
	if (g_keyPos < g_keys.size() && (g_keys[g_keyPos] & 0xFF00) == 0xFE00)
		return 0;          // (the next mouse action still waits for its idle polls)
	static unsigned markerPolls = 0;          // a screenshot is taken when the game waits: a blocking read, or enough polls without a key (the oracle's {WAIT n} idle polls)
	while (g_keyPos < g_keys.size() && g_keys[g_keyPos] == kShotMarker && (blocking || ++markerPolls >= std::max(3000u, g_shotPolls[g_keyPos]))) {
		markerPolls = 0;
		static int shots = 0;
		if (const char *dir = getenv("GW_SHOTS")) {
			char path[512];
			snprintf(path, sizeof path, "%s/shot%03d.ppm", dir, shots);
			hwSavePPM(path);
			if (getenv("GW_SHOTMEM")) {          // debugging: the data segment (64 KB) at every screenshot, to find the variables that a click changed
				snprintf(path, sizeof path, "%s/shot%03d.mem", dir, shots);
				if (FILE *mf = fopen(path, "wb")) {
					if (getenv("GW_SHOTMEMFULL"))
						fwrite(&g_mem[0], 1, kImageSize, mf);          // the whole image
					else
						fwrite(&g_mem[0xC7F20], 1, 0x10000, mf);
					fclose(mf);
				}
			}
		}
		shots++;
		g_keyPos++;
	}
	if (blocking && remove) {
		static const char *dir = getenv("GW_SHOTDIR");      // debugging: the screen every time the game waits for a key (GW_SHOTDIR=<folder>)
		static int n = 0;
		if (dir) {
			char path[512];
			snprintf(path, sizeof path, "%s/wait%03d.ppm", dir, n++);
			hwSavePPM(path);
			fprintf(stderr, "[key] blocking read %d%c", n - 1, 10);
		}
	}
	if (!blocking && !remove && legacySound())
		soundTimerTick();      // the music advances while the game waits for keys
	static const unsigned kGap = getenv("GW_KEYGAP") ? (unsigned)atoi(getenv("GW_KEYGAP")) : 40;          // polls without a key before the next key of the script is reported (the original's DOSBOX_KEYGAP: 3000)
	if (g_keyPos >= g_keys.size()) {
		// the script is over: a program that is paused ("- MORE -") only gets a few space keys so that the text it was printing reaches the transcript, then the run ends
		static int synthetic = 6;
		if (synthetic > 0) {
			if (!blocking && ++g_idlePolls <= kGap)
				return 0;
			if (remove) {
				synthetic--;
				g_idlePolls = 0;
			}
			return 0x3920;
		}
		if (blocking || ++g_idlePolls > 20000)
			inputExhausted();
		return 0;
	}
	if (g_keys[g_keyPos] == kShotMarker)
		return 0;          // (the screenshot is waiting for the game to poll a few thousand times)
	static const bool patientKeys = getenv("GW_PATIENT") != 0;      // (see patient() in host.cpp)
	extern bool g_inCommandInput;
	static const unsigned kPatientGap = getenv("GW_PATIENTGAP") ? (unsigned)atoi(getenv("GW_PATIENTGAP")) : 60000;
	if (!blocking && !remove && ++g_idlePolls < (patientKeys && !g_inCommandInput ? kPatientGap : kGap))
		return 0;
	uint16_t k = g_keys[g_keyPos];
	static const bool kdbg = getenv("GW_KEYDBG") != 0;
	if (kdbg && remove)
		fprintf(stderr, "[key] %04X at %u of %u\n", (unsigned)k, (unsigned)g_keyPos, (unsigned)g_keys.size());
	if (remove) {
		g_keyPos++;
		g_idlePolls = 0;
	}
	return k;
}

static intptr_t io_bios_keybrd(const intptr_t *a, int) {
	intptr_t cmd = a[0] & 0xFF;
	if (cmd == 1)
		return nextKey(false, false);
	if (cmd == 2)
		return 0;          // the shift key flags: none pressed (not a read: it must not wait for a key)
	return nextKey(true, true);
}

/** _int86(intno, in regs, out regs): REGS = ax, bx, cx, dx, si, di, cflag */
static uint16_t g_mouseX = 320, g_mouseY = 240;          // DOSBox's mouse driver starts in the middle of the screen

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
			uint16_t dropped;
			while (g_ui && g_ui->key(dropped, true)) {
			}
			out[0] = (uint16_t)(ax & 0xFF);
		} else if (ah == 0x30) {
			out[0] = 5;
		}
	} else if (intno == 0x33) {                                   // the mouse driver (DOSBox has one; the game then polls positions instead of emulating the mouse with the keyboard)
		unsigned fn = ax;
		static const bool mdbg = getenv("GW_MOUSEDBG") != 0;
		if (mdbg && fn != 3 && fn != 11 && fn != 5)
			fprintf(stderr, "[mouse] fn %u bx %u cx %u dx %u%c", fn, in[1], in[2], in[3], 10);
		if (!g_ui && (fn == 3 || fn == 5 || fn == 6 || fn == 0x0B))
			scriptedMouse(false);
		if (fn == 0) {
			out[0] = 0xFFFF;      // installed
			out[1] = 2;           // two buttons
		} else if (fn == 7) {
			g_rangeX = in[3];
			if (!g_sPlaced)
				g_sMx = (g_rangeX + 1) / 2;
		} else if (fn == 8) {
			g_rangeY = in[3];
			if (!g_sPlaced)
				g_sMy = (g_rangeY + 1) / 2;
		} else if (fn == 3) {
			int x = g_mouseX, y = g_mouseY, buttons = 0;
			if (g_ui) {
				g_ui->mouse(x, y, buttons);
				x = uiToRangeX(x);
				y = uiToRangeY(y);
			} else {
				x = g_sMx;
				y = g_sMy;
				buttons = g_sBtn;
			}
			static int lastButtons = 0;
			static int downBefore = 0;
			if (buttons && !downBefore)
				g_mouseDowns++;
			downBefore = buttons;
			if (mdbg && buttons != lastButtons)
				fprintf(stderr, "[mouse] fn 3: buttons %d at %d,%d%c", lastButtons = buttons, x, y, 10);
			out[1] = (uint16_t)buttons;
			out[2] = (uint16_t)x;    // position
			out[3] = (uint16_t)y;
		} else if (fn == 4) {         // set the position
			g_mouseX = in[2];
			g_mouseY = in[3];
			g_sMx = in[2];
			g_sMy = in[3];
			g_sPlaced = true;
			if (g_ui)
				g_ui->setMouse(in[2] * 640 / (g_rangeX + 1), in[3] * 480 / (g_rangeY + 1));
		} else if ((fn == 5 || fn == 6) && !g_ui) {      // scripted mouse: presses / releases since the last call
			unsigned bt = in[1] & 1;
			unsigned &count = fn == 5 ? g_sPress[bt] : g_sRelease[bt];
			out[0] = (uint16_t)g_sBtn;
			out[1] = (uint16_t)count;
			out[2] = (uint16_t)(fn == 5 ? g_sPressX[bt] : g_sReleaseX[bt]);
			out[3] = (uint16_t)(fn == 5 ? g_sPressY[bt] : g_sReleaseY[bt]);
			count = 0;
		} else if ((fn == 5 || fn == 6) && g_ui) {      // presses / releases of a button since the last call
			int x = 0, y = 0;
			int count = g_ui->mouseClicks(in[1], fn == 6, x, y);
			int px, py, buttons;
			g_ui->mouse(px, py, buttons);
			if (mdbg && count)
				fprintf(stderr, "[mouse] fn %u button %u: %d at %d,%d%c", fn, in[1], count, x, y, 10);
			out[0] = (uint16_t)buttons;
			out[1] = (uint16_t)count;
			out[2] = (uint16_t)uiToRangeX(x);
			out[3] = (uint16_t)uiToRangeY(y);
		} else if (fn == 0x0B && g_ui) {                // movement since the last call
			int dx = 0, dy = 0;
			g_ui->mouseMotion(dx, dy);
			if (mdbg && (dx || dy))
				fprintf(stderr, "[mouse] fn 11: moved %d,%d%c", dx, dy, 10);
			out[2] = (uint16_t)uiToRangeX(dx);
			out[3] = (uint16_t)uiToRangeY(dy);
		}
	} else if (intno == 0x16) {
		out[0] = (ax >> 8) == 2 ? 0 : (uint16_t)nextKey((ax >> 8) == 0, (ax >> 8) == 0);
	} else if (intno == 0x10) {                                   // the video BIOS: the virtual EGA/VGA card
		if (getenv("GW_INTDBG"))
			fprintf(stderr, "[int86 in at %05X] %04X %04X %04X %04X" "%c", (unsigned)((uint8_t *)in - g_mem), in[0], in[1], in[2], in[3], 10);
		Cpu cpu = {};
		cpu.ax = in[0];
		cpu.bx = in[1];
		cpu.cx = in[2];
		cpu.dx = in[3];
		cpu.si = in[4];
		cpu.di = in[5];
		cpu.es = kDataSeg;
		hwInterrupt(cpu, 0x10);
		out[0] = cpu.ax;
		out[1] = cpu.bx;
		out[2] = cpu.cx;
		out[3] = cpu.dx;
	}
	return out[0];
}

/** get_keypress(): a key from the keyboard: the ascii code, or the scan code + 0x100 for extended keys (what the original builds from DOS function 7) */
static intptr_t io_get_keypress(const intptr_t *, int) {
	// a key pushed back by Events_checkKeypress (word_C9260, 0xFFFF = none) is returned first, like the original does
	uint16_t &pushed = *reinterpret_cast<uint16_t *>(&g_mem[0xC9260]);
	if (pushed != 0xFFFF) {
		uint16_t v = pushed;
		pushed = 0xFFFF;
		return (intptr_t)v;
	}
	uint16_t k = (uint16_t)nextKey(true, true);
	return (k & 0xFF) ? (intptr_t)(k & 0xFF) : (intptr_t)((k >> 8) | 0x100);
}

/** _inp(port) / _outp(port, value): the ports of the virtual video card */
static intptr_t io_inp(const intptr_t *a, int) {
	static unsigned reads = 0;
	if (g_ui && (++reads & 0x3FF) == 0)
		g_ui->pump(false);      // (the status port is polled for the vertical retrace: the window stays alive while the game draws)
	return hwIn((uint16_t)a[0]);
}
static intptr_t io_outp(const intptr_t *a, int) {
	hwOut((uint16_t)a[0], (uint8_t)a[1]);
	return (intptr_t)(a[1] & 0xFF);
}
static intptr_t io_atoi(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	return (intptr_t)atoi((const char *)resolve(c.ptr()));
}
/** writes the contents of every file still open for writing to disk (the original closes them when the program ends; the port can stop at any moment) */
void flushOpenFiles() {
	for (size_t i = 1; i < g_open.size(); i++)
		if (g_open[i].used && g_open[i].writing)
			g_files.save(g_open[i].name, g_open[i].data);
}
/** interrupt vectors: the mouse driver (0x33) exists, pointing at a byte that is not an iret (the game tests for 0xCF), the others are 0 until the program sets them */
static uint32_t g_vectors[256];
static intptr_t io_getvect(const intptr_t *a, int) {
	unsigned n = (unsigned)(a[0] & 0xFF);
	if (n == 0x33 && g_vectors[n] == 0) {
		g_mem[0xD7E00] = 0x90;
		return farPtr(0xD7E0, 0);
	}
	return (intptr_t)g_vectors[n];
}
static intptr_t io_setvect(const intptr_t *a, int n) {
	ArgCursor c(a, n);
	unsigned v = (unsigned)(c.word() & 0xFF);
	g_vectors[v] = (uint32_t)c.ptr();
	return 0;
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
	registerHost("_inp", io_inp);
	registerHost("_outp", io_outp);
	registerHost("atoi_0", io_atoi);
	registerHost("atoi", io_atoi);
	registerHost("exit", io_exit);
	registerHost("__dos_getvect", io_getvect);
	registerHost("__dos_setvect", io_setvect);
	registerHost("_fopen", io_fopen);
	registerHost("_fclose", io_fclose);
	registerHost("__filbuf", io_filbuf);
	registerHost("_fread", io_fread);
	registerHost("fread", io_fread);
	registerHost("_fputc", io_fputc);
	registerHost("_fgetc", io_fgetc);
	registerHost("fseek", io_fseek);
	registerHost("fsetpos", io_fsetpos);
	registerHost("_fflush", io_fixed_zero);
	registerHost("_open", io_open);
	registerHost("_close", io_close);
	registerHost("_read", io_read);
	registerHost("_write", io_write);
	registerHost("_lseek", io_lseek);
	registerHost("_fwrite", io_fwrite);
	registerHost("_fseek", io_fseek);
	registerHost("_ftell", io_ftell);
	registerHost("strlen", io_strlen);
	registerHost("__aFlmul", io_lmul);
	registerHost("__aFldiv", io_ldiv);
	registerHost("__aNldiv", io_lrem);
	registerHost("__aFuldiv", io_uldiv);
	registerHost("__aFulrem", io_ulrem);
	registerHost("__lrotl", io_lrotl);
	registerHost("__aFlshl", io_lshl);
	registerHost("prompt_for_filename", io_prompt_for_filename);
	registerHost("file_read", io_file_read);
	registerHost("RawFile_write", io_file_write);
	registerHost("sub_21AE8", io_file_close);
	registerHost("sub_21B54", io_file_tell);
	registerHost("open_file", io_open_file);
#ifdef GW_GAME2          // the same routines under the names of Gateway II's disassembly (the runtime functions are not named there)
	registerHost("sub_206E4", io_file_close);
	registerHost("sub_20750", io_file_tell);
	registerHost("fseek", io_dos_seek);          // (replaces the C library one registered above)
	registerHost("sub_1AD98", io_bios_keybrd);
	registerHost("sub_1A372", io_strcpy);
	registerHost("sub_1A3AE", io_strlen);
	registerHost("sub_1ABB6", io_strchr);
	registerHost("sub_1C038", io_strlwr);
	registerHost("sub_1C05C", io_strupr);
	registerHost("sub_18988", io_fopen);
	registerHost("sub_1BF29", io_findfirst);
	registerHost("sub_1B4A8", io_fread);
	registerHost("sub_1B61C", io_fwrite);
#endif
	registerHost("__makepath", io_makepath);
	registerHost("__splitpath", io_splitpath);
	registerHost("_remove", io_remove);
	registerHost("remove", io_remove);
	registerHost("__dos_findfirst", io_findfirst);
	registerHost("__dos_findnext", io_findnext);
	registerHost("Midi_sendByte", io_midi_byte);
	if (!soundEnabled()) {          // (with the emulation of sound.cpp the original's driver code runs against the emulated chip)
		registerHost("Opl2_writeRegister", io_opl2_write);
		registerHost("sub_1CD72", io_opl2_detect);
	}
	registerHost("_strlen", io_strlen);
	registerHost("_stackavail", io_stackavail);
	registerHost("_strchr", io_strchr);
	registerHost("_strrchr", io_strrchr);
	registerHost("_stricmp", io_stricmp);
	registerHost("_memcmp", io_memcmp);
#ifndef GW_GAME2          // (in Gateway II's disassembly this library name is on a different routine)
	registerHost("_strlwr", io_strlwr);
#endif
	registerHost("_strupr", io_strupr);
	registerHost("_toupper", io_toupper);
	registerHost("_abs", io_abs);
#ifndef GW_GAME2          // (in Gateway II's disassembly this library name is on a different routine)
	registerHost("_strcpy", io_strcpy);
#endif
	registerHost("_strcat", io_strcat);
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
	registerHost("_ftime", io_ftime);
	registerHost("_clock", io_clock);
}

} // namespace GW
